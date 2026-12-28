import fs from 'node:fs/promises'
import path from 'node:path'
import {DATA_DIR, INSTALL_DIR, MOUNT_POINT, describeBox, mountDriveCommand} from './box.js'
import {boxDirectory} from './state.js'
import {channelIndex} from './fetch-channels.js'
import {CONNECTION_FAILED} from './ssh.js'
import {withAdvice} from './ui.js'
import {filenamesOf, isThin, parseKeptSettings, keptContents, keptSummary, entriesPlan, rulesPlan,
  restoredFiles, keptDate, KEPT_FORMAT, KEPT_VERSION, MARKERS} from './kept-settings.js'
import {doubledFavourites, fileTitle, leftText, namesOf, partsOf, restFiles, titleOf, unmatchedParts,
  unnamedEntry, unnamedVideos}
  from './kept-rest.js'
import {missingLines} from './not-restored.js'
import {RESTORE_STAGING, noteSettingsBefore, readBoxSetting} from './waiting-settings.js'

export const KEPT_DIR = `${MOUNT_POINT}/freetvbox-kept`
export const INSTALLED_SCRIPT = `${INSTALL_DIR}/uninstall.sh`
export const LOOSE_SCRIPT = '/tmp/freetvbox-kept.sh'
export const RESTORED_FILE = `${DATA_DIR}/kept-restored`
export const KEPT_FILE = 'settings.txt'
export const PART_WAY_WARNING = 'A restore of kept recordings on this box stopped partway through. ' +
  `The recordings already moved back are in ${DATA_DIR}/alpine/recordings with no guide entries. ` +
  'They do not show in Recordings on the TV, and no installer command links them again. To keep ' +
  'their titles, run "freetvbox install" again first to finish the restore.'
export const REPLACED_FILES = {'favourites.txt': 'favourite channels', 'reminders.txt': 'reminders',
  'remote-keys.txt': 'learnt remote keys'}

export const RECORDER_DVR = `${DATA_DIR}/alpine/var/lib/tvheadend/dvr`
const RECORDER_WAIT = {seconds: 60, pauseMs: 1000}

export const EVERYTHING = {recordings: true, settings: true}

export const restoreKeptSet = async ({shell, client, ui, mac, id, wanted = EVERYTHING,
  now = Date.now() / 1000, recorderWait}) => {
  const set = (await findKeptSets({shell, mac})).find((item) => item.id === String(id))
  const contents = set && await keptContentsOf({shell, set}).catch((error) => {
    ui.warn(`Kept set ${keptDate(set)} can't be read: ${error.message}`)
    return null
  })
  if (!contents) return {brought: false, isUnreadable: true}
  if (isUsedUp({contents, set})) {
    await forgetSet({shell, mac, set, script: INSTALLED_SCRIPT})
    return {brought: false}
  }
  showKeptPlan({ui, set, contents, wanted, current: await currentFiles({shell})})
  try {
    const result = await ui.step('Restore the kept recordings and settings',
      () => bringBack({shell, client, mac, set, wanted, now, recorderWait}))
    for (const note of result.notes) ui.info(note)
    return {brought: true, ...result}
  } catch (error) {
    const reason = error.cause?.message || error.message
    ui.warn(`${reason} Nothing kept was deleted. Run the installer again to carry on.`)
    return {brought: false, failed: true, reason}
  }
}

export const listKeptSets = async ({shell, mac}) => {
  const restoredIds = await restoredSetIds({shell})
  const sets = await findKeptSets({shell, mac})
  const listed = await Promise.all(sets.map(async (set) => {
    const contents = await keptContentsOf({shell, set}).catch(() => null)
    if (contents && isUsedUp({contents, set})) return null
    return {id: set.id, date: keptDate({id: set.id, kept: contents?.kept}), onBox: set.onBox,
      onComputer: set.onComputer, recordings: set.recordings, shared: set.shared,
      isReadable: Boolean(contents),
      isRest: Boolean(contents?.isRest), partWay: Boolean(set.partWay),
      isThin: Boolean(contents) && isThin(contents),
      hasSettings: Boolean(contents?.hasSettings) &&
        !((contents.isWhole || contents.isDamaged) && restoredIds.includes(set.id)),
      summary: contents && keptSummary(contents)}
  }))
  return listed.filter(Boolean)
}

