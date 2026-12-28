import {test} from 'node:test'
import assert from 'node:assert/strict'
import {execFileSync} from 'node:child_process'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {remoteCommand} from '../src/failure-report.js'
import {judgePlayback, remotePart, trialTvProblem, tryTv, watchCommand} from '../src/trial-tv.js'

const id = (digit) => String(digit).repeat(32)
const channels = [1, 2, 3, 4].map((digit) => ({uuid: id(digit), name: `Channel ${digit}`}))
const recording = id(9)
const still = {state: 'playing', message: '', tuner: 1, video_pid: 256, video_type: 'H264',
  audio_pid: 257, audio_type: 'AC3', height: 0, pts: 0, maker_pts: [0, 0], audio_status: [0],
  passthrough_status: [0]}
const NOTHING = {picture: false, sound: false}
const GOOD = {picture: true, sound: true}

const pretendBox = ({plays = () => GOOD, refuses = () => false, stopsAfter = Infinity,
  status = 200} = {}) => {
  const state = {request: 0, target: null, tick: 0, asked: []}
  return {
    asked: state.asked,
    askBox: async (request) => {
      if (request.action === 'status') return status
      const target = request.channel || request.recording
      state.asked.push(request.action || target)
      if (request.action === 'stop') return 200
      if (refuses(target)) return 409
      Object.assign(state, {request: state.request + 1, target,
        media: request.recording ? 'recording' : 'live'})
      return 200
    },
    readPlayer: async () => {
      if (state.asked.length > stopsAfter) throw new Error('refused')
      if (!state.target) return {...still, request: 0, state: 'idle', media: 'live'}
      state.tick += 1
      const {picture, sound, ...rest} = plays(state.target, state.asked.length)
      return {...still, request: state.request, media: state.media, height: 1080,
        maker_pts: [picture ? state.tick : 0, sound ? state.tick : 0], ...rest}
    },
    sleep: async () => {},
  }
}

const tryWith = async (options) => {
  const box = pretendBox(options)
  return {parts: await tryTv({channels, recording, ...box}), asked: box.asked}
}
const results = (parts) => parts.map(({result}) => result)
const onlyFirst = (other) => (target) => [id(1), recording].includes(target) ? GOOD : other

test('live TV, a channel change and the recording are tried in order', async () => {
  const {parts, asked} = await tryWith()
  assert.deepEqual(results(parts), ['passed', 'passed', 'passed'])
  assert.deepEqual(asked, [id(1), id(2), recording, 'stop'])
  assert.equal(trialTvProblem(parts), null)
})

const WEAK_SECOND_CHANNELS = [
  ['no signal', {...NOTHING, state: 'failed', message: 'No signal for this channel'}],
  ['busy tuners', {...NOTHING, state: 'failed', message: 'All tuners are busy'}],
  ['sound only', {picture: false, sound: true}],
  ['no details', {...NOTHING, video_pid: 0, video_type: ''}],
  ['nothing at all', NOTHING],
]

for (const [name, other] of WEAK_SECOND_CHANNELS) {
  test(`other channels with ${name} do not fail the trial`, async () => {
    const {parts, asked} = await tryWith({plays: onlyFirst(other)})
    assert.equal(trialTvProblem(parts), null)
    assert.deepEqual(asked, [id(1), id(2), id(3), id(1), recording, 'stop'])
  })
}

test('a player that no longer plays the first channel after a change is a failure', async () => {
  const {parts} = await tryWith({plays: (target, step) => step === 1 ? GOOD : NOTHING})
  assert.equal(trialTvProblem(parts), 'the channel change: no picture and no sound')
})

test('the recorded channel without picture and sound fails live TV', async () => {
  const {parts} = await tryWith({plays: () => NOTHING})
  assert.equal(trialTvProblem(parts), 'live TV: no picture and no sound')
})

test('the recorded channel with a picture and no sound at all fails live TV', async () => {
  const {parts} = await tryWith({plays: () => ({picture: true, sound: false})})
  assert.equal(trialTvProblem(parts), 'live TV: picture, no sound')
})

