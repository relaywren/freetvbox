import {after, before, beforeEach, test} from 'node:test'
import assert from 'node:assert/strict'
import {execFileSync} from 'node:child_process'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {fileURLToPath} from 'node:url'
import {BOX_TITLES, DAMAGED_BACKUPS, FOREIGN_TITLES, LEFT_OUT_SETTINGS, NEWER_BACKUP, NOT_BACKUPS,
  REPEATED_KEYS, goodBackup}
  from '../../installer/test/backup-fixtures.js'
import {buildWebApp, startMock, startWebApp} from './programs.mjs'

const repo = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..')
const work = fs.mkdtempSync(path.join(os.tmpdir(), 'freetvbox-backup-'))
const box = path.join(work, 'box')
const staged = path.join(box, '.kept-restore')
const children = []
let base = ''
let token = ''
let tvheadend = ''
let freetvboxd = ''
let recording = ''

const SECRETS = {'wifi.conf': 'ssid=Home\npsk=SECRET-wifi\n', 'settings-lock': 'SECRET-pin-hash',
  parental: 'SECRET-parental', 'tvheadend-admin.password': 'SECRET-admin',
  'web/tokens.txt': 'SECRET-token', 'ssh/developer_keys': 'SECRET-key',
  'tailnet/status.json': 'SECRET-tailnet'}
const SETTINGS = 'clock=12\nmenu_title_name=\naway_from_home=0\nshare_tuners=0\nresolution=3\n' +
  'subtitles=0\nfollow_late_programmes=0\nlive_pause_hours=4\n' +
  'skip_back_seconds=30\nskip_forward_seconds=120\nkids_intro=1\nkids_intro_music=0\n' +
  'network_symbol_always=0\n'

const put = (name, text) => {
  fs.mkdirSync(path.dirname(path.join(box, name)), {recursive: true})
  fs.writeFileSync(path.join(box, name), text)
}

const json = async (url) => (await fetch(url)).json()

const download = (headers = {Authorization: `Bearer ${token}`}) =>
  fetch(`${base}/api/v1/backup`, {headers})

const sendRestore = (body, {to = base, headers = {Authorization: `Bearer ${token}`}} = {}) =>
  fetch(`${to}/api/v1/backup/restore`, {method: 'POST', headers, body})

const restore = (backup, options) => sendRestore(`{"backup":${backup}}`, options)

const setRules = (list, many = 0) => json(`${tvheadend}/mock/rules?many=${many}&set=${
  encodeURIComponent(JSON.stringify(list))}`)

const failFrom = (route, after = 0) => json(`${tvheadend}/mock/fail?path=${route}&after=${after}`)

const ruleOf = (letter, name, more = {}) => ({uuid: letter.repeat(32), enabled: true, name,
  title: `^${name}( ?[-:(].*)?$`, channel: '', comment: 'freetvbox', ...more})

const names = async () => (await rules()).map(({name}) => name).sort()

const lockSettings = (pin) => fetch(`${base}/api/v1/settings-lock`, {method: 'PUT',
  headers: {Authorization: `Bearer ${token}`}, body: JSON.stringify({pin})})

const unlockSettings = (pin) => fetch(`${base}/api/v1/settings-lock`, {method: 'DELETE',
  headers: {Authorization: `Bearer ${token}`}, body: JSON.stringify({old_pin: pin})})

const rules = async () => (await json(`${tvheadend}/api/dvr/autorec/grid`)).entries

const restarts = async () => (await json(`${freetvboxd}/mock/control`)).calls
  .filter((call) => call.path === '/restart').length

const boxFiles = () => fs.readdirSync(box, {recursive: true}).sort()

const startStack = async ({env, data}) => {
  const mock = await startMock({env, readyMs: 10000})
  children.push(mock.child)
  const {tvheadendPort, freetvboxdPort} = mock
  const web = await startWebApp({readyMs: 10000, args: ['--data', data, '--disk', work,
    '--recordings-root', work, '--box-dir', box, '--tvheadend-port', String(tvheadendPort),
    '--freetvboxd-port', String(freetvboxdPort)]})
  children.push(web.child)
  return {web: `http://127.0.0.1:${web.port}`, tvheadend: `http://127.0.0.1:${tvheadendPort}`,
    freetvboxd: `http://127.0.0.1:${freetvboxdPort}`}
}

