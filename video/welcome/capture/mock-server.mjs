import http from 'node:http'
import {readFile} from 'node:fs/promises'
import {extname, join} from 'node:path'
import {compiledModule} from '../../../web-app/tools/compile-templates.mjs'

const ROOT = new URL('../../../web-app/web', import.meta.url).pathname
const TYPES = {'.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css',
  '.svg': 'image/svg+xml'}
const HALF = 1800
const PORT = Number(process.env.FREETVBOX_MOCK_PORT ?? 8091)
const FIXED_MS = Date.parse(process.env.FREETVBOX_MOCK_TIME ?? (process.env.DOCS_SAMPLES
  ? '2026-12-09T19:34:00+11:00'
  : '2026-12-09T19:32:00+11:00'))
const now = Math.floor(FIXED_MS / 1000)
const half = Math.floor(now / HALF) * HALF - HALF

const CHANNELS = [
  [2, 'Harbour TV'], [22, 'Little Harbour'], [3, 'Worldview'], [7, 'Metro'], [9, 'Metro HD'],
  [10, 'Channel One HD'], [74, 'Roadhouse HD'],
].map(([number, name]) => ({uuid: `ch-${name}`, number, name, definition: 'hd'}))

const LINEUP = {
  'Harbour TV': [['Garden Patch', 'Summer planting'], ['Hard Questions', ''], ['News at Seven', ''],
    ['The Day Tonight', ''], ['Coastline', '']],
  'Little Harbour': [['Puddle Jumpers', 'The Raft'], ['Puddle Jumpers', 'The Kite'], ['Ranger Rosie', ''],
    ['Sock Puppets', ''], ['Wombat Street', '']],
  Worldview: [['World Report', ''], ['Rail Journeys', 'The Ghan'], ['Market Kitchens', ''],
    ['Island Escape', ''], ['Foreign Desk', '']],
  Metro: [['Harbour Patrol', ''], ['Evening News', ''], ['Quiz Street', ''], ['Two Flatmates', ''],
    ['Backyard Builders', '']],
  'Metro HD': [['The Big Reno', 'Guest Bedroom'], ['Evening News', ''], ['Kitchen Rivals', ''],
    ['The Long Weekend', ''], ['Late News', '']],
  'Channel One HD': [['Kitchen Rivals', ''], ['Quiz Street', ''], ['Backyard Builders', ''],
    ['Two Flatmates', ''], ['Harbour Patrol', '']],
  'Roadhouse HD': [['Highway Crew', ''], ['Dashcam Diaries', ''], ['Rescue Crew', ''],
    ['The Fishing Show', ''], ['Truck Stop', '']],
}

const events = []
let id = 1
for (const channel of CHANNELS) {
  const lineup = LINEUP[channel.name]
  const offset = (id % 3) * HALF
  let start = half - HALF * 2 - offset
  let index = 0
  while (start < half + 14 * 3600) {
    const [title, subtitle] = lineup[index % lineup.length]
    const stop = start + HALF * (1 + ((index + channel.number) % 3))
    const mark = title === 'The Big Reno' && start <= now ? 'recording'
      : title === 'Garden Patch' && start > now ? 'scheduled' : undefined
    events.push({id: id++, channel: channel.uuid, start, stop, title, subtitle,
      ...(mark && {mark, series: mark === 'scheduled'})})
    start = stop
    index++
  }
}

const recordings = [
  ['Puddle Jumpers', 'The Raft', 'Little Harbour', -1, 420, 140e6], ['Puddle Jumpers', 'The Kite', 'Little Harbour', -2, 420, 140e6],
  ['Garden Patch', 'Summer planting', 'Harbour TV', -3, 1800, 640e6],
  ['The Big Reno', 'Guest Bedroom', 'Metro HD', -2, 5400, 1.9e9],
  ['Kitchen Rivals', 'Grand Final', 'Channel One HD', -5, 3600, 1.3e9],
  ['Rail Journeys', 'The Ghan', 'Worldview', -6, 3600, 1.2e9],
  ['Hard Questions', '', 'Harbour TV', -7, 1800, 600e6],
].map(([title, subtitle, channel, days, duration, size], index) => ({
  uuid: `rec-${index}`, title, subtitle, episode: '', channel,
  start: now + days * 86400 - 40000 + index * 600, duration, size}))

