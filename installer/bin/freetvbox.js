#!/usr/bin/env node
import path from 'node:path'
import {parseArgs} from 'node:util'
import {createUi} from '../src/ui.js'
import {findEveryBox, isSavedBox, SILENT_WORDS} from '../src/silent-box.js'
import {knownBoxes, STATE_ROOT} from '../src/state.js'
import {describeInstalledBox} from '../src/check-command.js'
import {install, READING_DRIVE} from '../src/install.js'
import {status, doctor, check, bringInOnBox, importFromFetch, collectFingerprint, laterSourcesOnBox,
  savedFingerprints, resetPin}
  from '../src/manage.js'
import {firmwareName} from '../src/install.js'
import {runUninstall} from '../src/uninstall-command.js'
import {startFetch} from '../src/failed-drive.js'
import {forgetKept} from '../src/kept.js'
import {readBackupFile} from '../src/backup-file.js'
import {SCAN_AGAIN, cameBackOf, hasMissingChannels, readyTitle} from '../src/came-back.js'
import {connectToBox} from '../src/install.js'
import {loadPayload, payloadVersion} from '../src/payload.js'
import {createRunLog, finishAtExit, withRunLog} from '../src/run-log.js'
import {tellLogFile} from '../src/reach-terminal.js'
import {askSources} from '../src/ask-sources.js'
import {RESTART_NOTE, hasSourceToOffer} from '../src/source-choice.js'
import {bringInStopped, stoppedLineOf} from '../src/stopped-lines.js'
import {DETAILS_HINT, withStepNames} from '../src/step-names.js'
import {REGIONS} from '../src/regions.js'
import {packagesNotice} from '../src/finish-words.js'
import {weakChannelsNotice} from '../src/weak-channels.js'
import {phoenixNotice, STICK_MESSAGE} from '../src/phoenix-dvr.js'
import {chooseBox, finishSteps, showServiceModeSteps} from '../src/guide.js'
import {findHiddenFromTerminal} from '../src/find-hidden-box.js'
import {hasUnreachedBox, nearbyBoxLine, reachFromTerminal} from '../src/reach.js'
import {DARK_TV, macEnd} from '../src/reach-words.js'

const USAGE = `freetvbox: turn a Fetch Mighty into a self-contained 4-tuner TVHeadend recorder

Usage:
  freetvbox find                 List Fetch boxes on this network. If none shows up, look for one
                                 in Service Mode, even when the TV is black
  freetvbox check   <address>    Check the model, chip, firmware, libraries, tuners and
                                 drive; change nothing
  freetvbox install [address]    Install, or repair and upgrade an existing install
  freetvbox status  <address>    Show tuners and TVHeadend
  freetvbox uninstall [address]  Find the box, delete Freetvbox and start the Fetch software.
                                 Asks whether to keep your Freetvbox recordings and settings for
                                 a reinstall. Run it again to finish an uninstall that stopped
                                 (--dry-run changes nothing; --keep-recordings;
                                 --delete-recordings; --service-mode; --finish; --cancel)
  freetvbox restore [address]    Same as uninstall --keep-recordings --service-mode
  freetvbox start-fetch [address]
                                 For a box with a dead hard drive: put the original boot settings
                                 back, so that it starts the Fetch software and not Freetvbox
                                 (--dry-run changes nothing; --service-mode)
  freetvbox bring-in <address>   Bring in recordings or settings that are still on the hard drive,
                                 from an earlier install or from Fetch
  freetvbox forget-kept <address> [set]
                                 Delete recordings and settings kept by an earlier uninstall
                                 (all kept sets, or one set by its number)
  freetvbox doctor  <address>    Print a diagnostics report for bug reports (no passwords)
  freetvbox fingerprint [address]
                                 Print the box fingerprint for a bug report: read from the box,
                                 or without an address the ones saved on this computer
  freetvbox reset-pin <address>  Turn the Settings lock off when the PIN is forgotten
  freetvbox import-fetch <address>
                                 Bring Fetch recordings, series recordings, favourite channels
                                 and settings into Freetvbox (--dry-run changes nothing)

Options:
  --yes                 Do not ask before changing the box. install: bring back all recordings,
                        with the settings of your last install, or else the ones from Fetch
  --details             install: show every technical step
  --strict              install: accept tested factory versions only
  --ignore-phoenix-stick
                        install: go on when the installer finds a PhoenixDVR USB stick by mistake
  --skip-internet-check
                        install: go on when only this computer can't reach the download servers
  --region <code>       Channel plan: ${Object.keys(REGIONS).join(', ')} (default from your time zone)
  --backup <file>       install: take the settings, favourites, series recordings and remote
                        buttons from a backup file saved in the web app, and from nowhere else
  --timezone <zone>     Time zone for the box (default: the Fetch box's, else this computer's)
  --update-source <url> Release server for the game art and speech kit
                        (default: FREETVBOX_RELEASES, then the box's update.source)
  --dry-run             import-fetch, uninstall, start-fetch: show what would happen and change nothing
  --keep-recordings     uninstall: keep Freetvbox recordings and settings in
                        /tmp/sda1/freetvbox-kept for a reinstall (answers "Keep them")
  --delete-recordings   uninstall: delete Freetvbox recordings and settings
                        (answers "Delete them")
  --service-mode        uninstall: keep recordings and restart into Service Mode, not Fetch
                        start-fetch: restart into Service Mode, not Fetch
  --finish              uninstall: run the remaining steps on a box that stopped part way
  --cancel              uninstall: cancel a request that has not started
  --redact              import-fetch: hide recording and series titles in the listing
  --include-deleted     import-fetch: also import recordings deleted in Fetch
  --fix-imported        import-fetch: relink recordings imported by an older installer
  --skip-recording-test --skip-reboot-test --skip-import`

