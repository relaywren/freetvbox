import fs from 'node:fs/promises'
import path from 'node:path'
import crypto from 'node:crypto'
import {fileURLToPath} from 'node:url'

export const REQUIRED_PAYLOAD_FILES = ['home/hook.so', 'home/boot.sh', 'home/update.sh',
  'home/uninstall.sh',
  'data/freetvboxd', 'data/start-freetvboxd.sh', 'data/watchdog.sh', 'data/freetvbox-web',
  'data/freetvbox-games', 'data/freetvbox-media', 'data/freetvbox-recorder',
  'data/start-alpine.sh', 'data/bootstrap-alpine.sh',
  'data/apk-tools-static.apk', 'data/alpine-keys.apk', 'data/ca-certificates-bundle.apk',
  'data/boot-splash.raw', 'copy/receive-files']
export const UPDATE_KEY_FILE = 'home/update-key.pub'
export const EMBEDDED_PAYLOAD_KEY = 'freetvboxEmbeddedPayload'

export const missingPayloadFiles = (manifest) =>
  REQUIRED_PAYLOAD_FILES.filter((name) => !manifest?.files?.[name])

export const updatesPossible = (manifest) => Boolean(manifest?.files?.[UPDATE_KEY_FILE])

export const goodBootCopyCommand = ({installDir}) =>
  `cd ${installDir} && sh -n boot.sh && cp boot.sh boot.sh.good.new && ` +
  'chmod 755 boot.sh.good.new && mv boot.sh.good.new boot.sh.good && sync'

export const cleanRebootCommand = ({installDir}) =>
  `if [ -f ${installDir}/update.sh ]; then ` +
  `setsid sh ${installDir}/update.sh clean-reboot installer </dev/null >/dev/null 2>&1 & ` +
  'else setsid sh -c "sleep 2; reboot" </dev/null >/dev/null 2>&1 & fi'

export const loadPayload = async ({
  embedded = globalThis[EMBEDDED_PAYLOAD_KEY], root = payloadRoot(),
} = {}) => {
  if (embedded) return decodeEmbeddedPayload(embedded)
  const manifest = JSON.parse(await fs.readFile(path.join(root, 'manifest.json'), 'utf8')
    .catch(() => { throw new Error('The installer payload is missing; run scripts/build-payload.sh.') }))
  requireCompletePayload(manifest)
  const payload = emptyPayload(manifest)
  for (const relative of Object.keys(manifest.files)) {
    const [area, name] = relative.split('/')
    payload[area][name] = await fs.readFile(path.join(root, relative))
  }
  return payload
}

export const payloadVersion = async ({root = payloadRoot()} = {}) =>
  JSON.parse(await fs.readFile(path.join(root, 'manifest.json'), 'utf8')).version

export const decodeEmbeddedPayload = ({manifest, files}) => {
  requireCompletePayload(manifest)
  const payload = emptyPayload(manifest)
  for (const [relative, expected] of Object.entries(manifest.files)) {
    const data = Buffer.from(files[relative] || '', 'base64')
    const md5 = crypto.createHash('md5').update(data).digest('hex')
    if (data.length !== expected.bytes || md5 !== expected.md5) throw damagedPayload(relative)
    const [area, name] = relative.split('/')
    payload[area][name] = data
  }
  return payload
}

export const embeddedPayloadModule = ({manifest, files}) => {
  const encoded = Object.fromEntries(Object.entries(files)
    .map(([relative, data]) => [relative, Buffer.from(data).toString('base64')]))
  return `globalThis.${EMBEDDED_PAYLOAD_KEY} = ${JSON.stringify({manifest, files: encoded})}\n`
}

export const receiverOf = (payload) => payload.copy['receive-files']

export const compatFiles = (payload) => {
  const files = payload?.compat || {}
  return {
    required: files['required-symbols.json']
      ? JSON.parse(files['required-symbols.json'].toString()) : null,
    libraryCheck: files['library-check'] || null,
    built: payload?.manifest?.built || null,
  }
}

const emptyPayload = (manifest) => ({manifest, home: {}, data: {}, welcome: {}, compat: {}, copy: {}})

const requireCompletePayload = (manifest) => {
  const missing = missingPayloadFiles(manifest)
  if (missing.length) {
    throw new Error(`The installer payload lacks ${missing.join(', ')}; run scripts/build-payload.sh.`)
  }
}

const payloadRoot = () => path.join(path.dirname(fileURLToPath(import.meta.url)), '..', 'payload')

const damagedPayload = (relative) => Object.assign(
  new Error(`The installer's copy of ${relative} is damaged.`),
  {advice: 'Download the installer again and run it.'})
