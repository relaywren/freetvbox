import fs from 'node:fs/promises'
import path from 'node:path'
import {openShell} from './telnet.js'
import * as box from './box.js'
import {installedMemconfig, stripOurTokens, validateOriginal, fallbackAddressOf, hasOurTokens}
  from './memconfig.js'
import {randomPassword, sha512Crypt} from './passwords.js'
import {loadBoxState, saveBoxState, boxDirectory, knownBoxes} from './state.js'
import {openSshShell, knownHostsFileFor} from './ssh.js'
import {isSavedBox, openSilentBox, waitForSilentBox} from './silent-box.js'
import {allowRestarts, forgetOldVersionCommand, forgetTrialCommand, holdRestarts}
  from './restart-hold.js'
import {clearStageCommand, placeStageCommand, stagedPath} from './staged-files.js'
import {findBoxes, freetvboxdStatus, localSubnets} from './discover.js'
import {loadPayload, receiverOf, updatesPossible, cleanRebootCommand, goodBootCopyCommand} from './payload.js'
import {withAdvice} from './ui.js'
import * as tvh from './tvheadend.js'
import {bootstrapAlpine, requireInternet} from './alpine.js'
import {frequencyPlan} from './regions.js'
import {installVoiceKit} from './voice-kit.js'
import {installGameArt} from './game-art.js'
import {copyFiles, createCopy} from './fast-copy.js'
import {installWelcomeVideo} from './welcome-video.js'
import {snapshotFetchData} from './fetch-import.js'
import {readFetchTimezone} from './fetch-settings.js'
import {boxAdminLogin} from './admin-login.js'
import {showLoginReport} from './login-report.js'
import {neighbourMac, passwordForBox} from './box-login.js'
import {pairComputer} from './computer-pairing.js'
import {findSignals, readSignal, readTogether} from './weak-channels.js'
import {showProgress} from './search-progress.js'
import {ensureSshKey} from './ssh-key.js'
import {assessCompatibility, readIdentity, saveTrialResult, removeTrialFilesCommand}
  from './compat-check.js'
import {boxLogLines} from './log-lines.js'
import {redactSecrets} from './redact.js'
import {checkIdentity, stopReason, trialRecordingProblem, trialFailureMessage} from './compat.js'
import {compatFiles} from './payload.js'
import {askBoxWith, readPlayerAt, remotePart, trialTvProblem, tryTv} from './trial-tv.js'
import {tidyComputerCopies} from './kept.js'
import {askSources} from './ask-sources.js'
import {bringAcross} from './bring-across.js'
import {installSourcesOn} from './install-choices.js'
import {showBootSplash, splashShown, BOOT_SPLASH_FILE} from './boot-splash.js'
import {makeFailureReport, remoteCommand, saveFailureReport} from './failure-report.js'
import {copyDiskMessage} from './disk-message.js'
import {chooseSource, saveUpdateSource} from './kit-source.js'
import {holdTvDuring} from './install-hold.js'
import {showOwnership} from './ownership.js'
import {requireSameBox} from './same-box.js'
import {nameComputerCommand} from './computer-name.js'
import {usualMinutes} from './phases.js'
import {forgetUnfinishedInstall} from './unfinished-install.js'
import {rememberWifiMac} from './wifi-proof.js'
import {findPhoenixSigns, phoenixNotice, requireStickOut} from './phoenix-dvr.js'
import {DRIVE_GUIDE, agreeInTerminal, inspectDrive, setUpDrive} from './drive-setup.js'

export const install = async ({host, mac: expected = null, ui, options = {}, connect = connectToBox,
  look = checkBox, readPayload = loadPayload, fetchImpl = fetch}) => {
  const payload = await readPayload()
  const shell = await ui.step(`Connect to the box at ${host}`, async () => {
    const opened = await connect({host, ui, waitSeconds: RESTART_SECONDS})
    if (opened.isSilent) await holdRestarts({shell: opened, onWait: () => ui.info(RESTARTING)})
    return opened
  })
  return keepBoxGoing({shell, work: (restarts) => installOver({host, expected, ui, options, look,
    payload, fetchImpl, shell, restarts})})
}

export const RESTARTING = 'The box is restarting. This can take a few minutes.'
const RESTART_SECONDS = 240

const keepBoxGoing = async ({shell, work}) => {
  const restarts = {areHeld: Boolean(shell.isSilent)}
  const letGo = () => restarts.areHeld && allowRestarts({shell})
  try {
    const result = await work(restarts)
    await letGo()
    return result
  } catch (error) {
    await letGo()
    throw error
  }
}

const installOver = async ({host, expected, ui, options, look, payload, fetchImpl, shell,
  restarts}) => {
  const facts = await ui.step('Check the box', async () => {
    const seen = await look({shell, onReadingDrive: () => ui.info(READING_DRIVE)})
    requireSameBox({expected, mac: seen.mac})
    return seen
  }).catch((error) => {
    shell.close?.()
    throw error
  })
  const assessment = await assessCompatibility({shell, facts, ui, compat: compatFiles(payload),
    options})
  if (['symbols', 'library'].includes(assessment.decision.reason)) {
    const file = await reportFailure({shell, ui, assessment, failedPart: 'the library check',
      reason: stopReason(assessment)})
    if (file) ui.info(`The report is saved in ${file}.`)
    shell.close?.()
  }
  requireInstallable(assessment)
  await requireStickOut({signs: facts.phoenix, ui, ignore: options.ignorePhoenixStick})
    .catch((error) => {
      shell.close?.()
      throw error
    })
  await requireInternet({shell, ui, storage: facts.storage, payload, fetchImpl,
    ignore: options.skipInternetCheck}).catch((error) => {
    shell.close?.()
    throw error
  })
  if (facts.storage.drive) {
    const agreed = await prepareDrive({shell, ui, facts}).catch((error) => {
      shell.close?.()
      throw error
    })
    if (!agreed) {
      shell.close?.()
      return {cancelled: true}
    }
  }
  const trial = assessment.decision.verdict === 'install-trial' ||
    (assessment.decision.verdict === 'install' && process.env.FREETVBOX_TRIAL === '1')
  showPlan({ui, facts, payload, assessment})
  const chosen = await chosenSources({shell, ui, facts, options}).catch((error) => {
    shell.close?.()
    throw error
  })
  if (!await ui.confirm('Install Freetvbox on this box?')) {
    shell.close()
    return {cancelled: true}
  }
  return holdTvDuring({shell, work: (tvHold) => installConfirmed({host, ui, options, payload,
    shell, facts, assessment, trial, tvHold, chosen, restarts})})
}

