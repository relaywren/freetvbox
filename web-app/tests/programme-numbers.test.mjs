import './vue-runtime.mjs'
import {after, before, beforeEach, test} from 'node:test'
import assert from 'node:assert/strict'
import {execFileSync} from 'node:child_process'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {buildWebApp, startMock, startWebApp} from './programs.mjs'

const {cancelBooking, sendForProgramme} = await import('../web/moved-programmes.js')

const HOUR = 3600
const plainFetch = globalThis.fetch
const work = fs.mkdtempSync(path.join(os.tmpdir(), 'freetvbox-numbers-'))
const children = []
let base = ''
let token = ''
let recorder = ''

const paired = async (method, route, body) => {
  const response = await fetch(`${base}/api/v1/${route}`, {method, body: body && JSON.stringify(body),
    headers: {'Authorization': `Bearer ${token}`, 'Content-Type': 'application/json',
      'X-Freetvbox': '1'}})
  return {status: response.status, answer: await response.json()}
}

const recorderGet = async (route) => (await fetch(`${recorder}${route}`)).json()
const setEvent = (id, changes) =>
  recorderGet(`/mock/event?id=${id}&set=${encodeURIComponent(JSON.stringify(changes))}`)
const upcoming = async () => (await recorderGet('/mock/upcoming')).entries
const listed = async () => (await recorderGet('/api/epg/events/grid?limit=5000')).entries
const now = () => Math.floor(Date.now() / 1000)

const giveNewNumbers = async () => {
  await recorderGet('/mock/new-ids?on=1')
  await listed()
  await recorderGet('/mock/new-ids?on=0')
}

const recordingNow = async () => (await upcoming())
  .find(({sched_status: status}) => status === 'recording')

const shownNow = async ({channel}) => (await paired('GET', 'guide')).answer.events
  .find((event) => event.channel === channel && event.start <= now() && event.stop > now())

before(async () => {
  const binary = await buildWebApp()
  token = execFileSync(binary, ['--data', path.join(work, 'data'), '--new-token', 'test'])
    .toString().trim()
})

beforeEach(async () => {
  while (children.length) children.pop().kill()
  const mock = await startMock()
  const web = await startWebApp({args: ['--data', path.join(work, 'data'), '--disk', work,
    '--recordings-root', work, '--tvheadend-port', String(mock.tvheadendPort),
    '--freetvboxd-port', String(mock.freetvboxdPort)]})
  children.push(mock.child, web.child)
  base = `http://127.0.0.1:${web.port}`
  recorder = `http://127.0.0.1:${mock.tvheadendPort}`
  globalThis.fetch = (url, options = {}) => (url.startsWith('/') ? plainFetch(`${base}${url}`,
    {...options, headers: {...options.headers, 'Authorization': `Bearer ${token}`}})
    : plainFetch(url, options))
})

after(() => {
  for (const child of children) child.kill()
  fs.rmSync(work, {recursive: true, force: true})
})

test('a running recording keeps its mark and stops after its programme gets a new number', async () => {
  const entry = await recordingNow()
  await giveNewNumbers()
  const event = await shownNow(entry)
  assert.notEqual(event.id, entry.broadcast)
  assert.equal(event.mark, 'recording')
  assert.equal(event.recording_uuid, entry.uuid)
  const {status, answer} = await paired('POST', `guide/events/${event.id}/cancel`)
  assert.deepEqual([status, answer.result], [200, 'Recording stopped'])
  assert.equal(await recordingNow(), undefined)
})

test('Record makes no second recording of a programme with a new number', async () => {
  const entry = await recordingNow()
  await giveNewNumbers()
  const {id} = await shownNow(entry)
  await setEvent(id, {start: entry.start + 60})
  const {status} = await paired('POST', `guide/events/${id}/record`, {})
  assert.equal(status, 409)
  const recordings = await upcoming()
  assert.equal(recordings.filter(({channel, start}) => channel === entry.channel &&
    start < now()).length, 1, JSON.stringify({now: now(), entry, recordings}))
})

test('the next episode has no mark of the one before it, and Record books it', async () => {
  const entry = await recordingNow()
  const next = (await listed()).find(({channelUuid, start}) => channelUuid === entry.channel &&
    start === entry.stop)
  await setEvent(next.eventId, {title: entry.disp_title, start: entry.stop - 120})
  const {answer} = await paired('GET', `guide/events/${next.eventId}`)
  assert.equal(answer.mark, undefined)
  assert.equal((await paired('POST', `guide/events/${next.eventId}/record`, {})).status, 200)
  assert.ok((await upcoming()).some(({broadcast}) => broadcast === next.eventId))
})

test('Record says so when the recorder makes no recording', async () => {
  const [first, second] = (await listed()).filter(({channelNumber, start}) =>
    channelNumber === '7' && start > now() + 6 * HOUR)
  assert.equal((await paired('POST', `guide/events/${first.eventId}/record`, {})).status, 200)
  await setEvent(second.eventId, {title: 'Another Show', start: first.start})
  const {status, answer} = await paired('POST', `guide/events/${second.eventId}/record`, {})
  assert.deepEqual([status, answer.error], [502, 'The recording could not be scheduled'])
})

test('a page that is open acts on a programme that got a new number after it was drawn', async () => {
  const later = (await paired('GET', `guide?from=${now() + 6 * HOUR}&to=${now() + 9 * HOUR}`))
    .answer.events.find(({mark, start}) => !mark && start > now() + 6 * HOUR)
  await giveNewNumbers()
  await sendForProgramme({method: 'POST', event: later, path: 'record', body: {}})
  const booked = (await upcoming()).filter(({channel, start}) => channel === later.channel &&
    start === later.start)
  assert.equal(booked.length, 1)
  assert.equal(booked[0].disp_title, later.title)
  await giveNewNumbers()
  assert.equal((await sendForProgramme({method: 'POST', event: later, path: 'cancel'})).result,
    'Recording cancelled')
  assert.ok(!(await upcoming()).some(({uuid}) => uuid === booked[0].uuid))
})

test('Scheduled skips the episode that was drawn when the recorder has booked it again', async () => {
  const drawn = (await paired('GET', 'scheduled')).answer.recordings
    .find(({series, recording}) => series && !recording)
  await giveNewNumbers()
  assert.equal((await cancelBooking(drawn)).result, 'Episode skipped')
  const off = (await upcoming()).filter(({enabled, autorec}) => autorec && !enabled)
  assert.deepEqual(off.map(({start, disp_title: title}) => [start, title]),
    [[drawn.start, drawn.title]])
})

test('a programme that is gone is still refused', async () => {
  const gone = {id: 1, channel: 'none', title: 'Gone', start: now() + HOUR, stop: now() + 2 * HOUR}
  await assert.rejects(sendForProgramme({method: 'POST', event: gone, path: 'record', body: {}}),
    {status: 404})
})
