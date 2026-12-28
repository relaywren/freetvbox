import crypto from 'node:crypto'
import {channelNames} from './search-progress.js'
import {muxFrequency, weakGroupOf} from './weak-channels.js'

export const NETWORK_NAME = 'Freetvbox'
export const ADMIN_USERNAME = 'admin'
export const STREAM_WAIT_SECONDS = 20
export const SCAN_RETRIES = 2
const NUMBER_WAIT_MS = 10000
const SCAN_STALL_SECONDS = 120
const MUX_STOP_MS = 1000

export const askTvheadend = (url, {headers, ...options} = {}) =>
  fetch(url, {...options, keepalive: false, headers: {...headers, connection: 'close'}})

export const createClient = ({url, username = '', password = '', loginSource}) => {
  const call = async (path, fields) => {
    const body = fields && new URLSearchParams(Object.entries(fields).map(([key, value]) =>
      [key, typeof value === 'object' ? JSON.stringify(value) : String(value)]))
    const request = (authorization) => askTvheadend(`${url}/api/${path}`, {
      method: body ? 'POST' : 'GET',
      body,
      headers: authorization ? {authorization} : {},
      signal: AbortSignal.timeout(60000),
    })
    let response = await request()
    let challenge = null
    if (response.status === 401 && username) {
      challenge = response.headers.get('www-authenticate')
      response = await request(authorizationFor({challenge, method: body ? 'POST' : 'GET',
        uri: new URL(`${url}/api/${path}`).pathname, username, password}))
    }
    if (!response.ok) throw Object.assign(new Error(`TVHeadend ${path}: HTTP ${response.status}`),
      {status: response.status, loginSource, challengeRepeated: isRepeated({challenge, response})})
    const text = await response.text()
    return text ? JSON.parse(text) : {}
  }
  return {call, url, username, password}
}

export const waitForTvheadend = async ({client, seconds = 120}) => {
  const deadline = Date.now() + seconds * 1000
  while (Date.now() < deadline) {
    const reachable = await client.call('serverinfo').then(() => true, (error) => error.status === 401)
    if (reachable) return
    await sleep(2000)
  }
  throw new Error(`No reply from TVHeadend within ${seconds} s.`)
}

export const configureBasics = async ({client, timezone}) => {
  await client.call('config/save', {node: {tvhtime_update_enabled: true, tvhtime_tolerance: 5000}})
  await client.call('epggrab/config/save', {node: {epgdb_periodicsave: 1}})
  const configs = (await client.call('dvr/config/grid')).entries
  for (const config of configs) {
    await client.call('idnode/save', {node: {uuid: config.uuid, storage: '/recordings'}})
  }
  return {timezone, dvrConfigs: configs.length}
}

export const ensureNetwork = async ({client, freetvboxdUrl, frequencies}) => {
  const networks = (await client.call('mpegts/network/grid?limit=100')).entries
  const allMuxes = (await client.call('mpegts/mux/grid?limit=500')).entries
  const pointsAtFreetvboxd = (network) => allMuxes.some((mux) => mux.network_uuid === network.uuid &&
    String(mux.iptv_url || '').startsWith(freetvboxdUrl))
  const existing = networks.find((network) => network.networkname === NETWORK_NAME) ||
    networks.find(pointsAtFreetvboxd)
  if (existing) await repairNetwork({client, network: existing})
  const uuid = existing?.uuid || (await client.call('mpegts/network/create', {
    class: 'iptv_network',
    conf: {networkname: NETWORK_NAME, pnetworkname: NETWORK_NAME, max_streams: 4,
      max_bandwidth: 0, max_timeout: STREAM_WAIT_SECONDS, scan_create: 1, service_sid: 0,
      bouquet: 0},
  })).uuid
  const muxes = allMuxes.filter((mux) => mux.network_uuid === uuid)
  const known = new Set(muxes.map((mux) => mux.iptv_url))
  const added = []
  for (const frequency of frequencies) {
    const url = `${freetvboxdUrl}/mux/${frequency}`
    if (known.has(url)) continue
    await client.call('mpegts/network/mux_create', {uuid, conf: {
      iptv_url: url, iptv_muxname: `${(frequency / 1e6).toFixed(3)} MHz`, enabled: 1,
      scan_state: 1}})
    added.push(frequency)
  }
  return {uuid, added}
}

