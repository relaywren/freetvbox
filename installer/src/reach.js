import crypto from 'node:crypto'
import {FACTORY_SERVER} from './reach-helper.js'
import {networkCards, sharesNetwork, sharesSmallNetwork} from './reach-network.js'
import {addressesNow, answerFrom, isOnCardNetwork, lookForBox, moveToHome, nearCard, NO_CARDS,
  PROBE_MS, realSystem, settled, withPresentAddress, withSecondAddress} from './reach-steps.js'
import {askInTerminal, inPlainWords, runLogged, stopOnCtrlC, tellLeftover, warnStayed}
  from './reach-terminal.js'
import {withTrace} from './reach-trace.js'
import {CONNECTING, MOVING, NEARBY_BOX, reachFailure, secondAddressQuestion, USING_LAST_ADDRESS}
  from './reach-words.js'

export const reachBox = ({host, ask, tell = () => {}, inWindow = false, isSilent = false, trace,
  ...pretend}) => withTrace({trace, readsTable: true,
  system: {...realSystem, ...pretend},
  work: (system) => reachWith({system, host, ask, tell, inWindow, isSilent})})

const reachWith = async ({system, host, ask, tell, inWindow, isSilent}) => {
  const isServiceMode = SERVICE_MODE_ADDRESS.test(host)
  const looking = isServiceMode ? settled(lookForBox(system)) : null
  const old = isServiceMode ? await system.note.current() : null
  const isOldBeside = Boolean(old) && sameFirstThree(old.address, host)
  if (isOldBeside && old.isBusy) throw reachFailure({reason: 'busy'})
  const direct = isSilent ? null : await system.probe({host, timeoutMs: PROBE_MS})
  if ((direct && !isOldBeside) || !isServiceMode) return {host, found: direct}
  const {cards, near, card, isSeen} = (await looking).value ?? NO_CARDS
  const interfaces = withoutAddress({interfaces: system.interfaces(), address: old?.address})
  const isHome = (address) => isOnCardNetwork({address, cards, interfaces})
  const work = (signal) => moveHome({host, isSeen, isHome, tell, system, signal})
  const explain = (error) => explained({error, host})
  if (isOldBeside) return moveWithOld({tell, system, work, explain})
  const addresses = (await addressesNow(system)).filter(({address}) => address !== old?.address)
  const plan = secondAddressPlan({host, near, addresses, pick: system.pick})
  if (plan.own) throw reachFailure({reason: 'own-address', ...plan.own})
  if (plan.isInside) return {host, found: null}
  if (plan.overlaps) throw reachFailure({reason: 'overlaps', host})
  if (plan.other) throw reachFailure({reason: 'other-card', ...plan.other})
  if (!card) throw reachFailure({reason: 'not-here'})
  if (!await ask()) throw reachFailure({reason: 'cancelled'})
  const stop = system.listenForStop()
  try {
    return await withSecondAddress({address: plan.address, card, host, inWindow,
      old: old?.isBusy ? null : old, stop, system, work, explain})
  } finally {
    stop.close()
  }
}

const moveWithOld = async ({tell, system, work, explain}) => {
  tell(USING_LAST_ADDRESS)
  const stop = system.listenForStop()
  try {
    return await withPresentAddress({stop, work, explain})
  } finally {
    stop.close()
  }
}

export const reachFromTerminal = async ({host, ui, ...pretend}) => {
  if (!host) return host
  await tellLeftover({ui, note: pretend.note ?? realSystem.note})
  const ask = () => askInTerminal({ui, question: secondAddressQuestion(process.platform)})
  try {
    const reached = await runLogged({ui, name: 'connect',
      isTraced: SERVICE_MODE_ADDRESS.test(host), work: (trace) =>
      reachBox({host, ask, tell: (text) => ui.info(text), listenForStop: stopOnCtrlC, trace,
        ...pretend})})
    if (reached.isLeftover) warnStayed(ui)
    if (reached.host !== host) ui.info(`The box is now at ${reached.host} on your home network.`)
    return reached.host
  } catch (error) {
    throw inPlainWords(error)
  }
}

export const hasUnreachedBox = async ({boxes, cards = networkCards, macsNear = nearCard}) => {
  if (boxes.some(({kind}) => kind === 'service-mode')) return false
  const known = new Set(boxes.map(({mac}) => mac?.toLowerCase()).filter(Boolean))
  const near = await Promise.all((await cards()).map((card) => macsNear(card)))
  return near.flat().some((mac) => !known.has(mac))
}

export const nearbyBoxLine = `${NEARBY_BOX.message} ${NEARBY_BOX.advice}`

export const secondAddressPlan = ({host, near, addresses, pick = crypto.randomInt}) => {
  const names = new Set(near.map(({name}) => name))
  const isBeside = ({name, isConnected}) => isConnected && names.has(name)
  const own = addresses.find(({address}) => address === host)
  if (own) return {own}
  if (addresses.some((entry) => isBeside(entry) && sharesNetwork({host, entry}))) {
    return {isInside: true}
  }
  const inRange = addresses.filter((entry) => entry.isUp && sharesSmallNetwork({host, entry}))
  const overlaps = [0, 255].includes(numberOf(host)) || inRange.some(isBeside)
  if (overlaps) return {overlaps}
  if (inRange.length) return {other: inRange[0]}
  return {address: addressBeside({host, pick, taken: addresses.map(({address}) => address)})}
}

export const addressBeside = ({host, pick, taken = []}) => {
  const unusable = new Set([host, FACTORY_SERVER, ...taken])
  const free = Array.from({length: 252}, (_, index) => `${firstThree(host)}.${index + 2}`)
    .filter((address) => !unusable.has(address))
  return free[pick(free.length)]
}

const numberOf = (address) => Number(address.split('.')[3])

const firstThree = (address) => address.slice(0, address.lastIndexOf('.'))

const sameFirstThree = (left, right) => firstThree(left) === firstThree(right)

const withoutAddress = ({interfaces, address}) => Object.fromEntries(Object.entries(interfaces)
  .map(([name, list]) => [name, (list ?? []).filter((entry) => entry.address !== address)]))

const SERVICE_MODE_ADDRESS = /^10(\.(25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)){3}$/

const moveHome = async ({host, isSeen, isHome, tell, system, signal}) => {
  tell(CONNECTING)
  if (!await answerFrom({host, system, signal})) {
    throw reachFailure({reason: isSeen ? 'no-reply' : 'not-here', host})
  }
  tell(MOVING)
  return moveToHome({host, isHome, system, signal})
}

const explained = ({error, host}) => {
  if (error.advice) return error
  const reason = error.code === 'auth' ? 'asks-password' : 'too-slow'
  return Object.assign(reachFailure({reason, host}), {cause: error})
}
