import fs from 'node:fs'
import http from 'node:http'
import {createAgentTv} from './mock-agent-tv.mjs'
import {createAgents} from './mock-agents.mjs'
import {createAnswers} from './mock-answers.mjs'
import {createStreams} from './mock-streams.mjs'

const TVHEADEND_PORT = Number(process.env.MOCK_TVHEADEND_PORT || 29981)
const FREETVBOXD_PORT = Number(process.env.MOCK_FREETVBOXD_PORT || 29990)
const HOUR = 60 * 60
const GUIDE_DAYS = 8

const CHANNELS = [
  [2, 'ABC TV', 'sd'], [3, 'SBS ONE', 'sd'], [7, '7 Sydney', 'sd'], [9, '9HD Sydney', 'hd'],
  [10, '10 HD', 'hd'], [11, '10 Comedy', 'sd'], [20, 'ABC TV HD', 'hd'], [22, 'ABC Family', 'sd'],
  [24, 'ABC News', 'sd'], [30, 'SBS ONE HD', 'hd'], [32, 'SBS World Movies', 'sd'],
  [72, '7two Sydney', 'sd'], [74, '7mate Sydney', 'sd'], [92, '9Gem HD Sydney', 'hd'],
]

const EXTRA_CHANNEL_START = 100
const LARGE_LIBRARY_SIZE = 600

const extraChannels = (count) => Array.from({length: Math.max(0, count - CHANNELS.length)},
  (_, index) => [EXTRA_CHANNEL_START + index, `Extra ${EXTRA_CHANNEL_START + index}`,
    index % 2 ? 'hd' : 'sd'])

CHANNELS.push(...extraChannels(Number(process.env.MOCK_CHANNELS || 0)))

const SHOWS = [
  ['The Evening News', 'National and world news, sport and weather.', 30],
  ['Harbour Patrol', 'The crew answers a late call from a stranded ferry.', 60],
  ['Coastal Kitchen', 'A seafood feast cooked over coals on a rocky point.', 30],
  ['Backyard Builders', 'Two teams turn a sloped yard into a family garden.', 60],
  ['Mystery at Wattle Creek', 'A missing letter points to an old family feud.', 90],
  ['Morning Market', 'Business and market news from Australia and abroad.', 30],
  ['Desert Wings', 'Flying doctors cross the outback to reach a remote station.', 60],
  ['Quiz Night Live', 'Three contestants race the clock for the jackpot.', 30],
  ['Saturday Film: The Long Road',
    'Two brothers drive across the Nullarbor to settle an old score.', 120],
  ['Garden Life', 'Planting natives that survive a hot summer.', 30],
  ['World Football Highlights', 'Goals and talking points from the weekend.', 60],
  ['Little Explorers', 'The friends build a raft to cross the creek.', 30],
]

const uuidFor = (text) => {
  let hash = 0n
  for (const char of text) hash = (hash * 131n + BigInt(char.codePointAt(0))) % (2n ** 128n)
  return hash.toString(16).padStart(32, '0').slice(-32)
}

const tagUuids = {tv: uuidFor('tag-tv'), hd: uuidFor('tag-hd'), sd: uuidFor('tag-sd'),
  radio: uuidFor('tag-radio')}

const RADIO_STATIONS = [[28, 'triple j'], [29, 'triple j Unearthed', 'no guide'], [200, 'Double J']]

const channels = [
  ...CHANNELS.map(([number, name, definition]) => ({
    uuid: uuidFor(`channel-${number}`), enabled: true, number, name,
    tags: [tagUuids.tv, tagUuids[definition]], services: [],
  })),
  ...RADIO_STATIONS.map(([number, name, guide]) => ({
    uuid: uuidFor(`channel-${number}`), enabled: true, number, name,
    tags: [tagUuids.radio], services: [], noGuide: guide === 'no guide',
  })),
]

const JUST_CHANGED_SECONDS = 20
const startOfHour = (seconds) => seconds - (seconds % HOUR)

const buildEvents = () => {
  const now = Math.floor(Date.now() / 1000)
  const first = process.env.MOCK_NEXT_CHANGE === 'late'
    ? now - 3 * HOUR - JUST_CHANGED_SECONDS
    : startOfHour(now) - 3 * HOUR
  const last = first + GUIDE_DAYS * 24 * HOUR
  const events = []
  let eventId = 1000
  channels.forEach((channel, channelIndex) => {
    if (channel.noGuide) return
    let start = first - (channelIndex % 3) * 10 * 60
    let showIndex = channelIndex
    let episode = 1
    while (start < last) {
      const [title, synopsis, minutes] = SHOWS[showIndex % SHOWS.length]
      const stop = start + minutes * 60
      events.push({
        eventId: eventId++, channelName: channel.name, channelUuid: channel.uuid,
        channelNumber: String(channel.number), start, stop, title, subtitle: synopsis,
        description: `${synopsis} Part of the ${title} series, shown in full on Freetvbox.`,
        episodeOnscreen: minutes <= 60 ? `S2 E${episode}` : '',
        episodeUri: `crid://mock/${uuidFor(title + start)}`,
      })
      start = stop
      showIndex += minutes >= 90 ? 2 : 1
      episode++
    }
  })
  return events
}

const WORD_COUNTS = {Regatta: 100, Lantern: 101, Comet: 3}

const addWordMatches = (list) => {
  const now = Math.floor(Date.now() / 1000)
  const seen = new Set()
  const free = list.filter(({start, channelNumber}) => start > now && start < now + 6 * 24 * HOUR &&
    !RADIO_STATIONS.some(([number]) => String(number) === channelNumber) &&
    !seen.has(start) && seen.add(start))
  const take = () => free.shift()
  for (const [word, count] of Object.entries(WORD_COUNTS)) {
    for (let index = 1; index <= count; index++) take().title = `${word} ${index}`
  }
  for (let index = 1; index <= 98; index++) {
    const event = take()
    Object.assign(event, {title: `Night Sky ${index}`, subtitle: 'A comet passes the Earth.'})
  }
  return list
}

const guideEvents = () => {
  if (process.env.MOCK_GUIDE === 'none') return []
  if (process.env.MOCK_GUIDE === 'loading') {
    return buildEvents().filter(({channelNumber}) => channelNumber === '2')
  }
  return process.env.MOCK_WORDS === 'on' ? addWordMatches(buildEvents()) : buildEvents()
}

const events = guideEvents()
const configUuid = uuidFor('config-default')
const upcoming = []
const stopping = []
let refusesStopping = false
const rules = []
const finished = []
const priority = []
const clashes = {clashes: [], entries: []}

const eventById = (id) => events.find((event) => event.eventId === Number(id))

const entryFor = (event, extra = {}) => ({
  uuid: uuidFor(`entry-${event.eventId}-${Math.random()}`), enabled: true, broadcast: event.eventId,
  disp_title: event.title, disp_subtitle: event.subtitle, channel: event.channelUuid,
  channelname: event.channelName, start: event.start, stop: event.stop, autorec: '',
  sched_status: 'scheduled', duplicate: 0, start_extra: 2, stop_extra: 10, ...extra,
})

const replaced = new Map()
const newIds = {on: process.env.MOCK_NEW_IDS === 'on', last: 900000}

const renumberEvents = () => {
  const held = new Set([...upcoming, ...finished].map((entry) => entry.broadcast))
  const numbers = new Map()
  for (const event of events) {
    const id = ++newIds.last
    if (held.has(event.eventId)) {
      numbers.set(event.eventId, id)
      replaced.set(event.eventId, {...event})
    }
    event.eventId = id
  }
  for (const entry of upcoming) {
    if (entry.sched_status !== 'scheduled' || !numbers.has(entry.broadcast)) continue
    entry.broadcast = numbers.get(entry.broadcast)
    if (entry.autorec) entry.uuid = uuidFor(`entry-${entry.broadcast}`)
  }
}

const loadEvent = (id) => {
  const event = eventById(id)
  const isHeld = [...upcoming, ...finished].some(({broadcast}) => broadcast === Number(id))
  if (!event && replaced.has(Number(id)) && isHeld) {
    console.error(`TVHEADEND CRASHED on the replaced event ${id}`)
    process.exit(139)
  }
  return gridOf([event].filter(Boolean))
}

