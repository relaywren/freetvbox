import {test} from 'node:test'
import assert from 'node:assert/strict'
import {otherFrequenciesFirst} from '../src/tvheadend.js'
import {scanUntilDone, settleMuxes, ensureNetwork, assertChannelsComplete, STREAM_WAIT_SECONDS,
  waitForNumbers}
  from '../src/tvheadend.js'

const NETWORK = 'net-1'

const fakeTvheadend = ({muxes, outcomes = {}}) => {
  const calls = []
  const rows = muxes.map((mux) => ({network_uuid: NETWORK, scan_state: 1, scan_result: 0, ...mux}))
  const nextResult = (uuid) => (outcomes[uuid] || []).shift() ?? 1
  const finishScans = () => {
    for (const row of rows.filter((mux) => mux.scan_state !== 0)) {
      row.scan_state = 0
      row.scan_result = nextResult(row.uuid)
    }
  }
  const call = async (path, fields) => {
    calls.push({path, fields})
    if (path.startsWith('mpegts/mux/grid')) {
      const snapshot = {entries: rows.map((row) => ({...row}))}
      finishScans()
      return snapshot
    }
    if (path === 'idnode/save') {
      const row = rows.find((mux) => mux.uuid === fields.node.uuid)
      if (row && fields.node.scan_state === 1) row.scan_state = 1
      return {}
    }
    return {}
  }
  return {calls, rows, client: {call}}
}

const rescans = (calls) => calls.filter(({path, fields}) =>
  path === 'idnode/save' && fields.node.scan_state === 1).map(({fields}) => fields.node.uuid)

const scan = (client) => scanUntilDone({client, networkUuid: NETWORK, pollMs: 1})

test('a clean scan returns every mux without rescans', async () => {
  const {client, calls} = fakeTvheadend({muxes: [{uuid: 'a', name: '177.500 MHz'},
    {uuid: 'b', name: '184.500 MHz'}]})
  const muxes = await scan(client)
  assert.deepEqual(muxes.map((mux) => mux.scan_result), [1, 1])
  assert.deepEqual(rescans(calls), [])
})

test('failed muxes are rescanned one at a time until they succeed', async () => {
  const {client, calls} = fakeTvheadend({
    muxes: [{uuid: 'a', name: '177.500 MHz'}, {uuid: 'b', name: '184.500 MHz'},
      {uuid: 'c', name: '191.500 MHz'}],
    outcomes: {b: [2], c: [2, 2]},
  })
  const muxes = await scan(client)
  assert.deepEqual(muxes.map((mux) => mux.scan_result), [1, 1, 1])
  assert.deepEqual(rescans(calls), ['b', 'c', 'c'])
})

test('a mux that keeps failing does not stop the scan', async () => {
  const {client} = fakeTvheadend({
    muxes: [{uuid: 'a', name: '177.500 MHz'}, {uuid: 'b', name: '226.500 MHz'}],
    outcomes: {b: [2, 2, 2]},
  })
  const muxes = await scan(client)
  assert.deepEqual(muxes.map((mux) => mux.scan_result), [1, 2])
})

test('a mux that never finishes does not stop the scan', async () => {
  const rows = [{uuid: 'a', network_uuid: NETWORK, scan_state: 0, scan_result: 1},
    {uuid: 'b', network_uuid: NETWORK, scan_state: 2, scan_result: 0}]
  const client = {call: async (path) => path.startsWith('mpegts/mux/grid') ? {entries: rows} : {}}
  const muxes = await scanUntilDone({client, networkUuid: NETWORK, pollMs: 1, seconds: 0.02})
  assert.equal(muxes.length, 2)
})

test('a scan that makes no progress ends long before the time limit', async () => {
  const rows = [{uuid: 'a', network_uuid: NETWORK, scan_state: 0, scan_result: 1},
    {uuid: 'b', network_uuid: NETWORK, scan_state: 1, scan_result: 1}]
  const client = {call: async (path) => path.startsWith('mpegts/mux/grid') ? {entries: rows} : {}}
  const muxes = await scanUntilDone({client, networkUuid: NETWORK, pollMs: 1, stallSeconds: 0.02})
  assert.equal(muxes.length, 2)
})

test('a scan that finishes no mux at all still fails', async () => {
  const rows = [{uuid: 'b', network_uuid: NETWORK, scan_state: 2, scan_result: 0}]
  const client = {call: async (path) => path.startsWith('mpegts/mux/grid') ? {entries: rows} : {}}
  await assert.rejects(scanUntilDone({client, networkUuid: NETWORK, pollMs: 1, seconds: 0.02}),
    /did not finish/)
})

const MHZ = 1e6

