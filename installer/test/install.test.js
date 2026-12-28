import {test} from 'node:test'
import assert from 'node:assert/strict'
import {confirmBootSettings, finishTvheadendSetup, markSetupPendingCommand, readRemoteLearnt,
  readWifiAddress, remoteKeysLearnt, tryTvOnBox, waitForLiveChannelSetup,
  withoutTestLeft} from '../src/install.js'

const recordingShell = () => {
  const commands = []
  return {commands, run: async (command) => {
    commands.push(command)
    return {code: 0, output: ''}
  }}
}

const facts = {original: 'MEMCONFIG_ORIGINAL', environment: {}}

const confirms = (shell) => shell.commands.some((command) => command.includes('MEMCONFIG'))

test('boot settings stay unconfirmed while SSH does not answer', async () => {
  const shell = recordingShell()
  const openSsh = async () => { throw new Error('refused') }
  await assert.rejects(confirmBootSettings({shell, facts, address: '192.168.1.51',
    keyFile: '/key', openSsh, tries: 2, pauseMs: 1}), /No SSH reply from the box/)
  assert.equal(confirms(shell), false)
})

test('boot settings are confirmed once SSH answers', async () => {
  const shell = recordingShell()
  let attempts = 0
  const openSsh = async () => {
    attempts += 1
    if (attempts < 2) throw new Error('not yet')
    return {close: () => {}}
  }
  await confirmBootSettings({shell, facts, address: '192.168.1.51', keyFile: '/key', openSsh,
    tries: 3, pauseMs: 1}).catch(() => {})
  assert.equal(attempts, 2)
  assert.equal(confirms(shell), true)
})

const trialOf = ({isInstalled, result}) => {
  const calls = []
  const tvHold = {release: async () => calls.push('release'), hold: async () => calls.push('hold'),
    beatAt: () => calls.push('beat')}
  const trialRun = {}
  const work = tryTvOnBox({shell: recordingShell(), address: '192.168.1.51', tvHold, trialRun,
    isInstalled,
    recording: {uuid: 'a'.repeat(32), channels: []},
    play: async () => [{part: 'live TV', result, detail: 'no picture and no sound'}]})
  return {calls, trialRun, work}
}

test('a failed part of the TV trial stops a new install and names the part', async () => {
  const {work, trialRun} = trialOf({isInstalled: false, result: 'failed'})
  await assert.rejects(work, /live TV: no picture and no sound/)
  assert.equal(trialRun.step, 'live TV')
})

test('a failed part of the TV trial does not stop an update of an installed box', async () => {
  const {work, calls} = trialOf({isInstalled: true, result: 'failed'})
  assert.equal((await work)[0].result, 'failed')
  assert.deepEqual(calls, ['release', 'hold', 'beat'])
})

test('the test recording is deleted after a failure and after a pass', async () => {
  const calls = []
  const client = {call: async (name, {uuid}) => calls.push([name, uuid])}
  await assert.rejects(withoutTestLeft({client, uuid: 'x',
    work: async () => { throw new Error('no picture') }}), /no picture/)
  assert.equal(await withoutTestLeft({client, uuid: 'x', work: async () => 'done'}), 'done')
  await withoutTestLeft({client, work: async () => null})
  assert.deepEqual(calls, [['idnode/delete', 'x'], ['idnode/delete', 'x']])
})

test('Wi-Fi address comes from the box status', async () => {
  const status = async () => ({wifi: {state: 'loaded', address: '192.168.1.51'}})
  assert.equal(await readWifiAddress({host: 'box', status}), '192.168.1.51')
})

test('no Wi-Fi address when Wi-Fi is off', async () => {
  const status = async () => ({wifi: {state: 'off', address: ''}})
  assert.equal(await readWifiAddress({host: 'box', status}), null)
})

const webAppShell = (outputs) => {
  const commands = []
  return {commands, run: async (command) => {
    commands.push(command)
    return {code: 0, output: outputs.length > 1 ? outputs.shift() : outputs[0]}
  }}
}

const answeringTvheadend = {call: async () => ({})}

test('the install waits until the web app has restarted TVHeadend', async () => {
  const shell = webAppShell(['SATIP_SETUP LIVE_ACCESS', 'SATIP_SETUP TVHEADEND_RESTART',
    'SATIP_SETUP READY'])
  await waitForLiveChannelSetup({shell, client: answeringTvheadend, pauseMs: 1})
  assert.equal(shell.commands.length, 3)
})

test('the install does not wait for a web app that is not running', async () => {
  const shell = webAppShell(['WEB_APP_STOPPED'])
  await waitForLiveChannelSetup({shell, client: answeringTvheadend, pauseMs: 1})
  assert.equal(shell.commands.length, 1)
})

test('the install stops when the web app never finishes the TVHeadend set-up', async () => {
  const shell = webAppShell(['SATIP_SETUP RTSP_PORT'])
  await assert.rejects(waitForLiveChannelSetup({shell, client: answeringTvheadend, seconds: 0.05,
    pauseMs: 1}), /did not finish setting up TVHeadend/)
})

test('the install marks TVHeadend set-up as done, then waits for the web app restart', async () => {
  const shell = webAppShell(['', 'SATIP_SETUP READY'])
  await finishTvheadendSetup({shell, client: answeringTvheadend, pauseMs: 1})
  assert.match(shell.commands[0], /touch \/tmp\/sda1\/freetvbox\/tvheadend-setup.done/)
  assert.match(shell.commands[0], /rm -f \/tmp\/sda1\/freetvbox\/tvheadend-setup.pending/)
  assert.match(shell.commands[1], /SATIP_SETUP/)
})

test('a new install holds the web app restart until set-up is done', () => {
  assert.match(markSetupPendingCommand(),
    /rm -f \S+tvheadend-setup.done; touch \S+tvheadend-setup.pending/)
})

const ALL_KEYS = 'up\t1\ndown\t2\nleft\t3\nright\t4\nok\t5\nback\t6\nvolup\t7\nvoldown\t8\nmute\t9\n'

test('a remote is learnt when every key has a code, with or without the text key', () => {
  assert.equal(remoteKeysLearnt(ALL_KEYS), true)
  assert.equal(remoteKeysLearnt(`${ALL_KEYS}text\t10\n`), true)
})

test('a missing or partial remote key file is not learnt', () => {
  assert.equal(remoteKeysLearnt(''), false)
  assert.equal(remoteKeysLearnt('up\t1\ndown\t2\n'), false)
})

test('the box is asked for the learnt keys, and a failed read gives no answer', async () => {
  const run = async (command) => ({output: ALL_KEYS, code: 0, command})
  const asked = []
  const connect = async () => ({run: async (command) => (asked.push(command), run(command)),
    close: () => {}})
  assert.equal(await readRemoteLearnt({address: 'box', secrets: {}, connect}), true)
  assert.match(asked[0], /\/tmp\/sda1\/freetvbox\/remote-keys\.txt/)
  assert.equal(await readRemoteLearnt({address: 'box', secrets: {},
    connect: async () => { throw new Error('down') }}), null)
})