export const scanUntilDone = async ({client, networkUuid, weakFrequencies = [],
  onProgress = () => {}, seconds = 900, pollMs = 2000, retries = SCAN_RETRIES,
  stallSeconds = SCAN_STALL_SECONDS}) => {
  const deadline = Date.now() + seconds * 1000
  const report = reportChannels({client, weakFrequencies, onProgress})
  const wait = () => waitForScan({client, networkUuid, report, deadline, seconds, pollMs,
    stallSeconds})
  let muxes = await wait()
  for (const {uuid} of failedScans(muxes)) {
    for (let attempt = 0; attempt < retries && !scannedOk(muxes, uuid); attempt++) {
      await client.call('idnode/save', {node: {uuid, scan_state: 1}})
      muxes = await wait()
    }
  }
  return muxes
}

export const assertChannelsComplete = async ({client}) => {
  const network = (await client.call('mpegts/network/grid?limit=100')).entries
    .find((entry) => entry.networkname === NETWORK_NAME)
  const muxes = network ? (await networkMuxes({client, networkUuid: network.uuid}))
    .filter(isEnabled) : []
  if (!muxes.length) throw new Error('TVHeadend has no scanned channels yet.')
  const unscanned = failedScans(muxes).filter((mux) => !mux.num_chn)
  if (unscanned.length) {
    throw new Error(`The channel search failed on ${unscanned.map(muxName).join(', ')}.`)
  }
  const unmapped = muxes.filter((mux) => mux.num_svc > 0 && !mux.num_chn)
  if (unmapped.length) {
    throw new Error(`The channels on ${unmapped.map(muxName).join(', ')} are not in the ` +
      'channel list yet.')
  }
}

export const settleMuxes = async ({client, muxes, weakFrequencies = [],
  stopMs = MUX_STOP_MS}) => {
  const isWeak = (mux) => weakFrequencies.includes(muxFrequency(mux))
  const {kept, copies} = splitCopies({muxes: muxes.filter(isEnabled), isWeak})
  await deleteMuxes({client, muxes: copies, stopMs})
  const toSkip = kept.filter((mux) => !mux.num_chn && (isWeak(mux) || mux.scan_result !== 1))
  const someStrong = kept.some((mux) => hasServices(mux) && !toSkip.includes(mux))
  const skipped = someStrong ? toSkip : toSkip.filter((mux) => !hasServices(mux))
  const staying = kept.filter((mux) => !skipped.includes(mux))
  if (!staying.some(hasServices)) {
    throw new Error(`The channel search got no TV data from ${kept.map(muxName).join(', ')}.`)
  }
  const weakGroups = await skipMuxes({client, muxes: skipped, stopMs})
  return {kept: staying.map((mux) => mux.name), removed: copies.map((mux) => mux.name), weakGroups}
}

export const mapChannels = async ({client}) => {
  const services = (await client.call('mpegts/service/grid?limit=1000')).entries
  await client.call('service/mapper/save', {node: {services: services.map((s) => s.uuid),
    encrypted: false, merge_same_name: false, check_availability: false, type_tags: true,
    provider_tags: false, network_tags: false}})
  await sleep(10000)
  await removeOrphanChannels({client})
  return (await client.call('channel/grid?limit=1000')).total
}

export const waitForNumbers = async ({client, networkUuid, waitMs = NUMBER_WAIT_MS, pollMs = 1000,
  retries = SCAN_RETRIES}) => {
  for (let attempt = 0; ; attempt++) {
    const missing = await numberlessAfter({client, waitMs, pollMs})
    if (!missing.length || attempt === retries) return missing.length
    for (const uuid of new Set(missing.map(({multiplex_uuid: mux}) => mux))) {
      await client.call('idnode/save', {node: {uuid, scan_state: 1}})
    }
    await waitForScan({client, networkUuid, report: async () => {}, pollMs, seconds: 120,
      deadline: Date.now() + 120000, stallSeconds: SCAN_STALL_SECONDS})
  }
}

export const removeOrphanChannels = async ({client}) => {
  const channels = (await client.call('channel/grid?limit=2000')).entries
  const orphans = channels.filter((channel) => !(channel.services || []).length)
  for (const channel of orphans) await client.call('idnode/delete', {uuid: channel.uuid})
  return orphans.length
}

