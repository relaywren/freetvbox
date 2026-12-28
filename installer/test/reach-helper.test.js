import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {spawn, spawnSync} from 'node:child_process'
import {addSecondAddress, checkedValues, elevatedCommand, helperFailure, macPrompt, unixHelper,
  windowsHelper, WINDOWS_PROMPT} from '../src/reach-helper.js'

const ADDRESS = '10.204.236.91'
const good = {card: 'en0', address: ADDRESS, pid: 4321, seconds: 120, platform: 'darwin'}

const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'reach-helper-'))
test.after(() => fs.rmSync(folder, {recursive: true, force: true}))

const pretendMac = (name, {extra = '', adds = true} = {}) => {
  const state = path.join(folder, `${name}.addresses`)
  const calls = path.join(folder, `${name}.calls`)
  const program = path.join(folder, `${name}-ifconfig`)
  fs.writeFileSync(state, `\tinet 192.168.1.20 netmask 0xffffff00\n${extra}`)
  fs.writeFileSync(calls, '')
  fs.writeFileSync(program, `#!/bin/sh
echo "$*" >> '${calls}'
case "$*" in
  -a|en0) cat '${state}' ;;
  "en0 inet "*" alias") ${adds ? `echo "	inet $3 netmask 0xffffff00" >> '${state}'` : 'exit 1'} ;;
  "en0 inet "*" -alias") grep -qF "inet $3 " '${state}' || exit 1
    grep -vF "inet $3 " '${state}' > '${state}.new'; mv '${state}.new' '${state}' ;;
  *) exit 1 ;;
esac
`, {mode: 0o755})
  return {helper: unixHelper('darwin').replaceAll('/sbin/ifconfig', `'${program}'`),
    setAddresses: (text) => fs.writeFileSync(state, text),
    addresses: () => fs.readFileSync(state, 'utf8'), calls: () => fs.readFileSync(calls, 'utf8')}
}

const startWatched = () => spawn('/bin/cat', [], {stdio: ['pipe', 'ignore', 'ignore']})

const runHelper = (helper, ...values) =>
  spawnSync('/bin/sh', ['-c', helper, 'freetvbox-address', ...values.map(String)])

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))

const goneWithin = async ({mac, seconds}) => {
  const deadline = Date.now() + seconds * 1000
  while (mac.addresses().includes(ADDRESS)) {
    if (Date.now() > deadline) return false
    await sleep(100)
  }
  return true
}

const BAD_VALUES = [
  ['card with a command', {card: 'en0;id'}], ['card with a quote', {card: 'en0\''}],
  ['card with a space', {card: 'en0 -alias'}], ['card with a new line', {card: 'en0\nid'}],
  ['card as an option', {card: '-a'}], ['no card', {card: ''}], ['VPN card', {card: 'utun4'}],
  ['address with a command', {address: '10.1.2.3;id'}], ['address with a quote', {address: '10.1.2.3"'}],
  ['address with $()', {address: '10.1.2.$(id)'}], ['address with a mask', {address: '10.1.2.3/8'}],
  ['address with a new line', {address: '10.1.2.3\n'}], ['home address', {address: '192.168.1.1'}],
  ['number over 255', {address: '10.256.2.3'}], ['octal number', {address: '10.010.2.3'}],
  ['three numbers', {address: '10.1.2'}], ['five numbers', {address: '10.1.2.3.4'}],
  ['network address', {address: '10.1.2.0'}], ['broadcast address', {address: '10.1.2.255'}],
  ['first process', {pid: 1}], ['process with a command', {pid: '12;id'}], ['no process', {pid: undefined}],
  ['too long', {seconds: 121}], ['no time', {seconds: 0}]
]

for (const [name, bad] of BAD_VALUES) {
  test(`refuses ${name} before the prompt and again as admin`, () => {
    const values = {...good, ...bad}
    assert.throws(() => checkedValues(values), {code: 'unavailable'})
    const mac = pretendMac('bad')
    const {status} = runHelper(mac.helper, values.card, values.address, values.pid ?? '', values.seconds)
    assert.equal(status, 20)
    assert.equal(mac.calls(), '')
  })
}

test('Linux and Windows cards have their own form', () => {
  const allowed = (platform, card) => {
    try { return Boolean(checkedValues({...good, platform, card})) } catch { return false }
  }
  assert.deepEqual(['eth0', 'wlp2s0', 'eth0.10', 'a b', '../x', 'x'.repeat(16), '-x'].map((card) =>
    allowed('linux', card)), [true, true, true, false, false, false, false])
  assert.deepEqual(['12', 'Ethernet 2', '12\'', '0', '1;2'].map((card) => allowed('win32', card)),
    [true, false, false, false, false])
})