export const chosenSources = async ({shell, ui, facts, options}) => {
  if (options.chosen !== undefined) return options.chosen
  const found = await ui.step('Read the recordings and settings on the hard drive',
    () => installSourcesOn({shell, mac: facts.mac}))
  const sources = {...found, isInstalled: Boolean(facts.installed),
    ...(options.skipImport && {fetch: null})}
  if (found.isUnread) ui.warn('Some recordings or settings on the hard drive couldn\'t be read. ' +
    'They stay where they are.')
  return askSources({ui, sources, backup: options.backup})
}

export const READING_DRIVE = 'Reading the hard drive to check that it\'s empty. This takes a few ' +
  'minutes.'

export const prepareDrive = async ({shell, ui, facts, agree = agreeInTerminal,
  prepare = setUpDrive}) => {
  const {drive} = facts.storage
  if (await agree({ui, drive}) !== true) return false
  await prepare({shell, ui, drive})
  const storage = await box.checkStorage(shell)
  if (!storage.ok) throw storageProblem({storage, phoenix: null})
  facts.storage = storage
  ui.info(`The hard drive is ready: ${storage.freeGb.toFixed(0)} GB free.`)
  return true
}

const installConfirmed = async ({host, ui, options, payload, shell, facts, assessment, trial,
  tvHold, chosen, restarts}) => {
  const secrets = await ui.step('Save the box details and logins on this computer',
    () => prepareSecrets({facts}))
  if (facts.legacyHome) {
    await ui.step('Copy settings from the old mighty folder', () => adoptLegacyHome({shell}))
  }
  await ui.step('Back up the boot settings on the box', () => backUpOnBox({shell, facts}))
  await ui.step('Save a copy of the Fetch settings on the box', () => snapshotFetchData({shell}))
  await ui.step('Copy Freetvbox to the box', async () => {
    await uploadPayload({shell, payload, facts, secrets, ui})
    await shell.run(nameComputerCommand({dataDir: dataDirOf(facts)}))
    await tvHold.hold()
  })
  await ui.step('Set the Freetvbox start-up picture', () => setStartUpPicture({shell, facts, ui}))
  const needsCommit = await ui.step('Set the boot settings (undone at next boot until confirmed)',
    () => writePendingBootSettings({shell, facts}))
  restarts.areHeld = false
  await ui.step('Restart the box', () => restartBox({shell}))
  const trialRun = {}
  const {address, session, summary} = await runFirstBoot({ui, facts, secrets, payload, options,
    host, needsCommit, trial, trialRun, tvHold}).catch(async (error) => {
    await showLoginReport({error, shell: trialRun.session, ui})
    if (!trial) throw error
    await tvHold.release()
    return failTrial({error, ui, facts, assessment, trialRun})
  })
  if (trial) {
    const file = await saveTrialResult({mac: facts.mac, fingerprint: assessment.fingerprint,
      trial: {result: 'passed', parts: summary.tv,
        recording: {channel: summary.recording.channel, bytes: summary.recording.bytes}}})
    ui.info(`The trial boot passed. The fingerprint is saved in ${file}.`)
  }
  const tvhUrl = `http://${address}:9981`
  const reader = await readerShell({session, address, secrets})
  const adminClient = tvh.createClient({url: tvhUrl, username: tvh.ADMIN_USERNAME,
    password: secrets.tvheadendPassword, loginSource: secrets.loginSource})
  const across = await bringAcross({shell: reader, client: adminClient, ui, mac: facts.mac, chosen})
    .catch(async (error) => {
      await showLoginReport({error, shell: session, ui})
      throw error
    })
  await saveBoxState({mac: facts.mac, state: {...(await loadBoxState(facts.mac)), installed: true,
    address, tvhUrl, installedVersion: payload.manifest.built}})
  const welcome = await ui.step('Copy the welcome video',
    () => installWelcomeVideo({video: payload.welcome['welcome.ts'], ui,
      receiver: receiverOf(payload),
      openSsh: secrets.keyFile && (() => openSshShell({host: address, keyFile: secrets.keyFile}))}))
  const restartWanted = !options.skipRebootTest || Boolean(across?.needsRestart)
  await finishOnBox({ui, session, restart: restartWanted &&
    (() => proveColdStart({address, mac: facts.mac, tvHold, phoenix: facts.phoenix}))})
  if (facts.legacyHome || facts.legacyData) {
    await ui.step('Remove the old mighty folder and link', () => removeLegacyLayout({address}))
  }
  await forgetUnfinishedInstall(facts.mac)
  const wifiAddress = await ui.step('Read the Wi-Fi address', () => readWifiAddress({host: address}))
  const remoteLearnt = await readRemoteLearnt({address, secrets})
  const welcomeWaits = Boolean(welcome?.copied) && restartWanted
  return {address, wifiAddress, remoteLearnt, welcomeWaits, tvhUrl, mac: facts.mac, secrets, summary,
    across, stateDirectory: boxDirectory(facts.mac)}
}

export const finishOnBox = async ({ui, session, restart}) => {
  await ui.step('Copy the hard drive message to the box',
    () => copyDiskMessage({shell: session, ui}))
  session.close()
  if (restart) await ui.step('Restart once more to prove everything starts by itself', restart)
}