export const forgetUsedUpSets = async ({shell, mac}) => {
  for (const set of await findKeptSets({shell, mac})) {
    const contents = await keptContentsOf({shell, set}).catch(() => null)
    if (contents && isUsedUp({contents, set})) await forgetSet({shell, mac, set, script: INSTALLED_SCRIPT})
  }
}

const isUsedUp = ({contents: {isRest, hasRecordings, text, rules, entries, unreadable}, set}) =>
  isRest && !hasRecordings && !set.recordings && !Object.keys(text).length && !rules.length &&
  !entries.length && !unreadable.length

export const deleteKeptSets = async ({shell, ui, mac, ids}) => {
  const sets = (await listKeptSets({shell, mac})).filter(({id}) => ids.includes(id))
  if (!sets.length) return {deleted: false}
  if (!await ui.confirm(deleteQuestion(sets))) return {cancelled: true}
  for (const set of sets) {
    await ui.step(`Delete kept set ${set.date}`, async () => {
      if (set.onBox) await forgetOnBox({shell, id: set.id, script: INSTALLED_SCRIPT})
      await forgetComputerCopy({mac, id: set.id})
    })
  }
  return {deleted: true}
}

export const deleteQuestion = (sets) => {
  const recordings = sets.reduce((sum, set) => sum + (set.partWay ? 0 : set.recordings - set.shared), 0)
  const lost = [recordings && `${recordings} recording${recordings === 1 ? '' : 's'}`,
    sets.some(({partWay}) => partWay) && 'the recordings that didn’t come back yet',
    sets.some(({hasSettings}) => hasSettings) && 'the settings'].filter(Boolean).join(' and ') ||
    'what’s left'
  const what = sets.length > 1 ? 'what your earlier installs left' : `what was kept on ${sets[0].date}`
  return `Delete ${what}? ${lost[0].toUpperCase()}${lost.slice(1)} in it can't be restored after that.`
}

export const findKeptSets = async ({shell, mac, script = INSTALLED_SCRIPT}) => {
  const {code, output} = await shell.run(`sh ${script} kept 2>/dev/null`)
  if (code === CONNECTION_FAILED) throw new Error('The connection to the box dropped.')
  const onBox = parseKeptList(output).map((set) => ({...set, onBox: true}))
  const onComputer = await computerCopies(mac)
  const ids = new Set(onBox.map((set) => set.id))
  const computerOnly = onComputer.filter((id) => !ids.has(id))
    .map((id) => ({id, onBox: false, recordings: 0, shared: 0, kb: 0, settings: 1}))
  return [...onBox, ...computerOnly].sort((a, b) => b.id.localeCompare(a.id))
    .map((set) => ({...set, mac, onComputer: onComputer.includes(set.id)}))
}

const restoredSetIds = async ({shell}) =>
  (await shell.run(`cat ${RESTORED_FILE} 2>/dev/null`)).output.match(/^\d+$/gm) ?? []

export const parseKeptList = (text) => String(text).split('\n')
  .map((line) => /^set (\d+) recordings=(\d+) kb=(\d*) settings=(\d+)(?: partway=(\d))?(?: shared=(\d+))?$/
    .exec(line.trim()))
  .filter(Boolean)
  .map(([, id, recordings, kb, settings, partWay, shared]) => ({id, recordings: Number(recordings),
    kb: Number(kb) || 0, settings: Number(settings), partWay: partWay === '1', shared: Math.min(Number(recordings), Number(shared) || 0)}))

