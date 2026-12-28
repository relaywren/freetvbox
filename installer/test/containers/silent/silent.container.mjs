import {test, before, beforeEach, after} from 'node:test'
import assert from 'node:assert/strict'
import {execFile, execFileSync, spawn} from 'node:child_process'
import fs from 'node:fs'
import {promisify} from 'node:util'
import {newHostKey} from '../../ssh-server-fixture.js'

process.env.FREETVBOX_HOME = '/var/tmp/computer'
const {boxDirectory, saveBoxState} = await import('../../../src/state.js')
const {ensureSshKey} = await import('../../../src/ssh-key.js')
const {openSshShell} = await import('../../../src/ssh.js')
const {install} = await import('../../../src/install.js')
const {holdRestarts} = await import('../../../src/restart-hold.js').catch(() => ({}))
const {placeStageCommand} = await import('../../../src/staged-files.js').catch(() => ({}))
const {installedMemconfig} = await import('../../../src/memconfig.js')

const HOST = '127.0.0.1'
const HOME = '/root/freetvbox'
const DATA = '/tmp/sda1/freetvbox'
const MAC = fs.readFileSync('/sys/class/net/eth0/address', 'utf8').trim()
const ORIGINAL = 'vmalloc=380m bmem=768m@1279m bmem=970m@2099m'
const STOPS_AT = 'Save the release source for updates'
const HERE = '/v/installer/test/containers/silent'

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))
const read = (file) => fs.existsSync(file) ? fs.readFileSync(file, 'utf8').trim() : null
const linesIn = (file) => (read(file) ?? '').split('\n').filter(Boolean).length
const write = (file, text) => fs.writeFileSync(file, text, {mode: 0o755})

const until = async (isDone, what, seconds = 60) => {
  for (let at = 0; at < seconds * 20; at++) {
    if (await isDone()) return
    await sleep(50)
  }
  assert.fail(`waited ${seconds} s for ${what}`)
}

const frozen = ({version, seconds}) => `#!/bin/sh
# freetvbox/releases/tag/v${version}. 
touch /tmp/freetvbox-nexus-opened
exec sleep ${seconds}
`

const working = (version) => `#!/usr/local/bin/node
// freetvbox/releases/tag/v${version}.
require('node:http').createServer((request, response) => response.end(JSON.stringify(
  {version: '${version}', mac: '${MAC}', tuners: [1, 2, 3, 4], health: 'ok'}))).listen(9990)
`

const receiver = () => {
  const file = '/v/installer/receiver/receive-files'
  return fs.existsSync(file) ? {'receive-files': fs.readFileSync(file)} : {}
}

const payload = (freetvboxd = working('1.0.6')) => {
  const script = (file) => fs.readFileSync(`/v/${file}`)
  return {manifest: {built: 'now', version: '1.0.6', files: {}}, welcome: {}, compat: {},
    copy: receiver(),
    home: {'boot.sh': script('boot-hook/boot.sh'), 'update.sh': script('boot-hook/update.sh')},
    data: {'watchdog.sh': script('freetvboxd/watchdog.sh'), 'start-alpine.sh': Buffer.from('#!/bin/sh\n'),
      'freetvbox-games': Buffer.alloc(6e6, 7), freetvboxd: Buffer.from(freetvboxd)}}
}

const facts = () => ({mac: MAC, installed: true, tuners: 4, firmware: {id: 'known', name: 'M616T'},
  hashes: {}, phoenix: null, identity: {model: 'M616T',
  chips: ['brcm,bcm7439b0'], boltVersion: '1.29.2685', factoryVersion: '1.0.1832', tuners: 4},
  original: ORIGINAL, environment: {MEMCONFIG: installedMemconfig({original: ORIGINAL})},
  storage: {ok: true, freeGb: 500, sizeGb: 900, oldRecordings: 0}})

const pretendUi = ({onStep = () => {}, answer = true} = {}) => {
  const said = []
  const say = (text) => said.push(text)
  return {said, info: say, warn: say, title: say, line: () => {}, table: () => {},
    interactive: () => false, confirm: async () => answer,
    step: async (label, work) => {
      said.push(label)
      if (label === STOPS_AT) throw new Error(STOPS_AT)
      await onStep(label)
      return work()
    }}
}

