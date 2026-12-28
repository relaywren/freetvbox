import {afterEach, beforeEach, test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import {spawn, spawnSync} from 'node:child_process'
import {unixHelper} from '../../src/reach-helper.js'

const {BOX_ADDRESS, SECOND_ADDRESS} = process.env
const HOME = '192.168.1.57'
const once = process.env.REACH_PROGRAM ? [process.env.REACH_PROGRAM]
  : [process.execPath, '/installer/test/containers/reach-once.mjs']

const run = (...command) => spawnSync(command[0], command.slice(1), {encoding: 'utf8'})
const inSpace = (space, ...command) => run('ip', 'netns', 'exec', space, ...command)
const addressesOf = (space) => inSpace(space, 'ip', '-4', 'addr', 'show', 'eth0').stdout
const hasSecond = () => /inet 10\.204\.236\./.test(addressesOf('computer'))
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))

const within = async ({seconds, check}) => {
  const started = Date.now()
  while (!check()) {
    if (Date.now() - started > seconds * 1000) return null
    await sleep(100)
  }
  return (Date.now() - started) / 1000
}

const router = {process: null}
const startRouter = () => {
  fs.writeFileSync('/var/lib/misc/udhcpd.leases', '')
  router.process = spawn('ip', ['netns', 'exec', 'router', '/box/bin/busybox', 'udhcpd', '-f',
    '/run/udhcpd.conf'], {stdio: 'ignore'})
}

const startReach = ({env = {}, host = BOX_ADDRESS} = {}) => {
  const child = spawn('ip', ['netns', 'exec', 'computer', ...once, host],
    {env: {...process.env, ...env}})
  let output = ''
  child.stdout.on('data', (data) => { output += data })
  child.stderr.on('data', (data) => { output += data })
  const ended = new Promise((resolve) => child.on('exit', () => resolve(output)))
  return {child, ended}
}

const reach = async (options) => {
  const output = await startReach(options).ended
  try {
    return JSON.parse(output.trim().split('\n').at(-1))
  } catch {
    throw new Error(output)
  }
}

const canOpenTelnet = (host) => inSpace('computer', process.execPath, '-e',
  `require('net').connect(23, '${host}').on('connect', () => process.exit(0))
    .on('error', () => process.exit(1)); setTimeout(() => process.exit(1), 2000)`).status === 0

const pidsOf = (pattern) => run('pgrep', '-f', pattern).stdout.trim().split('\n').filter(Boolean)
  .map(Number).filter((pid) => pid !== process.pid)

beforeEach(async () => {
  startRouter()
  await sleep(300)
})

afterEach(async () => {
  router.process.kill()
  run('nft', 'flush', 'ruleset')
  for (const space of ['box', 'computer']) {
    for (const address of [`${HOME}/24`, `${SECOND_ADDRESS}/24`]) {
      inSpace(space, 'ip', 'addr', 'del', address, 'dev', 'eth0')
    }
  }
})

test('without the second address, the computer cannot reach the box', () => {
  assert.equal(canOpenTelnet(BOX_ADDRESS), false)
})

test('the installer before this change stops here', {skip: !fs.existsSync('/baseline')}, () => {
  const {stdout, status} = inSpace('computer', process.execPath, '/baseline/bin/freetvbox.js',
    'fingerprint', BOX_ADDRESS)
  assert.equal(status, 1)
  assert.match(stdout, /Could not open telnet to 10\.204\.236\.90/)
})

test('the box gets a home address and the computer keeps only its own', async () => {
  const before = addressesOf('computer')
  assert.deepEqual(await reach({env: {FIRST_TRY: '1'}}), {host: HOME, kind: 'service-mode', isLeftover: false})
  assert.equal(addressesOf('computer'), before)
  assert.match(addressesOf('box'), /10\.204\.236\.90\/8/)
  assert.equal(inSpace('box', 'ip', 'route', 'show', 'default').stdout, '')
  assert.equal(canOpenTelnet(HOME), true)
  assert.equal(fs.existsSync('/box/tmp/freetvbox-lease.sh'), false)
  assert.deepEqual(await reach(), {host: HOME, kind: 'service-mode', isLeftover: false})
})

