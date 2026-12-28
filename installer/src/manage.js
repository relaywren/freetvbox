import fs from 'node:fs/promises'
import path from 'node:path'
import * as box from './box.js'
import {connectToBox, checkBox, prepareDrive, requireInstallable, restartInstalledBox}
  from './install.js'
import {loadBoxState, knownBoxes, boxDirectory} from './state.js'
import {freetvboxdStatus} from './discover.js'
import {snapshotFetchData, planFetchImport, showFetchPlan, applyFetchImport}
  from './fetch-import.js'
import {deleteKeptSets, listKeptSets} from './kept.js'
import {laterSources} from './install-choices.js'
import {bringAcross} from './bring-across.js'
import {ADMIN_USERNAME, askTvheadend, createClient} from './tvheadend.js'
import {redactSecrets} from './redact.js'
import {boxAdminLogin} from './admin-login.js'
import {showLoginReport} from './login-report.js'
import {loadPayload, compatFiles} from './payload.js'
import {assessCompatibility, checkLibrariesOnBox, readIdentity, FINGERPRINT_FILE}
  from './compat-check.js'
import {buildFingerprint} from './compat.js'
import {readBoxDetails} from './failure-report.js'
import {runLibraryCheck} from './library-check.js'
import {requireSameBox} from './same-box.js'
import {canGoBackToFetch} from './back-to-fetch.js'
import {withAdvice} from './ui.js'

export const status = async ({host}) => {
  const freetvboxd = await freetvboxdStatus({host})
  const tvheadend = await askTvheadend(`http://${host}:9981/api/serverinfo`,
    {signal: AbortSignal.timeout(5000)}).then((r) => r.status).catch(() => null)
  const state = freetvboxd?.mac ? await loadBoxState(freetvboxd.mac) : null
  return {
    host,
    freetvboxd: freetvboxd
      ? {version: freetvboxd.version, mac: freetvboxd.mac, tuners: freetvboxd.tuners}
      : null,
    tvheadend: tvheadend === null ? 'not answering' : tvheadend === 401 ? 'running (login needed)'
      : `running (HTTP ${tvheadend})`,
    knownToThisComputer: Boolean(state),
  }
}

export const doctor = async ({host, connect = connectToBox}) => {
  const shell = await connect({host})
  const report = {host, collected: new Date().toISOString()}
  report.box = await box.describeBox(shell)
  report.fingerprint = await box.fingerprint(shell)
  report.environment = (await box.readEnvironment(shell)).values
  report.storage = await box.checkStorage(shell)
  for (const name of ['boot.log', 'boot.previous.log', 'dhcp.log']) {
    report[name] = (await shell.run(`tail -40 ${box.INSTALL_DIR}/${name} 2>/dev/null`)).output
  }
  report.details = await readBoxDetails(shell)
  report.starts = await startLogs(shell)
  report.updateLog = (await shell.run(`tail -60 ${box.INSTALL_DIR}/update.log 2>/dev/null`)).output
  report.wifiLog = (await shell.run(`tail -40 ${box.DATA_DIR}/wifi.log 2>/dev/null`)).output
  report.processes = (await shell.run('ps -ef | grep -vE "\\[|ps -ef"')).output
  shell.close?.()
  return redactSecrets(report)
}

const START_LOGS = ['freetvboxd.log', 'freetvboxd.previous.log', 'freetvboxd.older.log']
const START_LINES = 'FREETVBOXD (BOARD_INIT|PLAYER_START|DISPLAY_START|FRONTEND_INIT|TUNER|READY|VSYNC|OUTPUT|' +
  'CEC|STANDBY|POWER|UPDATE|HEALTH|WATCHDOG|RESTART|CRASH|UI (LAYER|SCREEN|FRAMEBUFFER|SAVED_LISTS))'

const startLogs = async (shell) => {
  const starts = {}
  for (const name of START_LOGS) {
    const {output} = await shell.run(`grep -aE '${START_LINES}' ${box.DATA_DIR}/${name} 2>/dev/null | head -120`)
    if (output) starts[name] = output
  }
  return starts
}

export const SETTINGS_LOCK_OFF_COMMAND = `/sbin/chroot ${box.DATA_DIR}/alpine /usr/bin/curl -fsS ` +
  '--max-time 10 -X POST http://127.0.0.1:9990/settings-lock/off'

export const turnOffSettingsLock = async ({shell}) => {
  const {output} = await shell.run(SETTINGS_LOCK_OFF_COMMAND)
  if (/"on":false/.test(output)) return
  throw withAdvice(new Error('The Settings lock is still on.'),
    'Check that the TV shows the Freetvbox menu, then run "freetvbox reset-pin" again.')
}

export const resetPin = async ({host, ui}) => {
  const shell = await ui.step(`Connect to the box at ${host}`, () => connectToBox({host}))
  try {
    await ui.step('Turn the Settings lock off', () => turnOffSettingsLock({shell}))
  } finally {
    shell.close?.()
  }
}

export const check = async ({host, ui, options = {}, onReadingDrive}) => {
  const shell = await connectToBox({host})
  try {
    const facts = await checkBox({shell, onReadingDrive})
    const payload = await loadPayload().catch(() => null)
    const assessment = await assessCompatibility({shell, facts, ui, compat: compatFiles(payload),
      options: {...options, checkLibraries: true}})
    return {...facts, assessment, canGoBackToFetch: await canGoBackToFetch({shell, found: facts})}
  } finally {
    shell.close?.()
  }
}

