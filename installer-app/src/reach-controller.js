import {findQuestion, reachFailure, secondAddressQuestion}
  from '../../installer/src/reach-words.js'
import {describeFailure} from './advice.js'

export const createReach = ({core, connect, viewBoxes, prompt, dropPrompts, emit, platform,
  runLog}) => {
  const state = {isReaching: false, stop: null}
  const {run, write: trace} = runLog

  const hasNearbyBox = async () => ({isNearby: await core.hasUnreachedBox({boxes: []})
    .catch(() => false)})

  const leftoverAddress = async () => ({address: await core.leftoverAddress().catch(() => null)})

  const reach = async ({address, isReachable}) => {
    const host = String(address ?? '').trim()
    const reply = await onceAtATime(secondAddressQuestion(platform), async (session) => {
      const {host: home, found, isLeftover} = await run({name: 'connect', isLast: false,
        work: () => core.reachBox({host, isSilent: !isReachable, ...session.options})})
      session.requireGoing()
      if (!found) return {error: 'no-answer', hasLog: true}
      return {...await connect({address: home}), isLeftover}
    })
    return reply.error ? {...reply, host} : reply
  }

  const findHidden = async () => {
    const reply = await onceAtATime(findQuestion(platform), async (session) => {
      const {boxes, isLeftover} = await run({name: 'search', isLast: false,
        work: () => core.findHiddenBoxes(session.options)})
      session.requireGoing()
      return {boxes: await viewBoxes(boxes), isLeftover}
    })
    if (!reply.failure) return reply
    return {...reply, failure: {...reply.failure,
      advice: reply.failure.advice.replace('Click Connect', 'Click Find it for me')}}
  }

  const onceAtATime = async (question, work) => {
    if (state.isReaching) return {error: 'already-reaching'}
    state.isReaching = true
    const stop = createStop()
    state.stop = stop
    const options = {listenForStop: () => stop, trace,
      ask: async () => !stop.isStopped() && prompt({kind: 'confirm', ...question}),
      tell: (text) => emit({type: 'connecting', text})}
    const requireGoing = () => { if (stop.isStopped()) throw cancelled() }
    try {
      return await work({options, requireGoing})
    } catch (error) {
      return {error: 'not-reached', reason: error.code, failure: describeFailure(error),
        hasLog: !['cancelled', 'stopped'].includes(error.code)}
    } finally {
      state.isReaching = false
      state.stop = null
    }
  }

  const cancelReach = () => {
    if (state.stop) {
      state.stop.stop()
      dropPrompts()
    }
    return {}
  }

  return {hasNearbyBox, leftoverAddress, reach, findHidden, cancelReach}
}

const cancelled = () => Object.assign(reachFailure({reason: 'stopped', isCancel: true}),
  {isCancel: true})

const createStop = () => {
  const state = {isStopped: false, reject: () => {}}
  const stopped = new Promise((_resolve, reject) => { state.reject = reject })
  stopped.catch(() => {})
  return {stopped, isStopped: () => state.isStopped, close: () => {}, stop: () => {
    state.isStopped = true
    state.reject(cancelled())
  }}
}