test('the command does the same and goes on with the box', async () => {
  const {stdout} = inSpace('computer', process.execPath, '/installer/bin/freetvbox.js',
    'fingerprint', BOX_ADDRESS, '--yes')
  assert.match(stdout, /The box is now at 192\.168\.1\.57 on your home network\./)
  assert.match(stdout, /✓ Connect to the box at 192\.168\.1\.57/)
  assert.equal(hasSecond(), false)
})

test('a VPN route to all of 10.x does not get in the way', async () => {
  inSpace('computer', 'ip', 'link', 'add', 'tun0', 'type', 'dummy')
  inSpace('computer', 'ip', 'link', 'set', 'tun0', 'up')
  inSpace('computer', 'ip', 'addr', 'add', '10.8.0.2/32', 'dev', 'tun0')
  inSpace('computer', 'ip', 'route', 'add', '10.0.0.0/8', 'dev', 'tun0')
  try {
    assert.equal((await reach()).host, HOME)
  } finally {
    inSpace('computer', 'ip', 'link', 'del', 'tun0')
  }
})

const withOldCard = async ({address, isUp}, work) => {
  inSpace('computer', 'ip', 'link', 'add', 'old0', 'type', 'veth', 'peer', 'name', 'old0-peer')
  inSpace('computer', 'ip', 'addr', 'add', address, 'dev', 'old0')
  if (isUp) inSpace('computer', 'ip', 'link', 'set', 'old0', 'up')
  try {
    return await work()
  } finally {
    inSpace('computer', 'ip', 'link', 'del', 'old0')
  }
}

test('an address in the range of the box on a card that is down does not stop anything', async () => {
  const kept = await withOldCard({address: '10.204.236.5/24'}, async () => {
    assert.equal((await reach()).host, HOME)
    return inSpace('computer', 'ip', '-4', 'addr', 'show', 'dev', 'old0').stdout
  })
  assert.match(kept, /inet 10\.204\.236\.5\/24/)
  assert.equal(hasSecond(), false)
})

test('an unplugged card that keeps its route is named, and nothing is added', async () => {
  await withOldCard({address: '10.204.236.5/24', isUp: true}, async () => {
    assert.match(inSpace('computer', 'ip', 'link', 'show', 'old0').stdout, /NO-CARRIER/)
    assert.deepEqual(await reach(), {failure: 'other-card'})
    assert.equal(hasSecond(), false)
  })
})

test('an unplugged card with the mask of all 10.x does not stop the connection', async () => {
  await withOldCard({address: '10.204.236.5/8', isUp: true}, async () => {
    assert.equal((await reach()).host, HOME)
  })
})

test('a killed installer leaves no address', async () => {
  router.process.kill()
  const {child} = startReach()
  assert.notEqual(await within({seconds: 15, check: hasSecond}), null)
  child.kill('SIGKILL')
  const seconds = await within({seconds: 130, check: () => !hasSecond()})
  assert.ok(seconds !== null && seconds < 5, `${seconds} s`)
})

test('Ctrl+C and a closed terminal leave no address', async () => {
  router.process.kill()
  for (const signal of ['SIGINT', 'SIGHUP']) {
    const {child} = startReach()
    assert.notEqual(await within({seconds: 15, check: hasSecond}), null)
    child.kill(signal)
    const seconds = await within({seconds: 130, check: () => !hasSecond()})
    assert.ok(seconds !== null && seconds < 5, `${signal}: ${seconds} s`)
  }
})

const addWithHelper = (seconds) => {
  const watched = spawn('/bin/cat', [], {stdio: ['pipe', 'ignore', 'ignore']})
  const {status} = inSpace('computer', '/bin/sh', '-c', unixHelper('linux'), 'freetvbox-address',
    'eth0', SECOND_ADDRESS, String(watched.pid), String(seconds), '', '')
  assert.equal(status, 0)
  assert.equal(hasSecond(), true)
  return watched
}

test('a killed helper: the kernel removes the address', async () => {
  const watched = addWithHelper(5)
  const helpers = pidsOf('freetvbox-address')
  assert.ok(helpers.length > 0)
  helpers.forEach((pid) => process.kill(pid, 'SIGKILL'))
  const seconds = await within({seconds: 40, check: () => !hasSecond()})
  assert.ok(seconds !== null, 'the address stayed')
  watched.kill()
})

