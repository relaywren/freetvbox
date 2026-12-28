import {driveScript, MARK_TEXT, WORK_DIR} from './drive-script.js'
import {withAdvice} from './ui.js'

export const DRIVE_GUIDE = 'https://furey.github.io/freetvbox/hard-drive'
export const DRIVE_WORD = 'set up'
export const DRIVE_QUESTION = `Type "${DRIVE_WORD}" to go on: `
export const UNTRIED = 'This feature is currently untested.'
export const HELPER_LINE = 'Use a current AI model as an assistant. Give it the guide and each ' +
  'message you see here, and stop if something doesn\'t match.'
export const BIG_DRIVE_LINE = 'This drive is bigger than 1 TB. Some owners couldn\'t get a 2 TB ' +
  'drive to work with the Fetch software.'

export const inspectDrive = async ({shell, onReading = () => {}, ...timing}) => {
  await uploadScript({shell})
  const {output} = await shell.run(`sh ${SCRIPT_FILE} look`, {timeoutMs: LOOK_MS})
  const seen = parseLines(output)
  if (seen.stop) throw problemOf(seen.stop)
  if (!seen.state || !seen.sectors) throw unknownStop()
  const drive = {state: seen.state === 'unfinished' ? 'unfinished' : 'empty', model: seen.model,
    sectors: seen.sectors, name: driveName(seen), isBig: Number(seen.sectors) > ONE_TB_SECTORS}
  if (drive.state === 'unfinished') return drive
  onReading()
  const run = await startScript({shell, args: 'read', ...timing})
  await run.reach('done')
  return drive
}

export const agreeInTerminal = async ({ui, drive}) => {
  ui.title(drive.state === 'unfinished' ? 'Unfinished hard drive' : 'Empty hard drive')
  ui.table([
    ['Hard drive', drive.name],
    ['State', drive.state === 'unfinished'
      ? 'an earlier set-up by this installer didn\'t finish' : 'empty'],
  ])
  ui.line()
  ui.warn(UNTRIED)
  if (drive.isBig) ui.warn(BIG_DRIVE_LINE)
  ui.info('The installer can prepare this drive now, then install Freetvbox on it.')
  ui.info(HELPER_LINE)
  ui.info(`Guide: ${DRIVE_GUIDE}`)
  ui.line()
  if (!ui.interactive()) throw needsPerson()
  const answer = await ui.ask(DRIVE_QUESTION)
  return answer?.trim().toLowerCase() === DRIVE_WORD
}

export const setUpDrive = async ({shell, ui, drive, ...timing}) => {
  if (!/^[\w .-]*$/.test(drive.model) || !/^\d+$/.test(drive.sectors)) throw unknownStop()
  await uploadScript({shell})
  let run
  await ui.step('Check again that the hard drive is empty', async () => {
    run = await startScript({shell, args: `prepare ${drive.sectors} '${drive.model}'`, ...timing})
    await run.reach('write')
  })
  await ui.step('Set up the hard drive', () => run.reach('test'))
  await ui.step('Write and read a test file on the hard drive', () => run.reach('done'))
  await shell.run(`rm -rf ${WORK_DIR}`)
}

export const markCommand = ({root = ''} = {}) => 'dd if=' + `${root}/dev/sda bs=4096 skip=255 ` +
  `count=1 2>/dev/null | tr -d '\\000' | grep -q '^${MARK_TEXT}' && echo UNFINISHED; true`

export const driveName = ({model, sectors}) => [model, sizeName(sectors)].filter(Boolean).join(', ')

const SCRIPT_FILE = `${WORK_DIR}/run.sh`
const LOG_FILE = `${WORK_DIR}/log`
const LOOK_MS = 120000
const SILENT_MS = 900000
const POLL_MS = 2000
const ONE_TB_SECTORS = 1953525168
const STAGES = ['check', 'write', 'test', 'done']

const uploadScript = async ({shell}) => {
  await shell.run(`mkdir -p ${WORK_DIR}`)
  await shell.upload({data: Buffer.from(driveScript()), path: SCRIPT_FILE})
}

const startScript = async ({shell, args, pollMs = POLL_MS, silentMs = SILENT_MS}) => {
  const {code} = await shell.run(`rm -f ${LOG_FILE}; setsid sh ${SCRIPT_FILE} ${args} ` +
    `</dev/null >${LOG_FILE} 2>&1 & sleep 1; [ -f ${LOG_FILE} ]`)
  if (code !== 0) throw unknownStop()
  return {reach: (stage) => waitForStage({shell, stage, pollMs, silentMs})}
}

const waitForStage = async ({shell, stage, pollMs, silentMs}) => {
  let last = ''
  let changedAt = Date.now()
  let endedBefore = false
  for (;;) {
    const {output} = await shell.run(`cat ${LOG_FILE}; ` +
      `grep -q freetvbox-drive "/proc/$(cat ${WORK_DIR}/pid)/cmdline" 2>/dev/null || echo ENDED`)
      .catch((error) => { throw withAdvice(error, LOST_ADVICE) })
    const seen = parseLines(output)
    if (seen.stop) throw problemOf({...seen.stop, stage: seen.stage})
    if (STAGES.indexOf(seen.stage) >= STAGES.indexOf(stage)) return
    if (output !== last) changedAt = Date.now()
    last = output
    if ((seen.ended && endedBefore) || Date.now() - changedAt > silentMs) {
      throw problemOf({code: 'unknown', stage: seen.stage})
    }
    endedBefore = seen.ended
    await new Promise((resolve) => setTimeout(resolve, pollMs))
  }
}