const runFirstBoot = async ({ui: givenUi, facts, secrets, payload, options, host, needsCommit, trial,
  trialRun, tvHold}) => {
  const ui = noteSteps({ui: givenUi, trialRun})
  const address = await ui.step('Wait for the box to come back on the network',
    () => waitForBox({mac: facts.mac, previousHost: host, phoenix: facts.phoenix,
      isKept: !needsCommit}))
  tvHold.beatAt(address)
  const session = await ui.step(`Reconnect at ${address}`, () => connectToBox({host: address,
    password: secrets.rootPassword}))
  trialRun.session = session
  tvHold.useShell(session)
  await ui.step('Check that everything started after the restart',
    () => checkFirstBoot({shell: session}))
  await ui.step('Remove the files of the old Freetvbox version', () => removeOldNames({shell: session}))
  const updateSource = await ui.step('Save the release source for updates',
    () => saveReleaseSource({shell: session, source: options.updateSource}))
  await ui.step('Copy game art', () => installGameArt({shell: session, ui,
    receiver: receiverOf(payload), tag: payload.manifest.gameArtTag, source: updateSource,
    updateKeyHex: payload.home['update-key.pub']?.toString()}))
  const timezone = options.timezone || facts.fetchTimezone
  const alpine = await ui.step('Build Alpine Linux on the box (downloads about 58 MB)',
    () => bootstrapAlpine({shell: session, timezone, isUnconfirmed: needsCommit}))
  await ui.step('Install the SSH key for this computer', () => installSshKey({shell: session, secrets}))
  await ui.step('Start TVHeadend', () => startAlpine({shell: session, address}))
  const login = await ui.step('Read the TVHeadend login from the box',
    () => boxAdminLogin({shell: session, mac: facts.mac, seconds: ADMIN_LOGIN_SECONDS}))
  Object.assign(secrets, {tvheadendPassword: login.password, loginSource: login.loginSource})
  const confirm = () => ui.step('Confirm the boot settings once SSH works',
    () => confirmBootSettings({shell: session, facts, address, keyFile: secrets.keyFile}))
  if (needsCommit && !trial) await confirm()
  await ui.step('Set up voice search if the box has Bluetooth (downloads about 76 MB)',
    () => installVoiceKit({shell: session, source: updateSource,
      updateKeyHex: payload.home['update-key.pub']?.toString()}))
  const tvhUrl = `http://${address}:9981`
  const {frequencies, weakFrequencies} = await ui.step('Find TV channels on each frequency (takes 2 to 5 minutes)',
    () => findMultiplexes({shell: session, address, region: options.region, tuners: facts.tuners,
      ui}))
  const summary = await ui.step('Set up TVHeadend and scan channels',
    () => setUpTvheadend({tvhUrl, frequencies, weakFrequencies, secrets, timezone, ui}))
  const admin = () => tvh.createClient({url: tvhUrl, username: tvh.ADMIN_USERNAME,
    password: secrets.tvheadendPassword, loginSource: secrets.loginSource})
  if (trial || !options.skipRecordingTest) {
    summary.recording = await ui.step('Record a 30 second test',
      () => tvh.recordTest({client: admin(), seconds: 30, keep: Boolean(trial)}))
  }
  const recordingProblem = trial && trialRecordingProblem(summary.recording)
  await withoutTestLeft({client: admin(), uuid: summary.recording?.uuid, work: async () => {
    if (recordingProblem) throw new Error(recordingProblem)
    await ui.step('Wait for TVHeadend to restart with the live channel list',
      () => finishTvheadendSetup({shell: session, client: admin()}))
    if (!trial) return
    summary.tv = await ui.step('Try live TV, a channel change and the test recording',
      () => tryTvOnBox({shell: session, address, tvHold, trialRun,
        recording: summary.recording, isInstalled: Boolean(facts.installed)}))
    summary.tv.forEach((part) => ui.info(partLine(part)))
  }})
  if (needsCommit && trial) await confirm()
  return {address, session, summary: {...summary, alpine}}
}

const noteSteps = ({ui, trialRun}) => Object.assign(Object.create(ui), {
  step: (name, work) => {
    trialRun.step = name
    return ui.step(name, work)
  },
})

const partLine = ({part, result, detail, channel}) =>
  `${part}${channel ? ` (${channel})` : ''}: ${result}, ${detail}`

export const withoutTestLeft = async ({client, uuid, work}) => {
  try {
    return await work()
  } finally {
    if (uuid) await tvh.deleteTest({client, uuid}).catch(() => null)
  }
}

export const tryTvOnBox = async ({shell, address, tvHold, trialRun, recording,
  isInstalled, play = tryTv}) => {
  await tvHold.release()
  const parts = await play({channels: recording.channels, recording: recording.uuid,
    askBox: askBoxWith(shell), readPlayer: readPlayerAt(address)})
  const remote = await shell.run(remoteCommand()).catch(() => ({output: ''}))
  parts.push(remotePart(remote.output))
  trialRun.parts = parts
  const problem = trialTvProblem(parts)
  if (problem && !isInstalled) {
    trialRun.step = parts.find(({result}) => result === 'failed').part
    throw new Error(problem)
  }
  await tvHold.hold()
  tvHold.beatAt(address)
  return parts
}

export const saveReleaseSource = async ({shell, source, env = process.env}) => {
  const chosen = await chooseSource({shell, source, env})
  await saveUpdateSource({shell, source: chosen})
  return chosen
}

export const TRIAL_REVERTED = 'trial-reverted'
export const TRIAL_FAILED = 'trial-failed'

const failTrial = async ({error, ui, facts, assessment, trialRun}) => {
  const {session, step, parts} = trialRun
  const cause = error.cause?.message || error.message
  await saveTrialResult({mac: facts.mac, fingerprint: assessment.fingerprint,
    trial: {result: 'failed', reason: cause, failedPart: step, parts}})
  const report = await reportFailure({shell: session, ui, assessment, failedPart: step,
    reason: cause, parts})
  if (session) await showTunerLog({shell: session, ui})
  const reverted = session
    ? await ui.step('Put the box back to Service Mode with the Fetch software',
      () => revertTrial({shell: session, facts})).catch(() => null)
    : null
  throw trialStopped({reverted, factoryVersion: facts.identity.factoryVersion, cause, report})
}

const reportFailure = async ({shell, ui, assessment, ...failure}) => {
  try {
    const report = await makeFailureReport({shell, fingerprint: assessment.fingerprint, ...failure})
    return await saveFailureReport({report})
  } catch (error) {
    ui.warn(`The report could not be saved: ${error.message}`)
    return null
  }
}

export const showTunerLog = async ({shell, ui}) => {
  const read = (command) => shell.run(command).then(({output}) => output, () => '')
  const config = await read('readlink /home/hybroad/share/.DTV_frontend_config.cfg')
  const log = await read(`grep -aE '^FREETVBOXD (TUNER|TUNE_|FRONTEND)' ` +
    `${box.DATA_DIR}/freetvboxd.log 2>/dev/null | head -${TUNER_LOG_LINES}`)
  const lines = [...new Set([config.trim(), ...boxLogLines(log)].filter(Boolean))]
  if (lines.length) ui.info(`Tuner log of the box:\n${redactSecrets(lines.join('\n'))}`)
}

