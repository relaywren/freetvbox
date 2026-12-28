import {after, before, beforeEach, test} from 'node:test'
import assert from 'node:assert/strict'
import {execFileSync} from 'node:child_process'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {buildWebApp, startMock, startWebApp} from './programs.mjs'

const work = fs.mkdtempSync(path.join(os.tmpdir(), 'freetvbox-tuners-'))
const PATHS = ['/discover.json', '/device.xml', '/lineup.json', '/lineup_status.json',
  `/tuner/${'a'.repeat(32)}.ts`]
const RECHECK_MS = 20000
const children = []
let base = ''
let token = ''
let mockTvheadend = ''
let mockFreetvboxd = ''

const pause = (ms) => new Promise((resolve) => setTimeout(resolve, ms))

const waitUntil = async (ready, what, ms = 10000) => {
  const deadline = Date.now() + ms
  while (Date.now() < deadline) {
    try {
      if (await ready()) return
    } catch {}
    await pause(50)
  }
  throw new Error(`Waited too long for ${what}`)
}

const json = async (url) => (await fetch(url)).json()

const paired = (method, route, body) => fetch(`${base}${route}`, {method,
  headers: {Authorization: `Bearer ${token}`}, body: body && JSON.stringify(body)})

const share = (on, count = 1) =>
  paired('PATCH', '/api/v1/settings', {share_tuners: on, share_tuner_count: count})

const boxSays = (tuners) =>
  fetch(`${mockFreetvboxd}/mock/tuner-sharing?tuners=${encodeURIComponent(tuners)}`)

const pace = (name) => fetch(`${mockTvheadend}/mock/stream-pace?pace=${name}`)

const held = async () => (await json(`${mockFreetvboxd}/mock/outside`)).channels

const plays = async (reader) => (await reader.read()).done === false

const tunerCount = async () => (await json(`${base}/discover.json`)).TunerCount

const refusedQuickly = async (channel) => {
  const started = Date.now()
  const {status} = await fetch(channel.URL)
  assert.equal(status, 503)
  assert.ok(Date.now() - started < 5000)
}

const lineup = () => json(`${base}/lineup.json`)

const uuidOf = (channel) => channel.URL.match(/tuner\/([0-9a-f]{32})\.ts$/)[1]

const liveNow = async () => {
  const {live_channel: channel, live_in_app: inApp} = await (await paired('GET', '/api/v1/media')).json()
  return {channel, inApp}
}

const openStreams = async () => (await json(`${mockTvheadend}/mock/streams`)).open

const openTuner = async (channel) => {
  const response = await fetch(channel.URL)
  assert.equal(response.status, 200)
  const reader = response.body.getReader()
  const {value} = await reader.read()
  assert.equal(value[0], 0x47)
  return reader
}

const ends = async (reader, ms) => {
  const drained = (async () => {
    try {
      while (!(await reader.read()).done);
    } catch {}
    return true
  })()
  return Promise.race([drained, pause(ms).then(() => false)])
}

const phoneLink = async () => {
  const {playlist} = await (await paired('GET', '/api/v1/media')).json()
  const text = await (await fetch(playlist)).text()
  return text.split('\n').find((line) => line.includes('/media/channels/'))
}

before(async () => {
  const {child, tvheadendPort, freetvboxdPort} = await startMock()
  children.push(child)
  mockTvheadend = `http://127.0.0.1:${tvheadendPort}`
  mockFreetvboxd = `http://127.0.0.1:${freetvboxdPort}`
  const data = path.join(work, 'data')
  token = execFileSync(await buildWebApp(), ['--data', data, '--new-token', 'test'])
    .toString().trim()
  const web = await startWebApp({args: ['--data', data, '--disk', work,
    '--recordings-root', work, '--tvheadend-port', String(tvheadendPort),
    '--freetvboxd-port', String(freetvboxdPort), '--tvheadend-restart', 'true']})
  children.push(web.child)
  base = `http://127.0.0.1:${web.port}`
})

