import {after, afterEach, before, beforeEach, test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import {spawn, spawnSync} from 'node:child_process'
import {neighboursIn} from '../../src/reach-network.js'

const {BOX_ADDRESS} = process.env
const HOME = '192.168.1.57'
const MAC = '0c:56:5c:00:1a:2b'
const SECOND_MAC = '0c:56:5c:00:3c:4d'
const once = [process.execPath, '/installer/test/containers/find-once.mjs']

const run = (...command) => spawnSync(command[0], command.slice(1), {encoding: 'utf8'})
const inSpace = (space, ...command) => run('ip', 'netns', 'exec', space, ...command)
const ip = (space, ...words) => inSpace(space, 'ip', ...words)
const addressesOf = (space) => ip(space, '-4', 'addr', 'show', 'eth0').stdout
const hasSecond = () => addressesOf('computer').includes('inet 10.0.0.88/8')
const arpOfComputer = () => inSpace('computer', 'cat', '/proc/net/arp').stdout
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))

const within = async ({seconds, check}) => {
  const started = Date.now()
  while (!check()) {
    if (Date.now() - started > seconds * 1000) return null
    await sleep(100)
  }
  return (Date.now() - started) / 1000
}

const running = new Set()
const start = (space, ...command) => {
  const child = spawn('ip', ['netns', 'exec', space, ...command], {stdio: 'ignore'})
  running.add(child)
  return child
}

const callFactory = (space) => start(space, '/box/bin/busybox', 'sh', '-c',
  'while :; do /box/bin/busybox ping -c 3 -W 1 10.0.0.88 >/dev/null 2>&1; done')

const answerPortmap = async (space) => {
  start(space, process.execPath, '/installer/test/containers/portmap.mjs')
  await sleep(700)
}

const startRouter = (file = '/run/udhcpd.conf') => {
  fs.writeFileSync('/var/lib/misc/udhcpd.leases', '')
  return start('router', '/box/bin/busybox', 'udhcpd', '-f', file)
}

const setAddress = (space, address) => {
  ip(space, '-4', 'addr', 'flush', 'dev', 'eth0')
  if (address) ip(space, 'addr', 'add', address, 'dev', 'eth0')
}

const plugIn = (space, address) => {
  ip(space, 'link', 'set', 'eth0', 'up')
  setAddress(space, address)
}

const startFind = ({env = {}} = {}) => {
  const child = spawn('ip', ['netns', 'exec', 'computer', ...once], {env: {...process.env, ...env}})
  let output = ''
  child.stdout.on('data', (data) => { output += data })
  child.stderr.on('data', (data) => { output += data })
  const ended = new Promise((resolve) => child.on('exit', () => resolve(output)))
  return {child, ended, output: () => output}
}

const resultIn = (output) => {
  try {
    return JSON.parse(output.trim().split('\n').at(-1))
  } catch {
    throw new Error(output)
  }
}

const find = async (options) => resultIn(await startFind(options).ended)

const setComputer = (...addresses) => {
  setAddress('computer')
  addresses.forEach((address) => ip('computer', 'addr', 'add', address, 'dev', 'eth0'))
  ip('computer', 'route', 'add', 'default', 'via', '192.168.1.1')
}

const one = {boxes: [{host: HOME, mac: MAC, kind: 'service-mode'}], isLeftover: false}

before(() => ip('box2', 'link', 'set', 'eth0', 'down'))
after(() => setAddress('box', `${BOX_ADDRESS}/8`))

beforeEach(async () => {
  setAddress('box', `${BOX_ADDRESS}/8`)
  setComputer('192.168.1.20/24')
  ip('computer', 'neigh', 'flush', 'all')
  ip('box', 'neigh', 'flush', 'all')
  await sleep(500)
})

afterEach(async () => {
  running.forEach((child) => child.kill())
  running.clear()
  run('pkill', '-f', '10.0.0.88')
  run('nft', 'flush', 'ruleset')
  inSpace('computer', 'nft', 'flush', 'ruleset')
  ip('router', 'addr', 'del', '10.0.0.88/8', 'dev', 'eth0')
  ip('router', 'addr', 'del', '10.0.0.88/24', 'dev', 'eth0')
  setAddress('box2')
  ip('box2', 'link', 'set', 'eth0', 'down')
  assert.equal(hasSecond(), false)
})

