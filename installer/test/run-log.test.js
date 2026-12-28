import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {EventEmitter} from 'node:events'
import {choiceWords, computerWords, createRunLog, finishAtExit, NEW_DISCUSSION, NO_RUN_LOG,
  withRunLog} from '../src/run-log.js'

const COMPUTER = 'macOS 14 (Darwin 23.6.0) arm64'

const prepare = (t, options = {}) => {
  const folder = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'freetvbox-runs-')), 'logs')
  t.after(() => fs.rmSync(path.dirname(folder), {recursive: true, force: true}))
  const time = {now: new Date(2026, 11, 28, 9, 15, 33)}
  const runLog = createRunLog({folder, version: '1.0.10', computer: COMPUTER,
    person: {home: '/Users/sam', name: 'sam'}, now: () => new Date(time.now), ...options})
  const read = (name) => fs.readFileSync(path.join(folder, name), 'utf8')
  return {folder, runLog, read, files: () => fs.readdirSync(folder).sort(),
    text: () => fs.readFileSync(runLog.file(), 'utf8'),
    later: (seconds) => { time.now = new Date(time.now.getTime() + seconds * 1000) }}
}

const ui = {info: () => 'kept', step: (_label, action) => action(), ask: async () => 'hunter2',
  confirm: async () => false, choose: async () => 1}
const hiddenFailure = Object.assign(new Error('No reply.'), {code: 'hidden-no-reply'})
const failSearch = (runLog) => runLog.run({name: 'search', isLast: false, work: async () => {
  runLog.write('at the end: portmap calls 128')
  throw hiddenFailure
}}).catch((error) => assert.equal(error, hiddenFailure))

test('one run is one file, from its first lines to its result', async (t) => {
  const {runLog, text, later, files} = prepare(t)
  runLog.start('app')
  runLog.note('screen confirm')
  const logged = withRunLog({ui, runLog})
  assert.equal(logged.info(), 'kept')
  const result = await runLog.run({name: 'install', work: async () => {
    await logged.step('Connect to the box at 192.168.1.20', async () => {})
    await logged.confirm('Import “My show”?', 'import-recordings')
    await logged.ask('Type the code', 'Not a name of ours')
    await logged.choose('Which channel?', ['ABC', 'SBS'], 0, {key: 'favourite'})
    later(130)
    return 7
  }})
  assert.equal(result, 7)
  assert.deepEqual(files(), ['2026-12-28-091533-app.log'])
  assert.equal(text().replace(/\(\d\.\d s\)/, '(N s)'), ['Freetvbox Installer 1.0.10',
    `Computer: ${COMPUTER}`, `Started: 2026-12-28 09:15:33, process ${process.pid}`,
    '09:15:33 screen confirm', '09:15:33 install started',
    '09:15:33 ✓ Connect to the box at <address> (N s)', '09:15:33 question import-recordings: no',
    '09:15:33 question with no name: answered', '09:15:33 question favourite: option 2 of 2',
    '09:17:43 install ended after 2 min 10 s: finished',
    '09:17:43 Result: install: finished. Total time: 2 min 10 s.', ''].join('\n'))
})

test('a search that failed stays in the file, and work after an end starts a new file', async (t) => {
  const {runLog, files, read, text} = prepare(t)
  runLog.start('app')
  await failSearch(runLog)
  await runLog.run({name: 'search', isLast: false, work: async () => ({boxes: [1]})})
  await runLog.run({name: 'install', work: async () => ({error: {message: 'No key.'}})})
  assert.equal(files().length, 1)
  assert.match(text(), /hidden-no-reply: No reply\n[^]*search ended after .*: found 1\n[^]*Result: install: stopped: No key\. Total/)
  runLog.note('screen start')
  assert.equal(files().length, 1)
  await runLog.run({name: 'update', work: async () => ({})})
  assert.deepEqual(files(), ['2026-12-28-091533-app.log', '2026-12-28-091534-update.log'])
  assert.doesNotMatch(read(files()[0]), /screen start/)
  assert.match(read(files()[1]), /process \d+\n.* screen start\n.* update started\n[^]*Result: update: finished/)
})

test('a new choice on the start screen starts a file only when something was tried', async (t) => {
  const {runLog, files, read} = prepare(t)
  runLog.start('app')
  for (let count = 0; count < 5; count++) runLog.chooseWorkflow('install')
  assert.equal(files().length, 1)
  await failSearch(runLog)
  for (let count = 0; count < 5; count++) runLog.chooseWorkflow('manage')
  assert.deepEqual(files(), ['2026-12-28-091533-app.log', '2026-12-28-091534-manage.log'])
  assert.match(read(files()[0]), /Result: search: hidden-no-reply: No reply\. Total time: 0\.0 s\.\n$/)
})