export const setUpEmptyDrive = async ({host, mac = null, drive, ui, connect = connectToBox,
  look = checkBox, readPayload = loadPayload}) => {
  const shell = await ui.step(`Connect to the box at ${host}`, () => connect({host, ui}))
  try {
    const facts = await ui.step('Check the box', () => look({shell}))
    requireSameBox({expected: mac, mac: facts.mac})
    requireInstallable(await assessCompatibility({shell, facts, ui,
      compat: compatFiles(await readPayload().catch(() => null))}))
    if (!facts.storage.drive) return {freeGb: facts.storage.freeGb}
    const isSame = ['model', 'sectors', 'state'].every((key) => facts.storage.drive[key] === drive?.[key])
    if (!isSame) {
      throw withAdvice(new Error('The hard drive isn\'t the same as before.'),
        'Search for the box again and check the drive on the screen.')
    }
    await prepareDrive({shell, ui, facts, agree: async () => true})
    return {freeGb: facts.storage.freeGb}
  } finally {
    shell.close?.()
  }
}

export const collectFingerprint = async ({host, ui}) => {
  const shell = await ui.step(`Connect to the box at ${host}`, () => connectToBox({host}))
  try {
    const described = await box.describeBox(shell)
    const {hashes} = await box.fingerprint(shell)
    const environment = (await box.readEnvironment(shell)).values
    const identity = await readIdentity({shell, environment, tuners: described.tuners})
    const {required, built, libraryCheck} = compatFiles(await loadPayload().catch(() => null))
    const symbols = required
      ? await ui.step('Check the box libraries', () => checkLibrariesOnBox({shell, required}))
      : null
    const library = await ui.step('Check the box libraries keep their settings in place',
      () => runLibraryCheck({shell, program: libraryCheck}))
    const details = await readBoxDetails(shell)
    return redactSecrets({...buildFingerprint({identity, hashes, symbols, library,
      installerBuilt: built}), box: details})
  } finally {
    shell.close?.()
  }
}

export const savedFingerprints = async () => {
  const boxes = await knownBoxes()
  const found = await Promise.all(boxes.map(async (state) => {
    const file = path.join(boxDirectory(state.mac), FINGERPRINT_FILE)
    const text = await fs.readFile(file, 'utf8').catch(() => null)
    return text ? {file, fingerprint: JSON.parse(text)} : null
  }))
  return found.filter(Boolean)
}

const onOwnBox = async ({host, mac: expected = null, ui, connect = connectToBox}, work) => {
  const shell = await ui.step(`Connect to the box at ${host}`, () => connect({host, ui}))
  try {
    const {mac} = await box.describeBox(shell)
    requireSameBox({expected, mac})
    return await work({shell, mac})
  } catch (error) {
    await showLoginReport({error, shell, ui})
    throw error
  } finally {
    shell.close?.()
  }
}

export const deleteKeptOnBox = ({ids, ...access}) => onOwnBox(access, ({shell, mac}) =>
  deleteKeptSets({shell, ui: access.ui, mac, ids}))

export const laterSourcesOnBox = (access) => onOwnBox(access, async ({shell, mac}) => {
  const {host, ui} = access
  const client = await signedInClient({shell, mac, host, ui})
  const sources = await ui.step('Read the recordings and settings on the hard drive', async () =>
    laterSources({sets: await listKeptSets({shell, mac}), plan: await planFetchImport({shell, client})}))
  return {mac, sources}
})

export const bringInOnBox = async ({chosen, bring = bringAcross, restart = restartInstalledBox,
  ...access}) => {
  const {host, ui} = access
  return onOwnBox(access, async ({shell, mac}) => {
    const client = await signedInClient({shell, mac, host, ui})
    await ui.step('Save a copy of the Fetch settings on the box', () => snapshotFetchData({shell}))
    const across = await bring({shell, client, ui, mac, chosen, isLater: true})
    if (!across.needsRestart) return {mac, across}
    const isRecording = await recordsNow({client}).catch(() => true)
    if (!isRecording) await ui.step('Restart the box to use the settings', () => restart({shell, host, mac}))
    return {mac, across: {...across, isRestartLeft: isRecording}}
  })
}

const signedInClient = async ({shell, mac, host, ui}) => {
  const login = await ui.step('Read the TVHeadend login from the box',
    () => boxAdminLogin({shell, mac}))
  return createClient({url: `http://${host}:9981`, username: ADMIN_USERNAME, ...login})
}

const recordsNow = async ({client}) =>
  ((await client.call('dvr/entry/grid_upcoming?limit=5000')).entries ?? [])
    .some(({sched_status: status}) => status === 'recording')

export const importFromFetch = async ({options = {}, ...access}) => onOwnBox(access,
  async ({shell, mac}) => {
    const {host, ui} = access
    const client = await signedInClient({shell, mac, host, ui})
    if (!options.dryRun) {
      await ui.step('Save a copy of the Fetch settings on the box',
        () => snapshotFetchData({shell}))
    }
    const plan = await ui.step('Read the Fetch recordings and settings',
      () => planFetchImport({shell, client, includeDeleted: options.includeDeleted}))
    if (plan.source === 'none') {
      throw new Error('No Fetch database or backup files on this box.')
    }
    showFetchPlan({ui, plan, redact: options.redact})
    if (options.dryRun) return {dryRun: true}
    return applyFetchImport({shell, client, ui, plan, redact: options.redact,
      fixImported: options.fixImported})
  })