const update = ({ui = pretendUi(), files = payload(), look = async () => facts()} = {}) =>
  install({host: HOST, mac: MAC, ui, look, readPayload: async () => files,
    options: {chosen: null, skipInternetCheck: true}}).then((result) => ({result, ui}),
    (error) => ({error, ui}))

const arrived = ({error, ui}) => assert.match(error?.message ?? '', new RegExp(STOPS_AT),
  `${error?.message} ${error?.advice}\n${ui.said.join('\n')}`)

const start = (seconds = 0) => spawn('sh', [`${HERE}/start-box.sh`, String(seconds)],
  {detached: true, stdio: 'ignore'}).unref()

const openBox = () => openSshShell({host: HOST, keyFile: `${boxDirectory(MAC)}/id_ed25519`})

const answersSsh = () => openBox().then(() => true, () => false)

const oldFiles = {freetvboxd: frozen({version: '1.0.1', seconds: 600}), 'freetvbox-games': 'old games',
  'start-alpine.sh': 'old alpine'}

const withPrevious = () => {
  fs.mkdirSync(`${DATA}/update/previous`, {recursive: true})
  write(`${DATA}/update/previous/version`, '1.0.1')
  write(`${DATA}/update/previous/freetvboxd`, frozen({version: '1.0.1', seconds: 600}))
}

const isNew = () => {
  assert.match(read(`${DATA}/freetvboxd`), /v1\.0\.6/)
  assert.equal(fs.statSync(`${DATA}/freetvbox-games`).size, 6e6)
}

before(async () => {
  for (const folder of ['/pretend', `${HOME}/update`, DATA]) fs.mkdirSync(folder, {recursive: true})
  for (const part of [1, 2]) fs.writeFileSync(`/dev/mmcblk0p${part}`, 'x')
  fs.rmSync('/box/reboot', {force: true})
  fs.copyFileSync(`${HERE}/reboot.sh`, '/box/reboot')
  fs.chmodSync('/box/reboot', 0o755)
  const keyFile = await ensureSshKey({mac: MAC})
  fs.copyFileSync(`${keyFile}.pub`, '/pretend/authorized_key')
  fs.writeFileSync('/pretend/host-key.json', JSON.stringify(newHostKey()))
  await saveBoxState({mac: MAC, state: {mac: MAC, rootPassword: 'secret', address: HOST}})
})

const stopBox = () => {
  try {
    execFileSync('/box/sh', ['-c', `for folder in /proc/[0-9]*; do case "$(tr "\\000" " " < \
$folder/cmdline 2>/dev/null)" in *silent.container.mjs*) ;; *update.sh*|*watchdog.sh*|\
*freetvbox/freetvboxd*|"sh -c sleep 90"*|*silent/sshd.mjs*|*start-box.sh*) \
[ \${folder#/proc/} = $$ ] || kill -9 \${folder#/proc/} ;; esac; done; true`])
  } catch {
    return
  }
}

beforeEach(async () => {
  stopBox()
  for (const folder of [HOME, DATA]) fs.rmSync(folder, {recursive: true, force: true})
  for (const file of ['starts', 'reboots']) fs.rmSync(`/pretend/${file}`, {force: true})
  for (const folder of [`${HOME}/update`, DATA]) fs.mkdirSync(folder, {recursive: true})
  for (const name of ['update.sh', 'boot.sh']) fs.copyFileSync(`/v/boot-hook/${name}`, `${HOME}/${name}`)
  fs.copyFileSync('/v/freetvboxd/watchdog.sh', `${DATA}/watchdog.sh`)
  for (const [name, text] of Object.entries(oldFiles)) write(`${DATA}/${name}`, text)
})

after(stopBox)

const running = async () => {
  start()
  await until(answersSsh, 'SSH')
}

test('a frozen TV program that the watchdog leaves alone is replaced while it runs', async () => {
  await running()
  const {error, ui} = await update()
  arrived({error, ui})
  isNew()
  assert.equal(linesIn('/pretend/reboots'), 1)
  assert.equal(ui.said.some((text) => text.includes('slower way')), false)
})

test('the watchdog does not restart the box in the middle of the copy', async () => {
  write(`${DATA}/freetvboxd`, frozen({version: '1.0.1', seconds: 6}))
  await running()
  const slowly = pretendUi({onStep: (label) => label === 'Copy Freetvbox to the box' && sleep(7000)})
  arrived(await update({ui: slowly}))
  isNew()
  assert.equal(linesIn('/pretend/reboots'), 1)
})