before(async () => {
  const binary = await buildWebApp()
  const data = path.join(work, 'data')
  token = execFileSync(binary, ['--data', data, '--new-token', 'test']).toString().trim()
  const idle = await startStack({env: {MOCK_RECORDING: 'none'}, data})
  base = idle.web
  tvheadend = idle.tvheadend
  freetvboxd = idle.freetvboxd
  recording = (await startStack({env: {}, data})).web
})

after(() => {
  for (const child of children) child.kill()
  fs.rmSync(work, {recursive: true, force: true, maxRetries: 5})
})

beforeEach(async () => {
  await failFrom('')
  await json(`${freetvboxd}/mock/fail-restart?on=0`)
  fs.rmSync(box, {recursive: true, force: true})
  put('settings.conf', SETTINGS)
  for (const [name, text] of Object.entries(SECRETS)) put(name, text)
})

test('a backup holds the settings, favourites, series, order and remote keys', async () => {
  const {entries: channels} = await json(`${tvheadend}/api/channel/grid`)
  const abc = channels.find(({name}) => name === 'ABC TV')
  const [harbour, bluey] = await rules()
  put('favourites.txt', `${abc.uuid}\t2\tABC TV\nnot a line\n`)
  put('hidden-channels.txt', `${abc.uuid}\t2\tABC TV\n`)
  put('recording-priority.txt', `one-offs\n${bluey.uuid}\n${harbour.uuid}\n`)
  put('remote-keys.txt', 'up 0000c200\ndown 0000c400\nleft 0000c100\nright 0000c300\n' +
    'ok 00001004\nback 0000d500\nvolup 00000000\n')
  put('remote-buttons', `netflix=guide\napps=channel ${abc.uuid}\n`)
  const reply = await download()
  assert.equal(reply.status, 200)
  assert.match(reply.headers.get('content-disposition'),
    /^attachment; filename="freetvbox-backup-\d{4}-\d\d-\d\d\.json"$/)
  assert.equal(reply.headers.get('cache-control'), 'no-store')
  const backup = await reply.json()
  assert.deepEqual(backup.settings, {clock: '12', menu_title_name: '', subtitles: '0',
    follow_late_programmes: '0', live_pause_hours: '4',
    skip_back_seconds: '30', skip_forward_seconds: '120', kids_intro: '1', kids_intro_music: '0',
    network_symbol_always: '0'})
  assert.deepEqual(backup.favourites, [{uuid: abc.uuid, number: 2, name: 'ABC TV'}])
  assert.deepEqual(backup.series.map(({id, rule}) => [id, rule.name]),
    [[harbour.uuid, 'Harbour Patrol'], [bluey.uuid, 'Bluey']])
  assert.equal(backup.series[1].channel, undefined)
  assert.deepEqual(backup.priority, ['one-offs', bluey.uuid, harbour.uuid])
  assert.equal(backup.remote_keys.ok, '00001004')
  assert.equal(backup.remote_buttons.apps.channel.name, 'ABC TV')
  assert.deepEqual(backup.series_left_out, [])
})

test('extra buttons keep their code, and restore as they were', async () => {
  const {entries: channels} = await json(`${tvheadend}/api/channel/grid`)
  const {uuid} = channels.find(({name}) => name === 'ABC TV')
  const lines = `netflix=guide\nextra_1 0000d000=channel ${uuid}\nextra_3 0115bf00=games\n`
  put('remote-buttons', `${lines}extra_4 0000d700=channel ${'e'.repeat(32)}\n`)
  const backup = await (await download()).json()
  assert.deepEqual(backup.remote_buttons.extra_3, {place: 'games', code: '0115bf00'})
  assert.deepEqual(backup.remote_buttons.extra_4, {place: 'nothing', code: '0000d700'})
  assert.equal((await restore(JSON.stringify(backup))).status, 200)
  assert.equal(fs.readFileSync(path.join(staged, 'remote-buttons'), 'utf8'),
    `${lines}extra_4 0000d700=nothing\n`)
  const broken = structuredClone(backup)
  broken.remote_buttons.extra_4.code = '0000d000'
  assert.equal((await restore(JSON.stringify(broken))).status, 400)
  delete broken.remote_buttons.extra_4.code
  assert.equal((await restore(JSON.stringify(broken))).status, 400)
})

