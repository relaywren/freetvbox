import dgram from 'node:dgram'
import fs from 'node:fs/promises'
import os from 'node:os'
import {execFile} from 'node:child_process'
import {arpTable, PORT, portState} from './discover.js'
import {windowsProgram, withoutModulePath} from './reach-helper.js'

export const BOX_MAC_PREFIX = '0c:56:5c:'

export const networkCards = async ({platform = process.platform,
  interfaces = os.networkInterfaces(), run = runProgram, readRoutes = linuxRoutes} = {}) => {
  if (platform === 'win32') {
    return windowsCards(await run(windowsProgram('WindowsPowerShell\\v1.0\\powershell.exe'),
      ['-NoProfile', '-NonInteractive', '-Command', WINDOWS_CARDS_SCRIPT], 15000))
  }
  const main = platform === 'darwin'
    ? macMainCard(await run('/sbin/route', ['-n', 'get', 'default']))
    : linuxMainCard(await readRoutes().catch(() => ''))
  const isReal = (name) => platform === 'darwin' ? /^en\d{1,3}$/.test(name)
    : !VIRTUAL_LINUX_CARD.test(name)
  return Object.entries(interfaces)
    .filter(([name, entries]) => isReal(name) && ipv4Of(entries).length)
    .map(([name]) => ({id: name, name, isMain: name === main}))
    .sort(mainFirst)
}

export const listedAddresses = async ({platform = process.platform, run = runProgram} = {}) => {
  if (platform === 'win32') {
    return windowsAddresses(await run(windowsProgram('WindowsPowerShell\\v1.0\\powershell.exe'),
      ['-NoProfile', '-NonInteractive', '-Command', WINDOWS_ADDRESSES_SCRIPT], 15000))
  }
  return platform === 'darwin' ? macAddresses(await run('/sbin/ifconfig', ['-a']))
    : linuxAddresses(await run('ip', ['-4', 'addr', 'show']))
}

export const everyAddress = ({interfaces, listed}) => {
  const same = (entry) => (other) => other.name === entry.name && other.address === entry.address
  const seen = Object.entries(interfaces)
    .flatMap(([name, list]) => ipv4Of(list).map((entry) => ({...entry, name})))
  return [
    ...seen.map((entry) => ({...entry, isUp: true,
      isConnected: !listed.find(same(entry))?.isInactive})),
    ...listed.filter((entry) => !seen.some(same(entry)))
      .map((entry) => ({...entry, isConnected: false})),
  ]
}

export const boxMacsNear = async ({card, platform = process.platform, run = runProgram}) => {
  const everyone = `ff02::1%${card.id}`
  if (platform !== 'win32') {
    return boxMacsIn(platform === 'darwin'
      ? await run('/sbin/ping6', ['-c', '2', everyone], 4000)
      : await run('ping', ['-6', '-c', '2', '-w', '3', everyone], 4000))
  }
  await run(windowsProgram('ping.exe'), ['-6', '-n', '2', '-w', '1000', everyone], 6000)
  return boxMacsIn(await run(windowsProgram('netsh.exe'),
    ['interface', 'ipv6', 'show', 'neighbors', `interface=${card.id}`], 4000))
}

export const boxMacsIn = (text) => {
  const listed = macsIn(text)
  const fromAddresses = [...String(text).matchAll(/fe80::([0-9a-f:]+)/gi)]
    .map(([, tail]) => macOfAddress(tail)).filter(Boolean)
  return [...new Set([...listed, ...fromAddresses])].filter(isBoxMac)
}

export const neighboursIn = (text) => String(text).split(/\r?\n/).flatMap((line) => {
  const host = /(?<![\d.])\d{1,3}(?:\.\d{1,3}){3}(?![\d.])/.exec(line)?.[0]
  const [mac] = macsIn(line)
  return host && mac && mac !== NO_MAC ? [{host, mac}] : []
})

export const cardKinds = async ({cards, platform = process.platform, run = runProgram,
  exists = fileExists}) => {
  if (platform === 'win32') return cards.map(({isWifi}) => kindWords(isWifi))
  if (platform === 'linux') {
    return Promise.all(cards.map(async ({name}) =>
      kindWords(await exists(`/sys/class/net/${name}/wireless`))))
  }
  const ports = await run('/usr/sbin/networksetup', ['-listallhardwareports'])
  const wifi = [...ports.matchAll(/Hardware Port: Wi-Fi\s+Device: (\S+)/g)].map(([, name]) => name)
  return cards.map(({name}) => ports ? kindWords(wifi.includes(name)) : 'of an unknown kind')
}

