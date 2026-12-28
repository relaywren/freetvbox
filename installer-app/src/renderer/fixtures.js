import {CONNECTING, findQuestion, LOOKING, reachFailure, secondAddressQuestion,
  SEVERAL_BOXES}
  from '../../../installer/src/reach-words.js'
import {answersFor} from '../../../installer/src/source-choice.js'
import {cameBackOf} from '../../../installer/src/came-back.js'
import {PACKAGES_NOT_UPDATED} from '../../../installer/src/finish-words.js'
import {describeFailure} from '../advice.js'
import {DRIVE_STEPS} from './views.js'

const installSteps = ['Get ready', 'Find the box', 'Confirm', 'Install', 'Done']
const installedSteps = ['Find the box', 'Choose', 'Run', 'Done']
const version = '1.0.0'

const serviceModeBox = {
  kind: 'service-mode', host: '192.168.1.40', network: 'Ethernet', mac: null, action: 'install'
}

const installedBox = {
  kind: 'installed', host: '192.168.1.52', network: 'Wi-Fi', mac: '0C:56:5C:00:00:52',
  version: '0.104.0', action: 'update'
}

const phaseTitles = ['Check the box', 'Copy Freetvbox to the box', 'Restart the box',
  'Set up the recorder', 'Find TV channels', 'Record a 30-second test',
  'Bring in your recordings and settings', 'Restart and check']

const phasesAt = ({done, current, status, ...extra}) => phaseTitles.map((title, index) => {
  if (index < done) return {title, status: 'done'}
  if (index === current) return {title, status, ...extra}
  return {title, status: 'waiting'}
})

const fetchSource = {recordings: 32, series: 14, favourites: 19, hasSettings: true,
  hasParentalLock: true}
const lastInstall = {recordings: 12, savedOn: '21 December 2026, 9:40 pm',
  savedAt: Date.parse('2026-12-21T10:40:00Z'), isOnComputer: false, hasSettings: true, isRest: false}
const olderFile = {name: 'freetvbox-backup-2026-12-14.json', savedOn: '14 December 2026, 8:15 pm',
  savedAt: Date.parse('2026-12-14T09:15:00Z')}
const newerFile = {name: 'freetvbox-backup-2026-12-23.json', savedOn: '23 December 2026, 6:05 pm',
  savedAt: Date.parse('2026-12-23T07:05:00Z')}
const noSources = {lastInstall: null, fetch: null, file: null, isUnread: false, isInstalled: false}
const allSources = {...noSources, lastInstall, fetch: fetchSource}
const twoInstalls = {...allSources, lastInstall: {...lastInstall, earlier: [{id: '202611020915',
  savedOn: '2 November 2026, 8:15 pm', savedAt: Date.parse('2026-11-02T09:15:00Z'),
  isOnComputer: false, hasSettings: true, isRest: false}]}}
const installRun = {screen: 'progress', steps: installSteps, step: 4, version, running: true,
  action: 'install'}

const channelsFound = {secondsInPhase: 200, event: {kind: 'channels', index: 4, done: 3, total: 5,
  channels: ['ABC TV', 'ABC Kids', 'SBS ONE', 'Example TV HD']}}

const notBackWords = 'Switch the box off and on: it then boots with its original settings. ' +
  'Run install again, or "freetvbox doctor" to collect details.'

const failureOf = (error, advice) => {
  const {message, advice: text} = describeFailure(Object.assign(error, {advice}))
  return {error: message, advice: text}
}


const confirmScreen = {
  screen: 'confirm', steps: installSteps, step: 3, version,
  box: serviceModeBox,
  facts: {
    model: 'Fetch Mighty (M616T)', factoryVersion: '1.0.1832', tested: true, tuners: 4,
    freeGb: 812, sizeGb: 931, oldRecordings: 32, canGoBack: true
  },
  sources: allSources, source: 'last-install', answers: {}
}

const emptyDrive = {...confirmScreen, steps: DRIVE_STEPS, step: 4, source: 'fresh',
  facts: {...confirmScreen.facts, freeGb: 931, oldRecordings: 0}, sources: noSources,
  notice: {kind: 'good', title: 'The hard drive is ready.',
    text: 'A test file was written to it and read back.'}}