export const bringBack = async ({shell, client, mac, set, wanted: asked = EVERYTHING,
  now = Date.now() / 1000, script = INSTALLED_SCRIPT, recorderWait = RECORDER_WAIT}) => {
  const found = await keptContentsOf({shell, set, script})
  const whole = {...found, isRest: found.isRest || found.hasSettings &&
    (await restoredSetIds({shell})).includes(String(set.id))}
  const hasFiles = set.recordings > 0
  const wanted = {...asked, recordings: asked.recordings || !hasFiles}
  const movesFiles = set.onBox && whole.hasRecordings && wanted.recordings
  const present = movesFiles ? await moveFilesBack({shell, set, script}) : new Map()
  const before = await restoreContext({client})
  const unnamed = await entriesOfUnnamed({shell, contents: whole, present, now, entries: before.entries,
    named: await namesInOtherSets({shell, mac, set, script, contents: whole, present})})
  const wantedParts = partsOf({contents: whole, wanted})
  const contents = {...wantedParts, unnamed, entries: [...wantedParts.entries, ...unnamed]}
  const entries = entriesPlan({contents, present, context: before, now})
  for (const entry of entries.filter((item) => item.action === 'create')) {
    await createEntry({client, conf: entry.conf})
  }
  const rules = rulesPlan({contents, context: before})
  for (const rule of rules.filter((item) => item.action === 'create')) {
    await client.call('dvr/autorec/create', {conf: rule.conf})
  }
  const after = await restoreContext({client})
  const entryUuids = uuidsOfEntries({contents, present, context: after, now})
  const ruleUuids = uuidsOfRules({contents, context: after})
  confirmEntries({entries, entryUuids})
  await waitUntilSaved({shell, ...recorderWait, uuids: [...ruleUuids.values(),
    ...entries.filter(({action, filenames}) => action === 'create' || filenames)
      .map(({uuid}) => entryUuids.get(uuid)).filter(Boolean)]})
  if (movesFiles) await runScript({shell, script, command: `entries-done ${set.id}`})
  if (set.onBox && wanted.settings) {
    await runScript({shell, script, command: `bring-back-games ${set.id}`})
  }
  const current = await currentFiles({shell})
  const filesOf = (part) => restoredFiles({contents: partsOf({contents: whole, wanted: part}),
    context: after, current, entryUuids, ruleUuids, now})
  const files = {
    ...(wanted.recordings && filesOf({recordings: true})),
    ...(wanted.settings && (whole.isRest
      ? restFiles({contents: partsOf({contents: whole, wanted: {settings: true}}), context: after,
        current, ruleUuids, now})
      : filesOf({settings: true}))),
  }
  const parts = unmatchedParts({contents, context: after, rules, ruleUuids, entries, entryUuids, now})
  const missing = namesOf(parts)
  const staged = await stageFiles({shell, files, markers: contents.markers, isReady: false})
  const text = whole.isDamaged ? null
    : leftText({contents: whole, hasFiles, parts, used: wanted})
  const isSettled = wanted.settings && whole.hasSettings &&
    !(whole.isDamaged && (missing.series.length || missing.scheduled.length))
  if (whole.isDamaged) missing.damaged = [keptDate(set)]
  await keepTheRest({shell, mac, set, staged, isSettled,
    text: whole.isDamaged ? null : text ?? NOTHING_LEFT})
  if (!text && !whole.isDamaged) await forgetSet({shell, mac, set, script})
  const listed = entries.filter(({action, filenames}) => ['create', 'exists'].includes(action) && filenames)
  return {
    missing,
    recordings: listed.length,
    files: listed.flatMap(({filenames}) => filenames),
    rules: rules.filter((item) => item.action !== 'skip').length,
    favourites: lineCount(files['favourites.txt']),
    settings: wanted.settings,
    isRest: whole.isRest,
    needsRestart: staged,
    isKept: Boolean(text) || Boolean(whole.isDamaged),
    notes: notesOf({contents, current, files, missing,
      doubled: doubledFavourites({contents, context: after})}),
  }
}

