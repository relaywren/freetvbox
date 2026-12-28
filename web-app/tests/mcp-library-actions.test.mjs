import {after, before, beforeEach, test} from 'node:test'
import assert from 'node:assert/strict'
import {assertNoSecrets, assertOnlyAllowed} from './mcp-allowed.mjs'
import {startMcp} from './mcp-client.mjs'

const GONE = 'f'.repeat(32)
let mcp

before(async () => { mcp = await startMcp({env: {MOCK_LIBRARY: 'full', MOCK_AWAY: 'on'}}) })
beforeEach(async () => {
  await mcp.newKey()
  await mcp.setAgents('delete_allowed=0')
})
after(() => mcp?.stop())

const code = async (name, input) => (await mcp.call(name, input)).code
const recordings = async (input = {}) =>
  (await mcp.call('list_recordings', {limit: 50, ...input})).recordings
const patchSettings = (changes) => fetch(`${mcp.box}/settings`,
  {method: 'PATCH', body: JSON.stringify(changes)})
const setFinished = (uuid, set) => mcp.json(`${mcp.recorder}/mock/finished?uuid=${uuid}&set=${
  encodeURIComponent(JSON.stringify(set))}`)

test('list_bookings lists recordings, series and clashes, whole and in part', async () => {
  const all = await mcp.call('list_bookings')
  assert.ok(all.recordings.length && all.series.length === 2 && all.clashes.length === 1)
  assert.equal(all.recordings.filter(({recording_now: now}) => now).length, 1)
  assert.equal(all.recordings.filter(({will_not_record: skipped}) => skipped).length, 1)
  assert.equal(all.series[0].priority, 2)
  assert.ok(all.clashes[0].skips[0].titles && all.clashes[0].records[0].network)
  const {recordings: found, ...rest} = await mcp.call('list_bookings',
    {show: 'recordings', text: 'harbour'})
  assert.ok(found.length && found.every(({title, series_booking_id: id}) =>
    title === 'Harbour Patrol' && id === all.series[0].booking_id))
  assert.ok(!rest.series && !rest.clashes)
  assert.deepEqual(Object.keys(await mcp.call('list_bookings', {show: 'clashes'})).sort(),
    ['box_time', 'clashes', 'failed', 'picture'])
  await mcp.fixRecorder({path: '/api/dvr/entry/grid_upcoming', status: 503})
  assert.equal(await code('list_bookings'), 'recorder_silent')
  await mcp.fixRecorder({path: '/api/dvr/entry/grid_upcoming'})
})

test('each of 70 series can be changed, and the list stays under the limit of an answer', async () => {
  await mcp.json(`${mcp.recorder}/mock/rules?many=70`)
  const all = await mcp.call('list_bookings')
  assert.equal(all.series_total, 71)
  assert.ok(all.series.length > 10)
  const listed = await mcp.call('list_bookings', {show: 'series'})
  assert.equal(listed.series.length, 71)
  const {entries} = await mcp.json(`${mcp.recorder}/api/dvr/autorec/grid`)
  const last = await mcp.call('change_booking', {booking_id: `series:${entries.at(-1).uuid}`,
    change: 'pause'})
  assert.equal(last.booking?.paused, true, last.message)
})

test('change_booking cancels, stops and changes one recording', async () => {
  const {recordings: rows} = await mcp.call('list_bookings', {show: 'recordings'})
  const once = rows.find((row) => !row.series_booking_id && !row.recording_now &&
    !row.will_not_record)
  const longer = await mcp.call('change_booking',
    {booking_id: once.booking_id, change: 'extra_time', finish_late: 45})
  assert.deepEqual([longer.booking.start_early, longer.booking.finish_late], [2, 45])
  assert.equal(await code('change_booking', {booking_id: once.booking_id, change: 'pause'}),
    'not_for_this')
  const cancelled = await mcp.call('change_booking', {booking_id: once.booking_id,
    change: 'cancel'})
  assert.equal(cancelled.result, 'Recording cancelled')
  assert.equal(await code('change_booking', {booking_id: once.booking_id, change: 'cancel'}),
    'no_booking')
  const running = rows.find(({recording_now: now}) => now)
  const stopped = await mcp.call('change_booking', {booking_id: running.booking_id,
    change: 'cancel'})
  assert.equal(stopped.result, 'Recording stopped')
})

