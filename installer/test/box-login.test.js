import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {startTelnetServer} from './telnet-server-fixture.js'

process.env.FREETVBOX_HOME = fs.mkdtempSync(path.join(os.tmpdir(), 'freetvbox-login-'))
const {boxDirectory, knownBoxes, loadBoxState, saveBoxState} = await import('../src/state.js')
const {ensureSshKey} = await import('../src/ssh-key.js')
const {knownHostsFileFor} = await import('../src/ssh.js')
const {connectToBox} = await import('../src/install.js')
const {openShell} = await import('../src/telnet.js')
const {freetvboxdStatus} = await import('../src/discover.js')
const {neighbourMac, passwordForBox} = await import('../src/box-login.js')
const {labelBoxes} = await import('../src/uninstall-target.js')

const FIRST = {mac: '0c:56:5c:8b:21:d4', rootPassword: 'first-secret'}
const SECOND = {mac: '0c:56:5c:8b:33:e5', rootPassword: 'second-secret'}
for (const state of [FIRST, SECOND]) await saveBoxState({mac: state.mac, state})

const secretsSentTo = async ({name, accepts, use}) => {
  const server = await startTelnetServer({name, accepts})
  const openTelnet = (access) => openShell({...access, port: server.port, timeoutMs: 3000})
  await use(openTelnet).then((shell) => shell?.close?.(), () => {})
  await server.close()
  return server.received.filter((line) => /secret/.test(line))
}

const connect = (more) => (openTelnet) => connectToBox({host: '127.0.0.1', openTelnet,
  status: async () => null, tidy: async () => {}, ...more})

const search = (name) => (openTelnet) => labelBoxes({open: openTelnet,
  boxes: [{host: '127.0.0.1', kind: 'service-mode', banner: `${name} login:`}]})

test('a device that does not name a saved box gets no password', async () => {
  for (const name of ['freetvbox', 'freetvbox-ffff', 'router', 'x-freetvbox-21d4x']) {
    for (const use of [connect(), search(name)]) {
      assert.deepEqual(await secretsSentTo({name, use}), [], name)
    }
  }
})

test('a box that gives its exact name gets its own password only', async () => {
  for (const use of [connect(), search('freetvbox-21d4')]) {
    assert.deepEqual(await secretsSentTo({name: 'freetvbox-21d4', accepts: 'first-secret', use}),
      ['first-secret'])
    assert.deepEqual(await secretsSentTo({name: 'freetvbox-21d4', use}), ['first-secret'])
  }
})

test('/status and the telnet name must be about the same box', async () => {
  const status = async () => ({mac: SECOND.mac})
  assert.deepEqual(await secretsSentTo({name: 'freetvbox-21d4', use: connect({status})}), [])
  assert.deepEqual(await secretsSentTo({name: 'freetvbox-33e5', use: connect({status})}),
    ['second-secret'])
})

test('the password of this install stays here when the prompt names another box', async () => {
  const status = async () => ({mac: SECOND.mac})
  const use = connect({status, password: 'new-secret'})
  assert.deepEqual(await secretsSentTo({name: 'freetvbox-21d4', use}), [])
  for (const name of ['freetvbox-33e5', 'freetvbox', 'M616T', '(none)']) {
    assert.deepEqual(await secretsSentTo({name, accepts: 'new-secret', use}), ['new-secret'], name)
  }
  assert.deepEqual(await secretsSentTo({name: 'M616T', accepts: 'new-secret',
    use: connect({password: 'new-secret'})}), ['new-secret'])
})

test('nothing is sent after a changed SSH host key', async () => {
  await ensureSshKey({mac: FIRST.mac})
  const changed = Object.assign(new Error('The SSH host key changed.'), {code: 'host-key'})
  const refusals = []
  assert.deepEqual(await secretsSentTo({name: 'freetvbox-21d4', use: (openTelnet) =>
    connect({status: async () => ({mac: FIRST.mac}), openSsh: async () => { throw changed }})(
      openTelnet).catch((error) => refusals.push(error))}), [])
  assert.deepEqual(refusals, [changed])
})

test('a box without its name in the prompt is known by its real MAC address', async () => {
  const passwordOf = (readMac) => passwordForBox({host: '192.168.1.40', readMac})('M616T login: ')
  assert.equal(await passwordOf(async () => '0C:56:5C:8B:33:E5'), 'second-secret')
  assert.equal(await passwordOf(async () => 'aa:bb:cc:dd:ee:ff'), null)
  assert.equal(await passwordOf(async () => null), null)
})