test('the table shows the box only while the computer has the address that the box calls', async () => {
  callFactory('box')
  await sleep(3000)
  assert.deepEqual(neighboursIn(arpOfComputer()).filter(({mac}) => mac === MAC), [])
  ip('computer', 'addr', 'add', '10.0.0.88/8', 'dev', 'eth0')
  const seconds = await within({seconds: 10,
    check: () => neighboursIn(arpOfComputer()).some(({mac}) => mac === MAC)})
  console.log(`seen after ${seconds} s\n${arpOfComputer()}`)
  ip('computer', 'addr', 'del', '10.0.0.88/8', 'dev', 'eth0')
  assert.notEqual(seconds, null)
})

test('a black screen: the box is found with no address typed, and the computer is as before', async () => {
  startRouter()
  callFactory('box')
  const before = [addressesOf('computer'), ip('computer', 'route').stdout]
  assert.deepEqual(await find(), one)
  assert.deepEqual([addressesOf('computer'), ip('computer', 'route').stdout], before)
  assert.match(addressesOf('box'), /10\.204\.236\.90\/8/)
})

test('the command finds the box and names the next command', async () => {
  startRouter()
  callFactory('box')
  const {stdout, status} = inSpace('computer', process.execPath, '/installer/bin/freetvbox.js',
    'find', '--yes')
  assert.equal(status, 0, stdout)
  assert.match(stdout, /Is the TV black/)
  assert.match(stdout, /run "freetvbox install 192\.168\.1\.57"/)
})

test('with no permission to ask for, the command changes nothing and shows the steps', () => {
  const {stdout} = inSpace('computer', process.execPath, '/installer/bin/freetvbox.js', 'find')
  assert.match(stdout, /Put the box in Service Mode/)
  assert.equal(hasSecond(), false)
})

test('a box with the fixed address 10.0.0.77 that calls nobody is the last try', async () => {
  startRouter()
  setAddress('box', '10.0.0.77/8')
  assert.deepEqual(await find({env: {LISTEN_MS: '2000'}}), one)
})

test('home networks in 10.x keep working beside the second address', async () => {
  ip('router', 'addr', 'add', '10.0.0.138/24', 'dev', 'eth0')
  fs.writeFileSync('/run/udhcpd-ten.conf', fs.readFileSync('/run/udhcpd.conf', 'utf8')
    .replaceAll('192.168.1.57', '10.0.0.57').replace('router 192.168.1.1', 'router 10.0.0.138'))
  startRouter('/run/udhcpd-ten.conf')
  setComputer('10.0.0.5/24')
  callFactory('box')
  const pinging = startFind()
  const lost = []
  let isDone = false
  pinging.ended.then(() => { isDone = true })
  while (!isDone) {
    if (inSpace('computer', 'ping', '-c', '1', '-W', '1', '10.0.0.138').status !== 0) lost.push('x')
    await sleep(100)
  }
  ip('router', 'addr', 'del', '10.0.0.138/24', 'dev', 'eth0')
  assert.deepEqual(resultIn(await pinging.ended),
    {boxes: [{host: '10.0.0.57', mac: MAC, kind: 'service-mode'}], isLeftover: false})
  assert.deepEqual(lost, [])
})

test('10.0.0.88 in use at home: stops before the question', async () => {
  ip('router', 'addr', 'add', '10.0.0.88/24', 'dev', 'eth0')
  setComputer('10.0.0.5/24')
  const output = await startFind().ended
  assert.deepEqual(resultIn(output), {failure: 'address-in-use'})
  assert.doesNotMatch(output, /ASKED/)
})

test('10.0.0.88 on a device that this computer cannot see: the box is still found', async () => {
  startRouter()
  ip('router', 'addr', 'add', '10.0.0.88/8', 'dev', 'eth0')
  callFactory('box')
  assert.deepEqual(await find(), one)
})

test('a home network that covers all of 10.x: stops before the question', async () => {
  setComputer('10.0.0.5/8')
  const output = await startFind().ended
  assert.deepEqual(resultIn(output), {failure: 'wide-network'})
  assert.doesNotMatch(output, /ASKED/)
})