export const isBoxMac = (mac) => mac.startsWith(BOX_MAC_PREFIX)

export const isUsedByAnother = async ({host, readNeighbours = arpTable, knock = portState}) => {
  const answer = await knock({host, port: DISCARD_PORT, timeoutMs: 1500})
  const listed = neighboursIn(await readNeighbours().catch(() => ''))
  return listed.length ? listed.some((entry) => entry.host === host) : answer !== PORT.silent
}

export const sourceAddressFor = (host) => new Promise((resolve) => {
  const socket = dgram.createSocket('udp4')
  socket.on('error', () => resolve(null))
  socket.connect(DISCARD_PORT, host, (error) => {
    resolve(error ? null : socket.address().address)
    socket.close()
  })
})

export const sharesNetwork = ({host, entry}) => {
  const mask = toNumber(entry.netmask)
  return ((toNumber(host) & mask) >>> 0) === ((toNumber(entry.address) & mask) >>> 0)
}

export const sharesSmallNetwork = ({host, entry}) =>
  sameFirstThree(host, entry.address) && toNumber(entry.netmask) >= SMALL_NETWORK_MASK

export const ipv4Of = (entries) => (entries ?? [])
  .filter((entry) => entry.family === 'IPv4' && !entry.internal)

export const coversAllOfTen = (entry) => entry.address.startsWith('10.') &&
  toNumber(entry.netmask) <= CLASS_A_MASK

const kindWords = (isWifi) => isWifi ? 'Wi-Fi' : 'not Wi-Fi'

const fileExists = (file) => fs.access(file).then(() => true, () => false)

const macsIn = (text) => [...String(text).matchAll(/\b[0-9a-f]{1,2}([:-][0-9a-f]{1,2}){5}\b/gi)]
  .map(([mac]) => mac.toLowerCase().split(/[:-]/).map((part) => part.padStart(2, '0')).join(':'))

const NO_MAC = '00:00:00:00:00:00'
const DISCARD_PORT = 9
const CLASS_A_MASK = 0xff000000
const SMALL_NETWORK_MASK = 0xffffff00
const VIRTUAL_LINUX_CARD = new RegExp('^(lo|docker|br-|veth|virbr|vnet|vmnet|vboxnet|tun|tap|wg|' +
  'tailscale|zt|ppp|bnep|lxc|lxd|incus|cni|flannel|podman|nordlynx|proton)', 'i')
const VPN_WINDOWS_CARD = new RegExp('vpn|\\btap\\b|tap-|wintun|wireguard|tailscale|zerotier|' +
  'bluetooth|nordlynx|anyconnect|fortinet|loopback', 'i')
const VIRTUAL_WINDOWS_CARD = /hyper-v|vmware|virtualbox|virtual/i
const WINDOWS_CARD_TYPES = new Set(['Ethernet', 'GigabitEthernet', 'Wireless80211'])

const WINDOWS_CARDS_SCRIPT = [
  '[Console]::OutputEncoding = [Text.Encoding]::UTF8',
  'foreach ($item in [Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) { ' +
    'if ($item.OperationalStatus -ne \'Up\') { continue }; ' +
    '$details = $item.GetIPProperties(); ' +
    'try { $index = $details.GetIPv4Properties().Index } catch { continue }; ' +
    '$main = $false; ' +
    'foreach ($gateway in $details.GatewayAddresses) { ' +
    'if ($gateway.Address.AddressFamily -eq \'InterNetwork\') { $main = $true } }; ' +
    '[Console]::Out.WriteLine([string]::Join([char]9, @(\'CARD\', $index, ' +
    '$item.NetworkInterfaceType, $main, $item.Name, $item.Description))) }',
].join('; ')

const windowsCards = (text) => String(text).split(/\r?\n/)
  .map((line) => line.split('\t'))
  .filter(([mark, index]) => mark === 'CARD' && /^[1-9]\d*$/.test(index))
  .map(([, id, type, main, name, description]) =>
    ({id, type, name, description, isMain: main === 'True'}))
  .filter(({type, name, description}) => WINDOWS_CARD_TYPES.has(type) &&
    !VPN_WINDOWS_CARD.test(`${name} ${description}`))
  .filter(({isMain, description}) => isMain || !VIRTUAL_WINDOWS_CARD.test(description))
  .map(({id, type, name, isMain}) => ({id, name, isMain, isWifi: type === 'Wireless80211'}))
  .sort(mainFirst)

