import {test} from 'node:test'
import assert from 'node:assert/strict'
import {addressBeside, hasUnreachedBox, reachBox, reachFromTerminal, secondAddressPlan}
  from '../src/reach.js'
import fs from 'node:fs'
import net from 'node:net'
import os from 'node:os'
import path from 'node:path'
import {giveHomeAddress, LEASE_SCRIPT, readBoxMac} from '../src/home-address.js'
import {everyAddress} from '../src/reach-network.js'
import {createRunLog} from '../src/run-log.js'
import {addressFromLastTime, reachFailure, secondAddressQuestion} from '../src/reach-words.js'

const BOX = '10.204.236.90'
const HOME = '192.168.1.57'
const EN0 = {id: 'en0', name: 'en0', isMain: true}

const ipv4 = (address, netmask = '255.255.255.0') =>
  ({family: 'IPv4', address, netmask, internal: false})

const pretendNetwork = ({interfaces = {en0: [ipv4('192.168.1.20')]}, seen = true, reachable = true,
  lease = HOME, sameNetwork = true, removes = true, listed = [], addFailure, answersDirectly = false, moveError, old = null} = {}) => {
  const calls = []
  const state = {hasSecond: false}
  return {
    calls,
    answerMs: 0,
    note: {write: async ({address}) => { calls.push(`note ${address}`) },
      forget: async () => { calls.push('forget') }, leftover: async () => null,
      current: async () => old,
      keep: async (kept) => { if (kept) calls.push(`keep ${kept.address}`) }},
    pick: () => 88,
    ask: async () => { calls.push('ask'); return true },
    tell: () => {},
    interfaces: () => interfaces,
    listAddresses: async () => listed,
    cards: async () => [EN0],
    macsNear: async () => seen ? ['0c:56:5c:00:1a:2b'] : [],
    probe: async ({host}) => {
      const isBox = host === BOX && (answersDirectly || (state.hasSecond && reachable))
      const isHome = host === lease && sameNetwork
      return isBox || isHome ? {host, kind: 'service-mode'} : null
    },
    addAddress: async ({card, address}) => {
      calls.push(`add ${card} ${address}`)
      if (addFailure) throw reachFailure({reason: addFailure, host: BOX})
      state.hasSecond = true
      return {release: async () => {
        calls.push('remove')
        state.hasSecond = false
        return removes
      }}
    },
    giveAddress: async () => {
      assert.ok(state.hasSecond)
      if (moveError) throw moveError
      if (!lease) throw reachFailure({reason: 'no-lease'})
      calls.push('lease')
      return lease
    },
  }
}

const failsWith = (code) => (error) => {
  assert.equal(error.code, code)
  assert.ok(error.message && error.advice)
  return true
}

test('the second address is beside the box and never the box or an edge of the network', () => {
  for (let last = 1; last <= 254; last++) {
    const chosen = Array.from({length: 251}, (_, number) => Number(addressBeside({
      host: `10.1.2.${last}`, pick: () => number}).split('.')[3]))
    assert.equal(new Set(chosen).size, 251)
    assert.ok(chosen.every((number) => number !== last && number > 1 && number < 254), String(last))
  }
})

test('a box at an address that ends in 0 or 255 needs a new address', () => {
  const interfaces = {en0: [ipv4('192.168.1.20')]}
  for (const host of ['10.4.5.0', '10.4.5.255']) {
    assert.equal(secondAddressPlan({host, near: [EN0],
      addresses: everyAddress({interfaces, listed: []})}).overlaps, true)
  }
})

test('networks that already use 10.x decide between a second address, none and a stop', () => {
  const plan = ({host, card = 'en0', address, netmask}) => secondAddressPlan({host, near: [EN0], pick: () => 88,
    addresses: everyAddress({listed: [],
      interfaces: {en0: [ipv4('192.168.1.20')], [card]: [ipv4(address, netmask)]}})})
  assert.equal(plan({host: BOX, address: '10.0.0.5', netmask: '255.255.255.0'}).address, '10.204.236.91')
  assert.equal(plan({host: BOX, address: '10.1.1.5', netmask: '255.255.255.0'}).address, '10.204.236.91')
  assert.equal(plan({host: BOX, address: '10.0.0.88', netmask: '255.0.0.0'}).isInside, true)
  assert.equal(plan({host: '10.0.0.77', address: '10.0.0.5', netmask: '255.255.255.0'}).isInside, true)
  assert.equal(plan({host: BOX, card: 'utun4', address: '10.8.0.2', netmask: '255.0.0.0'}).address,
    '10.204.236.91')
  assert.equal(plan({host: BOX, card: 'utun4', address: '10.204.236.4',
    netmask: '255.255.255.255'}).other.address, '10.204.236.4')
  assert.equal(plan({host: BOX, address: '10.204.236.4', netmask: '255.255.255.192'}).overlaps, true)
})