const scheduleOnce = (event) => {
  if (!event) return null
  const known = upcoming.find((entry) => entry.broadcast === event.eventId ||
    (entry.channel === event.channelUuid && entry.start === event.start))
  if (known) return null
  const entry = entryFor(event)
  upcoming.push(entry)
  return entry
}

const matchesRule = (rule, event) => (!rule.channel || event.channelUuid === rule.channel) &&
  textsOf(event, rule.fulltext).some((text) => new RegExp(rule.title, 'i').test(text))

const textsOf = (event, fulltext) => (fulltext
  ? [event.title, event.subtitle, event.description] : [event.title])

const spawnEpisodes = (rule) => {
  const now = Math.floor(Date.now() / 1000)
  events.filter((event) => event.stop > now && matchesRule(rule, event)).slice(0, 6)
    .filter((event) => !upcoming.some((entry) => entry.broadcast === event.eventId))
    .forEach((event) => upcoming.push(entryFor(event, {autorec: rule.uuid})))
}

const createRule = (conf) => {
  const rule = {uuid: uuidFor(`rule-${conf.name}-${conf.channel}`), enabled: true, ...conf}
  rules.push(rule)
  spawnEpisodes(rule)
  return rule
}

const purgeEpisodes = (rule) => {
  for (let at = upcoming.length - 1; at >= 0; at--) {
    if (upcoming[at].autorec !== rule.uuid) continue
    if (upcoming[at].sched_status === 'recording') upcoming[at].autorec = ''
    else upcoming.splice(at, 1)
  }
}

const applyRuleSwitch = (rule, node) => {
  if (!('enabled' in node)) return
  if (node.enabled === false) purgeEpisodes(rule)
  else spawnEpisodes(rule)
}

const FINISHED_EPISODES = ['S2 E3', 'Season 2.Episode 4', '']
const FINISHED_SUBTITLES = ['', 'Guest Bedroom', '']

const seedState = () => {
  const now = Math.floor(Date.now() / 1000)
  const onAir = events.find((event) => event.channelNumber === '9' && event.start <= now &&
    event.stop > now)
  if (process.env.MOCK_RECORDING !== 'none') {
    upcoming.push(entryFor(onAir, {sched_status: 'recording', start_extra: 0}))
  }
  const later = events.filter((event) => event.start > now + 2 * HOUR)
  scheduleOnce(later.find((event) => event.title.startsWith('Saturday Film')))
  scheduleOnce(later.find((event) => event.title === 'Desert Wings'))
  const harbour = later.find((event) => event.title === 'Harbour Patrol')
  const harbourRule = createRule({name: harbour.title, title: `^${harbour.title}( ?[-:(].*)?$`,
    channel: harbour.channelUuid,
    record: 14, start_extra: 2, stop_extra: 10, comment: 'freetvbox'})
  createRule({name: 'Bluey', title: '^Bluey( ?[-:(].*)?$', channel: '', record: 14,
    start_extra: 2, stop_extra: 10, comment: 'freetvbox watch'})
  seedClash(later, harbourRule)
  const finishedTitles = ['Coastal Kitchen', 'The Evening News', 'Garden Life']
  finishedTitles.forEach((title, index) => {
    const start = now - (index + 1) * 26 * HOUR
    finished.push({uuid: uuidFor(`finished-${title}`), disp_title: title,
      disp_subtitle: FINISHED_SUBTITLES[index], episode_disp: FINISHED_EPISODES[index],
      disp_description: '', channelname: CHANNELS[index][1], start, stop: start + 1800,
      duration: 1800, filesize: 1.2e9 + index * 3e8, errors: 0, data_errors: 0,
      filename: index < 2
        ? `/recordings/${title}.ts`
        : `/recordings/Imported/${title} - S01E02 - 2026-01-05.ts`})
  })
  if (process.env.MOCK_LIBRARY === 'full') seedLibrary(now)
  if (process.env.MOCK_DAMAGED) {
    finished.filter((_, index) => index % 4 === 0).forEach((entry) => { entry.data_errors = 9000 })
  }
  if (process.env.MOCK_LIBRARY === 'large') seedLargeLibrary(now)
}

const LIBRARY = [
  ['Harbour Patrol', 'Storm Season', 'S3 E7', 2, 3600],
  ['Harbour Patrol', 'The Night Ferry', 'S3 E6', 9, 3600],
  ['Harbour Patrol', 'Lost at the Heads', 'S3 E5', 20, 3600],
  ['Saturday Film: The Long Road', '', '', 7, 7200],
  ['Backyard Builders', 'The Sloping Block', 'S5 E2', 10, 3600],
  ['Backyard Builders', 'Deck Wars', 'S5 E1', 30, 3600],
  ['Little Explorers', 'The Raft', 'S1 E12', 22, 1800],
  ['Mystery at Wattle Creek', 'The Missing Letter', 'S1 E1', 3, 5400],
  ['Desert Wings', 'Flood Run', 'S2 E9', 72, 3600],
]

const seedLibrary = (now) => LIBRARY.forEach(([title, subtitle, episode, number, length], index) => {
  const start = now - (index + 4) * 30 * HOUR
  finished.push({uuid: uuidFor(`library-${index}`), disp_title: title, disp_subtitle: subtitle,
    episode_disp: episode, disp_description: '',
    channelname: CHANNELS.find(([channel]) => channel === number)[1], start, stop: start + length,
    duration: length, filesize: length * 7.5e5, errors: 0, data_errors: 0,
    filename: `/recordings/${title} - ${index}.ts`})
})

const seedLargeLibrary = (now) => {
  for (let index = 0; index < LARGE_LIBRARY_SIZE; index++) {
    const [title, synopsis, minutes] = SHOWS[index % SHOWS.length]
    const start = now - (index + 2) * 5 * HOUR
    finished.push({uuid: uuidFor(`large-${index}`), disp_title: title,
      disp_subtitle: synopsis, episode_disp: `S${1 + (index % 4)} E${1 + index}`,
      disp_description: '', channelname: CHANNELS[index % CHANNELS.length][1], start,
      stop: start + minutes * 60, duration: minutes * 60, filesize: minutes * 45e6,
      errors: 0, data_errors: 0,
      filename: `/recordings/${title} - large ${index}.ts`})
  }
}

const hourlyTemperatures = (base, swing) => Array.from({length: 24}, (_, hour) =>
  Math.round(base + swing * Math.sin((hour / 24) * 2 * Math.PI)))

const mockSensors = () => ({signal_percent: [86, 0, 0, 0], quality_percent: [100, 0, 0, 0],
  recording_gb_per_hour: 2.7, recordings: finished.length,
  disk: {checked: 1, passed: 1, hours: 4120, power_cycles: 312, worn_sectors: 0,
    new_link_errors: 0, link_resets: 0, celsius: 52, model: 'ST1000LM035'},
  box_celsius: 58, guide_programmes: events.length, guide_days: 7.9,
  tv: {connected: 1, lines: 1080, hertz: 50, name: 'Panasonic TV', model: 'TH-55'},
  uptime_seconds: 3 * 24 * HOUR + 5 * HOUR,
  temperatures: {hours_with_data: 24, disk_hourly: hourlyTemperatures(50, 3),
    box_hourly: hourlyTemperatures(58, 4)}})

const seedClash = (later, harbourRule) => {
  const skipped = entryFor(later.find((event) => event.channelNumber === '7'), {enabled: false})
  upcoming.push(skipped)
  priority.push({id: 'one-offs', title: 'One-off recordings'},
    {id: harbourRule.uuid, title: harbourRule.name})
  clashes.clashes.push({start: skipped.start, stop: skipped.stop, tuners: 4, networks: [
    {name: 'ABC', shows: 'The Evening News', skipped: false},
    {name: 'Seven', shows: skipped.disp_title, skipped: true},
  ]})
  clashes.entries.push({uuid: skipped.uuid, clash: 0, skipped: true})
}

