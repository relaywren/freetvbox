import {test, before, after} from 'node:test'
import assert from 'node:assert/strict'
import {execFileSync} from 'node:child_process'
import fs from 'node:fs'
import {createRequire} from 'node:module'
import os from 'node:os'
import path from 'node:path'
import {fileURLToPath} from 'node:url'
import {buildWebApp, startMock, startWebApp, waitForPorts} from './programs.mjs'

const repo = path.join(path.dirname(fileURLToPath(import.meta.url)), '../..')
const REFRESH_WAIT_MS = 1500
const PHONE = {width: 390, height: 844}
const DESKTOP = {width: 1280, height: 900}

const loadPlaywright = () => {
  for (const place of [process.env.PLAYWRIGHT_DIR, repo].filter(Boolean)) {
    try {
      return createRequire(path.join(place, 'package.json'))('playwright')
    } catch {}
  }
  return null
}

const playwright = loadPlaywright()
const skip = !playwright && 'Playwright is not installed (set PLAYWRIGHT_DIR)'
const children = []
let work
let webPort
let token
let browser
let openedAt

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))

const introAlreadyPlayed = () => {
  const now = new Date()
  const day = [now.getFullYear(), String(now.getMonth() + 1).padStart(2, '0'),
    String(now.getDate()).padStart(2, '0')].join('-')
  localStorage.setItem('freetvbox.introPlayedOn', day)
  sessionStorage.setItem('freetvbox.introPlayed', '1')
}

const openPage = async (route, viewport = PHONE) => {
  const context = await browser.newContext({viewport, deviceScaleFactor: 2,
    isMobile: viewport === PHONE, hasTouch: true})
  await context.addCookies([{name: 'ftb_token', value: token, url: `http://127.0.0.1:${webPort}/`}])
  await context.addInitScript(introAlreadyPlayed)
  const page = await context.newPage()
  await page.clock.setFixedTime(openedAt)
  await waitForPorts()
  await page.goto(`http://127.0.0.1:${webPort}/#${route}`)
  return {context, page}
}

const waitUntil = async (page, check, arg) => {
  for (let attempt = 0; attempt < 100; attempt++) {
    if (await page.evaluate(check, arg)) return
    await sleep(50)
  }
  throw new Error('waited too long')
}

const settle = async (page) => {
  await page.waitForLoadState('networkidle').catch(() => {})
  await page.waitForTimeout(REFRESH_WAIT_MS)
  await page.waitForLoadState('networkidle').catch(() => {})
}

const watchNodes = (page, {root, inside}) => page.evaluate(({root, inside}) => {
  const changes = {outside: [], inside: 0}
  const observer = new MutationObserver((records) => {
    for (const record of records) {
      const nodes = [...record.addedNodes, ...record.removedNodes]
        .filter((node) => node.nodeType === Node.ELEMENT_NODE)
      if (!nodes.length) continue
      const target = record.target
      const within = inside && target.closest?.(inside)
      if (within) changes.inside += nodes.length
      else changes.outside.push(`${target.className || target.id}: ${nodes.length}`)
    }
  })
  observer.observe(document.querySelector(root), {childList: true, subtree: true})
  window.__stopWatching = () => {
    observer.disconnect()
    return changes
  }
}, {root, inside})

before(async () => {
  if (skip) return
  work = fs.mkdtempSync(path.join(os.tmpdir(), 'vue-views-'))
  const mock = await startMock({readyMs: 60000,
    env: {MOCK_LIBRARY: 'large', MOCK_NEXT_CHANGE: 'late'}})
  children.push(mock.child)
  const {tvheadendPort, freetvboxdPort} = mock
  const binary = await buildWebApp()
  const data = path.join(work, 'data')
  token = execFileSync(binary, ['--data', data, '--new-token', 'test']).toString().trim()
  const web = await startWebApp({readyMs: 60000, args: ['--data', data, '--disk', work,
    '--recordings-root', path.join(work, 'root'), '--lengths-file', path.join(work, 'lengths.txt'),
    '--tvheadend-port', String(tvheadendPort), '--freetvboxd-port', String(freetvboxdPort)]})
  children.push(web.child)
  webPort = web.port
  openedAt = Date.now()
  browser = await playwright.webkit.launch()
})

after(async () => {
  await browser?.close()
  for (const child of children) child.kill()
  if (work) fs.rmSync(work, {recursive: true, force: true, maxRetries: 5})
})

