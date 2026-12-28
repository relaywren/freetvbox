import {boxNameIn, passwordForBox} from './box-login.js'
import {uniqueBoxes, parseBoxChoice} from './guide.js'
import {findEveryBox, probeEveryBox} from './silent-box.js'
import {knownBoxes} from './state.js'
import {openShell} from './telnet.js'
import {withAdvice} from './ui.js'
import {readUninstallState, UNINSTALL_PHASES} from './uninstall-state.js'

export const UNFINISHED = 'unfinished'

const SIGN_IN_MS = 6000
const PROBE_MS = 3000
const HOST = /^[a-z0-9]([a-z0-9.-]*[a-z0-9])?$/i
const NOT_FOUND_TIPS = [
  'Check that the TV shows Freetvbox and that this computer is on the same network.',
  'If the TV shows "Uninstall stopped", plug a network cable into the box.',
  'If the TV shows the Fetch software, Freetvbox is already gone.',
]

export const chooseUninstallTarget = async ({ui, find = findEveryBox, ...access}) => {
  for (;;) {
    const boxes = await ui.step('Search this network for Freetvbox',
      async () => labelBoxes({boxes: uniqueBoxes(await find()), ...access}))
    const targets = boxes.filter(hasFreetvbox)
    boxes.filter(({unread}) => unread).forEach((found) => ui.warn(unreadLine(found)))
    if (targets.length === 1) {
      ui.info(`Found ${describeTarget(targets[0])}`)
      return targets[0]
    }
    if (targets.length > 1) return pickOne({ui, targets})
    if (!ui.interactive()) throw noneFound()
    ui.warn('No Freetvbox box found on this network.')
    boxes.filter((found) => !hasFreetvbox(found)).forEach((found) => ui.info(otherLine(found)))
    NOT_FOUND_TIPS.forEach((text) => ui.info(`- ${text}`))
    const host = await askAddress({ui})
    if (host) return uninstallTargetAt({host, ...access})
  }
}

export const uninstallTargetAt = async ({host, probe = probeEveryBox, ...access}) => {
  const found = await probe({host, timeoutMs: PROBE_MS}).catch(() => null)
  return found ? labelBox({found, ...access}) : {host, kind: null}
}

export const labelBoxes = async ({boxes, readBoxes = knownBoxes, ...access}) => {
  if (!boxes.some((found) => found.kind === 'service-mode')) return boxes
  const known = await readBoxes().catch(() => [])
  const isCertain = ({kind, banner}) => kind === 'installed' || Boolean(boxNameIn(banner))
  const anyCertain = boxes.some(isCertain)
  return Promise.all(boxes.map((found) => anyCertain && !isCertain(found) ? {...found, unread: true}
    : labelBox({found, readBoxes: async () => known, ...access})))
}

export const isNewerVersion = (version, than) => {
  const [left, right] = [version, than].map((text) => String(text ?? '').split('.').map(Number))
  if ([...left, ...right].some(Number.isNaN)) return false
  const at = [0, 1, 2].find((index) => (left[index] || 0) !== (right[index] || 0))
  return at !== undefined && (left[at] || 0) > (right[at] || 0)
}

const labelBox = async ({found, readBoxes = knownBoxes, open = openShell, readMac}) => {
  if (found.kind !== 'service-mode') return found
  const {shell, locked} = await signIn({found, open, readBoxes, readMac})
  if (locked) return {...found, locked: true, ...await knownFactsOf({found, readBoxes})}
  if (!shell) return found
  try {
    const {mac, level, installed, phase} = await readUninstallState({shell})
    const facts = {...found, mac: found.mac || mac, freetvbox: installed}
    return phase === UNINSTALL_PHASES.none
      ? facts
      : {...facts, kind: UNFINISHED, uninstall: phase, level}
  } catch {
    return found
  } finally {
    shell.close?.()
  }
}

const knownFactsOf = async ({found, readBoxes}) => {
  const name = boxNameIn(found.banner)
  const boxes = await readBoxes().catch(() => [])
  const isNamed = ({mac}) => name && mac.replaceAll(':', '').toLowerCase().endsWith(name)
  const [only, ...others] = boxes.filter(isNamed)
  return !only || others.length ? {} : {installedFrom: only.installedFrom ?? null,
    isUninstallKnown: Boolean(only.uninstallRequested)}
}

const signIn = async ({found, open, readBoxes, readMac}) => {
  try {
    return {shell: await open({host: found.host, timeoutMs: SIGN_IN_MS,
      passwordFor: passwordForBox({host: found.host, readBoxes, readMac})})}
  } catch (error) {
    return {locked: error.code === 'auth'}
  }
}

const hasFreetvbox = ({kind, freetvbox, banner}) => kind === 'installed' || kind === UNFINISHED ||
  Boolean(freetvbox) || Boolean(boxNameIn(banner))

const pickOne = async ({ui, targets}) => {
  if (!ui.interactive()) throw severalFound()
  ui.info('More than one box has Freetvbox:')
  targets.forEach((found, index) => ui.info(`${index + 1}. ${describeTarget(found)}`))
  for (;;) {
    const choice = parseBoxChoice({count: targets.length,
      answer: await ui.ask('Type the number of the box to uninstall: ')})
    if (choice !== null) return targets[choice]
    ui.warn(`Type a number from 1 to ${targets.length}.`)
  }
}

const askAddress = async ({ui}) => {
  for (;;) {
    const answer = await ui.ask('Press Enter to look again, or type the box address: ')
    if (!answer || HOST.test(answer)) return answer
    ui.warn('That is not an address. Type it as the TV shows it, such as 192.168.1.40.')
  }
}

const describeTarget = ({kind, version, host, mac}) => {
  const name = kind === 'installed' ? `Freetvbox ${version || '(old version)'}`
    : kind === UNFINISHED ? 'a Fetch Mighty with an unfinished uninstall'
      : 'a Fetch Mighty with Freetvbox files'
  return `${name} at ${host}${mac ? ` (MAC ${mac})` : ''}`
}

const otherLine = ({host, locked}) => locked
  ? `${host} asks for a login. If that is the address of the box, type it below.`
  : `The box at ${host} is in Service Mode and has no Freetvbox.`

const unreadLine = ({host}) => `Another device, at ${host}, asks for a login. If that is the box ` +
  'to uninstall, press Ctrl+C, then run this command again with that address.'

const noneFound = () => withAdvice(new Error('No Freetvbox box found on this network.'),
  `${NOT_FOUND_TIPS.join(' ')} Or add the box address to the command.`)

const severalFound = () => withAdvice(new Error('More than one box has Freetvbox.'),
  'Add the address of one box to the command. "freetvbox find" lists them.')
