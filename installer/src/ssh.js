import crypto from 'node:crypto'
import fs from 'node:fs/promises'
import path from 'node:path'
import ssh2 from '../vendor/ssh2/ssh2.cjs'
import {acceptHostKey, hostKeyTypes} from './known-hosts.js'

const SSH_PORT = 22
const CONNECT_TIMEOUT_MS = 15000
const DOWNLOAD_TIMEOUT_MS = 600000
const UPLOAD_TIMEOUT_MS = 180000
const PLACED = 'FILE_PLACED'
const KEEPALIVE_MS = 15000
const KEEPALIVE_MISSES = 4
export const CONNECTION_FAILED = 255
const CIPHERS = ['aes128-ctr', 'aes256-ctr', 'aes128-gcm@openssh.com', 'aes256-gcm@openssh.com']
const HOST_KEY_ALGORITHMS = {
  'ssh-ed25519': ['ssh-ed25519'],
  'ecdsa-sha2-nistp256': ['ecdsa-sha2-nistp256'],
  'ecdsa-sha2-nistp384': ['ecdsa-sha2-nistp384'],
  'ecdsa-sha2-nistp521': ['ecdsa-sha2-nistp521'],
  'ssh-rsa': ['rsa-sha2-512', 'rsa-sha2-256'],
}

export const knownHostsFileFor = (keyFile) => path.join(path.dirname(keyFile), 'known_hosts')

export const knowsHost = ({host, keyFile, port = SSH_PORT}) =>
  hostKeyTypes({file: knownHostsFileFor(keyFile), host, port}).length > 0

export const openSshShell = async ({host, keyFile, port = SSH_PORT}) => {
  const target = {host, port, keyFile}
  const streams = new Set()
  const shell = {
    host,
    kind: 'ssh',
    run: (command, {timeoutMs = 60000} = {}) => runRemote({target, command, timeoutMs}),
    upload: ({data, path, mode = '644'}) => uploadRemote({target, data, path, mode}),
    openStream: (program) => openStream({target, program, streams}),
    download: (path) => downloadRemote({target, path}),
    write: (text) => runRemote({target, command: text.trim(), timeoutMs: 10000})
      .catch(() => null),
    close: () => streams.forEach((stream) => stream.cut()),
  }
  const {code, error} = await shell.run('true', {timeoutMs: CONNECT_TIMEOUT_MS})
  if (error?.code === 'host-key') throw error
  if (code !== 0) {
    throw Object.assign(new Error(`SSH to ${host} failed.`), {code: 'connect', cause: error})
  }
  return shell
}

const runRemote = async ({target, command, input, timeoutMs}) => {
  const {code, output, error} = await execute({target, input, timeoutMs,
    command: `host-shell -c ${quote(command)} 2>&1`,
    timeoutMessage: `Timed out running "${command.slice(0, 60)}" over SSH.`})
  return {code, output: output.toString().replace(/^stty:.*\n/m, '').trim(),
    ...(error ? {error} : {})}
}

const downloadRemote = async ({target, path}) => {
  const {code, output} = await execute({target, timeoutMs: DOWNLOAD_TIMEOUT_MS,
    command: `host-shell -c ${quote(`cat ${quote(path)}`)} 2>/dev/null`,
    timeoutMessage: `Timed out reading ${path} over SSH.`})
  if (code !== 0) throw new Error(`Could not read ${path} over SSH.`)
  return output
}

const uploadRemote = async ({target, data, path, mode}) => {
  const temporary = `${path}.part`
  const expected = crypto.createHash('md5').update(data).digest('hex')
  const {code, output} = await runRemote({target, input: data, timeoutMs: UPLOAD_TIMEOUT_MS,
    command: `cat > '${temporary}' && case "$(md5sum '${temporary}')" in ${expected}*) ` +
      `chmod ${mode} '${temporary}' && mv '${temporary}' '${path}' && echo ${PLACED};; esac`})
  if (code !== 0 || !output.endsWith(PLACED)) throw new Error(`${path} arrived damaged over SSH.`)
  return expected
}

