import {spawn} from 'node:child_process'
import fs from 'node:fs/promises'
import http from 'node:http'
import os from 'node:os'
import path from 'node:path'
import {fileURLToPath} from 'node:url'
import {parseArgs} from 'node:util'

const repoRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..')
const CHROME = '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'
const DEFAULT_WIDTH = '1000'

const SCREENS = ['start', 'before-you-start', 'before-you-start-ticked',
  'service-mode', 'service-mode-numbers', 'service-mode-123', 'find-the-box', 'find-unfinished',
  'no-box', 'find-searching', 'find-nothing', 'reach-another', 'confirm', 'confirm-two-installs',
  'confirm-earlier-install', 'confirm-fetch',
  'confirm-fetch-no-lock', 'confirm-no-file', 'confirm-file', 'confirm-file-older',
  'confirm-fresh', 'confirm-computer', 'confirm-computer-fresh', 'confirm-first',
  'confirm-first-file', 'confirm-unread', 'confirm-no-return', 'confirm-going-back', 'back-to-fetch', 'confirm-phoenix', 'phoenix-stick',
  'drive-reading', 'empty-drive', 'empty-drive-big', 'empty-drive-unfinished', 'drive-not-empty',
  'drive-progress', 'drive-failed', 'drive-ready', 'drive-ready-file', 'confirm-full', 'ownership',
  'ownership-ticked', 'progress-copy', 'progress-restart', 'progress-recorder', 'progress-slow',
  'progress-running', 'progress-muted', 'progress-steps', 'progress', 'progress-stopped-restart',
  'progress-stopped-import', 'progress-stopped-check', 'progress-stopped-trial', 'unfinished-install', 'unfinished-install-service-mode',
  'find-unfinished-install', 'pairing-code', 'pairing-code-again', 'done', 'done-first', 'done-setup',
  'done-weak', 'done-update', 'done-repair', 'done-repair-offline', 'done-reinstall', 'done-reinstall-missing', 'installed',
  'installed-same', 'installed-nothing-left', 'installed-new-computer', 'installed-unread',
  'installed-newer', 'installed-newer-uninstall', 'bring-in', 'bring-in-last', 'bring-in-fetch',
  'bring-in-rest', 'bring-in-deleting', 'progress-bring-in', 'bring-in-failed', 'bring-in-done', 'uninstall-confirm',
  'uninstall-confirm-paired', 'uninstall-running', 'uninstall-failed', 'uninstall-failed-delete',
  'find-freetvbox', 'find-none', 'find-locked', 'find-locked-uninstall', 'unfinished', 'unfinished-reason',
  'uninstalled', 'uninstalled-deleted', 'uninstalled-windows', 'uninstalled-files-stay', 'uninstalled-unseen', 'uninstalled-login-left',
  'no-reply', 'no-reply-paired', 'no-reply-stopped', 'no-reply-checking', 'reach-nearby', 'reach-leftover', 'reach-question', 'reach-question-windows',
  'reach-connecting', 'reach-cancelling', 'reach-stopped', 'find-checking', 'installed-reading', 'reach-cancelled', 'reach-no-reply', 'reach-not-here',
  'reach-no-lease', 'reach-overlaps', 'reach-refused', 'hidden-question', 'hidden-looking',
  'hidden-no-reply', 'hidden-not-here', 'hidden-in-use', 'hidden-vpn', 'hidden-wide', 'hidden-cancelled',
  'hidden-two-boxes']

const PAGES = [
  ...SCREENS.map((screen, index) => ({name: `${index + 1}-${screen}`,
    page: `installer-app/src/renderer/index.html?screen=${screen}`})),
  {name: `${SCREENS.length + 1}-first-open`, page: 'installer-app/first-open/index.html'}
]

const DEFAULT_HEIGHT = '820'