const skipForClash = (uuid) => {
  const entry = upcoming.find((item) => item.uuid === uuid)
  entry.enabled = false
  clashes.entries.push({uuid, clash: 0, skipped: true})
  return entry
}

const endClash = () => {
  for (const {uuid, skipped} of clashes.entries.splice(0)) {
    const entry = upcoming.find((item) => item.uuid === uuid)
    if (skipped && entry) entry.enabled = true
  }
  clashes.clashes.length = 0
  return {entries: upcoming}
}

const forgetClash = (uuid) => {
  clashes.entries = clashes.entries.filter((entry) => entry.uuid !== uuid)
}

const movePriority = (params) => {
  const from = priority.findIndex((item) => item.id === params.get('id'))
  const to = from + Number(params.get('step'))
  if (from < 0 || to < 0 || to >= priority.length) return null
  priority.splice(to, 0, ...priority.splice(from, 1))
  return {moved: true}
}

const shownChannels = () => (process.env.MOCK_CHANNELS === 'none' ? [] : channels)

const gridOf = (entries) => ({entries, total: entries.length, totalCount: entries.length})

const shownEvents = () => process.env.MOCK_GUIDE === 'spaces'
  ? events.map((event) => ({...event, title: ` ${event.title}  `}))
  : events

const filteredEvents = (params) => {
  const filters = JSON.parse(params.get('filter') || '[]')
  const passes = (event) => filters.every(({field, value, comparison}) =>
    comparison === 'gt' ? event[field] > value : event[field] < value)
  const channel = params.get('channel')
  const title = params.get('title') ? new RegExp(params.get('title'), 'i') : null
  return shownEvents().filter((event) => passes(event) &&
    (!channel || event.channelUuid === channel) && (!title ||
      textsOf(event, params.get('fulltext') === '1').some((text) => title.test(text))))
    .sort((a, b) => a.start - b.start)
}

const eventGrid = (params) => {
  if (newIds.on) renumberEvents()
  const found = filteredEvents(params)
  return {...gridOf(found.slice(0, Number(params.get('limit') || 50))), totalCount: found.length}
}

const failures = {path: '', after: 0, restart: false}
const startBefore = {path: ''}
const CRASHING_ROUTE = /^\/api\/dvr\/entry\/(cancel|remove)$/

const startsNow = (path, uuid) => {
  if (path !== startBefore.path) return
  startBefore.path = ''
  const entry = upcoming.find((item) => item.uuid === uuid)
  if (entry?.enabled) entry.sched_status = 'recording'
}

const abortRecording = (entry) => {
  upcoming.splice(upcoming.indexOf(entry), 1)
  finished.push({...entry, sched_status: 'completedError', duration: 5, filesize: 4e6, errors: 0,
    data_errors: 0, filename: `/recordings/${entry.disp_title}.ts`})
}

const failsNow = (path) => path === failures.path && failures.after-- <= 0

const tvheadendGet = (path, params) => {
  if (path === '/mock/fail') {
    Object.assign(failures, {path: params.get('path') || '', after: Number(params.get('after') || 0)})
    return failures
  }
  if (path === '/mock/event') {
    const {id, ...changes} = Object.fromEntries(params)
    return Object.assign(eventById(id), JSON.parse(changes.set))
  }
  if (path === '/mock/finished') {
    return Object.assign(finished.find(({uuid}) => uuid === params.get('uuid')),
      JSON.parse(params.get('set')))
  }
  if (path === '/mock/start-before') {
    return Object.assign(startBefore, {path: params.get('path') || ''})
  }
  if (path === '/mock/reschedule') {
    rules.filter((rule) => rule.enabled).forEach(spawnEpisodes)
    return gridOf(upcoming)
  }
  if (path === '/mock/rebook') {
    const entry = upcoming.find(({uuid}) => uuid === params.get('uuid'))
    const set = JSON.parse(params.get('set') || '{}')
    return entry ? Object.assign(entry, {uuid: params.get('to'), ...set}) : null
  }
  if (path === '/mock/rules') {
    const many = Array.from({length: Number(params.get('many') || 0)}, (_, index) => ({
      uuid: uuidFor(`many-${index}`), enabled: true, name: `Show ${index}`,
      title: `^Show ${index}( ?[-:(].*)?$`, channel: '', comment: 'freetvbox'}))
    rules.splice(0, rules.length, ...many, ...JSON.parse(params.get('set') || '[]'))
    return gridOf(rules)
  }
  if (path === '/api/serverinfo') return {sw_version: '4.3-mock', api_version: 19}
  if (path === '/api/channel/grid') return gridOf(shownChannels())
  if (path === '/api/channeltag/grid') {
    return gridOf([['TV channels', tagUuids.tv], ['HDTV', tagUuids.hd], ['SDTV', tagUuids.sd],
      ['Radio channels', tagUuids.radio]].map(([name, uuid]) => ({name, uuid, enabled: true})))
  }
  if (path === '/api/epg/events/grid') return eventGrid(params)
  if (path === '/api/epg/events/load') return loadEvent(params.get('eventId'))
  if (path === '/mock/new-ids') return Object.assign(newIds, {on: params.get('on') === '1'})
  if (path === '/api/dvr/entry/grid') return gridOf([...upcoming, ...finished])
  if (path === '/api/dvr/entry/grid_upcoming') {
    return gridOf([...upcoming].sort((a, b) => a.start - b.start))
  }
  if (path === '/api/dvr/entry/grid_finished') {
    return gridOf(process.env.MOCK_LIBRARY === 'none' ? [] : finished)
  }
  if (path === '/api/dvr/autorec/grid') return gridOf(rules)
  if (path === '/mock/upcoming') return gridOf(upcoming)
  if (path === '/api/dvr/config/grid') return gridOf([{uuid: configUuid, name: ''}])
  return null
}

const tvheadendPost = (path, form) => {
  if (failsNow(path)) return null
  const uuid = form.get('uuid')
  if (CRASHING_ROUTE.test(path)) {
    console.error(`TVHEADEND CRASHED ${path}`)
    process.exit(139)
  }
  startsNow(path, uuid ?? JSON.parse(form.get('node') || '{}').uuid)
  const removeEntry = () => upcoming.splice(upcoming.findIndex((entry) => entry.uuid === uuid), 1)
  if (path === '/api/dvr/entry/create_by_event') {
    if (form.get('config_uuid') !== configUuid) return null
    const made = scheduleOnce(eventById(form.get('event_id')))
    return made ? {uuid: [made.uuid]} : {}
  }
  if (path === '/api/dvr/autorec/create') {
    return {uuid: createRule(JSON.parse(form.get('conf'))).uuid}
  }
  if (path === '/api/idnode/save') {
    const node = JSON.parse(form.get('node'))
    const target = [...upcoming, ...rules, ...finished].find((item) => item.uuid === node.uuid)
    if (!target) return null
    Object.assign(target, node)
    if (rules.includes(target)) applyRuleSwitch(target, node)
    if (upcoming.includes(target) && node.enabled === false &&
      target.sched_status === 'recording') abortRecording(target)
    return {}
  }
  if (path === '/api/idnode/delete' && finished.some((entry) => entry.uuid === uuid)) {
    finished.splice(finished.findIndex((entry) => entry.uuid === uuid), 1)
    return {}
  }
  if (path === '/api/idnode/delete' && upcoming.some((entry) => entry.uuid === uuid)) {
    removeEntry()
    return {}
  }
  if (path === '/api/idnode/delete') {
    const index = rules.findIndex((rule) => rule.uuid === uuid)
    if (index < 0) return null
    rules.splice(index, 1)
    for (let at = upcoming.length - 1; at >= 0; at--) {
      if (upcoming[at].autorec === uuid) upcoming.splice(at, 1)
    }
    return {}
  }
  if (path === '/api/dvr/entry/stop') {
    const entry = upcoming.find((item) => item.uuid === uuid)
    if (!entry) return null
    if (entry.sched_status === 'recording') abortRecording(entry)
    return {}
  }
  return null
}