beforeEach(async () => {
  await waitUntil(async () => await openStreams() === 0, 'the last stream to close')
  assert.equal((await share(true)).status, 200)
})

after(() => {
  for (const child of children) child.kill()
  fs.rmSync(work, {recursive: true, force: true})
})

test('off: every route answers as an unknown page', async () => {
  await share(false)
  for (const route of PATHS) assert.equal((await fetch(`${base}${route}`)).status, 404, route)
})

test('a device outside the home network is refused on every route', async () => {
  await fetch(`${mockFreetvboxd}/mock/tuner-sharing?allowed=0`)
  for (const route of PATHS) assert.equal((await fetch(`${base}${route}`)).status, 403, route)
  await fetch(`${mockFreetvboxd}/mock/tuner-sharing?allowed=1`)
})

test('discover names the box, one stream, and no product of another maker', async () => {
  const found = await json(`${base}/discover.json`)
  assert.equal(found.FriendlyName, 'Mum’s <Freetvbox> & "co"')
  assert.equal(found.ModelNumber, 'Freetvbox')
  assert.equal(found.Manufacturer, 'Freetvbox')
  assert.equal(found.DeviceID, '10100000')
  assert.equal(found.TunerCount, 1)
  assert.equal(found.BaseURL, base)
  assert.equal(found.LineupURL, `${base}/lineup.json`)
  assert.doesNotMatch(JSON.stringify(found), /silicondust|hdhomerun|hdtc|hdhr/i)
})

test('device.xml escapes the box name', async () => {
  const response = await fetch(`${base}/device.xml`)
  assert.match(response.headers.get('content-type'), /application\/xml/)
  const xml = await response.text()
  assert.match(xml, /<friendlyName>Mum’s &lt;Freetvbox&gt; &amp; &quot;co&quot;<\/friendlyName>/)
  assert.match(xml, /<UDN>uuid:10100000-0000-5000-8000-[0-9a-f]{12}<\/UDN>/)
  assert.doesNotMatch(xml, /silicondust|hdhomerun/i)
})

test('no scan: the status says so and a scan request does nothing', async () => {
  const status = await json(`${base}/lineup_status.json`)
  assert.deepEqual([status.ScanInProgress, status.ScanPossible, status.Source], [0, 0, 'Antenna'])
  const post = await fetch(`${base}/lineup.post?scan=start`, {method: 'POST'})
  assert.equal(post.status, 200)
  assert.equal((await fetch(`${base}/lineup.json`, {method: 'POST'})).status, 405)
})

test('the lineup has the TV channels, no radio, no hidden and no blocked channels', async () => {
  const all = await lineup()
  const nine = all.find(({GuideNumber}) => GuideNumber === '9')
  assert.equal(nine.GuideName, '9HD Sydney')
  assert.equal(nine.HD, 1)
  assert.equal(all.find(({GuideNumber}) => GuideNumber === '2').HD, undefined)
  assert.equal(all.some(({GuideName}) => GuideName === 'triple j'), false)
  const [hidden, blocked] = [uuidOf(all[0]), uuidOf(all[1])]
  await fetch(`${mockFreetvboxd}/mock/hide?uuids=${hidden}`)
  await paired('PUT', '/api/v1/settings-lock', {pin: '1234'})
  await paired('PATCH', '/api/v1/parental', {pin: '1234', channel: {uuid: blocked, blocked: true}})
  const shown = (await lineup()).map(uuidOf)
  assert.equal(shown.length, all.length - 2)
  for (const channel of [all[0], all[1]]) {
    assert.equal(shown.includes(uuidOf(channel)), false)
    assert.equal((await fetch(channel.URL)).status, 404)
  }
  await paired('PATCH', '/api/v1/parental', {pin: '1234', channel: {uuid: blocked, blocked: false}})
  await fetch(`${mockFreetvboxd}/mock/hide?uuids=`)
  assert.equal((await lineup()).length, all.length)
})