const NOTHING_LEFT = [`${KEPT_FORMAT} ${KEPT_VERSION}`, 'rest 1', 'end', ''].join('\n')

const keepTheRest = async ({shell, mac, set, staged, text, isSettled}) => {
  const folder = `${KEPT_DIR}/${set.id}`
  const hasCopy = text !== null && (set.onComputer || !set.onBox)
  const copy = hasCopy ? await prepareComputerCopy({mac, id: set.id, text}) : null
  const isShortened = text !== null && set.onBox
  if (isShortened) {
    await shell.upload({data: Buffer.from(text), path: `${folder}/rest.new`})
  }
  const {code} = await shell.run(['sync',
    ...(staged ? [`echo ready > ${RESTORE_STAGING}/ready`] : []),
    ...(isShortened ? [`mv ${folder}/rest.new ${folder}/${KEPT_FILE}`] : []),
    ...(isSettled ? [`{ grep -Fqx ${set.id} ${RESTORED_FILE} 2>/dev/null || echo ${set.id} >> ${RESTORED_FILE}; }`] : []), 'sync'].join(' && '))
  if (code !== 0) throw new Error('The restored settings couldn\'t be saved on the box.')
  await copy?.finish()
}

const forgetSet = async ({shell, mac, set, script}) => {
  await forgetComputerCopy({mac, id: set.id})
  if (set.onBox) await runScript({shell, script, command: `forget ${set.id} --brought-back`})
}

export const forgetKept = async ({host, ui, connect, readPayload, id = null}) => {
  const payload = await readPayload()
  const shell = await ui.step(`Connect to the box at ${host}`, () => connect({host}))
  try {
    const {mac} = await describeBox(shell)
    await shell.run(mountDriveCommand())
    await shell.upload({data: payload.home['uninstall.sh'], path: LOOSE_SCRIPT, mode: '755'})
    const sets = (await findKeptSets({shell, mac, script: LOOSE_SCRIPT}))
      .filter((set) => !id || set.id === String(id))
    if (!sets.length) {
      ui.info(id ? `This box has no kept set ${id}.` : 'This box has no kept recordings or settings.')
      return {forgotten: 0}
    }
    showKeptSets({ui, sets})
    if (sets.some((set) => set.partWay)) ui.warn(PART_WAY_WARNING)
    if (await ui.ask('Type "delete" to delete them for good: ') !== 'delete') {
      return {cancelled: true}
    }
    for (const set of sets) {
      await ui.step(`Delete kept set ${keptDate(set)}`, async () => {
        await forgetComputerCopy({mac, id: set.id})
        if (set.onBox) await forgetOnBox({shell, id: set.id})
      })
    }
    return {forgotten: sets.length}
  } finally {
    await shell.run(`rm -f ${LOOSE_SCRIPT}`).catch(() => {})
    shell.close?.()
  }
}

export const saveComputerCopy = async ({mac, id, text}) => {
  if (!/^\d+$/.test(String(id)) || !text) return null
  const {file, finish} = await prepareComputerCopy({mac, id, text})
  await finish()
  return file
}

const prepareComputerCopy = async ({mac, id, text}) => {
  parseKeptSettings(text)
  const directory = path.join(boxDirectory(mac), 'kept', String(id))
  await fs.mkdir(directory, {recursive: true, mode: 0o700})
  const file = path.join(directory, KEPT_FILE)
  const next = await fs.open(`${file}.tmp`, 'w', 0o600)
  try {
    await next.writeFile(text.endsWith('\n') ? text : `${text}\n`)
    await next.sync()
  } finally {
    await next.close()
  }
  return {file, finish: () => fs.rename(`${file}.tmp`, file)}
}