export const recordTest = async ({client, seconds = 30, keep = false}) => {
  const channels = (await client.call('channel/grid?limit=1000')).entries
  const tags = (await client.call('channeltag/grid?limit=100')).entries
  const tvTag = tags.find((tag) => /^TV channels$/i.test(tag.name))?.uuid
  const tvChannels = tvTag ? channels.filter((c) => (c.tags || []).includes(tvTag)) : channels
  const channel = tvChannels.find((c) => /HD/.test(c.name)) || tvChannels[0] || channels[0]
  const others = tvChannels.filter((each) => each !== channel)
  if (!channel) throw new Error('No channels to test a recording with.')
  const start = Math.floor(Date.now() / 1000) + 10
  const {uuid} = await client.call('dvr/entry/create', {conf: {channel: channel.uuid, start,
    stop: start + seconds, title: {eng: 'Freetvbox install check'}, start_extra: 0,
    stop_extra: 0}})
  const deadline = Date.now() + (seconds + 90) * 1000
  while (Date.now() < deadline) {
    await sleep(5000)
    const done = (await client.call('dvr/entry/grid_finished?limit=50')).entries
      .find((entry) => entry.uuid === uuid)
    if (done) {
      const recording = {channel: channel.name, bytes: done.filesize, errors: done.errors}
      if (keep) {
        const spread = await otherFrequenciesFirst({client, channel, others})
        return {...recording, uuid, channels: [channel, ...spread].map(channelFacts)}
      }
      await deleteTest({client, uuid})
      return recording
    }
    const failed = (await client.call('dvr/entry/grid_failed?limit=50')).entries
      .find((entry) => entry.uuid === uuid)
    if (failed) {
      await client.call('idnode/delete', {uuid})
      throw new Error(`The test recording failed (${failed.status}).`)
    }
  }
  throw new Error('The test recording did not finish in time.')
}

export const deleteTest = ({client, uuid}) => client.call('idnode/delete', {uuid})

export const otherFrequenciesFirst = async ({client, channel, others}) => {
  const services = await client.call('mpegts/service/grid?limit=1000')
    .then(({entries}) => entries, () => [])
  const frequencyOf = ({uuid}) =>
    services.find((service) => service.channel?.includes(uuid))?.multiplex_uuid
  const seen = new Set([frequencyOf(channel)])
  const isNew = (other) => {
    const frequency = frequencyOf(other)
    if (!frequency || seen.has(frequency)) return false
    seen.add(frequency)
    return true
  }
  const fresh = others.filter(isNew)
  return [...fresh, ...others.filter((other) => !fresh.includes(other))]
}

const channelFacts = ({uuid, name}) => ({uuid, name})

const repairNetwork = async ({client, network}) => {
  const renamed = network.networkname !== NETWORK_NAME
  const waitsTooLittle = !(network.max_timeout >= STREAM_WAIT_SECONDS)
  if (!renamed && !waitsTooLittle) return
  await client.call('idnode/save', {node: {uuid: network.uuid, networkname: NETWORK_NAME,
    pnetworkname: NETWORK_NAME,
    max_timeout: Math.max(network.max_timeout || 0, STREAM_WAIT_SECONDS)}})
}

const numberlessAfter = async ({client, waitMs, pollMs}) => {
  const deadline = Date.now() + waitMs
  for (;;) {
    const {entries} = await client.call('mpegts/service/grid?limit=1000')
    const missing = entries.filter(({channel, lcn}) => channel?.length && !lcn)
    if (!missing.length || Date.now() >= deadline) return missing
    await sleep(pollMs)
  }
}

const reportChannels = ({client, weakFrequencies, onProgress}) => {
  let known = []
  let shown = ''
  return async (muxes) => {
    const services = await client.call('mpegts/service/grid?limit=1000')
      .then(({entries}) => entries || [], () => [])
    const names = channelNames({services, muxes, weakFrequencies})
    const added = names.filter((name) => !known.includes(name))
    known = [...known, ...added]
    const done = muxes.filter((mux) => mux.scan_state === 0).length
    const state = `${done}/${muxes.length}/${known.length}`
    if (state === shown) return
    shown = state
    onProgress({done, total: muxes.length, channels: known, added})
  }
}