const muxAt = ({mhz, tsid, services = 8, channels = 0, result = 1}) => ({uuid: `mux-${mhz}`,
  name: `${mhz} MHz`, iptv_url: `http://127.0.0.1:9990/mux/${mhz * MHZ}`, onid: 1, tsid,
  num_svc: services, num_chn: channels, scan_result: result, scan_state: 0, enabled: 1})

const settle = async ({muxes, weak = [], services = []}) => {
  const deleted = []
  const client = {call: async (path, fields) => {
    if (path === 'idnode/delete') deleted.push(fields.uuid)
    return {entries: services}
  }}
  const settled = await settleMuxes({client, muxes, weakFrequencies: weak.map((mhz) => mhz * MHZ),
    stopMs: 0})
  return {...settled, deleted}
}

const sbsServices = [
  {multiplex_uuid: 'mux-536.5', svcname: 'SBS Chill', lcn: 3, dvb_servicetype: 2},
  {multiplex_uuid: 'mux-536.5', svcname: 'SBS Viceland', lcn: 31},
  {multiplex_uuid: 'mux-536.5', svcname: 'SBS', lcn: 30},
  {multiplex_uuid: 'mux-177.5', svcname: '7', lcn: 7},
]

test('a weak group is skipped, named and removed, and the rest stays', async () => {
  const settled = await settle({weak: [536.5], services: sbsServices,
    muxes: [muxAt({mhz: 177.5, tsid: 1}), muxAt({mhz: 536.5, tsid: 2})]})
  assert.deepEqual(settled.kept, ['177.5 MHz'])
  assert.deepEqual(settled.deleted, ['mux-536.5'])
  assert.deepEqual(settled.weakGroups, [{frequency: 536.5 * MHZ, name: 'SBS', channels: 3}])
})

test('a group with no TV data is skipped instead of stopping the install', async () => {
  const settled = await settle({muxes: [muxAt({mhz: 177.5, tsid: 1}),
    muxAt({mhz: 226.5, tsid: 0, services: 0, result: 2})]})
  assert.deepEqual(settled.deleted, ['mux-226.5'])
  assert.deepEqual(settled.weakGroups,
    [{frequency: 226.5 * MHZ, name: undefined, channels: 0}])
})

test('a strong copy wins over a weak one with more services', async () => {
  const settled = await settle({weak: [536.5], muxes: [muxAt({mhz: 536.5, tsid: 1, services: 14}),
    muxAt({mhz: 184.5, tsid: 1, services: 4})]})
  assert.deepEqual(settled.kept, ['184.5 MHz'])
  assert.deepEqual(settled.removed, ['536.5 MHz'])
  assert.deepEqual(settled.weakGroups, [])
})

test('a second install in bad weather keeps every group that has channels', async () => {
  const settled = await settle({weak: [177.5, 184.5], muxes: [
    muxAt({mhz: 177.5, tsid: 1, channels: 8}),
    muxAt({mhz: 184.5, tsid: 2, channels: 14, services: 14, result: 2}),
    muxAt({mhz: 536.5, tsid: 2, services: 20})]})
  assert.deepEqual(settled.kept, ['184.5 MHz', '177.5 MHz'])
  assert.deepEqual(settled.deleted, ['mux-536.5'])
  assert.deepEqual(settled.weakGroups, [])
})

test('when every group is weak, the install adds them instead of having no channels', async () => {
  const settled = await settle({weak: [177.5, 536.5],
    muxes: [muxAt({mhz: 177.5, tsid: 1}), muxAt({mhz: 536.5, tsid: 2})]})
  assert.equal(settled.kept.length, 2)
  assert.deepEqual(settled.weakGroups, [])
})

test('no TV data on any group stops the install and names the frequencies', async () => {
  await assert.rejects(settle({muxes: [muxAt({mhz: 226.5, tsid: 0, services: 0, result: 2})]}),
    /no TV data from 226\.5 MHz/)
})

test('a disabled mux does not fail the scan', async () => {
  const {client} = fakeTvheadend({
    muxes: [{uuid: 'a', name: '177.500 MHz'}, {uuid: 'b', name: '226.500 MHz', enabled: 0}],
    outcomes: {b: [0, 0, 0]},
  })
  const muxes = await scan(client)
  assert.equal(muxes.length, 2)
})

const networkClient = ({networks}) => {
  const calls = []
  const call = async (path, fields) => {
    calls.push({path, fields})
    if (path.startsWith('mpegts/network/grid')) return {entries: networks}
    if (path.startsWith('mpegts/mux/grid')) return {entries: []}
    if (path === 'mpegts/network/create') return {uuid: 'new-net'}
    return {}
  }
  return {calls, client: {call}}
}

test('a new network waits long enough for a busy tuner', async () => {
  const {client, calls} = networkClient({networks: []})
  await ensureNetwork({client, freetvboxdUrl: 'http://127.0.0.1:9990', frequencies: []})
  const create = calls.find(({path}) => path === 'mpegts/network/create')
  assert.equal(create.fields.conf.max_timeout, STREAM_WAIT_SECONDS)
})