const WINDOWS_ADDRESSES_SCRIPT = [
  '[Console]::OutputEncoding = [Text.Encoding]::UTF8',
  'foreach ($item in [Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) { ' +
    'foreach ($entry in $item.GetIPProperties().UnicastAddresses) { ' +
    'if ($entry.Address.AddressFamily -ne \'InterNetwork\') { continue }; ' +
    '[Console]::Out.WriteLine([string]::Join([char]9, @(\'ADDRESS\', $entry.Address, ' +
    '$entry.IPv4Mask, ($item.OperationalStatus -eq \'Up\'), $item.Name))) } }',
].join('; ')

const windowsAddresses = (text) => String(text).split(/\r?\n/)
  .map((line) => line.split('\t'))
  .filter(([mark, address]) => mark === 'ADDRESS' && !address.startsWith('127.'))
  .map(([, address, netmask, up, name]) => ({name, address, netmask, isUp: up === 'True'}))

const macAddresses = (text) => cardBlocks(text, /^([^\s:]+): flags=\w+<([^>]*)>/)
  .flatMap(({name, isUp, body}) =>
    [...body.matchAll(/\binet (\S+) (?:--> \S+ )?netmask 0x([0-9a-f]{8})/g)]
      .map(([, address, mask]) => ({name, address, isUp,
        netmask: mask.match(/../g).map((part) => parseInt(part, 16)).join('.'),
        isInactive: /\bstatus: inactive\b/.test(body)})))

const linuxAddresses = (text) => cardBlocks(text, /^\d+: ([^\s:@]+)[^\s:]*: <([^>]*)>/)
  .flatMap(({name, isUp, body}) =>
    [...body.matchAll(/\binet ([\d.]+)(?: peer [\d.]+)?\/(\d+)/g)]
      .map(([, address, bits]) => ({name, address, isUp, netmask: maskOf(Number(bits))})))

const cardBlocks = (text, heading) => String(text).split(/\n(?=\S)/).flatMap((body) => {
  const [, name, flags] = heading.exec(body) ?? []
  const words = flags?.split(',') ?? []
  return name && !words.includes('LOOPBACK') ? [{name, body, isUp: words.includes('UP')}] : []
})

const maskOf = (bits) => [0, 8, 16, 24]
  .map((before) => 256 - 2 ** (8 - Math.min(Math.max(bits - before, 0), 8))).join('.')

const mainFirst = (a, b) => Number(b.isMain) - Number(a.isMain)

const macMainCard = (text) => /interface:\s*(\S+)/.exec(text)?.[1] ?? null

const linuxMainCard = (routes) => routes.split('\n').slice(1)
  .map((line) => line.trim().split(/\s+/))
  .filter(([name, destination, , , , , , mask]) => name && destination === '00000000' &&
    mask === '00000000')
  .sort((a, b) => Number(a[6]) - Number(b[6]))[0]?.[0] ?? null

const linuxRoutes = () => fs.readFile('/proc/net/route', 'utf8')

const macOfAddress = (tail) => {
  const groups = tail.split(':').map((group) => group.padStart(4, '0'))
  if (groups.length !== 4) return null
  const bytes = groups.join('').match(/../g)
  if (bytes[3] !== 'ff' || bytes[4] !== 'fe') return null
  const first = (parseInt(bytes[0], 16) ^ 2).toString(16).padStart(2, '0')
  return [first, bytes[1], bytes[2], ...bytes.slice(5)].join(':').toLowerCase()
}

const toNumber = (address) => address.split('.')
  .reduce((total, part) => ((total << 8) | Number(part)) >>> 0, 0)

const sameFirstThree = (left, right) =>
  left.slice(0, left.lastIndexOf('.')) === right.slice(0, right.lastIndexOf('.'))

export const programRunner = (onError = () => {}) => (file, args, timeout = 3000) =>
  new Promise((resolve) => {
    execFile(file, args, {timeout, windowsHide: true, env: withoutModulePath(process.env)},
      (error, stdout) => {
        if (error) onError(error)
        resolve(String(stdout ?? ''))
      })
  })

const runProgram = programRunner()