test('a VPN with all of 10.x: stops before the question', async () => {
  ip('computer', 'link', 'add', 'tun0', 'type', 'dummy')
  ip('computer', 'link', 'set', 'tun0', 'up')
  ip('computer', 'addr', 'add', '10.8.0.2/32', 'dev', 'tun0')
  ip('computer', 'route', 'add', '10.0.0.0/8', 'dev', 'tun0')
  try {
    const output = await startFind().ended
    assert.deepEqual(resultIn(output), {failure: 'vpn'})
    assert.doesNotMatch(output, /ASKED/)
  } finally {
    ip('computer', 'link', 'del', 'tun0')
  }
})

test('a VPN with every other address does not get in the way', async () => {
  startRouter()
  callFactory('box')
  ip('computer', 'link', 'add', 'tun0', 'type', 'dummy')
  ip('computer', 'link', 'set', 'tun0', 'up')
  ip('computer', 'addr', 'add', '100.64.0.2/32', 'dev', 'tun0')
  ip('computer', 'route', 'add', '0.0.0.0/1', 'dev', 'tun0')
  ip('computer', 'route', 'add', '128.0.0.0/1', 'dev', 'tun0')
  try {
    assert.deepEqual(await find(), one)
  } finally {
    ip('computer', 'link', 'del', 'tun0')
  }
})

test('a computer that has 10.0.0.88 already is not asked, and keeps it', async () => {
  startRouter()
  callFactory('box')
  ip('computer', 'addr', 'add', '10.0.0.88/8', 'dev', 'eth0')
  try {
    const output = await startFind().ended
    assert.deepEqual(resultIn(output), one)
    assert.doesNotMatch(output, /ASKED/)
    assert.equal(hasSecond(), true)
  } finally {
    ip('computer', 'addr', 'del', '10.0.0.88/8', 'dev', 'eth0')
  }
})

const dropPortmapReplies = () => {
  const nft = (...words) => assert.equal(inSpace('computer', 'nft', ...words).status, 0)
  nft('add', 'table', 'ip', 'wall')
  nft('add', 'chain', 'ip', 'wall', 'input', '{ type filter hook input priority 0 ; }')
  nft('add', 'rule', 'ip', 'wall', 'input', 'udp', 'sport', '111', 'counter', 'drop')
}

const droppedReplies = () => Number(/packets (\d+)/
  .exec(inSpace('computer', 'nft', 'list', 'ruleset').stdout)[1])

test('silent: a box that calls nobody, with portmap open, is found', async () => {
  startRouter()
  await answerPortmap('box')
  assert.deepEqual(await find({env: {LISTEN_MS: '10000'}}), one)
})

test('no neighbour table: the box is found through its portmap reply', async () => {
  startRouter()
  await answerPortmap('box')
  assert.deepEqual(await find({env: {LISTEN_MS: '10000', NO_TABLE: '1'}}), one)
})

test('no neighbour table: two boxes each keep their own MAC', async () => {
  startRouter('/run/udhcpd-two.conf')
  plugIn('box2', '10.7.8.9/8')
  await sleep(2500)
  await answerPortmap('box')
  await answerPortmap('box2')
  const {boxes} = await find({env: {LISTEN_MS: '10000', NO_TABLE: '1'}})
  assert.deepEqual(boxes.map(({mac}) => mac).sort(), [MAC, SECOND_MAC])
  assert.equal(new Set(boxes.map(({host}) => host)).size, 2)
})

test('no neighbour table: a box at 10.0.0.77 that sends nothing is the last try', async () => {
  startRouter()
  setAddress('box', '10.0.0.77/8')
  assert.deepEqual(await find({env: {LISTEN_MS: '2000', NO_TABLE: '1'}}), one)
})

test('silent: a firewall that drops each reply leaves the neighbour table as the way', async () => {
  startRouter()
  await answerPortmap('box')
  dropPortmapReplies()
  assert.deepEqual(await find({env: {LISTEN_MS: '10000'}}), one)
  assert.ok(droppedReplies() > 0)
})