test('busy tuners on every channel prove nothing', async () => {
  const busy = {...NOTHING, state: 'failed', message: 'All tuners are busy'}
  const {parts, asked} = await tryWith({plays: () => busy})
  assert.equal(trialTvProblem(parts), null)
  assert.equal(asked.includes('stop'), false)
})

test('another channel that plays clears the recorded channel', async () => {
  const {parts} = await tryWith({plays: (target) => target === id(1) ? NOTHING : GOOD})
  assert.equal(parts[0].result, 'passed')
})

test('a decoder that does not start fails live TV', async () => {
  const broken = {...NOTHING, state: 'failed', message: 'The decoder did not start'}
  const {parts} = await tryWith({plays: () => broken})
  assert.equal(trialTvProblem(parts), 'live TV: The decoder did not start')
})

test('a recording that does not play is named', async () => {
  const {parts} = await tryWith({plays: (target) => target === recording ? NOTHING : GOOD})
  assert.equal(trialTvProblem(parts), 'playback of the test recording: no picture and no sound')
})

test('a TV program that stops is a failure, a lost network is not', async () => {
  const stopped = await tryWith({stopsAfter: 0, status: 0})
  assert.equal(trialTvProblem(stopped.parts), 'live TV: the TV program stopped answering')
  const lost = await tryWith({stopsAfter: 0, status: 200})
  assert.equal(trialTvProblem(lost.parts), null)
})

test('a box that refuses to start a channel proves nothing', async () => {
  const {parts, asked} = await tryWith({refuses: () => true})
  assert.deepEqual([...new Set(results(parts))], ['unsure'])
  assert.equal(asked.includes('stop'), false)
})

test('Stop is sent only while the test recording plays', async () => {
  const live = await tryWith({refuses: (target) => target === recording})
  assert.equal(live.asked.includes('stop'), false)
})

test('a sound that started without a readable place passes', () => {
  const samples = [1, 2, 3].map((tick) => ({...still, height: 576, pts: tick, audio_status: [1]}))
  assert.equal(judgePlayback({samples, media: 'live'}).result, 'passed')
})

test('no button press is noted and does not fail the trial', () => {
  assert.equal(remotePart('Button presses: 0').result, 'unsure')
  assert.equal(remotePart('').result, 'unsure')
  assert.equal(remotePart('Button presses: 12').result, 'passed')
  assert.equal(trialTvProblem([remotePart('')]), null)
})

test('only a remote control counts as a button press, not an HDMI message', () => {
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'presses-'))
  const countIn = (lines) => {
    const log = path.join(folder, 'box.log')
    fs.writeFileSync(log, `${lines.join('\n')}\n`)
    return execFileSync('sh', ['-c', remoteCommand().replace(/\S+freetvboxd\.log/g, log)], {encoding: 'utf8'})
  }
  const fromMonitor = ['CODE=0 RAW=20b0000 KIND=128', 'CODE=0 RAW=0 KIND=256', 'CODE=3 RAW=0 KIND=256',
    'CODE=2f RAW=10000 KIND=0'].map((words) => `FREETVBOXD KEY ${words} AT_MS=42496`)
  const pressed = ['CODE=1004 RAW=10384664 KIND=0', 'CODE=digit KIND=0', 'CODE=c400 RAW=1ec44664 KIND=2']
    .map((words) => `FREETVBOXD KEY ${words} AT_MS=42496`)
  assert.equal(remotePart(countIn(fromMonitor)).result, 'unsure')
  assert.match(countIn([...fromMonitor, ...pressed]), /^Button presses: 3$/m)
  fs.rmSync(folder, {recursive: true})
})

test('the box command takes ids only', () => {
  assert.match(watchCommand({channel: id(1)}), /-d '\{"channel":"1{32}","tv":false\}'/)
  assert.throws(() => watchCommand({channel: "x'; reboot"}))
  assert.match(watchCommand({action: 'stop'}), /key\/stop$/)
})
