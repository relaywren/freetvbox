import fs from 'node:fs/promises'
import path from 'node:path'
import {ONE_OFFS, keptChannelMatch, restoredFiles, rulesPlan} from './kept-settings.js'
import {buttonName, namesOf, unmatchedParts} from './kept-rest.js'
import {missingLines} from './not-restored.js'
import {currentFiles, restoreContext, stageFiles} from './kept.js'
import {REGEX_SYNTAX, SAME_SHOW_SUFFIX} from './fetch-series.js'
import {withAdvice} from './ui.js'

export const BACKUP_FORMAT = 'freetvbox-backup'
export const BACKUP_VERSION = 1
export const BACKUP_BYTES_LIMIT = 256 * 1024
export const LEFT_OUT_SETTINGS = ['away_from_home', 'share_tuners', 'share_tuner_count',
  'resolution', 'picture_rate', 'intro_hold_ms']

const CHANNELS_LIMIT = 400
const SERIES_LIMIT = 200
const STREAMS_LIMIT = 100
const KEYS = ['up', 'down', 'left', 'right', 'ok', 'back', 'volup', 'voldown', 'mute', 'text']
const KEYS_NEEDED = KEYS.slice(0, 6)
const EXTRA_BUTTONS = Array.from({length: 8}, (_, index) => `extra_${index + 1}`)
const BUTTONS = ['netflix', 'apps', ...EXTRA_BUTTONS]
const PLACES = ['nothing', 'live_tv', 'guide', 'recordings', 'radio', 'games', 'search', 'channel']
const RULE_NUMBERS = {start_extra: 240, stop_extra: 240, pri: 6, record: 63, maxcount: 9999,
  maxsched: 9999, retention: 2147483647, removal: 2147483647, minduration: 86400,
  maxduration: 86400}
const FIELDS_LIMIT = 400
const LEFT_OUT_LIMIT = 1000

export const readBackupFile = async (file) => {
  const found = await fs.stat(file)
  const {size} = found
  if (found.isDirectory()) throw isAFolder()
  if (size > BACKUP_BYTES_LIMIT) throw notABackup()
  const bytes = await fs.readFile(file)
  return {name: path.basename(file), backup: parseBackup(textOf(bytes))}
}

export const parseBackup = (text) => {
  const backup = parsed(text)
  if (!isObject(backup) || backup.format !== BACKUP_FORMAT) throw notABackup()
  if (!whole(backup.version, 1, 1e9)) throw damaged()
  if (backup.version > BACKUP_VERSION) {
    throw withAdvice(new Error('This backup needs a newer version of Freetvbox.'),
      'Run the newest Freetvbox installer.')
  }
  if (repeatsAKey(text) || !goodBackup(backup)) throw damaged()
  return backup
}

export const restoreBackupFile = async ({shell, client, ui, chosen, now = Date.now() / 1000}) => {
  try {
    const result = await ui.step(`Restore the settings from ${chosen.name}`,
      () => restoreOn({shell, client, backup: chosen.backup, now}))
    for (const note of result.notes) ui.info(note)
    return {brought: true, ...result}
  } catch (error) {
    ui.warn(`${error.cause?.message || error.message} The backup file is unchanged. Restore it ` +
      'in the web app: Settings › System › Back up and restore.')
    return {brought: false, failed: true, reason: error.cause?.message || error.message}
  }
}

export const contentsOf = (backup) => {
  const channels = [...backup.favourites, ...backup.hidden_channels,
    ...backup.series.map(({channel}) => channel).filter(Boolean)]
  return {
    dropped: [], markers: [], entries: [], unreadable: [], wifiNetwork: null,
    channels: new Map(channels.map(({uuid, number, name}) => [uuid, {number, name}])),
    rules: backup.series.map(({id, channel, rule}) =>
      ({uuid: id, conf: {...rule, channel: channel?.uuid ?? '',
        enabled: rule.enabled !== false && titleWrittenByBox(rule.title)}})),
    text: {
      'settings.conf': lines(Object.entries(backup.settings)
        .filter(([key]) => !LEFT_OUT_SETTINGS.includes(key)).map((pair) => pair.join('='))),
      'favourites.txt': channelLines(backup.favourites),
      'hidden-channels.txt': channelLines(backup.hidden_channels),
      'recording-priority.txt': lines(backup.priority),
      ...(backup.streams && {'streams.json': `${JSON.stringify({streams: backup.streams
        .map(({id, name, address, radio}) => ({id, name, address, radio}))})}\n`}),
      ...(backup.remote_keys && {'remote-keys.txt': lines(KEYS
        .filter((key) => backup.remote_keys[key]).map((key) => `${key} ${backup.remote_keys[key]}`))}),
    },
  }
}