const REMOVED_OPTIONS = {
  purge: Object.assign(new Error('The --purge option was removed.'), {
    advice: 'It could delete the whole hard drive, Fetch recordings included. ' +
      'Run "freetvbox uninstall <address>" instead; it deletes only Freetvbox files.'}),
}

const OPTIONS = {
  yes: {type: 'boolean'}, region: {type: 'string'}, timezone: {type: 'string'},
  'update-source': {type: 'string'}, backup: {type: 'string'},
  'skip-recording-test': {type: 'boolean'}, 'skip-reboot-test': {type: 'boolean'},
  'skip-import': {type: 'boolean'},
  'include-deleted': {type: 'boolean'},
  'dry-run': {type: 'boolean'}, 'keep-recordings': {type: 'boolean'},
  'delete-recordings': {type: 'boolean'},
  'service-mode': {type: 'boolean'}, finish: {type: 'boolean'}, cancel: {type: 'boolean'},
  redact: {type: 'boolean'}, 'fix-imported': {type: 'boolean'},
  strict: {type: 'boolean'}, details: {type: 'boolean'}, 'ignore-phoenix-stick': {type: 'boolean'},
  'skip-internet-check': {type: 'boolean'},
  help: {type: 'boolean', short: 'h'},
}

const main = async () => {
  const removed = removedOptionIn(process.argv.slice(2))
  if (removed) {
    createUi({}).fail(REMOVED_OPTIONS[removed])
    process.exitCode = 1
    return
  }
  const {values, positionals} = readArguments()
  if (!values) return
  const [command, address, setId] = positionals
  if (!command || values.help) return console.log(USAGE)
  const runLog = createRunLog({folder: path.join(STATE_ROOT, 'logs'),
    version: await payloadVersion().catch(() => 'unknown')})
  const plainUi = {...createUi({assumeYes: values.yes}), runLog}
  const ui = withRunLog({ui: plainUi, runLog})
  const commands = {
    find: () => runFind({ui}),
    check: () => runCheck({ui, address: required(address), values}),
    install: () => runInstall({ui, plainUi, address, values}),
    status: async () => console.log(JSON.stringify(await status({host: required(address)}), null, 2)),
    uninstall: async () => runUninstall({ui, values,
      address: await reachFromTerminal({host: address, ui})}),
    restore: async () => runUninstall({ui, address: await reachFromTerminal({host: address, ui}),
      values: {...values, 'keep-recordings': true, 'service-mode': true}}),
    'start-fetch': () => runStartFetch({ui, address, values}),
    'forget-kept': () => runForgetKept({ui, address: required(address), id: setId}),
    doctor: async () => console.log(JSON.stringify(await doctor({
      host: await reachFromTerminal({host: required(address), ui})}), null, 2)),
    fingerprint: () => runFingerprint({ui, address}),
    'reset-pin': async () => {
      await resetPin({host: required(address), ui})
      ui.info('The Settings lock is off. Set a new PIN in Settings › System on the TV.')
    },
    'bring-in': () => runBringIn({ui, address: required(address)}),
    'import-fetch': () => runFetchImport({ui, address: required(address), values}),
    'import-recordings': () => runFetchImport({ui, address: required(address), values}),
  }
  if (!commands[command]) return console.log(USAGE)
  if (!UNLOGGED.includes(command)) startRunLog({runLog, command, values})
  try {
    await runLog.run({name: command, work: commands[command]})
  } catch (error) {
    ui.fail(error)
    const line = stoppedLineOf(error)
    if (line) ui.info(line)
    if (command === 'install' && !values.details) ui.info(DETAILS_HINT)
    if (!['cancelled', 'stopped'].includes(error.code)) tellLogFile(ui)
    process.exitCode = 1
  }
}