test('the address goes when the installer ends', async () => {
  const mac = pretendMac('ends')
  const watched = startWatched()
  assert.equal(runHelper(mac.helper, 'en0', ADDRESS, watched.pid, 60).status, 0)
  assert.match(mac.addresses(), /inet 10\.204\.236\.91 /)
  await sleep(1500)
  assert.match(mac.addresses(), /inet 10\.204\.236\.91 /)
  watched.stdin.end()
  assert.equal(await goneWithin({mac, seconds: 4}), true)
  assert.match(mac.addresses(), /inet 192\.168\.1\.20 /)
  assert.deepEqual(mac.calls().trim().split('\n'), ['en0', '-a', 'en0',
    `en0 inet ${ADDRESS} netmask 255.255.255.0 alias`, '-a', `en0 inet ${ADDRESS} -alias`])
})

test('a helper whose address is gone leaves the address of the next try', async () => {
  const mac = pretendMac('next')
  const watched = startWatched()
  assert.equal(runHelper(mac.helper, 'en0', ADDRESS, watched.pid, 60).status, 0)
  const withAddress = mac.addresses()
  mac.setAddresses('\tinet 192.168.1.20 netmask 0xffffff00\n')
  watched.kill()
  await sleep(1800)
  mac.setAddresses(withAddress)
  await sleep(2500)
  assert.equal(mac.addresses(), withAddress)
})

const OLD = '10.7.7.7'
const oldLine = (mask = '0xffffff00') => `\tinet ${OLD} netmask ${mask}\n`

const takesOld = ({extra = oldLine(), fromRouter = '192.168.1.20', card = 'en0', address = OLD}) => {
  const mac = pretendMac('old', {extra})
  const watched = startWatched()
  const helper = mac.helper.replace('/usr/sbin/ipconfig getifaddr "$old_card"', `echo ${fromRouter}`)
  assert.equal(runHelper(helper, 'en0', ADDRESS, watched.pid, 60, card, address).status, 0)
  watched.kill()
  return mac.calls().includes(`${address || 'inet '} -alias`)
}

test('the next admin step takes an old address away, but never one of the router', () => {
  assert.equal(takesOld({}), true)
  assert.equal(takesOld({fromRouter: OLD}), false)
  assert.equal(takesOld({extra: oldLine('0xff000000')}), false)
  assert.equal(takesOld({extra: ''}), false)
  assert.equal(takesOld({card: 'utun4'}), false)
  assert.equal(takesOld({card: 'en0; id'}), false)
  assert.equal(takesOld({address: '192.168.1.20'}), false)
  assert.equal(takesOld({address: '192.168.1.20', fromRouter: '192.168.1.5'}), false)
  assert.equal(takesOld({address: ''}), false)
})

const WIDE = '10.0.0.88'

test('the factory server address gets the mask of all 10.x, beside a home 10.0.0.x, and goes', async () => {
  const mac = pretendMac('wide', {extra: '\tinet 10.0.0.5 netmask 0xffffff00\n'})
  const watched = startWatched()
  assert.equal(runHelper(mac.helper, 'en0', WIDE, watched.pid, 60).status, 0)
  assert.match(mac.calls(), /en0 inet 10\.0\.0\.88 netmask 255\.0\.0\.0 alias/)
  assert.equal(runHelper(mac.helper, 'en0', WIDE, watched.pid, 60).status, 22)
  watched.kill()
  await sleep(2500)
  assert.doesNotMatch(mac.addresses(), /10\.0\.0\.88/)
  assert.match(mac.addresses(), /10\.0\.0\.5 /)
  const line = (mask) => `\tinet ${WIDE} netmask ${mask}\n`
  assert.equal(takesOld({address: WIDE, extra: line('0xff000000')}), true)
  assert.equal(takesOld({address: WIDE, extra: line('0xffffff00')}), false)
})

test('a changed note gives the helper no old address', () => {
  const oldOf = (old) => {
    const {oldCard, oldAddress} = checkedValues({...good, old})
    return [oldCard, oldAddress]
  }
  for (const old of [null, {card: 'en0', address: '192.168.1.20'}, {card: 'x y', address: OLD},
    {card: 'en0', address: `${OLD}'; id; '`}, {card: 'en0'}]) assert.deepEqual(oldOf(old), ['', ''])
  assert.deepEqual(oldOf({card: 'en0', address: OLD}), ['en0', OLD])
})

