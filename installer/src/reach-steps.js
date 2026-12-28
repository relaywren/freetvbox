import crypto from 'node:crypto'
import net from 'node:net'
import os from 'node:os'
import {arpTable, probeHost} from './discover.js'
import {giveHomeAddress, readBoxMac} from './home-address.js'
import {addSecondAddress} from './reach-helper.js'
import {createNote} from './reach-note.js'
import {boxMacsNear, cardKinds, everyAddress, ipv4Of, isUsedByAnother, listedAddresses,
  networkCards, programRunner, sharesNetwork, sourceAddressFor} from './reach-network.js'
import {callPortmap} from './portmap-call.js'
import {reachFailure, stayedAddress} from './reach-words.js'
import {openShell} from './telnet.js'

export const PROBE_MS = 3000
const ANSWER_MS = 20000
const WORK_MS = 100000
const LISTEN_MS = 60000
const SETTLE_MS = 5000

const neverStops = () => ({stopped: new Promise(() => {}), isStopped: () => false, close: () => {}})

export const nearCard = (card, {onError} = {}) => boxMacsNear({card, run: programRunner(onError)})
  .catch((error) => {
    onError?.(error)
    return []
  })

export const realSystem = {
  probe: probeHost,
  cards: ({onError} = {}) => networkCards({run: programRunner(onError)}),
  cardKinds: (cards) => cardKinds({cards}),
  interfaces: () => os.networkInterfaces(),
  listAddresses: ({onError} = {}) => listedAddresses({run: programRunner(onError)}),
  macsNear: nearCard,
  addAddress: addSecondAddress,
  giveAddress: ({host, signal}) => giveHomeAddress({host, connect: openShell, signal}),
  readMac: ({host, signal}) => readBoxMac({host, connect: openShell, signal}),
  listenForStop: neverStops,
  pick: crypto.randomInt,
  note: createNote(),
  answerMs: ANSWER_MS,
  readNeighbours: arpTable,
  callPortmap,
  sourceFor: sourceAddressFor,
  isUsed: isUsedByAnother,
  listenMs: LISTEN_MS,
  settleMs: SETTLE_MS,
  pauseMs: 500,
}

export const withSecondAddress = async ({address, card, host, inWindow, old, stop, system, work,
  explain}) => {
  await system.note.write({card: card.id, address})
  const second = await system.addAddress({card: card.id, address, host, inWindow, old,
    stopped: stop.stopped}).catch(async (error) => {
    if (!await system.note.current()) await system.note.keep(old)
    throw stop.isStopped() ? reachFailure({reason: 'cancelled'}) : error
  })
  const move = await runWithin({stop, work})
  const isLeftover = !await second.release()
  if (!isLeftover) await system.note.forget()
  if (!isLeftover) await system.note.keep(old)
  if (move.error?.code === 'stopped' && !isLeftover) {
    throw reachFailure({reason: 'stopped', isUndone: true, isCancel: move.error.isCancel})
  }
  if (move.error) throw withLeftover({error: explain(move.error), isLeftover})
  return {...move.value, isLeftover}
}

export const withPresentAddress = async ({stop, work, explain}) => {
  const move = await runWithin({stop, work})
  if (move.error) throw explain(move.error)
  return {...move.value, isLeftover: false}
}

const runWithin = async ({stop, work}) => {
  const working = new AbortController()
  const result = await settled(within({ms: WORK_MS, stopped: stop.stopped,
    work: work(working.signal)}))
  working.abort()
  return result
}

export const moveToHome = async ({host, isHome, system, signal}) => {
  const home = await system.giveAddress({host, signal})
  if (!isHome(home)) throw reachFailure({reason: 'other-network'})
  const found = await answerFrom({host: home, system, signal})
  if (!found) throw reachFailure({reason: 'other-network'})
  return {host: home, found}
}

export const answerFrom = async ({host, system, signal}) => {
  const deadline = Date.now() + system.answerMs
  for (;;) {
    const found = await system.probe({host, timeoutMs: PROBE_MS})
    if (found || signal.aborted || Date.now() >= deadline) return found
    await new Promise((resolve) => setTimeout(resolve, 500))
  }
}

export const NO_CARDS = {cards: [], near: [], card: null, isSeen: false, macs: []}

export const lookForBox = async (system) => {
  const cards = await system.cards()
  const seen = await Promise.all(cards.map((card) => system.macsNear(card)))
  const seeing = cards.filter((_card, index) => seen[index].length > 0)
  const isSeen = seeing.length > 0
  const near = isSeen ? seeing : cards
  return {cards, near, card: near[0], isSeen,
    macs: [...new Set(seen.flat())]}
}

export const addressesNow = async (system) => {
  const {value: listed = []} = await settled(system.listAddresses())
  return everyAddress({interfaces: system.interfaces(), listed})
}

export const isOnCardNetwork = ({address, cards, interfaces}) => net.isIPv4(address) &&
  cards.flatMap(({name}) => ipv4Of(interfaces[name]))
    .some((entry) => entry.address !== address && sharesNetwork({host: address, entry}))

export const settled = (work) => work.then((value) => ({value}), (error) => ({error}))

const within = ({ms, work, stopped}) => {
  let timer
  const late = new Promise((_resolve, reject) => {
    timer = setTimeout(() => reject(reachFailure({reason: 'too-slow'})), ms)
  })
  work.catch(() => {})
  return Promise.race([work, late, stopped]).finally(() => clearTimeout(timer))
}

const withLeftover = ({error, isLeftover}) => isLeftover
  ? Object.assign(error, {advice: `${error.advice} ${stayedAddress(process.platform).message} ` +
    stayedAddress(process.platform).advice}) : error