test('locking a recording keeps the open series group, the scroll position and every other node',
  {skip}, async () => {
    const {context, page} = await openPage('recordings')
    await page.waitForSelector('#recordings-list details.card.show')
    const groupIndex = 2
    await page.evaluate((index) => {
      const group = document.querySelectorAll('#recordings-list details.card.show')[index]
      group.open = true
      group.scrollIntoView()
      window.scrollBy(0, -120)
    }, groupIndex)
    await settle(page)
    const before = await page.evaluate((index) => {
      const group = document.querySelectorAll('#recordings-list details.card.show')[index]
      window.__group = group
      window.__lock = group.querySelector('.episode .protect')
      return {scrollY, pressed: window.__lock.getAttribute('aria-pressed')}
    }, groupIndex)
    await watchNodes(page, {root: '#recordings-app'})
    await page.evaluate(() => window.__lock.click())
    await waitUntil(page, (pressed) =>
      window.__lock.getAttribute('aria-pressed') !== pressed, before.pressed)
    await settle(page)
    const after = await page.evaluate(() => {
      const group = document.querySelectorAll('#recordings-list details.card.show')[2]
      return {
        scrollY,
        sameGroup: group === window.__group,
        open: window.__group.open,
        sameButton: window.__group.querySelector('.episode .protect') === window.__lock,
        pressed: window.__lock.getAttribute('aria-pressed'),
        changes: window.__stopWatching(),
      }
    })
    await context.close()
    assert.deepEqual(after, {scrollY: before.scrollY, sameGroup: true, open: true,
      sameButton: true, pressed: before.pressed === 'true' ? 'false' : 'true',
      changes: {outside: [], inside: 0}})
  })

test('saving extra time on a scheduled recording keeps typed text, scroll and other rows',
  {skip}, async () => {
    const {context, page} = await openPage('scheduled')
    await page.waitForSelector('#scheduled-list .scheduled-row button[aria-label^="Extra time"]')
    await page.fill('#appears-title', 'Typed show')
    const before = await page.evaluate(() => {
      const button = [...document.querySelectorAll(
        '#scheduled-list .scheduled-row button[aria-label^="Extra time"]')].at(-1)
      window.__row = button.closest('.scheduled-row')
      window.__row.scrollIntoView()
      window.scrollBy(0, -120)
      window.__rowButton = button
      return {scrollY}
    })
    await watchNodes(page, {root: '#scheduled-app', inside: '.scheduled-row'})
    await page.evaluate(() => window.__rowButton.click())
    await page.waitForSelector('#series-options[open] #padding-finish_late')
    await page.selectOption('#padding-finish_late', {index: 0})
    await page.click('#series-options .sheet-actions .button.primary')
    await page.waitForSelector('#series-options:not([open])', {state: 'attached'})
    await settle(page)
    const after = await page.evaluate(() => ({
      scrollY,
      typed: document.getElementById('appears-title').value,
      rowKept: window.__row.isConnected,
      changes: window.__stopWatching(),
    }))
    await context.close()
    assert.deepEqual({...after, changes: after.changes.outside},
      {scrollY: before.scrollY, typed: 'Typed show', rowKept: true, changes: []})
  })

test('going back to a Vue view with unchanged data replaces no nodes',
  {skip}, async () => {
    const {context, page} = await openPage('recordings')
    await page.waitForSelector('#recordings-list details.card.show')
    await page.evaluate(() => { location.hash = '#scheduled' })
    await page.waitForSelector('#scheduled-list .scheduled-section')
    await page.evaluate(() => { location.hash = '#on-now' })
    await page.waitForSelector('#on-now-body .on-now-row')
    await page.evaluate(() => { location.hash = '#guide' })
    await page.waitForSelector('#guide-body:not(.loading) .channel-card')
    await page.evaluate(() => { location.hash = '#settings/picture-and-sound' })
    await page.waitForSelector('#settings-group .setting-row')
    await settle(page)
    const problems = []
    for (const [route, root] of [['recordings', '#recordings-app'],
      ['scheduled', '#scheduled-app'], ['on-now', '#on-now-body'], ['live-radio', '#radio-body'],
      ['guide', '#guide-app'], ['settings/picture-and-sound', '#settings-group'],
      ['settings/status', '#settings-cards']]) {
      await page.evaluate(() => { location.hash = '#remote' })
      await settle(page)
      await watchNodes(page, {root})
      await page.evaluate((hash) => { location.hash = hash }, `#${route}`)
      await settle(page)
      const changes = await page.evaluate(() => window.__stopWatching())
      if (changes.outside.length) problems.push(`${route}: ${changes.outside.join(', ')}`)
    }
    await context.close()
    assert.deepEqual(problems, [])
  })