const UNLOGGED = ['status']

const startRunLog = ({runLog, command, values}) => {
  runLog.start(command)
  finishAtExit({runLog})
  runLog.write(`command line, Node ${process.versions.node}, options: ` +
    `${Object.keys(values).join(', ') || 'none'}`)
}

const runFind = async ({ui}) => {
  const boxes = await ui.step('Search this network for Fetch boxes', () => findEveryBox())
  if (!boxes.length) return runFindHidden({ui})
  showBoxes({ui, boxes})
}

const runFindHidden = async ({ui}) => {
  ui.warn('No boxes found.')
  if ((await knownBoxes().catch(() => [])).length) ui.info(SAVED_BOX_LINE)
  if (await hasUnreachedBox({boxes: []}).catch(() => false)) ui.info(nearbyBoxLine)
  ui.title(DARK_TV.title)
  ui.info(DARK_TV.text)
  const boxes = await findHiddenFromTerminal({ui}).catch((error) => {
    if (error.code !== 'cancelled') throw error
    return []
  })
  if (!boxes.length) return showServiceModeSteps(ui)
  ui.info(`To install Freetvbox, run "freetvbox install ${boxes.length > 1 ? '<address>'
    : boxes[0].host}".`)
}

const SAVED_BOX_LINE = 'If Freetvbox is already on your box, check that the box is on. If it\'s ' +
  'restarting, wait 2 minutes, then run this command again.'

const showBoxes = ({ui, boxes}) => {
  ui.table(boxes.map((found) => [addressList(found), found.kind === 'installed'
    ? `Freetvbox ${found.version || '(old version)'} installed, ${found.isSilent
      ? 'nothing shows on the TV' : `${found.tuners} tuners`}, MAC ${found.mac || 'unknown'}`
    : `Service Mode (ready to install)${found.mac ? `, MAC ends in ${macEnd(found.mac)}` : ''}`]))
  boxes.filter(({isSilent}) => isSilent).forEach(({host}) => ui.info(repairLine(host)))
}

const repairLine = (host) => `${SILENT_WORDS} To fix it, run "freetvbox install ${host}".`

const addressList = (found) => found.addresses.length > 1
  ? found.addresses.map(({host, network}) => `${host} (${network})`).join(', ')
  : found.host

const runCheck = async ({ui, address: typedAddress, values}) => {
  const address = await reachFromTerminal({host: typedAddress, ui})
  const installed = await describeInstalledBox({host: address})
  if (installed) {
    ui.info(installed.message)
    return ui.table(installed.rows)
  }
  const facts = await ui.step(`Check the box at ${address}`, () => check({host: address, ui,
    options: {strict: values.strict}, onReadingDrive: () => ui.info(READING_DRIVE)}))
  const {assessment, identity} = facts
  ui.table([
    ['Model', identity.model],
    ['Main chip', identity.chips.join(', ')],
    ['BOLT version', `${identity.boltVersion} (${identity.boltTag || 'no tag'})`],
    ['Factory version', identity.factoryVersion],
    ['Firmware', firmwareName(facts)],
    ['Libraries', librariesRow(assessment.symbols)],
    ['MAC address', facts.mac],
    ['Tuners', String(facts.tuners)],
    ...storageRows(facts.storage),
    ['Installed', facts.installed ? 'yes' : 'no'],
    ['Result', verdictRow(assessment.decision)],
  ])
  if (facts.phoenix?.stick) ui.warn(`${STICK_MESSAGE} Take it out before you install.`)
  const notice = phoenixNotice(facts.phoenix)
  if (notice) ui.info(notice)
  if (facts.installed && await isSavedBox({host: address})) ui.info(repairLine(address))
}