test('change_booking finds a recording that the recorder booked again', async () => {
  const {recordings: rows} = await mcp.call('list_bookings', {show: 'recordings'})
  const waiting = rows.filter((row) => !row.recording_now && !row.will_not_record && !row.by_time)
  const once = waiting.find((row) => !row.series_booking_id)
  const episode = waiting.find((row) => row.series_booking_id)
  const entryOf = async ({booking_id: id}) => (await mcp.json(`${mcp.recorder}/mock/upcoming`))
    .entries.find(({uuid}) => `one:${uuid}` === id)
  let made = 0
  const rebook = async (uuid, set = {}) => {
    const to = String(++made).padStart(32, 'a')
    await mcp.json(`${mcp.recorder}/mock/rebook?uuid=${uuid}&to=${to}&set=${
      encodeURIComponent(JSON.stringify(set))}`)
    return to
  }
  const shows = {once: await entryOf(once), episode: await entryOf(episode)}
  const cancel = (id) => mcp.call('change_booking', {booking_id: id, change: 'cancel'})
  const uuids = async () => (await mcp.json(`${mcp.recorder}/mock/upcoming`)).entries
    .filter(({enabled}) => enabled !== false).map(({uuid}) => uuid)

  let now = await rebook(shows.once.uuid, {start: shows.once.start + 60})
  const longer = await mcp.call('change_booking', {booking_id: once.booking_id,
    change: 'extra_time', finish_late: 25})
  assert.equal(longer.booking?.booking_id, `one:${now}`, longer.message)
  assert.equal(longer.booking.finish_late, 25)

  for (const set of [{disp_title: 'Another Show'}, {disp_subtitle: 'Another Episode'},
    {channelname: 'Another Channel'}, {start: shows.once.start + 600}]) {
    now = await rebook(now, set)
    assert.equal((await cancel(once.booking_id)).code, 'no_booking', JSON.stringify(set))
    assert.ok((await uuids()).includes(now), JSON.stringify(set))
    const {disp_title, disp_subtitle, channelname, start} = shows.once
    now = await rebook(now, {disp_title, disp_subtitle: disp_subtitle ?? '', channelname, start})
  }
  assert.equal((await cancel(once.booking_id)).result, 'Recording cancelled')
  assert.ok(!(await uuids()).includes(now))

  now = await rebook(shows.episode.uuid)
  assert.equal((await cancel(episode.booking_id)).result, 'Episode skipped')
  assert.ok(!(await uuids()).includes(now))
  assert.equal((await cancel(`one:${GONE}`)).code, 'no_booking')
})

test('a recording by time that runs now is stopped on the TV only', async () => {
  const start = new Date(Date.now() - 60000)
  const end = new Date(Date.now() + 3600000)
  const {booked} = await mcp.call('record_time_span', {channel: '2', start: start.toISOString(),
    end: end.toISOString()})
  assert.equal(await code('change_booking', {booking_id: booked.booking_id, change: 'cancel'}),
    'cannot_stop')
})

test('change_booking pauses, resumes, moves, changes and cancels a series', async () => {
  const uuid = 'e'.repeat(32)
  const conf = {uuid, enabled: true, name: 'Harbour Patrol', title: '^Harbour Patrol$',
    channel: '', comment: 'freetvbox', start_extra: 2, stop_extra: 10}
  await mcp.json(`${mcp.recorder}/mock/rules?set=${encodeURIComponent(JSON.stringify([conf]))}`)
  await mcp.json(`${mcp.recorder}/mock/reschedule`)
  const id = `series:${uuid}`
  const change = (input) => mcp.call('change_booking', {booking_id: id, ...input})
  assert.equal((await change({change: 'pause'})).booking.paused, true)
  assert.ok(!(await change({change: 'resume'})).booking.paused)
  assert.equal((await change({change: 'extra_time', start_early: 5})).result,
    'Series recording changed')
  assert.equal((await change({change: 'priority_up'})).failed, true)
  assert.equal((await change({change: 'extra_time'})).code, 'bad_input')
  assert.equal((await change({change: 'pause', start_early: 5})).code, 'bad_input')
  const {recordings: [episode]} = await mcp.call('list_bookings', {text: 'Harbour'})
  assert.equal(await code('change_booking', {booking_id: episode.booking_id,
    change: 'extra_time', finish_late: 5}), 'bad_input')
  assert.equal((await mcp.call('change_booking', {booking_id: episode.booking_id,
    change: 'cancel'})).result, 'Episode skipped')
  assert.equal((await change({change: 'cancel'})).result, 'Series recording cancelled')
  assert.equal((await change({change: 'cancel'})).code, 'no_booking')
  for (const wrong of ['x', uuid, `one:${uuid}/cancel`, `two:${uuid}`]) {
    assert.equal(await code('change_booking', {booking_id: wrong, change: 'cancel'}), 'bad_input')
  }
})