let shownPin = ''
let hiddenChannelUuids = []
let playingSystem = process.env.MOCK_GAME || ''

const freetvboxdGet = (path, params) => {
  if (path === '/status') {
    return {product: 'freetvboxd', version: '0.26.0-mock', tuners: [1, 2, 3, 4].map((tuner) => ({
      tuner, state: tuner === 1 ? 'streaming' : 'idle', frequency: 184500000})),
    developer: {enabled: false, ready: true, applied: true, keys: 0},
    tailnet: process.env.MOCK_AWAY === 'on'
      ? {state: 'on', name: 'freetvbox-1a2b', account: 'you@example.com', address: '100.101.102.103'}
      : {state: 'off'},
    sensors: mockSensors(),
    settings: {channel_filter: process.env.MOCK_CHANNEL_FILTER || 'all',
      clock: process.env.MOCK_CLOCK || '12', start_early: 2, finish_late: 10, keep_episodes: 0,
      watch_channels: process.env.MOCK_WATCH_CHANNELS || 'both',
      favourites_only: mockSettings.favourites_only,
      favourites_only_radio: mockSettings.favourites_only_radio},
    game: playingSystem ? {system: playingSystem, paused: false} : null}
  }
  if (path === '/channels/hidden') return {channels: hiddenChannelUuids}
  if (path === '/mock/hide') {
    hiddenChannelUuids = (params.get('uuids') || '').split(',').filter(Boolean)
    return {channels: hiddenChannelUuids}
  }
  if (path === '/network') {
    const links = process.env.MOCK_ADDRESSES === 'on' ? {
      ethernet: {address: '192.168.1.60', fixed: '192.168.1.60', uses_fixed: true},
      wifi: {address: '192.168.1.51', fixed: '', uses_fixed: false}} : {}
    return {kind: 'ethernet', address: '127.0.0.1', ...links}
  }
  if (path === '/text') return textField
  if (path === '/developer') return {enabled: false, ready: true, keys: []}
  if (path === '/pair/show') shownPin = params.get('pin') || ''
  if (path === '/pair/hide') shownPin = ''
  if (path === '/mock/pin') return {pin: shownPin}
  if (path.startsWith('/key/')) {
    console.log(`KEY ${path.slice(5)}`)
    return {ok: true}
  }
  if (path === '/mock/game') {
    playingSystem = params.get('system') || ''
    return {system: playingSystem}
  }
  if (path.startsWith('/pair/')) return {ok: true}
  if (path === '/schedule/clashes') return {order: priority, ...clashes}
  if (path === '/schedule/priority') return movePriority(params)
  if (path === '/schedule/stopping') {
    if (refusesStopping) return null
    stopping.push(params.get('uuid'))
    forgetClash(params.get('uuid'))
    return {noted: true}
  }
  if (path === '/mock/stopping') {
    refusesStopping = params.get('refuse') === '1'
    return {stopping}
  }
  if (path === '/mock/skip-for-clash') return skipForClash(params.get('uuid'))
  if (path === '/mock/end-clash') return endClash()
  if (path === '/refresh/schedule') {
    console.log('REFRESH /refresh/schedule')
    return {refreshing: true}
  }
  return null
}

const readBody = async (request) => {
  const chunks = []
  for await (const chunk of request) chunks.push(chunk)
  return Buffer.concat(chunks).toString()
}

const send = (response, body) => {
  response.writeHead(body ? 200 : 404, {'Content-Type': 'application/json'})
  response.end(JSON.stringify(body || {error: 'not found'}))
}

const PACKET = Buffer.alloc(188 * 7, 0xff).fill(0x47, 0, 1)
const liveStreams = new Set()
const streamProfiles = []
const streamFile = process.env.MOCK_STREAM_FILE
  ? fs.readFileSync(process.env.MOCK_STREAM_FILE) : null
const STREAM_BYTES = 188 * 700
let streamsRefused = false
let streamPace = 'normal'
const profiles = ['pass', 'matroska']
const satip = {
  serverName: 'Tvheadend',
  rtspPort: 0,
  networks: [{uuid: 'network-freetvbox', networkname: 'Freetvbox', satip_source: 0}],
  access: [
    {uuid: 'access-admin', username: 'admin', prefix: '192.168.1.0/24,10.0.0.0/8,127.0.0.0/8'},
    {uuid: 'access-loopback', username: '*', prefix: '127.0.0.0/8', admin: true},
  ],
  posts: [],
}

const configOf = (id, value) => ({entries: [{params: [{id, value}]}]})

const satipRoute = (path, form) => {
  if (path === '/api/config/load') return configOf('server_name', satip.serverName)
  if (path === '/api/satips/config/load') return configOf('satip_rtsp', satip.rtspPort)
  if (path === '/api/mpegts/network/grid') return gridOf(satip.networks)
  if (path === '/api/access/entry/grid') return gridOf(satip.access)
  if (path === '/mock/satip') return satip
  if (path === '/api/status/subscriptions' && process.env.MOCK_SUBSCRIPTIONS === 'none') {
    return gridOf([{title: 'epggrab', state: 'Running'}])
  }
  if (!form) return null
  if (path === '/api/config/save') {
    satip.posts.push(path)
    satip.serverName = JSON.parse(form.get('node')).server_name
    return {}
  }
  if (path === '/api/satips/config/save') {
    satip.posts.push(path)
    satip.rtspPort = JSON.parse(form.get('node')).satip_rtsp
    return {}
  }
  if (path === '/api/access/entry/create') {
    satip.posts.push(path)
    const conf = JSON.parse(form.get('conf'))
    satip.access.push({uuid: `access-${satip.access.length}`, ...conf})
    return {uuid: `access-${satip.access.length}`}
  }
  const node = path === '/api/idnode/save' ? JSON.parse(form.get('node')) : {}
  const network = satip.networks.find((item) => item.uuid === node.uuid)
  if (!network) return null
  satip.posts.push(path)
  Object.assign(network, node)
  return {}
}
const outsideHolds = new Map()

const filePiece = (step) => {
  const start = (step * STREAM_BYTES) % streamFile.length
  return streamFile.subarray(start, start + STREAM_BYTES)
}

const FLOOD = Buffer.alloc(4 * 1024 * 1024, PACKET)

const streamChannel = (request, response) => {
  if (streamsRefused) return request.socket.destroy()
  response.writeHead(200, {'Content-Type': 'video/mp2t'})
  let step = 0
  const send = () => {
    if (streamPace === 'quiet') return
    if (streamPace === 'flood') return response.write(FLOOD)
    response.write(streamFile ? filePiece(step++) : PACKET)
  }
  const timer = setInterval(send, 100)
  liveStreams.add(response)
  streamProfiles.push(new URL(request.url, 'http://mock').searchParams.get('profile'))
  console.log(`STREAM_OPEN ${request.url} open=${liveStreams.size}`)
  request.on('close', () => {
    clearInterval(timer)
    liveStreams.delete(response)
    console.log(`STREAM_CLOSE ${request.url} open=${liveStreams.size}`)
  })
}

const holdOutsideStream = (request, response, url) => {
  const channel = url.searchParams.get('channel') || ''
  response.writeHead(200, {'Content-Type': 'text/plain'})
  response.flushHeaders()
  outsideHolds.set(response, {channel, inApp: url.searchParams.get('app') === '1'})
  console.log(`OUTSIDE_STREAM ${channel}`)
  request.on('close', () => outsideHolds.delete(response))
}

const sendOutsideHolds = (response) => {
  const holds = [...outsideHolds.values()]
  send(response, {channels: holds.map(({channel}) => channel),
    in_app: holds.map(({inApp}) => inApp)})
}

const evictOutsideStreams = (response, only) => {
  const evicted = outsideHolds.size
  for (const [hold, {channel}] of outsideHolds) {
    if (!only || channel === only) hold.socket?.destroy()
  }
  send(response, {evicted})
}

const answers = createAnswers({readBody, names: ['tvheadend', 'freetvboxd']})