const storageRows = ({drive, freeGb, oldRecordings}) => drive
  ? [['Hard drive', `${drive.name}, ${drive.state === 'unfinished' ? 'set-up not finished'
    : 'empty'} (install can set it up)`]]
  : [['Free space', `${freeGb.toFixed(0)} GB`], ['Old Fetch recordings', String(oldRecordings)]]

const librariesRow = (symbols) => {
  if (!symbols) return 'not checked'
  if (!symbols.missing.length) return 'every function Freetvbox uses is present'
  return `${symbols.missing.length} missing, first ${symbols.missing[0].symbol || 'library'} ` +
    `in ${symbols.missing[0].library}`
}

const verdictRow = (decision) => ({
  install: 'tested factory version: install as normal',
  'install-untested': 'untested factory version that passed a trial boot before: install',
  'install-trial': 'untested factory version: install with a trial boot',
  stop: `install would stop (${decision.reason})`,
})[decision.verdict]

const runFingerprint = async ({ui, address}) => {
  if (address) {
    const fingerprint = await collectFingerprint({
      host: await reachFromTerminal({host: address, ui}), ui})
    return console.log(JSON.stringify(fingerprint, null, 2))
  }
  const saved = await savedFingerprints()
  if (!saved.length) {
    return ui.info('No fingerprints are saved on this computer. Run "freetvbox fingerprint ' +
      '<address>" to read one from a box.')
  }
  console.log(JSON.stringify(saved.map(({fingerprint}) => fingerprint), null, 2))
}

const runInstall = async ({ui, plainUi, address, values}) => {
  const backup = values.backup ? await readBackupFile(values.backup) : null
  const host = await reachFromTerminal({ui,
    host: address || await chooseBox({ui, find: findEveryBox, hasUnreachedBox,
      findHidden: () => findHiddenFromTerminal({ui})})})
  const steps = values.details ? ui
    : withRunLog({ui: withStepNames({ui: plainUi}), runLog: ui.runLog})
  const result = await install({host, ui: steps,
    options: {region: values.region, timezone: values.timezone,
      skipRecordingTest: values['skip-recording-test'], skipRebootTest: values['skip-reboot-test'],
      skipImport: values['skip-import'], updateSource: values['update-source'],
      strict: values.strict, backup, ignorePhoenixStick: values['ignore-phoenix-stick'],
      skipInternetCheck: values['skip-internet-check']}})
  if (result.cancelled) return ui.info('Nothing was changed.')
  steps.finish?.()
  ui.title(readyTitle(cameBackOf({across: result.across, channels: result.summary.channels})))
  ui.table([
    ['Channels', String(result.summary.channels)],
    ['Wi-Fi address', result.wifiAddress || 'not connected'],
    ...(values.details ? technicalRows(result) : []),
  ])
  const weakNotice = weakChannelsNotice(result.summary.weakGroups)
  if (weakNotice) ui.info(weakNotice)
  const notUpdated = packagesNotice(result.summary.alpine)
  if (notUpdated) ui.warn(notUpdated)
  showCameBack({ui, result})
  ui.title('What to do next')
  for (const [where, text] of finishSteps({address: result.wifiAddress || result.address,
    remoteLearnt: result.remoteLearnt, welcomeWaits: result.welcomeWaits,
    isOnWifi: Boolean(result.wifiAddress)})) {
    ui.info(`${where}: ${text}`)
  }
}

const runBringIn = async ({ui, address}) => {
  const host = await reachFromTerminal({host: address, ui})
  const {mac, sources} = await laterSourcesOnBox({host, ui})
  if (!hasSourceToOffer(sources)) return ui.info('There’s nothing left to bring in.')
  const chosen = await askSources({ui, sources})
  ui.info(RESTART_NOTE)
  if (!await ui.confirm('Bring them in?')) return ui.info('Nothing was changed.')
  const {across} = await bringInOnBox({host, mac, ui, chosen}).catch((error) => {
    throw Object.assign(error, {stoppedLine: bringInStopped('Run this command again')})
  })
  showCameBack({ui, result: {across}})
}