export const titleWrittenByBox = (title) => {
  const escaped = `\\\\[${[...REGEX_SYNTAX].map((character) => `\\${character}`).join('')}]`
  const plainOnes = `[^${[...REGEX_SYNTAX].map((character) => `\\${character}`).join('')}]`
  const literal = `(?:${escaped}|${plainOnes})+`
  const show = title.endsWith(SAME_SHOW_SUFFIX) && title.startsWith('^') &&
    new RegExp(`^${literal}$`, 's').test(title.slice(1, -SAME_SHOW_SUFFIX.length))
  return show || new RegExp(`^(?:\\\\b)?${literal}(?:\\\\b)?$`, 's').test(title)
}

export const repeatsAKey = (text) => {
  const open = []
  for (const [token] of text.matchAll(/"(?:[^"\\]|\\.)*"(?:\s*:)?|[{}[\]]/gs)) {
    if (token === '{') open.push(new Set())
    else if (token === '[') open.push(null)
    else if (token === '}' || token === ']') open.pop()
    else if (token.endsWith(':')) {
      const key = JSON.parse(token.slice(0, -1))
      const keys = open.at(-1)
      if (!keys || keys.has(key) || keys.size >= FIELDS_LIMIT) return true
      keys.add(key)
    }
  }
  return false
}

export const buttonsText = ({buttons, index}) => lines(BUTTONS.filter((name) => buttons[name])
  .map((name) => {
    const {place, channel, code} = buttons[name]
    const button = code ? `${name} ${code}` : name
    if (place !== 'channel') return `${button}=${place}`
    const match = keptChannelMatch(index, channel)
    if (match) return `${button}=channel ${match.uuid}`
    return code && `${button}=nothing`
  }).filter(Boolean))

const restoreOn = async ({shell, client, backup, now}) => {
  const contents = contentsOf(backup)
  const rules = rulesPlan({contents, context: await restoreContext({client})})
  for (const {conf} of rules.filter(({action}) => action === 'create')) {
    await client.call('dvr/autorec/create', {conf})
  }
  const context = await restoreContext({client})
  const ruleUuids = new Map(rulesPlan({contents, context})
    .filter(({action}) => action === 'exists').map(({uuid, newUuid}) => [uuid, newUuid]))
  const files = restoredFiles({contents, context, current: await currentFiles({shell}),
    entryUuids: new Map(), ruleUuids, now})
  if (backup.remote_buttons) {
    files['remote-buttons'] = buttonsText({buttons: backup.remote_buttons, index: context.index})
  }
  await stageFiles({shell, files, markers: []})
  const switchedOff = backup.series.filter(({rule}) => !titleWrittenByBox(rule.title))
    .map(({rule}) => rule.name)
  const leftOut = backup.series_left_out.map(({name}) => name || 'Untitled')
  const found = namesOf(unmatchedParts({contents, context, rules, ruleUuids, now}))
  const missing = {...found, leftOut,
    buttons: missedButtons({buttons: backup.remote_buttons, index: context.index})}
  return {
    missing,
    rules: rules.length - found.series.length,
    favourites: linesIn(files['favourites.txt']),
    settings: true,
    notes: [
      'The settings are used after the next restart.',
      switchedOff.length && `Series recordings that are paused, because Freetvbox did not write ` +
        `their title pattern: ${switchedOff.join(', ')}.`,
      ...missingLines(missing).map((line) => `Not restored. ${line}`),
    ].filter(Boolean),
  }
}

const missedButtons = ({buttons = {}, index}) => Object.entries(buttons)
  .filter(([, {place, channel}]) => place === 'channel' && !isStreamId(channel.uuid) &&
    !keptChannelMatch(index, channel))
  .map(([name]) => buttonName(name))

const textOf = (bytes) => {
  try {
    return new TextDecoder('utf-8', {fatal: true}).decode(bytes)
  } catch {
    throw notABackup()
  }
}

const parsed = (text) => {
  try {
    return JSON.parse(text)
  } catch {
    return null
  }
}

const notABackup = () => withAdvice(new Error('That file is not a Freetvbox backup.'),
  'Choose a file whose name starts with freetvbox-backup.')

const isAFolder = () => withAdvice(new Error('That is a folder, not a backup file.'),
  'Type the path of the backup file inside it.')

const damaged = () => withAdvice(new Error('This backup file is damaged.'),
  'Choose another backup file.')

