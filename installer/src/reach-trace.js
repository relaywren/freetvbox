import {describeError, quietWriter} from './safe-text.js'
import {FACTORY_SERVER, FIXED_ADDRESS} from './reach-helper.js'
import {everyAddress, ipv4Of, isBoxMac, neighboursIn} from './reach-network.js'

export const withTrace = async ({system, trace, readsTable = false, work}) => {
  if (!trace) return work(system)
  const watch = watchReach({system, readsTable, write: quietWriter(trace)})
  try {
    const result = await work(watch.system)
    watch.end()
    return result
  } catch (error) {
    watch.end(error)
    throw error
  }
}

const SUMMARY_MS = 15000
const READ_MS = 5000

const watchReach = ({system, readsTable, write}) => {
  const state = {second: FACTORY_SERVER, cards: [], hosts: [], last: new Map(),
    unlisted: new Set(), summaryAt: -Infinity, readAt: -Infinity, isReading: false,
    isOver: false, table: null, portmap: null, probes: 0, silentProbes: 0, boxes: 0}

  const say = (describe) => {
    if (state.isOver) return
    try {
      const text = describe()
      if (text) write(text)
    } catch (error) {
      write(`a line of this log failed: ${describeError(error)}`)
    }
  }

  const sayIfNew = (key, text) => {
    if (state.last.get(key) === text) return
    state.last.set(key, text)
    say(() => text)
  }

  const watched = ({work, onEnd}) => {
    const begun = Date.now()
    const result = work()
    const tell = (outcome) => say(() => onEnd({...outcome, took: seconds(Date.now() - begun)}))
    Promise.resolve(result).then((value) => tell({value}), (error) => tell({error}))
    return result
  }

  const programFault = (what) => (error) => sayIfNew(what, `${what} failed: ${faultWords(error)}.`)

  const cardNumber = (id) => state.cards.findIndex((card) => card.id === id) + 1

  const entriesOf = ({name: cardName}) => ipv4Of(system.interfaces()[cardName])
    .filter(({address}) => address !== state.second)

  const cards = () => watched({
    work: () => system.cards({onError: programFault('The list of cards')}),
    onEnd: ({value, error}) => {
      if (error) return `the cards could not be read: ${faultWords(error)}.`
      state.cards = value
      tellKinds(value)
      return cardsLine(value)
    }})

  const listAddresses = async () => {
    const listed = await system.listAddresses({onError: programFault('The list of addresses')})
    say(() => {
      const inTen = everyAddress({interfaces: system.interfaces(), listed})
        .filter(({address}) => address.startsWith('10.') && address !== state.second)
      return `own addresses in 10.x: ${inTen.length}, on cards that are not connected: ` +
        `${inTen.filter(({isConnected}) => !isConnected).length}.`
    })
    return listed
  }

  const cardsLine = (found) => {
    const names = new Set(found.map((card) => card.name))
    const others = Object.entries(system.interfaces())
      .filter(([other, entries]) => !names.has(other) && ipv4Of(entries).length).length
    const list = found.map((card, index) => `card ${index + 1} (${[card.isMain && 'main',
      ...entriesOf(card).map(rangeWords)].filter(Boolean).join(', ')})`)
    return `network cards: ${list.join(', ') || 'none'}. ` +
      `Other networks (VPN or virtual): ${others}.`
  }

  const tellKinds = (found) => Promise.resolve(system.cardKinds(found))
    .then((kinds) => say(() => kinds.length &&
      kinds.map((kind, index) => `card ${index + 1} is ${kind}`).join(', ') + '.'))
    .catch(programFault('The kind of the cards'))

  const macsNear = (card) => watched({
    work: () => system.macsNear(card, {onError: programFault('The IPv6 ping')}),
    onEnd: ({value, error, took}) => {
      if (error) return `the IPv6 ping failed: ${faultWords(error)}.`
      state.boxes += value.length
      return `box MACs seen over IPv6 on card ${cardNumber(card.id)}: ${value.length} (${took}).`
    }})

  const sourceFor = async (host) => {
    const source = await system.sourceFor(host)
    if (host.startsWith('10.')) {
      sayIfNew('source', `source address for 10.x: ${sourceWords(source)}.`)
    }
    return source
  }

  const sourceWords = (source) => {
    if (!source) return 'none'
    if (source === state.second) return 'the second address'
    const index = state.cards.findIndex((card) => entriesOf(card)
      .some(({address}) => address === source))
    return index < 0 ? 'another network, such as a VPN' : `the usual address of card ${index + 1}`
  }

  const placeOfSecond = () => {
    const holder = Object.entries(system.interfaces())
      .find(([, entries]) => ipv4Of(entries).some(({address}) => address === state.second))?.[0]
    if (!holder) return 'not on this computer'
    const index = state.cards.findIndex((card) => card.name === holder)
    return index < 0 ? 'on another card' : `on card ${index + 1}`
  }

  const addAddress = async (args) => {
    state.second = args.address
    say(() => `adding the second address to card ${cardNumber(args.card)}.`)
    const added = await watched({work: () => system.addAddress(args),
      onEnd: ({error, took}) => error
        ? `the second address was not added after ${took}: ${faultWords(error)}` +
          `${error.helperCode === undefined ? '' : `, helper code ${error.helperCode}`}.`
        : `the second address was added after ${took}, with the time for the password. It is ` +
          `${placeOfSecond()}.`})
    state.readAt = -Infinity
    return {...added, release: () => watched({work: () => added.release(),
      onEnd: ({value}) => `the second address ${value ? 'was removed' : 'is still there'}.`})}
  }

  const readMac = (args) => watched({work: () => system.readMac(args),
    onEnd: ({value, error, took}) => {
      if (value && isBoxMac(value)) state.unlisted.add(args.host)
      return `${hostWords(args.host)} is not in the neighbour table. Its own MAC: ` +
        `${ownMacWords({value, error})} (${took}).`
    }})

  const giveAddress = (args) => {
    if (!readsTable) {
      say(() => `moving ${hostWords(args.host)}, found through ` +
        `${state.unlisted.has(args.host) ? 'its own answer' : 'the neighbour table'}.`)
    }
    return watched({work: () => system.giveAddress(args),
      onEnd: ({value, error, took}) => error
        ? `DHCP step failed after ${took}: ${faultWords(error)}.`
        : `DHCP step: the router gave an address in ${rangeOf(value)} after ${took}.`})
  }

  const hostWords = (host) => {
    if (!host.startsWith('10.')) return 'the home address'
    if (host === FIXED_ADDRESS) return 'the fixed address of Service Mode'
    if (!state.hosts.includes(host)) state.hosts.push(host)
    return `10.x address ${state.hosts.indexOf(host) + 1}`
  }

  const probe = (args) => {
    const begun = Date.now()
    const result = system.probe(args)
    Promise.resolve(result).then((found) => {
      state.probes += 1
      if (!found) state.silentProbes += 1
      if (!found && readsTable) readTable()
      const words = hostWords(args.host)
      if (state.last.get(words) === (found?.kind ?? null)) return
      state.last.set(words, found?.kind ?? null)
      say(() => `probe of ${words}: ${found?.kind ?? 'no reply'} ` +
        `(${seconds(Date.now() - begun)}).`)
    }).catch(programFault('The probe'))
    return result
  }

  const readNeighbours = async () => {
    try {
      const text = await system.readNeighbours()
      say(() => {
        state.table = tableCounts({text, second: state.second})
        const place = placeOfSecond()
        const facts = JSON.stringify([state.table.ten, state.table.boxesElsewhere,
          portmapFacts(state.portmap), place])
        if (facts === state.facts && Date.now() - state.summaryAt < SUMMARY_MS) return null
        Object.assign(state, {facts, summaryAt: Date.now()})
        return `${summary()}; second address ${place}.`
      })
      return text
    } catch (error) {
      programFault('The neighbour table')(error)
      throw error
    }
  }

  const readTable = () => {
    if (state.isReading || Date.now() - state.readAt < READ_MS) return
    Object.assign(state, {isReading: true, readAt: Date.now()})
    readNeighbours().catch(() => {}).finally(() => { state.isReading = false })
  }

  const callPortmap = ({onReply, ...args}) => {
    const counts = {sent: 0, errors: new Map(), replies: 0, tenReplies: 0}
    state.portmap = counts
    return system.callPortmap({...args,
      onSent: (error) => {
        counts.sent += 1
        if (error) addTo(counts.errors, faultWords(error))
      },
      onFault: (error) => addTo(counts.errors, `socket ${faultWords(error)}`),
      onReply: (host) => {
        counts.replies += 1
        if (host.startsWith('10.')) counts.tenReplies += 1
        onReply(host)
      }})
  }

  const summary = () => [tableWords(state.table), portmapWords(state.portmap)]
    .filter(Boolean).join('; ')

  const end = (error) => {
    const boxes = `box MACs over IPv6 ${state.boxes}`
    say(() => `at the end: ${[boxes, summary()].filter(Boolean).join('; ')}.`)
    if (state.probes) say(() => `probes: ${state.probes}, with no reply: ${state.silentProbes}.`)
    if (error?.cause) say(() => `cause: ${describeError(error.cause)}`)
    if (error && !error.code) say(() => `fault: ${describeError(error)}`)
    say(() => `reason: ${error ? error.code ?? 'fault' : 'found'}.`)
    state.isOver = true
  }

  say(() => `second address at the start: ${placeOfSecond()}.`)

  return {end, system: {...system, cards, listAddresses, macsNear, sourceFor, addAddress, readMac,
    giveAddress, probe, readNeighbours, callPortmap}}
}