const waitForScan = async ({client, networkUuid, report, deadline, seconds, pollMs,
  stallSeconds}) => {
  let previous = -1
  let progressed = Date.now()
  while (Date.now() < deadline && Date.now() - progressed < stallSeconds * 1000) {
    const muxes = await networkMuxes({client, networkUuid})
    const pending = muxes.filter((mux) => mux.scan_state !== 0)
    await report(muxes)
    if (!pending.length) return muxes
    const noneDone = pending.length === muxes.length
    if (noneDone || pending.length !== previous) progressed = Date.now()
    previous = pending.length
    await sleep(pollMs)
  }
  const muxes = await networkMuxes({client, networkUuid})
  if (muxes.some((mux) => mux.scan_state === 0)) return muxes
  throw new Error(`The channel search did not finish within ${seconds / 60} minutes.`)
}

const splitCopies = ({muxes, isWeak}) => {
  const worth = (mux) => [Number(mux.num_chn > 0), Number(!isWeak(mux)), mux.num_svc || 0]
  const better = (a, b) => worth(b).map((value, at) => value - worth(a)[at]).find(Boolean) || 0
  const streams = new Set()
  const kept = []
  const copies = []
  for (const mux of [...muxes].sort(better)) {
    const stream = hasServices(mux) && `${mux.onid}:${mux.tsid}`
    const isCopy = stream && streams.has(stream) && !mux.num_chn
    if (stream) streams.add(stream)
    if (isCopy) copies.push(mux)
    else kept.push(mux)
  }
  return {kept, copies}
}

const skipMuxes = async ({client, muxes, stopMs}) => {
  if (!muxes.length) return []
  const services = (await client.call('mpegts/service/grid?limit=1000')).entries
  await deleteMuxes({client, muxes, stopMs})
  return muxes.map((mux) => weakGroupOf({mux, services}))
}

const deleteMuxes = async ({client, muxes, stopMs}) => {
  for (const {uuid} of muxes) {
    await client.call('idnode/save', {node: {uuid, enabled: 0}})
    await sleep(stopMs)
    await client.call('idnode/delete', {uuid})
  }
}

const hasServices = (mux) => mux.num_svc > 0 && (mux.scan_result === 1 || mux.num_chn > 0)

const failedScans = (muxes) => muxes.filter((mux) => isEnabled(mux) && mux.scan_result !== 1)

const isEnabled = (mux) => mux.enabled === undefined || Number(mux.enabled) > 0

const scannedOk = (muxes, uuid) => muxes.find((mux) => mux.uuid === uuid)?.scan_result === 1

const muxName = (mux) => mux.name || mux.iptv_muxname || mux.iptv_url || mux.uuid

const networkMuxes = async ({client, networkUuid}) =>
  (await client.call('mpegts/mux/grid?limit=500')).entries
    .filter((mux) => mux.network_uuid === networkUuid)

const isRepeated = ({challenge, response}) => Boolean(challenge) &&
  response.headers.get('www-authenticate') === challenge

const authorizationFor = ({challenge, method, uri, username, password}) => {
  if (/^\s*basic/i.test(challenge || '')) {
    return `Basic ${Buffer.from(`${username}:${password}`).toString('base64')}`
  }
  const params = Object.fromEntries([...String(challenge).matchAll(/(\w+)=(?:"([^"]*)"|([^\s,]*))/g)]
    .map(([, key, quoted, bare]) => [key.toLowerCase(), quoted ?? bare]))
  const hash = (text) => crypto.createHash(/sha-256/i.test(params.algorithm || '') ? 'sha256' : 'md5')
    .update(text).digest('hex')
  const ha1 = hash(`${username}:${params.realm}:${password}`)
  const ha2 = hash(`${method}:${uri}`)
  const cnonce = crypto.randomBytes(8).toString('hex')
  const usesQop = (params.qop || '').split(',').map((q) => q.trim()).includes('auth')
  const response = usesQop
    ? hash(`${ha1}:${params.nonce}:00000001:${cnonce}:auth:${ha2}`)
    : hash(`${ha1}:${params.nonce}:${ha2}`)
  return `Digest ${[
    `username="${username}"`, `realm="${params.realm}"`, `nonce="${params.nonce}"`, `uri="${uri}"`,
    `algorithm=${params.algorithm || 'MD5'}`, `response="${response}"`,
    ...(params.opaque !== undefined ? [`opaque="${params.opaque}"`] : []),
    ...(usesQop ? ['qop=auth', 'nc=00000001', `cnonce="${cnonce}"`] : []),
  ].join(', ')}`
}

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))