const scheduled = {
  clock: 12,
  defaults: {start_early: 1, finish_late: 5, keep: 0},
  recordings: [
    {uuid: 's1', title: 'The Big Reno', channel: 'Metro HD', start: now - 1200, stop: now + 2400,
      recording: true, series: true, start_early: 1, finish_late: 5},
    {uuid: 's2', title: 'Garden Patch', channel: 'Harbour TV', start: now + 5400,
      stop: now + 7200, series: true, start_early: 0, finish_late: 0},
    {uuid: 's3', title: 'Puddle Jumpers', channel: 'Little Harbour', start: now + 12600,
      stop: now + 13020, series: true, start_early: 0, finish_late: 0},
  ],
  series: [
    {uuid: 'r1', title: 'Puddle Jumpers', channel: 'Little Harbour', upcoming: 6, start_early: 0,
      finish_late: 0, keep: -1},
    {uuid: 'r2', title: 'Garden Patch', channel: 'Harbour TV', upcoming: 1, start_early: 0,
      finish_late: 5, keep: 5},
    {uuid: 'r3', title: 'The Big Reno', channel: 'Metro HD', upcoming: 3, start_early: 1,
      finish_late: 5, keep: -1},
  ],
  clashes: [], priority: [],
}

const VIDEO_SAMPLES = {
  channels: CHANNELS,
  events,
  recordings,
  scheduled,
  favourites: [],
  descriptionOf: () => 'A sample programme.',
  status: {
    freetvboxd: {version: '0.63.4', settings: {clock: '12'},
      tailnet: {state: 'on', name: 'freetvbox-1a2b'},
      tuners: [1, 2, 3, 4].map((tuner) => ({tuner, state: tuner === 1 ? 'streaming' : 'idle',
        frequency: tuner === 1 ? 177.5e6 : 0})),
      developer: {enabled: false}},
    tvheadend: {sw_version: '4.3-2400~g'},
    network: {kind: 'ethernet', address: '192.168.1.50'},
    disk: {free_bytes: 1.4e12, total_bytes: 2e12}},
}

const samples = process.env.DOCS_SAMPLES
  ? (await import('../../../scripts/docs/web-samples.mjs')).docsSamples(now)
  : VIDEO_SAMPLES

const statusWhilePlaying = (referer) => {
  const playing = new URL(referer ?? 'http://x').searchParams.get('playing')
  const game = playing ? {game: {system: playing, paused: false}} : {}
  return {...samples.status, freetvboxd: {...samples.status.freetvboxd, ...game}}
}

const reply = ({unpaired, method, path, referer}) => {
  if (unpaired && !path.startsWith('pair')) return [401, {error: 'Pair this device first'}]
  if (method !== 'GET') return [200, {}]
  if (path === 'status') return [200, statusWhilePlaying(referer)]
  if (path === 'text') return [200, {active: false, text: ''}]
  if (path === 'recordings/deleted') return [200, {recordings: []}]
  if (path === 'recordings') return [200, {recordings: samples.recordings}]
  if (path === 'scheduled') return [200, samples.scheduled]
  if (path.startsWith('guide?')) return [200, {from: half, to: half + 86400, now, clock: 12,
    channel_filter: 'all', channels: samples.channels, events: samples.events}]
  if (path === 'guide/search' || path.startsWith('guide/search')) return [200, {events: []}]
  if (path.startsWith('guide/events/')) {
    const event = samples.events.find((item) => String(item.id) === path.split('/')[2])
    return [200, {...event, description: samples.descriptionOf(event)}]
  }
  if (path === 'favourites') {
    return [200, {channels: samples.favourites.map((number) => ({number}))}]
  }
  if (path === 'settings') return [200, {clock: 12, channel_filter: 'all'}]
  if (path === 'settings-lock') {
    return [200, referer?.includes('pin=ask')
      ? {on: true, unlocked: false, wait_seconds: 0}
      : {on: false, wait_seconds: 0}]
  }
  if (path === 'parental') return [200, {lock_on: false, active: false, wait_seconds: 0,
    rating_limit: 'none', unrated_needs_pin: false, blocked_channels: []}]
  if (path === 'tvheadend-login') return [200, {state: 'off'}]
  if (path === 'media') return [200, {playlist: '', live_channel: ''}]
  if (path === 'games') return [200, {files: samples.games ?? [], free_bytes: samples.status.disk.free_bytes}]
  if (path === 'developer') return [200, {keys: []}]
  if (path === 'kids-menu' && referer?.includes('kids=locked')) return [200, samples.lockedKidsMenu]
  if (process.env.DOCS_SAMPLES && path in samples.replies) return [200, samples.replies[path]]
  console.error(`No sample reply for GET ${path}`)
  return [404, {error: 'Unknown API route'}]
}