const tableCounts = ({text, second}) => {
  const rows = String(text).split(/\r?\n/).filter((line) => !line.includes('---'))
    .map((line) => ({host: ADDRESS.exec(line)?.[0], mac: neighboursIn(line)[0]?.mac}))
    .filter(({host, mac}) => host && host !== second && !isGroup({host, mac}))
  const isTen = ({host}) => host.startsWith('10.')
  return {all: countsOf(rows), ten: countsOf(rows.filter(isTen)),
    boxesElsewhere: rows.filter((row) => !isTen(row) && hasBoxMac(row)).length}
}

const countsOf = (rows) => ({rows: rows.length, incomplete: rows.filter(({mac}) => !mac).length,
  boxes: rows.filter(hasBoxMac).length})

const tableWords = (table) => table && `neighbour rows ${table.all.rows} (incomplete ` +
  `${table.all.incomplete}), in 10.x ${table.ten.rows} (incomplete ${table.ten.incomplete}, ` +
  `box MAC ${table.ten.boxes}), box MAC outside 10.x ${table.boxesElsewhere}`

const ADDRESS = /(?<![\d.])\d{1,3}(?:\.\d{1,3}){3}(?![\d.])/

const isGroup = ({host, mac}) => mac === 'ff:ff:ff:ff:ff:ff' || Number(host.split('.')[0]) >= 224

