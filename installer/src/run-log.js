import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {redact, thisPerson, withoutSecrets} from './safe-text.js'

export const NEW_DISCUSSION = 'https://github.com/furey/freetvbox/discussions/new?category=q-a&'

export const NO_RUN_LOG = {run: ({work}) => work(), begin: () => {}, note: () => {},
  copyText: () => ''}

export const createRunLog = ({folder, version, maxBytes = MAX_FILE_BYTES, person = thisPerson(),
  computer = computerWords(), now = () => new Date()}) => {
  const state = {file: null, startedAt: null, bytes: 0, isCut: false, isEnded: false,
    active: null, outcome: null, report: null, pending: []}

  const append = (text) => {
    try {
      fs.appendFileSync(state.file, text)
      state.bytes += Buffer.byteLength(text)
      return true
    } catch {
      return false
    }
  }

  const lineOf = (text) => `${clock(now())} ${redact({text, person})}\n`

  const start = (kind) => {
    finish()
    const {pending} = state
    Object.assign(state, {file: newFile({folder, kind, now: now()}), startedAt: now(), bytes: 0,
      isCut: false, isEnded: false, active: null, outcome: null, report: null, pending: []})
    if (!state.file) return
    append([`Freetvbox Installer ${version}`, `Computer: ${computer}`,
      `Started: ${day(state.startedAt)} ${clock(state.startedAt)}, process ${process.pid}`, '']
      .join('\n'))
    deleteOldFiles({folder, current: state.file})
    pending.forEach((line) => append(line))
  }

  const write = (text) => {
    if (!state.file || state.isCut) return false
    const line = lineOf(text)
    if (state.bytes + Buffer.byteLength(line) <= maxBytes) return append(line)
    state.isCut = true
    return append(lineOf('This file was cut here, because it reached its limit.'))
  }

  const note = (text) => {
    if (!state.isEnded) return write(text)
    state.pending = [...state.pending, lineOf(text)].slice(-MAX_PENDING)
  }

  const begin = (kind) => { if (state.isEnded) start(kind) }

  const chooseWorkflow = (kind) => { if (state.isEnded || state.outcome) start(kind) }

  const finish = (words = 'closed with nothing done') => {
    if (!state.file || state.isEnded) return
    const result = state.active ? `closed during ${state.active}` : state.outcome ?? words
    append(lineOf(`Result: ${result}. Total time: ${since(state.startedAt, now())}.`))
    state.isEnded = true
  }

  const run = async ({name, work, isLast = true}) => {
    begin(name)
    const {file, active} = state
    const startedAt = now()
    const end = (words, reason) => {
      if (state.file !== file || state.isEnded) return
      Object.assign(state, {active, outcome: `${name}: ${words}`,
        report: {name, reason}})
      write(`${name} ended after ${since(startedAt, now())}: ${words}`)
      if (isLast && !active) finish()
    }
    Object.assign(state, {active: name, report: null})
    write(`${name} started`)
    try {
      const result = await work()
      const {words, reason} = resultOf(result)
      end(words, reason)
      return result
    } catch (error) {
      end(stopWords(error), reasonOf(error))
      throw error
    }
  }

  const fileName = () => state.file && path.basename(state.file)

  const copyText = (limit = COPY_LIMIT) => state.file
    ? shortened({text: textOf(state.file), name: fileName(), limit}) : ''

  const postAddress = () => {
    const {name = 'installer', reason = 'unknown'} = state.report ?? {}
    const body = [`What failed: ${name}`, `End reason: ${reason}`, `Installer: ${version}`,
      `Computer: ${computer}`, `Log file: ${fileName()}`, '',
      'Please paste the copied details below this line.', ''].join('\n')
    const title = `Installer: ${name} failed (${reason})`
    return NEW_DISCUSSION + new URLSearchParams({title, body})
  }

  return {folder, start, write, note, begin, chooseWorkflow, run, finish, copyText, postAddress,
    file: () => state.file}
}

export const withRunLog = ({ui, runLog}) => {
  if (!runLog.write) return ui
  const step = async (label, action) => {
    const startedAt = new Date()
    const tell = (mark) =>
      runLog.write(`${mark} ${withoutSecrets(label)} (${since(startedAt, new Date())})`)
    try {
      const result = await ui.step(label, action)
      tell('✓')
      return result
    } catch (error) {
      tell('✗')
      throw error
    }
  }
  const answered = (key, words) =>
    runLog.write(`question ${ownName(key) ?? 'with no name'}: ${words}`)
  const confirm = async (question, key, ...rest) => {
    const answer = await ui.confirm(question, key, ...rest)
    answered(key, answer ? 'yes' : 'no')
    return answer
  }
  const ask = async (question, key) => {
    const answer = await ui.ask(question, key)
    answered(key, answer ? 'answered' : 'no answer')
    return answer
  }
  const choose = async (question, options, chosen, more) => {
    const picked = await ui.choose(question, options, chosen, more)
    answered(more?.key, `option ${picked + 1} of ${options.length}`)
    return picked
  }
  return {...ui, step, confirm, ask, choose}
}