const goodBackup = (backup) => whole(backup.saved_at, 1, 1e11) && goodSettings(backup.settings) &&
  listOf(backup.favourites, CHANNELS_LIMIT, goodChannel) &&
  listOf(backup.hidden_channels, CHANNELS_LIMIT, goodChannel) &&
  (backup.streams === undefined || listOf(backup.streams, STREAMS_LIMIT, goodStream)) &&
  listOf(backup.series, SERIES_LIMIT, goodSeries) &&
  listOf(backup.series_left_out, LEFT_OUT_LIMIT, (rule) => isObject(rule) && isUuid(rule.id) &&
    plain(rule.name, 200, true)) &&
  listOf(backup.priority, SERIES_LIMIT + 1, (id) => id === ONE_OFFS || isUuid(id)) &&
  (backup.remote_keys === undefined || goodKeys(backup.remote_keys)) &&
  (backup.remote_buttons === undefined || goodButtons(backup.remote_buttons, backup.remote_keys))

const goodSettings = (settings) => isObject(settings) && Object.keys(settings).length <= 300 &&
  Object.entries(settings).every(([key, value]) => /^[a-z0-9_]{1,40}$/.test(key) &&
    (key === 'menu_title_name' ? plain(value, 64, true)
      : typeof value === 'string' && /^-?\d{1,7}$/.test(value) && Math.abs(Number(value)) <= 1e6))

const goodStream = (stream) => isObject(stream) && isStreamId(stream.id) &&
  plain(stream.name, 63) && plain(stream.address, 1024) &&
  /^https?:\/\/[^\s"<>\\]+$/i.test(stream.address) && typeof stream.radio === 'boolean'

const goodChannel = (channel) => isObject(channel) &&
  (isUuid(channel.uuid) || isStreamId(channel.uuid)) &&
  whole(channel.number, 0, 99999) && plain(channel.name, 200)

const goodSeries = (series) => isObject(series) && isUuid(series.id) &&
  (series.channel === undefined || goodChannel(series.channel)) && goodRule(series.rule)

const goodRule = (rule) => isObject(rule) && plain(rule.name, 200) && plain(rule.title, 300) &&
  Object.entries(rule).every(([field, value]) => goodRuleField(field, value))

const goodRuleField = (field, value) => {
  if (['name', 'title'].includes(field)) return true
  if (field === 'comment') return plain(value, 200, true)
  if (['enabled', 'fulltext', 'mergetext'].includes(field)) return typeof value === 'boolean'
  if (['start', 'start_window'].includes(field)) {
    return typeof value === 'string' && /^(Any|([01]\d|2[0-3]):[0-5]\d)$/.test(value)
  }
  if (field === 'weekdays') return listOf(value, 7, (day) => whole(day, 1, 7))
  return Object.hasOwn(RULE_NUMBERS, field) && whole(value, 0, RULE_NUMBERS[field])
}

const goodKeys = (keys) => {
  if (!isObject(keys) || !Object.entries(keys).every(([key, code]) =>
    KEYS.includes(key) && typeof code === 'string' && /^[0-9a-f]{8}$/.test(code))) return false
  return KEYS_NEEDED.every((key) => Number(`0x${keys[key]}`)) && codesDiffer(usedCodes(keys))
}

const goodCode = ({name, code}) => EXTRA_BUTTONS.includes(name)
  ? typeof code === 'string' && /^[0-9a-f]{8}$/.test(code) && Number(`0x${code}`) > 0
  : code === undefined

const goodButtons = (buttons, keys = {}) => isObject(buttons) &&
  codesDiffer([...Object.values(buttons).map((button) => button?.code), ...usedCodes(keys)]) &&
  Object.entries(buttons).every(([name, button]) => BUTTONS.includes(name) && isObject(button) &&
    PLACES.includes(button.place) && goodCode({name, code: button.code}) &&
    (button.place === 'channel' ? goodChannel(button.channel) : button.channel === undefined))

const codesDiffer = (codes) => {
  const given = codes.filter(Boolean)
  return new Set(given).size === given.length
}

const usedCodes = (keys) => Object.values(keys).filter((code) => Number(`0x${code}`))

const listOf = (list, limit, good) => Array.isArray(list) && list.length <= limit &&
  list.every((item) => good(item))

const isObject = (value) => typeof value === 'object' && value !== null && !Array.isArray(value)

const isUuid = (value) => typeof value === 'string' && /^[0-9a-f]{32}$/.test(value)

const isStreamId = (value) => typeof value === 'string' && /^stream-[0-9a-f]{16}$/.test(value)

const whole = (value, low, high) => Number.isInteger(value) && value >= low && value <= high

const plain = (value, limit, mayBeEmpty = false) => typeof value === 'string' &&
  Buffer.byteLength(value) <= limit && (mayBeEmpty || value.length > 0) &&
  !/[\u0000-\u001f\u007f]/.test(value)

const lines = (list) => list.map((line) => `${line}\n`).join('')

const channelLines = (channels) => lines(channels.map(({uuid, number, name}) =>
  [uuid, number, name].join('\t')))

const linesIn = (text) => String(text || '').split('\n').filter(Boolean).length