const hasBoxMac = ({mac}) => Boolean(mac) && isBoxMac(mac)

const portmapFacts = (counts) => counts &&
  [[...counts.errors.keys()], counts.replies > 0, counts.tenReplies > 0]

const portmapWords = (counts) => {
  if (!counts) return ''
  const errors = [...counts.errors].map(([code, count]) => `${code} ${count}`).join(', ')
  return `portmap calls ${counts.sent}, errors ${errors || 0}, replies ${counts.replies} ` +
    `(from 10.x ${counts.tenReplies})`
}

const faultWords = (error) => {
  if (error?.killed) return 'time limit'
  return typeof error?.code === 'number' ? `exit code ${error.code}`
    : error?.code ?? error?.name ?? 'unknown'
}

const ownMacWords = ({value, error}) => {
  if (error) return `not read, ${faultWords(error)}`
  if (!value) return 'none'
  return isBoxMac(value) ? 'a box' : 'another maker'
}

const rangeWords = ({address, netmask}) => `${rangeOf(address)}/${prefixOf(netmask)}`

const rangeOf = (address) => {
  const [first, second] = address.split('.').map(Number)
  if (first === 10) return '10.x'
  if (first === 192 && second === 168) return '192.168.x'
  if (first === 172 && second >= 16 && second <= 31) return '172.16-31.x'
  return first === 169 && second === 254 ? '169.254.x (no address from a router)' : 'another range'
}

const prefixOf = (netmask) => netmask.split('.')
  .reduce((bits, part) => bits + Number(part).toString(2).replaceAll('0', '').length, 0)

const addTo = (counts, key) => counts.set(key, (counts.get(key) ?? 0) + 1)

const seconds = (ms) => `${(ms / 1000).toFixed(1)} s`
