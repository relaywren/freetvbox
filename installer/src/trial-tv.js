import {DATA_DIR} from './box.js'

export const TRIAL_PARTS = {
  liveTv: 'live TV',
  channelChange: 'the channel change',
  recording: 'playback of the test recording',
  remote: 'the remote',
}

export const tryTv = async ({channels, recording, askBox, readPlayer, sleep = pause}) => {
  const tools = {askBox, readPlayer, sleep}
  const live = await tryLiveTv({channels, tools})
  const parts = [{part: TRIAL_PARTS.liveTv, ...live}]
  if (live.result === 'passed' && channels.length > 1) {
    const change = await tryChange({channels, watched: live.uuid, tools})
    parts.push({part: TRIAL_PARTS.channelChange, ...change})
  }
  if (recording && !parts.some(({result}) => result === 'failed')) {
    const played = await watch({target: {recording}, media: 'recording', tools})
    parts.push({part: TRIAL_PARTS.recording, ...played})
    await stopRecording(tools)
  }
  return parts.map(({uuid, isGone, ...part}) => part)
}

export const trialTvProblem = (parts) => {
  const failed = parts.find(({result}) => result === 'failed')
  return failed ? `${failed.part}: ${failed.detail}` : null
}

export const remotePart = (lines) => {
  const presses = Number(/Button presses: (\d+)/.exec(lines)?.[1] || 0)
  return {part: TRIAL_PARTS.remote, ...(presses
    ? {result: 'passed', detail: 'button presses arrived'}
    : {result: 'unsure', detail: 'no button press arrived'})}
}

export const judgePlayback = ({samples, media}) => {
  const hasPicture = pictureMoves(samples)
  const hasSound = soundMoves(samples)
  if (hasPicture && hasSound) return {result: 'passed', detail: 'picture and sound'}
  const player = samples.at(-1)
  if (player.state === 'failed') return judgeFailure(player)
  const seen = hasPicture ? 'picture, no sound' : hasSound ? 'sound, no picture'
    : 'no picture and no sound'
  if (hasPicture && (soundStarts(samples) || !player.audio_pid || !player.audio_type)) {
    return {result: 'passed', detail: 'picture; the sound was not measured'}
  }
  return {result: isProof({samples, media}) ? 'failed' : 'unsure', detail: seen}
}

export const watchCommand = ({action, ...target}) => {
  const id = Object.values(target)[0]
  if (!action && !/^[0-9a-f]{32}$/.test(id)) throw new Error('That is not an id.')
  const curl = `/sbin/chroot ${DATA_DIR}/alpine /usr/bin/curl -sS --max-time 15 ` +
    "-o /dev/null -w 'HTTP %{http_code}'"
  return action ? `${curl} ${BOX_URL}/${ACTION_PATHS[action]}`
    : `${curl} -X POST -H 'Content-Type: application/json' ` +
      `-d '${JSON.stringify({...target, tv: false})}' ${BOX_URL}/watch`
}

export const askBoxWith = (shell) => async (request) => {
  const {output} = await shell.run(watchCommand(request), {timeoutMs: 30000})
  return Number(/HTTP (\d{3})/.exec(output)?.[1] || 0)
}

export const readPlayerAt = (address) => async () => {
  const response = await fetch(`http://${address}:9990/status`, {signal: AbortSignal.timeout(5000)})
  return (await response.json()).player
}

const BOX_URL = 'http://127.0.0.1:9990'
const ACTION_PATHS = {stop: 'key/stop', status: 'status'}
const BROKEN_MESSAGES = ['The decoder did not start', 'This recording can\'t be played']
const PROOF_SAMPLES = 20
const CHANNELS_TRIED = 3
const ASK_TRIES = 20
const ASK_PAUSE_MS = 3000
const SAMPLES = 30
const SAMPLE_MS = 1000
const LOST_LIMIT = 10
const MOVES_NEEDED = 3

