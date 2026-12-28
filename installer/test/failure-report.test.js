import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs/promises'
import os from 'node:os'
import path from 'node:path'
import {makeFailureReport, readBoxDetails, saveFailureReport} from '../src/failure-report.js'
import {boxLogLines} from '../src/log-lines.js'
import {doctor} from '../src/manage.js'

const LIBRARY = '/home/hybroad/lib/libzebra.so'
const MD5 = '0123456789abcdef0123456789abcdef'
const fingerprint = {identity: {model: 'M616T', factoryVersion: '1.0.1900'},
  files: {[LIBRARY]: MD5},
  libraryCheck: {ran: true, mismatch: null, places: {window: {state: 'unsure', at: 236}}}}
const LOG = ['FREETVBOXD TUNER_WORDS TAG=1 1 0 0', 'link 02:00:5e:10:20:30 password=hunter2',
  'SERIAL=XY998877 seen from 203.0.113.9',
  'FREETVBOXD GUIDE SERIES TITLE=Harbour Kids CHANNEL=Example RULE=x FOUND=1',
  'FREETVBOXD PLAYER RECORDING URL=file:///recordings/Harbour-Kids.ts RC=0',
  'FREETVBOXD VOICE HEARD="play harbour" INTENT=1 QUERY="harbour"',
  '[/input.c:684]Message:+++10ef4664', 'HOSTNAME freetvbox-2030',
  '!!! Assert at nexus/modules/transport/src/nexus_parser_band.c:186'].join('\n')
const BOOT = 'STAGE network uptime=3\nFALLBACK 169.254.32.48 added\nTELNET limited to 169.254.32.48'

const shell = {run: async (command) => {
  if (command.startsWith('md5sum')) throw new Error('Timed out')
  return {code: 0, output: command.includes('boot.log') ? BOOT
    : command.startsWith('tail') ? LOG : 'line'}
}}

test('a report holds the versions, the places, the failed part and the last lines', async () => {
  const report = await makeFailureReport({shell, fingerprint, failedPart: 'live TV',
    reason: 'no sound', parts: [{part: 'live TV', result: 'failed'}]})
  assert.equal(report.failedPart, 'live TV')
  assert.equal(report.identity.factoryVersion, '1.0.1900')
  assert.equal(report.files[LIBRARY], MD5)
  assert.equal(report.libraryCheck.places.window.state, 'unsure')
  assert.deepEqual(report.box.lastLines, ['FREETVBOXD TUNER_WORDS TAG=1 1 0 0', 'FREETVBOXD GUIDE …',
    'FREETVBOXD PLAYER …', 'FREETVBOXD VOICE …',
    '!!! Assert at nexus/modules/transport/src/nexus_parser_band.c:186'])
  assert.deepEqual(report.box.bootLog, ['STAGE network uptime=3', 'TELNET limited to ********'])
  assert.deepEqual(report.box.libraries, ['Not read: Timed out'])
})

const REMOTE = 'Button presses: 0\nFREETVBOXD INPUT NOT_TRANSLATED REMOTE=4664'
const logOf = (name) => Array.from({length: 600}, (_, line) => `FREETVBOXD STALL RUN=${name} LINE=${line}`)
  .concat('FREETVBOXD VOICE HEARD="play harbour"', '[/input.c:684]Message:+++10ef4664',
    'TELNET limited to 203.0.113.9').join('\n')
const crashedBox = {run: async (command) => ({code: 0, output: answerOf(command)}), close: () => {}}
const answerOf = (command) => {
  if (command.includes('Button presses')) return REMOTE
  if (command.includes('share/keymap')) return 'keymap_one\nkeymap_two'
  if (command.startsWith('md5sum')) return `${MD5}  ${LIBRARY}`
  if (command.includes('watchdog.log')) return '2026-12-27 18:00:00 WATCHDOG restarted 203.0.113.9'
  const log = /^tail .*freetvboxd\.(?:(previous|older)\.)?log/.exec(command)
  if (log) return logOf(log[1] ?? 'last')
  return command.includes('@@') ? '@@'.repeat(9) : ''
}

test('a report holds the log of two starts ago, with the same filter and size', async () => {
  const {earlierLines, olderLines} = await readBoxDetails(crashedBox)
  assert.match(olderLines.join('\n'), /RUN=older LINE=599/)
  assert.equal(olderLines.length, 60)
  assert.deepEqual(olderLines, earlierLines.map((line) => line.replace('previous', 'older')))
  assert.doesNotMatch(olderLines.join('\n'), /harbour|10ef4664/)
})

test('a report holds the button presses, the unknown remotes and the keymap names', async () => {
  const {remote, keymaps} = await readBoxDetails(crashedBox)
  assert.deepEqual(remote, REMOTE.split('\n'))
  assert.deepEqual(keymaps, ['keymap_one', 'keymap_two'])
})

test('a report keeps the lines that decide why a remote does nothing or a crash happens', () => {
  const lines = ['FREETVBOXD INPUT FETCH_KEYMAP=added RAW_BUTTON=missing',
    'FREETVBOXD INPUT LAYOUT=proven',
    'FREETVBOXD CRASH SIGNAL=11 AT=0 FROM=program+3fc48']
  assert.deepEqual(boxLogLines(lines.join('\n')), lines)
})

test('doctor holds the same box details as a report, with no secrets', async () => {
  const report = await doctor({host: '192.168.1.51', connect: async () => crashedBox})
  const text = JSON.stringify(report)
  assert.deepEqual(report.details.remote, REMOTE.split('\n'))
  assert.deepEqual(report.details.keymaps, ['keymap_one', 'keymap_two'])
  assert.match(report.details.olderLines.join('\n'), /RUN=older/)
  assert.match(report.details.earlierLines.join('\n'), /RUN=previous/)
  assert.deepEqual(report.details.watchdogLog, ['2026-12-27 18:00:00 WATCHDOG restarted ********'])
  assert.deepEqual(report.details.libraries, [`${MD5}  ${LIBRARY}`])
  assert.equal(text.split('RUN=last LINE=599').length, 2)
  assert.doesNotMatch(text, /harbour|10ef4664|203\.0\.113\.9/)
  assert.ok(text.length < 40000)
})

test('a report holds no password, serial number, MAC or public address', async () => {
  const text = JSON.stringify(await makeFailureReport({shell, fingerprint, reason: 'x'}))
  for (const secret of ['hunter2', 'XY998877', '5e:10', '2030', '203.0.113.9', 'arbour',
    '4664', '32.48']) {
    assert.ok(!text.includes(secret), secret)
  }
})

test('a box that is gone still gives a report', async () => {
  const report = await makeFailureReport({shell: null, fingerprint, reason: 'gone'})
  assert.match(report.box, /could not be reached/)
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'freetvbox-report-'))
  const file = await saveFailureReport({report, directory})
  assert.match(path.basename(file), /^freetvbox-report-1\.0\.1900-\d{14}\.json$/)
  assert.equal(JSON.parse(await fs.readFile(file, 'utf8')).reason, 'gone')
  await fs.rm(directory, {recursive: true})
})