const acrossOf = ({sources, source, ticks, kept = {brought: false}, done, plan, channels = 34}) =>
  cameBackOf({channels, across: {sources, answers: answersFor({sources, source, ticks}),
    file: {brought: false}, kept, fetch: {
      done: {recordings: 0, notMoved: 0, series: 0, favourites: 0, settings: 0, parental: 0, ...done},
      plan: {series: [], favourites: [], parental: null, ...plan}}}})

const doneScreen = {
  screen: 'done', steps: installSteps, step: 5, version,
  result: {webApp: 'http://192.168.1.41/', remoteLearnt: true, welcomeWaits: true,
    wifiAddress: '192.168.1.41',
    address: '192.168.1.40', channels: 34, autoPicks: [],
    across: acrossOf({sources: {...noSources, fetch: fetchSource}, source: 'fetch',
      done: {recordings: 32, series: 14, favourites: 19, settings: 1, parental: 1}})}
}

const reinstalled = acrossOf({sources: allSources, source: 'last-install',
  kept: {brought: true, settings: true, recordings: 12, favourites: 16, rules: 9}, done: {recordings: 32}})

const drivePhases = ['Check again that the hard drive is empty', 'Set up the hard drive',
  'Write and read a test file']

const driveScreen = {screen: 'empty-drive', steps: DRIVE_STEPS, step: 3, version,
  box: serviceModeBox, driveTicked: true,
  drive: {name: 'WDC WD10EURX-63U, 1 TB', isBig: false, isUnfinished: false}}

const driveProgress = {screen: 'progress', steps: DRIVE_STEPS, step: 3, version, action: 'drive'}

const driveRefused = ({title, text}) => ({screen: 'find-the-box', steps: installSteps, step: 2,
  version, searching: false, boxes: [{...serviceModeBox, problem: 'Can’t use this hard drive'}],
  chosen: serviceModeBox.host,
  notice: {kind: 'error', title, text, hasGuide: true}})

const serviceModeAddress = '10.204.236.90'

const findScreen = {
  screen: 'find-the-box', steps: installSteps, step: 2, version, searching: false, boxes: [],
  chosen: null, address: serviceModeAddress
}

const questionOn = (platform) => ({...findScreen, checking: true, reaching: 'connecting',
  prompt: {id: 4, kind: 'confirm', ...secondAddressQuestion(platform)}})

const cardInWay = {name: 'Ethernet', address: '10.0.0.5', netmask: '255.255.255.0',
  platform: 'win32'}

const reachFailed = (reason, kind = 'error', details = {}) => {
  const {message, advice} = describeFailure(
    reachFailure({...details, reason, host: serviceModeAddress}))
  return {...findScreen, addressNotice: {kind, title: message, text: advice, hasLog: kind === 'error'}}
}

const hiddenFailed = (reason, kind = 'error', details = {}) => {
  const {message, advice} = describeFailure(reachFailure({...details, reason, isHidden: true}))
  return {...findScreen, address: '', isNearby: true, hiddenNotice: {kind, title: message, hasLog: kind === 'error',
    text: advice.replace('Click Connect', 'Click Find it for me')}}
}

const sameBox = {...installedBox, version, action: 'repair'}

const laterSources = {...allSources, isLater: true, isInstalled: true,
  fetch: {...fetchSource, ownFavourites: 12}}

const boxFacts = {signedIn: true, canFinish: true, recordings: 14, kept: {recordings: 12, hasSettings: true},
  sources: laterSources, summary: 'Still on the hard drive: 12 Freetvbox recordings, settings from ' +
    'your last install, 32 Fetch recordings and your Fetch settings.'}

const bringInScreen = {screen: 'bring-in', steps: installedSteps, step: 2, version, box: sameBox,
  chosen: 'bring-in', sources: laterSources, source: 'fresh', answers: {'import-favourites': false}}

const uninstallTitles = ['Check the box', 'Get the box ready', 'Restart the box',
  'Uninstall Freetvbox', 'Start the Fetch software']