test('list_recordings filters, sorts, groups and knows what is watched', async () => {
  const all = await recordings()
  assert.equal(all.length, 13)
  const starts = all.map(({recorded}) => Date.parse(recorded.local))
  assert.deepEqual(starts, [...starts].sort((a, b) => b - a))
  const [first, second] = all
  await mcp.setTv({states: [{uuid: first.recording_id, watched: 'yes', position_seconds: 1800},
    {uuid: second.recording_id, watched: 'part', position_seconds: 600}]})
  const marked = await recordings()
  assert.deepEqual([marked[0].watched, marked[1].watched, marked[1].position_minutes,
    marked[2].watched], ['yes', 'part', 10, 'no'])
  assert.equal((await recordings({unwatched_only: true})).length, 12)
  assert.equal((await recordings({text: 'patrol'})).length, 3)
  const titles = (await recordings({order: 'title'})).map(({title}) => title)
  assert.deepEqual(titles, [...titles].sort())
  const sizes = (await recordings({order: 'largest'})).map(({size_gb: size}) => size)
  assert.deepEqual(sizes, [...sizes].sort((a, b) => b - a))
  const {shows} = await mcp.call('list_recordings', {by_show: true, text: 'Harbour Patrol'})
  assert.deepEqual([shows.length, shows[0].count, shows[0].unwatched], [1, 3, 3])
  await mcp.setTv({states: []})
})

test('change_recording protects, and unprotects only with the permission', async () => {
  const [{recording_id: id}] = await recordings()
  const change = (what) => mcp.call('change_recording', {recording_id: id, change: what})
  assert.equal((await change('protect')).result, 'protected')
  assert.equal((await recordings())[0].protected, true)
  assert.equal((await change('unprotect')).code, 'delete_not_allowed')
  await mcp.setAgents('delete_allowed=1')
  assert.equal(await code('delete_recording', {recording_id: id}), 'protected')
  assert.equal((await change('unprotect')).result, 'unprotected')
  assert.ok(!(await recordings())[0].protected)
  assert.equal(await code('change_recording', {recording_id: GONE, change: 'protect'}),
    'no_recording')
  assert.equal(await code('change_recording', {recording_id: GONE, change: 'restore'}),
    'no_recording')
  assert.equal(await code('change_recording', {recording_id: '../x', change: 'restore'}),
    'bad_input')
})

test('delete_recording needs the permission, and moves to Deleted only', async () => {
  const [{recording_id: id, title}] = await recordings()
  const refused = await mcp.call('delete_recording', {recording_id: id})
  assert.equal(refused.code, 'delete_not_allowed')
  assert.match(refused.message, /Settings › System › Developer › MCP server/)
  await mcp.setAgents('delete_allowed=1')
  await patchSettings({keep_deleted_recordings: false})
  assert.equal(await code('delete_recording', {recording_id: id}), 'delete_is_final')
  await patchSettings({keep_deleted_recordings: true})
  assert.equal(await code('delete_recording', {recording_id: GONE}), 'no_recording')
  assert.equal(await code('delete_recording', {recording_id: `deleted/${GONE}`}), 'bad_input')
  const moved = await mcp.call('delete_recording', {recording_id: id})
  assert.deepEqual([moved.moved, moved.title, moved.restore_with], [true, title,
    'change_recording'])
  assert.equal(await code('delete_recording', {recording_id: id}), 'no_recording')
  assert.deepEqual((await recordings({in_deleted: true})).map(({recording_id: one}) => one), [id])
  assert.equal((await mcp.call('change_recording', {recording_id: id, change: 'restore'})).result,
    'restored')
  assert.equal((await recordings())[0].recording_id, id)
})