export const finishAtExit = ({runLog, processEvents = process}) => {
  processEvents.on('exit', () => runLog.finish('stopped'))
  processEvents.on('SIGINT', () => {
    if (processEvents.listenerCount('SIGINT') === 1) processEvents.exit(130)
  })
}

export const ownName = (value) => OWN_NAME.test(value) ? value : null

export const choiceWords = (answers) => Object.entries(answers ?? {})
  .filter(([key]) => ownName(key))
  .map(([key, value]) => `${key} ${typeof value === 'boolean' ? (value ? 'yes' : 'no')
    : ownName(value) ?? 'set'}`).join(', ')

export const computerWords = ({platform = process.platform, release = os.release(),
  arch = process.arch, edition = os.version()} = {}) => {
  if (platform === 'win32') return `${edition} (${release}) ${arch}`
  if (platform !== 'darwin') return `Linux ${release} ${arch}`
  const major = Number(release.split('.')[0])
  const macOs = major < FIRST_DARWIN_NAMED_BY_YEAR ? major - 9 : major + 1
  return `macOS ${macOs} (Darwin ${release}) ${arch}`
}

const MAX_FILE_BYTES = 1024 * 1024
const KEPT_FILES = 20
const MAX_PENDING = 50
const COPY_LIMIT = 18000
const FIRST_DARWIN_NAMED_BY_YEAR = 25
const OWN_NAME = /^[a-z0-9][a-z0-9-]{0,40}$/
const OWN_FILE = /^\d{4}-\d\d-\d\d-\d{6}-[a-z-]+\.log$/

const newFile = ({folder, kind, now}) => {
  try {
    fs.mkdirSync(folder, {recursive: true, mode: 0o700})
    const file = path.join(folder, `${freeStamp({names: ownFilesIn(folder), now})}-${kind}.log`)
    fs.writeFileSync(file, '', {flag: 'wx', mode: 0o600})
    return file
  } catch {
    return null
  }
}

const freeStamp = ({names, now}) => {
  const stamps = Array.from({length: 60}, (_, later) =>
    stampOf(new Date(now.getTime() + later * 1000)))
  return stamps.find((stamp) => names.every((name) => name.slice(0, stamp.length) < stamp)) ??
    stamps.find((stamp) => !names.some((name) => name.startsWith(stamp)))
}

const stampOf = (time) => `${day(time)}-${clock(time).replaceAll(':', '')}`

const ownFilesIn = (folder) => fs.readdirSync(folder, {withFileTypes: true})
  .filter((entry) => entry.isFile() && OWN_FILE.test(entry.name)).map(({name}) => name)

const deleteOldFiles = ({folder, current}) => {
  try {
    ownFilesIn(folder).filter((name) => name !== path.basename(current))
      .sort().reverse().slice(KEPT_FILES - 1)
      .forEach((name) => fs.rmSync(path.join(folder, name), {force: true}))
  } catch {
    return
  }
}

const shortened = ({text, name, limit}) => {
  const title = `Log file: ${name}\n`
  if (title.length + text.length <= limit) return title + text
  const cut = '… The middle was cut here. The file has every line. …\n'
  const room = limit - title.length - cut.length
  const head = text.slice(0, Math.floor(room / 3))
  const tail = text.slice(-Math.floor(room * 2 / 3))
  return title + head.slice(0, head.lastIndexOf('\n') + 1) + cut +
    tail.slice(tail.indexOf('\n') + 1)
}

const textOf = (file) => {
  try {
    return fs.readFileSync(file, 'utf8')
  } catch {
    return ''
  }
}

const resultOf = (result) => {
  if (result?.error) return {words: stopWords(result.error), reason: reasonOf(result.error)}
  const words = result?.cancelled ? 'cancelled'
    : result?.boxes ? `found ${result.boxes.length}`
      : Object.hasOwn(Object(result), 'found') ? (result.found ? 'reached' : 'no-reply')
        : 'finished'
  return {words, reason: words}
}

const reasonOf = (error) => ownName(error?.code) ?? 'stopped'

const stopWords = (error) =>
  `${reasonOf(error)}: ${withoutSecrets(String(error?.message ?? error)).replace(/\.$/, '')}`

const two = (number) => String(number).padStart(2, '0')

const day = (time) =>
  [time.getFullYear(), two(time.getMonth() + 1), two(time.getDate())].join('-')

const clock = (time) =>
  [time.getHours(), time.getMinutes(), time.getSeconds()].map(two).join(':')

const since = (startedAt, now) => {
  const seconds = (now - startedAt) / 1000
  return seconds < 90 ? `${seconds.toFixed(1)} s`
    : `${Math.floor(seconds / 60)} min ${Math.round(seconds % 60)} s`
}