test('starring a channel in On now keeps every row node and the scroll position', {skip},
  async () => {
    const {context, page} = await openPage('on-now')
    await page.waitForSelector('#on-now-body .on-now-row')
    const before = await page.evaluate(() => {
      const rows = [...document.querySelectorAll('#on-now-body .on-now-row')]
      window.__rows = rows
      const row = rows.at(-1)
      row.scrollIntoView()
      window.scrollBy(0, -120)
      window.__star = row.querySelector('.star')
      return {scrollY, pressed: window.__star.getAttribute('aria-pressed'), count: rows.length}
    })
    await page.evaluate(() => window.__star.click())
    await waitUntil(page, (pressed) =>
      window.__star.getAttribute('aria-pressed') !== pressed, before.pressed)
    await settle(page)
    const after = await page.evaluate(() => ({
      scrollY,
      count: document.querySelectorAll('#on-now-body .on-now-row').length,
      allKept: window.__rows.every((row) => row.isConnected),
    }))
    await context.close()
    assert.deepEqual(after, {scrollY: before.scrollY, count: before.count, allKept: true})
  })

test('the play button in On now is an icon on a phone and words on a tablet, with one spoken name',
  {skip}, async () => {
    const shownAt = async (route, viewport) => {
      const {context, page} = await openPage(route, viewport)
      const root = route === 'on-now' ? '#on-now-body' : '#radio-body'
      await page.waitForSelector(`${root} .on-now-row .button`)
      const shown = await page.evaluate((selector) => {
        const button = document.querySelector(`${selector} .on-now-row .button`)
        return {name: button.getAttribute('aria-label'), words: button.innerText.trim(),
          icon: button.querySelector('svg').checkVisibility(),
          channel: button.closest('.on-now-row').querySelector('.on-now-channel').textContent}
      }, root)
      await context.close()
      return shown
    }
    const phone = await shownAt('on-now', PHONE)
    assert.deepEqual([phone.name, phone.words, phone.icon],
      [`Watch ${phone.channel} on TV`, '', true])
    const tablet = await shownAt('on-now', {width: 820, height: 1000})
    assert.deepEqual([tablet.name, tablet.words, tablet.icon], [phone.name, 'Watch on TV', false])
    const radio = await shownAt('live-radio', PHONE)
    assert.deepEqual([radio.name, radio.words], [`Listen to ${radio.channel}`, ''])
  })

test('a recording with no episode name shows its date once on a phone', {skip}, async () => {
  const {context, page} = await openPage('recordings')
  await page.waitForSelector('#recordings-list .episode', {state: 'attached'})
  const rows = await page.evaluate(() => [...document.querySelectorAll('#recordings-list .episode')]
    .map((row) => ({name: row.querySelector('.episode-name').textContent.trim(),
      facts: row.querySelector('.facts').textContent.replaceAll('\u00a0', ' ')})))
  await context.close()
  const dated = rows.filter(({name}) => /^(Today|Yesterday|\w{3} \d+ \w{3})$/.test(name))
  assert.ok(dated.length > 0)
  for (const {name, facts} of dated) assert.ok(!facts.includes(name), facts)
  assert.ok(rows.some(({facts}) => /\w{3} \d+ \w{3}/.test(facts)))
})