const main = async () => {
  const {values} = parseArgs({options: {out: {type: 'string'}, 'docs-out': {type: 'string'},
    scale: {type: 'string', default: '2'}, height: {type: 'string', default: DEFAULT_HEIGHT},
    width: {type: 'string', default: DEFAULT_WIDTH}}})
  const out = path.resolve(values.out ?? path.join(repoRoot, 'build/installer-screens'))
  await fs.mkdir(out, {recursive: true})
  const server = await serveRepo()
  const chrome = await launchChrome()
  const problems = []
  try {
    for (const {name, page} of PAGES) {
      const url = `http://127.0.0.1:${server.address().port}/${page}`
      const report = await capture({chrome, url, file: path.join(out, `${name}.png`),
        scale: Number(values.scale), height: Number(values.height), width: Number(values.width)})
      problems.push(...report.map((problem) => `${name}: ${problem}`))
    }
    if (values['docs-out']) {
      await captureFirstOpenShots({chrome, server, out: values['docs-out']})
      await captureDocsWindows({chrome, server, out: values['docs-out']})
    }
  } finally {
    chrome.close()
    server.close()
  }
  problems.forEach((problem) => console.log(problem))
  console.log(problems.length ? `${problems.length} problems` : `No problems. PNGs in ${out}`)
  process.exitCode = problems.length ? 1 : 0
}

const captureFirstOpenShots = async ({chrome, server, out}) => {
  await fs.mkdir(out, {recursive: true})
  const page = await chrome.openPage()
  try {
    await page.send('Emulation.setDeviceMetricsOverride',
      {width: Number(DEFAULT_WIDTH), height: 1400, deviceScaleFactor: 2, mobile: false})
    await page.send('Page.enable')
    const loaded = page.once('Page.loadEventFired')
    await page.send('Page.navigate',
      {url: `http://127.0.0.1:${server.address().port}/installer-app/first-open/index.html`})
    await loaded
    const {result} = await page.send('Runtime.evaluate', {expression: `(${shotBoxes})()`,
      awaitPromise: true, returnByValue: true})
    for (const {name, x, y, width, height} of result.value) {
      const {data} = await page.send('Page.captureScreenshot',
        {format: 'png', clip: {x, y, width, height, scale: 1}})
      await fs.writeFile(path.join(out, `${name}.png`), Buffer.from(data, 'base64'))
    }
  } finally {
    page.close()
  }
}

const PAGE_PARTS = '#view section > *'

const DOCS_WINDOWS = [
  {screen: 'start', name: 'installer-start', parts: PAGE_PARTS, margin: 60},
  {screen: 'service-mode-numbers', name: 'installer-service-mode', parts: PAGE_PARTS},
  {screen: 'service-mode-123', name: 'installer-service-mode-123', parts: PAGE_PARTS},
  {screen: 'find-nothing', name: 'installer-find-the-box', parts: PAGE_PARTS},
  {screen: 'reach-question', name: 'installer-network-change', parts: '.modal', margin: 0},
  {screen: 'confirm-first', name: 'installer-confirm', parts: PAGE_PARTS},
  {screen: 'confirm-first-file', name: 'installer-backup-file', parts: PAGE_PARTS},
  {screen: 'done-first', name: 'installer-ready', parts: PAGE_PARTS},
  {screen: 'progress-stopped-restart', name: 'installer-stopped', parts: PAGE_PARTS},
  {screen: 'uninstall-confirm', name: 'installer-uninstall', parts: PAGE_PARTS}
]

const captureDocsWindows = async ({chrome, server, out}) => {
  for (const {screen, name, parts, margin = 18} of DOCS_WINDOWS) {
    const page = await chrome.openPage()
    try {
      await page.send('Emulation.setDeviceMetricsOverride',
        {width: Number(DEFAULT_WIDTH), height: Number(DEFAULT_HEIGHT), deviceScaleFactor: 2, mobile: false})
      await page.send('Page.enable')
      const loaded = page.once('Page.loadEventFired')
      await page.send('Page.navigate',
        {url: `http://127.0.0.1:${server.address().port}/installer-app/src/renderer/index.html?screen=${screen}`})
      await loaded
      await page.send('Runtime.evaluate',
        {expression: `(${pageDrawn})()`, awaitPromise: true})
      const {result} = await page.send('Runtime.evaluate',
        {expression: `(${boxAround})(${JSON.stringify({parts, margin})})`, returnByValue: true})
      const {data} = await page.send('Page.captureScreenshot',
        {format: 'png', clip: {...result.value, scale: 1}})
      await fs.writeFile(path.join(out, `${name}.png`), Buffer.from(data, 'base64'))
    } finally {
      page.close()
    }
  }
}