test('a frozen installer: the helper removes the address at the limit', async () => {
  const watched = addWithHelper(3)
  watched.kill('SIGSTOP')
  assert.notEqual(await within({seconds: 6, check: () => !hasSecond()}), null)
  watched.kill('SIGKILL')
})

test('no address from the router: says so and leaves nothing', async () => {
  router.process.kill()
  assert.deepEqual(await reach(), {failure: 'no-lease'})
  assert.equal(hasSecond(), false)
})

test('a killed installer and helper: the next start tells of the address until it is gone', async () => {
  router.process.kill()
  const {child, ended} = startReach()
  assert.notEqual(await within({seconds: 15, check: hasSecond}), null)
  pidsOf('freetvbox-address').forEach((pid) => process.kill(pid, 'SIGKILL'))
  child.kill('SIGKILL')
  await ended
  const nextStart = () => inSpace('computer', process.execPath, '--input-type=module', '-e',
    `const {createNote} = await import('/installer/src/reach-note.js')
    console.log(await createNote({helperWaitMs: 500}).leftover())`).stdout.trim()
  assert.equal(nextStart(), SECOND_ADDRESS)
  inSpace('computer', 'ip', 'addr', 'del', `${SECOND_ADDRESS}/24`, 'dev', 'eth0')
  assert.equal(nextStart(), 'null')
  assert.equal(fs.existsSync('/root/.config/freetvbox/second-address.json'), false)
})

const guestNetwork = () => {
  run('nft', 'add', 'table', 'bridge', 'guest')
  run('nft', 'add', 'chain', 'bridge', 'guest', 'forward',
    '{ type filter hook forward priority 0 ; }')
  assert.equal(run('nft', 'add', 'rule', 'bridge', 'guest', 'forward', 'iifname', 'computer-port',
    'oifname', 'box-port', 'drop').status, 0)
}

test('a guest network: says that the box is not here', async () => {
  guestNetwork()
  assert.deepEqual(await reach({env: {ANSWER_MS: '1000'}}), {failure: 'not-here'})
  assert.equal(hasSecond(), false)
})

test('a wrong address: says to check it, because the box is on this network', async () => {
  assert.deepEqual(await reach({host: '10.99.1.2', env: {ANSWER_MS: '1000'}}), {failure: 'no-reply'})
  assert.doesNotMatch(addressesOf('computer'), /10\.99/)
})

const inTerminal = async ({command, type}) => {
  const terminal = spawn('script', ['-qec', `ip netns exec computer setpriv --reuid person ` +
    `--regid person --init-groups env HOME=/home/person ${command}`, '/dev/null'],
  {detached: true, timeout: 60000})
  const waiting = [...type]
  let output = ''
  let seen = 0
  terminal.stdout.on('data', (data) => {
    output += data
    const [pattern, answer] = waiting[0] ?? []
    if (!pattern?.test(output.slice(seen))) return
    waiting.shift()
    seen = output.length
    setTimeout(() => terminal.stdin.write(answer), 200)
  })
  await new Promise((resolve) => terminal.on('exit', resolve))
  return output
}

const PASSWORD = /Your password, to add the address: $/
const QUESTION = /Continue\? \(Y\/n\) /
const command = `sh -c "/installer/bin/freetvbox.js fingerprint ${BOX_ADDRESS}; echo CODE \\$?"`

test('sudo with a password in a real terminal', async () => {
  const output = await inTerminal({type: [[PASSWORD, 'fetch\n']],
    command: `sh -c "${once.join(' ')} ${BOX_ADDRESS}; sudo -n true && echo STILL-ADMIN"`})
  assert.match(output, new RegExp(`"host":"${HOME}"`))
  assert.doesNotMatch(output, /[^\r]\n/)
  assert.match(output, /a password is required/)
  assert.doesNotMatch(output, /STILL-ADMIN/)
  assert.equal(hasSecond(), false)
})

