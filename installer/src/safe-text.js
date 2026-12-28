import os from 'node:os'
import {redactSecrets} from './redact.js'

export const quietWriter = (write) => (text) => {
  try {
    Promise.resolve(write(text)).catch(() => {})
  } catch {
    return
  }
}

export const redact = ({text, person: {home, name, computer}}) => {
  const safe = PRIVATE_PATTERNS.reduce((shorter, [pattern, shown]) =>
    shorter.replace(pattern, shown), hideHome({home, text: String(text)}))
  return hideWord({word: computer, shown: '<computer>',
    text: hideWord({word: name, shown: '<user>', text: safe})})
}

export const withoutSecrets = (text) => redactSecrets(String(text))
  .replace(BACKUP_NAME, 'a backup file').replace(COMPUTER_PATH, '<path>')

export const describeError = (error) => {
  if (!(error instanceof Error)) return 'a value that is not an error'
  const frames = String(error.stack ?? '').split('\n').filter((line) => /^\s+at /.test(line))
  return [[error.name, error.code].filter(Boolean).join(' '), ...frames.map(withoutFolders)]
    .join('\n')
}

const BACKUP_NAME = /`[^`]*\.json`|(?<=\bfrom )[^`]+\.json/g
const COMPUTER_PATH =
  /(?:~|\b[A-Za-z]:|\/(?:Users|home|Volumes|private|media|mnt))[\\/][^'"`\n]*/g
const FRAME = /^\s+at (?:(.+?) \()?.*?([^\\/(]+:\d+:\d+)\)?$/

const withoutFolders = (line) => {
  const [, name, place] = FRAME.exec(line) ?? []
  return `    at ${[name, place ?? 'an unknown place'].filter(Boolean).join(' ')}`
}

const PRIVATE_PATTERNS = [
  [/(?:[A-Za-z]:)?[\\/]+(?:Users|home)[\\/]+[^\\/\n"'<>|():]+/gi, '~'],
  [/(?<![0-9a-f])(?:[0-9a-f]{2}[:-]){5}[0-9a-f]{2}(?![0-9a-f])/gi, '<mac>'],
  [/(?<![\d.])(?:\d{1,3}\.){3}\d{1,3}(?![\d.])/g, '<address>'],
  [/(?<![0-9a-z:])(?:fe80|f[cd][0-9a-f]{2}|2[0-9a-f]{3}):[0-9a-f:]*[0-9a-f](?:%\w+)?/gi, '<address>']
]

const hideHome = ({text, home}) =>
  homeSpellings(home).reduce((safe, spelling) => safe.replaceAll(spelling, '~'), text)

const hideWord = ({text, word, shown}) => (word ? text.replace(wholeWord(word), shown) : text)

const homeSpellings = (home) => {
  if (!home || home === '/') return []
  const slashed = home.replaceAll('\\', '/')
  return [home, slashed, encodeURI(slashed)]
}

const wholeWord = (name) =>
  new RegExp(`(?<![\\p{L}\\p{N}])${name.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}(?![\\p{L}\\p{N}])`, 'giu')

export const thisPerson = () => ({home: os.homedir(), name: userName(), computer: computerName()})

const computerName = () => {
  const [name] = os.hostname().split('.')
  return name.length >= SHORTEST_COMPUTER_NAME && name !== 'localhost' ? name : ''
}

const SHORTEST_COMPUTER_NAME = 5

const userName = () => {
  try {
    return os.userInfo().username
  } catch {
    return ''
  }
}