const TUNER_LOG_LINES = 400

export const trialStopped = ({reverted, report = null, ...details}) => withAdvice(
  Object.assign(new Error(trialFailureMessage(details)), {code: reverted ? TRIAL_REVERTED : TRIAL_FAILED}),
  trialAdvice({reverted, reportFile: report}))

const trialAdvice = ({reverted, reportFile}) => {
  const report = reportFile
    ? `Add this file to a bug report: ${reportFile}. It holds no passwords, serial number or MAC ` +
      'address.'
    : 'Run "freetvbox fingerprint" and add its output to a bug report.'
  if (!reverted) {
    return 'The boot settings were never confirmed, so switching the box off at the wall and on ' +
      `again returns it to Service Mode with the Fetch software. ${report}`
  }
  const files = reverted.filesRemoved
    ? 'The installer removed its own files; the Fetch files are untouched.'
    : 'The installer files stay on the box but do not run.'
  return `The box restarts in Service Mode with the Fetch software. ${files} ${report}`
}

export const revertTrial = async ({shell, facts}) => {
  const {values} = await box.readEnvironment(shell)
  if (values.MEMCONFIG !== facts.original) {
    await box.writeEnvironmentValue({shell, name: 'MEMCONFIG', value: facts.original})
  }
  const removable = !facts.installed && !facts.legacyHome && !facts.legacyData &&
    !facts.dataExisted && !facts.homeExisted
  const removed = removable
    ? await shell.run(removeTrialFilesCommand({dataDir: box.DATA_DIR, installDir: box.INSTALL_DIR}),
      {timeoutMs: 120000})
    : {output: ''}
  await shell.run('sync; setsid sh -c "sleep 2; reboot" < /dev/null > /dev/null 2>&1 &')
  shell.close?.()
  return {filesRemoved: /TRIAL_FILES_REMOVED/.test(removed.output)}
}

export const findBoxAgain = async ({mac, addresses, seconds = 60}) => {
  const deadline = Date.now() + seconds * 1000
  while (Date.now() < deadline) {
    for (const host of addresses.filter(Boolean)) {
      const status = await freetvboxdStatus({host})
      if (status?.mac === mac) return host
    }
    const found = await findBoxes({subnets: localSubnets(), timeoutMs: 600})
    const match = found.find((entry) => entry.kind === 'installed' && entry.mac === mac)
    if (match) return match.host
    await sleep(3000)
  }
  return null
}

export const SETUP_PENDING_MARKER = `${box.DATA_DIR}/tvheadend-setup.pending`
export const SETUP_DONE_MARKER = `${box.DATA_DIR}/tvheadend-setup.done`

export const markSetupPendingCommand = () =>
  `rm -f ${SETUP_DONE_MARKER}; touch ${SETUP_PENDING_MARKER}; sync`

export const finishTvheadendSetup = async ({shell, client, ...timing}) => {
  const {code} = await shell.run(`touch ${SETUP_DONE_MARKER} && rm -f ${SETUP_PENDING_MARKER}; ` +
    'sync')
  if (code !== 0) throw new Error('Could not mark the TVHeadend set-up as done on the box.')
  return waitForLiveChannelSetup({shell, client, ...timing})
}

export const waitForLiveChannelSetup = async ({shell, client, seconds = 180, pauseMs = 3000}) => {
  const deadline = Date.now() + seconds * 1000
  for (;;) {
    if (await liveChannelSetupSettled({shell})) {
      return tvh.waitForTvheadend({client, seconds: Math.max(30, (deadline - Date.now()) / 1000)})
    }
    if (Date.now() >= deadline) {
      const error = new Error(`The web app did not finish setting up TVHeadend in ${seconds} s.`)
      throw withAdvice(error,
        `Check ${box.DATA_DIR}/freetvbox-web.log on the box, then run install again.`)
    }
    await sleep(pauseMs)
  }
}

const liveChannelSetupSettled = async ({shell}) => {
  const {output} = await shell.run('pidof freetvbox-web > /dev/null || echo WEB_APP_STOPPED; ' +
    `grep -o "SATIP_SETUP [A-Z_]*" ${box.DATA_DIR}/freetvbox-web.log 2>/dev/null | tail -1`)
  return /WEB_APP_STOPPED|SATIP_SETUP (READY|GAVE_UP)/.test(output)
}

export const LEARNT_REMOTE_KEYS = ['up', 'down', 'left', 'right', 'ok', 'back', 'volup',
  'voldown', 'mute']

export const remoteKeysLearnt = (text) => {
  const names = new Set(String(text ?? '').split('\n').map((line) => line.trim().split(/\s+/)[0]))
  return LEARNT_REMOTE_KEYS.every((name) => names.has(name))
}

export const readRemoteLearnt = async ({address, secrets, connect = connectToBox}) => {
  const shell = await connect({host: address, password: secrets.rootPassword})
    .catch(() => null)
  if (!shell) return null
  try {
    const {output} = await shell.run(`cat ${box.DATA_DIR}/remote-keys.txt 2>/dev/null`)
    return remoteKeysLearnt(output)
  } catch {
    return null
  } finally {
    shell.close?.()
  }
}

export const readWifiAddress = async ({host, seconds = 60, status = freetvboxdStatus}) => {
  const deadline = Date.now() + seconds * 1000
  for (;;) {
    const wifi = (await status({host}))?.wifi
    if (wifi?.address) return wifi.address
    const stillJoining = wifi?.state === 'loading' || wifi?.state === 'loaded'
    if (!stillJoining || Date.now() >= deadline) return null
    await sleep(3000)
  }
}

export const connectToBox = async ({host, password, ui, tidy = tidyComputerCopies,
  remember = rememberWifiMac, ...access}) => {
  const shell = await openBoxShell({host, password, ui, ...access})
  await tidy({shell}).catch(() => {})
  await remember({shell}).catch(() => {})
  return shell
}