test('an address that is there before the start is not taken for our own', async () => {
  const pretend = pretendHelper({})
  pretend.state.isShown = true
  await assert.rejects(addSecondAddress({...good, ...pretend}), {code: 'address-taken'})
  assert.equal(pretend.state.pid, null)
})

test('the address goes at the time limit while the installer still runs', async () => {
  const mac = pretendMac('limit')
  const watched = startWatched()
  assert.equal(runHelper(mac.helper, 'en0', ADDRESS, watched.pid, 2).status, 0)
  assert.equal(await goneWithin({mac, seconds: 6}), true)
  assert.equal(watched.exitCode, null)
  watched.kill()
})

test('after a sleep of the computer, the address goes at once', async () => {
  const mac = pretendMac('sleep')
  const watched = startWatched()
  const jumped = path.join(folder, 'jumped')
  const helper = mac.helper.replaceAll('$(date +%s)',
    `$(if [ -e '${jumped}' ]; then echo $(($(date +%s) + 3600)); else date +%s; fi)`)
  assert.equal(runHelper(helper, 'en0', ADDRESS, watched.pid, 120).status, 0)
  await sleep(1200)
  assert.match(mac.addresses(), /inet 10\.204\.236\.91 /)
  fs.writeFileSync(jumped, '')
  assert.equal(await goneWithin({mac, seconds: 4}), true)
  watched.kill()
})

test('an ended installer, an unknown card, a used network and a refused address add nothing', () => {
  const watched = startWatched()
  const ended = spawnSync('/bin/sh', ['-c', 'echo $$']).stdout.toString().trim()
  const mac = pretendMac('nothing')
  assert.equal(runHelper(mac.helper, 'en0', ADDRESS, ended, 60).status, 21)
  assert.equal(runHelper(mac.helper, 'en9', ADDRESS, watched.pid, 60).status, 20)
  assert.doesNotMatch(mac.calls(), /alias/)
  const used = pretendMac('used', {extra: '\tinet 10.204.236.7 --> 10.204.236.7 netmask 0xffffffff\n'})
  assert.equal(runHelper(used.helper, 'en0', ADDRESS, watched.pid, 60).status, 22)
  assert.doesNotMatch(used.calls(), /alias/)
  const beside = pretendMac('beside')
  const elsewhere = beside.helper.replace('ifconfig\' -a', 'ifconfig\' -a; echo "	inet 10.204.236.7 netmask 0xffffff00"')
  assert.notEqual(elsewhere, beside.helper)
  assert.equal(runHelper(elsewhere, 'en0', ADDRESS, watched.pid, 60).status, 0)
  const refused = pretendMac('refused', {adds: false})
  assert.equal(runHelper(refused.helper, 'en0', ADDRESS, watched.pid, 60).status, 23)
  assert.doesNotMatch(refused.calls(), /-alias/)
  watched.kill()
})

test('the Mac prompt passes each value whole and gives back the helper code',
  {skip: process.platform !== 'darwin'}, async () => {
    const mac = pretendMac('prompt')
    const watched = startWatched()
    const ask = (...values) => spawnSync('/usr/bin/osascript', ['-e', macPrompt({asAdmin: false}),
      mac.helper, 'freetvbox-address', ...values.map(String), '', '', 'It\'s a "line"'], {encoding: 'utf8'})
    assert.equal(ask('en0', ADDRESS, watched.pid, 60).status, 0)
    assert.match(mac.addresses(), /inet 10\.204\.236\.91 /)
    const again = ask('en0', ADDRESS, watched.pid, 60)
    assert.equal(helperFailure({platform: 'darwin', code: again.status, stderr: again.stderr,
      host: '10.204.236.90'}).code, 'address-taken')
    const injected = ask('en0; touch /tmp/no', ADDRESS, watched.pid, 60)
    assert.equal(helperFailure({platform: 'darwin', code: injected.status,
      stderr: injected.stderr}).code, 'unavailable')
    watched.kill()
    assert.equal(await goneWithin({mac, seconds: 4}), true)
  })

