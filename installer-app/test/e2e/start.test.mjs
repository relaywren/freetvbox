import {test} from 'node:test'
import assert from 'node:assert/strict'
import {spawn} from 'node:child_process'
import fs from 'node:fs/promises'
import os from 'node:os'
import path from 'node:path'
import {fileURLToPath} from 'node:url'
import {_electron as electron} from 'playwright-core'
import electronPath from 'electron'

const appDir = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..')
const WAIT_MS = 30000
const CLOSE = '2'
const HAS_DRAWN = /The window has drawn with graphics step \d/
const HAS_GIVEN_UP = /Dialog answer: Close/

const prepare = async (t, env = {}) => {
  const home = await fs.mkdtemp(path.join(os.tmpdir(), 'freetvbox-installer-start-'))
  const userData = path.join(home, 'user-data')
  await fs.mkdir(userData)
  t.after(async () => {
    for (const pid of pidsOf(await readLog(userData))) stop(pid)
    await fs.rm(home, {recursive: true, force: true, maxRetries: 10, retryDelay: 200})
  })
  return {userData, env: {...process.env, FREETVBOX_FAKE_BOX: '1', FREETVBOX_QUIET_WINDOW: '1',
    FREETVBOX_FAKE_STEP_MS: '20', FREETVBOX_HOME: path.join(home, 'state'),
    FREETVBOX_USER_DATA: userData, FREETVBOX_DIALOG_ANSWER: CLOSE, ...env}}
}

const openUntil = async ({userData, env, text, args = []}) => {
  const child = spawn(electronPath, [appDir, ...args], {env, stdio: 'ignore'})
  try {
    return await waitForLog({userData, text})
  } finally {
    child.unref()
  }
}

const logsOf = (userData) => path.join(path.dirname(userData), 'state', 'logs')

const readLog = async (userData) => {
  const names = await fs.readdir(logsOf(userData)).catch(() => [])
  const texts = await Promise.all(names.sort().map((name) =>
    fs.readFile(path.join(logsOf(userData), name), 'utf8')))
  return texts.join('')
}

const waitForLog = async ({userData, text}) => {
  const end = Date.now() + WAIT_MS
  while (Date.now() < end) {
    const log = await readLog(userData)
    if (text.test(log)) return log
    await new Promise((resolve) => setTimeout(resolve, 100))
  }
  return readLog(userData)
}

const pidsOf = (log) => new Set([...log.matchAll(/^Started: .*, process (\d+)$/gm)].map(([, pid]) => Number(pid)))

const stop = (pid) => {
  try {
    process.kill(pid, 'SIGKILL')
  } catch {
    return false
  }
  return true
}

const stepsOf = (log) => [...log.matchAll(/Electron \S+, graphics step (\d)/g)].map(([, step]) => Number(step))

test('a window that stays blank goes through each graphics step once, then shows the dialog', async (t) => {
  const {userData, env} = await prepare(t, {FREETVBOX_FAULT: 'blank', FREETVBOX_DRAW_WAIT_MS: '1500'})
  const log = await openUntil({userData, env, text: HAS_GIVEN_UP})
  assert.deepEqual(stepsOf(log), [0, 1, 2])
  assert.equal(log.match(/Dialog: The installer window can’t be drawn on this computer\./g)?.length, 1)
  assert.doesNotMatch(log, HAS_DRAWN)
  assert.equal(log.includes(os.homedir()), false)
})

for (const [fault, reason] of [['blank', /did not draw in time/], ['one-colour', /is one colour/],
  ['page-crash', /The page process stopped: killed/], ['gpu-crash', /The GPU process stopped: crashed/],
  ['no-page', /ERR_FILE_NOT_FOUND/]]) {
  test(`fault ${fault} at normal graphics: the app opens again by itself and keeps the step that draws`,
    async (t) => {
      const {userData, env} = await prepare(t, {FREETVBOX_FAULT: fault, FREETVBOX_FAULT_LAST_RUNG: '0'})
      const log = await openUntil({userData, env, text: HAS_DRAWN})
      assert.deepEqual(stepsOf(log), [0, 1])
      assert.match(log, reason)
      assert.match(log, /The window has drawn with graphics step 1/)
      const proven = JSON.parse(await fs.readFile(path.join(userData, 'graphics-proven.json'), 'utf8'))
      assert.equal(proven.rung, 1)
    })
}

test('with no working GPU process the app stays open for the dialog', {skip: process.platform === 'win32'},
  async (t) => {
    const {userData, env} = await prepare(t, {FREETVBOX_DIALOG_ANSWER: CLOSE})
    const log = await openUntil({userData, env, args: ['--gpu-launcher=/usr/bin/false'], text: HAS_GIVEN_UP})
    assert.deepEqual(stepsOf(log), [0, 1, 2])
    assert.match(log, HAS_GIVEN_UP)
  })

test('a good start stays at normal graphics, and Help opens the log folder', async (t) => {
  const {userData, env} = await prepare(t)
  const app = await electron.launch({executablePath: electronPath, args: [appDir], env})
  try {
    const log = await waitForLog({userData, text: /GPU feature status/})
    assert.deepEqual(stepsOf(log), [0])
    assert.match(log, HAS_DRAWN)
    const opened = await app.evaluate(async ({Menu, shell}) => {
      const folders = []
      shell.openPath = async (folder) => folders.push(folder)
      Menu.getApplicationMenu().items.find(({role}) => role === 'help').submenu.items
        .find(({label}) => label === 'Open the log folder').click()
      return folders
    })
    assert.deepEqual(opened, [logsOf(userData)])
  } finally {
    await app.close()
  }
})

const startInstall = async (page) => {
  for (const target of ['[data-action="begin"]', '[data-action="toggle-ownership"]',
    '[data-action="show-service-mode"]', '[data-option="numbers"]', '[data-action="find"]',
    '[data-host="192.0.2.40"]', '[data-action="continue"]', '[data-action="install"]']) await page.click(target)
  await page.waitForFunction(() =>
    !document.querySelector('[data-action="install"]'))
}

test('a page that stops during a run leaves the run alone, and the window loads again after it', async (t) => {
  const {userData, env} = await prepare(t, {FREETVBOX_DIALOG_ANSWER: '0', FREETVBOX_FAKE_STEP_MS: '150'})
  const app = await electron.launch({executablePath: electronPath, args: [appDir], env})
  try {
    const page = await app.firstWindow()
    await waitForLog({userData, text: HAS_DRAWN})
    await startInstall(page)
    await app.evaluate(({BrowserWindow}) =>
      process.kill(BrowserWindow.getAllWindows()[0].webContents.getOSProcessId(), 'SIGKILL'))
    const log = await waitForLog({userData, text: /Dialog answer: Reload/})
    assert.match(log, /stopped working\. \[OK\][^]*Dialog answer: OK[^]*\[Reload \/ Close\][^]*Dialog answer: Reload/)
    assert.deepEqual(stepsOf(log), [0])
    await app.evaluate(async ({BrowserWindow}) => {
      const contents = BrowserWindow.getAllWindows()[0].webContents
      while (!await contents.executeJavaScript('document.querySelector("h1")?.textContent')) {
        await new Promise((resolve) => setTimeout(resolve, 100))
      }
    })
  } finally {
    await app.close().catch(() => null)
  }
})