export const computerCopies = async (mac) => {
  if (!mac) return []
  const entries = await fs.readdir(path.join(boxDirectory(mac), 'kept')).catch(() => [])
  const found = []
  for (const id of entries.filter((name) => /^\d+$/.test(name))) {
    const exists = await fs.access(path.join(boxDirectory(mac), 'kept', id, KEPT_FILE))
      .then(() => true, () => false)
    if (exists) found.push(id)
  }
  return found
}

export const keptIdsOnBox = async ({shell}) => {
  const {code, output} = await shell.run(`[ ! -d ${KEPT_DIR} ] || ls -1 ${KEPT_DIR}`)
  if (code !== 0) throw new Error('The list of kept recordings could not be read.')
  return output.split('\n').map((line) => line.trim()).filter((line) => /^\d+$/.test(line))
}

export const CONFIRMED_FILE = 'confirmed'

export const dropStaleCopies = async ({mac, keep = [], includeConfirmed = false}) => {
  const dropped = []
  for (const id of (await computerCopies(mac)).filter((copy) => !keep.includes(copy))) {
    if (!includeConfirmed && await copyConfirmed({mac, id})) continue
    await forgetComputerCopy({mac, id})
    dropped.push(id)
  }
  return dropped
}

export const tidyComputerCopies = async ({shell}) => {
  const {code, output} = await shell.run(`cat /sys/class/net/eth0/address; ` +
    `[ -f ${INSTALL_DIR}/boot.sh ] && echo INSTALLED; ` +
    `[ -f ${INSTALL_DIR}/uninstall/requested ] && echo REQUESTED; true`)
  if (code !== 0) return []
  const [mac] = output.split('\n').map((line) => line.trim())
  if (!/^[0-9a-f]{2}(:[0-9a-f]{2}){5}$/i.test(mac || '')) return []
  if (/REQUESTED/.test(output)) return []
  if (!/INSTALLED/.test(output)) {
    for (const id of await computerCopies(mac)) await confirmCopy({mac, id})
    return []
  }
  return dropStaleCopies({mac, keep: await keptIdsOnBox({shell})})
}

const copyConfirmed = ({mac, id}) =>
  fs.access(path.join(boxDirectory(mac), 'kept', id, CONFIRMED_FILE)).then(() => true, () => false)

const confirmCopy = ({mac, id}) =>
  fs.writeFile(path.join(boxDirectory(mac), 'kept', id, CONFIRMED_FILE), '', {mode: 0o600})

export const forgetComputerCopy = async ({mac, id}) => {
  if (!mac) return
  await fs.rm(path.join(boxDirectory(mac), 'kept', String(id)), {recursive: true, force: true})
}

const forgetOnBox = ({shell, id, script = LOOSE_SCRIPT}) =>
  runScript({shell, script, command: `forget ${id} --everything`})

const keptContentsOf = async ({shell, set, script = INSTALLED_SCRIPT}) => {
  const {contents, error} = await firstReadable([
    ...(set.onBox ? [() => boxText({shell, set, script})] : []),
    ...(set.onComputer || !set.onBox ? [() => computerText(set)] : [])])
  if (!set.onBox && error) throw error
  if (!set.onBox || contents && !contents.isWhole) return contents
  const {code, output} = await shell.run(`sh ${script} kept-read ${set.id} dvr`,
    {timeoutMs: 120000})
  const dvr = code === 0 ? parseOrNull(output) : null
  const hasDvr = Boolean(dvr && (dvr.entries.length || dvr.rules.length))
  if (error && !hasDvr) throw error
  if (error) return {...dvr, isWhole: false, isDamaged: true, hasSettings: dvr.rules.length > 0}
  return hasDvr
    ? {...contents, entries: dvr.entries, rules: dvr.rules, unreadable: dvr.unreadable,
      files: {...withoutRecorder(contents.files), ...dvr.files}}
    : contents
}