const openStream = async ({target, program, streams}) => {
  const settings = await connectionSettings(target)
  const client = new ssh2.Client()
  return new Promise((resolve, reject) => {
    const fail = (error) => {
      client.destroy()
      reject(settings.refusal() || error)
    }
    client.on('error', fail)
    client.on('close', () => fail(new Error(`The SSH connection to ${target.host} closed.`)))
    client.on('ready', () => client.exec(`host-shell -c ${quote(`exec ${program}`)}`,
      (error, channel) => error ? fail(error)
        : resolve(streamOver({client, channel, streams}))))
    client.connect(settings.options)
  })
}

const streamOver = ({client, channel, streams}) => {
  const closing = []
  const held = []
  let closed = false
  let failWrite = () => {}
  const take = (data) => { held.push(data) }
  const stream = {
    onData: (listener) => {
      channel.off('data', take)
      channel.on('data', listener)
      held.splice(0).forEach(listener)
    },
    onClose: (action) => closed ? action() : closing.push(action),
    write: (data) => new Promise((resolve, reject) => {
      if (closed) return reject(new Error('The SSH connection closed.'))
      failWrite = () => reject(new Error('The SSH connection closed.'))
      channel.write(data, () => resolve())
    }),
    end: () => channel.end(),
    cut: () => client.destroy(),
  }
  const finish = () => {
    if (closed) return
    closed = true
    streams.delete(stream)
    client.destroy()
    failWrite()
    closing.forEach((action) => action())
  }
  streams.add(stream)
  channel.on('data', take)
  channel.stderr.resume()
  channel.on('error', () => {})
  channel.on('close', finish)
  client.on('close', finish)
  return stream
}

const execute = async ({target, command, input, timeoutMs, timeoutMessage}) => {
  const settings = await connectionSettings(target).catch((error) => ({error}))
  if (settings.error) return connectionFailure({error: settings.error})
  return new Promise((resolve, reject) => {
    const client = new ssh2.Client()
    const chunks = []
    let exitCode = CONNECTION_FAILED
    const finish = (settle) => {
      clearTimeout(timer)
      client.destroy()
      settle()
    }
    const timer = setTimeout(() => finish(() => reject(new Error(timeoutMessage))), timeoutMs)
    const fail = (error) => finish(() => resolve(connectionFailure({chunks,
      error: settings.refusal() || error})))
    client.on('error', fail)
    client.on('close', () => fail(new Error(`The SSH connection to ${target.host} closed.`)))
    client.on('ready', () => client.exec(command, (error, channel) => {
      if (error) return fail(error)
      channel.on('data', (data) => chunks.push(data))
      channel.stderr.resume()
      channel.on('error', () => {})
      channel.on('exit', (code) => { exitCode = code })
      channel.on('close', () => finish(() => resolve({code: exitCode,
        output: Buffer.concat(chunks)})))
      channel.end(input)
    }))
    client.connect(settings.options)
  })
}

const connectionFailure = ({error, chunks = []}) =>
  ({code: CONNECTION_FAILED, output: Buffer.concat(chunks), error})

const connectionSettings = async ({host, port, keyFile}) => {
  const file = knownHostsFileFor(keyFile)
  const saved = hostKeyTypes({file, host, port})
  const algorithms = saved.flatMap((type) => HOST_KEY_ALGORITHMS[type] || [])
  let refusal = null
  const hostVerifier = (key) => {
    const accepted = acceptHostKey({file, host, port, key})
    if (!accepted) refusal = changedHostKey({host, file})
    return accepted
  }
  return {
    refusal: () => refusal,
    options: {
      host,
      port,
      username: 'root',
      privateKey: await fs.readFile(keyFile),
      readyTimeout: CONNECT_TIMEOUT_MS,
      keepaliveInterval: KEEPALIVE_MS,
      keepaliveCountMax: KEEPALIVE_MISSES,
      hostVerifier,
      algorithms: {cipher: CIPHERS,
        ...(algorithms.length ? {serverHostKey: algorithms} : {})},
    },
  }
}

const changedHostKey = ({host, file}) => Object.assign(
  new Error(`The SSH host key of the box at ${host} changed, so this computer did not connect.`),
  {code: 'host-key', advice: `If Freetvbox was installed on this box again, delete ${file}, ` +
    'then run the command again.'})

const quote = (text) => `'${text.replace(/'/g, `'\\''`)}'`