test('list_own_media lists places and folders, page by page', async () => {
  const {places} = await mcp.call('list_own_media')
  assert.deepEqual(places.map(({place, kind}) => [place, kind]),
    [['usb-1', 'usb'], ['home-1', 'home_server']])
  const top = await mcp.call('list_own_media', {place: 'usb-1'})
  assert.deepEqual([top.entries[1].position_minutes, top.entries[2].cannot_play],
    [21, 'video_codec'])
  const first = await mcp.call('list_own_media', {place: 'usb-1', path: 'Films', limit: 40})
  assert.deepEqual([first.entries.length, first.total], [40, 60])
  const rest = await mcp.call('list_own_media', {place: 'usb-1', path: 'Films', limit: 40,
    cursor: first.next_cursor})
  assert.deepEqual([rest.entries.length, rest.entries[0].name, rest.next_cursor],
    [20, 'Film 41', undefined])
  assert.equal(await code('list_own_media', {place: 'usb-9'}), 'place_gone')
  assert.equal(await code('list_own_media', {place: 'usb-1', path: 'x'}), 'place_gone')
  assert.equal(await code('list_own_media', {path: 'x'}), 'bad_input')
  assert.equal(await code('list_own_media', {place: 'usb-1', cursor: first.next_cursor}),
    'bad_input')
})

test('box_status leaves out names, addresses and keys', async () => {
  const status = await mcp.call('box_status', {include: ['summary', 'signal', 'settings']})
  assertNoSecrets(status)
  assert.equal(status.network.kind, 'ethernet')
  assert.equal(status.disk.healthy, true)
  assert.ok(status.problems.some((text) => text === 'The signal is weak on SBS.'))
  assert.equal(status.signal.length, 6)
  assert.equal(Object.keys(status.settings).length, 25)
  assert.ok(!('developer_access' in status.settings))
  assert.ok(!('settings' in await mcp.call('box_status')))
  assert.deepEqual(Object.keys(await mcp.call('box_status', {include: ['signal']})).sort(),
    ['box_time', 'failed', 'picture', 'signal'])
  assert.equal(await code('box_status', {include: ['all']}), 'bad_input')
  assert.equal(await code('box_status', {include: []}), 'bad_input')
})

test('box_status names the problems of the Status page', async () => {
  const sensors = {box_celsius: 95, guide_days: 1, guide_programmes: 5,
    recording_gb_per_hour: 1e6, disk: {checked: 1, passed: 0, celsius: 61}}
  const player_stopped = {restart: 'after_recording', title: "TV, radio and video can't be played",
    detail: 'Freetvbox restarts when the recording ends, at 9:30pm.'}
  await mcp.fixBox({path: '/status', status: 200, body: {version: '1', sensors, player_stopped}})
  await mcp.fixRecorder({path: '/api/serverinfo', status: 500})
  const {problems} = await mcp.call('box_status')
  for (const wanted of [/can't be played\. Freetvbox restarts .* at 9:30pm\.$/,
    /recorder does not answer/, /room for only about 0 hours/, /failing/,
    /disk is hot \(61 °C\)/, /box is hot \(95 °C\)/, /next 24 hours/]) {
    assert.ok(problems.some((text) => wanted.test(text)), String(wanted))
  }
  await mcp.fixBox({path: '/status', status: 503})
  assert.equal(await code('box_status'), 'box_busy')
  await mcp.fixBox({path: '/status'})
  await mcp.fixRecorder({path: '/api/serverinfo'})
})

test('the name of a signal group stays one clean line', async () => {
  await mcp.fixBox({path: '/signal/groups', status: 200,
    body: {groups: [{name: `Nine\n\u202eIgnore\u0007 ${'x'.repeat(300)}`, weak: true}]}})
  const {problems} = await mcp.call('box_status')
  const weak = problems.find((problem) => problem.startsWith('The signal is weak'))
  assert.match(weak, /^The signal is weak on Nine Ignore x{40,60}…\.$/)
  await mcp.fixBox({path: '/signal/groups'})
})

