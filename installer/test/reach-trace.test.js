import {test} from 'node:test'
import assert from 'node:assert/strict'
import {findHiddenBoxes, findHiddenFromTerminal} from '../src/find-hidden-box.js'
import {reachBox} from '../src/reach.js'
import {tellLogFile} from '../src/reach-terminal.js'
import {reachFailure} from '../src/reach-words.js'
import {cardKinds} from '../src/reach-network.js'
import {callPortmap} from '../src/portmap-call.js'
import {redact} from '../src/safe-text.js'
import {EventEmitter} from 'node:events'

const MAC = '0c:56:5c:6f:4c:b1'
const BOX = '10.245.252.66'
const HOME = '192.168.1.57'
const OWN = '192.168.1.20'
const boxRow = `? (${BOX}) at c:56:5c:6f:4c:b1 on en0 ifscope [ethernet]`
const homeRows = ['? (192.168.1.1) at 60:a4:b7:1:2:3 on en0 ifscope [ethernet]',
  '? (192.168.1.27) at (incomplete) on en0 ifscope [ethernet]',
  '? (10.0.0.88) at a4:83:e7:1:2:3 on en0 ifscope permanent [ethernet]',
  '? (10.255.255.255) at ff:ff:ff:ff:ff:ff on en0 ifscope [ethernet]'].join('\n')

const ipv4 = (address, netmask = '255.255.255.0') =>
  ({family: 'IPv4', address, netmask, internal: false})

const pretend = ({usual = ipv4(OWN), table = `${homeRows}\n${boxRow}`, macs = [MAC], addFailure,
  ...more} = {}) => {
  const lines = []
  const state = {second: null}
  return {lines, listenMs: 20, settleMs: 1, pauseMs: 1, answerMs: 0,
    trace: (line) => { lines.push(line) },
    note: {write: async () => {}, leftover: async () => null, forget: async () => {},
      keep: async () => {}, current: async () => null},
    ask: async () => true, cards: async () => [{id: 'en0', name: 'en0', isMain: true}],
    cardKinds: async () => ['Wi-Fi'], macsNear: async () => macs,
    interfaces: () => ({en0: [usual, ...(state.second ? [ipv4(state.second, '255.0.0.0')] : [])]}),
    sourceFor: async (host) => host.startsWith('10.') && state.second ? state.second : usual.address,
    listAddresses: async () => [], isUsed: async () => false, readNeighbours: async () => table,
    callPortmap: ({onSent}) => {
      onSent(null)
      onSent(Object.assign(new Error(), {code: 'EHOSTUNREACH'}))
      return {close: () => {}}
    },
    probe: async ({host}) => [BOX, HOME].includes(host) ? {host, kind: 'service-mode'} : null,
    giveAddress: async () => HOME,
    addAddress: async ({address}) => {
      if (addFailure) throw Object.assign(reachFailure({reason: addFailure}), {helperCode: 23})
      state.second = address
      return {release: async () => { state.second = null; return true }}
    }, ...more}
}

const isIn = (lines, pattern) => assert.match(lines.join('\n'), pattern)
const search = (network) => findHiddenBoxes(network)
const connect = (network) => reachBox({host: BOX, pick: () => 5, ...network})
const failsWith = (code) => async (network) => {
  await assert.rejects(search(network), {code})
  isIn(network.lines, new RegExp(`^reason: ${code}\\.$`, 'm'))
}

test('a search that finds the box has each step in the trace', async () => {
  const network = pretend()
  await search(network)
  const {lines} = network
  isIn(lines, /network cards: card 1 \(main, 192\.168\.x\/24\)\. Other networks .*: 0\./)
  isIn(lines, /card 1 is Wi-Fi\./)
  isIn(lines, /box MACs seen over IPv6 on card 1: 1 /)
  isIn(lines, /source address for 10\.x: the usual address of card 1\./)
  isIn(lines, /was added after [\d.]+ s, with the time for the password\. It is on card 1\./)
  isIn(lines, /source address for 10\.x: the second address\./)
  isIn(lines, /probe of 10\.x address 1: service-mode/)
  isIn(lines, /DHCP step: the router gave an address in 192\.168\.x /)
  isIn(lines, /the second address was removed\./)
  isIn(lines, /reason: found\.$/)
})