test('two saved boxes with the same name end get no password', async () => {
  const readBoxes = async () => [FIRST, {mac: '00:00:00:00:21:d4', rootPassword: 'other-secret'}]
  assert.equal(await passwordForBox({host: 'x', readBoxes})('freetvbox-21d4 login: '), null)
})

test('the MAC address comes from the line of this address only, on each system', async () => {
  const tables = {
    mac: '? (192.168.1.40) at c:56:5c:8b:21:d4 on en0 ifscope [ethernet]',
    windows: '  192.168.1.40          0c-56-5c-8b-21-d4     dynamic',
    linux: '192.168.1.4      0x1  0x2  aa:aa:aa:aa:aa:aa  *  eth0\n' +
      '192.168.1.40     0x1  0x2  0c:56:5c:8b:21:d4  *  eth0',
  }
  for (const table of Object.values(tables)) {
    assert.equal(await neighbourMac({host: '192.168.1.40', readTable: async () => table}), FIRST.mac)
  }
  assert.equal(await neighbourMac({host: '192.168.1.4', readTable: async () => tables.mac}), null)
})

test('a value that is not a MAC address never becomes a folder', async () => {
  for (const mac of ['../../../../.ssh', '..', '', 'aa:bb', null, `${FIRST.mac}/..`]) {
    assert.throws(() => boxDirectory(mac), /no valid MAC address/)
    await assert.rejects(loadBoxState(mac), /no valid MAC address/)
  }
})

test('/status with a path as its MAC address gives no MAC address', async (context) => {
  const http = await import('node:http')
  const server = http.createServer((request, response) => response.end(JSON.stringify(
    {mac: '../../../../.ssh', tuners: []})))
  const started = await new Promise((resolve) => {
    server.once('error', () => resolve(false)).listen(9990, '127.0.0.1', () => resolve(true))
  })
  if (!started) return context.skip('port 9990 is in use')
  assert.equal((await freetvboxdStatus({host: '127.0.0.1'})).mac, null)
  server.closeAllConnections()
  await new Promise((resolve) => server.close(resolve))
})

test('a stray file between the box folders does not stop the command', async () => {
  fs.writeFileSync(path.join(process.env.FREETVBOX_HOME, 'boxes', '.DS_Store'), 'x')
  assert.deepEqual((await knownBoxes()).map(({mac}) => mac).sort(), [FIRST.mac, SECOND.mac])
})

const openSilent = async ({host, seen = null}) => {
  const tried = []
  const shell = {kind: 'ssh'}
  const connected = await connectToBox({host, status: async () => null, readMac: async () => seen,
    tidy: async () => {}, remember: async () => {},
    openSsh: async ({keyFile}) => {
      tried.push(keyFile)
      return shell
    },
    openTelnet: async () => { throw Object.assign(new Error('refused'), {code: 'connect'}) }})
    .catch(() => null)
  return {connected: connected === shell, tried}
}

test('a box whose TV program is down opens over SSH with its saved key', async () => {
  const wifiMac = 'bc:14:ef:00:00:01'
  await saveBoxState({mac: SECOND.mac, state: {...SECOND, wifiMac}})
  const first = await ensureSshKey({mac: FIRST.mac})
  const second = await ensureSshKey({mac: SECOND.mac})
  const publicKey = fs.readFileSync(`${first}.pub`, 'utf8').split(' ').slice(0, 2).join(' ')
  fs.writeFileSync(knownHostsFileFor(first), `192.168.1.40 ${publicKey}\n`)
  assert.deepEqual(await openSilent({host: '192.168.1.41', seen: SECOND.mac}),
    {connected: true, tried: [second]})
  assert.deepEqual(await openSilent({host: '192.168.1.41', seen: wifiMac}),
    {connected: true, tried: [second]})
  assert.deepEqual(await openSilent({host: '192.168.1.40'}), {connected: true, tried: [first]})
})

test('a silent device that is not a saved box gets no SSH key', async () => {
  assert.deepEqual(await openSilent({host: '192.168.1.99'}), {connected: false, tried: []})
  assert.deepEqual(await openSilent({host: '192.168.1.40', seen: 'aa:bb:cc:dd:ee:ff'}),
    {connected: false, tried: []})
})