test('your streams are in a backup, and a restore checks each one', async () => {
  const stream = {id: 'stream-0123456789abcdef', name: 'Harbour FM',
    address: 'https://harbourfm.example/live.mp3', radio: true}
  put('streams.json', JSON.stringify({streams: [{...stream, checked_at: 5, logo: 7},
    {...stream, address: 'http://192.168.1.1/'}]}))
  put('favourites.txt', `${stream.id}\t900\tHarbour FM\n`)
  const backup = await (await download()).json()
  assert.deepEqual(backup.streams, [stream])
  assert.deepEqual(backup.favourites, [{uuid: stream.id, number: 900, name: 'Harbour FM'}])
  assert.equal((await restore(JSON.stringify(backup))).status, 200)
  assert.deepEqual(JSON.parse(fs.readFileSync(path.join(staged, 'streams.json'), 'utf8')),
    {streams: [stream]})
  for (const change of [{address: 'http://127.0.0.1:9981/'}, {address: 'file:///etc/passwd'},
    {id: '../../x'}, {name: 'a\nb'}, {name: ''}, {radio: 1}]) {
    const broken = {...backup, streams: [{...stream, ...change}]}
    assert.equal((await restore(JSON.stringify(broken))).status, 400, JSON.stringify(change))
  }
  const many = {...backup, streams: Array.from({length: 101}, () => stream)}
  assert.equal((await restore(JSON.stringify(many))).status, 400)
})

test('no secret of the box is in a backup', async () => {
  const text = await (await download()).text()
  assert.doesNotMatch(text, /SECRET/)
  assert.doesNotMatch(text, /away_from_home|share_tuners|resolution/)
})

test('the time of the last backup', async () => {
  const last = async () => (await fetch(`${base}/api/v1/backup/last`,
    {headers: {Authorization: `Bearer ${token}`}})).json()
  fs.rmSync(path.join(work, 'data/last-backup'), {force: true})
  assert.deepEqual(await last(), {saved_at: 0})
  await (await download()).text()
  assert.ok(Math.abs((await last()).saved_at - Date.now() / 1000) < 60)
})

test('only a paired device can download or restore', async () => {
  assert.equal((await download({})).status, 401)
  assert.equal((await restore(JSON.stringify(goodBackup()), {headers: {}})).status, 401)
  const cookie = {Cookie: `ftb_token=${token}`}
  assert.equal((await restore(JSON.stringify(goodBackup()), {headers: cookie})).status, 403)
  assert.ok(!fs.existsSync(staged))
})

test('a damaged or hostile file changes nothing', async () => {
  const rulesBefore = await rules()
  const filesBefore = boxFiles()
  const restartsBefore = await restarts()
  const refused = async (name, body, status, problem) => {
    const reply = await restore(body)
    assert.equal(reply.status, status, name)
    assert.equal((await reply.json()).error, problem, name)
  }
  for (const [name, body] of Object.entries(NOT_BACKUPS)) {
    await refused(name, body, 400, 'That file is not a Freetvbox backup')
  }
  for (const [name, body] of Object.entries(DAMAGED_BACKUPS)) {
    await refused(name, body, 400, 'This backup file is damaged. Nothing was changed')
  }
  const good = JSON.stringify(goodBackup())
  await refused('a newer version', NEWER_BACKUP, 400,
    'This backup needs a newer version of Freetvbox')
  for (const [name, body] of Object.entries(REPEATED_KEYS)) {
    await refused(name, body, 400, 'This backup file is damaged. Nothing was changed')
  }
  await refused('a zero byte', `${good}\0`, 400, 'That file is not a Freetvbox backup')
  await refused('broken text', '\u0000'.repeat(3), 400,
  'That file is not a Freetvbox backup')
  await refused('a huge file', 'x'.repeat(256 * 1024 + 65), 413,
    'That file is not a Freetvbox backup')
  const empty = await sendRestore('')
  assert.equal((await empty.json()).error, 'The file is empty')
  const broken = await sendRestore(Buffer.concat([Buffer.from(`{"backup":${good.slice(0, -1)}`),
    Buffer.from([0x2c, 0x22, 0xff, 0xfe, 0x22, 0x3a, 0x31, 0x7d, 0x7d])]))
  assert.equal((await broken.json()).error, 'That file is not a Freetvbox backup')
  for (const body of [good, `{"backup":${good},"pin":"12"}`, `{"backup":${good},"extra":1}`]) {
    assert.equal((await sendRestore(body)).status, 400, body.slice(-20))
  }
  assert.deepEqual(await rules(), rulesBefore)
  assert.deepEqual(boxFiles(), filesBefore)
  assert.equal(await restarts(), restartsBefore)
})

