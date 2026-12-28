import fs from 'node:fs/promises'
import path from 'node:path'
import {DATA_DIR} from './box.js'
import {neighbourMac} from './box-login.js'
import {arpTable, findBoxes, groupByMac, portState, PORT, probeHost} from './discover.js'
import {sameMac} from './same-box.js'
import {knowsHost, openSshShell} from './ssh.js'
import {boxDirectory, isMac, knownBoxes} from './state.js'
import {hostOf, normalMac} from './wifi-proof.js'

export const findEveryBox = async ({find = findBoxes, ...access} = {}) => {
  const answering = await find()
  return [...answering, ...await findSilentBoxes({answering, ...access}).catch(() => [])]
}

export const probeEveryBox = async ({host, timeoutMs, probe = probeHost, ...access}) =>
  await probe({host, timeoutMs}) ?? silentBoxAt({host, ...access})

export const findSilentBoxes = async ({answering, readBoxes = knownBoxes, readArp = arpTable,
  ...access}) => {
  const missing = (await readBoxes()).filter(({mac}) =>
    !answering.some((found) => sameMac(found.mac, mac)))
  if (!missing.length) return []
  const table = await readArp().catch(() => '')
  const taken = new Set(answering.map(({host}) => host))
  const hosts = new Set(missing.flatMap(({mac, wifiMac, address}) =>
    [neighbourAt({table, mac}), neighbourAt({table, mac: wifiMac}), address])
    .filter((host) => host && !taken.has(host)))
  const found = await Promise.all([...hosts].map((host) =>
    silentBoxAt({host, readBoxes: async () => missing, ...access}).catch(() => null)))
  return groupByMac(found.filter(Boolean)).map(withNetworks)
}

export const silentBoxAt = async ({host, ...access}) => {
  const shell = await openSilentBox({host, ...access}).catch(() => null)
  if (!shell) return null
  try {
    const {output} = await shell.run(factsCommand())
    const [mac, wifi, version] = output.split('@@').map((part) => part.trim())
    if (!isMac(mac)) return null
    const isWifi = wifi.includes(`inet ${host}/`)
    const addresses = [{host, network: isWifi ? 'Wi-Fi' : 'Ethernet'}]
    return {host, kind: 'installed', isSilent: true, mac, version: versionIn(version),
      wifiAddress: isWifi ? host : null, addresses}
  } catch {
    return null
  } finally {
    shell.close?.()
  }
}

export const openSilentBox = async ({host, openSsh = openSshShell, ...access}) => {
  for (const keyFile of await savedKeysFor({host, ...access})) {
    const shell = await openSsh({host, keyFile}).catch(() => null)
    if (shell) return Object.assign(shell, {isSilent: true})
  }
  return null
}

export const waitForSilentBox = async ({host, seconds, status, stateOf = portState, pauseMs = 5000,
  onWait = () => {}, ...access}) => {
  const deadline = Date.now() + seconds * 1000
  for (let tries = 1; ; tries += 1) {
    const shell = await openSilentBox({host, ...access})
    if (shell) return {shell}
    if (await stateOf({host, port: TELNET_PORT, timeoutMs: PORT_MS}) === PORT.open) return {}
    if (Date.now() >= deadline) return {}
    if (tries === 1) onWait()
    await sleep(pauseMs)
    const installed = await status({host})
    if (installed) return {installed}
  }
}

export const isSavedBox = async (access) => (await savedKeysFor(access).catch(() => [])).length > 0

export const SILENT_WORDS = 'Freetvbox is on this box, but nothing shows on the TV.'

const TELNET_PORT = 23
const PORT_MS = 1500

const factsCommand = () => 'cat /sys/class/net/eth0/address; echo @@; ' +
  'ip -4 addr show wlan0 2>/dev/null; echo @@; ' +
  `strings ${DATA_DIR}/freetvboxd | grep -o "${RELEASE_LINK}[0-9.]*" | head -1`

const RELEASE_LINK = 'freetvbox/releases/tag/v'

const versionIn = (text) => /v(\d+\.\d+\.\d+)/.exec(text ?? '')?.[1] ?? null

const neighbourAt = ({table, mac}) => normalMac(mac) && hostOf({table, mac: normalMac(mac)})

const withNetworks = (box) => ({...box, addresses: box.addresses.map(({host}) =>
  ({host, network: host === box.wifiAddress ? 'Wi-Fi' : 'Ethernet'}))})

const savedKeysFor = async ({host, readMac = neighbourMac, readBoxes = knownBoxes}) => {
  const seen = await readMac({host}).catch(() => null)
  const keys = []
  for (const {mac, wifiMac} of await readBoxes().catch(() => [])) {
    const keyFile = path.join(boxDirectory(mac), 'id_ed25519')
    const isThisBox = seen ? [mac, wifiMac].some((own) => sameMac(own, seen))
      : knowsHost({host, keyFile})
    if (isThisBox && await exists(keyFile)) keys.push(keyFile)
  }
  return keys
}

const exists = (file) => fs.access(file).then(() => true, () => false)

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))