const tryLiveTv = async ({channels, tools}) => {
  const results = []
  for (const channel of channels.slice(0, CHANNELS_TRIED)) {
    const result = await watchChannel({channel, tools})
    if (result.result === 'passed' || result.isGone) return result
    results.push(result)
  }
  return results[0] || {result: 'unsure', detail: 'there is no TV channel to try'}
}

const tryChange = async ({channels, watched, tools}) => {
  const others = channels.filter(({uuid}) => uuid !== watched).slice(0, CHANNELS_TRIED - 1)
  for (const channel of others) {
    const result = await watchChannel({channel, tools})
    if (result.result === 'passed' || result.isGone) return result
  }
  const back = await watchChannel({channel: channels.find(({uuid}) => uuid === watched), tools})
  return back.result === 'passed'
    ? {...back, detail: `${back.detail}; the other channels gave no proof`} : back
}

const watchChannel = async ({channel, tools}) => ({uuid: channel.uuid, channel: channel.name,
  ...await watch({target: {channel: channel.uuid}, media: 'live', tools})})

const stopRecording = async ({askBox, readPlayer}) => {
  const player = await readPlayer().catch(() => null)
  const plays = player?.media === 'recording' && ['playing', 'paused'].includes(player.state)
  if (plays) await askBox({action: 'stop'}).catch(() => null)
}

const watch = async ({target, media, tools}) => {
  const before = await tools.readPlayer().catch(() => null)
  const code = await askUntilReady({target, tools})
  if (code !== 200) return {result: 'unsure', detail: `the box did not start it (HTTP ${code})`}
  const samples = []
  let lost = 0
  for (let i = 0; i < SAMPLES && lost < LOST_LIMIT; i++) {
    await tools.sleep(SAMPLE_MS)
    const player = await tools.readPlayer().catch(() => undefined)
    lost = player === undefined ? lost + 1 : 0
    const isNew = player && player.media === media && player.request !== before?.request &&
      player.state !== 'idle'
    if (isNew) samples.push(player)
    if (samples.length && hasBoth(samples)) break
  }
  if (lost >= LOST_LIMIT) return judgeSilence(tools)
  if (!samples.length) return {result: 'unsure', detail: 'the box showed something else'}
  return judgePlayback({samples, media})
}

const judgeSilence = async ({askBox}) => {
  const code = await askBox({action: 'status'}).catch(() => null)
  return code === 0
    ? {result: 'failed', isGone: true, detail: 'the TV program stopped answering'}
    : {result: 'unsure', detail: 'this computer could not follow it'}
}

const judgeFailure = ({message}) => ({
  result: BROKEN_MESSAGES.includes(message) ? 'failed' : 'unsure',
  detail: message || 'the box could not play it',
})

const isProof = ({samples, media}) => {
  const steady = samples.filter((player) => player.state === 'playing' &&
    (media === 'recording' || (player.tuner > 0 && player.video_pid > 0 && player.video_type)))
  return steady.length >= PROOF_SAMPLES
}

const hasBoth = (samples) => pictureMoves(samples) && soundMoves(samples)

const askUntilReady = async ({target, tools}) => {
  let code = 0
  for (let i = 0; i < ASK_TRIES; i++) {
    code = await tools.askBox(target).catch(() => 0)
    if (code === 200) return code
    await tools.sleep(ASK_PAUSE_MS)
  }
  return code
}

const pictureMoves = (samples) => moves(samples.map((player) => player.maker_pts?.[0])) ||
  moves(samples.map((player) => player.height > 0 ? player.pts : 0))

const soundMoves = (samples) => moves(samples.map((player) => player.maker_pts?.[1]))

const soundStarts = (samples) => samples.some((player) => player.audio_status?.[0] ||
  player.passthrough_status?.[0])

const moves = (places) => new Set(places.filter((place) => place > 0)).size >= MOVES_NEEDED

const pause = (ms) => new Promise((resolve) => setTimeout(resolve, ms))