const tvheadendServer = http.createServer(async (request, response) => {
  const url = new URL(request.url, 'http://mock')
  if (await answers.tvheadend(request, response, url)) return
  if (url.pathname.startsWith('/stream/channel/')) return streamChannel(request, response)
  if (url.pathname === '/mock/refuse-streams') {
    streamsRefused = url.searchParams.get('on') === '1'
    return send(response, {streamsRefused})
  }
  if (url.pathname === '/mock/stream-pace') {
    streamPace = url.searchParams.get('pace')
    return send(response, {streamPace})
  }
  if (url.pathname === '/mock/streams') {
    return send(response, {open: liveStreams.size, profiles: streamProfiles, created: profiles})
  }
  if (url.pathname === '/api/profile/list') {
    return send(response, {entries: profiles.map((name) => ({key: `uuid-${name}`, val: name}))})
  }
  if (url.pathname === '/api/profile/create') {
    const conf = JSON.parse(new URLSearchParams(await readBody(request)).get('conf'))
    console.log(`PROFILE_CREATE ${JSON.stringify(conf)}`)
    profiles.push(conf.name)
    return send(response, {uuid: `uuid-${conf.name}`})
  }
  if (request.method === 'GET') {
    return send(response, satipRoute(url.pathname) ?? tvheadendGet(url.pathname, url.searchParams))
  }
  const form = new URLSearchParams(await readBody(request))
  console.log(`POST ${url.pathname} ${JSON.stringify(Object.fromEntries(form))}`)
  send(response, satipRoute(url.pathname, form) ?? tvheadendPost(url.pathname, form))
})

const textFields = {
  none: {active: false},
  search: {active: true, id: 3, kind: 'search', label: 'Search programmes and recordings',
    done: 'Done', max: 40, text: 'mas', length: 3},
  password: {active: true, id: 4, kind: 'password', label: 'Password for Home Wi-Fi',
    done: 'Join', max: 63, text: '', length: 0},
}
let textField = textFields[process.env.MOCK_TEXT_FIELD] || textFields.none

const typeText = async (request, response) => {
  const body = JSON.parse(await readBody(request) || '{}')
  console.log(`TEXT id=${body.id} length=${(body.text || '').length} submit=${body.submit}`)
  if (!textField.active || body.id !== textField.id) {
    response.writeHead(409, {'Content-Type': 'application/json'})
    return response.end(JSON.stringify({error: 'No text box is open on the TV'}))
  }
  if (typeof body.text === 'string') {
    textField = {...textField, length: body.text.length,
      text: textField.kind === 'password' ? '' : body.text}
  }
  send(response, {result: 'typed'})
}

const control = {standby: false, calls: [], agentCalls: []}

const powerRoute = (path, params) => {
  if (path === '/power') return {state: control.standby ? 'standby' : 'on', changed: false}
  const wanted = {'/power/wake': false, '/power/standby': true}[path]
  if (wanted === undefined) return null
  control.calls.push({path, tv: params.get('tv')})
  const changed = control.standby !== wanted
  control.standby = wanted
  return {state: wanted ? 'standby' : 'on', changed}
}

const mockSettings = {
  clock: 12, menu_title: 'freetvbox', menu_title_name: '', menu_title_fade: true,
  channel_filter: 'all', favourites_only: process.env.MOCK_FAVOURITES_ONLY === 'on',
  favourites_only_radio: process.env.MOCK_FAVOURITES_ONLY_RADIO === 'on',
  channel_logos: true, programme_pictures: true,
  record_start_early: 2, record_finish_late: 10, keep_episodes: 0,
  follow_late_programmes: true, live_pause_hours: 2, skip_back_seconds: 10, skip_forward_seconds: 30,
  make_room_for_recordings: true, auto_delete_watched: false,
  keep_deleted_recordings: true, share_tuners: false, share_tuner_count: 1, watch_channels: 'both',
  ad_break_detection: true, skip_ad_breaks: false, play_next_episode: true,
  screensaver: true, screensaver_minutes: 10, screensaver_corner_goals: 'sometimes',
  menu_sounds: true, network_symbol_always: true, surround_sound: 'automatic',
  four_three: 'bars', hide_scroll_bars: true,
  radio_move: 'every_minute', radio_dim: '5_minutes', radio_black: '15_minutes',
  radio_menu: true, kids_intro: true, kids_intro_music: true, scroll_bar_inset: 0,
  games_menu: true, games_free_play: true, game_fill_screen: false, game_background_effects: true,
  standby_after_minutes: 240, follow_tv_standby: false, tv_control: true, tv_remote: true,
  voice_search: true, auto_update: true, netflix_button: 'guide', apps_button: 'recordings',
  extra_button_1: 'recordings',
  subtitles: false, prefer_audio_description: false, subtitle_size: 'standard',
  subtitle_colour: 'white', subtitle_background: 'box',
  developer_access: false, away_from_home: false, dlna_sharing: false, app_login: false,
  resolution: 'automatic', picture_rate: 50, intro_hold_ms: 0, recordings_sort: 0, games_sort: 0,
  favourites_ordered: true,
  read_only: ['developer_access', 'away_from_home', 'dlna_sharing', 'app_login', 'resolution',
    'picture_rate', 'intro_hold_ms', 'recordings_sort', 'games_sort', 'favourites_ordered'],
}

const sendStatus = (response, status, body) => {
  response.writeHead(status, {'Content-Type': 'application/json'})
  response.end(JSON.stringify(body))
}

const patchSettings = async (request, response) => {
  const body = await readBody(request)
  control.calls.push({path: '/settings', method: 'PATCH', body})
  const changes = JSON.parse(body || '{}')
  const tvOnly = [...mockSettings.read_only, 'wifi', 'ip_address', 'bluetooth', 'remote_learning']
  const locked = Object.keys(changes).find((name) => tvOnly.includes(name))
  if (locked) return sendStatus(response, 403, {error: `${locked} can only be changed on the TV`})
  const unknown = Object.keys(changes).find((name) => !(name in mockSettings))
  if (unknown) return sendStatus(response, 400, {error: `Unknown setting ${unknown}`})
  Object.assign(mockSettings, changes)
  send(response, mockSettings)
}

const sleepTimer = {minutes: 0, minutes_left: 0}
const reminders = []
const channelUuid = (picked) => typeof picked === 'string' ? picked
  : channels.find(({number}) => number === picked)?.uuid ?? `uuid-${picked}`
const favouriteOf = (uuid) => {
  const {number = 0, name = uuid} = channels.find((channel) => channel.uuid === uuid) ?? {}
  return {number, name, uuid, radio: RADIO_STATIONS.some(([station]) => station === number)}
}
let favouriteUuids = [9, 2].map(channelUuid)
const settingsLock = {on: false, wait_seconds: 0, pin_id: ''}
const PINS_BEFORE_WAIT = 5
let settingsPin = ''
let wrongPins = 0
const parental = {rating_limit: 'none', unrated_needs_pin: false, pin_needed: 'always',
  pin_from: '06:00', pin_until: '20:30', unlock_minutes: 0, blocked_channels: []}

const logged = async (request, path) => {
  const body = await readBody(request)
  control.calls.push({path, method: request.method, body})
  return body ? JSON.parse(body) : null
}

const sleepRoute = async (request, response) => {
  const body = await logged(request, '/sleep-timer')
  if (request.method === 'DELETE') Object.assign(sleepTimer, {minutes: 0, minutes_left: 0})
  if (request.method === 'POST') {
    if (![30, 60, 90, 120].includes(body?.minutes)) {
      return sendStatus(response, 400, {error: 'Send minutes of 30, 60, 90 or 120'})
    }
    Object.assign(sleepTimer, {minutes: body.minutes, minutes_left: body.minutes})
  }
  send(response, sleepTimer)
}

const remindersRoute = async (request, response, url) => {
  const body = await logged(request, url.pathname)
  if (request.method === 'POST') reminders.push(body)
  if (request.method === 'DELETE') {
    const at = reminders.findIndex((item) => `/reminders/${item.event_id}` === url.pathname)
    if (at < 0) return sendStatus(response, 404, {error: 'No reminder for that programme'})
    reminders.splice(at, 1)
  }
  send(response, {reminders})
}

