import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import {spawn, spawnSync} from 'node:child_process'
import {checkedValues, windowsHelper, WINDOWS_PROMPT} from '../../../src/reach-helper.js'
import {networkCards} from '../../../src/reach-network.js'

const ADDRESS = '10.204.236.91'
const card = fs.readFileSync('/sys/class/net/eth0/ifindex', 'utf8').trim()

const hasAddress = () => spawnSync('ip', ['-4', 'addr', 'show', 'eth0']).stdout.toString()
  .includes(`inet ${ADDRESS}/24`)

const within = async ({seconds, check}) => {
  const deadline = Date.now() + seconds * 1000
  while (!check()) {
    if (Date.now() > deadline) return false
    await new Promise((resolve) => setTimeout(resolve, 100))
  }
  return true
}

const startWatched = () => spawn('/bin/cat', [], {stdio: ['pipe', 'ignore', 'ignore']})

const start = (text) => {
  const child = spawn('pwsh', ['-NoProfile', '-NonInteractive', '-Command', text],
    {stdio: ['ignore', 'inherit', 'inherit']})
  return new Promise((resolve) => child.on('exit', resolve))
}

const helper = (values) => windowsHelper(checkedValues({card, address: ADDRESS, seconds: 60,
  platform: 'win32', ...values}))

test('the address comes, and goes when the installer ends', async () => {
  const watched = startWatched()
  const ended = start(helper({pid: watched.pid}))
  assert.equal(await within({seconds: 20, check: hasAddress}), true)
  assert.equal(await start(helper({pid: watched.pid})), 22)
  assert.equal(hasAddress(), true)
  watched.stdin.end()
  assert.equal(await within({seconds: 4, check: () => !hasAddress()}), true)
  assert.equal(await ended, 0)
})

const wide = '10.0.0.88'
const showsWide = () => spawnSync('ip', ['-4', 'addr', 'show', 'eth0']).stdout.toString()
  .includes(`inet ${wide}/8`)

test('the address of the factory server gets the mask of all 10.x, beside a home 10.0.0.x', async () => {
  spawnSync('ip', ['addr', 'add', '10.0.0.5/24', 'dev', 'eth0'])
  const watched = startWatched()
  const ended = start(helper({pid: watched.pid, address: wide}))
  assert.equal(await within({seconds: 20, check: showsWide}), true)
  assert.equal(await start(helper({pid: watched.pid, address: wide})), 22)
  watched.stdin.end()
  assert.equal(await ended, 0)
  assert.equal(showsWide(), false)
  spawnSync('ip', ['addr', 'del', '10.0.0.5/24', 'dev', 'eth0'])
})

test('an old address goes in the same step, but not a saved one or one of the router', async () => {
  const folder = '/WindowsPowerShell/v1.0/Modules/NetTCPIP'
  const record = '/tmp/old-address'
  fs.mkdirSync(folder, {recursive: true})
  const attempt = async ({origin = 'Manual', saved = false, prefix = 24, isBroken = false, address = '10.7.7.7'}) => {
    fs.writeFileSync(record, '')
    fs.writeFileSync(`${folder}/NetTCPIP.psm1`, `
function Get-NetIPAddress { [CmdletBinding()] param($IPAddress, $InterfaceIndex, $PolicyStore)
  if ($PolicyStore -eq 'PersistentStore') {
    if ($${isBroken}) { Write-Error 'The store cannot be read.'; return }
    [pscustomobject]@{IPAddress = '192.168.1.20'}
    if ($${saved}) { [pscustomobject]@{IPAddress = '10.7.7.7'} }
    return }
  [pscustomobject]@{PrefixLength = ${prefix}; PrefixOrigin = '${origin}'} }
function Remove-NetIPAddress { [CmdletBinding(SupportsShouldProcess)]
  param($IPAddress, $InterfaceIndex, $PolicyStore)
  [IO.File]::WriteAllText('${record}', "$IPAddress $InterfaceIndex $PolicyStore") }`)
    const watched = startWatched()
    const old = {card, address}
    assert.equal(await start(helper({pid: watched.pid, seconds: 1, old})), 0)
    watched.kill()
    return fs.readFileSync(record, 'utf8')
  }
  assert.equal(await attempt({}), `10.7.7.7 ${card} ActiveStore`)
  assert.equal(await attempt({origin: 'Dhcp'}), '')
  assert.equal(await attempt({saved: true}), '')
  assert.equal(await attempt({prefix: 8}), '')
  assert.equal(await attempt({isBroken: true}), '')
  assert.equal(await attempt({address: wide, prefix: 8}), `${wide} ${card} ActiveStore`)
  assert.equal(await attempt({address: wide}), '')
})

test('the address goes at the limit', async () => {
  const watched = startWatched()
  assert.equal(await start(helper({pid: watched.pid, seconds: 2})), 0)
  assert.equal(hasAddress(), false)
  watched.kill()
})

test('refuses an ended installer, an unknown card and each bad value', async () => {
  const watched = startWatched()
  const good = helper({pid: watched.pid})
  assert.equal(await start(helper({pid: 999999})), 21)
  assert.equal(await start(helper({pid: watched.pid, card: '9999'})), 20)
  const swaps = [[`'${ADDRESS}'`, '\'192.168.1.9\''], [`'${ADDRESS}'`, '\'10.1.2.255\''],
    [`'${ADDRESS}'`, '\'10.1.2.3/8\''], [`$card = '${card}'`, '$card = \'2 -or 1\''],
    ['$seconds = \'60\'', '$seconds = \'121\'']]
  for (const [from, to] of swaps) {
    assert.ok(good.includes(from))
    assert.equal(await start(good.replace(from, to)), 20, to)
  }
  assert.equal(hasAddress(), false)
  watched.kill()
})

test('the prompt text parses, and a refused start gives its own code', async () => {
  assert.equal(await start(WINDOWS_PROMPT), 31)
})

test('the card list reads the real cards', async () => {
  const run = async (_file, args) => spawnSync('pwsh', args, {encoding: 'utf8'}).stdout
  const cards = await networkCards({platform: 'win32', run})
  assert.deepEqual(cards.map(({id, isMain}) => [id, isMain]), [[card, true]])
})
