import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import path from 'node:path'
import {spawnSync} from 'node:child_process'
import {agreeInTerminal, inspectDrive, setUpDrive} from '../src/drive-setup.js'
import {driveScript} from '../src/drive-script.js'
import {install, prepareDrive} from '../src/install.js'
import {setUpEmptyDrive} from '../src/manage.js'
import * as box from '../src/box.js'
import {createUi} from '../src/ui.js'

const DRIVE = {state: 'empty', model: 'WDC WD10EURX-63U', sectors: '1953525168',
  name: 'WDC WD10EURX-63U, 1 TB', isBig: false}

const makeUi = ({answer = null, interactive = true, assumeYes = false} = {}) => {
  const lines = []
  const add = (text) => { lines.push(String(text ?? '')) }
  return {lines, line: add, title: add, info: add, warn: add,
    table: (rows) => rows.forEach((row) => add(row.join(' '))),
    step: async (label, action) => (add(label), action()), interactive: () => interactive,
    confirm: async () => assumeYes, ask: async () => answer}
}

const makeShell = (answerTo) => {
  const commands = []
  return {commands, close: () => commands.push('close'), upload: async () => {},
    run: async (command) => {
      commands.push(command)
      return {code: 0, output: '', ...answerTo(command)}
    }}
}

const isWrite = (command) => / prepare |mkfs|fdisk/.test(command)

test('only the typed word agrees', async () => {
  for (const [answer, agreed] of [['set up', true], [' Set Up ', true], ['y', false], ['yes', false],
    ['', false], [null, false]]) {
    assert.equal(await agreeInTerminal({ui: makeUi({answer}), drive: DRIVE}), agreed, String(answer))
  }
})

test('the question says what the drive is, that it is untested, and where the guide is', async () => {
  const ui = makeUi()
  await agreeInTerminal({ui, drive: {...DRIVE, isBig: true}})
  const text = ui.lines.join('\n')
  for (const part of ['WDC WD10EURX-63U, 1 TB', 'This feature is currently untested.',
    'current AI model', 'https://furey.github.io/freetvbox/hard-drive', 'bigger than 1 TB']) {
    assert.ok(text.includes(part), part)
  }
})

test('nobody at the keyboard, or --yes, stops before the question', async () => {
  await assert.rejects(agreeInTerminal({ui: makeUi({interactive: false}), drive: DRIVE}),
    {code: 'drive-needs-person'})
  await assert.rejects(agreeInTerminal({ui: createUi({quiet: true, assumeYes: true}), drive: DRIVE}),
    {code: 'drive-needs-person'})
})

const facts = () => ({storage: {ok: false, reason: 'no-drive', drive: DRIVE}})

test('without agreement nothing is prepared', async () => {
  const prepared = []
  const prepare = async () => prepared.push('prepared')
  for (const agree of [async () => false, async () => undefined, async () => 'yes']) {
    assert.equal(await prepareDrive({shell: makeShell(() => {}), ui: makeUi(), facts: facts(), agree,
      prepare}), false)
  }
  assert.deepEqual(prepared, [])
})

test('after the set-up the drive is checked again and the install has its free space', async () => {
  const shell = makeShell((command) => ({output: /-b \/dev\/sda1/.test(command) ? 'present'
    : /df -k/.test(command) ? '/dev/sda1 976000000 33000 975967000 1% /tmp/sda1' : ''}))
  const seen = facts()
  assert.equal(await prepareDrive({shell, ui: makeUi(), facts: seen, agree: async () => true,
    prepare: async () => {}}), true)
  assert.equal(seen.storage.ok, true)
  assert.equal(Math.round(seen.storage.freeGb), 931)
})

test('a drive that can not be mounted is never read as empty and never written', async () => {
  const shell = makeShell((command) => /-b \/dev\/sda1/.test(command) ? {output: 'present'}
    : /mount -t xfs/.test(command) ? {code: 32} : {})
  assert.deepEqual(await box.checkStorage(shell), {ok: false, reason: 'mount-failed', device: '/dev/sda1'})
  assert.deepEqual(shell.commands.filter(isWrite), [])
  const source = fs.readFileSync(new URL('../src/install.js', import.meta.url), 'utf8')
  assert.match(source, /const canPrepare = \['no-drive', 'unfinished-drive'\]\.includes\(storage\.reason\)/)
})