const boxAround = ({parts, margin}) => {
  const boxes = [...document.querySelectorAll(parts)].map((part) => part.getBoundingClientRect())
    .filter(({width, height}) => width && height)
  const left = Math.floor(Math.min(...boxes.map((box) => box.left))) - margin
  const top = Math.floor(Math.min(...boxes.map((box) => box.top))) - margin
  const right = Math.ceil(Math.max(...boxes.map((box) => box.right))) + margin
  const bottom = Math.ceil(Math.max(...boxes.map((box) => box.bottom))) + margin
  return {x: left, y: top, width: right - left, height: bottom - top}
}

const pageDrawn = async () => {
  await document.fonts.ready
  await new Promise((resolve) => setTimeout(resolve, 300))
}

const shotBoxes = async () => {
  await document.fonts.ready
  return [...document.querySelectorAll('.system')].flatMap((system) => {
    const name = system.querySelector('h2').textContent.trim().toLowerCase()
    return [...system.querySelectorAll('.shot')].map((shot, index) => {
      const box = shot.getBoundingClientRect()
      return {name: `first-open-${name}-${index + 1}`, x: box.x + scrollX, y: box.y + scrollY,
        width: box.width, height: box.height}
    })
  })
}

const capture = async ({chrome, url, file, scale, height, width}) => {
  const page = await chrome.openPage()
  try {
    await page.send('Emulation.setDeviceMetricsOverride',
      {width, height, deviceScaleFactor: scale, mobile: false})
    await page.send('Page.enable')
    await page.send('Runtime.enable')
    const loaded = page.once('Page.loadEventFired')
    await page.send('Page.navigate', {url})
    await loaded
    const {result} = await page.send('Runtime.evaluate',
      {expression: `(${inspectPage})()`, awaitPromise: true, returnByValue: true})
    const {data} = await page.send('Page.captureScreenshot', {format: 'png'})
    await fs.writeFile(file, Buffer.from(data, 'base64'))
    return [...result.value, ...page.errors]
  } finally {
    page.close()
  }
}

const inspectPage = async () => {
  await document.fonts.ready
  await new Promise((resolve) => setTimeout(resolve, 300))
  const problems = []
  if (!document.fonts.check('700 16px Figtree')) problems.push('Figtree did not load')
  const scroller = document.querySelector('main')
  if (scroller && scroller.scrollHeight > scroller.clientHeight + 1) {
    problems.push(`main overflows by ${scroller.scrollHeight - scroller.clientHeight}px`)
  }
  if (document.documentElement.scrollHeight > innerHeight + 1) {
    problems.push(`page overflows by ${document.documentElement.scrollHeight - innerHeight}px`)
  }
  const isShown = (element) => {
    const style = getComputedStyle(element)
    if (style.visibility === 'hidden' || style.display === 'none') return false
    const box = element.getBoundingClientRect()
    return box.width > 0 && box.height > 0
  }
  for (const element of [...document.body.querySelectorAll('*')].filter(isShown)) {
    const clips = getComputedStyle(element).overflow !== 'visible'
    const overflows = element.scrollWidth > element.clientWidth + 1 ||
      element.scrollHeight > element.clientHeight + 1
    if (clips && overflows && element.tagName !== 'MAIN') {
      problems.push(`clipped: ${element.className || element.tagName}`)
    }
    if (getComputedStyle(element).display === 'inline') continue
    if (element.classList.contains('exact-text')) continue
    const isInlineChain = (node) => {
      for (let parent = node.parentElement; parent !== element; parent = parent.parentElement) {
        if (getComputedStyle(parent).display !== 'inline') return false
      }
      return true
    }
    const walker = document.createTreeWalker(element, NodeFilter.SHOW_TEXT)
    const textNodes = []
    while (walker.nextNode()) if (isInlineChain(walker.currentNode)) textNodes.push(walker.currentNode)
    const words = []
    for (const node of textNodes) {
      for (const match of node.textContent.matchAll(/\S+/g)) {
        const range = document.createRange()
        range.setStart(node, match.index)
        range.setEnd(node, match.index + match[0].length)
        const rects = [...range.getClientRects()]
        if (rects.length) words.push({word: match[0], middle: (rects.at(-1).top + rects.at(-1).bottom) / 2})
      }
    }
    if (words.length < 2) continue
    const lowest = Math.max(...words.map(({middle}) => middle))
    const highest = Math.min(...words.map(({middle}) => middle))
    if (lowest - highest < 8) continue
    const lastLine = words.filter(({middle}) => lowest - middle < 8)
    if (lastLine.length === 1 && /\w/.test(lastLine[0].word)) problems.push(`runt "${lastLine[0].word}" in "${element.textContent.trim().slice(0, 60)}"`)
  }
  return problems
}