test('silent: a computer that has 10.0.0.88 already finds the box and keeps the address', async () => {
  startRouter()
  await answerPortmap('box')
  ip('computer', 'addr', 'add', '10.0.0.88/8', 'dev', 'eth0')
  try {
    const output = await startFind({env: {LISTEN_MS: '10000'}}).ended
    assert.deepEqual(resultIn(output), one)
    assert.doesNotMatch(output, /ASKED/)
    assert.equal(hasSecond(), true)
  } finally {
    ip('computer', 'addr', 'del', '10.0.0.88/8', 'dev', 'eth0')
  }
})

test('silent: a box at 10.0.0.77 with a small mask answers before the last try', async () => {
  startRouter()
  setAddress('box', '10.0.0.77/24')
  await answerPortmap('box')
  const started = Date.now()
  assert.deepEqual(await find({env: {LISTEN_MS: '30000'}}), one)
  assert.ok(Date.now() - started < 25000)
})

test('silent: another maker that answers portmap is not taken for a box', async () => {
  startRouter()
  ip('router', 'addr', 'add', '10.5.5.5/8', 'dev', 'eth0')
  try {
    await answerPortmap('router')
    assert.deepEqual(await find({env: {LISTEN_MS: '3000'}}), {failure: 'hidden-no-reply'})
  } finally {
    ip('router', 'addr', 'del', '10.5.5.5/8', 'dev', 'eth0')
  }
})

test('two boxes: both get a home address and keep their MAC', async () => {
  startRouter('/run/udhcpd-two.conf')
  plugIn('box2', '10.7.8.9/8')
  await sleep(2500)
  callFactory('box')
  callFactory('box2')
  const {boxes, isLeftover} = await find()
  assert.deepEqual(boxes.map(({mac}) => mac).sort(), [MAC, SECOND_MAC])
  assert.equal(new Set(boxes.map(({host}) => host)).size, 2)
  assert.ok(boxes.every(({host}) => host.startsWith('192.168.1.')))
  assert.equal(isLeftover, false)
})

test('a box that restarts during the search is found at its new address', async () => {
  startRouter()
  setAddress('box', '10.99.1.2/8')
  callFactory('box')
  run('nft', 'add', 'table', 'bridge', 'stuck')
  run('nft', 'add', 'chain', 'bridge', 'stuck', 'forward', '{ type filter hook forward priority 0 ; }')
  assert.equal(run('nft', 'add', 'rule', 'bridge', 'stuck', 'forward', 'ip', 'daddr', '10.99.1.2',
    'drop').status, 0)
  const finding = startFind()
  assert.notEqual(await within({seconds: 15, check: () => /10\.99\.1\.2/.test(arpOfComputer())}), null)
  setAddress('box')
  await sleep(2000)
  setAddress('box', '10.33.4.5/8')
  assert.deepEqual(resultIn(await finding.ended), one)
})

test('a box that is on but not in Service Mode: says what to do and changes nothing', async () => {
  setAddress('box')
  assert.deepEqual(await find({env: {LISTEN_MS: '2000'}}), {failure: 'hidden-no-reply'})
})

test('no box: says so', async () => {
  ip('box', 'link', 'set', 'eth0', 'down')
  try {
    assert.deepEqual(await find({env: {LISTEN_MS: '2000'}}), {failure: 'hidden-not-here'})
  } finally {
    plugIn('box', `${BOX_ADDRESS}/8`)
    await sleep(2500)
  }
})

test('no address from the router: says so', async () => {
  callFactory('box')
  assert.deepEqual(await find(), {failure: 'no-lease'})
})

test('a killed or stopped installer leaves no address', async () => {
  setAddress('box')
  for (const signal of ['SIGKILL', 'SIGINT', 'SIGHUP']) {
    const {child} = startFind()
    assert.notEqual(await within({seconds: 15, check: hasSecond}), null)
    child.kill(signal)
    const seconds = await within({seconds: 130, check: () => !hasSecond()})
    assert.ok(seconds !== null && seconds < 5, `${signal}: ${seconds} s`)
  }
})

test('an account with no admin rights: says so and changes nothing', () => {
  const {stdout, status} = inSpace('computer', 'setpriv', '--reuid', 'nobody', '--regid', 'nogroup',
    '--clear-groups', 'env', 'HOME=/tmp', process.execPath, '/installer/bin/freetvbox.js', 'find', '--yes')
  assert.equal(status, 1)
  assert.match(stdout, /The network change wasn't allowed\./)
  assert.equal(hasSecond(), false)
})