test('recording from the Guide keeps the row, every channel card and the scroll position', {skip},
  async () => {
    const {context, page} = await openPage('guide')
    await page.waitForSelector('#guide-body:not(.loading) .channel-card')
    const before = await page.evaluate(() => {
      const cards = [...document.querySelectorAll('#guide-body .channel-card')]
      window.__cards = cards
      const free = (row) => !/\b(aired|on-now|recording|scheduled)\b/.test(row.className)
      const row = cards.slice(3).flatMap((card) => [...card.querySelectorAll('.programme-row')])
        .find(free)
      window.__row = row
      row.scrollIntoView()
      window.scrollBy(0, -120)
      return {scrollY, count: cards.length}
    })
    await page.evaluate(() => window.__row.click())
    await page.click('#programme[open] .sheet-actions button:text-is("Record")')
    await page.waitForSelector('#programme #programme-title:text-is("Extra time")')
    await page.click('#programme .sheet-actions button:text-is("Record")')
    await page.waitForSelector('#programme:not([open])', {state: 'attached'})
    await settle(page)
    const after = await page.evaluate(() => ({
      scrollY,
      count: document.querySelectorAll('#guide-body .channel-card').length,
      cardsKept: window.__cards.every((card) => card.isConnected),
      rowKept: window.__row.isConnected,
      scheduled: window.__row.classList.contains('scheduled'),
    }))
    await context.close()
    assert.deepEqual(after, {scrollY: before.scrollY, count: before.count, cardsKept: true,
      rowKept: true, scheduled: true})
  })

test('switching a setting keeps every row and the scroll position', {skip}, async () => {
  const {context, page} = await openPage('settings/picture-and-sound')
  await page.waitForSelector('#settings-group .switch-row input')
  const before = await page.evaluate(() => {
    const rows = [...document.querySelectorAll('#settings-group .setting-row')]
    window.__rows = rows
    window.__switch = rows.map((row) => row.querySelector('input.switch')).filter(Boolean).at(-1)
    window.__switch.scrollIntoView()
    window.scrollBy(0, -120)
    return {scrollY, checked: window.__switch.checked}
  })
  await watchNodes(page, {root: '#settings-group'})
  await page.evaluate(() => window.__switch.click())
  await waitUntil(page, () => !window.__switch.disabled)
  await settle(page)
  const after = await page.evaluate(() => ({
    scrollY,
    checked: window.__switch.checked,
    rowsKept: window.__rows.every((row) => row.isConnected),
    changes: window.__stopWatching(),
  }))
  await context.close()
  assert.deepEqual(after, {scrollY: before.scrollY, checked: !before.checked, rowsKept: true,
    changes: {outside: [], inside: 0}})
})

test('the desktop remote side keeps its rows on a revisit and switches tabs in place', {skip},
  async () => {
    const {context, page} = await openPage('remote', DESKTOP)
    await page.waitForSelector('#remote-side .on-now-row')
    await page.evaluate(() => { location.hash = '#guide' })
    await settle(page)
    await watchNodes(page, {root: '#remote-side'})
    await page.evaluate(() => { location.hash = '#remote' })
    await settle(page)
    const revisit = await page.evaluate(() => window.__stopWatching())
    await page.click('#remote-side .side-tab >> nth=1')
    const pressed = await page.evaluate(() =>
      document.querySelector('#remote-side .side-tab[aria-pressed="true"]')?.textContent)
    await context.close()
    assert.deepEqual({revisit: revisit.outside, pressed}, {revisit: [], pressed: 'Live radio'})
  })

test('the programme sheet keeps its title and buttons when its details arrive', {skip},
  async () => {
    const {context, page} = await openPage('guide')
    await page.waitForSelector('#guide-body:not(.loading) .programme-row')
    await page.evaluate(async () => {
      document.querySelector('#guide-body .programme-row').click()
      await new Promise((resolve) => requestAnimationFrame(resolve))
      window.__title = document.getElementById('programme-title')
      window.__buttons = [...document.querySelectorAll('#programme .sheet-actions button')]
    })
    await settle(page)
    const after = await page.evaluate(() => ({
      open: document.getElementById('programme').open,
      sameTitle: document.getElementById('programme-title') === window.__title,
      buttonsKept: window.__buttons.every((button) => button.isConnected),
    }))
    await context.close()
    assert.deepEqual(after, {open: true, sameTitle: true, buttonsKept: true})
  })

test('the desktop Status dashboard keeps its tiles on a revisit', {skip}, async () => {
  const {context, page} = await openPage('settings/status', DESKTOP)
  await page.waitForSelector('#settings-dashboard .tile.software')
  await page.evaluate(() => { location.hash = '#remote' })
  await settle(page)
  await watchNodes(page, {root: '#settings-dashboard'})
  await page.evaluate(() => { location.hash = '#settings/status' })
  await settle(page)
  const changes = await page.evaluate(() => window.__stopWatching().outside)
  await context.close()
  assert.deepEqual(changes, [])
})