test('a channel streams with the lowest priority and holds the outside slot', async () => {
  const channel = (await lineup())[0]
  const reader = await openTuner(channel)
  const {profiles} = await json(`${mockTvheadend}/mock/streams`)
  assert.equal(profiles.at(-1), 'freetvbox-outside')
  await waitUntil(async () => (await json(`${mockFreetvboxd}/mock/outside`)).channels
    .includes(channel.GuideName), 'the hold')
  await reader.cancel()
})

test('an app stream is marked as an app, and a phone stream is not', async () => {
  const held = async () => (await json(`${mockFreetvboxd}/mock/outside`)).in_app
  const channel = (await lineup())[0]
  const app = await openTuner(channel)
  await waitUntil(async () => (await held()).length === 1, 'the app hold')
  assert.deepEqual(await held(), [true])
  assert.deepEqual(await liveNow(), {channel: channel.GuideName, inApp: true})
  await app.cancel()
  await waitUntil(async () => await openStreams() === 0, 'the app to stop')
  await waitUntil(async () => (await held()).length === 0, 'the app hold to end')
  const phone = await openTuner({URL: await phoneLink()})
  await waitUntil(async () => (await held()).length === 1, 'the phone hold')
  assert.deepEqual(await held(), [false])
  assert.equal((await liveNow()).inApp, false)
  await phone.cancel()
})

test('a second app stream is refused and the first plays on', async () => {
  const [first, second] = await lineup()
  const reader = await openTuner(first)
  const refused = await fetch(second.URL)
  assert.equal(refused.status, 503)
  assert.equal((await reader.read()).done, false)
  await reader.cancel()
})

test('an app never stops a paired phone, and a paired phone takes over from an app', async () => {
  const phone = await phoneLink()
  const watching = await openTuner({URL: phone})
  const channel = (await lineup())[1]
  assert.equal((await fetch(channel.URL)).status, 503)
  await watching.cancel()
  await waitUntil(async () => await openStreams() === 0, 'the phone to stop')
  const app = await openTuner(channel)
  const takeover = await openTuner({URL: phone})
  assert.equal(await ends(app, 5000), true)
  await takeover.cancel()
})

test('the TV or a recording takes the tuner back', async () => {
  const reader = await openTuner((await lineup())[0])
  await waitUntil(async () => (await json(`${mockFreetvboxd}/mock/outside`)).channels.length,
    'the hold')
  await fetch(`${mockFreetvboxd}/mock/evict`)
  assert.equal(await ends(reader, 5000), true)
})

test('no free tuner is an answer of 503, not an empty one', async () => {
  const channel = (await lineup())[0]
  await fetch(`${mockTvheadend}/mock/refuse-streams?on=1`)
  assert.equal((await fetch(channel.URL)).status, 503)
  await fetch(`${mockTvheadend}/mock/refuse-streams?on=0`)
})

test('a locked programme is refused, and a lock that starts later stops the stream', async () => {
  const channel = (await lineup())[0]
  const lock = (locked) =>
    fetch(`${mockFreetvboxd}/mock/parental?uuid=${uuidOf(channel)}&locked=${locked}`)
  await lock(1)
  assert.equal((await fetch(channel.URL)).status, 403)
  await lock(0)
  const reader = await openTuner(channel)
  await lock(1)
  assert.equal(await ends(reader, RECHECK_MS), true)
  await lock(0)
})

test('the count of tuners is 1 when the box reports none or a wrong one', async () => {
  for (const wrong of ['null', '0', '5', '-1', '"3"', 'true']) {
    await boxSays(wrong)
    assert.equal(await tunerCount(), 1, wrong)
  }
  await fetch(`${mockFreetvboxd}/mock/tuner-sharing?tuners_from_settings`)
})

test('the chosen count is reported and enforced, for every count and in any order', async () => {
  const channels = await lineup()
  for (const count of [4, 1, 3, 3, 2]) {
    await share(true, count)
    assert.equal(await tunerCount(), count)
    const readers = []
    for (const channel of channels.slice(0, count)) readers.push(await openTuner(channel))
    await refusedQuickly(channels[count])
    await refusedQuickly(channels[count])
    for (const reader of readers) assert.equal(await plays(reader), true)
    assert.deepEqual((await held()).sort(),
      channels.slice(0, count).map(({GuideName}) => GuideName).sort())
    const {app_channels: apps, live_in_app: inApp} =
      await (await paired('GET', '/api/v1/media')).json()
    assert.deepEqual([apps.length, inApp], [count, true])
    for (const reader of readers) await reader.cancel()
    await waitUntil(async () => await openStreams() === 0, 'every stream to close')
  }
})