test('a box on another network is reached once and then used at its home address', async () => {
  const network = pretendNetwork()
  const reached = await reachBox({host: BOX, ...network})
  assert.deepEqual(reached, {host: HOME, found: {host: HOME, kind: 'service-mode'}, isLeftover: false})
  assert.deepEqual(network.calls, ['ask', 'note 10.204.236.91', 'add en0 10.204.236.91',
    'lease', 'remove', 'forget'])
})

test('nobody is asked when the box answers, is on this network, or is not at a 10.x address', async () => {
  const direct = pretendNetwork({answersDirectly: true})
  assert.equal((await reachBox({host: BOX, ...direct})).host, BOX)
  const inside = pretendNetwork({interfaces: {en0: [ipv4('10.0.0.88', '255.0.0.0')]}})
  assert.deepEqual(await reachBox({host: BOX, ...inside}), {host: BOX, found: null})
  const other = pretendNetwork()
  assert.deepEqual(await reachBox({host: '192.168.7.9', ...other}), {host: '192.168.7.9', found: null})
  assert.deepEqual([...direct.calls, ...inside.calls, ...other.calls], [])
})

test('the card that sees the box wins over the main card', async () => {
  const network = pretendNetwork()
  await reachBox({host: BOX, ...network, cards: async () => [EN0, {id: 'en7', name: 'en7'}],
    macsNear: async ({id}) => id === 'en7' ? ['0c:56:5c:00:1a:2b'] : []})
  assert.equal(network.calls[2], 'add en7 10.204.236.91')
})

test('No to the question changes nothing', async () => {
  const network = pretendNetwork()
  await assert.rejects(reachBox({host: BOX, ...network, ask: async () => false}), failsWith('cancelled'))
  assert.deepEqual(network.calls, [])
})

const FAILURES = [
  ['cancelled', {addFailure: 'cancelled'}],
  ['refused', {addFailure: 'refused'}],
  ['unavailable', {addFailure: 'unavailable'}],
  ['no-reply', {reachable: false}],
  ['not-here', {reachable: false, seen: false}],
  ['no-lease', {lease: null}],
  ['other-network', {sameNetwork: false}],
]

for (const [code, setting] of FAILURES) {
  test(`${code}: says what to do and leaves no address`, async () => {
    const network = pretendNetwork(setting)
    await assert.rejects(reachBox({host: BOX, ...network}), failsWith(code))
    assert.equal(network.calls.includes('remove'), !setting.addFailure)
  })
}

test('a VPN in the range of the box stops before the question, with its name', async () => {
  const network = pretendNetwork({interfaces: {en0: [ipv4('192.168.1.20')],
    utun3: [ipv4('10.204.236.2', '255.255.255.255')]}})
  await assert.rejects(reachBox({host: BOX, ...network}), (error) =>
    failsWith('other-card')(error) && /`utun3` has the address `10\.204\.236\.2`/.test(error.advice))
  assert.deepEqual(network.calls, [])
})

test('an address that stays on the computer is told on success and on failure', async () => {
  assert.equal((await reachBox({host: BOX, ...pretendNetwork({removes: false})})).isLeftover, true)
  await assert.rejects(reachBox({host: BOX, ...pretendNetwork({removes: false, lease: null})}),
    (error) => /second address is still on this computer/.test(error.advice))
})

test('the terminal shows the reason, asks, and has no backticks', async () => {
  const said = []
  const say = (text) => said.push(text)
  const answers = ['', 'n']
  const ui = {title: say, info: say, warn: say, interactive: () => true,
    ask: async (question) => { say(question); return answers.shift() ?? 'y' }}
  const {ask, tell, ...network} = pretendNetwork()
  assert.equal(await reachFromTerminal({host: BOX, ui, ...network}), HOME)
  assert.ok(said.slice(0, 6).every((line) => line.length <= 74))
  assert.match(said.join('\n'), /password[^]*Continue\? \(Y\/n\)[^]*now at 192\.168\.1\.57/)
  const {ask: _no, tell: _quiet, ...refused} = pretendNetwork()
  await assert.rejects(reachFromTerminal({host: BOX, ui, ...refused}), failsWith('cancelled'))
  const byOption = {...ui, interactive: () => false, confirm: async () => true}
  const {ask: _yes, tell: _none, ...allowed} = pretendNetwork()
  assert.equal(await reachFromTerminal({host: BOX, ui: byOption, ...allowed}), HOME)
  const {ask: _ask, tell: _tell, ...silent} = pretendNetwork({reachable: false})
  await assert.rejects(reachFromTerminal({host: BOX, ui, ...silent}),
    (error) => error.message === `No reply from ${BOX}.`)
  assert.equal(await reachFromTerminal({host: undefined, ui}), undefined)
})