const serveRepo = () => new Promise((resolve) => {
  const types = {'.html': 'text/html', '.css': 'text/css', '.js': 'text/javascript',
    '.mjs': 'text/javascript', '.svg': 'image/svg+xml', '.png': 'image/png', '.woff2': 'font/woff2',
    '.mp3': 'audio/mpeg'}
  const server = http.createServer(async (request, response) => {
    const filePath = path.join(repoRoot, decodeURIComponent(new URL(request.url, 'http://x').pathname))
    if (!filePath.startsWith(repoRoot)) return response.writeHead(403).end()
    try {
      const body = await fs.readFile(filePath)
      response.writeHead(200, {'content-type': types[path.extname(filePath)] ?? 'application/octet-stream'})
      response.end(body)
    } catch {
      response.writeHead(404).end()
    }
  })
  server.listen(0, '127.0.0.1', () => resolve(server))
})

const launchChrome = async () => {
  const profile = await fs.mkdtemp(path.join(os.tmpdir(), 'installer-screens-'))
  const child = spawn(CHROME, ['--headless=new', '--use-mock-keychain', '--password-store=basic',
    '--hide-scrollbars', '--no-first-run', '--no-default-browser-check',
    `--user-data-dir=${profile}`, '--remote-debugging-port=0', 'about:blank'], {stdio: 'ignore'})
  const port = await debuggingPort(profile).catch((error) => {
    child.kill()
    throw error
  })
  return {
    openPage: async () => {
      const response = await fetch(`http://127.0.0.1:${port}/json/new?about:blank`, {method: 'PUT'})
      const target = await response.json()
      return connect({target, port})
    },
    close: () => {
      child.kill()
      fs.rm(profile, {recursive: true, force: true}).catch(() => {})
    }
  }
}

const debuggingPort = async (profile) => {
  for (let attempt = 0; attempt < 300; attempt++) {
    const text = await fs.readFile(path.join(profile, 'DevToolsActivePort'), 'utf8').catch(() => '')
    if (text) return Number(text.split('\n')[0])
    await new Promise((resolve) => setTimeout(resolve, 100))
  }
  throw new Error('Chrome did not open a debugging port.')
}

const connect = async ({target, port}) => {
  const socket = new WebSocket(target.webSocketDebuggerUrl)
  await new Promise((resolve, reject) => {
    socket.onopen = resolve
    socket.onerror = reject
  })
  const pending = new Map()
  const listeners = new Map()
  const errors = []
  let nextId = 1
  socket.onmessage = ({data}) => {
    const message = JSON.parse(data)
    if (message.id && pending.has(message.id)) {
      const {resolve, reject} = pending.get(message.id)
      pending.delete(message.id)
      return message.error ? reject(new Error(message.error.message)) : resolve(message.result)
    }
    if (message.method === 'Runtime.exceptionThrown') {
      errors.push(`script error: ${message.params.exceptionDetails.exception?.description ?? message.params.exceptionDetails.text}`)
    }
    listeners.get(message.method)?.(message.params)
  }
  return {
    errors,
    send: (method, params = {}) => new Promise((resolve, reject) => {
      const id = nextId++
      pending.set(id, {resolve, reject})
      socket.send(JSON.stringify({id, method, params}))
    }),
    once: (method) => new Promise((resolve) => listeners.set(method, resolve)),
    close: () => {
      socket.close()
      fetch(`http://127.0.0.1:${port}/json/close/${target.id}`).catch(() => {})
    }
  }
}

await main()