test('a cancel, a close and a Ctrl-C in the middle of an install each have their result', async (t) => {
  const {runLog, read, files} = prepare(t)
  const logged = withRunLog({ui, runLog})
  runLog.start('install')
  await runLog.run({name: 'install', work: async () => {
    await logged.step('Check the box', async () => {})
    return {cancelled: !await logged.confirm('Go on?', 'go-on')}
  }})
  assert.match(read(files()[0]), /✓ Check the box .*\n.*question go-on: no\n.*cancelled\n.*Result: install: cancelled\. /)
  runLog.run({name: 'install', work: () => runLog.run({name: 'search', isLast: false,
    work: async () => ({boxes: []})}).then(() => new Promise(() => {}))})
  await new Promise((resolve) => setTimeout(resolve, 5))
  const events = Object.assign(new EventEmitter(), {exit: (code) => {
    events.code = code
    events.emit('exit')
  }})
  finishAtExit({runLog, processEvents: events})
  const own = () => {}
  events.on('SIGINT', own).emit('SIGINT')
  assert.equal(events.code, undefined)
  events.off('SIGINT', own).emit('SIGINT')
  assert.equal(events.code, 130)
  assert.match(read(files()[1]), /Result: closed during install\. Total time: 0\.0 s\.\n$/)
})

test('the newest 20 files stay, and only files with our own names are deleted', (t) => {
  const {folder, runLog, files} = prepare(t)
  fs.mkdirSync(path.join(folder, '2020-01-01-000000-install.log'), {recursive: true})
  const others = ['main.log', '2020-01-01-notes.log', 'photo.png', '2020-01-01-000000-install.log.txt']
  others.forEach((name) => fs.writeFileSync(path.join(folder, name), 'x'))
  for (let count = 0; count < 25; count++) runLog.start('app')
  const kept = files().filter((name) => name.endsWith('-app.log'))
  assert.equal(kept.length, 20)
  assert.equal(kept.at(-1), path.basename(runLog.file()))
  assert.equal(kept[0], '2026-12-28-091538-app.log')
  assert.equal(files().length, 20 + others.length + 1)
})

test('one file has a limit, says that it was cut, and still has its result', (t) => {
  const {runLog, text} = prepare(t, {maxBytes: 2000})
  runLog.start('app')
  for (let count = 0; count < 500; count++) runLog.write(`line ${count}`)
  runLog.finish()
  assert.ok(text().length < 2300)
  assert.match(text(), /This file was cut here, because it reached its limit\.\n.*Result: /)
  assert.equal(text().match(/cut here/g).length, 1)
})

test('the copied text names the file, and a long file loses its middle', (t) => {
  const {runLog, text} = prepare(t)
  assert.equal(runLog.copyText(), '')
  runLog.start('app')
  assert.equal(runLog.copyText(), `Log file: 2026-12-28-091533-app.log\n${text()}`)
  for (let count = 0; count < 3000; count++) runLog.write(`line ${count}`)
  const copied = runLog.copyText()
  assert.ok(copied.length <= 18000)
  assert.match(copied, /^Log file: .*\nFreetvbox Installer 1\.0\.10\n[^]*\n… The middle was cut here\. The file has every line\. …\n\d\d:\d\d:\d\d line [^]*line 2999\n$/)
})

test('the GitHub address has a short summary with nothing private', async (t) => {
  const {runLog} = prepare(t)
  runLog.start('app')
  await failSearch(runLog)
  const address = runLog.postAddress()
  assert.ok(address.startsWith(NEW_DISCUSSION))
  assert.ok(address.length < 1500)
  const {searchParams} = new URL(address)
  assert.equal(searchParams.get('category'), 'q-a')
  assert.equal(searchParams.get('title'), 'Installer: search failed (hidden-no-reply)')
  assert.equal(searchParams.get('body'), 'What failed: search\nEnd reason: hidden-no-reply\n' +
    `Installer: 1.0.10\nComputer: ${COMPUTER}\n` +
    'Log file: 2026-12-28-091533-app.log\n\nPlease paste the copied details below this line.\n')
  await runLog.run({name: 'connect', isLast: false,
    work: async () => { throw new Error('at /Users/sam/x') }}).catch(() => {})
  assert.doesNotMatch(runLog.postAddress(), /sam|Users/)
  assert.doesNotMatch(address, /10\.x|IPv6|portmap/)
})

test('a log that can’t be saved changes nothing in a run', async (t) => {
  const {folder, runLog} = prepare(t)
  fs.writeFileSync(folder, '')
  const logged = withRunLog({ui, runLog})
  runLog.start('install')
  assert.equal(runLog.file(), null)
  assert.equal(await runLog.run({name: 'install', work: () => logged.step('x', async () => 1)}), 1)
  runLog.finish()
  assert.equal(await NO_RUN_LOG.run({name: 'x', work: async () => 2}), 2)
  assert.equal(withRunLog({ui, runLog: NO_RUN_LOG}), ui)
})

test('choices are in the log by our own names, and never as typed text', () => {
  assert.equal(choiceWords({source: 'fetch', 'import-parental': false, pin: 'My Secret 1',
    'Mum’s TV': true}), 'source fetch, import-parental no, pin set')
})

test('each system has its name and its version', () => {
  const words = (platform, release, edition) => computerWords({platform, release, arch: 'x64', edition})
  assert.equal(words('darwin', '23.6.0'), 'macOS 14 (Darwin 23.6.0) x64')
  assert.equal(words('darwin', '24.1.0'), 'macOS 15 (Darwin 24.1.0) x64')
  assert.equal(words('darwin', '25.0.0'), 'macOS 26 (Darwin 25.0.0) x64')
  assert.equal(words('win32', '10.0.26100', 'Windows 11 Home'), 'Windows 11 Home (10.0.26100) x64')
  assert.equal(words('linux', '6.8.0'), 'Linux 6.8.0 x64')
})