test('an existing network with no stream wait gets one', async () => {
  const {client, calls} = networkClient({networks: [{uuid: 'old', networkname: 'Freetvbox',
    max_timeout: 0}]})
  await ensureNetwork({client, freetvboxdUrl: 'http://127.0.0.1:9990', frequencies: []})
  const save = calls.find(({path}) => path === 'idnode/save')
  assert.equal(save.fields.node.uuid, 'old')
  assert.equal(save.fields.node.max_timeout, STREAM_WAIT_SECONDS)
})

test('an existing network that already waits long enough is left alone', async () => {
  const {client, calls} = networkClient({networks: [{uuid: 'old', networkname: 'Freetvbox',
    max_timeout: 30}]})
  await ensureNetwork({client, freetvboxdUrl: 'http://127.0.0.1:9990', frequencies: []})
  assert.equal(calls.some(({path}) => path === 'idnode/save'), false)
})

const scannedClient = (muxes) => ({call: async (path) => {
  if (path.startsWith('mpegts/network/grid')) {
    return {entries: [{uuid: NETWORK, networkname: 'Freetvbox'}]}
  }
  if (path.startsWith('mpegts/mux/grid')) {
    return {entries: muxes.map((mux) => ({network_uuid: NETWORK, enabled: 1, ...mux}))}
  }
  return {}
}})

const fullMux = {name: '177.500 MHz', scan_result: 1, num_svc: 8, num_chn: 8}

test('a complete channel list passes the import check', async () => {
  await assertChannelsComplete({client: scannedClient([fullMux])})
})

test('a failed multiplex blocks the import', async () => {
  const client = scannedClient([fullMux, {name: '226.500 MHz', scan_result: 2, num_svc: 0}])
  await assert.rejects(assertChannelsComplete({client}), /search failed on 226\.500 MHz/)
})

test('a failed scan of a multiplex that has channels does not block the import', async () => {
  await assertChannelsComplete({client: scannedClient([fullMux,
    {name: '184.500 MHz', scan_result: 2, num_svc: 14, num_chn: 14}])})
})

test('scanned services with no channels block the import', async () => {
  const client = scannedClient([fullMux, {name: '184.500 MHz', scan_result: 1, num_svc: 14,
    num_chn: 0}])
  await assert.rejects(assertChannelsComplete({client}), /184\.500 MHz are not in the channel list/)
})

test('no scanned multiplexes blocks the import', async () => {
  await assert.rejects(assertChannelsComplete({client: scannedClient([])}), /no scanned channels/)
})

const numberedClient = ({numberAfterScans}) => {
  const state = {scans: 0}
  const muxes = [{uuid: 'seven', network_uuid: 'n', scan_state: 0, scan_result: 1},
    {uuid: 'abc', network_uuid: 'n', scan_state: 0, scan_result: 1}]
  const service = (uuid, mux, lcn) => ({uuid, multiplex_uuid: mux, svcname: uuid, lcn, channel: [uuid]})
  return {state, call: async (path, fields) => {
    if (path === 'idnode/save') state.scans += fields.node.uuid === 'seven' ? 1 : 100
    if (path.startsWith('mpegts/mux/grid')) return {entries: muxes}
    return {entries: [service('ABC TV', 'abc', 2), {uuid: 'data', multiplex_uuid: 'abc', lcn: 0, channel: []},
      service('7 Sydney', 'seven', state.scans >= numberAfterScans ? 7 : 0)]}
  }}
}

test('a frequency whose channels have no number yet is read again, and no other one', async () => {
  const client = numberedClient({numberAfterScans: 1})
  assert.equal(await waitForNumbers({client, networkUuid: 'n', waitMs: 5, pollMs: 1}), 0)
  assert.equal(client.state.scans, 1)
})

test('channels that never get a number end the wait after two more reads', async () => {
  const client = numberedClient({numberAfterScans: 9})
  assert.equal(await waitForNumbers({client, networkUuid: 'n', waitMs: 5, pollMs: 1}), 1)
  assert.equal(client.state.scans, 2)
})

test('the channel change uses another frequency first', async () => {
  const services = [['a', 1], ['b', 1], ['c', 2], ['d', 2], ['e', 3]]
    .map(([channel, frequency]) => ({channel: [channel], multiplex_uuid: frequency}))
  const [channel, ...others] = ['a', 'b', 'c', 'd', 'e'].map((uuid) => ({uuid}))
  const order = async (client) => (await otherFrequenciesFirst({client, channel, others}))
    .map(({uuid}) => uuid).join('')
  assert.equal(await order({call: async () => ({entries: services})}), 'cebd')
  assert.equal(await order({call: async () => { throw new Error('gone') }}), 'bcde')
})