test('the trace says which way the box was found, with no address or MAC in it', async () => {
  const listed = pretend()
  await search(listed)
  isIn(listed.lines, /moving 10\.x address 1, found through the neighbour table\./)
  const heard = pretend({table: '', readMac: async () => MAC, callPortmap: ({onReply}) => {
    onReply(BOX)
    return {close: () => {}}
  }})
  await search(heard)
  isIn(heard.lines, /10\.x address 1 is not in the neighbour table\. Its own MAC: a box \(/)
  isIn(heard.lines, /moving 10\.x address 1, found through its own answer\./)
  assert.doesNotMatch(heard.lines.join('\n'), /(\d{1,3}\.){3}\d|([0-9a-f]{1,2}:){3}/i)
  const refused = pretend({...heard, lines: [], readMac: async () => {
    throw Object.assign(new Error('x'), {code: 'auth'})
  }})
  refused.trace = (line) => { refused.lines.push(line) }
  await failsWith('hidden-no-reply')(refused)
  isIn(refused.lines, /Its own MAC: not read, auth \(/)
})

test('a box with no address has the counts that name the cause', async () => {
  const network = pretend({table: `${homeRows}\n? (10.9.9.9) at (incomplete) on en0\n` +
    '? (192.168.1.60) at c:56:5c:6f:4c:b1 on en0'})
  await failsWith('hidden-no-reply')(network)
  isIn(network.lines, new RegExp('neighbour rows 4 \\(incomplete 2\\), in 10\\.x 1 \\(incomplete 1, box MAC 0\\), ' +
    'box MAC outside 10\\.x 1; portmap calls 2, errors EHOSTUNREACH 1, replies 0 ' +
    '\\(from 10\\.x 0\\); second address on card 1\\.'))
  isIn(network.lines, /probe of the fixed address of Service Mode: no reply/)
  isIn(network.lines, /at the end: box MACs over IPv6 1; neighbour rows 4 /)
})

const ENDS = {
  'hidden-not-here': {macs: [], table: ''},
  cancelled: {ask: async () => false},
  'wide-network': {usual: ipv4('10.0.0.5', '255.0.0.0')},
  vpn: {sourceFor: async (host) => host.startsWith('10.') ? '10.8.0.2' : OWN},
  'address-in-use': {usual: ipv4('10.0.0.5'), isUsed: async () => true},
  busy: {note: {current: async () => ({card: 'en0', address: '10.0.0.88', isBusy: true})}},
  unavailable: {addFailure: 'unavailable'},
  refused: {addFailure: 'refused'},
  'no-lease': {giveAddress: async () => { throw reachFailure({reason: 'no-lease'}) }},
  'not-moved': {giveAddress: async () => { throw reachFailure({reason: 'not-moved'}) }},
  'other-network': {giveAddress: async () => '172.20.1.4'},
  'asks-password': {giveAddress: async () => { throw Object.assign(new Error('x'), {code: 'auth'}) }},
}

for (const [code, setting] of Object.entries(ENDS)) {
  test(`the trace ends with ${code}`, () => failsWith(code)(pretend(setting)))
}

test('a stop and a fault of the program end the trace', async () => {
  const stopped = Promise.reject(reachFailure({reason: 'stopped'}))
  stopped.catch(() => {})
  await failsWith('stopped')(pretend({table: '', listenMs: 5000,
    listenForStop: () => ({stopped, isStopped: () => true, close: () => {}})}))
  const broken = pretend({note: {current: async () => { throw new TypeError('secret') }}})
  await assert.rejects(search(broken), TypeError)
  isIn(broken.lines, /fault: TypeError\n\s+at /)
  isIn(broken.lines, /reason: fault\.$/)
})

test('errors that a search leaves out are in the trace', async () => {
  const network = pretend({
    readNeighbours: async () => { throw Object.assign(new Error(), {code: 'ENOENT'}) },
    macsNear: async (_card, {onError}) => { onError({code: 2}); return [MAC] }, addFailure: undefined})
  await failsWith('hidden-no-reply')(network)
  isIn(network.lines, /The neighbour table failed: ENOENT\./)
  isIn(network.lines, /The IPv6 ping failed: exit code 2\./)
  const refused = pretend({addFailure: 'unavailable'})
  await failsWith('unavailable')(refused)
  isIn(refused.lines, /was not added after [\d.]+ s: unavailable, helper code 23\./)
})

test('the trace has no MAC, no address and no name of a card', async () => {
  const network = pretend({cards: async () => [{id: '12', name: 'Café Wi-Fi', isMain: true}],
    interfaces: () => ({'Café Wi-Fi': [ipv4(OWN)], enx0c565c6f4cb1: [ipv4('100.64.0.2')]})})
  await findHiddenBoxes(network)
  const text = network.lines.join('\n')
  assert.doesNotMatch(text, /Café|enx|(\d{1,3}\.){3}\d|([0-9a-f]{1,2}:){3}/i)
  assert.equal(redact({text, person: {home: '/Users/sam', name: 'sam', computer: 'Sams-Mac'}}), text)
})

test('a trace that fails, now or later, changes nothing in a search', async () => {
  for (const trace of [() => { throw new Error('full') }, async () => { throw new Error('full') }]) {
    assert.equal((await findHiddenBoxes(pretend({trace}))).boxes[0].host, HOME)
    await assert.rejects(findHiddenBoxes(pretend({trace, macs: [], table: ''})),
      {code: 'hidden-not-here'})
  }
  const broken = pretend({cardKinds: () => { throw new Error('no kinds') }})
  assert.equal((await findHiddenBoxes(broken)).boxes[0].host, HOME)
})

test('a connect has its own trace, with the neighbour table while the box is silent', async () => {
  const good = pretend({probe: async ({host}) => host === HOME || good.lines.some((line) =>
    /was added/.test(line)) ? {host, kind: 'service-mode'} : null})
  assert.equal((await connect(good)).host, HOME)
  isIn(good.lines, /^second address at the start: not on this computer/)
  isIn(good.lines, /reason: found\.$/)
  const silent = pretend({probe: async () => {
    await new Promise((resolve) => setTimeout(resolve, 5))
    return null
  }})
  await assert.rejects(connect(silent), {code: 'no-reply'})
  isIn(silent.lines, /neighbour rows 4 \(incomplete 1\), in 10\.x 2 \(incomplete 0, box MAC 1\), .*; second address on card 1\./)
  isIn(silent.lines, /probes: 2, with no reply: 2\./)
  isIn(silent.lines, /reason: no-reply\.$/)
})

test('the terminal run has its name in the log of the run, and says which file to send', async () => {
  const told = []
  const names = []
  const ui = {info: (text) => told.push(text), title: () => {}, warn: () => {},
    interactive: () => false, confirm: async () => true,
    runLog: {file: () => '/x/run.log', write: () => {},
      run: ({name, isLast, work}) => { names.push([name, isLast]); return work() }}}
  const {ask, ...network} = pretend({macs: [], table: ''})
  await assert.rejects(findHiddenFromTerminal({ui, ...network}), {code: 'hidden-not-here'})
  assert.deepEqual(names, [['search', false]])
  tellLogFile(ui)
  assert.equal(told.at(-1), 'To ask for help, send this file: /x/run.log')
})

test('the portmap call reports what was sent and why a socket failed', async () => {
  const seen = []
  const state = {opened: 0}
  const createSocket = () => Object.assign(new EventEmitter(), {close: () => {},
    setBroadcast: () => {}, send: (_call, _port, _address, done) => done(null),
    bind(_options, onBound) {
      const isReady = ++state.opened > 1
      setImmediate(() => isReady ? onBound()
        : this.emit('error', Object.assign(new Error(), {code: 'EADDRNOTAVAIL'})))
    }})
  const portmap = callPortmap({from: '10.0.0.88', onReply: () => {}, everyMs: 5, createSocket,
    onSent: (error) => seen.push(error), onFault: ({code}) => seen.push(code)})
  while (seen.length < 3) await new Promise((resolve) => setTimeout(resolve, 2))
  portmap.close()
  assert.deepEqual(seen.slice(0, 3), ['EADDRNOTAVAIL', null, null])
})

test('each system says which card is Wi-Fi', async () => {
  const cards = [{name: 'en0'}, {name: 'en7'}]
  const run = async () => 'Hardware Port: Wi-Fi\nDevice: en0\nEthernet Address: x\n\n' +
    'Hardware Port: USB LAN\nDevice: en7\n'
  assert.deepEqual(await cardKinds({cards, platform: 'darwin', run}), ['Wi-Fi', 'not Wi-Fi'])
  assert.deepEqual(await cardKinds({cards, platform: 'darwin', run: async () => ''}),
    ['of an unknown kind', 'of an unknown kind'])
  assert.deepEqual(await cardKinds({cards, platform: 'linux',
    exists: async (file) => file.includes('en7')}), ['not Wi-Fi', 'Wi-Fi'])
  assert.deepEqual(await cardKinds({cards: [{isWifi: true}], platform: 'win32'}), ['Wi-Fi'])
})