const firstReadable = async (reads) => {
  let first = null
  for (const read of reads) {
    try {
      return {contents: keptContents(parseKeptSettings(await read()))}
    } catch (error) {
      first ??= error
    }
  }
  return {error: first}
}

export const computerContents = async ({mac, id}) => {
  const {contents} = await firstReadable([() => computerText({mac, id})])
  return contents ?? null
}

const withoutRecorder = (files) => Object.fromEntries(Object.entries(files)
  .filter(([name]) => !/^(autorec|recording)\//.test(name)))

const parseOrNull = (text) => {
  try {
    return keptContents(parseKeptSettings(text))
  } catch {
    return null
  }
}

const boxText = async ({shell, set, script}) => {
  const {code, output} = await shell.run(`sh ${script} kept-read ${set.id}`, {timeoutMs: 120000})
  if (code !== 0) throw new Error(refusal(output) || `Kept set ${set.id} can't be read.`)
  return output
}

const computerText = ({mac, id}) =>
  fs.readFile(path.join(boxDirectory(mac || ''), 'kept', String(id), KEPT_FILE), 'utf8')

const moveFilesBack = async ({shell, set, script}) => {
  const {code, output} = await shell.run(`sh ${script} bring-back ${set.id} 2>&1`,
    {timeoutMs: 600000})
  if (code !== 0) {
    throw withAdvice(new Error(refusal(output) || 'The kept files could not be moved back.'),
      'Nothing was deleted. Run the installer again to carry on.')
  }
  return new Map(output.split('\n')
    .map((line) => /^present\trecordings\/([^\t]+)\trecordings\/([^\t]+)$/.exec(line))
    .filter(Boolean)
    .map(([, kept, placed]) => [`/recordings/${kept}`, `/recordings/${placed}`]))
}

export const moveAllFilesBack = async ({shell, mac, ids}) => {
  const sets = (await findKeptSets({shell, mac})).filter(({id, onBox}) => onBox && ids.includes(id))
  for (const set of sets) {
    const contents = await keptContentsOf({shell, set}).catch(() => null)
    if (contents?.hasRecordings) await moveFilesBack({shell, set, script: INSTALLED_SCRIPT}).catch(() => {})
  }
}

const namesInOtherSets = async ({shell, mac, set, script, contents, present}) => {
  if (!unnamedVideos({contents, present}).length) return []
  const others = (await findKeptSets({shell, mac, script}))
    .filter(({id, onBox, recordings}) => onBox && recordings > 0 && id !== String(set.id))
  const names = await Promise.all(others.map(async (other) => {
    const found = await keptContentsOf({shell, set: other, script}).catch(() => null)
    if (!found?.hasRecordings) return []
    const {output} = await shell.run(`cat ${KEPT_DIR}/${other.id}/moves 2>/dev/null`)
    const places = new Map(output.split('\n').map((line) => line.split('\t'))
      .map(([kept, , place]) => [`/${kept}`, `/${place}`]))
    return found.entries.flatMap(({conf}) => filenamesOf(conf)).map((name) => places.get(name) ?? name)
  }))
  return names.flat()
}

const entriesOfUnnamed = async ({shell, contents, present, now, entries: known, named}) => {
  const entries = []
  const hasTitle = (filename) => known.some((entry) => filenamesOf(entry).includes(present.get(filename)) &&
    titleOf(entry) !== fileTitle(filename))
  for (const filename of unnamedVideos({contents, present})) {
    if (named.includes(present.get(filename)) || hasTitle(filename)) continue
    const file = `${DATA_DIR}/alpine${present.get(filename)}`.replaceAll("'", `'\\''`)
    const {output} = await shell.run(`date -r '${file}' +%s`)
    const savedAt = Number(/^\d+$/m.exec(output)?.[0]) || now
    entries.push(unnamedEntry({filename, savedAt, now, unreadable: contents.unreadable}))
  }
  return entries
}

const createEntry = async ({client, conf}) => {
  try {
    await client.call('dvr/entry/create', {conf})
  } catch (error) {
    if (!error.status) throw error
    const {channel, uri, ...unlinked} = conf
    await client.call('dvr/entry/create', {conf: unlinked})
  }
}

export const restoreContext = async ({client}) => {
  const grid = async (apiPath) => (await client.call(apiPath)).entries || []
  const configs = await grid('dvr/config/grid?limit=100')
  const entries = [...await grid('dvr/entry/grid_finished?limit=5000'),
    ...await grid('dvr/entry/grid_upcoming?limit=5000'),
    ...await grid('dvr/entry/grid_failed?limit=5000')]
  return {
    index: channelIndex({channels: await grid('channel/grid?limit=2000'),
      services: await grid('mpegts/service/grid?limit=2000')}),
    entries,
    rules: await grid('dvr/autorec/grid?limit=1000'),
    events: await grid('epg/events/grid?limit=20000'),
    dvrConfig: (configs.find((config) => !config.name) || configs[0])?.uuid || null,
  }
}

const uuidsOfEntries = ({contents, present, context, now}) => new Map(
  entriesPlan({contents, present, context, now})
    .filter((item) => item.action === 'exists').map((item) => [item.uuid, item.newUuid]))

const uuidsOfRules = ({contents, context}) => new Map(rulesPlan({contents, context})
  .filter((item) => item.action === 'exists').map((item) => [item.uuid, item.newUuid]))

const waitUntilSaved = async ({shell, uuids, seconds, pauseMs}) => {
  const deadline = Date.now() + seconds * 1000
  for (;;) {
    const {output} = await shell.run(`ls -1 ${RECORDER_DVR}/autorec ${RECORDER_DVR}/log 2>/dev/null; sync`)
    const saved = new Set(output.split('\n').map((line) => line.trim()))
    if (uuids.every((uuid) => saved.has(uuid))) return
    if (Date.now() >= deadline) {
      throw withAdvice(new Error('TVHeadend didn\'t save the restored recordings and series.'),
        'Run the installer again to carry on.')
    }
    await new Promise((resolve) => setTimeout(resolve, pauseMs))
  }
}

const confirmEntries = ({entries, entryUuids}) => {
  const missing = entries.filter((item) => item.action === 'create' && item.filenames &&
    !entryUuids.has(item.uuid))
  if (missing.length) {
    throw withAdvice(new Error(`TVHeadend did not list ${missing.length} restored recordings.`),
      'The files are back in the recordings folder. Run the installer again to carry on.')
  }
}

export const currentFiles = async ({shell}) => {
  const read = async (name) => {
    const {code, output} = await readBoxSetting({shell, name})
    if (code === CONNECTION_FAILED) throw new Error('The connection to the box dropped.')
    return output
  }
  await shell.run(`[ -f ${RESTORE_STAGING}/ready ] || rm -rf ${RESTORE_STAGING}`)
  const files = {wifiNetwork: (/^ssid=(.*)$/m.exec(await read('wifi.conf')) || [])[1] || null}
  for (const name of ['settings.conf', 'progress.txt', 'deleted.txt', 'pinned.txt',
    'recorded-episodes.txt', 'stopped-episodes.txt', 'remote-buttons', 'recording-priority.txt',
    ...Object.keys(REPLACED_FILES)]) {
    files[name] = await read(name)
  }
  return files
}

export const stageFiles = async ({shell, files, markers, isReady = true}) => {
  const names = Object.keys(files)
  if (!names.length && !markers.length) return false
  await shell.run(`mkdir -p ${RESTORE_STAGING}`)
  for (const name of names) {
    await shell.upload({data: Buffer.from(files[name]), path: `${RESTORE_STAGING}/${name}`})
  }
  if (names.includes('settings.conf')) await noteSettingsBefore({shell})
  if (markers.length) {
    await shell.upload({data: Buffer.from(markers.filter((name) => MARKERS.includes(name))
      .map((name) => `${name}\n`).join('')), path: `${RESTORE_STAGING}/markers`})
  }
  if (isReady) await shell.upload({data: Buffer.from('ready\n'), path: `${RESTORE_STAGING}/ready`})
  return true
}

const runScript = async ({shell, script, command}) => {
  const {code, output} = await shell.run(`sh ${script} ${command} 2>&1`, {timeoutMs: 300000})
  if (code !== 0) throw new Error(refusal(output) || `"${command}" failed on the box.`)
  return output
}

const notesOf = ({contents, current, files, missing, doubled}) => [
  Object.keys(files).length > 0 &&
    'The settings are used after the next restart.',
  contents.dropped.includes('web-app-pairing') &&
    'Pair phones and computers with the web app again: Settings › Network › Web app.',
  contents.dropped.includes('tailscale') &&
    'If you used Away from home, sign in to Tailscale again on the TV.',
  contents.dropped.includes('bluetooth-remote') &&
    'Pair the Bluetooth remote again: Settings › Power and remote › Bluetooth remote.',
  contents.wifiNetwork && contents.wifiNetwork !== current.wifiNetwork &&
    `The box used the Wi-Fi network "${contents.wifiNetwork}". Join it again in ` +
    'Settings › Network › Wi-Fi.',
  doubled.length > 0 && `Favourites that are the same channel as another one now: ${
    doubled.join(', ')}.`,
  ...missingLines(missing).map((line) => `Not restored. ${line}`),
].filter(Boolean)

export const replacedWords = ({contents, current}) => Object.entries(REPLACED_FILES)
  .filter(([name]) => contents.text[name] !== undefined && lineCount(current[name]) > 0)
  .map(([, words]) => words)

const showKeptPlan = ({ui, set, contents, wanted, current}) => {
  const summary = keptSummary(contents)
  const replaced = contents.isRest ? [] : replacedWords({contents, current})
  ui.title('Kept Freetvbox recordings and settings')
  ui.table([
    ['Kept on', keptDate({id: set.id, kept: contents.kept})],
    ...(wanted.recordings ? [['Recordings', `${set.recordings} (${gigabytes(set.kb)} GB)`]] : []),
    ...(wanted.settings ? [['Settings', settingsWords(summary)],
      ['Series recordings', String(summary.rules)],
      ['Not kept', 'parental lock and Settings PIN (set them again on the TV)'],
      ...(replaced.length ? [['Replaces', `the box's ${replaced.join(', ')}`]] : [])] : []),
    ['Read from', set.onBox ? `${KEPT_DIR}/${set.id}` : 'this computer'],
  ])
  ui.line()
}

const showKeptSets = ({ui, sets}) => {
  ui.title('Kept Freetvbox recordings and settings')
  for (const set of sets) ui.info(`${set.id}  ${keptLine(set)}`)
  ui.line()
}

const keptLine = (set) => `${keptDate(set)}: ${set.onBox
  ? `${set.recordings} recordings (${gigabytes(set.kb)} GB) on the box`
  : 'settings only'}${set.onComputer ? ', settings copy on this computer' : ''}`

const settingsWords = (summary) => [
  summary.settings && 'settings',
  summary.favourites && `${summary.favourites} favourite channels`,
  summary.reminders && `${summary.reminders} reminders`,
  summary.wifiNetwork && `Wi-Fi network name "${summary.wifiNetwork}"`,
].filter(Boolean).join(', ') || 'none (kept before settings were saved)'

const gigabytes = (kb) => (kb * 1024 / 1e9).toFixed(1)

const lineCount = (text) => String(text || '').split('\n').filter((line) => line.trim()).length

const refusal = (output) => /^REFUSED (.*)$/m.exec(String(output))?.[1] || null