test('a guest that leaves frees its place at once, also from a quiet channel', async () => {
  await share(true, 2)
  const [first, second, third] = await lineup()
  const stays = await openTuner(first)
  for (const channel of [second, third, second]) {
    const leaves = await openTuner(channel)
    await leaves.cancel()
    const started = Date.now()
    const next = await openTuner(channel)
    assert.ok(Date.now() - started < 1500)
    await next.cancel()
  }
  await waitUntil(async () => await openStreams() === 1, 'the others to close')
  await pace('quiet')
  const gone = new AbortController()
  const quiet = fetch(second.URL, {signal: gone.signal}).catch(() => {})
  await waitUntil(async () => await openStreams() === 2, 'the quiet stream')
  gone.abort()
  await quiet
  await waitUntil(async () => await openStreams() === 1, 'the quiet stream to close', 1500)
  await pace('normal')
  assert.equal(await plays(stays), true)
  await stays.cancel()
})

test('a guest that stops reading gives its tuner back when a recording needs it', async () => {
  const channel = (await lineup())[0]
  await pace('flood')
  const {body} = await fetch(channel.URL)
  await waitUntil(async () => (await held()).length === 1, 'the hold')
  await pause(1500)
  await fetch(`${mockFreetvboxd}/mock/evict`)
  await waitUntil(async () => await openStreams() === 0, 'the tuner', 1500)
  await pace('normal')
  await body.cancel()
})

test('a recording ends one guest and the others play on, twice', async () => {
  await share(true, 3)
  const channels = await lineup()
  const readers = []
  for (const channel of channels.slice(0, 3)) readers.push(await openTuner(channel))
  for (const index of [1, 0]) {
    await waitUntil(async () => (await held()).includes(channels[index].GuideName), 'the hold')
    const name = encodeURIComponent(channels[index].GuideName)
    await fetch(`${mockFreetvboxd}/mock/evict?channel=${name}`)
    assert.equal(await ends(readers[index], 2000), true)
    assert.equal(await plays(readers[2]), true)
  }
  const again = await openTuner(channels[1])
  await again.cancel()
  await readers[2].cancel()
})

test('a paired phone takes a free place first, then the place of the newest guest', async () => {
  await share(true, 3)
  const [first, second, third] = await lineup()
  const phone = await phoneLink()
  const oldest = await openTuner(first)
  const newest = await openTuner(second)
  const watching = await openTuner({URL: phone})
  assert.equal(await plays(newest), true)
  await refusedQuickly(third)
  await watching.cancel()
  const last = await openTuner(third)
  const again = await openTuner({URL: phone})
  assert.equal(await ends(last, 3000), true)
  const switched = await openTuner({URL: phone})
  assert.equal(await ends(again, 3000), true)
  for (const reader of [oldest, newest]) assert.equal(await plays(reader), true)
  for (const reader of [oldest, newest, switched]) await reader.cancel()
})

test('a lower count stops the newest guests and keeps the oldest', async () => {
  await share(true, 3)
  const channels = await lineup()
  const readers = []
  for (const channel of channels.slice(0, 3)) readers.push(await openTuner(channel))
  await share(true, 1)
  const newest = readers.slice(1).map((reader) => ends(reader, RECHECK_MS))
  const [second, third] = await Promise.all(newest)
  assert.deepEqual([second, third], [true, true])
  assert.equal(await plays(readers[0]), true)
  await readers[0].cancel()
})

test('off stops a stream that runs', async () => {
  const reader = await openTuner((await lineup())[0])
  await share(false)
  assert.equal(await ends(reader, RECHECK_MS), true)
})