const showCameBack = ({ui, result: {across, summary}}) => {
  const view = cameBackOf({across, channels: summary?.channels})
  if (!view) return
  if (view.missing.length) {
    ui.title('These didn’t come back')
    for (const {text} of view.missing) ui.warn(text)
    if (hasMissingChannels(view.missing)) ui.info(SCAN_AGAIN)
  }
  const parts = [[view.isBack ? 'Back on the TV' : 'Added', view.cameBack],
    ['If you used these, set them up again', view.setAgain.map(({title, place}) => `${title}: ${place}`)],
    ['Still on the hard drive', view.onDrive], ['Still on this computer', view.onComputer]]
  for (const [title, lines] of parts.filter(([, found]) => found.length)) {
    ui.title(title)
    for (const line of lines) ui.info(line)
  }
  if (view.later) ui.info(view.later)
  if (view.mustRestart) ui.warn('The box is recording, so it didn’t restart. Restart it afterwards.')
}

const technicalRows = ({tvhUrl, address, secrets, stateDirectory}) => [
  ['TVHeadend', tvhUrl],
  ['Freetvbox status', `http://${address}:9990/status`],
  ['SSH', secrets.keyFile ? `ssh -i ${secrets.keyFile} root@${address}` : 'not set up'],
  ['Saved details', stateDirectory],
]

const runFetchImport = async ({ui, address, values}) => {
  const result = await importFromFetch({host: address, ui, options: {
    dryRun: values['dry-run'], redact: values.redact, includeDeleted: values['include-deleted'],
    fixImported: values['fix-imported']}})
  if (result.dryRun) return ui.info('Dry run: nothing was changed.')
  ui.table([
    ['Recordings moved', String(result.recordings)],
    ['Imported recordings fixed', String(result.relinked)],
    ['Series recordings added', String(result.series)],
    ['Favourite channels saved', String(result.favourites)],
    ['Settings copied', String(result.settings)],
  ])
}

const runStartFetch = async ({ui, address, values}) => {
  const host = await reachFromTerminal({host: address, ui})
  const result = await startFetch({host, ui, options: {dryRun: values['dry-run'],
    serviceMode: values['service-mode']}})
  if (result.dryRun) return ui.info('Dry run: nothing was changed.')
  if (result.cancelled) return ui.info('Nothing was changed.')
  ui.info(result.serviceMode
    ? 'The box restarts in Service Mode.'
    : 'The box restarts with the Fetch software.')
  ui.info('If the TV shows nothing after 5 minutes, switch the box off at the wall and on again.')
}

const runForgetKept = async ({ui, address, id}) => {
  const result = await forgetKept({host: address, ui, connect: connectToBox,
    readPayload: loadPayload, id})
  if (result.cancelled) return ui.info('Nothing was deleted.')
  if (result.forgotten) ui.info(`Deleted ${result.forgotten} kept set${result.forgotten === 1 ? '' : 's'}.`)
}

const readArguments = () => {
  try {
    return parseArgs({allowPositionals: true, options: OPTIONS})
  } catch (error) {
    if (!error.code?.startsWith('ERR_PARSE_ARGS')) throw error
    createUi({}).fail(argumentProblem(error))
    process.exitCode = 1
    return {}
  }
}

const argumentProblem = ({code, message}) => {
  const option = message.match(/'(-[^' ]*)/)?.[1]
  const problem = code === 'ERR_PARSE_ARGS_UNKNOWN_OPTION'
    ? `There is no option ${option}.`
    : `The option ${option} is not used that way.`
  return Object.assign(new Error(problem), {
    advice: 'Run "freetvbox --help" to list the commands and options.'})
}

const removedOptionIn = (args) => Object.keys(REMOVED_OPTIONS)
  .find((name) => args.some((arg) => arg === `--${name}` || arg.startsWith(`--${name}=`)))

const required = (address) => {
  if (!address) throw Object.assign(new Error('This command needs the box address.'), {
    advice: 'Run "freetvbox find" to list boxes.'})
  return address
}

main()