const favouritesRoute = async (request, response) => {
  const body = await logged(request, '/favourites')
  if (request.method === 'PUT') favouriteUuids = body.channels.map(channelUuid)
  send(response, {channels: favouriteUuids.map(favouriteOf)})
}

const pinCheckRoute = async (request, response) => {
  const body = await logged(request, '/settings-lock/check') || {}
  const refusal = settingsLock.on && pinRefusal(body.old_pin, 'Type the current Settings PIN')
  if (refusal) return sendStatus(response, ...refusal)
  send(response, settingsLock)
}

const settingsLockRoute = async (request, response) => {
  if (request.method === 'GET') return send(response, settingsLock)
  const body = await logged(request, '/settings-lock') || {}
  const refusal = settingsLock.on && pinRefusal(body.old_pin, 'Type the current Settings PIN')
  if (refusal) return sendStatus(response, ...refusal)
  settingsLock.on = request.method === 'PUT'
  settingsPin = request.method === 'PUT' ? body.pin : ''
  settingsLock.pin_id = settingsLock.on ? `pin-${control.calls.length}` : ''
  wrongPins = 0
  settingsLock.wait_seconds = 0
  send(response, settingsLock)
}

let privatePage = false

const screenshotRoute = (response, url) => privatePage && url.search === '?shared'
  ? sendStatus(response, 409, {error: 'No picture while a PIN or pairing code is on the TV'})
  : send(response, {picture: true})

const mockSettingsLock = (url) => {
  const pin = url.searchParams.get('pin') ?? ''
  wrongPins = 0
  settingsPin = pin
  return Object.assign(settingsLock, {on: Boolean(pin), wait_seconds: 0,
    pin_id: pin && `tv-${pin}-${url.searchParams.get('turn') ?? 0}`})
}

const pinRefusal = (pin, missing) => {
  const {wait_seconds} = settingsLock
  if (!pin) return [403, {error: missing, wait_seconds}]
  if (wait_seconds) return [429, {error: 'Too many wrong PINs. Try again later', wait_seconds}]
  wrongPins = pin === settingsPin ? 0 : wrongPins + 1
  if (!wrongPins) return null
  settingsLock.wait_seconds = wrongPins < PINS_BEFORE_WAIT ? 0 : 60
  return [403, {error: 'Wrong PIN', wait_seconds: settingsLock.wait_seconds}]
}

const parentalState = () => {
  const {rating_limit, unrated_needs_pin, blocked_channels} = parental
  const anySet = rating_limit !== 'none' || unrated_needs_pin || blocked_channels.length > 0
  return {lock_on: settingsLock.on, active: settingsLock.on && anySet, wait_seconds: 0,
    ...parental, blocked_channels: [...blocked_channels]}
}

const protects = ({rating_limit, unrated_needs_pin, channel}) =>
  (rating_limit !== undefined && rating_limit !== 'none') || unrated_needs_pin === true ||
  channel?.blocked === true

const applyParental = ({rating_limit, unrated_needs_pin, channel, ...times}) => {
  if (rating_limit !== undefined) parental.rating_limit = rating_limit
  if (unrated_needs_pin !== undefined) parental.unrated_needs_pin = unrated_needs_pin
  for (const name of ['pin_needed', 'pin_from', 'pin_until', 'unlock_minutes']) {
    if (times[name] !== undefined) parental[name] = times[name]
  }
  if (!channel) return
  const others = parental.blocked_channels.filter((uuid) => uuid !== channel.uuid)
  parental.blocked_channels = channel.blocked ? [...others, channel.uuid] : others
}

const kidsMenu = {available: true, opens: 'from_menu', locked: false, exit_buttons: 'menu_text', rating_limit: 'g',
  limit_from: 'own', bedtime: false, own_lists: {channels: false, series: false, games: false},
  bedtime_weekdays: '19:30', bedtime_weekends: '20:30', morning: '06:00', at_bedtime: 'stop',
  leave_pin: 'always', phone: 'limits', sharing: 'paused', channels: [], series: [],
  games: ['snake', 'tennis', 'bricks', 'runner', 'golf', 'racer'],
  now: {phase: 'full_menu', warning: 'none', finishing: false, pin_needed: true}}

const chooseForKids = (list, value, chosen) =>
  chosen ? [...new Set([...list, value])] : list.filter((item) => item !== value)

const kidsLocked = () => kidsMenu.locked && kidsMenu.opens !== 'off' && settingsLock.on

const kidsChangeRefusal = (change) => {
  const {opens, locked, bedtime} = change
  const needsLock = opens === 'power_on' || bedtime === true
  if (needsLock && !(locked ?? kidsMenu.locked)) return 'Turn on the lock first'
  return (needsLock || locked) && !settingsLock.on ? 'Set a Settings PIN first' : ''
}

const applyKids = ({pin, channel, series, game, ...settings}) => {
  Object.assign(kidsMenu, settings)
  if (!kidsMenu.locked) {
    kidsMenu.bedtime = false
    if (kidsMenu.opens === 'power_on') kidsMenu.opens = 'from_menu'
  }
  if (channel) kidsMenu.channels = chooseForKids(kidsMenu.channels, channel.uuid, channel.chosen)
  if (series) kidsMenu.series = chooseForKids(kidsMenu.series, series.title, series.chosen)
  if (game) kidsMenu.games = chooseForKids(kidsMenu.games, game.id, game.chosen)
}

const kidsRoute = async (request, response, url) => {
  const body = await logged(request, url.pathname) || {}
  const opens = url.pathname === '/kids-menu/open'
  const changes = request.method === 'PATCH'
  if (settingsLock.on && (changes || (request.method !== 'GET' && !opens && kidsLocked()))) {
    const refusal = pinRefusal(body.pin, 'Type the Settings PIN')
    if (refusal) return sendStatus(response, ...refusal)
  }
  const refused = changes && kidsChangeRefusal(body)
  if (refused) return sendStatus(response, 409, {error: refused})
  if (changes) applyKids(body)
  if (opens) kidsMenu.now.phase = 'open'
  if (url.pathname === '/kids-menu/leave') kidsMenu.now.phase = 'full_menu'
  send(response, {lock_on: settingsLock.on, wait_seconds: 0, locked_now: kidsLocked(), ...kidsMenu})
}

const watchRoute = async (request, response) => {
  const body = await logged(request, '/watch') || {}
  const refused = kidsLocked() && kidsMenu.now.phase !== 'full_menu' &&
    !kidsMenu.channels.includes(body.channel) && !body.pin
  if (refused) {
    return sendStatus(response, 403,
      {error: 'The kids menu is open on the TV. Type the Settings PIN', kids_menu: true})
  }
  const refusal = body.pin && pinRefusal(body.pin, 'Type the Settings PIN')
  if (refusal) return sendStatus(response, ...refusal)
  if (body.pin || !kidsLocked()) kidsMenu.now.phase = 'full_menu'
  send(response, {state: 'on', changed: false})
}

const parentalChangeRoute = async (request, response) => {
  const body = await logged(request, '/parental') || {}
  if (!settingsLock.on && protects(body)) {
    return sendStatus(response, 409, {error: 'Set a Settings PIN first'})
  }
  const refusal = settingsLock.on && pinRefusal(body.pin, 'Type the Settings PIN')
  if (refusal) return sendStatus(response, ...refusal)
  applyParental(body)
  send(response, parentalState())
}

const audioRoute = (url) => {
  control.calls.push({path: url.pathname})
  return {playing: 1, media: 'live', tracks: [{index: 0, label: 'English'},
    {index: 1, label: 'Audio description'}]}
}

const appLogin = {state: 'off', password: ''}

const appLoginRoute = (request, url) => {
  control.calls.push({path: url.pathname, method: request.method})
  const turnsOn = request.method === 'POST' && url.pathname === '/tvheadend-login'
  const resets = request.method === 'POST' && url.pathname === '/tvheadend-login/reset'
  if (request.method === 'DELETE') Object.assign(appLogin, {state: 'off', password: ''})
  if (resets || (turnsOn && appLogin.state === 'off')) {
    Object.assign(appLogin, {state: 'on', password: `secret${control.calls.length}`})
  }
  const shown = {state: appLogin.state, address: 'http://192.168.1.23:9981'}
  return appLogin.state === 'on' ? {...shown, username: 'apps', password: appLogin.password} : shown
}

