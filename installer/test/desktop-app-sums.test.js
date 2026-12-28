import {test} from 'node:test'
import assert from 'node:assert/strict'
import {spawnSync} from 'node:child_process'
import crypto from 'node:crypto'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {fileURLToPath} from 'node:url'
import {DESKTOP_APPS, DESKTOP_SUMS_FILE, desktopAppFiles} from '../../tools/desktop-app-sums.mjs'
import {signSums, verifySums} from '../../tools/installer-signing.mjs'

const tool = fileURLToPath(new URL('../../tools/desktop-app-sums.mjs', import.meta.url))
const workflow = fs.readFileSync(new URL('../../.github/workflows/desktop-installer.yml',
  import.meta.url), 'utf8')

const FILES = desktopAppFiles('1.0.1')

const contentOf = (name) => `app ${name.replace('1.0.1-', '')}\n`

const folderWith = (names) => {
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'desktop-app-sums-'))
  for (const name of names) fs.writeFileSync(path.join(folder, name), contentOf(name))
  return folder
}

const runAttachStep = ({builds, tag}) => {
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'desktop-app-attach-'))
  fs.cpSync(builds, path.join(folder, 'builds'), {recursive: true})
  fs.writeFileSync(path.join(folder, 'gh'), '#!/bin/sh\nprintf "%s\\n" "$@" > uploaded.txt\n',
    {mode: 0o755})
  const [, script] = /- name: Attach the builds to the release\n[\s\S]*?run: \|\n([\s\S]*)$/
    .exec(workflow)
  const {status, stderr} = spawnSync('bash', ['-e', '-c', script], {cwd: folder, encoding: 'utf8',
    env: {...process.env, PATH: `${folder}:${process.env.PATH}`, TAG: tag}})
  const upload = path.join(folder, 'uploaded.txt')
  return {status, stderr, folder,
    uploaded: fs.existsSync(upload) ? fs.readFileSync(upload, 'utf8').trim().split('\n') : null}
}

const run = (folder, version = '1.0.1') =>
  spawnSync(process.execPath, [tool, folder, version], {encoding: 'utf8'})

test('the workflow attaches each app under its fixed name and a name with the version', () => {
  const {status, stderr, folder, uploaded} = runAttachStep({builds: folderWith(DESKTOP_APPS),
    tag: 'v1.0.1'})
  assert.equal(status, 0, stderr)
  assert.deepEqual(uploaded.slice(0, 4), ['release', 'upload', 'v1.0.1', '--clobber'])
  assert.deepEqual(uploaded.slice(4).sort(), FILES.map((name) => `builds/${name}`).sort())
  for (const name of FILES) {
    assert.equal(fs.readFileSync(path.join(folder, 'builds', name), 'utf8'), contentOf(name))
  }
})

test('the workflow attaches nothing when an app is missing', () => {
  const {status, uploaded} = runAttachStep({builds: folderWith(DESKTOP_APPS.slice(0, 2)),
    tag: 'v1.0.1'})
  assert.notEqual(status, 0)
  assert.equal(uploaded, null)
})

test('the version stands before the name of the system', () => {
  assert.ok(FILES.includes('Freetvbox-Installer-1.0.1-Windows.exe'))
  assert.ok(FILES.includes('Freetvbox-Installer-1.0.1-Mac-Apple-silicon.dmg'))
  assert.deepEqual(FILES.slice(0, 3), DESKTOP_APPS)
})

test('the list holds the version and the checksum of each app, and shasum accepts it', () => {
  const folder = folderWith(FILES)
  const {status, stderr} = run(folder)
  assert.equal(status, 0, stderr)
  const sums = fs.readFileSync(path.join(folder, DESKTOP_SUMS_FILE), 'utf8')
  assert.match(sums, /^# Freetvbox 1\.0\.1\n/)
  const listed = sums.trim().split('\n').slice(1).map((line) => line.split('  '))
  assert.deepEqual(listed, FILES.map((name) =>
    [crypto.createHash('sha256').update(contentOf(name)).digest('hex'), name]))
  const check = spawnSync('shasum', ['-a', '256', '-c', DESKTOP_SUMS_FILE], {cwd: folder})
  assert.equal(check.status, 0, String(check.stderr))
})

test('a missing app or a version that is no version writes no list', () => {
  const partial = folderWith(FILES.slice(1))
  assert.notEqual(run(partial).status, 0)
  assert.match(run(partial).stderr, new RegExp(`${DESKTOP_APPS[0]} is not in`))
  const complete = folderWith(FILES)
  assert.notEqual(run(complete, 'latest').status, 0)
  for (const folder of [partial, complete]) {
    assert.equal(fs.existsSync(path.join(folder, DESKTOP_SUMS_FILE)), false)
  }
})

test('two names of one app with different content write no list', () => {
  const folder = folderWith(FILES)
  fs.writeFileSync(path.join(folder, FILES.at(-1)), 'another build\n')
  const {status, stderr} = run(folder)
  assert.notEqual(status, 0)
  assert.match(stderr, /Freetvbox-Installer-1\.0\.1-Windows\.exe is not the same file as/)
  assert.equal(fs.existsSync(path.join(folder, DESKTOP_SUMS_FILE)), false)
})

test('the installer signature covers the list, and a changed list fails', () => {
  const folder = folderWith(FILES)
  assert.equal(run(folder).status, 0)
  const {privateKey, publicKey} = crypto.generateKeyPairSync('rsa', {modulusLength: 2048})
  const sums = fs.readFileSync(path.join(folder, DESKTOP_SUMS_FILE))
  const signature = signSums({sums, privateKeyPem: privateKey.export({format: 'pem', type: 'pkcs8'})})
  assert.equal(verifySums({sums, signature, publicKey}), true)
  const changed = Buffer.from(String(sums).replace('1.0.1', '1.0.2'))
  assert.equal(verifySums({sums: changed, signature, publicKey}), false)
})