test('a drive with an unfinished mark is not mounted', async () => {
  const shell = makeShell((command) => /-b \/dev\/sda1/.test(command) ? {output: 'present'}
    : /FREETVBOX DRIVE SETUP/.test(command) ? {output: 'UNFINISHED'} : {})
  assert.deepEqual(await box.checkStorage(shell), {ok: false, reason: 'unfinished-drive'})
  assert.ok(!shell.commands.some((command) => /mount -t/.test(command)))
})

const payload = {manifest: {files: {}}, home: {}, data: {}, welcome: {}, copy: {}}
const lookEmpty = async () => ({mac: '02:00:00:00:00:40', firmware: {id: 'x', name: 'Known'}, tuners: 4,
  hashes: {}, phoenix: null, storage: facts().storage, identity: {model: 'M616T', chips: ['brcm,bcm7439b0'],
    boltVersion: '1', factoryVersion: '1.0.1832', tuners: 4}})

test('an install without the word changes nothing on the box', async () => {
  const shell = makeShell(() => ({}))
  const result = await install({host: 'box', ui: makeUi({answer: 'y', assumeYes: true}),
    connect: async () => shell, look: lookEmpty, readPayload: async () => payload}).catch((error) => error)
  assert.deepEqual(result, {cancelled: true})
  assert.deepEqual(shell.commands, ['close'])
})

test('the app sets up only the drive that was on the screen', async () => {
  const shell = makeShell(() => ({}))
  await assert.rejects(setUpEmptyDrive({host: 'box', ui: makeUi(), drive: {...DRIVE, sectors: '5'},
    connect: async () => shell, look: lookEmpty, readPayload: async () => payload}),
  /isn't the same as before/)
  assert.deepEqual(shell.commands, ['close'])
})

const scriptShell = (logs) => makeShell((command) => / look$/.test(command)
  ? {output: `SECTORS ${DRIVE.sectors}\nMODEL ${DRIVE.model}\nSTATE unread`}
  : /^cat /.test(command) ? {output: logs.length > 1 ? logs.shift() : logs[0]} : {})

test('the reading ends with a drive or with the reason of the box', async () => {
  const empty = await inspectDrive({shell: scriptShell(['READ 256 4096', 'STAGE done']), pollMs: 1})
  assert.deepEqual(empty, DRIVE)
  await assert.rejects(inspectDrive({shell: scriptShell(['STOP not-empty 77']), pollMs: 1}),
    {code: 'drive-not-empty', detail: '77'})
  await assert.rejects(inspectDrive({shell: scriptShell(['READ 256 4096\nENDED']), pollMs: 1}),
    {code: 'drive-unknown'})
})

test('a stop after the first write says that the drive is not ready', async () => {
  const run = (log) => setUpDrive({shell: scriptShell([log]), ui: makeUi(), drive: DRIVE, pollMs: 1})
    .catch((error) => error)
  assert.match((await run('STAGE check\nSTOP not-empty 3')).advice, /^Freetvbox never erases a drive/)
  for (const code of ['changed', 'other-table', 'format-failed', 'made-up']) {
    const {advice} = await run(`STAGE check\nSTAGE write\nSTOP ${code}`)
    assert.match(advice, /isn't ready yet/, code)
  }
})

test('a model name can not add a command', async () => {
  const shell = scriptShell(['STAGE done'])
  await assert.rejects(setUpDrive({shell, ui: makeUi(), drive: {...DRIVE, model: '\'; reboot'}, pollMs: 1}))
  assert.deepEqual(shell.commands, [])
})

test('no option and no environment variable starts the set-up', () => {
  const read = (name) => fs.readFileSync(new URL(name, import.meta.url), 'utf8')
  for (const name of ['../src/drive-setup.js', '../src/drive-script.js']) {
    assert.doesNotMatch(read(name), /process\.env|assumeYes/, name)
  }
  assert.doesNotMatch(read('../bin/freetvbox.js'), /setUpDrive|setUpEmptyDrive|prepareDrive/)
  const script = driveScript()
  assert.doesNotMatch(script, /mkfs\.xfs[^\n]* -f/)
  assert.doesNotMatch(script, /@[A-Z_]+@/)
  assert.equal(spawnSync('sh', ['-n'], {input: script}).status, 0)
  assert.equal(path.isAbsolute(/^disk=\$root(.*)$/m.exec(script)[1]), true)
})