test('Ctrl+C at the question is a No, and later it takes the address away and says so', async () => {
  const atQuestion = {title: () => {}, info: () => {}, interactive: () => true,
    ask: async () => { throw Object.assign(new Error('No answer'), {code: 'no-answer'}) }}
  const {ask: _ask, tell: _tell, ...unasked} = pretendNetwork()
  await assert.rejects(reachFromTerminal({host: BOX, ui: atQuestion, ...unasked}), failsWith('cancelled'))
  assert.deepEqual(unasked.calls, [])
  const ui = {...atQuestion, ask: async () => 'y'}
  const {ask, tell, ...network} = pretendNetwork()
  const listeners = process.listenerCount('SIGINT')
  let isClosed = false
  const giveAddress = ({signal}) => new Promise(() => {
    signal.addEventListener('abort', () => { isClosed = true })
    setTimeout(() => process.emit('SIGINT'), 10)
  })
  await assert.rejects(reachFromTerminal({host: BOX, ui, ...network, giveAddress}),
    (error) => error.code === 'stopped' && !/Stopped|Nothing was changed/.test(`${error.message} ${error.advice}`) &&
      error.message === 'You pressed Ctrl+C. The network change is undone.')
  assert.deepEqual(network.calls.slice(-2), ['remove', 'forget'])
  assert.equal(isClosed, true)
  assert.equal(process.listenerCount('SIGINT'), listeners)
})

test('Ctrl+C says undone only when the address is gone', async () => {
  const stopSoon = () => ({isStopped: () => true, close: () => {},
    stopped: Promise.reject(reachFailure({reason: 'stopped'}))})
  const messageOf = (network) => reachBox({host: BOX, ...network, listenForStop: stopSoon,
    giveAddress: () => new Promise(() => {})}).then(() => null, ({message, advice}) => [message, advice])
  const [stays, advice] = await messageOf(pretendNetwork({removes: false}))
  assert.equal(stays, 'You pressed Ctrl+C.')
  assert.match(advice, /second address is still on this computer/)
  const interfaces = {en0: [ipv4('192.168.1.20'), ipv4(OLD.address)]}
  assert.equal((await messageOf(pretendNetwork({old: OLD, interfaces})))[0], 'You pressed Ctrl+C.')
})

test('a stop cuts the connection to the box', async () => {
  const typed = []
  const stopping = new AbortController()
  const shell = {upload: async () => {}, close: () => typed.push('close'),
    cut: () => typed.push('cut'), run: async () => {
      stopping.abort()
      return {output: ''}
    }}
  await assert.rejects(giveHomeAddress({host: BOX, connect: async () => shell,
    signal: stopping.signal}))
  assert.deepEqual(typed, ['cut', 'close'])
})

test('a box that answers a ping but is in no list is unreached', async () => {
  const near = {cards: async () => [EN0], macsNear: async () => ['0c:56:5c:00:1a:2b']}
  assert.equal(await hasUnreachedBox({boxes: [], ...near}), true)
  assert.equal(await hasUnreachedBox({boxes: [{kind: 'installed', mac: '0C:56:5C:00:1A:2B'}], ...near}), false)
  assert.equal(await hasUnreachedBox({boxes: [{kind: 'service-mode'}], ...near}), false)
  assert.equal(await hasUnreachedBox({boxes: [], ...near, macsNear: async () => []}), false)
})

test('the box keeps its first address and gets no route', () => {
  assert.doesNotMatch(LEASE_SCRIPT, /route|flush|del|ifconfig|resolv/)
  assert.match(LEASE_SCRIPT, /bound\|renew\) ;; \*\) exit 0/)
})

