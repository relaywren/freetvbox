import {test} from 'node:test'
import assert from 'node:assert/strict'
import crypto from 'node:crypto'
import http from 'node:http'
import {execFile, execFileSync} from 'node:child_process'
import {fileURLToPath} from 'node:url'
import {promisify} from 'node:util'
import {createClient, waitForTvheadend} from '../src/tvheadend.js'

const NONCE_MS = 150
const PAUSE_MS = 600
const PASSWORD = 'made-by-the-box-123'
const md5 = (text) => crypto.createHash('md5').update(text).digest('hex')
const pause = (ms) => new Promise((resolve) => setTimeout(resolve, ms))

const fieldsOf = (header) => Object.fromEntries(
  [...header.matchAll(/(\w+)=(?:"([^"]*)"|([^\s,]*))/g)]
    .map(([, name, quoted, bare]) => [name, quoted ?? bare]))

const startTvheadend = async () => {
  const live = new Map()
  const offered = new Map()
  const keep = (nonce, ms) => {
    clearTimeout(live.get(nonce))
    live.set(nonce, setTimeout(() => live.delete(nonce), ms))
  }
  const nonceFor = (socket) => {
    if (!offered.has(socket)) {
      offered.set(socket, crypto.randomBytes(32).toString('base64'))
      keep(offered.get(socket), NONCE_MS)
    }
    return offered.get(socket)
  }
  const isRight = ({method, url, login}) => login.response === md5([
    md5(`${login.username}:tvheadend:${PASSWORD}`), login.nonce, login.nc, login.cnonce, login.qop,
    md5(`${method}:${url}`)].join(':'))
  const refuse = ({response, socket}) => response.writeHead(401, {'www-authenticate':
    `Digest realm="tvheadend", qop=auth, nonce="${nonceFor(socket)}", opaque="x"`}).end('<HTML>')
  const server = http.createServer({keepAliveTimeout: 60000}, async (request, response) => {
    const {method, url, socket, headers} = request
    for await (const _ of request) continue
    if (!headers.authorization) return refuse({response, socket})
    const login = fieldsOf(headers.authorization)
    if (!live.has(login.nonce)) return refuse({response, socket})
    keep(login.nonce, NONCE_MS * 4)
    if (!isRight({method, url, login})) return response.writeHead(403).end('<HTML>')
    response.writeHead(200, {'content-type': 'application/json'}).end('{}')
  })
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve))
  return {url: `http://127.0.0.1:${server.address().port}`, stop: () => {
    server.closeAllConnections()
    server.close()
    live.forEach(clearTimeout)
  }}
}

const withTvheadend = async (work) => {
  const tvheadend = await startTvheadend()
  try {
    await work(tvheadend)
  } finally {
    tvheadend.stop()
  }
}

const save = ({url, password = PASSWORD}) => createClient({url, username: 'admin', password})
  .call('config/save', {node: {tvhtime_tolerance: 5000}})

test('the login works after a pause longer than the life of a TVHeadend nonce', () =>
  withTvheadend(async ({url}) => {
    await waitForTvheadend({client: createClient({url})})
    await pause(PAUSE_MS)
    assert.deepEqual(await save({url}), {})
  }))

test('a pause between two calls with the login does not refuse the second one', () =>
  withTvheadend(async ({url}) => {
    await save({url})
    await pause(NONCE_MS * 6)
    assert.deepEqual(await save({url}), {})
  }))

test('a wrong password stays an error', () => withTvheadend(async ({url}) => {
  await assert.rejects(save({url, password: 'another-password-1'}), {status: 403})
}))

const bunInstalled = (() => {
  try {
    execFileSync('bun', ['--version'], {stdio: 'ignore'})
    return true
  } catch {
    return false
  }
})()

test('the runtime of the released installer logs in after the same pause',
  {skip: !bunInstalled && 'bun is not installed'}, () => withTvheadend(async ({url}) => {
    const source = fileURLToPath(new URL('../src/tvheadend.js', import.meta.url))
    const script = `const {createClient, waitForTvheadend} = await import(${JSON.stringify(source)})
await waitForTvheadend({client: createClient({url: '${url}'})})
await new Promise((resolve) => setTimeout(resolve, ${PAUSE_MS}))
const client = createClient({url: '${url}', username: 'admin', password: '${PASSWORD}'})
console.log(await client.call('config/save', {node: {}})
  .then(() => 'saved', ({message}) => message))`
    const {stdout} = await promisify(execFile)('bun', ['--eval', script])
    assert.equal(stdout.trim(), 'saved')
  }))