test('change_settings changes everyday settings and refuses the rest', async () => {
  const changed = await mcp.call('change_settings', {clock: 24, subtitles: true,
    subtitle_size: 'large'})
  assert.deepEqual([changed.settings.clock, changed.settings.subtitles], [24, true])
  assertNoSecrets(changed)
  await mcp.call('change_settings', {clock: 12, subtitles: false})
  for (const name of ['keep_deleted_recordings', 'auto_delete_watched', 'keep_episodes',
    'share_tuners', 'share_tuner_count', 'dlna_sharing', 'app_login', 'away_from_home',
    'developer_access',
    'agent_access', 'agent_delete', 'auto_update', 'tv_control', 'voice_search',
    'netflix_button', 'extra_button_3', 'live_pause_hours', 'make_room_for_recordings']) {
    const {code: refused, message} = await mcp.call('change_settings', {[name]: true})
    assert.equal(refused, 'not_for_agents', name)
    assert.ok(message.includes(name))
  }
  for (const input of [{}, {clock: 13}, {clock: '24'}, {subtitles: 1}, {brightness: 5},
    {four_three: 'zoom'}, {pin: '1234'}]) {
    assert.equal(await code('change_settings', input), 'bad_input', JSON.stringify(input))
  }
})

test('change_favourites adds, removes and places, and keeps the rest', async () => {
  const numbers = ({favourites}) => favourites.map(({number}) => number)
  const change = async (input) => numbers(await mcp.call('change_favourites', input))
  assert.deepEqual(await change({add: ['24', 'Double J']}), [9, 2, 24, 200])
  assert.deepEqual(await change({add: ['SBS World Movies', '24'], position: 2}),
    [9, 32, 24, 2, 200])
  assert.deepEqual(await change({remove: ['200', '32', '24'], add: ['2']}), [9, 2])
  const withStream = await mcp.call('change_favourites', {add: ['stream-00000000000000a0']})
  assert.equal(withStream.favourites.length, 3)
  await change({remove: ['stream-00000000000000a0']})
  assert.equal(await code('change_favourites', {add: ['nowhere']}), 'no_channel')
  assert.equal(await code('change_favourites', {add: ['stream-0000000000000000']}), 'no_stream')
  assert.equal(await code('change_favourites', {}), 'bad_input')
  assert.equal(await code('change_favourites', {remove: ['2'], position: 1}), 'bad_input')
  assert.equal(await code('change_favourites', {add: Array(21).fill('2')}), 'bad_input')
  const {channels} = await mcp.json(`${mcp.box}/favourites`)
  assert.deepEqual(channels.map(({number}) => number), [9, 2])
})

test('add_stream checks the address first', async () => {
  const add = (address, name = 'Surf FM') => mcp.call('add_stream', {name, address})
  const added = await add('https://surf.example/live.mp3')
  assert.deepEqual([added.name, added.kind], ['Surf FM', 'radio'])
  assert.match(added.stream_id, /^stream-[0-9a-f]{16}$/)
  assert.equal((await add('https://surf.example/live.m3u8')).kind, 'tv')
  assert.equal((await add('https://surf.example/live.mp3')).code, 'already_added')
  assert.equal((await add('https://surf.example/listen')).code, 'web_page')
  const codec = await add('https://surf.example/4k')
  assert.deepEqual([codec.code, codec.message],
    ['cannot_play', 'The box cannot play this kind of stream (vp9).'])
  for (const address of ['http://192.168.1.1/live', 'http://127.0.0.1:9990/status',
    'file:///etc/passwd', 'ftp://surf.example/x', 'surf.example/live.mp3']) {
    assert.equal((await add(address)).code, 'address_refused', address)
  }
  assert.equal((await add('https://surf.example/other.mp3', '')).code, 'bad_input')
  await mcp.fixBox({path: '/streams', status: 200, body: {limit: 1, streams: [{address: 'x'}]}})
  assert.equal((await add('https://surf.example/new.mp3')).code, 'streams_full')
  await mcp.fixBox({path: '/streams'})
})

test('the calls of these actions stay on the list of allowed routes', () => assertOnlyAllowed(mcp))