const openBoxShell = async ({host, password, ui, pair = pairComputer,
  status = freetvboxdStatus, openSsh = openSshShell, openTelnet = openShell,
  readMac = neighbourMac, waitSeconds = 0}) => {
  const answer = await status({host})
  const silent = answer ? {} : await findSilent({host, ui, status, openSsh, readMac, waitSeconds})
  if (silent.shell) return silent.shell
  const installed = answer ?? silent.installed ?? null
  let changedKey = null
  let keyRefused = false
  if (installed) {
    const macs = installed.mac ? [installed.mac] : (await knownBoxes()).map((state) => state.mac)
    for (const mac of macs) {
      const keyFile = path.join(boxDirectory(mac), 'id_ed25519')
      if (!await exists(keyFile)) continue
      const ssh = await openSsh({host, keyFile}).catch((error) => {
        if (error.code === 'host-key') changedKey = error
        if (error.cause?.level === 'client-authentication') keyRefused = true
        return null
      })
      if (ssh) return ssh
    }
  }
  const pairWithBox = async () => {
    const keyFile = await pair({host, mac: installed.mac, ui, makeKey: ensureSshKey,
      readKey: fs.readFile})
    return openSshAfterPairing({host, keyFile, openSsh})
  }
  if (await needsPairing({installed, ui})) return pairWithBox()
  if (changedKey) throw changedKey
  let lastError
  try {
    return await openTelnet({host,
      passwordFor: passwordForBox({host, mac: installed?.mac, password})})
  } catch (error) {
    lastError = error
  }
  if (keyRefused && canPair({installed, ui})) return pairWithBox()
  if (installed && ['connect', 'auth'].includes(lastError?.code)) {
    throw noLoginAccepted({installed, keyRefused, cause: lastError, ui})
  }
  if (lastError?.code === 'connect' && silent.isSaved) {
    throw savedBoxSilent({host, cause: lastError})
  }
  if (lastError?.code === 'connect') {
    throw withAdvice(lastError, 'Check the box shows the Service Mode screen (Up, Down, Left, ' +
      'Right, 6, 9, 1, 5, Red on the "Welcome to Fetch" screen) and that the address is right. ' +
      'Run "freetvbox find" to list boxes.')
  }
  if (lastError?.code === 'auth') {
    throw withAdvice(Object.assign(new Error('The saved password for this box is not on this computer.'),
      {code: 'auth', cause: lastError}), 'Run this command on the computer that installed ' +
      'Freetvbox on the box.')
  }
  throw lastError
}

const findSilent = async ({host, ui, status, waitSeconds, ...access}) => {
  if (!await isSavedBox({host, ...access})) return {}
  const found = await waitForSilentBox({host, status, seconds: waitSeconds,
    onWait: () => ui?.info?.(RESTARTING), ...access})
  return {...found, isSaved: true}
}

const savedBoxSilent = ({host, cause}) => withAdvice(Object.assign(new Error(`The box at ${host} ` +
  'isn\'t answering.'), {code: 'connect', cause}), 'Check that the box is on and connected to ' +
  'your network. If it\'s restarting, wait 5 minutes, then try again.')

const noLoginAccepted = ({installed, keyRefused, cause, ui}) => {
  const pairable = keyRefused || cause.code === 'auth' || !canPair({installed, ui})
  return pairable
    ? withAdvice(Object.assign(new Error('The box did not accept a login from this computer.'),
      {code: 'auth', cause}), 'Run this command in a terminal window with the TV on to ' +
      'pair this computer with a code from the TV.')
    : withAdvice(Object.assign(new Error('The box runs Freetvbox, but it did not answer this ' +
      'computer over SSH.'), {code: 'ssh', cause}), 'Wait 2 minutes, then try again.')
}

const canPair = ({installed, ui}) => Boolean(installed?.mac && ui?.interactive?.())

const needsPairing = async ({installed, ui}) => {
  if (!canPair({installed, ui})) return false
  const saved = await loadBoxState(installed.mac)
  return !saved?.rootPassword || !await exists(path.join(boxDirectory(installed.mac), 'id_ed25519'))
}

const openSshAfterPairing = async ({host, keyFile, openSsh, tries = 5, pauseMs = 2000}) => {
  for (let attempt = 1; ; attempt++) {
    const ssh = await openSsh({host, keyFile}).catch((error) => {
      if (attempt >= tries) throw error
      return null
    })
    if (ssh) return ssh
    await sleep(pauseMs)
  }
}

const exists = (file) => fs.access(file).then(() => true, () => false)

export const requireInstallable = (assessment) => {
  if (assessment.decision.verdict !== 'stop') return
  throw withAdvice(new Error(stopReason(assessment)), stopAdvice(assessment))
}

const stopAdvice = ({decision}) => {
  if (decision.reason === 'identity') {
    return 'Freetvbox supports the Fetch Mighty (M616T) only. Nothing was changed.'
  }
  if (decision.reason === 'strict') return 'Nothing was changed. Run again without --strict ' +
    'to try this factory version.'
  return 'Nothing was changed. Run "freetvbox fingerprint <address>" and add its output to a ' +
    'bug report.'
}

export const checkBox = async ({shell, onReadingDrive, inspect = inspectDrive}) => {
  const described = await box.describeBox(shell)
  const {firmware, hashes} = await box.fingerprint(shell)
  const environment = await box.readEnvironment(shell)
  const identity = await readIdentity({shell, environment: environment.values,
    tuners: described.tuners})
  const identityCheck = checkIdentity(identity)
  if (!identityCheck.ok) {
    const assessment = {decision: {verdict: 'stop', reason: 'identity'}, identityCheck}
    throw withAdvice(new Error(stopReason(assessment)), stopAdvice(assessment))
  }
  const storage = await box.checkStorage(shell)
  const phoenix = await findPhoenixSigns({shell, environment: environment.values})
  const canPrepare = ['no-drive', 'unfinished-drive'].includes(storage.reason)
  if (canPrepare) storage.drive = await inspect({shell, onReading: onReadingDrive})
  else if (!storage.ok) throw storageProblem({storage, phoenix})
  const home = await box.checkPersistentHome(shell)
  if (!home.ok) throw new Error('The box\'s settings partition (/root) is not writable.')
  if (!environment.copiesMatch) {
    throw withAdvice(new Error('The two copies of the box boot settings disagree.'),
      'Nothing was changed. Restart the box once and try again.')
  }
  const saved = await loadBoxState(described.mac)
  const original = saved?.originalMemconfig || await originalOnBox(shell) ||
    stripOurTokens(environment.values.MEMCONFIG || '')
  const problem = validateOriginal(original)
  if (problem) throw new Error(problem)
  const fetchTimezone = await readFetchTimezone({shell})
  const existing = await shell.run(`[ -e ${box.DATA_DIR} ] && echo DATA; ` +
    `[ -e ${box.INSTALL_DIR} ] && echo HOME; true`)
  return {...described, firmware, hashes, identity, storage, phoenix, environment: environment.values,
    original, fetchTimezone, dataExisted: /DATA/.test(existing.output),
    homeExisted: /HOME/.test(existing.output)}
}

