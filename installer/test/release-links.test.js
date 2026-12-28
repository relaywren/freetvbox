import {test} from 'node:test'
import assert from 'node:assert/strict'
import {spawnSync} from 'node:child_process'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {DESKTOP_APPS, DESKTOP_SUMS_FILE, desktopAppFiles, versionedAppName}
  from '../../tools/desktop-app-sums.mjs'
import {DOWNLOAD_PAGES, VERSION_FILES} from '../../tools/set-version.mjs'
import {REPO} from './release-fixtures.js'

const RELEASE_LINK =
  /https:\/\/github\.com\/furey\/freetvbox\/releases\/(latest\/download|download\/[^/\s]+)\/([\w.-]+)/g
const tool = path.join(REPO, 'tools/set-version.mjs')
const buildScript = fs.readFileSync(path.join(REPO, 'tools/build-installer-release.sh'), 'utf8')

const read = (root, file) => fs.readFileSync(path.join(root, file), 'utf8')

const packageVersion = (root) => JSON.parse(read(root, 'installer/package.json')).version

const fixedFiles = () => {
  const programs = [...buildScript.matchAll(/^(?:targets=")?bun-[\w-]+:([\w.-]+)"?$/gm)]
    .map(([, name]) => name)
  const scripts = /^scripts="(.*)"$/m.exec(buildScript)[1].split(' ')
  const sums = /^sums=(.*)$/m.exec(buildScript)[1]
  return [...programs, ...scripts, sums, `${sums}.sig`, ...DESKTOP_APPS, DESKTOP_SUMS_FILE,
    `${DESKTOP_SUMS_FILE}.sig`]
}

const pagesWithLinks = (root) => ['README.md', 'installer/README.md', 'freetvboxd/speed_test.c',
  ...fs.readdirSync(path.join(root, 'docs')).filter((name) => name.endsWith('.md'))
    .map((name) => `docs/${name}`)]

const releaseLinks = (text) => [...text.matchAll(RELEASE_LINK)]
  .map(([url, place, name]) => ({url, place, name}))

const brokenLinks = ({text, version}) => releaseLinks(text).filter(({place, name}) => {
  if (place === 'latest/download') return !fixedFiles().includes(name)
  return place !== `download/v${version}` ||
    ![...fixedFiles(), ...desktopAppFiles(version)].includes(name)
}).map(({url}) => url)

const copyOfVersionFiles = () => {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'set-version-'))
  for (const file of VERSION_FILES) {
    fs.mkdirSync(path.dirname(path.join(root, file)), {recursive: true})
    fs.copyFileSync(path.join(REPO, file), path.join(root, file))
  }
  return root
}

const setVersion = (root, version) =>
  spawnSync(process.execPath, [tool, version, root], {encoding: 'utf8'})

const assertAlignedDownloads = (text) => {
  const table = /^\| Computer +\| Download +\|\n(?:\|.*\n)+/m.exec(text)[0].trimEnd().split('\n')
  assert.equal(table.length, 2 + DESKTOP_APPS.length)
  const pipes = (line) => [...line.matchAll(/\|/g)].map(({index}) => index)
  for (const line of table) assert.deepEqual(pipes(line), pipes(table[0]), line)
}

const assertVersionedDownloads = ({root, version}) => {
  for (const page of DOWNLOAD_PAGES) {
    const names = releaseLinks(read(root, page)).map(({name}) => name)
    for (const app of DESKTOP_APPS) {
      assert.ok(names.includes(versionedAppName({app, version})),
        `${page} has no link to ${app} ${version}; run node tools/set-version.mjs ${version}`)
    }
  }
}

test('each link to a release file names a file that the release has', () => {
  assert.equal(fixedFiles().length, 5 + 4 + 2 + 3 + 2)
  const version = packageVersion(REPO)
  for (const page of pagesWithLinks(REPO)) {
    assert.deepEqual(brokenLinks({text: read(REPO, page), version}), [], page)
  }
})

test('a wrong name, an old version, or a versioned name of the latest release is a broken link', () => {
  const releases = 'https://github.com/furey/freetvbox/releases'
  const broken = [`${releases}/latest/download/Freetvbox-Installer-Linux.exe`,
    `${releases}/latest/download/Freetvbox-Installer-1.0.12-Windows.exe`,
    `${releases}/download/v1.0.11/Freetvbox-Installer-1.0.11-Windows.exe`,
    `${releases}/download/v1.0.12/Freetvbox-Installer-1.0.11-Windows.exe`]
  const working = [`${releases}/latest/download/Freetvbox-Installer-Windows.exe`,
    `${releases}/latest/download/install.sh`,
    `${releases}/download/v1.0.12/Freetvbox-Installer-1.0.12-Windows.exe`]
  assert.deepEqual(brokenLinks({text: [...broken, ...working].join('\n'), version: '1.0.12'}), broken)
})

test('a public release links to the desktop apps with its version in the name', (t) => {
  const version = packageVersion(REPO)
  if (version.startsWith('0.')) return t.skip('a development version has no public release')
  assertVersionedDownloads({root: REPO, version})
})

test('set-version writes the version into the programs and the links at each release', () => {
  const root = copyOfVersionFiles()
  for (const version of ['1.0.12', '1.0.12', '1.10.10', '2.0.0']) {
    const {status, stderr} = setVersion(root, version)
    assert.equal(status, 0, stderr)
    assert.equal(packageVersion(root), version)
    assert.match(read(root, 'freetvboxd/freetvboxd.c'),
      new RegExp(`^#define FREETVBOXD_VERSION "${version}"$`, 'm'))
    assertVersionedDownloads({root, version})
    for (const page of DOWNLOAD_PAGES) {
      const text = read(root, page)
      assert.deepEqual(brokenLinks({text, version}), [], page)
      assertAlignedDownloads(text)
      for (const app of DESKTOP_APPS) {
        const name = versionedAppName({app, version})
        assert.ok(text.includes(`[${name}](https://github.com/furey/freetvbox/releases/download/` +
          `v${version}/${name})`), `${page}: ${name}`)
      }
    }
  }
})

test('set-version changes nothing when a link is missing or the version is no release', () => {
  const root = copyOfVersionFiles()
  const page = path.join(root, DOWNLOAD_PAGES.at(-1))
  fs.writeFileSync(page, fs.readFileSync(page, 'utf8').replace(/^\| Windows 10 or 11.*\n/m, ''))
  const before = VERSION_FILES.map((file) => read(root, file))
  const missing = setVersion(root, '1.0.12')
  assert.equal(missing.status, 1)
  assert.match(missing.stderr, /Freetvbox-Installer-Windows\.exe/)
  for (const version of ['latest', '0.134.0', 'v1.0.12']) {
    assert.notEqual(setVersion(root, version).status, 0)
  }
  assert.deepEqual(VERSION_FILES.map((file) => read(root, file)), before)
})
