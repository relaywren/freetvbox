import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'

process.env.FREETVBOX_HOME = fs.mkdtempSync(path.join(os.tmpdir(), 'freetvbox-silent-'))
const {saveBoxState} = await import('../src/state.js')
const {ensureSshKey} = await import('../src/ssh-key.js')
const {connectToBox} = await import('../src/install.js')
const {findEveryBox, probeEveryBox} = await import('../src/silent-box.js')
const {describeBox} = await import('../src/guide.js')

const MAC = '0c:56:5c:8b:21:d4'
const WIFI_MAC = 'bc:14:ef:00:00:01'
const OTHER = '0c:56:5c:8b:33:e5'
const HOST = '192.168.1.40'
await saveBoxState({mac: MAC, state: {mac: MAC, wifiMac: WIFI_MAC, rootPassword: 'secret'}})
await ensureSshKey({mac: MAC})

const shellOf = ({mac = MAC, version = '1.0.1', wifiHost = null}) => ({kind: 'ssh', close: () => {},
  run: async () => ({code: 0, output: [mac, wifiHost ? `inet ${wifiHost}/24` : '',
    version ? `freetvbox/releases/tag/v${version}.` : ''].join('\n@@\n')})})

const refused = async () => { throw Object.assign(new Error('refused'), {code: 'connect'}) }

const search = ({table = `? (${HOST}) at ${MAC} on en0`, found = [],
  shell = shellOf({})}) => {
  const tried = []
  return findEveryBox({find: async () => found, readArp: async () => table,
    readMac: async ({host}) => table.includes(`(${host})`) ? /at (\S+)/.exec(table)[1] : null,
    openSsh: async ({host}) => {
      tried.push(host)
      return shell
    }}).then((boxes) => ({boxes, tried}))
}

test('a saved box whose TV program is down is found with its version', async () => {
  const {boxes} = await search({})
  assert.deepEqual(boxes, [{host: HOST, kind: 'installed', isSilent: true, mac: MAC, version: '1.0.1',
    wifiAddress: null, addresses: [{host: HOST, network: 'Ethernet'}]}])
  assert.equal(describeBox(boxes[0]), `${HOST}: Freetvbox 1.0.1 installed, but nothing shows on ` +
    'the TV (install again to repair or update)')
})

test('a saved box is found by its Wi-Fi address too, and without a version', async () => {
  const {boxes: [box]} = await search({table: `? (${HOST}) at ${WIFI_MAC} on en0`,
    shell: shellOf({wifiHost: HOST, version: null})})
  assert.deepEqual(box.addresses, [{host: HOST, network: 'Wi-Fi'}])
  assert.equal(box.version, null)
})

test('a box that answers is listed once, and no other device gets a login', async () => {
  const answering = {host: HOST, kind: 'installed', mac: MAC.toUpperCase(), addresses: []}
  assert.deepEqual(await search({found: [answering]}), {boxes: [answering], tried: []})
  assert.deepEqual(await search({table: `? (${HOST}) at ${OTHER} on en0`}), {boxes: [], tried: []})
  assert.deepEqual(await search({table: `? (${HOST}) at (incomplete) on en0`}),
    {boxes: [], tried: []})
})

test('a typed address of a box whose TV program is down gives the box', async () => {
  const access = {host: HOST, probe: async () => null, readMac: async () => MAC}
  assert.equal((await probeEveryBox({...access, openSsh: async () => shellOf({})})).version, '1.0.1')
  assert.equal(await probeEveryBox({...access, openSsh: refused}), null)
  assert.equal(await probeEveryBox({...access, readMac: async () => OTHER,
    openSsh: async () => assert.fail('a login was sent')}), null)
})

const connect = (more) => connectToBox({host: HOST, status: async () => null, openSsh: refused,
  readMac: async () => MAC, openTelnet: refused, tidy: async () => {}, remember: async () => {},
  ...more})

test('a saved box that does not answer gets no Service Mode advice', async () => {
  await assert.rejects(connect({}), (error) => {
    assert.equal(error.message, `The box at ${HOST} isn't answering.`)
    assert.doesNotMatch(error.advice, /Service Mode/)
    return true
  })
  await assert.rejects(connect({readMac: async () => OTHER}), /refused/)
})