const uninstallProgress = ({done, detail}) => ({
  screen: 'progress', steps: installedSteps, step: 3, version, running: true, action: 'uninstall',
  phases: uninstallTitles.map((title, index) => ({title,
    status: index < done ? 'done' : index === done ? 'running' : 'waiting',
    ...(index === done && {detail})}))
})

const uninstalledScreen = ({level, loginDeleted = true, settingsKept = true, filesStay = false}) => ({
  screen: 'uninstalled', steps: installedSteps, step: 5, version, platform: 'darwin',
  folder: '~/.config/freetvbox',
  result: {outcome: 'fetch', level, filesStay, computer: {loginDeleted, artDeleted: true, settingsKept}}
})

export const fixtures = {
  start: {screen: 'start', steps: installSteps, step: 1, version},
  'before-you-start': {screen: 'before-you-start', steps: installSteps, step: 1, version},
  'before-you-start-ticked': {screen: 'before-you-start', steps: installSteps, step: 1, version,
    ownershipTicked: true},
  'service-mode': {screen: 'service-mode', steps: installSteps, step: 1, version},
  'service-mode-numbers': {screen: 'service-mode', steps: installSteps, step: 1, version,
    remote: 'numbers'},
  'service-mode-123': {screen: 'service-mode', steps: installSteps, step: 1, version,
    remote: 'button-123'},
  'find-the-box': {
    screen: 'find-the-box', steps: installSteps, step: 2, version,
    searching: false, boxes: [serviceModeBox, installedBox], chosen: serviceModeBox.host
  },
  'find-unfinished': {
    screen: 'find-the-box', steps: installSteps, step: 2, version, searching: false,
    boxes: ['stopped', 'running', 'waiting'].map((uninstall, index) => ({kind: 'unfinished', uninstall,
      host: `192.168.1.${60 + index}`, network: 'Ethernet', mac: null, action: 'finish'})),
    chosen: '192.168.1.60'
  },
  'no-box': {
    screen: 'find-the-box', steps: installSteps, step: 2, version, searching: false, boxes: [],
    chosen: null, address: '192.168.1.44',
    addressNotice: {kind: 'error', title: 'No reply from `192.168.1.44`.',
      text: 'Check the address on the TV and that the box has its network cable in. ' +
        'Then click Connect again.'}
  },
  'find-searching': {...findScreen, address: '', searching: true},
  'find-nothing': {...findScreen, address: '', platform: 'darwin'},
  'reach-nearby': {...findScreen, address: '', isNearby: true},
  'hidden-question': {...findScreen, address: '', isNearby: true, checking: true, isFinding: true,
    reaching: 'connecting', prompt: {id: 5, kind: 'confirm', ...findQuestion('win32')}},
  'hidden-looking': {...findScreen, address: '', isNearby: true, checking: true, isFinding: true,
    reaching: 'connecting', connecting: LOOKING},
  'hidden-no-reply': hiddenFailed('hidden-no-reply'),
  'hidden-not-here': {...hiddenFailed('hidden-not-here'), isNearby: false},
  'hidden-in-use': hiddenFailed('address-in-use'),
  'hidden-vpn': hiddenFailed('vpn'),
  'hidden-wide': hiddenFailed('wide-network', 'error', cardInWay),
  'hidden-own-address': hiddenFailed('own-address', 'error', {...cardInWay, address: '10.0.0.88'}),
  'hidden-cancelled': hiddenFailed('cancelled', 'plain'),
  'hidden-two-boxes': {...findScreen, address: '', chosen: '192.168.1.57', boxes: [
    {...serviceModeBox, host: '192.168.1.57', mac: '0c:56:5c:00:1a:2b'},
    {...serviceModeBox, host: '192.168.1.58', mac: '0c:56:5c:00:3c:4d'}],
  notice: {kind: 'plain', title: SEVERAL_BOXES.message, text: SEVERAL_BOXES.advice}},
  'reach-another': {...findScreen, address: '', boxes: [serviceModeBox, installedBox], chosen: serviceModeBox.host,
    isAddressOpen: true},
  'reach-leftover': {...findScreen, address: '', boxes: [serviceModeBox],
    chosen: serviceModeBox.host, leftoverAddress: '10.204.236.91', platform: 'win32'},
  'reach-question': questionOn('darwin'),
  'reach-question-windows': questionOn('win32'),
  'reach-connecting': {...findScreen, checking: true, reaching: 'connecting', connecting: CONNECTING,
    isNearby: true},
  'reach-cancelling': {...findScreen, checking: true, reaching: 'cancelling', isNearby: true},
  'reach-stopped': {...findScreen, addressNotice: {kind: 'plain',
    title: 'You cancelled the connection. The network change is undone.',
    text: 'Click Connect to try again.'}},
  'find-checking': {screen: 'find-the-box', steps: installSteps, step: 2, version, checking: true,
    boxes: [serviceModeBox, installedBox], chosen: serviceModeBox.host},
  'reach-cancelled': reachFailed('cancelled', 'plain'),
  'reach-no-reply': reachFailed('no-reply'),
  'reach-not-here': reachFailed('not-here'),
  'reach-no-lease': reachFailed('no-lease'),
  'reach-overlaps': reachFailed('overlaps'),
  'reach-own-address': reachFailed('own-address', 'error', {...cardInWay, address: '10.0.0.77'}),
  'reach-other-card': reachFailed('other-card', 'error', {...cardInWay, isConnected: true}),
  'reach-address-taken': reachFailed('address-taken', 'error', cardInWay),
  'reach-refused': reachFailed('refused'),
  confirm: confirmScreen,
  'confirm-two-installs': {...confirmScreen, sources: twoInstalls},
  'confirm-earlier-install': {...confirmScreen, sources: twoInstalls, source: 'earlier-202611020915'},
  'confirm-fetch': {...confirmScreen, source: 'fetch'},
  'confirm-fetch-no-lock': {...confirmScreen, source: 'fetch', answers: {'import-parental': false}},
  'confirm-no-file': {...confirmScreen, source: 'file'},
  'confirm-file': {...confirmScreen, source: 'file', sources: {...allSources, file: newerFile}},
  'confirm-file-older': {...confirmScreen, source: 'file',
    sources: {...allSources, file: olderFile}},
  'confirm-fresh': {...confirmScreen, source: 'fresh'},
  'confirm-computer': {...confirmScreen,
    sources: {...allSources, lastInstall: {...lastInstall, recordings: 0, isOnComputer: true}}},
  'confirm-computer-fresh': {...confirmScreen, source: 'fresh',
    sources: {...allSources, lastInstall: {...lastInstall, recordings: 0, isOnComputer: true}}},
  'confirm-first': {...confirmScreen, source: 'fetch', sources: {...noSources, fetch: fetchSource}},
  'confirm-first-file': {...confirmScreen, source: 'file',
    sources: {...noSources, fetch: fetchSource, file: newerFile}},
  'confirm-unread': {...confirmScreen, source: 'fresh', sources: {...noSources, isUnread: true}},
  'confirm-phoenix': {...confirmScreen, facts: {...confirmScreen.facts,
    phoenixNotice: 'PhoenixDVR files are on the hard drive. The install leaves them there. ' +
      'Keep the PhoenixDVR USB stick out of the box.'}},
  'confirm-no-return': {...confirmScreen, facts: {...confirmScreen.facts, canGoBack: false}},
  'confirm-going-back': {...confirmScreen, goingBack: true},
  'back-to-fetch': {screen: 'back-to-fetch', steps: installSteps, step: 3, version},
  'drive-reading': {screen: 'find-the-box', steps: installSteps, step: 2, version, checking: true,
    boxes: [serviceModeBox], chosen: serviceModeBox.host,
    connecting: 'Reading the hard drive to check that it\'s empty. This takes a few minutes.'},
  'empty-drive': driveScreen,
  'empty-drive-big': {...driveScreen, driveTicked: false,
    drive: {...driveScreen.drive, name: 'WDC WD20EURX-64H, 2 TB', isBig: true}},
  'empty-drive-unfinished': {...driveScreen, driveTicked: false,
    drive: {...driveScreen.drive, isUnfinished: true}},
  'drive-not-empty': driveRefused({title: 'The hard drive in this box isn\'t empty, and the ' +
    'installer can\'t use it as it is.',
    text: 'Freetvbox never erases a drive with something on it. If it\'s the drive that came ' +
      'with the box, don\'t wipe it: start a discussion on GitHub. If it\'s another drive, keep ' +
      'what you want from it, then wipe all of it on a computer. A quick format or deleted ' +
      'partitions leave old data behind, so they aren\'t enough.'}),
  'drive-progress': {...driveProgress, running: true, phases: drivePhases.map((title, index) =>
    ({title, status: ['done', 'running', 'waiting'][index]}))},
  'drive-failed': {...driveProgress, failed: true, phases: drivePhases.map((title, index) =>
    ({title, status: ['done', 'failed', 'waiting'][index], ...(index === 1 && {
      error: 'The hard drive couldn\'t be formatted.', advice: 'The drive isn\'t ready yet. ' +
        'Switch the box off and on at the wall and put it in Service Mode again. Then click ' +
        'Search again.'})}))},
  'drive-ready': emptyDrive,
  'drive-ready-file': {...emptyDrive, notice: null, source: 'file',
    sources: {...noSources, file: newerFile}},
  'phoenix-stick': {
    screen: 'find-the-box', steps: installSteps, step: 2, version, checking: true,
    searching: false, boxes: [serviceModeBox], chosen: serviceModeBox.host,
    prompt: {id: 1, kind: 'confirm', title: 'Take the PhoenixDVR USB stick out',
      detail: 'With this stick in the box, PhoenixDVR starts at the next restart, and the ' +
        'install can\'t finish. Choose Stop, take the stick out, then try again. If this is ' +
        'not a PhoenixDVR stick, choose Install anyway.',
      yesLabel: 'Install anyway', noLabel: 'Stop', cautious: true,
      warning: true}
  },
  'confirm-full': {...confirmScreen, source: 'fetch',
    facts: {...confirmScreen.facts, tested: false, trial: true}},
  ownership: {...confirmScreen, ownershipOpen: true},
  'ownership-ticked': {...confirmScreen, ownershipOpen: true, ownershipTicked: true},
  'progress-copy': {...installRun, phases: phasesAt({done: 1, current: 1, status: 'running'}),
    live: {secondsInPhase: 22, event: {index: 1, number: 9, files: 34, bytes: 9400000, total: 17100000,
      file: '/tmp/sda1/freetvbox/freetvbox-games/pictures/racer/coast-road.kit'}}},
  'progress-restart': {...installRun, phases: phasesAt({done: 2, current: 2, status: 'running',
    detail: 'The TV goes black for a bit, then the picture comes back'}),
  live: {secondsInPhase: 34, quietSeconds: 34}},
  'progress-recorder': {...installRun, phases: phasesAt({done: 3, current: 3, status: 'running',
    detail: 'Downloading the recorder'}), live: {secondsInPhase: 135, quietSeconds: 41}},
  'progress-slow': {...installRun, isSlow: true, phases: phasesAt({done: 7, current: 7,
    status: 'running', detail: 'The TV goes black for a bit, then the picture comes back'}),
  live: {secondsInPhase: 170, quietSeconds: 170}},
  'progress-running': {...installRun, musicAudible: true,
    phases: phasesAt({done: 4, current: 4, status: 'running'}), live: channelsFound},
  'progress-muted': {...installRun, musicAudible: false,
    phases: phasesAt({done: 4, current: 4, status: 'running'}), live: {secondsInPhase: 60,
      event: {kind: 'signal-search', index: 4, checked: 12, total: 32, found: 3}}},
  'progress-steps': {...installRun, showSteps: true, musicAudible: true,
    phases: phasesAt({done: 4, current: 4, status: 'running'}), live: channelsFound},
  progress: {
    screen: 'progress', steps: installSteps, step: 4, version, failed: true, action: 'install',
    phases: phasesAt({done: 4, current: 4, status: 'failed',
      error: 'No TV signal on any frequency.',
      advice: 'Check that the aerial cable is in the RF IN socket on the back of the box. ' +
        'Then click Try again.'})
  },
  'progress-stopped-restart': {screen: 'progress', steps: installSteps, step: 4, version, failed: true,
    action: 'install', phases: phasesAt({done: 2, current: 2, status: 'failed',
      ...failureOf(new Error('The box did not come back within 6 minutes.'), notBackWords)})},
  'progress-stopped-import': {screen: 'progress', steps: installSteps, step: 4, version, failed: true,
    action: 'install', phases: phasesAt({done: 6, current: 6, status: 'failed',
      error: 'The box closed the connection.', advice: 'Click Try again.'})},
  'progress-stopped-check': {screen: 'progress', steps: installSteps, step: 4, version, failed: true,
    action: 'install', phases: phasesAt({done: 0, current: 0, status: 'failed',
      error: 'The backup file from last time can\'t be read: `freetvbox-backup-2026-12-14.json`.',
      advice: 'Put it back in `/Users/jo/Documents`, then click Try again.'})},
  'progress-stopped-trial': {screen: 'progress', steps: installSteps, step: 4, version, failed: true,
    action: 'install', trial: 'reverted', phases: phasesAt({done: 5, current: 5, status: 'failed',
      error: 'The trial on factory version 1.0.1790 failed: The test recording has no TV data.',
      advice: 'The box restarts in Service Mode with the Fetch software. The installer removed its ' +
        'own files; the Fetch files are untouched.'})},
  'unfinished-install': {screen: 'unfinished-install', steps: installSteps, step: 3, version,
    box: {...installedBox, version, unfinished: {action: 'install', answers: {}}}},
  'unfinished-install-service-mode': {screen: 'unfinished-install', steps: installSteps, step: 3,
    version, box: {...serviceModeBox, unfinished: {action: 'install', answers: {}}}},
  'find-unfinished-install': {screen: 'find-the-box', steps: installSteps, step: 2, version,
    boxes: [{...serviceModeBox, unfinished: {action: 'install', answers: {}}}, installedBox],
    chosen: serviceModeBox.host},
  'pairing-code': {
    screen: 'progress', steps: installedSteps, step: 3, version, running: true, action: 'update',
    phases: phasesAt({done: 0, current: 0, status: 'running'}),
    prompt: {id: 2, kind: 'text', code: true, title: 'Type the code from the TV',
      detail: 'It has six digits. Then press OK on the remote.', yesLabel: 'Pair with the box',
      noLabel: 'Cancel'}
  },
  'pairing-code-again': {
    screen: 'progress', steps: installedSteps, step: 3, version, running: true, action: 'update',
    phases: phasesAt({done: 0, current: 0, status: 'running'}),
    prompt: {id: 3, kind: 'text', code: true, title: 'That code isn’t right. Try again.',
      detail: 'It has six digits. Then press OK on the remote.', yesLabel: 'Pair with the box',
      noLabel: 'Cancel'}
  },
  done: {...doneScreen, result: {...doneScreen.result,
    autoPicks: [{label: 'Fetch favourite 8', picked: '3 SBS ONE HD'}]}},
  'done-first': doneScreen,
  'done-weak': {...doneScreen, result: {...doneScreen.result,
    weakNotice: 'SBS has a weak signal, so its 4 channels were skipped. After you fix the ' +
      'aerial, choose Settings › Channels › Add channels › Scan for ' +
        'channels on the TV.'}},
  'done-setup': {...doneScreen, result: {...doneScreen.result, remoteLearnt: false,
    across: acrossOf({sources: noSources, source: 'fresh'})}},
  'done-repair': {...doneScreen, steps: installedSteps, step: 4, action: 'repair', box: sameBox,
    result: {...doneScreen.result, across: null}},
  'done-repair-offline': {...doneScreen, steps: installedSteps, step: 4, action: 'repair', box: sameBox,
    result: {...doneScreen.result, across: null, packagesNotice: PACKAGES_NOT_UPDATED}},
  'done-update': {...doneScreen, steps: installedSteps, step: 4, action: 'update', box: installedBox,
    result: {...doneScreen.result, across: null}},
  'done-reinstall': {...doneScreen, result: {...doneScreen.result, across: reinstalled}},
  'done-reinstall-missing': {...doneScreen, result: {...doneScreen.result,
    across: acrossOf({sources: allSources, source: 'fetch',
      ticks: {'restore-recordings': false},
      done: {recordings: 32, series: 13, favourites: 17, settings: 1, parental: 1},
      plan: {series: [{name: 'Harbour Street', reason: 'no-channel'}],
        favourites: [{channel: null}, {channel: null}]}})}},
  installed: {
    screen: 'installed', steps: installedSteps, step: 2, version,
    box: installedBox, chosen: 'keep', boxFacts
  },
  'installed-silent': {
    screen: 'installed', steps: installedSteps, step: 2, version,
    box: {...installedBox, isSilent: true}, chosen: 'keep', boxFacts
  },
  'installed-reading': {
    screen: 'installed', steps: installedSteps, step: 2, version, checking: true,
    box: installedBox, chosen: 'bring-in', boxFacts
  },
  'installed-same': {
    screen: 'installed', steps: installedSteps, step: 2, version,
    box: sameBox, chosen: 'keep', boxFacts
  },
  'installed-nothing-left': {
    screen: 'installed', steps: installedSteps, step: 2, version, box: sameBox, chosen: 'keep',
    boxFacts: {...boxFacts, sources: {...noSources, isLater: true, isInstalled: true}, summary: null}
  },
  'installed-new-computer': {
    screen: 'installed', steps: installedSteps, step: 2, version, box: sameBox, chosen: 'bring-in',
    boxFacts: {signedIn: false, recordings: null, sources: null, summary: null}
  },
  'installed-unread': {
    screen: 'installed', steps: installedSteps, step: 2, version, box: sameBox, chosen: 'keep',
    boxFacts: {...boxFacts, sources: null, summary: null}
  },
  'installed-newer': {
    screen: 'installed', steps: installedSteps, step: 2, version,
    box: {...installedBox, version: '1.1.0', action: 'newer'}, chosen: 'keep', boxFacts
  },
  'installed-newer-uninstall': {
    screen: 'installed', steps: installedSteps, step: 2, version,
    box: {...installedBox, version: '1.1.0', action: 'newer'}, chosen: 'uninstall', boxFacts
  },
  'bring-in': bringInScreen,
  'bring-in-last': {...bringInScreen, source: 'last-install'},
  'bring-in-fetch': {...bringInScreen, source: 'fetch'},
  'bring-in-rest': {...bringInScreen, source: 'last-install', sources: {...laterSources, fetch: null,
    lastInstall: {...lastInstall, recordings: 0, isRest: true}}},
  'bring-in-deleting': {...bringInScreen, checking: true},
  'progress-bring-in': {
    screen: 'progress', steps: installedSteps, step: 3, version, chosen: 'bring-in', box: sameBox, running: true, action: 'bring-in',
    phases: [{title: 'Check the box', status: 'done'},
      {title: 'Bring in your recordings and settings', status: 'running'},
      {title: 'Finish', status: 'waiting'}],
    live: {secondsInPhase: 12, event: {kind: 'import', index: 1, done: 6, total: 32}}
  },
  'bring-in-done': {
    screen: 'bring-in-done', steps: installedSteps, step: 4, version, action: 'bring-in',
    result: {across: acrossOf({sources: laterSources, source: 'fresh', channels: null,
      kept: {brought: true, settings: false, recordings: 12}, done: {recordings: 32}})}
  },
  'bring-in-failed': {
    screen: 'progress', steps: installedSteps, step: 3, version, chosen: 'bring-in', box: sameBox,
    action: 'bring-in', failed: true,
    phases: [{title: 'Check the box', status: 'done'},
      {title: 'Bring in your recordings and settings', status: 'failed',
        error: 'The box closed the connection.', advice: 'Click Try again.'},
      {title: 'Finish', status: 'waiting'}]
  },
  'uninstall-confirm': {
    screen: 'uninstall-confirm', steps: installedSteps, step: 2, version, box: installedBox,
    keep: true, boxFacts
  },
  'uninstall-confirm-paired': {
    screen: 'uninstall-confirm', steps: installedSteps, step: 2, version, box: installedBox,
    keep: true, boxFacts: {...boxFacts, canFinish: false, installedFrom: 'Lounge-iMac'}
  },
  'uninstall-running': uninstallProgress({done: 3, detail: 'Putting Fetch recordings back'}),
  'uninstall-failed': {...uninstallProgress({done: 0}), running: false, failed: true,
    phases: uninstallTitles.map((title, index) => index
      ? {title, status: 'waiting'}
      : {title, status: 'failed', error: 'No Freetvbox box answered at `192.168.1.52`.',
        advice: 'Check that the box is on, that the address is right, and that this computer is ' +
          'on the same network.'})},
  'uninstall-failed-delete': {...uninstallProgress({done: 1}), running: false, failed: true,
    lastRun: {action: 'uninstall', keep: false},
    phases: uninstallTitles.map((title, index) => ({title,
      status: ['done', 'failed'][index] ?? 'waiting', ...(index === 1 && {
        error: 'The new boot files do not parse on the box.', advice: 'Click Try again.'})}))},
  'find-freetvbox': {
    screen: 'find-the-box', steps: installedSteps, step: 1, version, flow: 'manage',
    searching: false, chosen: installedBox.host,
    boxes: [installedBox, {...installedBox, host: '192.168.1.57', network: 'Ethernet'}]
  },
  'find-locked': {
    screen: 'find-the-box', steps: installedSteps, step: 1, version, flow: 'manage',
    searching: false, chosen: '192.168.1.60',
    boxes: [{kind: 'locked', host: '192.168.1.60', network: 'Ethernet', mac: null, action: 'locked',
      installedFrom: null, isUninstallKnown: false}]
  },
  'find-locked-uninstall': {
    screen: 'find-the-box', steps: installedSteps, step: 1, version, flow: 'manage',
    searching: false, chosen: '192.168.1.60',
    boxes: [{kind: 'locked', host: '192.168.1.60', network: 'Ethernet', mac: null, action: 'locked',
      installedFrom: 'Lounge-iMac', isUninstallKnown: true}]
  },
  'find-none': {
    screen: 'find-the-box', steps: installedSteps, step: 1, version, flow: 'manage',
    searching: false, boxes: [], chosen: null, cleaned: true,
    notice: {kind: 'plain', title: 'No box with Freetvbox on this network.',
      text: 'Check that the box is on. If the TV shows “Uninstall stopped”, plug a network cable ' +
        'into the box, then click Search again. If the TV shows the Fetch software, Freetvbox is ' +
        'already gone.'}
  },
  unfinished: {
    screen: 'unfinished', steps: installedSteps, step: 2, version,
    box: {...installedBox, host: '192.168.1.60', network: 'Ethernet', kind: 'unfinished',
      uninstall: 'stopped', level: 'a', action: 'finish'}
  },
  'unfinished-reason': {
    screen: 'unfinished', steps: installedSteps, step: 2, version,
    box: {...installedBox, host: '192.168.1.60', network: 'Ethernet', kind: 'unfinished',
      uninstall: 'stopped', level: 'a', action: 'finish'},
    notice: {kind: 'error', title: 'The box stopped the uninstall.',
      text: 'Files couldn\'t be deleted from `/tmp/sda1/freetvbox/alpine`.'}
  },
  uninstalled: uninstalledScreen({level: 'a'}),
  'uninstalled-deleted': uninstalledScreen({level: 'b', settingsKept: false}),
  'uninstalled-windows': {...uninstalledScreen({level: 'a'}), platform: 'win32',
    folder: 'C:\\Users\\Bartholomew Featherstonehaugh-Cholmondeley\\.config\\freetvbox'},
  'uninstalled-files-stay': uninstalledScreen({level: 'b', settingsKept: false, filesStay: true}),
  'uninstalled-unseen': uninstalledScreen({level: 'b', settingsKept: false, filesStay: null}),
  'uninstalled-login-left': uninstalledScreen({level: 'a', loginDeleted: false}),
  'no-reply': {screen: 'no-reply', steps: installedSteps, step: 3, version, box: installedBox},
  'no-reply-paired': {screen: 'no-reply', steps: installedSteps, step: 3, version,
    box: installedBox, boxFacts: {...boxFacts, canFinish: false, installedFrom: 'Lounge-iMac'}},
  'no-reply-stopped': {screen: 'no-reply', steps: installedSteps, step: 3, version,
    box: installedBox, isWaitStopped: true},
  'no-reply-checking': {
    screen: 'no-reply', steps: installedSteps, step: 3, version, box: installedBox, checking: true
  }
}