test('a restore waits until no recording runs', async () => {
  const reply = await restore(JSON.stringify(goodBackup()), {to: recording})
  assert.equal(reply.status, 409)
  assert.equal((await reply.json()).error, "Freetvbox can't restart during a recording")
  assert.ok(!fs.existsSync(staged))
})

test('settings that belong to one box are never restored', async () => {
  assert.equal((await restore(LEFT_OUT_SETTINGS)).status, 200)
  const lines = fs.readFileSync(path.join(staged, 'settings.conf'), 'utf8').split('\n')
  assert.ok(lines.includes('away_from_home=0'))
  assert.ok(lines.includes('share_tuners=0'))
  assert.ok(!lines.some((line) => line.startsWith('share_tuner_count')))
  assert.ok(lines.includes('resolution=3'))
  assert.ok(!lines.some((line) => line.startsWith('picture_rate')))
})

test('a restore replaces the series, places every file and restarts the box', async () => {
  const restartsBefore = await restarts()
  const {entries: channels} = await json(`${tvheadend}/api/channel/grid`)
  const uuidOf = (name) => channels.find((channel) => channel.name === name).uuid
  const reply = await restore(JSON.stringify(goodBackup()))
  assert.equal(reply.status, 200)
  assert.deepEqual(await reply.json(), {restored: true, restarting: true, series_left_out: [],
    series_switched_off: [], series_kept: []})
  const now = await rules()
  assert.deepEqual(now.map(({name}) => name).sort(), ['Harbour Patrol', 'Vera'])
  const harbour = now.find(({name}) => name === 'Harbour Patrol')
  const vera = now.find(({name}) => name === 'Vera')
  assert.equal(harbour.channel, uuidOf('ABC TV'))
  assert.equal(harbour.start_extra, 5)
  assert.equal(vera.channel, '')
  assert.equal(vera.enabled, false)
  const file = (name) => fs.readFileSync(path.join(staged, name), 'utf8')
  assert.deepEqual(fs.readdirSync(staged).sort(), ['favourites.txt', 'hidden-channels.txt',
    'ready', 'recording-priority.txt', 'remote-buttons', 'remote-keys.txt', 'settings.conf'])
  assert.equal(file('settings.conf'), 'away_from_home=0\nshare_tuners=0\nresolution=3\nclock=24\n' +
    'menu_title_name=Café télé\nsubtitles=1\nfollow_late_programmes=0\nlive_pause_hours=2\n' +
    'skip_back_seconds=10\nskip_forward_seconds=300\nkids_intro=0\nkids_intro_music=1\nnetwork_symbol_always=0\n' +
    'from_a_later_version=3\n')
  assert.equal(file('favourites.txt'),
    `${'b'.repeat(32)}\t3\tSBS ONE\n${'a'.repeat(32)}\t2\tABC TV\n`)
  assert.equal(file('recording-priority.txt'), `one-offs\n${vera.uuid}\n${harbour.uuid}\n`)
  assert.match(file('remote-keys.txt'), /^up 0000c200\ndown 0000c400\n/)
  assert.equal(file('remote-buttons'), `netflix=guide\napps=channel ${uuidOf('SBS ONE')}\n`)
  assert.equal(await restarts(), restartsBefore + 1)
})