const parseLines = (output) => {
  const valueOf = (name) => output.split('\n').map((line) => line.trim())
    .filter((line) => line.startsWith(`${name} `)).pop()?.slice(name.length + 1)
  const [code, ...detail] = valueOf('STOP')?.split(' ') ?? []
  return {stop: code && {code, detail: detail.join(' ').trim()}, stage: valueOf('STAGE'),
    state: valueOf('STATE'), sectors: valueOf('SECTORS'), model: valueOf('MODEL') ?? '',
    ended: /^ENDED$/m.test(output)}
}

const sizeName = (sectors) => {
  const gigabytes = Math.round(Number(sectors) * 512 / 1e9)
  return gigabytes < 1000 ? `${gigabytes} GB` : `${Number((gigabytes / 1000).toFixed(1))} TB`
}

const NEVER_ERASES = 'Freetvbox never erases a drive with something on it.'
const RESTART = 'Switch the box off and on at the wall and put it in Service Mode again. Then ' +
  'run install again.'
const LOST_ADVICE = 'The set-up can still be running on the box. Leave the box on for 5 ' +
  'minutes, then run install again.'
const STOPPED_PART_WAY = `The drive isn't ready yet. ${RESTART}`

const NOT_EMPTY = ['The hard drive in this box isn\'t empty, and the installer can\'t use it as it is.',
  `${NEVER_ERASES} If it's the drive that came with the box, don't wipe it: start a discussion ` +
  'on GitHub. If it\'s another drive, keep what you want from it, then wipe all of it on a ' +
  'computer. A quick format or deleted partitions leave old data behind, so they aren\'t ' +
  `enough. Guide: ${DRIVE_GUIDE}`]

export const PROBLEMS = {
  'no-drive': ['The box has no internal hard drive; Freetvbox needs one for TV recordings.',
    'If you just put a drive in, unplug the box and check that the drive is pushed all the way ' +
    `in. Guide: ${DRIVE_GUIDE}`],
  'only-usb': ['The box has a USB drive but no internal hard drive.',
    'Freetvbox needs a drive inside the box. Take the USB drive out.'],
  'more-drives': ['More than one drive is connected to the box.',
    `Take every USB drive out of the box. ${RESTART}`],
  'unknown-port': ['The hard drive is on a connection the installer doesn\'t recognise.',
    'Start a discussion on GitHub and add this text: '],
  'not-service-mode': ['The box isn\'t in Service Mode, so its hard drive can\'t be set up.',
    'Put the box in Service Mode, then run install again.'],
  'too-small': ['The hard drive is too small.', 'The installer sets up drives from 100 GB to 2 TB.'],
  'too-big': ['The hard drive is too big.', 'The installer sets up drives from 100 GB to 2 TB.'],
  'sector-size': ['The box can\'t use this type of hard drive.',
    'Use a drive with 512-byte sectors (512n or 512e, not 4Kn).'],
  'read-only': ['The hard drive can\'t be written to.', 'Try another drive.'],
  'read-error': ['The hard drive has a read error.', 'The drive may be failing or not pushed all ' +
    'the way in. If there are recordings on it, don\'t erase it.'],
  'has-partition': NOT_EMPTY,
  'not-empty': NOT_EMPTY,
  'other-mark': NOT_EMPTY,
  'other-table': NOT_EMPTY,
  'other-data': NOT_EMPTY,
  mounted: ['The hard drive is in use.', RESTART],
  changed: ['The hard drive isn\'t the same as before.', RESTART],
  'still-running': ['An earlier check or set-up of the hard drive is still running.',
    'Wait 5 minutes, then run install again.'],
  'restart-needed': ['The box hasn\'t picked up the changes to the hard drive yet.',
    STOPPED_PART_WAY],
  'write-failed': ['The hard drive didn\'t save what was written to it.', STOPPED_PART_WAY],
  'format-failed': ['The hard drive couldn\'t be formatted.', STOPPED_PART_WAY],
  'no-partition-file': ['The hard drive couldn\'t be formatted.', STOPPED_PART_WAY],
  'test-failed': ['The test file on the hard drive didn\'t work.', STOPPED_PART_WAY],
}

export const problemOf = ({code, detail, stage}) => {
  const [message, unchangedAdvice] = PROBLEMS[code] ?? UNKNOWN
  const hasWritten = ['write', 'test', 'done'].includes(stage)
  const advice = hasWritten ? STOPPED_PART_WAY : unchangedAdvice
  const shownDetail = code === 'unknown-port' ? detail : ''
  return Object.assign(withAdvice(new Error(message), `${advice}${shownDetail}`),
    {code: `drive-${code}`, detail})
}

export const shortProblemOf = (error) => {
  const code = error?.code
  if (typeof code !== 'string' || !code.startsWith('drive-')) return null
  const [message] = PROBLEMS[code.slice('drive-'.length)] ?? UNKNOWN
  if (message === NOT_EMPTY[0]) return 'Can’t use this hard drive'
  return code === 'drive-no-drive' ? 'No hard drive found' : 'Hard drive problem'
}

const UNKNOWN = ['The hard drive check stopped for an unknown reason.', RESTART]

const unknownStop = () => problemOf({code: 'unknown', detail: ''})

const needsPerson = () => Object.assign(withAdvice(
  new Error('Someone has to agree to set up a hard drive.'),
  'Run the command in a terminal window without --yes.'), {code: 'drive-needs-person'})
