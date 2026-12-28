import net from 'node:net'
import os from 'node:os'
import fs from 'node:fs/promises'
import {execFile} from 'node:child_process'
import {promisify} from 'node:util'
import {isMac} from './state.js'

const WIDEST_SWEPT_PREFIX = 22
const LINUX_NEIGHBOURS = '/proc/net/arp'

export const findBoxes = async ({subnets = localSubnets(), neighbours = wideNeighbours,
  timeoutMs = 700} = {}) => {
  const swept = subnets.flatMap(hostsOf)
  const nearby = await neighbours().catch(() => [])
  const hosts = [...new Set([...swept, ...nearby])]
  const results = await mapLimit(hosts, 96, (host) => probeHost({host, timeoutMs}))
  return groupByMac(results.filter(Boolean))
}

export const groupByMac = (boxes) => {
  const groups = new Map()
  for (const found of boxes) {
    const key = found.mac || found.host
    groups.set(key, [...(groups.get(key) || []), found])
  }
  return [...groups.values()].map((entries) => {
    const ordered = [...entries].sort((a, b) => isWifi(a) - isWifi(b))
    const addresses = ordered.map((entry) => ({host: entry.host,
      network: isWifi(entry) ? 'Wi-Fi' : 'Ethernet'}))
    return {...ordered[0], addresses}
  })
}

export const probeHost = async ({host, timeoutMs = 1500}) => {
  const freetvboxd = await freetvboxdStatus({host, timeoutMs})
  if (freetvboxd) {
    return {host, kind: 'installed', mac: freetvboxd.mac, version: freetvboxd.version,
      tuners: freetvboxd.tuners?.length, wifiAddress: freetvboxd.wifi?.address || null}
  }
  const banner = await telnetBanner({host, timeoutMs})
  if (banner && /login:/i.test(banner)) return {host, kind: 'service-mode', banner: banner.trim()}
  return null
}

export const freetvboxdStatus = async ({host, timeoutMs = 1500}) => {
  if (!await portOpen({host, port: 9990, timeoutMs})) return null
  try {
    const response = await within(timeoutMs, fetch(`http://${host}:9990/status`))
    if (!response?.ok) return null
    const body = await within(timeoutMs, response.json())
    if (!Array.isArray(body?.tuners)) return null
    return {...body, mac: isMac(body.mac) ? body.mac : null}
  } catch {
    return null
  }
}

export const localSubnets = () => Object.values(os.networkInterfaces()).flat()
  .filter((address) => address && address.family === 'IPv4' && !address.internal)
  .filter((address) => !address.address.startsWith('169.254.'))
  .filter((address) => prefixLength(address.netmask) >= WIDEST_SWEPT_PREFIX)
  .map((address) => `${address.address.split('.').slice(0, 3).join('.')}.0/24`)
  .filter((subnet, index, all) => all.indexOf(subnet) === index)

export const wideNeighbours = async ({interfaces = os.networkInterfaces(),
  readArp = arpTable} = {}) => {
  const wide = wideNetworks(interfaces)
  if (!wide.length) return []
  const table = await readArp().catch(() => '')
  const own = new Set(wide.map(({address}) => address))
  const listed = String(table).match(/\b\d{1,3}(\.\d{1,3}){3}\b/g) ??
    wide.flatMap(({address}) => hostsOf(address))
  return [...new Set(listed)]
    .filter((host) => !own.has(host))
    .filter((host) => wide.some((network) => isHostIn({host, network})))
}

const wideNetworks = (interfaces) => Object.values(interfaces).flat()
  .filter((entry) => entry && entry.family === 'IPv4' && !entry.internal)
  .filter((entry) => !entry.address.startsWith('169.254.'))
  .filter((entry) => prefixLength(entry.netmask) < WIDEST_SWEPT_PREFIX)
  .map(({address, netmask}) => ({address, netmask}))

const isHostIn = ({host, network}) => {
  const mask = toNumber(network.netmask)
  const hostNumber = toNumber(host)
  const isEdge = [0, ~mask >>> 0].includes((hostNumber & ~mask) >>> 0)
  return !isEdge && ((hostNumber & mask) >>> 0) === ((toNumber(network.address) & mask) >>> 0)
}

const toNumber = (address) => address.split('.')
  .reduce((total, part) => ((total << 8) | Number(part)) >>> 0, 0)

export const arpTable = async () => {
  if (process.platform === 'linux') return fs.readFile(LINUX_NEIGHBOURS, 'utf8')
  const flags = process.platform === 'win32' ? ['-a'] : ['-an']
  return (await promisify(execFile)('arp', flags, {timeout: 3000})).stdout
}

const isWifi = (found) => Number(Boolean(found.wifiAddress) && found.wifiAddress === found.host)

const telnetBanner = ({host, timeoutMs}) => new Promise((resolve) => {
  const socket = net.createConnection({host, port: 23})
  let text = ''
  const finish = (value) => {
    clearTimeout(deadline)
    socket.destroy()
    resolve(value)
  }
  const deadline = setTimeout(() => finish(text || null), timeoutMs)
  socket.on('error', () => finish(null))
  socket.on('data', (data) => {
    text += data.toString('latin1').replace(/\xff[\xfb-\xfe]./gs, '')
    if (/login:/i.test(text)) finish(text)
  })
})

export const PORT = {open: 'open', refused: 'refused', silent: 'silent'}

const portOpen = async (target) => await portState(target) === PORT.open

export const portState = ({host, port, timeoutMs}) => new Promise((resolve) => {
  const socket = net.createConnection({host, port})
  const finish = (state) => {
    clearTimeout(deadline)
    socket.destroy()
    resolve(state)
  }
  const deadline = setTimeout(() => finish(PORT.silent), timeoutMs)
  socket.on('connect', () => finish(PORT.open))
  socket.on('error', ({code}) => finish(code === 'ECONNREFUSED' ? PORT.refused : PORT.silent))
})

const within = (timeoutMs, promise) => {
  let deadline
  const expired = new Promise((resolve) => { deadline = setTimeout(resolve, timeoutMs, null) })
  return Promise.race([promise, expired]).finally(() => clearTimeout(deadline))
}

const hostsOf = (subnet) => {
  const base = subnet.split('/')[0].split('.').slice(0, 3).join('.')
  return Array.from({length: 254}, (_, i) => `${base}.${i + 1}`)
}

const prefixLength = (netmask) => netmask.split('.')
  .reduce((bits, part) => bits + Number(part).toString(2).replace(/0/g, '').length, 0)

const mapLimit = async (items, limit, worker) => {
  const results = new Array(items.length)
  let next = 0
  const run = async () => {
    while (next < items.length) {
      const index = next++
      results[index] = await worker(items[index])
    }
  }
  await Promise.all(Array.from({length: Math.min(limit, items.length)}, run))
  return results
}