const parentalLocked = new Set()

const parentalRoute = (url) => {
  const uuid = url.searchParams.get('channel') ?? url.searchParams.get('recording')
  return {locked: parentalLocked.has(uuid)}
}

const lockForParents = (url) => {
  const uuid = url.searchParams.get('uuid')
  if (url.searchParams.get('locked') === '1') parentalLocked.add(uuid)
  else parentalLocked.delete(uuid)
  return {locked: [...parentalLocked]}
}

let tunersForHome = true
let tunersReported

const tunerSharingRoute = (url) => {
  if (url.pathname === '/mock/tuner-sharing') changeTunerAnswer(url.searchParams)
  return {on: mockSettings.share_tuners, allowed: mockSettings.share_tuners && tunersForHome,
    tuners: tunersReported === undefined ? mockSettings.share_tuner_count : tunersReported,
    name: 'Mum’s <Freetvbox> & "co"', device_id: '10100000', peer: url.searchParams.get('peer')}
}

const changeTunerAnswer = (params) => {
  if (params.has('allowed')) tunersForHome = params.get('allowed') === '1'
  if (params.has('tuners')) tunersReported = JSON.parse(params.get('tuners'))
  if (params.has('tuners_from_settings')) tunersReported = undefined
}

const deletedAt = new Map()
let deletedBroken = false

const deletedRoute = (request, response, url) => {
  const [, , , uuid, action] = url.pathname.split('/')
  if (deletedBroken) {
    return sendStatus(response, 503, {error: 'The list of deleted recordings is not ready'})
  }
  if (!uuid) {
    return send(response, {recordings: [...deletedAt].map(([id, deleted_at]) =>
      ({uuid: id, deleted_at, restorable: true}))})
  }
  const here = deletedAt.has(uuid)
  const known = finished.some((entry) => entry.uuid === uuid)
  const moving = request.method === 'POST' && !action
  if (moving ? here || !known : !here) {
    return sendStatus(response, 404, {error: 'No recording with that id'})
  }
  if (moving) {
    deletedAt.set(uuid, Math.floor(Date.now() / 1000))
    return send(response, {moved: uuid})
  }
  deletedAt.delete(uuid)
  if (action === 'restore') return send(response, {restored: uuid})
  finished.splice(finished.findIndex((entry) => entry.uuid === uuid), 1)
  return send(response, {deleted: uuid})
}

const nextAiringRoute = (request, response, uuid) => {
  const recording = finished.find((entry) => entry.uuid === uuid)
  if (!recording) return sendStatus(response, 404, {error: 'No recording with that id'})
  const scheduled = new Set(upcoming.map((entry) => entry.broadcast))
  const event = events.find((airing) => airing.start > Date.now() / 1000 + 86400 &&
    !scheduled.has(airing.eventId))
  return send(response, {event_id: event.eventId, start: event.start, stop: event.stop,
    channel: event.channelName, channel_uuid: event.channelUuid, scheduled: false,
    requested: request.method === 'POST'})
}

const SIGNAL_GROUPS = [
  [177.5, '7', '7, 7two, 7mate, 7flix, 7Bravo', 5, 94, 0, 4],
  [191.5, '9', '9, 9Gem, 9Go!, 9Life, 9Rush', 5, 92, 3, 4, 1],
  [219.5, '10', '10, 10 Bold, 10 Peach, Nickelodeon', 4],
  [226.5, 'ABC TV', 'ABC TV, ABC Kids, ABC Entertains, ABC News', 4, 96, 0, 4],
  [536.5, 'SBS', 'SBS, SBS Viceland, SBS Food, NITV', 4, 38, 212, 1320, 9],
  [557.5, 'C44', 'C44', 1, 22, 0, 1320],
]

const statusChecks = {signal: process.env.MOCK_SIGNAL || 'ready',
  speed: process.env.MOCK_SPEED || 'idle'}

const signalGroup = ([megahertz, name, names, channels, strength, errors, seconds,
  damagedMinutes = 0]) => ({
  frequency: megahertz * 1e6, name, names, channels, checked: strength !== undefined,
  ...(strength === undefined ? {} : {checked_seconds_ago: seconds, locked: true, strength, errors,
    weak: strength < 50 || damagedMinutes >= 2})})

const signalState = () => ({checking: statusChecks.signal === 'checking',
  tuner_free: statusChecks.signal !== 'busy',
  groups: SIGNAL_GROUPS.map(signalGroup)})

const speedState = () => ({
  idle: {state: 'idle'},
  testing: {state: 'testing', seconds_left: 6},
  done: {state: 'done', megabits_per_second: 48, tested_at: Math.floor(Date.now() / 1000) - 60},
  failed: {state: 'failed'},
}[statusChecks.speed])

const statusCheckRoute = (request, url) => {
  if (url.pathname === '/mock/status-checks') {
    for (const name of ['signal', 'speed']) {
      if (url.searchParams.has(name)) statusChecks[name] = url.searchParams.get(name)
    }
    return statusChecks
  }
  if (request.method === 'POST') control.calls.push({path: url.pathname, method: 'POST'})
  const starts = request.method === 'POST'
  if (url.pathname === '/internet-speed') {
    if (starts) statusChecks.speed = 'testing'
    return speedState()
  }
  if (starts && statusChecks.signal !== 'busy') statusChecks.signal = 'checking'
  return signalState()
}

const streamsRoute = createStreams({readBody, sendStatus, calls: control.calls,
  seeded: process.env.MOCK_STREAMS !== 'none'})

const {route: agentsRoute, hasAgent} = createAgents({readBody, sendStatus})
const agentTvRoute = createAgentTv({readBody, sendStatus, control, hasAgent,
  titleOf: (uuid) => channels.find((channel) => channel.uuid === uuid)?.name ??
    finished.find((recording) => recording.uuid === uuid)?.disp_title})

const STATUS_CHECK_PATHS = ['/signal/groups', '/status/check', '/internet-speed',
  '/mock/status-checks']

const BY_TIME_LONGEST_MINUTES = 12 * 60
const byTimeOverrides = {}

const boxTime = () => {
  const now = byTimeOverrides.now ? new Date(byTimeOverrides.now) : new Date()
  const two = (number) => String(number).padStart(2, '0')
  return {now, clock: 12, clock_set: byTimeOverrides.clock_set !== false,
    today: `${now.getFullYear()}-${two(now.getMonth() + 1)}-${two(now.getDate())}`,
    time: `${two(now.getHours())}:${two(now.getMinutes())}`}
}

const byTimeOptions = () => ({...boxTime(), days: 14, channels: channels
  .filter(({uuid, tags}) => tags.includes(tagUuids.tv) && !hiddenChannelUuids.includes(uuid))
  .map(({uuid, number, name}) => ({uuid, number, name}))})

const byTimeState = ({start, stop, minutes, now}) => {
  if (byTimeOverrides.clock_set === false) return 'no_clock'
  if (minutes > BY_TIME_LONGEST_MINUTES) return 'too_long'
  if (stop <= now) return 'passed'
  return start <= now ? 'started' : 'ready'
}