const SAFE_AREA = {top: '62px', bottom: '34px', left: '0px', right: '0px'}

const fillSafeArea = (css) => css.replace(/env\(safe-area-inset-(top|bottom|left|right)\)/g,
  (_, side) => SAFE_AREA[side])

const escapeHtml = (text) => text.replace(/&/g, '&amp;').replace(/"/g, '&quot;')
  .replace(/</g, '&lt;').replace(/>/g, '&gt;')

const serve = (unpaired) => http.createServer(async (request, response) => {
  const url = new URL(request.url, 'http://x')
  if (url.pathname.startsWith('/api/v1/')) {
    const path = url.pathname.slice(8) + url.search
    const [status, body] = reply({unpaired, method: request.method, path,
      referer: request.headers.referer})
    response.writeHead(status, {'Content-Type': 'application/json'})
    return response.end(JSON.stringify(body))
  }
  if (url.pathname === '/frame') {
    response.writeHead(200, {'Content-Type': 'text/html'})
    return response.end(`<!doctype html><body style="margin:0;background:#0b0f16">` +
      `<iframe src="/${escapeHtml(decodeURIComponent(url.search.slice(1)))}" style="width:402px;height:874px;border:0;` +
      `display:block"></iframe>`)
  }
  const file = url.pathname === '/' ? '/index.html' : url.pathname
  try {
    let data = await readFile(join(ROOT, file))
    if (file === '/index.html') {
      const skip = `<script>try{localStorage.setItem('freetvbox.introPlayedOn',` +
        `(d=>d.getFullYear()+'-'+String(d.getMonth()+1).padStart(2,'0')+'-'+` +
        `String(d.getDate()).padStart(2,'0'))(new Date()));` +
        `sessionStorage.setItem('freetvbox.introPlayed','1')}catch(e){}</script>`
      const clock = `<script>(()=>{const shift=${FIXED_MS}-Date.now();const R=Date;` +
        `class D extends R{constructor(...a){super(...(a.length?a:[R.now()+shift]))}` +
        `static now(){return R.now()+shift}};window.Date=D})()</script>`
      const scroll = `<script>(()=>{const name=new URLSearchParams(location.search).get('scrollTo');` +
        `if(name)setTimeout(()=>[...document.querySelectorAll('h2')]` +
        `.find(h=>h.textContent.trim()===name)?.closest('.card').scrollIntoView(),2500)})()</script>`
      const still = process.env.DOCS_SAMPLES
        ? '<style>*, *::before, *::after {transition: none !important}</style>' : ''
      data = Buffer.from(String(data)
        .replace('<head>', `<head>${clock}${skip}${scroll}`).replace('</head>', `${still}</head>`))
    }
    if (file.endsWith('.js')) data = Buffer.from(compiledModule(String(data), file))
    if (file.endsWith('.css')) data = Buffer.from(fillSafeArea(String(data)))
    response.writeHead(200, {'Content-Type': TYPES[extname(file)] || 'application/octet-stream'})
    response.end(data)
  } catch {
    response.writeHead(404).end()
  }
})

serve(false).listen(PORT, '127.0.0.1')
serve(true).listen(PORT + 1, '127.0.0.1')