const storageProblem = ({storage, phoenix}) => storage.reason === 'full'
  ? withAdvice(new Error(`The hard drive has only ${storage.freeGb.toFixed(1)} GB free; at least ` +
    `${box.MIN_FREE_GB} GB is needed.`), fullDriveAdvice({phoenix}))
  : Object.assign(withAdvice(new Error('The internal hard drive could not be mounted.'),
    'The drive may be failing, and Freetvbox never erases a drive with something on it. ' +
    `Guide: ${DRIVE_GUIDE}`), {code: 'drive-mount-failed'})

export const fullDriveAdvice = ({phoenix} = {}) => phoenix?.recordings
  ? 'Old Fetch recordings live in /tmp/sda1/PVR, and PhoenixDVR recordings in ' +
    '/tmp/sda1/phoenix-pvr. Copy off any you want, then free space.'
  : 'Old Fetch recordings live in /tmp/sda1/PVR. Copy off any you want, then free space.'

export const firmwareName = ({firmware, identity}) => firmware?.name ||
  `Fetch Mighty (${identity.model}), factory version ${identity.factoryVersion} (untested)`

const showPlan = ({ui, facts, payload, assessment}) => {
  ui.title('Found a Fetch box')
  ui.table([
    ['Model', firmwareName(facts)],
    ['MAC address', facts.mac],
    ['Tuners', String(facts.tuners)],
    ['Hard drive', `${facts.storage.freeGb.toFixed(0)} GB free of ${facts.storage.sizeGb.toFixed(0)} GB`],
    ['Fetch recordings', String(facts.storage.oldRecordings)],
    ['State', stateRow(facts)],
  ])
  const notice = phoenixNotice(facts.phoenix)
  if (notice) ui.info(notice)
  ui.line()
  if (assessment.decision.verdict !== 'install') showUntestedWarning({ui, assessment})
  ui.info(`The install usually takes about ${usualMinutes()} minutes. The box restarts twice.`)
  ui.info('If the box does not come back, switch it off and on at the wall to undo the boot ' +
    'setting.')
  ui.info('"freetvbox uninstall" deletes Freetvbox and starts the Fetch software again.')
  if (!updatesPossible(payload.manifest)) {
    ui.info('This installer has no update key, so the box will not update itself.')
  }
  ui.line()
  if (!facts.installed) showOwnership({ui})
}

export const stateRow = ({installed, phoenix}) => {
  if (installed) return 'Freetvbox already installed: repair and upgrade'
  return phoenix ? 'Freetvbox not installed' : 'Stock'
}

const showUntestedWarning = ({ui, assessment}) => {
  ui.warn(`Freetvbox has not been tested on factory version ` +
    `${assessment.identity.factoryVersion}. The model, chip and libraries passed the ` +
    'checks, but some features can fail.')
  if (assessment.decision.verdict === 'install-trial') {
    ui.info('The first start is a trial. The installer keeps the new boot settings only if ' +
      'Freetvbox starts, records 30 seconds, and plays live TV and the recording. If not, the box goes back ' +
      'to Service Mode with the Fetch software.')
  }
  ui.line()
}

const prepareSecrets = async ({facts}) => {
  const saved = await loadBoxState(facts.mac) || {}
  const rootPassword = saved.rootPassword || randomPassword()
  await saveBoxState({mac: facts.mac, state: {...saved, mac: facts.mac,
    firmware: facts.firmware?.id || 'untested', originalMemconfig: facts.original,
    environmentBeforeInstall: saved.environmentBeforeInstall || facts.environment,
    rootPassword, fallbackAddress: fallbackAddressOf(facts.mac)}})
  const keyFile = await ensureSshKey({mac: facts.mac})
  return {rootPassword, tvheadendPassword: saved.tvheadendPassword, keyFile}
}

const backUpOnBox = async ({shell, facts}) => {
  const directory = `${box.INSTALL_DIR}/backup`
  await shell.run(`mkdir -p ${directory}`)
  for (const partition of box.ENV_PARTITIONS) {
    const name = path.basename(partition)
    const {code} = await shell.run(`[ -f ${directory}/${name}.img ] || dd if=${partition} ` +
      `of=${directory}/${name}.img 2>/dev/null`)
    if (code !== 0) throw new Error(`Could not back up ${partition}.`)
  }
  await shell.upload({data: Buffer.from(facts.original), path: `${box.INSTALL_DIR}/memconfig.original`})
}

const adoptLegacyHome = async ({shell}) => {
  const {code} = await shell.run(`mkdir -p ${box.INSTALL_DIR} && for name in backup ` +
    `memconfig.original root.hash; do [ -e ${box.INSTALL_DIR}/$name ] || ` +
    `[ ! -e ${box.LEGACY_INSTALL_DIR}/$name ] || cp -a ${box.LEGACY_INSTALL_DIR}/$name ` +
    `${box.INSTALL_DIR}/ || exit 1; done; sync`)
  if (code !== 0) throw new Error(`Could not copy ${box.LEGACY_INSTALL_DIR} to ${box.INSTALL_DIR}.`)
}

const uploadPayload = async ({shell, payload, facts, secrets, ui}) => {
  const dataDir = dataDirOf(facts)
  const {isSilent = false} = shell
  const cleared = await shell.run(clearUninstallCommand({installDir: box.INSTALL_DIR}))
  if (cleared.code !== 0) throw new Error('Could not clear an earlier uninstall request on the box.')
  await shell.run(`mkdir -p ${box.INSTALL_DIR} ${dataDir}`)
  const {home, data} = filesForBox({payload, dataDir, rootPassword: secrets.rootPassword})
  if (isSilent) await sendTogether({shell, ui, payload, dataDir, files: [...home, ...data]})
  else await sendInPlace({shell, ui, payload, dataDir, home, data})
  await shell.run(forgetTrialCommand())
  await shell.run(`echo run > ${box.INSTALL_DIR}/mode`)
  await shell.run(markSetupPendingCommand())
  await shell.run(enableFeatureMarkers({dataDir}))
}