test('a second restore changes nothing more, and replaces files that wait', async () => {
  await restore(JSON.stringify(goodBackup()))
  const once = await rules()
  const smaller = goodBackup()
  delete smaller.remote_keys
  assert.equal((await restore(JSON.stringify(smaller))).status, 200)
  assert.deepEqual((await rules()).map(({uuid}) => uuid), once.map(({uuid}) => uuid))
  assert.ok(!fs.existsSync(path.join(staged, 'remote-keys.txt')))
})

test('a series on a channel this box does not have is left out and named', async () => {
  const backup = goodBackup()
  backup.series[0].channel = {uuid: 'e'.repeat(32), number: 999, name: 'Nowhere TV'}
  const reply = await restore(JSON.stringify(backup))
  assert.deepEqual((await reply.json()).series_left_out, ['Harbour Patrol'])
  assert.deepEqual((await rules()).map(({name}) => name), ['Vera'])
})

test('a backup of this box restores to the same series', async () => {
  const backup = await (await download()).text()
  const before = await rules()
  assert.equal((await restore(backup)).status, 200)
  assert.deepEqual(await rules(), before)
})

test('a restore never deletes a rule that a backup can not hold', async () => {
  const bad = [ruleOf('1', 'x'.repeat(201)), ruleOf('2', 'Gone', {channel: '9'.repeat(32)}),
    ruleOf('3', 'Odd field', {start: 'Sometimes'})]
  await setRules([...bad, ruleOf('4', 'Vera')])
  const backup = await (await download()).json()
  assert.deepEqual(backup.series_left_out.map(({id}) => id), bad.map(({uuid}) => uuid))
  const own = await (await restore(JSON.stringify(backup))).json()
  assert.deepEqual((await rules()).map(({uuid}) => uuid).sort(),
    ['1', '2', '3', '4'].map((letter) => letter.repeat(32)))
  assert.deepEqual(own.series_left_out, ['Untitled', 'Gone', 'Odd field'])
  const other = await (await restore(JSON.stringify(goodBackup()))).json()
  assert.deepEqual(await names(), ['Gone', 'Harbour Patrol', 'Odd field', 'Vera', 'x'.repeat(201)])
  assert.equal(other.series_kept.length, 3)
})

test('rule 201 and later stay on the box after its own backup is restored', async () => {
  await setRules([], 205)
  const text = await (await download()).text()
  assert.equal(JSON.parse(text).series.length, 200)
  assert.equal(JSON.parse(text).series_left_out.length, 5)
  assert.equal((await restore(text)).status, 200)
  assert.equal((await rules()).length, 205)
  await setRules([])
})

test('a title that the box did not write comes back switched off', async () => {
  for (const [titles, on] of [[FOREIGN_TITLES, false], [BOX_TITLES, true]]) {
    for (const title of titles) {
      await setRules([])
      const backup = goodBackup()
      backup.series = [{...backup.series[0], rule: {...backup.series[0].rule, title}}]
      const reply = await (await restore(JSON.stringify(backup))).json()
      assert.equal((await rules())[0].enabled, on, title)
      assert.deepEqual(reply.series_switched_off, on ? [] : ['Harbour Patrol'], title)
    }
  }
  const mine = ruleOf('5', 'By hand', {title: 'Vera|News'})
  await setRules([mine])
  assert.equal((await restore(await (await download()).text())).status, 200)
  assert.equal((await rules())[0].enabled, true)
})

test('with the Settings lock on, a restore needs the PIN', async () => {
  await setRules([ruleOf('4', 'Mine')])
  await lockSettings('4821')
  const good = JSON.stringify(goodBackup())
  const missing = await restore(good)
  assert.equal(missing.status, 403)
  assert.equal((await missing.json()).error, 'Type the current Settings PIN')
  const wrong = await sendRestore(`{"pin":"0000","backup":${good}}`)
  assert.equal(wrong.status, 403)
  assert.equal((await wrong.json()).error, 'Wrong PIN')
  assert.deepEqual(await names(), ['Mine'])
  assert.ok(!fs.existsSync(staged))
  assert.equal((await sendRestore(`{"pin":"4821","backup":${good}}`)).status, 200)
  await unlockSettings('4821')
})