test('curl | sh: the question and sudo read from the terminal, not from the pipe', async () => {
  const script = fs.readFileSync('/install.sh', 'utf8')
  const terminalDevice = /^terminal_device\(\) \{\n[^]*?\n\}$/m.exec(script)[0]
  const start = script.split('\n').find((line) => line.includes('"$launcher" "$@" <'))
  fs.writeFileSync('/tmp/piped.sh', ['set -eu', terminalDevice,
    'launcher=/installer/bin/freetvbox.js', `set -- fingerprint ${BOX_ADDRESS}`, 'exit_code=0',
    start, 'echo "PIPE STILL HERE $exit_code"', ''].join('\n'))
  const output = await inTerminal({command: 'sh -c "cat /tmp/piped.sh | sh"',
    type: [[QUESTION, '\n'], [PASSWORD, 'fetch\n']]})
  assert.match(output, /Let the installer reach the box[^]*You'll need your password\.[^]*Continue\?[^]*Your password, to add/)
  assert.match(output, /The box is now at 192\.168\.1\.57/)
  assert.match(output, /PIPE STILL HERE/)
  assert.equal(hasSecond(), false)
})

test('No ends the command with the way to start again, and with no question from sudo', async () => {
  const output = await inTerminal({command, type: [[QUESTION, 'n\n']]})
  assert.match(output, /nothing was changed on this computer\.[^]*Run the same command to try again\.[^]*CODE 1/)
  assert.doesNotMatch(output, PASSWORD)
})

test('a wrong password says so', async () => {
  const wrong = [PASSWORD, 'wrong\n']
  const output = await inTerminal({command, type: [[QUESTION, 'y\n'], wrong, wrong, wrong]})
  assert.match(output, /Sorry, try again/)
  assert.match(output, /Stopped:.* The network change wasn't allowed\.[^]*Check the password[^]*CODE 1/)
  assert.doesNotMatch(addressesOf('computer'), /10\./)
})

test('Ctrl+C at the password says that nothing was changed, and while it connects that it stopped', async () => {
  const atPassword = await inTerminal({command, type: [[QUESTION, 'y\n'], [PASSWORD, '\x03']]})
  assert.match(atPassword, /Stopped:.* nothing was changed on this computer\.[^]*Run the same command to try again\./)
  router.process.kill()
  const started = Date.now()
  const later = await inTerminal({command, type: [[QUESTION, 'y\n'], [PASSWORD, 'fetch\n'],
    [/Moving the box to your home network…\r\n$/, '\x03']]})
  assert.match(later, /Moving the box[^]*Stopped:.* You pressed Ctrl\+C\. The network change is undone\.[^]*Run the same command to try again\./)
  assert.ok(Date.now() - started < 20000)
  assert.equal(hasSecond(), false)
})

test('two installers at once: one goes on, and the other says so', async () => {
  router.process.kill()
  const first = startReach()
  assert.notEqual(await within({seconds: 15, check: hasSecond}), null)
  assert.deepEqual(await reach({env: {FIRST_TRY: '1'}}), {failure: 'busy'})
  assert.equal(hasSecond(), true)
  assert.match(await first.ended, /no-lease/)
  assert.equal(hasSecond(), false)
})

test('a connection on the home network stays open all the way', async () => {
  const server = spawn('ip', ['netns', 'exec', 'router', process.execPath, '-e',
    `require('net').createServer((s) => { s.on('error', () => {}); s.pipe(s) }).listen(7000)`])
  await sleep(500)
  const talker = spawn('ip', ['netns', 'exec', 'computer', process.execPath, '-e',
    `const s = require('net').connect(7000, '192.168.1.1'); let sent = 0, got = 0
    s.on('data', (d) => { got += d.length }); s.on('error', (e) => console.log(e.code))
    const t = setInterval(() => { sent++; s.write('x') }, 20)
    process.stdin.on('data', () => { clearInterval(t); setTimeout(() => {
      console.log(JSON.stringify({sent, got})); process.exit() }, 500) })`])
  let said = ''
  talker.stdout.on('data', (data) => { said += data })
  await sleep(300)
  assert.equal((await reach()).host, HOME)
  talker.stdin.write('end')
  await new Promise((resolve) => talker.on('exit', resolve))
  server.kill()
  const {sent, got} = JSON.parse(said)
  assert.ok(sent > 50 && sent === got, said)
})