const sendInPlace = async ({shell, ui, payload, dataDir, home, data}) => {
  const copy = createCopy({shell, ui, receiver: receiverOf(payload), files: [...home, ...data],
    path: `${dataDir}/copy-receiver`})
  try {
    await copy.send(home)
    await keepGoodBoot({shell})
    await copy.send(data)
  } finally {
    copy.close()
  }
}

const sendTogether = async ({shell, ui, payload, dataDir, files}) => {
  const folders = [box.INSTALL_DIR, dataDir]
  const {code} = await shell.run(clearStageCommand({folders}))
  if (code !== 0) throw new Error('Could not make a folder for the new files on the box.')
  await copyFiles({shell, ui, receiver: receiverOf(payload), path: `${dataDir}/copy-receiver`,
    files: files.map((file) => ({...file, path: stagedPath(file.path)}))})
  const placed = await shell.run(placeStageCommand({folders, installDir: box.INSTALL_DIR}))
  if (placed.code !== 0) throw new Error('Could not put the new files in place on the box.')
  await keepGoodBoot({shell})
  await shell.run(forgetOldVersionCommand())
}

const keepGoodBoot = async ({shell}) => {
  const {code} = await shell.run(goodBootCopyCommand({installDir: box.INSTALL_DIR}))
  if (code !== 0) throw new Error('The new boot.sh does not parse on the box.')
}

const filesForBox = ({payload, dataDir, rootPassword}) => ({
  home: Object.entries(payload.home).map(([name, data]) => ({data,
    path: `${box.INSTALL_DIR}/${name}`,
    mode: name.endsWith('.sh') || name.endsWith('.script') ? '755' : '644'})),
  data: [...Object.entries(payload.data).map(([name, data]) => ({data, path: `${dataDir}/${name}`,
    mode: '755'})), {data: Buffer.from(sha512Crypt({password: rootPassword})),
    path: `${box.INSTALL_DIR}/root.hash`, mode: '600'}],
})

const setStartUpPicture = async ({shell, facts, ui}) => {
  const result = await showBootSplash({shell, image: `${dataDirOf(facts)}/${BOOT_SPLASH_FILE}`})
    .catch(() => null)
  if (!splashShown(result)) ui.warn('The start-up picture was not changed. Freetvbox works as normal.')
}

const dataDirOf = (facts) => facts.legacyData ? box.LEGACY_DATA_DIR : box.DATA_DIR

export const clearUninstallCommand = ({installDir}) =>
  `rm -rf ${installDir}/uninstall ${installDir}/uninstall-screen && sync`

export const enableFeatureMarkers = ({dataDir}) =>
  `touch ${dataDir}/display.enabled ${dataDir}/freetvbox-web.enabled; ` +
  `rm -f ${dataDir}/wifi.attempt; touch ${dataDir}/wifi.enabled; sync`

const writePendingBootSettings = async ({shell, facts}) => {
  const target = installedMemconfig({original: facts.original})
  const current = facts.environment.MEMCONFIG || ''
  if (current === target) return false
  if (hasOurTokens(current)) {
    await shell.upload({data: Buffer.from(current), path: `${box.INSTALL_DIR}/memconfig.previous`})
  }
  await shell.run(`touch ${box.INSTALL_DIR}/pending && sync`)
  await box.writeEnvironmentValue({shell, name: 'MEMCONFIG', value: target})
  return true
}

const restartBox = async ({shell}) => {
  await shell.run('sync')
  shell.write(`${cleanRebootCommand({installDir: box.INSTALL_DIR})}\r\n`)
  await sleep(4000)
  shell.close()
}

export const restartInstalledBox = async ({shell, host, mac}) => {
  await restartBox({shell})
  const back = await waitForBox({mac, previousHost: host})
  await tvh.waitForTvheadend({client: tvh.createClient({url: `http://${back}:9981`}), seconds: 180})
}

const waitForBox = async ({mac, previousHost, phoenix, isKept = false, seconds = 360}) => {
  const deadline = Date.now() + seconds * 1000
  await sleep(20000)
  while (Date.now() < deadline) {
    const direct = await freetvboxdStatus({host: previousHost})
    if (direct?.mac === mac) return previousHost
    const found = await findBoxes({subnets: localSubnets(), timeoutMs: 600})
    const match = found.find((entry) => entry.kind === 'installed' && entry.mac === mac)
    if (match) return match.host
    await sleep(5000)
  }
  if (await isStillSilent({host: previousHost})) throw stillSilent()
  throw withAdvice(new Error(`The box did not come back within ${seconds / 60} minutes.`),
    notBackAdvice({phoenix, isKept}))
}

const isStillSilent = async ({host}) => {
  const shell = await openSilentBox({host}).catch(() => null)
  shell?.close()
  return Boolean(shell)
}

const stillSilent = () => withAdvice(new Error('The new version is on the box, but it isn\'t ' +
  'running yet.'), 'Switch the box off and on at the wall. If the TV still shows nothing after 5 ' +
  'minutes, run "freetvbox doctor <address>" and add its output to a bug report.')

export const notBackAdvice = ({phoenix, isKept = false} = {}) => (phoenix
  ? 'If PhoenixDVR starts, take its USB stick out of the box. '
  : '') + (isKept ? KEPT_NOT_BACK_ADVICE : 'Switch the box off and on: it then boots with its original settings. Run install ' +
  'again, or "freetvbox doctor" to collect details.')

const KEPT_NOT_BACK_ADVICE = 'Switch the box off and on at the wall. When the TV shows Freetvbox, ' +
  'run install again.'

export const checkFirstBoot = async ({shell, tries = 30, pauseMs = 2000}) => {
  for (let attempt = 0; attempt < tries; attempt++) {
    const {output} = await shell.run(`cat ${box.INSTALL_DIR}/boot.log 2>/dev/null`)
    const stop = firstBootStop(output)
    if (stop) throw new Error(`The boot script stopped: ${stop}`)
    if (/STARTED PID=/.test(output)) return
    await sleep(pauseMs)
  }
  throw new Error('Freetvbox did not start after the restart.')
}

const ALPINE_NOT_BUILT_YET = 'STOP: Alpine missing'
const ADMIN_LOGIN_SECONDS = 120

export const firstBootStop = (bootLog = '') =>
  (bootLog.match(/STOP: .*/g) || []).find((line) => line.trim() !== ALPINE_NOT_BUILT_YET)