test('every cut point leaves the old series, and a second restore repairs it', async () => {
  const good = JSON.stringify(goodBackup())
  const old = [ruleOf('6', 'Old one'), ruleOf('7', 'Old two')]
  const oldStays = async (name) => {
    const now = await names()
    assert.ok(now.includes('Old one') && now.includes('Old two'), name)
  }
  const repaired = async (name) => {
    await failFrom('')
    await json(`${freetvboxd}/mock/fail-restart?on=0`)
    assert.equal((await restore(good)).status, 200, name)
    assert.deepEqual(await names(), ['Harbour Patrol', 'Vera'], name)
    assert.ok(fs.existsSync(path.join(staged, 'ready')), name)
  }
  for (const after of [0, 1]) {
    const name = `create ${after + 1} fails`
    await setRules(old)
    fs.rmSync(staged, {recursive: true, force: true})
    await failFrom('/api/dvr/autorec/create', after)
    assert.equal((await restore(good)).status, 502, name)
    await oldStays(name)
    assert.ok(!fs.existsSync(staged), name)
    await repaired(name)
  }
  await setRules(old)
  fs.rmSync(staged, {recursive: true, force: true})
  fs.chmodSync(box, 0o500)
  assert.equal((await restore(good)).status, 502)
  fs.chmodSync(box, 0o700)
  await oldStays('the files can not be written')
  await repaired('the files can not be written')
  for (const after of [0, 1]) {
    await setRules(old)
    await failFrom('/api/idnode/delete', after)
    const reply = await (await restore(good)).json()
    assert.equal(reply.series_kept.length, 2 - after, `delete ${after + 1} fails`)
    const now = await names()
    assert.ok(now.includes('Harbour Patrol') && now.includes('Vera'))
    assert.ok(fs.existsSync(path.join(staged, 'ready')))
    await repaired(`delete ${after + 1} fails`)
  }
  await setRules(old)
  await json(`${freetvboxd}/mock/fail-restart?on=1`)
  assert.equal((await (await restore(good)).json()).restarting, false)
  assert.ok(fs.existsSync(path.join(staged, 'ready')))
  await repaired('the restart fails')
})

test('unknown files that wait do not block a restore', async () => {
  put('.kept-restore/left-behind.new', 'x')
  put('.kept-restore/folder/inside/file', 'x')
  fs.symlinkSync(path.join(box, 'wifi.conf'), path.join(staged, 'link'))
  assert.equal((await restore(JSON.stringify(goodBackup()))).status, 200)
  assert.ok(!fs.readdirSync(staged).some((name) => /left-behind|folder|link/.test(name)))
  assert.equal(fs.readFileSync(path.join(box, 'wifi.conf'), 'utf8'), SECRETS['wifi.conf'])
})

test('the word rules of the Watchlist keep their title, fulltext and comment', async () => {
  await setRules([])
  const words = [['Matildas', true], ['C++', false], ['grand final?', true], ['Café (new)', false]]
  for (const [text, descriptions] of words) {
    const added = await fetch(`${base}/api/v1/watchlist`, {method: 'POST',
      headers: {Authorization: `Bearer ${token}`}, body: JSON.stringify({words: text, descriptions})})
    assert.equal(added.status, 200, text)
  }
  const fields = async () => (await rules()).map(({name, title, fulltext, comment, enabled}) =>
    ({name, title, fulltext, comment, enabled})).sort((a, b) => a.name.localeCompare(b.name))
  const written = await fields()
  assert.equal(written.length, words.length)
  assert.ok(written.every(({comment}) => comment.startsWith('freetvbox watch words')))
  const backup = await (await download()).text()
  assert.deepEqual(JSON.parse(backup).series_left_out, [])
  await setRules([])
  const reply = await (await restore(backup)).json()
  assert.deepEqual(reply.series_switched_off, [])
  assert.deepEqual(await fields(), written)
})