test('a box that restarts at the first connection is waited for', async () => {
  start(12)
  await sleep(500)
  arrived(await update())
  isNew()
})

test('a trial that runs does not put the old version back over the new one', async () => {
  withPrevious()
  write(`${HOME}/update/trial`, '1.0.2')
  write(`${HOME}/update/attempts`, '0')
  await running()
  assert.equal(read(`${HOME}/update/attempts`), '1')
  arrived(await update())
  isNew()
  assert.equal(read(`${HOME}/update/trial`), null)
})

test('a go-back that waits does not put the old version back over the new one', async () => {
  withPrevious()
  await running()
  write(`${HOME}/update/rollback-pending`, '')
  arrived(await update())
  isNew()
})

test('the restart counts of the old version do not count against the new one', async () => {
  withPrevious()
  write(`${HOME}/watchdog-reboots`, '3')
  write(`${HOME}/watchdog-hang-reboots`, '3')
  await running()
  arrived(await update())
  isNew()
  assert.equal(read(`${HOME}/watchdog-reboots`), null)
  assert.equal(read(`${HOME}/watchdog-hang-reboots`), null)
  assert.equal(read(`${DATA}/update/previous/version`), null)
})

test('a cut copy leaves every old file in place, and the box restarts by itself again', async () => {
  await running()
  const cut = {...payload()}
  Object.defineProperty(cut.data, 'freetvboxd', {enumerable: true, value: {length: 10}})
  const {error} = await update({files: cut})
  assert.ok(error)
  for (const [name, text] of Object.entries(oldFiles)) assert.equal(read(`${DATA}/${name}`), text.trim())
  await until(() => linesIn('/pretend/reboots') === 1, 'the restart')
})

test('a person who says no gets the box back as it was', async () => {
  await running()
  const {result} = await update({ui: pretendUi({answer: false})})
  assert.deepEqual(result, {cancelled: true})
  await until(() => linesIn('/pretend/starts') === 2, 'the restart')
  assert.match(read(`${DATA}/freetvboxd`), /v1\.0\.1/)
})

test('the copy waits for a restart that has begun, and stops the check of a trial', async () => {
  await running()
  const shell = await openBox()
  write(`${HOME}/update.sh`, '#!/bin/sh\nsleep $2\n')
  const watching = spawn('sh', [`${HOME}/update.sh`, 'watch', '600'], {stdio: 'ignore'})
  const restarting = spawn('sh', [`${HOME}/update.sh`, 'clean-reboot', '8'], {stdio: 'ignore'})
  let waits = 0
  await holdRestarts({shell, pauseMs: 1000, onWait: () => { waits += 1 }})
  assert.equal(waits, 1)
  assert.equal(restarting.exitCode, 0)
  assert.equal(watching.signalCode, 'SIGKILL')
})

test('a program file is replaced while the program runs', async () => {
  await running()
  const shell = await openBox()
  const target = `${DATA}/in-use`
  fs.copyFileSync('/usr/bin/sleep', target)
  fs.chmodSync(target, 0o755)
  const program = spawn(target, ['600'], {stdio: 'ignore'})
  await sleep(200)
  assert.throws(() => fs.writeFileSync(target, 'new'), {code: 'ETXTBSY'})
  for (const folder of [HOME, DATA]) fs.mkdirSync(`${folder}/new-version`)
  fs.copyFileSync('/v/boot-hook/boot.sh', `${HOME}/new-version/boot.sh`)
  fs.writeFileSync(`${DATA}/new-version/in-use`, 'new')
  const {code, output} = await shell.run(placeStageCommand({folders: [HOME, DATA], installDir: HOME}))
  assert.equal(code, 0, output)
  assert.equal(read(target), 'new')
  assert.equal(program.exitCode, null)
  assert.equal(fs.existsSync(`${DATA}/new-version`), false)
  program.kill()
})

test('freetvbox find lists the box with its version and the command that fixes it', async () => {
  await running()
  await (await openBox()).run('true')
  const {stdout} = await promisify(execFile)('node', ['/v/installer/bin/freetvbox.js', 'find'])
  assert.match(stdout, /127\.0\.0\.1 +Freetvbox 1\.0\.1 installed, nothing shows on the TV/)
  assert.match(stdout, /run "freetvbox install 127\.0\.0\.1"/)
})