test('the home address comes from the lease line and the session closes', async () => {
  const shellWith = (output) => {
    const shell = {closed: 0, upload: async () => {}, run: async () => ({code: 0, output}),
      close: () => { shell.closed += 1 }}
    return shell
  }
  const good = shellWith('udhcpc: started\nFREETVBOX_LEASE 192.168.1.57/24')
  assert.equal(await giveHomeAddress({host: BOX, connect: async () => good}), HOME)
  const broken = shellWith('sh: udhcpc: not found')
  await assert.rejects(giveHomeAddress({host: BOX, connect: async () => broken}), failsWith('not-moved'))
  const none = shellWith('udhcpc: no lease, failing')
  await assert.rejects(giveHomeAddress({host: BOX, connect: async () => none}), failsWith('no-lease'))
  assert.deepEqual([good.closed, none.closed], [1, 1])
})

test('the box gives its own MAC, with one command that changes nothing', async () => {
  const run = []
  const state = {closed: 0}
  const macFrom = (output) => readBoxMac({host: BOX, connect: async () => ({
    run: async (command) => { run.push(command); return {code: 0, output} },
    close: () => { state.closed += 1 }})})
  assert.equal(await macFrom('0C:56:5C:00:1A:2B\n'), '0c:56:5c:00:1a:2b')
  assert.equal(await macFrom('cat: No such file or directory'), null)
  assert.deepEqual(new Set(run), new Set(['cat /sys/class/net/eth0/address']))
  assert.equal(state.closed, 2)
})

test('only an address in a network that a card had before is a home address', async () => {
  const wrong = ['127.0.0.1', '999.1.1.1', '192.168.1.999', '8.8.8.8', '10.204.236.77', '10.8.0.9',
    '192.168.1.20', '192.168.01.57']
  for (const lease of wrong) {
    const interfaces = {en0: [ipv4('192.168.1.20')], utun4: [ipv4('10.8.0.2')]}
    const network = pretendNetwork({lease, interfaces})
    const probed = []
    const live = () => network.calls.some((call) => call.startsWith('add'))
      ? {en0: [...interfaces.en0, ipv4('10.204.236.91')], utun4: interfaces.utun4} : interfaces
    await assert.rejects(reachBox({host: BOX, ...network, interfaces: live, probe: (args) => {
      probed.push(args.host)
      return network.probe(args)
    }}), failsWith('other-network'), lease)
    assert.ok(!probed.includes(lease), lease)
  }
})

test('a broken connection gets plain words, and the cause stays for a bug report', async () => {
  const moveError = new Error('Timed out after 30 s waiting for "udhcpc -i eth0" to finish.')
  await assert.rejects(reachBox({host: BOX, ...pretendNetwork({moveError})}), (error) => {
    assert.doesNotMatch(`${error.message} ${error.advice}`, /udhcpc|telnet|Timed out/)
    assert.equal(error.cause, moveError)
    return failsWith('too-slow')(error)
  })
})

test('a device that asks for a password gets no saved one', async (context) => {
  const typed = []
  const sockets = []
  const server = net.createServer((socket) => {
    sockets.push(socket)
    socket.on('error', () => {})
    socket.write('box login: ')
    socket.on('data', (data) => {
      typed.push(data.toString())
      socket.write(typed.length === 1 ? 'Password: ' : 'Login incorrect\r\n')
    })
  })
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve))
  context.after(() => {
    sockets.forEach((socket) => socket.destroy())
    server.close()
  })
  const {port} = server.address()
  const connect = net.createConnection
  context.mock.method(net, 'createConnection', (options) => connect({...options, port,
    host: '127.0.0.1'}))
  const {giveAddress, ...network} = pretendNetwork()
  await assert.rejects(reachBox({host: BOX, ...network}), failsWith('asks-password'))
  assert.deepEqual(typed, ['root\r\n'])
})