test('the Status page says why nothing plays, on a phone and a desktop', {skip}, async () => {
  const stopped = {restart: 'after_recording', title: "TV, radio and video can't be played",
    detail: 'Freetvbox restarts when the recording ends, at 9:30pm.'}
  for (const [name, viewport, place] of [['phone', PHONE, '#settings-cards'],
    ['desktop', DESKTOP, '#settings-dashboard']]) {
    const {context, page} = await openPage('settings/status', viewport)
    await page.route('**/api/v1/status', async (route) => {
      const response = await route.fetch()
      const reply = await response.json()
      reply.freetvboxd.player_stopped = stopped
      await route.fulfill({response, json: reply})
    })
    await page.reload()
    const card = page.locator(`${place} .card`, {hasText: stopped.detail})
    await card.waitFor({state: 'visible'})
    assert.match(await card.textContent(), /TV, radio and video can't be played/)
    if (process.env.WEB_CAPTURES) {
      await settle(page)
      await page.screenshot({path: path.join(process.env.WEB_CAPTURES, `player-stopped-${name}.png`)})
    }
    await context.close()
  }
})

test('the app login QR code stays the same node on a revisit', {skip}, async () => {
  const {context, page} = await openPage('settings/other-apps')
  await page.waitForSelector('#app-login-on:not([hidden]), #app-login-off:not([hidden])')
  if (await page.isVisible('#app-login-on')) await page.click('#app-login-on')
  await page.waitForSelector('#app-login-qr svg')
  await page.evaluate(() => { window.__code = document.querySelector('#app-login-qr svg') })
  await page.evaluate(() => { location.hash = '#remote' })
  await settle(page)
  await page.evaluate(() => { location.hash = '#settings/other-apps' })
  await settle(page)
  const same = await page.evaluate(() =>
    document.querySelector('#app-login-qr svg') === window.__code)
  await context.close()
  assert.equal(same, true)
})

const DIALOGS = ['programme', 'series-options', 'invite-sheet', 'pin-ask', 'confirm']

const messageIsSeen = async (page) => {
  await page.evaluate(async () => {
    const {toast} = await import('/dom.js')
    toast('A message over a sheet')
  })
  const clip = await page.locator('#toast').boundingBox()
  const shown = await page.screenshot({clip, animations: 'disabled'})
  await page.evaluate(() => { document.getElementById('toast').style.visibility = 'hidden' })
  const without = await page.screenshot({clip, animations: 'disabled'})
  await page.evaluate(() => { document.getElementById('toast').style.visibility = '' })
  return !shown.equals(without)
}

const backupFile = () => ({name: 'freetvbox-backup-2026-12-21.json', mimeType: 'application/json',
  buffer: Buffer.from(JSON.stringify({format: 'freetvbox-backup', saved_at: 1797849600}))})

const restoreWith = async (page, answer) => {
  await page.route('**/api/v1/backup/restore', (route) => route.fulfill({json: answer}))
  await page.waitForSelector('#backup input[type=file]', {state: 'attached'})
  await page.setInputFiles('#backup input[type=file]', backupFile())
  await page.click('.restore-sheet[open] button:text-is("Restore")')
}

test('a message shows above every open dialog', {skip}, async () => {
  for (const viewport of [PHONE, DESKTOP]) {
    const {context, page} = await openPage('settings/backup', viewport)
    await page.waitForSelector('#backup .card')
    assert.ok(await messageIsSeen(page), 'with no dialog')
    for (const id of DIALOGS) {
      await page.evaluate((dialog) => document.getElementById(dialog).showModal(), id)
      const seen = await messageIsSeen(page)
      await page.evaluate((dialog) => document.getElementById(dialog).close(), id)
      assert.ok(seen, `${id} at ${viewport.width}`)
    }
    await page.setInputFiles('#backup input[type=file]', backupFile())
    await page.waitForSelector('.restore-sheet[open]')
    const seen = await messageIsSeen(page)
    const question = await page.locator('.restore-sheet[open]').innerText()
    await context.close()
    assert.ok(seen, `restore sheet at ${viewport.width}`)
    assert.match(question, /Recordings stay\.\s+Freetvbox restarts\./)
  }
})

test('a restore that changed series names them until Done', {skip}, async () => {
  const {context, page} = await openPage('settings/backup')
  await restoreWith(page, {restored: true, restarting: true, series_left_out: ['Harbour Patrol'],
    series_switched_off: ['Night Sky'], series_kept: ['Garden Life']})
  await page.waitForSelector('.restore-sheet[open] h2:text-is("Backup restored")')
  await page.waitForTimeout(4500)
  const lines = await page.locator('.restore-sheet[open] .detail').allTextContents()
  await page.click('.restore-sheet[open] button:text-is("Done")')
  const open = await page.locator('.restore-sheet[open]').count()
  await context.close()
  assert.deepEqual(lines, ['1 series recording not restored: Harbour Patrol.',
    'Paused: Night Sky.', 'Kept from this box: Garden Life.', 'Freetvbox is restarting.'])
  assert.equal(open, 0)
})

test('a restore with nothing to name shows a message', {skip}, async () => {
  const {context, page} = await openPage('settings/backup')
  await restoreWith(page, {restored: true, restarting: true, series_left_out: []})
  await page.waitForSelector('#toast:text-is("Backup restored. Freetvbox is restarting.")')
  const open = await page.locator('.restore-sheet[open]').count()
  await context.close()
  assert.equal(open, 0)
})

test('the Plex and Jellyfin page turns on and off, and its row in Recordings follows', {skip}, async () => {
  const {context, page} = await openPage('settings/plex-and-jellyfin')
  await page.route('**/api/v1/media', (route) => route.fulfill({json: {playlist: '',
    live_channel: '9HD Sydney', live_in_app: true, app_channels: ['9HD Sydney', 'ABC TV']}}))
  const open = (route) => page.evaluate((hash) => { location.hash = hash }, route)
  const rowValue = async () => {
    await open('settings/recordings')
    const value = await page.textContent(
      '.index-row[data-page="plex-and-jellyfin"] .index-row-value')
    await open('settings/plex-and-jellyfin')
    return value
  }
  await page.click('#tuner-sharing button:text-is("Turn on")')
  await page.waitForSelector('.tuner-sharing-now:text-is("In use now: 9HD Sydney, ABC TV")')
  assert.equal(await page.textContent('.tuner-sharing-address'), '127.0.0.1')
  assert.equal(await rowValue(), 'On')
  const count = page.locator('#tuner-sharing select')
  assert.equal(await count.inputValue(), '0')
  for (const index of ['3', '0', '2', '2']) {
    await count.selectOption(index)
    await waitUntil(page, (wanted) => {
      const field = document.querySelector('#tuner-sharing select')
      return field.value === wanted && !field.disabled
    }, index)
  }
  await page.click('#tuner-sharing button:text-is("Turn off")')
  await page.waitForSelector('#tuner-sharing button:text-is("Turn on")')
  assert.equal(await page.locator('.tuner-sharing-address').count(), 0)
  assert.equal(await count.count(), 0)
  assert.equal(await rowValue(), 'Off')
  await context.close()
})

test('Copy URL on the Watch page copies the playlist address', {skip}, async () => {
  const {context, page} = await openPage('watch')
  await waitUntil(page, () => document.getElementById('playlist-address').value)
  await page.click('#playlist-copy')
  await waitUntil(page, () => document.getElementById('toast').textContent)
  const message = await page.textContent('#toast')
  await context.close()
  assert.match(message, /copied/i)
})

test('Record by time checks each change on the box and names what it skips', {skip}, async () => {
  const {context, page} = await openPage('scheduled')
  await page.click('button:text-is("Record by time")')
  const button = page.locator('#series-options .sheet-actions .button.primary')
  await page.waitForSelector('#series-options[open] .by-time-check .episode-name')
  const first = {name: await page.inputValue('#by-time-name'),
    length: await page.textContent('.by-time-check .episode-name'),
    cancels: await page.locator('#series-options button:text-is("Cancel")').count()}
  const day = await page.locator('#by-time-day option').nth(1).getAttribute('value')
  await page.selectOption('#by-time-day', day)
  await page.fill('#by-time-start', '22:00')
  await page.dispatchEvent('#by-time-start', 'change')
  await waitUntil(page, () =>
    document.getElementById('by-time-name').value.endsWith('10:00pm'))
  const moved = await page.inputValue('#by-time-end')
  await page.fill('#by-time-end', '22:00')
  await page.dispatchEvent('#by-time-end', 'change')
  await page.waitForSelector('.by-time-check .clash-mark')
  const equal = {text: await page.textContent('.by-time-check .clash-mark'),
    disabled: await button.isDisabled()}
  await page.route('**/api/v1/scheduled/by-time/check', async (route) => {
    const reply = await route.fetch()
    await route.fulfill({json: {...await reply.json(), clash: {networks: 5, tuners: 4,
      skips: [{uuid: 'a'.repeat(32), title: 'Farmer Wants a Wife', network: 'Seven'}]}}})
  })
  await page.fill('#by-time-end', '01:30')
  await page.dispatchEvent('#by-time-end', 'change')
  await page.waitForSelector('#series-options button:text-is("Record and skip Seven")')
  const overnight = await page.textContent('.by-time-check .episode-name')
  await page.fill('#by-time-name', 'Carols by Candlelight')
  await button.click()
  await page.waitForSelector('#series-options:not([open])', {state: 'attached'})
  const row = page.locator('.scheduled-row', {hasText: 'Carols by Candlelight'})
  await row.waitFor()
  const rowText = await row.textContent()
  await context.close()
  assert.match(first.name, /^ABC TV \d+:[03]0[ap]m$/)
  assert.match(first.length, /^1h\b/)
  assert.deepEqual([first.cancels, moved], [1, '23:00'])
  assert.deepEqual(equal, {disabled: true,
    text: 'Choose an end time within 12 hours of the start time.'})
  assert.match(overnight, /^3h 30\smin\s· Ends \w{3} \d+ \w{3,4}$/)
  assert.match(rowText, /By time/)
})

test('a recording that a clash skipped has Cancel, and goes from Scheduled', {skip}, async () => {
  const {context, page} = await openPage('scheduled')
  const row = page.locator('.scheduled-row', {hasText: 'Skipped for a clash'})
  await row.first().waitFor()
  const buttons = await row.first().locator('button').allTextContents()
  await row.first().locator('button').click()
  await page.click('#confirm[open] button:text-is("Cancel recording")')
  await waitUntil(page, () => !document.querySelector('.scheduled-row .clash-mark'))
  const toast = await page.textContent('#toast')
  await context.close()
  assert.deepEqual(buttons, ['Cancel'])
  assert.match(toast, /cancelled/i)
})

test('Add is off while the chosen scope has more than 100 matches', {skip}, async () => {
  const {context, page} = await openPage('scheduled')
  await page.route('**/api/v1/watchlist/preview*', (route) => route.fulfill({json: {
    words: 'Lantern', titles: 100, descriptions: 101, programmes: []}}))
  await page.fill('#appears-title', 'Lantern')
  await page.click('.appears-form button')
  await page.waitForSelector('#series-options[open] #watch-words-scope')
  const state = async () => ({
    disabled: await page.isDisabled('#series-options button:text-is("Add to the Watchlist")'),
    message: await page.locator('.watch-words-limit').allTextContents()})
  const titles = await state()
  await page.selectOption('#watch-words-scope', 'true')
  const everywhere = await state()
  await context.close()
  assert.deepEqual(titles, {disabled: false, message: []})
  assert.deepEqual(everywhere, {disabled: true,
    message: ['Too many programmes match. Try a longer name.']})
})

test('a detail line on a phone starts and ends each row with a fact, not a dot', {skip},
  async () => {
    const {context, page} = await openPage('recordings')
    await page.waitForSelector('#recordings-list .facts')
    await page.evaluate(() => {
      for (const group of document.querySelectorAll('#recordings-list details')) group.open = true
    })
    const rows = await page.evaluate(() => [...document.querySelectorAll('#recordings-list .facts')]
      .filter((line) => line.offsetParent)
      .flatMap((line) => {
        const edge = line.getBoundingClientRect().left
          + parseFloat(getComputedStyle(line.firstElementChild).paddingLeft)
        return [...line.querySelectorAll('.fact')].slice(1).map((fact) => {
          const dot = fact.querySelector('.fact-dot').getBoundingClientRect()
          const wrapped = fact.offsetTop > line.firstElementChild.offsetTop
            && fact.offsetTop > fact.previousElementSibling.offsetTop
          return {wrapped, hidden: dot.right <= edge + 0.5}
        })
      }))
    await context.close()
    assert.ok(rows.some(({wrapped}) => wrapped), 'a line wraps at this width')
    assert.ok(rows.every(({wrapped, hidden}) => wrapped === hidden))
  })