const OLD_NAMED_FILES = ['tuner-bridge', 'start-bridge.sh', 'bridge.log', 'bridge.previous.log',
  'freetvbox-core', 'freetvbox-core.previous', 'start-core.sh', 'core.log', 'core.previous.log',
  'phone-web', 'phone-web.previous', 'phone-web.enabled', 'phone-web.log', 'phone-web.previous.log']

const removeOldNames = async ({shell}) => {
  await shell.run(`cd ${box.DATA_DIR} && [ -x freetvboxd ] && [ -f start-freetvboxd.sh ] && ` +
    `[ -x freetvbox-web ] && grep -q start-freetvboxd.sh ${box.INSTALL_DIR}/boot.sh && ` +
    `rm -f ${OLD_NAMED_FILES.join(' ')}; sync`)
}

export const confirmBootSettings = async ({shell, facts, address, keyFile, openSsh = openSshShell,
  tries = 36, pauseMs = 5000}) => {
  if (keyFile) await waitForSsh({host: address, keyFile, openSsh, tries, pauseMs})
  await commitBootSettings({shell, facts})
}

const waitForSsh = async ({host, keyFile, openSsh, tries, pauseMs}) => {
  for (let attempt = 1; attempt <= tries; attempt++) {
    const ssh = await openSsh({host, keyFile}).catch(() => null)
    if (ssh) return ssh.close()
    if (attempt < tries) await sleep(pauseMs)
  }
  throw withAdvice(new Error('No SSH reply from the box, so the boot settings are not confirmed.'),
    'Telnet stays open until the install confirms the boot settings. Run install again.')
}

const commitBootSettings = async ({shell, facts}) => {
  const target = installedMemconfig({original: facts.original})
  await box.writeEnvironmentValue({shell, name: 'MEMCONFIG', value: target})
  await shell.run(`rm -f ${box.INSTALL_DIR}/pending ${box.INSTALL_DIR}/memconfig.previous && sync`)
}

const removeLegacyLayout = async ({address}) => {
  const state = await loadBoxState((await freetvboxdStatus({host: address})).mac)
  const shell = await connectToBox({host: address, password: state.rootPassword})
  await shell.run(`rm -rf ${box.LEGACY_INSTALL_DIR}; [ -L ${box.LEGACY_DATA_DIR} ] && ` +
    `rm ${box.LEGACY_DATA_DIR}; sync`)
  shell.close()
}

const installSshKey = async ({shell, secrets}) => {
  if (!secrets.keyFile) return
  const key = await fs.readFile(`${secrets.keyFile}.pub`)
  const directory = `${box.DATA_DIR}/alpine/root/.ssh`
  await shell.run(`mkdir -p ${directory} && chmod 700 ${directory}`)
  await shell.upload({data: key, path: `${directory}/authorized_keys`, mode: '600'})
  await fs.rm(knownHostsFileFor(secrets.keyFile), {force: true})
}

const startAlpine = async ({shell, address}) => {
  const {output} = await shell.run(`sh ${box.DATA_DIR}/start-alpine.sh 2>&1 | tail -3`,
    {timeoutMs: 240000})
  if (!/ALPINE_STARTED/.test(output)) throw new Error(`Alpine did not start: ${output}`)
  await tvh.waitForTvheadend({client: tvh.createClient({url: `http://${address}:9981`})})
}

const findMultiplexes = async ({shell, address, region, tuners, ui}) => {
  const {frequencies, weakFrequencies, unchecked, tunersFailed} = await findSignals({plan: frequencyPlan(region),
    tuners, readAll: (tunings) => readTogether({shell, tunings}),
    read: ({frequency, bandwidth}) => readSignal({shell, address, frequency, bandwidth}),
    onProgress: (progress) => showProgress({ui, event: {kind: 'signal-search', ...progress}})})
  if (unchecked.length) {
    throw withAdvice(new Error('The tuners were busy, so the channel search could not finish.'),
      'Wait until no recording or live TV uses the box, then run install again.')
  }
  if (tunersFailed) {
    throw withAdvice(new Error('The tuners in the box did not answer.'),
      'Switch the box off at the wall and on again, then run install again.')
  }
  if (!frequencies.length) {
    throw withAdvice(new Error('No TV signal on any frequency.'),
      'Check the aerial cable is plugged into the box\'s RF IN socket, then run install again.')
  }
  return {frequencies, weakFrequencies}
}

export const setUpTvheadend = async ({tvhUrl, frequencies, weakFrequencies = [], secrets, timezone,
  ui}) => {
  const client = tvh.createClient({url: tvhUrl, username: tvh.ADMIN_USERNAME,
    password: secrets.tvheadendPassword, loginSource: secrets.loginSource})
  await tvh.configureBasics({client, timezone})
  const network = await tvh.ensureNetwork({client, freetvboxdUrl: 'http://127.0.0.1:9990', frequencies})
  const muxes = await tvh.scanUntilDone({client, networkUuid: network.uuid, weakFrequencies,
    onProgress: (progress) => showProgress({ui, event: {kind: 'channels', ...progress}})})
  const settled = await tvh.settleMuxes({client, muxes, weakFrequencies})
  const channels = await tvh.mapChannels({client})
  await tvh.waitForNumbers({client, networkUuid: network.uuid})
  return {multiplexes: settled.kept.length, removedDuplicates: settled.removed, channels,
    weakGroups: settled.weakGroups}
}

const readerShell = async ({session, address, secrets}) => secrets.keyFile
  ? openSshShell({host: address, keyFile: secrets.keyFile}).catch(() => session)
  : session

const proveColdStart = async ({address, mac, tvHold, phoenix}) => {
  const state = await loadBoxState(mac)
  const shell = await connectToBox({host: address, password: state.rootPassword})
  await restartBox({shell})
  const back = await waitForBox({mac, previousHost: address, phoenix, isKept: true})
  tvHold.beatAt(back)
  await tvh.waitForTvheadend({client: tvh.createClient({url: `http://${back}:9981`}), seconds: 180})
}

const originalOnBox = async (shell) => {
  const {code, output} = await shell.run(`cat ${box.INSTALL_DIR}/memconfig.original 2>/dev/null || ` +
    `cat ${box.LEGACY_INSTALL_DIR}/memconfig.original 2>/dev/null`)
  return code === 0 && output ? output.trim() : null
}

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))

