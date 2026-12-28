export const redactSecrets = (value, key = '') => {
  if (PRIVATE_KEY.test(key) && ['string', 'number'].includes(typeof value)) return MASK
  if (typeof value === 'string') return redactText(value)
  if (Array.isArray(value)) return value.map((entry) => redactSecrets(entry))
  if (value && typeof value === 'object') {
    return Object.fromEntries(Object.entries(value)
      .map(([name, entry]) => [name, redactSecrets(entry, name)]))
  }
  return value
}

const MASK = '********'
const PRIVATE_KEY = /serial|macaddr|ethaddr|psk|passw|passphrase|secret|token|^mac$/i
const WORD = String.raw`"(?:[^"\\]|\\.)*"|'[^']*'`
const NAMED = new RegExp(String.raw`(["']?)\b(\w*(?:psk|passwd|password|passphrase|secret|token|` +
  String.raw`serial|macaddr|ethaddr)\w*|pass|key|pin)\1(\s*=\s*)(${WORD}|\S*)`, 'gi')
const JSON_NAMED = new RegExp(String.raw`(["'])(\w*(?:psk|passwd|password|passphrase|secret|token|` +
  String.raw`serial|macaddr|ethaddr)\w*|pass|key|pin)\1(\s*:\s*)(${WORD}|[^\s,}]+)`, 'gi')
const PLAIN_NAMED = /\b(psk|passphrase|serial(?: ?(?:number|no))?)(\s*:\s*)("[^"]*"|\S+)/gi
const MAC = /\b[0-9a-f]{2}([:-])[0-9a-f]{2}(\1[0-9a-f]{2}){4}\b/gi
const BARE_MAC = /\b(?=\d*[a-f])[0-9a-f]{12}\b/gi
const BOX_NAME = /\b(freetvbox[-_])[0-9a-f]{4}(?![0-9a-z])/gi
const IPV4 = /(?<![\d.])(\d{1,3})\.(\d{1,3})\.\d{1,3}\.\d{1,3}(?![\d.])/g
const IPV6 = /(?<![\w:])(?=[0-9a-f:]*::|(?:[0-9a-f]{0,4}:){4})(?=[:]*[0-9a-f])[0-9a-f:]{3,}(?:%\w+)?/gi

const redactText = (text) => text
  .replace(JSON_NAMED, `$1$2$1$3"${MASK}"`)
  .replace(NAMED, `$1$2$1$3${MASK}`)
  .replace(PLAIN_NAMED, `$1$2${MASK}`)
  .replace(/\b(set_pmk|wsec_key|passphrase)\s+("[^"]*"|'[^']*'|\S+)/gi, `$1 ${MASK}`)
  .replace(MAC, MASK)
  .replace(BARE_MAC, MASK)
  .replace(BOX_NAME, '$1****')
  .replace(IPV6, MASK)
  .replace(IPV4, (address, first, second) =>
    isHomeAddress({first: Number(first), second: Number(second)}) ? address : MASK)

const isHomeAddress = ({first, second}) => [0, 10, 127, 255].includes(first) ||
  (first === 192 && [0, 168].includes(second)) ||
  (first === 172 && second >= 16 && second <= 31) || (first >= 224 && first <= 239)