test('each system gets its own prompt and no script file', () => {
  const values = checkedValues(good)
  const options = {values, isRoot: false, sudo: '/usr/bin/sudo'}
  const mac = elevatedCommand({...options, platform: 'darwin', inWindow: true})
  assert.equal(mac.file, '/usr/bin/osascript')
  assert.match(mac.args[1], /with administrator privileges/)
  assert.equal(elevatedCommand({...options, platform: 'darwin'}).file, '/usr/bin/sudo')
  const linux = elevatedCommand({...options, platform: 'linux'})
  assert.deepEqual([linux.file, linux.args[0]], ['/usr/bin/sudo', '-k'])
  assert.equal(elevatedCommand({...options, platform: 'linux', isRoot: true}).file, '/bin/sh')
  assert.throws(() => elevatedCommand({...options, platform: 'linux', sudo: null}),
    (error) => /ip addr add 10\.204\.236\.91\/24 dev en0/.test(error.advice))
  const windows = elevatedCommand({...options, platform: 'win32',
    values: checkedValues({...good, platform: 'win32', card: '12'})})
  assert.match(windows.file, /System32\\WindowsPowerShell\\v1\.0\\powershell\.exe$/)
  for (const {file, args} of [mac, windows]) {
    assert.doesNotMatch([file, ...args].join(' '), /\.(js|mjs|ps1|sh|scpt)\b|tmp/i)
  }
})

test('the Windows helper loads no module, compiles no file and survives its quotes', () => {
  const text = windowsHelper(checkedValues({...good, platform: 'win32', card: '12'}))
  assert.doesNotMatch(text, /"|\n|Add-Type|Import-Module|New-NetIPAddress|netsh/)
  assert.doesNotMatch(WINDOWS_PROMPT, /"|\n/)
  assert.match(text, /\$PSModuleAutoLoadingPreference = 'None'/)
  const withOld = windowsHelper(checkedValues({...good, platform: 'win32', card: '12',
    old: {card: '7', address: OLD}}))
  assert.doesNotMatch(withOld, /"|\n|netsh/)
  assert.ok(withOld.indexOf('$env:PSModulePath = [Environment]::SystemDirectory') <
    withOld.indexOf('Get-NetIPAddress'))
  assert.ok(withOld.length < 8000)
  assert.doesNotMatch(text, /\b(Get|Set|New|Start|Stop|Write|Out|Select|Where)-[A-Z]/)
  assert.ok(text.length < 8000, String(text.length))
})

test('each way that a prompt ends has its reason', () => {
  const reason = (platform, code, stderr) => helperFailure({platform, code, stderr, host: 'h'}).code
  assert.equal(reason('darwin', 1, '0:9: execution error: User canceled. (-128)\n'), 'cancelled')
  assert.equal(reason('darwin', 1, 'execution error: The administrator user name or password ' +
    'was incorrect. (-60005)\n'), 'refused')
  assert.equal(reason('linux', 1, ''), 'refused')
  assert.equal(reason('linux', 22, ''), 'address-taken')
  assert.equal(reason('win32', 30, ''), 'cancelled')
  assert.equal(reason('win32', 31, ''), 'refused')
  assert.equal(reason('win32', 1, ''), 'unavailable')
})

const pretendHelper = ({code = null, shows = true}) => {
  const state = {isShown: false, pid: null}
  return {
    state,
    hasAddress: () => state.isShown,
    startHelper: ({values}) => {
      state.pid = Number(values.pid)
      state.isShown = shows
      return {exited: code === null ? new Promise(() => {}) : Promise.resolve({code})}
    },
  }
}

const isRunning = (pid) => {
  try { return process.kill(pid, 0) } catch { return false }
}

test('release ends the watched process and says if the address stayed', async () => {
  const pretend = pretendHelper({})
  const second = await addSecondAddress({...good, ...pretend, removeWaitMs: 300})
  assert.equal(isRunning(pretend.state.pid), true)
  assert.equal(await second.release(), false)
  assert.equal(isRunning(pretend.state.pid), false)
  pretend.state.isShown = false
  assert.equal(await second.release(), true)
})

test('a stop at the password closes the prompt and leaves no watched process', async () => {
  const pretend = pretendHelper({shows: false})
  let isClosed = false
  const startHelper = (args) => ({...pretend.startHelper(args), stop: () => { isClosed = true }})
  let stop
  const stopped = new Promise((_resolve, reject) => { stop = reject })
  const adding = addSecondAddress({...good, ...pretend, startHelper, stopped})
  setTimeout(() => stop(Object.assign(new Error('stop'), {code: 'stopped'})), 20)
  await assert.rejects(adding, {code: 'stopped'})
  assert.equal(isClosed, true)
  assert.equal(isRunning(pretend.state.pid), false)
})

test('a failed prompt leaves no watched process', async () => {
  const pretend = pretendHelper({code: 23, shows: false})
  await assert.rejects(addSecondAddress({...good, ...pretend}), {code: 'unavailable'})
  assert.equal(isRunning(pretend.state.pid), false)
})
