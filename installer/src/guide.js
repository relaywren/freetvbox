import net from 'node:net'
import {tvStep} from './finish-words.js'
import {DARK_TV, macEnd, NEARBY_BOX} from './reach-words.js'
import {tellLogFile} from './reach-terminal.js'
import {DANGER, REMOTE_QUESTION, REMOTES, SERVICE_SCREEN, STAYS_BLACK, TRY_AGAIN_LINE}
  from './service-mode-words.js'

export const PLUG_IN_STEPS = [
  'Run a network cable from the port labelled INTERNET on the box to a LAN port on your router. ' +
    'Wi-Fi doesn\'t work in Service Mode.',
  'Check that the TV aerial cable is in the box.',
  'Turn on the TV and choose the input for the box.',
]

export const serviceModeSteps = (remote) => [
  'Switch the box off and on at the wall.',
  'Wait for "Welcome to Fetch" on the TV. You then have 14 seconds for the keys.',
  ...remote.steps,
  `The box restarts, and the TV shows the ${SERVICE_SCREEN}, in Chinese. ${STAYS_BLACK}`,
]

export const EARLIER_INSTALL_STEP = 'Check this network for a box from an earlier install'

const ADDRESS_PLACE = 'The IP address is at the top right of the Service Mode screen.'

const FIND_WORD = 'find'

const BLACK_TV_LINE = `${DARK_TV.title} Type "${FIND_WORD}" and the installer looks for the box.`

export const NOT_FOUND_TIPS = [
  'Check that the network cable goes from the box to your router, and that this computer is ' +
    'on the same home network (Wi-Fi is fine).',
  'Service Mode can take a minute to start after the box restarts.',
  'If the TV shows the normal Fetch screens, the button presses were too slow; start again.',
]

export const showServiceModeSteps = (ui, remote = null) => {
  ui.title('Plug in the box')
  numbered(PLUG_IN_STEPS).forEach((text) => ui.info(text))
  for (const shown of remote ? [remote] : REMOTES) {
    ui.title(`Put the box in Service Mode${remote ? '' : ` (${remoteWords(shown)})`}`)
    numbered(serviceModeSteps(shown)).forEach((text) => ui.info(text))
  }
  ui.line()
  ui.warn(plainQuotes(DANGER.title))
  ui.info(plainQuotes(DANGER.text))
  ui.line()
  ui.info(TRY_AGAIN_LINE)
  ui.line()
}

const askForRemote = async (ui) => {
  if (!ui.interactive()) return null
  return REMOTES[await ui.choose(REMOTE_QUESTION, REMOTES.map(({title}) => title), 0)]
}

const remoteWords = ({title}) => title.replace('It has', 'remote with')

const numbered = (steps) => steps.map((text, index) => `${index + 1}. ${text}`)

const plainQuotes = (text) => text.replaceAll('’', '\'')

export const chooseBox = async ({ui, find, hasUnreachedBox = async () => false,
  findHidden = async () => []}) => {
  showServiceModeSteps(ui, await askForRemote(ui))
  await ui.pause(`Press Enter when the TV shows the ${SERVICE_SCREEN}, or stays black.`)
  for (let searches = 1; ; searches += 1) {
    const boxes = uniqueBoxes(await ui.step(EARLIER_INSTALL_STEP, () => find()))
    if (boxes.length === 1) {
      ui.info(`Found ${describeBox(boxes[0])}`)
      return boxes[0].host
    }
    if (boxes.length > 1) return pickOne({ui, boxes})
    const isNear = await hasUnreachedBox({boxes}).catch(() => false)
    if (!ui.interactive()) {
      if (!isNear || !ui.canAnswer()) throw noBoxFound()
      return pickOne({ui, boxes: await findHidden()})
    }
    if (isNear) ui.info(NEARBY_BOX.message)
    if (searches > 1) NOT_FOUND_TIPS.forEach((text) => ui.info(`- ${text}`))
    ui.info(ADDRESS_PLACE)
    ui.info(BLACK_TV_LINE)
    const typed = await askForAddress(ui)
    if (typed === FIND_WORD) {
      const hidden = await tryHidden({ui, findHidden})
      if (hidden.length) return pickOne({ui, boxes: hidden})
    } else if (typed) return typed
  }
}

export const describeBox = (found) => {
  if (found.kind !== 'installed') {
    return `${found.host}: Fetch box in Service Mode, ready to install${
      found.mac ? ` (MAC ends in ${macEnd(found.mac)})` : ''}`
  }
  const name = found.version ? `Freetvbox ${found.version}` : 'Freetvbox'
  const state = found.isSilent ? 'installed, but nothing shows on the TV' : 'already installed'
  return `${found.host}: ${name} ${state} (install again to repair or update)`
}

export const uniqueBoxes = (boxes) => boxes.filter((found, index) =>
  !found.mac || boxes.findIndex((other) => other.mac === found.mac) === index)

export const parseBoxChoice = ({answer, count}) => {
  const number = Number(String(answer ?? '').trim())
  return Number.isInteger(number) && number >= 1 && number <= count ? number - 1 : null
}

export const finishSteps = ({address, remoteLearnt = true, welcomeWaits = false,
  isOnWifi = false}) => [
  ['On the TV', tvStep({remoteLearnt, welcomeWaits})],
  ['On your phone', `Open http://${address}/ to record, browse the guide or use your phone as a ` +
    'remote. The page asks for a six-digit code from the TV.'],
  ['The network cable', isOnWifi
    ? 'The box is on Wi-Fi now, so you can unplug the cable.'
    : 'Leave it in, because the box isn\'t on Wi-Fi. To change that, choose Settings › Network › ' +
      'Wi-Fi on the TV.'],
]

const tryHidden = ({ui, findHidden}) => findHidden().catch((error) => {
  if (error.code === 'stopped' || !error.advice) throw error
  ui.warn(error.message)
  ui.info(error.advice)
  tellLogFile(ui)
  return []
})

const askForAddress = async (ui) => {
  for (;;) {
    const answer = await ui.ask('Type the IP address from the TV, or press Enter to look again: ')
    if (!answer || net.isIPv4(answer)) return answer
    if (answer.toLowerCase() === FIND_WORD) return FIND_WORD
    ui.warn(`"${answer}" is not an IP address. Type the four numbers from the TV, with dots.`)
  }
}

const pickOne = async ({ui, boxes}) => {
  if (boxes.length === 1) return boxes[0].host
  if (!ui.interactive()) throw severalBoxes()
  ui.info('More than one box found:')
  boxes.forEach((found, index) => ui.info(`${index + 1}. ${describeBox(found)}`))
  for (;;) {
    const choice = parseBoxChoice({answer: await ui.ask('Type the number of the box to use: '),
      count: boxes.length})
    if (choice !== null) return boxes[choice].host
    ui.warn(`Type a number from 1 to ${boxes.length}.`)
  }
}

const noBoxFound = () => Object.assign(new Error('No Fetch box found on this network.'), {
  advice: 'Put the box in Service Mode, then run "freetvbox install <address shown on the TV>".'})

const severalBoxes = () => Object.assign(new Error('More than one box found.'), {
  advice: 'Run "freetvbox install <address>" with the one you want.'})