const byTimeCheck = ({channel: uuid, day, start: from, end}) => {
  const {now: moment, ...box} = boxTime()
  const now = Math.floor(moment.getTime() / 1000)
  const channel = channels.find((candidate) => candidate.uuid === uuid)
  const [year, month, date] = day.split('-').map(Number)
  const at = (time, days) => Math.floor(new Date(year, month - 1, date + days,
    ...time.split(':').map(Number)).getTime() / 1000)
  const nextDay = end <= from
  const start = at(from, 0)
  const stop = at(end, nextDay ? 1 : 0)
  const state = byTimeState({start, stop, minutes: (stop - start) / 60, now})
  const ready = ['ready', 'started'].includes(state)
  const begins = state === 'started' ? now : start
  const endDay = new Date(Date.UTC(year, month - 1, date + (nextDay ? 1 : 0)))
  const hour = Number(from.slice(0, 2))
  const checked = {...box, state, ready, next_day: nextDay,
    end_day: endDay.toISOString().slice(0, 10), minutes: Math.ceil((stop - begins) / 60),
    default_name:
      `${channel.name} ${hour % 12 || 12}${from.slice(2)}${hour < 12 ? 'am' : 'pm'}`}
  if (!ready) return checked
  const airing = events.filter((event) => event.channelUuid === uuid && event.stop > begins &&
    event.start < stop)
  return {...checked, start: begins, stop,
    guide: {title: airing[0]?.title ?? '', count: airing.length},
    disk: {needed_gb: Math.max(1, Math.round(checked.minutes / 60 * 1.57)), free_gb: 841,
      fits: true}, ...byTimeOverrides.check}
}

const BY_TIME_REFUSALS = {passed: 'This time has passed. Choose a later time',
  too_long: 'Choose an end time within 12 hours of the start time',
  no_clock: 'The box clock is not set. Check the internet connection of the box, then try again'}

const byTimeRoute = async (request, response, url) => {
  if (request.method === 'GET') return send(response, byTimeOptions())
  const body = await logged(request, url.pathname)
  if (!channels.some(({uuid}) => uuid === body?.channel)) {
    return sendStatus(response, 400, {error: 'Send the uuid of a channel'})
  }
  const checked = byTimeCheck(body)
  if (url.pathname.endsWith('/check')) return send(response, checked)
  const refusal = BY_TIME_REFUSALS[checked.state]
  if (refusal) return sendStatus(response, 409, {error: refusal})
  const skips = checked.clash?.skips ?? []
  if (!skips.every(({uuid}) => body.skips.includes(uuid))) {
    return sendStatus(response, 409, {error: 'The clash has changed. Check it, then try again'})
  }
  const channel = channels.find(({uuid}) => uuid === body.channel)
  const name = body.name.trim() || checked.default_name
  const entry = {uuid: uuidFor(`by-time-${Math.random()}`), enabled: true, broadcast: 0,
    disp_title: name, disp_subtitle: '', channel: channel.uuid, channelname: channel.name,
    start: checked.start, stop: checked.stop, autorec: '', duplicate: 0, start_extra: 0,
    stop_extra: 0, comment: 'freetvbox: by time',
    sched_status: checked.state === 'started' ? 'recording' : 'scheduled'}
  upcoming.push(entry)
  return send(response, {result: 'Recording scheduled', uuid: entry.uuid, name})
}

const overrideByTime = async (request, response) => {
  for (const name of Object.keys(byTimeOverrides)) delete byTimeOverrides[name]
  send(response, Object.assign(byTimeOverrides, JSON.parse(await readBody(request) || '{}')))
}

const controlRoute = async (request, response, url) => {
  if (url.pathname === '/mock/by-time') return overrideByTime(request, response)
  if (url.pathname.startsWith('/schedule/by-time')) return byTimeRoute(request, response, url)
  const [, nextAiringUuid] = /^\/recordings\/([0-9a-f]{32})\/next-airing$/.exec(url.pathname) || []
  if (nextAiringUuid) return nextAiringRoute(request, response, nextAiringUuid)
  if (STATUS_CHECK_PATHS.includes(url.pathname)) {
    return send(response, statusCheckRoute(request, url))
  }
  if (url.pathname.startsWith('/recordings/deleted')) return deletedRoute(request, response, url)
  if (url.pathname === '/mock/deleted') {
    deletedBroken = url.searchParams.has('broken')
    return send(response, {broken: deletedBroken})
  }
  if (url.pathname === '/mock/control') return send(response, control)
  if (url.pathname === '/parental/locked') return send(response, parentalRoute(url))
  if (['/tuner-sharing', '/mock/tuner-sharing'].includes(url.pathname)) {
    return send(response, tunerSharingRoute(url))
  }
  if (url.pathname === '/mock/parental') return send(response, lockForParents(url))
  if (url.pathname.startsWith('/tvheadend-login')) return send(response, appLoginRoute(request, url))
  const failingKey = {'/key/0x404': [404, 'Unknown key name'],
    '/key/0x409': [409, 'No TV screen on this box'], '/key/0x503': [503, 'TV volume unavailable']}
  if (failingKey[url.pathname]) {
    const [status, text] = failingKey[url.pathname]
    response.writeHead(status, {'Content-Type': 'text/plain'})
    return response.end(`${text}\n`)
  }
  if (url.pathname === '/mock/fail-restart') {
    failures.restart = url.searchParams.get('on') === '1'
    return send(response, failures)
  }
  if (url.pathname === '/restart' && failures.restart) {
    return sendStatus(response, 503, {error: 'Freetvbox could not restart'})
  }
  if (url.pathname === '/restart' || url.pathname === '/guide/update') {
    control.calls.push({path: url.pathname})
    return send(response, url.pathname === '/restart' ? {restarting: true} : {updating: true})
  }
  if (url.pathname === '/sleep-timer') return sleepRoute(request, response)
  if (url.pathname.startsWith('/reminders')) return remindersRoute(request, response, url)
  if (url.pathname === '/favourites') return favouritesRoute(request, response)
  if (/^\/(mock\/)?agents(\/|$)/.test(url.pathname)) return agentsRoute(request, response, url)
  if (/^\/(mock\/)?(agent|media)\//.test(url.pathname)) {
    return agentTvRoute(request, response, url)
  }
  if (url.pathname.startsWith('/streams')) return streamsRoute(request, response, url)
  if (url.pathname === '/mock/private-page') {
    privatePage = url.searchParams.get('on') === '1'
    return send(response, {on: privatePage})
  }
  if (url.pathname === '/screenshot.bmp') return screenshotRoute(response, url)
  if (url.pathname === '/mock/settings-lock') return send(response, mockSettingsLock(url))
  if (url.pathname === '/settings-lock/check') return pinCheckRoute(request, response)
  if (url.pathname === '/settings-lock') return settingsLockRoute(request, response)
  if (url.pathname === '/parental' && request.method === 'PATCH') {
    return parentalChangeRoute(request, response)
  }
  if (url.pathname === '/parental') return send(response, parentalState())
  if (url.pathname.startsWith('/audio')) return send(response, audioRoute(url))
  if (url.pathname.startsWith('/kids-menu')) return kidsRoute(request, response, url)
  if (url.pathname === '/watch') {
    return watchRoute(request, response)
  }
  if (url.pathname === '/settings' && request.method === 'PATCH') {
    return patchSettings(request, response)
  }
  if (url.pathname === '/settings') return send(response, mockSettings)
  if (url.pathname.startsWith('/power')) return send(response, powerRoute(url.pathname, url.searchParams))
  return false
}

const freetvboxdServer = http.createServer(async (request, response) => {
  const url = new URL(request.url, 'http://mock')
  if (await answers.freetvboxd(request, response, url)) return
  if (await controlRoute(request, response, url) !== false) return
  if (url.pathname === '/text' && request.method === 'POST') return typeText(request, response)
  if (url.pathname === '/mock/text') {
    textField = textFields[url.searchParams.get('kind')] || textFields.none
    return send(response, textField)
  }
  if (url.pathname === '/outside-stream') return holdOutsideStream(request, response, url)
  if (url.pathname === '/mock/evict') {
    return evictOutsideStreams(response, url.searchParams.get('channel'))
  }
  if (url.pathname === '/mock/outside') return sendOutsideHolds(response)
  send(response, freetvboxdGet(url.pathname, url.searchParams))
})

if (!['none', 'loading'].includes(process.env.MOCK_GUIDE)) seedState()
tvheadendServer.listen(TVHEADEND_PORT, '127.0.0.1')
freetvboxdServer.listen(FREETVBOXD_PORT, '127.0.0.1')
console.log(`MOCK tvheadend=${TVHEADEND_PORT} freetvboxd=${FREETVBOXD_PORT}`,
  `events=${events.length}`)