test('the terminal tells of an address from last time', async () => {
  const said = []
  const ui = {info: (text) => said.push(text)}
  const {ask, tell, ...network} = pretendNetwork({answersDirectly: true})
  await reachFromTerminal({host: BOX, ui, ...network, note: {...network.note, leftover: async () => '10.1.2.3'}})
  assert.match(said[0], /^There's a spare address .* 10\.1\.2\.3 is left over .* Your usual address is unchanged/)
})

const OLD = {card: 'en0', address: '10.204.236.33'}

test('an address from last time beside the box is used, told, and is no home network', async () => {
  const interfaces = {en0: [ipv4('192.168.1.20'), ipv4(OLD.address)]}
  const told = []
  const network = pretendNetwork({interfaces, old: OLD, answersDirectly: true})
  const giveAddress = async () => HOME
  const reached = await reachBox({host: BOX, ...network, giveAddress, tell: (line) => told.push(line)})
  assert.equal(reached.host, HOME)
  assert.match(told[0], /still has the second address from last time/)
  assert.deepEqual(network.calls, [])
  const probed = []
  await assert.rejects(reachBox({host: BOX, ...network, giveAddress: async () => '10.204.236.5',
    probe: (args) => {
      probed.push(args.host)
      return network.probe(args)
    }}), failsWith('other-network'))
  assert.ok(!probed.includes('10.204.236.5'))
})

test('an address that another installer holds now is not used', async () => {
  const network = pretendNetwork({old: {...OLD, isBusy: true}, answersDirectly: true})
  await assert.rejects(reachBox({host: BOX, ...network}), failsWith('busy'))
  assert.deepEqual(network.calls, [])
})

test('an old address in another network goes to the next admin step', async () => {
  const far = {card: 'en0', address: '10.7.7.7'}
  const network = pretendNetwork({old: far})
  const given = []
  await reachBox({host: BOX, ...network, addAddress: (args) => {
    given.push(args.old)
    return network.addAddress(args)
  }})
  assert.deepEqual(given, [far])
  assert.deepEqual(network.calls.slice(-2), ['forget', 'keep 10.7.7.7'])
})

test('the question stays calm, and only a real leftover names a restart', () => {
  for (const platform of ['darwin', 'win32', 'linux']) {
    const {title, detail} = secondAddressQuestion(platform)
    assert.doesNotMatch(`${title} ${detail}`, /wrong|fail|error|problem|restart/i)
  }
  assert.match(addressFromLastTime({address: BOX, platform: 'win32'}).advice,
    /choose Restart in Windows, not Shut down/)
  assert.doesNotMatch(addressFromLastTime({address: BOX, platform: 'darwin'}).advice, /Windows/)
})

test('only a Mac gets the Local Network step when the box is not seen', () => {
  const adviceOn = (reason, platform) => reachFailure({reason, platform}).advice
  for (const reason of ['not-here', 'hidden-not-here']) {
    assert.match(adviceOn(reason, 'darwin'), /Local Network, turn on Freetvbox Installer/)
    assert.doesNotMatch(adviceOn(reason, 'win32'), /Local Network|undefined/)
    assert.doesNotMatch(adviceOn(reason, 'linux'), /Local Network|undefined/)
  }
})

test('the words also work in the app window, which has no process', () => {
  const {process: own} = globalThis
  try {
    globalThis.process = undefined
    for (const reason of ['not-here', 'hidden-not-here']) assert.ok(reachFailure({reason}).advice)
  } finally {
    globalThis.process = own
  }
})

const FIXED = '10.0.0.77'
const EN7 = {id: 'en7', name: 'en7', isMain: false}
const unplugged = (address, isUp = false, netmask = '255.255.255.0') =>
  [{name: 'en7', address, netmask, isUp}]
const fixedNetwork = (setting) => {
  const network = pretendNetwork(setting)
  const isAdded = () => network.calls.some((call) => call.startsWith('add'))
  return {...network, probe: async ({host}) => host === HOME || (host === FIXED && isAdded())
    ? {host, kind: 'service-mode'} : null}
}

test('an address left on an unplugged card that is down does not stop the connection', async () => {
  for (const netmask of ['255.255.255.0', '255.255.255.252', '255.0.0.0']) {
    const network = fixedNetwork({listed: unplugged('10.0.0.5', false, netmask)})
    assert.equal((await reachBox({host: FIXED, ...network})).host, HOME)
    assert.deepEqual(network.calls.slice(0, 3), ['ask', 'note 10.0.0.93', 'add en0 10.0.0.93'])
  }
})

test('the second address is never one that an unplugged card still has', async () => {
  const network = fixedNetwork({listed: unplugged('10.0.0.92')})
  await reachBox({host: FIXED, ...network})
  assert.equal(network.calls[2], 'add en0 10.0.0.93')
})

test('an unplugged card that still has its route is named before the question', async () => {
  const network = fixedNetwork({listed: unplugged('10.0.0.5', true)})
  await assert.rejects(reachBox({host: FIXED, ...network}), (error) => failsWith('other-card')(error) &&
    /`en7` isn't connected, but it still has the address `10\.0\.0\.5`/.test(error.advice))
  assert.deepEqual(network.calls, [])
})

test('an address on the card of the box is used, and one on another connected card is named', async () => {
  const withBoth = {cards: async () => [EN0, EN7]}
  const seenBy = (name) => async (card) => card.name === name ? ['0c:56:5c:00:1a:2b'] : []
  const interfaces = {en0: [ipv4('192.168.1.20')], en7: [ipv4('10.0.0.5')]}
  const direct = fixedNetwork({interfaces})
  const found = {host: FIXED, kind: 'service-mode'}
  assert.deepEqual(await reachBox({host: FIXED, ...direct, ...withBoth, macsNear: seenBy('en7'),
    probe: async () => found}), {host: FIXED, found})
  assert.deepEqual(direct.calls, [])
  const other = fixedNetwork({interfaces})
  await assert.rejects(reachBox({host: FIXED, ...other, ...withBoth, macsNear: seenBy('en0')}),
    (error) => failsWith('other-card')(error) && /Pull out its cable/.test(error.advice) &&
      !/Restart|ip addr del|Automatic|DHCP/.test(error.advice))
  assert.deepEqual(other.calls, [])
  const wide = fixedNetwork({interfaces: {...interfaces, en7: [ipv4('10.0.0.5', '255.0.0.0')]}})
  assert.equal((await reachBox({host: FIXED, ...wide, ...withBoth, macsNear: seenBy('en0')})).host, HOME)
})

test('a home network in 10.0.0.x from the router is never called a leftover', async () => {
  const network = fixedNetwork({interfaces: {en0: [ipv4('10.0.0.5')]}})
  assert.deepEqual(await reachBox({host: FIXED, ...network}), {host: FIXED, found: null})
  assert.deepEqual(network.calls, [])
})

test('the address of the box on this computer is named, on each kind of card', async () => {
  for (const setting of [{listed: unplugged(FIXED)}, {listed: unplugged(FIXED, true)},
    {interfaces: {en0: [ipv4('192.168.1.20'), ipv4(FIXED)]}}]) {
    const network = fixedNetwork(setting)
    await assert.rejects(reachBox({host: FIXED, ...network}), (error) =>
      failsWith('own-address')(error) && /already has the address `10\.0\.0\.77`/.test(error.message))
    assert.deepEqual(network.calls, [])
  }
})

test('a list of addresses that cannot be read does not stop the connection', async () => {
  const network = pretendNetwork()
  assert.equal((await reachBox({host: BOX, ...network, listAddresses: async () => {
    throw new Error('no list')
  }})).host, HOME)
})

test('only another installer is called another installer', () => {
  const entry = {name: 'Ethernet', address: '10.0.0.5', netmask: '255.255.255.0'}
  const others = ['own-address', 'other-card', 'address-taken'].flatMap((reason) =>
    ['win32', 'darwin', 'linux'].flatMap((platform) => [true, false].map((isConnected) =>
      reachFailure({reason, ...entry, platform, isConnected, isHidden: !isConnected}))))
  for (const {message, advice} of others) {
    assert.doesNotMatch(`${message} ${advice}`, /Another installer|undefined/)
  }
  const removal = (platform) => reachFailure({reason: 'own-address', ...entry, platform}).advice
  assert.match(removal('win32'), /choose Restart in Windows, not Shut down.*open `Ethernet`.*Automatic \(DHCP\)/)
  assert.match(removal('darwin'), /restart this Mac.*Details › TCP\/IP/)
  assert.match(removal('linux'), /`sudo ip addr del 10\.0\.0\.5\/24 dev Ethernet`/)
})

test('the log has no address and no name of a card when one is in the way', async (context) => {
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'reach-log-'))
  context.after(() => fs.rmSync(folder, {recursive: true, force: true}))
  for (const [listed, reason] of [[[{...unplugged('10.0.0.5', true)[0], name: 'Sam cable'}], 'other-card'],
    [[{...unplugged(FIXED)[0], name: 'Sam cable'}], 'own-address']]) {
    const runLog = createRunLog({folder, version: '1.0.0'})
    runLog.start('install')
    await assert.rejects(runLog.run({name: 'connect', work: () => reachBox({host: FIXED,
      ...fixedNetwork({listed}), cardKinds: async () => ['Wi-Fi'], trace: runLog.write})}), {code: reason})
    const text = runLog.copyText()
    assert.match(text, /own addresses in 10\.x: 1, on cards that are not connected: 1\./)
    assert.match(text, new RegExp(`ended after .*: ${reason}: `))
    assert.doesNotMatch(text, /Sam cable|10\.0\.0\./)
  }
})
