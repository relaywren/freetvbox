import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import path from 'node:path'
import {fileURLToPath} from 'node:url'
import {renderParts} from '../src/renderer/views.js'
import {fixtures} from '../src/renderer/fixtures.js'

const rendererDir = path.join(path.dirname(fileURLToPath(import.meta.url)), '..', 'src', 'renderer')
const appSource = fs.readFileSync(path.join(rendererDir, 'app.js'), 'utf8')
const handledActions = new Set([...appSource.matchAll(/^ {2}'?([a-z-]+)'?: /gm)]
  .map(([, name]) => name))

const HEADINGS = {
  start: 'Installer',
  'before-you-start': 'Before you start',
  'before-you-start-ticked': 'Is this box yours to change?',
  'service-mode': 'Which remote do you have?',
  'service-mode-numbers': 'Don’t press the number keys on this screen.',
  'service-mode-123': 'Don’t press the number keys on this screen.',
  'find-the-box': 'Find the box',
  'find-unfinished': 'Finish the uninstall',
  'no-box': 'No reply from 192.168.1.44.',
  confirm: 'Install Freetvbox on this box?',
  'confirm-phoenix': 'PhoenixDVR files are on the hard drive.',
  'phoenix-stick': 'Take the PhoenixDVR USB stick out',
  'confirm-full': 'Install Freetvbox on this box?',
  ownership: 'To go back to Fetch at any time, open this installer, click',
  'ownership-ticked': 'Is this box yours to change?',
  'progress-copy': 'Copy Freetvbox to the box',
  'progress-restart': 'until the box is back from its first restart',
  'progress-recorder': 'You can leave it now.',
  'progress-slow': 'This is taking longer than usual. Switch the box off and on at the wall, once.',
  'progress-steps': 'Show less',
  'progress-running': 'Installing Freetvbox',
  'progress-muted': 'Installing Freetvbox',
  progress: 'The install stopped',
  'progress-stopped-restart': 'Find the box again',
  'progress-stopped-import': 'some may not show on the TV yet',
  'unfinished-install': 'The last install didn’t finish',
  'unfinished-install-service-mode': 'Change my choices',
  'find-unfinished-install': 'The install didn’t finish',
  'back-to-fetch': 'The box is going back to Fetch',
  'pairing-code': 'Type the code from the TV',
  'pairing-code-again': 'That code isn’t right. Try again.',
  done: 'Freetvbox is ready',
  'done-first': 'Freetvbox is ready',
  'done-setup': 'Freetvbox is ready',
  'done-weak': 'Freetvbox is ready',
  installed: 'Update to 1.0.0',
  'installed-silent': 'Choose Update to 1.0.0 to fix it.',
  'installed-same': 'Repair',
  'installed-nothing-left': 'Repair',
  'installed-new-computer': 'Look for recordings and settings that are still on the hard drive.',
  'installed-unread': 'Look for recordings and settings that are still on the hard drive.',
  'installed-newer': 'Get the newest installer',
  'installed-newer-uninstall': 'This box has a newer Freetvbox.',
  'bring-in': 'They stay as they are now.',
  'bring-in-last': 'They replace the settings, favourites and remote buttons that are on the box.',
  'bring-in-fetch': 'They replace the 12 favourites that are on the box.',
  'bring-in-rest': 'What didn’t come back last time, from',
  'progress-bring-in': 'Bringing in your recordings and settings',
  'bring-in-done': 'Finished',
  'uninstall-confirm': 'Uninstall Freetvbox?',
  'uninstall-confirm-paired': 'only Lounge-iMac, the computer that installed Freetvbox, can finish it.',
  'uninstall-running': 'Uninstalling Freetvbox',
  'uninstall-failed': 'The uninstall stopped',
  'find-freetvbox': 'On each TV, Settings › Network shows its IP address.',
  'find-locked': 'Freetvbox was installed on this box from another computer.',
  'find-locked-uninstall': 'open this installer on Lounge-iMac, the computer that installed Freetvbox.',
  'find-none': 'No box with Freetvbox on this network.',
  unfinished: 'The last uninstall didn’t finish',
  'unfinished-reason': 'The box stopped the uninstall.',
  uninstalled: 'Freetvbox is uninstalled',
  'uninstalled-deleted': 'Your Freetvbox recordings and settings are deleted.',
  'uninstalled-windows': 'open Settings, then Apps',
  'uninstalled-files-stay': 'couldn’t be deleted and stay on the hard drive',
  'uninstalled-unseen': 'You chose to delete',
  'uninstalled-login-left': 'The saved password for this box couldn’t be deleted',
  'no-reply': 'No reply from the box yet',
  'no-reply-paired': 'open this installer on Lounge-iMac, the computer that installed Freetvbox, to finish the uninstall.',
  'no-reply-stopped': 'You stopped the wait',
  'no-reply-checking': 'Checking the box.'
}

Object.assign(HEADINGS, {
  'confirm-first': 'Have a Freetvbox backup file?',
  'confirm-two-installs': 'An earlier install',
  'confirm-earlier-install': 'An earlier install',
  'confirm-fetch': 'Where should your settings come from?',
  'confirm-fetch-no-lock': 'set it again on the TV.',
  'confirm-no-file': 'Choose your backup file first, then click Install.',
  'confirm-file': 'The favourites and series recordings in the file will be on the TV.',
  'confirm-file-older': 'Changes you made after 14 December 2026, 8:15 pm aren’t in this file.',
  'confirm-fresh': 'Your old Freetvbox and Fetch settings stay on the hard drive, but',
  'confirm-computer': 'They’re on this computer.',
  'confirm-computer-fresh': 'your old Freetvbox settings stay on this computer, but',
  'confirm-first-file': 'What you’d set up on the Fetch software.',
  'confirm-unread': 'Your recordings and settings are safe on the hard drive, but the installer couldn’t read them just now.',
  'drive-ready-file': 'Saved on 23 December 2026, 6:05 pm.',
  'done-update': 'Freetvbox is updated',
  'done-repair': 'Freetvbox is repaired',
  'done-repair-offline': 'Freetvbox is repaired',
  'confirm-no-return': 'To go back to Fetch, finish the install first, then choose Uninstall.',
  'confirm-going-back': 'Going back to Fetch…',
  'progress-stopped-check': 'Nothing was changed on the box, and your recordings are safe.',
  'progress-stopped-trial': 'The box is back in Service Mode. Don’t press the number keys.',
  'bring-in-deleting': 'Delete them',
  'bring-in-failed': 'Bringing in your recordings stopped',
  'uninstall-failed-delete': 'Your Fetch recordings are safe.',
  'done-reinstall': 'If you used these, set them up again',
  'done-reinstall-missing': 'Freetvbox is ready, but some things didn’t come back',
  'drive-reading': 'Reading the hard drive to check that it',
  'empty-drive': 'Set up the empty hard drive',
  'empty-drive-big': 'This drive is bigger than 1 TB.',
  'empty-drive-unfinished': 'Finish setting up the hard drive',
  'drive-not-empty': 'The hard drive in this box isn&#39;t empty, and the installer can&#39;t use it as it is.',
  'drive-progress': 'Setting up the hard drive',
  'drive-failed': 'The set-up stopped',
  'drive-ready': 'The hard drive is ready.',
  'find-searching': 'Type the IP address shown on the TV',
  'find-nothing': 'Settings › Privacy &amp; Security › Local Network.',
  'hidden-question': 'Let the installer find the box',
  'hidden-looking': 'Looking for the box…',
  'hidden-no-reply': 'its address didn&#39;t show up.',
  'hidden-not-here': 'no sign of the box on this network.',
  'hidden-in-use': 'Another device on your network uses 10.0.0.88.',
  'hidden-vpn': 'A VPN on this computer is in the way.',
  'hidden-wide': 'The installer can&#39;t search this network',
  'hidden-own-address': 'The installer needs that address to find the box.',
  'hidden-cancelled': 'Click Find it for me to try again.',
  'hidden-two-boxes': 'MAC ends in 00:3C:4D',
  'reach-another': 'Type the IP address shown on the TV',
  'reach-nearby': 'Your box is on this network.',
  'reach-leftover': 'choose Restart in Windows, not Shut down.',
  'reach-question': 'You&#39;ll need your Mac password.',
  'reach-question-windows': 'Click Yes when Windows asks',
  'reach-connecting': 'Connecting to the box…',
  'reach-cancelling': 'Stopping the connection…',
  'reach-stopped': 'You cancelled the connection.',
  'find-checking': 'Checking the box…',
  'installed-reading': 'Connecting to the box…',
  'reach-cancelled': 'Click Connect to try again.',
  'reach-no-reply': 'No reply from 10.204.236.90.',
  'reach-not-here': 'The box isn&#39;t on this network.',
  'reach-no-lease': 'Your router didn&#39;t give the box an address.',
  'reach-overlaps': 'This computer can&#39;t use 10.204.236.90.',
  'reach-own-address': 'This computer already has the address 10.0.0.77.',
  'reach-other-card': 'Another network on this computer uses the same addresses as the box.',
  'reach-address-taken': 'This computer already has an address in the range of the box.',
  'reach-refused': 'The network change wasn&#39;t allowed.'
})

const fullHtml = (parts) => [parts.steps, parts.view, parts.actions, parts.overlay].join('\n')

test('a stopped uninstall never shows as ready to install', () => {
  const {view} = renderParts(fixtures['find-unfinished'])
  assert.doesNotMatch(view, /Ready to install|Service Mode<|is-ready/)
  for (const side of ['Finish the uninstall', 'Uninstalling now', 'Waiting to restart']) {
    assert.ok(view.includes(side), side)
  }
})

test('the window imports no file that needs Node', () => {
  const reached = new Set()
  const follow = (file) => {
    if (reached.has(file)) return
    reached.add(file)
    const source = fs.readFileSync(file, 'utf8')
    assert.doesNotMatch(source, /from 'node:/, path.basename(file))
    for (const [, target] of source.matchAll(/from\s+'(\.[^']+\.js)'/g)) {
      follow(path.resolve(path.dirname(file), target))
    }
  }
  follow(path.join(rendererDir, 'app.js'))
  assert.ok(reached.size > 4)
})

test('every fixture has an expected heading', () => {
  assert.deepEqual(Object.keys(fixtures).sort(), Object.keys(HEADINGS).sort())
})

for (const [name, fixture] of Object.entries(fixtures)) {
  test(`the ${name} screen renders its content`, () => {
    const html = fullHtml(renderParts(fixture))
    assert.ok(html.replace(/<span class="(?:exact-text|no-wrap)">|<\/span>/g, '').replace(/\s+/g, ' ').includes(HEADINGS[name]), `missing "${HEADINGS[name]}"`)
    assert.doesNotMatch(html.replace(/<[^>]+>/g, ' '), /\b(undefined|NaN|null)\b|\[object/)
  })

  test(`every button on the ${name} screen has a handler`, () => {
    const actions = [...fullHtml(renderParts(fixture)).matchAll(/data-action="([^"]+)"/g)]
      .map(([, action]) => action)
    assert.deepEqual(actions.filter((action) => !handledActions.has(action)), [])
  })
}

test('the failed install leaves the advice and the Try again button on screen', () => {
  const parts = renderParts(fixtures.progress)
  assert.match(parts.view, /class="advice-text">Check that the aerial cable/)
  assert.match(parts.actions, /data-action="try-again">Try again</)
  assert.match(parts.view.replace(/\s+/g, ' '), /Copy the details for a bug report/)
})

const buttonsOf = (name) => [...renderParts(fixtures[name]).actions
  .matchAll(/class="btn (\w+)"\s+data-action="([^"]+)"/g)].map(([, kind, action]) => `${kind} ${action}`)

test('Stopped leads to Find the box again when the box did not come back, else to Try again', () => {
  assert.deepEqual(buttonsOf('progress'), ['quiet quit', 'quiet find-again', 'primary try-again'])
  assert.deepEqual(buttonsOf('progress-stopped-restart'), ['quiet quit', 'quiet try-again', 'primary find-again'])
  assert.deepEqual(buttonsOf('uninstall-failed'), ['quiet quit', 'quiet start-over', 'primary try-again'])
  assert.deepEqual(buttonsOf('progress-stopped-trial'), ['quiet quit', 'quiet try-again', 'primary find-again'])
})

test('an unfinished install has one main button, and a way to the other choices', () => {
  assert.deepEqual(buttonsOf('unfinished-install'), ['quiet back', 'primary carry-on'])
  assert.match(renderParts(fixtures['unfinished-install']).view, /data-action="other-way">Repair or uninstall instead</)
  assert.doesNotMatch(renderParts(fixtures['find-unfinished-install']).view, /Ready to install/)
})

test('the PhoenixDVR stick question has Stop as the main button', () => {
  const {overlay} = renderParts(fixtures['phoenix-stick'])
  assert.match(overlay, /type="submit" class="btn primary">Stop\s*</)
  assert.match(overlay, /data-answer="yes">Install anyway</)
})

test('an installed box shows one button that reads Update or Repair', () => {
  assert.match(renderParts(fixtures.installed).actions, />Update to 1\.0\.0</)
  assert.match(renderParts(fixtures['installed-same']).actions, /data-action="update">Repair</)
})

test('Done says what to do next on the TV, on the phone and with the cable', () => {
  const words = (name) => renderParts(fixtures[name]).view.replace(/<[^>]+>/g, '').replace(/\s+/g, ' ')
  assert.match(words('done'),
    /On the TV Pick up the remote and press OK to watch the welcome video, or Back to skip it\./i)
  assert.match(words('done-repair'), /as they were\. Pick up the remote and press OK/)
  const noVideo = {...fixtures.done, result: {...fixtures.done.result, welcomeWaits: false}}
  assert.match(renderParts(noVideo).view, /The arrows and OK work the menu\./)
  const updatedWithNoVideo = {...fixtures['done-repair'], result: noVideo.result}
  assert.doesNotMatch(renderParts(updatedWithNoVideo).view, /Pick up the remote/)
  assert.match(words('done-setup'), /follow the steps on the screen\./)
  assert.match(words('done'), /Open http:\/\/192\.168\.1\.41\/ to record, browse the guide/)
  assert.match(words('done'), /you can unplug the cable\..*Added ?34 TV channels and 32 Fetch recordings\./)
  assert.doesNotMatch(words('done'), /router|question/)
  const wired = {...fixtures.done, result: {...fixtures.done.result, wifiAddress: null}}
  assert.match(renderParts(wired).view, /Leave it in, because the box isn’t on Wi-Fi\./)
})

test('the step bar names the action on a box that has Freetvbox', () => {
  const third = (name) => renderParts(fixtures[name]).steps.match(/<\/span>([^<]+)<\/li>/g)[2]
    .replace(/<[^>]+>/g, '')
  assert.deepEqual(['find-freetvbox', 'installed', 'installed-same', 'installed-new-computer',
    'progress-bring-in', 'uninstall-confirm', 'uninstall-running', 'done-update', 'done-repair',
    'bring-in', 'bring-in-done'].map(third),
  ['Repair or uninstall', 'Update', 'Repair', 'Bring in', 'Bring in', 'Uninstall', 'Uninstall', 'Update',
    'Repair', 'Bring in', 'Bring in'])
})

test('the way back to Fetch shows only when the box can take it, and a line tells the other way', () => {
  const has = (facts) => /data-action="go-back-to-fetch"/.test(renderParts({...fixtures.confirm,
    facts: {...fixtures.confirm.facts, ...facts}}).actions)
  assert.deepEqual([has({}), has({canGoBack: false})], [true, false])
  assert.doesNotMatch(renderParts(fixtures.confirm).view, /finish the install first/)
})

test('while the box goes back to Fetch every button on the page is off', () => {
  const {view, actions} = renderParts(fixtures['confirm-going-back'])
  assert.match(actions, /Going back to Fetch…/)
  for (const [button] of (view + actions).matchAll(/<button[^>]*>/g)) assert.match(button, / disabled/)
})

test('during the delete every tick, source and button is off', () => {
  const {view, actions} = renderParts(fixtures['bring-in-deleting'])
  for (const [button] of (view + actions).matchAll(/<button[^>]*>/g)) assert.match(button, / disabled/)
})

test('a box from another computer cannot be continued, and a stopped uninstall keeps its words', () => {
  for (const name of ['find-locked', 'find-locked-uninstall']) {
    assert.match(renderParts(fixtures[name]).actions, /data-action="continue" disabled/)
  }
  const named = renderParts({...fixtures['find-locked'],
    boxes: [{...fixtures['find-locked'].boxes[0], installedFrom: 'Lounge-iMac'}]}).view
  assert.match(named, /installed on this box from Lounge-iMac\./)
  assert.match(named, /open the installer on that computer\./)
  assert.match(renderParts(fixtures['find-locked-uninstall']).view, /saved password for this box is not on this computer/)
})

test('without the login that finishes it, Quit is the main button of No reply', () => {
  assert.deepEqual(buttonsOf('no-reply'), ['quiet quit', 'primary check-again'])
  assert.deepEqual(buttonsOf('no-reply-paired'), ['quiet check-again', 'primary quit'])
  assert.deepEqual(buttonsOf('bring-in-done'), ['quiet copy-details', 'primary quit'])
})

test('every stopped page says how to stop for now, and has the buttons that it names', () => {
  for (const [name, fixture] of Object.entries(fixtures).filter(([, {failed}]) => failed)) {
    const {view, actions} = renderParts(fixture)
    const words = view.replace(/<[^>]+>/g, ' ').replace(/\s+/g, ' ')
    assert.match(words, /To stop for now, click Quit\. Open the installer later to carry on\./, name)
    for (const [, label] of words.matchAll(/click (Try again|Search again|Find the box again|Quit)/gi)) {
      assert.match(actions, new RegExp(`>${label}<`), `${name}: ${label}`)
    }
  }
})

test('what is missing comes first after a reinstall, and a first install stays as it is', () => {
  const heads = (fixture) => [...renderParts(fixture).view.matchAll(/<h1>([^<]+)|class="(next-steps|notice is-warning has-icon missing)"/g)]
    .map(([, title, name]) => title ?? name)
  const missing = fixtures['done-reinstall-missing']
  assert.deepEqual(heads(missing), ['Freetvbox is ready, but some things didn’t come back',
    'notice is-warning has-icon missing', 'next-steps'])
  const first = {...missing, result: {...missing.result, across: {...missing.result.across, isBack: false}}}
  assert.deepEqual(heads(first), ['Freetvbox is ready', 'next-steps', 'notice is-warning has-icon missing'])
})

test('an update and a repair end with one line and no next steps', () => {
  for (const name of ['done-update', 'done-repair']) {
    const {view} = renderParts(fixtures[name])
    assert.match(view, /Your recordings, channels and settings are as they were\./)
    assert.doesNotMatch(view, /next-steps/)
  }
})

test('Cancel stands beside the code from the TV', () => {
  assert.match(renderParts(fixtures['pairing-code']).overlay, /data-answer="cancel">Cancel</)
})

test('Confirm says the usual time, and names the factory version only when it is not tested', () => {
  assert.match(renderParts(fixtures.confirm).actions, /Usually about 20 minutes\./)
  assert.doesNotMatch(renderParts(fixtures.confirm).view, /Factory version|tuners/)
  assert.match(renderParts(fixtures['confirm-full']).view, /Factory version 1\.0\.1832 \(not tested\)/)
})

test('Get ready goes on only with the ownership tick', () => {
  const {view, actions} = renderParts(fixtures['before-you-start'])
  assert.match(view, /role="checkbox" aria-checked="false"\s+data-action="toggle-ownership"/)
  assert.match(actions, /data-action="show-service-mode" disabled>Next</)
  assert.match(actions, /Tick the line above to go on\./)
  assert.match(renderParts(fixtures['before-you-start-ticked']).actions,
    /data-action="show-service-mode">Next</)
  assert.match(view.replace(/\s+/g, ' '), /While an account is open, Fetch’s terms limit changes/)
})

const keyOrder = (name) => renderParts(fixtures[name]).view.match(/class="keys" role="img" aria-label="([^"]+)"/)?.[1]

test('each remote has one full key sequence, and no keys show before the choice', () => {
  assert.equal(keyOrder('service-mode'), undefined)
  assert.match(renderParts(fixtures['service-mode']).actions, /data-action="find" disabled/)
  assert.equal(keyOrder('service-mode-numbers'), 'up, down, left, right, 6, 9, 1, 5, red key')
  assert.equal(keyOrder('service-mode-123'), 'up, down, left, right, 123 with the remote covered, ' +
    '6, 9, 1, 5, 123 with the remote covered, red key')
})

test('the danger of the number keys stands beside a drawing of that screen, for both remotes', () => {
  for (const name of ['service-mode-numbers', 'service-mode-123']) {
    const [, note] = renderParts(fixtures[name]).view.split('class="danger-note"')
    assert.match(note, /<svg viewBox="0 0 200[^]*IP 10\.x\.x\.x/, name)
    assert.match(note, /some of those can erase data on the box\. Put the remote down now\./, name)
    assert.match(renderParts(fixtures[name]).actions, /It often takes a few tries\./, name)
  }
})

test('the start screen has two paths and no other action', () => {
  const {view, actions} = renderParts(fixtures.start)
  assert.match(view, /Free-to-air TV on your old Fetch box,<br>rebuilt to be quick, simple and\s+free\./)
  assert.deepEqual([...view.matchAll(/data-action="([^"]+)"/g)].map(([, name]) => name),
    ['begin', 'manage'])
  assert.equal(actions, '')
})

test('Bring in shows only when something is left, or when that is not known yet', () => {
  const hasImport = (name) => /data-option="bring-in"/.test(renderParts(fixtures[name]).view)
  assert.deepEqual(['installed', 'installed-same', 'installed-new-computer', 'installed-unread',
    'installed-nothing-left', 'installed-newer'].map(hasImport), [true, true, true, true, false, false])
})

test('Finish uninstall says what the first choice does with the recordings', () => {
  const view = (level) => renderParts({...fixtures.unfinished,
    box: {...fixtures.unfinished.box, level}}).view
  assert.match(view('a'), /so they stay\./)
  assert.match(view('b'), /so they go for good\./)
  assert.doesNotMatch(view(null), /You chose/)
})

test('a newer box offers the newest installer for Uninstall and starts nothing', () => {
  const {view, actions} = renderParts(fixtures['installed-newer-uninstall'])
  assert.match(view.replace(/\s+/g, ' '),
    /This box has a newer Freetvbox\. Download the newest installer to uninstall it\./)
  assert.match(actions, /data-action="open-newest">Get the newest installer</)
  assert.doesNotMatch(actions, /uninstall/)
})

test('the last screen says deleted only when the app saw it', () => {
  const words = (result) => renderParts({...fixtures.uninstalled,
    result: {...fixtures.uninstalled.result, ...result}}).view.replace(/\s+/g, ' ')
  assert.match(words({level: 'b', filesStay: false}), /settings are deleted\./)
  for (const level of ['a', 'b']) {
    const stay = words({level, filesStay: true})
    assert.match(stay, /Some Freetvbox files couldn’t be deleted and stay on the hard drive\./)
    assert.doesNotMatch(stay, /settings are deleted|install Freetvbox again/)
  }
  assert.doesNotMatch(words({level: 'b', filesStay: null}), /settings are deleted/)
  assert.match(words({level: 'b', filesStay: null}), /The box deletes them as it uninstalls\./)
  assert.doesNotMatch(words({level: 'a', filesStay: null}), /are kept on the hard drive/)
})

test('an uninstall that ends in Service Mode never speaks of Fetch', () => {
  const box = {...fixtures.unfinished.box, level: 'c'}
  assert.match(renderParts({...fixtures.unfinished, box}).view, /put the box in Service Mode/)
  assert.doesNotMatch(renderParts({...fixtures.unfinished, box}).view, /Fetch software/)
  assert.doesNotMatch(renderParts({...fixtures['no-reply'], box}).view, /Welcome to Fetch/)
})

test('without a name the words for the other computer still make a sentence', () => {
  const {view} = renderParts({...fixtures['uninstall-confirm'], boxFacts: {canFinish: false}})
  assert.match(view.replace(/\s+/g, ' '), /only the computer that installed Freetvbox can finish it\./)
})

test('while Check again runs, Stop waiting takes the place of Quit', () => {
  const {actions} = renderParts(fixtures['no-reply-checking'])
  assert.match(actions, /data-action="stop-waiting">Stop waiting</)
  assert.doesNotMatch(actions, /data-action="quit"/)
})

test('Stop waiting shows only while the box works by itself', () => {
  const has = (state) => /stop-waiting/.test(renderParts(state).actions)
  assert.equal(has(fixtures['uninstall-running']), true)
  const early = {...fixtures['uninstall-running'], phases: [{title: 'Check the box', status: 'running'}]}
  assert.deepEqual([early, fixtures['progress-running'], fixtures['progress-bring-in']].map(has),
    [false, false, false])
})

test('the version text of a box cannot add a button', () => {
  const box = {...fixtures.installed.box, version: '<button data-action="uninstall">x'}
  for (const state of [{...fixtures.installed, box}, {...fixtures['find-freetvbox'], boxes: [box]}]) {
    assert.doesNotMatch(renderParts(state).view, /<button data-action="uninstall">x/)
  }
})

test('Delete them tells what it deletes, also from an earlier install', () => {
  const detail = (boxFacts) => renderParts({...fixtures['uninstall-confirm'], boxFacts}).view
  assert.match(detail({recordings: 1}), /Deletes 1 Freetvbox recording for good\. Fetch/)
  assert.match(detail({recordings: 14, kept: {recordings: 12}}),
    /Deletes 14 Freetvbox recordings for good, including 12 from an earlier install\. Fetch/)
  assert.match(detail({recordings: 2, kept: {recordings: 0, hasSettings: true}}),
    /for good, and the settings from an earlier install\. Fetch/)
  assert.match(detail({recordings: null}), /Deletes them for good\./)
})

test('Bring in waits for a tick or a source, and never offers a file or a fresh start', () => {
  const {view, actions} = renderParts(fixtures['bring-in'])
  assert.match(actions, /data-action="bring-in">Bring in</)
  assert.doesNotMatch(view, /Start fresh|backup file/)
  const nothing = {...fixtures['bring-in'],
    answers: {'restore-recordings': false, 'import-recordings': false}}
  assert.match(renderParts(nothing).actions, /data-action="bring-in" disabled/)
  assert.doesNotMatch(renderParts({...nothing, source: 'last-install'}).actions, /disabled/)
})

test('exact words have the pill, and buttons and lists stay plain', () => {
  const pills = (name) => [...fullHtml(renderParts(fixtures[name]))
    .matchAll(/<span class="exact-text">([^<]+)</g)].map(([, text]) => text)
  assert.deepEqual(pills('uninstalled'), ['~/.config/freetvbox'])
  assert.deepEqual(pills('uninstall-failed'), ['192.168.1.52'])
  assert.deepEqual(pills('confirm'), ['192.168.1.40'])
  assert.deepEqual(pills('confirm-file'), ['192.168.1.40', 'freetvbox-backup-2026-12-23.json'])
  assert.deepEqual([pills('installed'), pills('find-the-box')], [[], []])
  assert.deepEqual(pills('done'), ['http://192.168.1.41/'])
})

test('no screen says Remove or names a command', () => {
  for (const [name, fixture] of Object.entries(fixtures)) {
    const words = fullHtml(renderParts(fixture)).replace(/<[^>]+>/g, ' ')
    assert.doesNotMatch(words, /\bremov(?:e|al|ing)\b|freetvbox (?:install|uninstall)\b/i, name)
  }
})

test('the last screen of an uninstall has Quit only, and no reply has Check again', () => {
  const buttons = (name) => [...renderParts(fixtures[name]).actions
    .matchAll(/data-action="([^"]+)"/g)].map(([, action]) => action)
  assert.deepEqual(buttons('uninstalled'), ['quit'])
  assert.deepEqual(buttons('no-reply'), ['quit', 'check-again'])
})

const labelOf = (state) => renderParts(state).view.match(/<label for="address">([^]*?)<\/label>/)?.[1]
  .replace(/<span[^>]*aria-hidden="true">[^<]*<\/span>/, '').replace(/<[^>]+>/g, '')

test('beside a list the address panel is one link, and it is open when no box is listed', () => {
  const plain = 'Type the IP address shown on the TV'
  for (const name of ['find-the-box', 'find-freetvbox', 'find-checking', 'drive-not-empty']) {
    assert.equal(labelOf(fixtures[name]), undefined, name)
    assert.match(renderParts(fixtures[name]).view, /data-action="show-address"[^>]*>My box isn’t in the list</, name)
  }
  for (const name of ['find-nothing', 'reach-nearby', 'reach-another', 'no-box', 'reach-cancelled']) {
    assert.equal(labelOf(fixtures[name]), plain, name)
  }
  for (const name of ['reach-connecting', 'reach-cancelling']) {
    assert.equal(labelOf(fixtures[name]), 'IP address from the TV', name)
  }
})

test('while the app works, every older hint on Find the box is hidden', () => {
  for (const name of ['reach-connecting', 'reach-cancelling']) {
    const {view} = renderParts(fixtures[name])
    assert.match(view, /class="hint placeholder" aria-hidden="true">/, name)
    assert.match(view, /class="panel where is-busy"/, name)
    assert.doesNotMatch(view, /class="no-box-help/, name)
    assert.doesNotMatch(view, /Your box is on this network/, name)
  }
  assert.match(renderParts(fixtures['find-checking']).view, /data-action="show-address" disabled>/)
  assert.doesNotMatch(renderParts(fixtures['reach-no-reply']).view, /is-busy|placeholder"/)
})

test('the way to find a box with a black TV is beside each address field, and not for a box with Freetvbox', () => {
  const offers = (state) => /data-action="find-hidden">Find it for me</.test(renderParts(state).view)
  for (const name of ['find-nothing', 'reach-nearby', 'reach-another', 'no-box', 'reach-no-reply',
    'hidden-no-reply', 'hidden-cancelled']) assert.equal(offers(fixtures[name]), true, name)
  assert.equal(offers(fixtures['find-the-box']), false)
  assert.equal(offers(fixtures['find-none']), false)
  assert.doesNotMatch(renderParts(fixtures['reach-nearby']).view, /put the box in Service Mode first/)
})

test('a failed search or connect has two actions for a bug report, and a cancel has none', () => {
  const buttons = (name) => renderParts(fixtures[name]).view
    .match(/data-action="copy-details">Copy the details for a bug report<|data-action="post-on-github">Post it on\s+GitHub</g)?.length ?? 0
  for (const name of ['hidden-no-reply', 'hidden-vpn', 'reach-no-reply']) assert.equal(buttons(name), 2, name)
  for (const name of ['hidden-cancelled', 'reach-cancelled', 'find-nothing']) assert.equal(buttons(name), 0, name)
})

test('a box near by is never called No box found', () => {
  assert.doesNotMatch(renderParts(fixtures['reach-nearby']).view, /No box/)
  for (const name of ['find-searching', 'find-nothing']) {
    const {view, actions} = renderParts(fixtures[name])
    assert.doesNotMatch(view, /class="searching"|Searching|No box found/, name)
    assert.doesNotMatch(actions, /Search again/, name)
  }
  assert.match(renderParts({...fixtures['find-searching'], flow: 'manage'}).view, /Searching this network…/)
  assert.doesNotMatch(renderParts({...fixtures['find-nothing'], platform: 'win32'}).view, /On a Mac/)
})

test('No reply says nothing about Check again while the check runs', () => {
  assert.match(renderParts(fixtures['no-reply']).view, /Click Check again\./)
  const checking = renderParts({...fixtures['no-reply-checking'], isWaitStopped: true}).view
  assert.doesNotMatch(checking, /lick Check again|You stopped the wait/)
})

test('the Confirm screen has a tick for each recording kind and one choice of settings', () => {
  const {view} = renderParts(fixtures.confirm)
  const ticks = [...view.split('source-list')[0].matchAll(/role="checkbox" aria-checked="(true|false)"\s+data-action="toggle-choice" data-choice="([a-z-]+)"/g)]
    .map(([, checked, key]) => [key, checked])
  assert.deepEqual(ticks, [['restore-recordings', 'true'], ['import-recordings', 'true']])
})

test('the backup row asks for a file, then shows its name and a way to change it', () => {
  const row = (screen) => renderParts(fixtures[screen]).view
  assert.match(row('confirm'), /data-action="choose-file"[^>]*>Choose file</)
  assert.match(row('confirm-file'),
    />freetvbox-backup-2026-12-23\.json<\/span><\/span>\s+<button[^>]+data-action="choose-file"[^>]*>Change</)
  const hostile = {...fixtures['confirm-file'], sources: {...fixtures['confirm-file'].sources,
    file: {name: '<img src=x>.json', savedOn: 'x', savedAt: 0}}}
  assert.ok(renderParts(hostile).view.includes('&lt;img src=x&gt;.json'))
})

test('Done points to the copied details for favourites picked without a question', () => {
  const {view} = renderParts(fixtures.done)
  assert.match(view, /1 favourite matched more than one channel\. Click\s+Copy the details/)
  assert.doesNotMatch(view, /3 SBS ONE HD/)
})

const flatView = (state) => renderParts(state).view.replace(/<svg[^]*?<\/svg>/g, '').replace(/\s+/g, ' ')

test('walk away shows only after the first restart, and never beside a slow step', () => {
  const canLeave = (name) => /You can leave it now\./.test(flatView(fixtures[name]))
  assert.deepEqual(['progress-copy', 'progress-restart', 'progress-recorder', 'progress-running',
    'progress-slow', 'uninstall-running'].map(canLeave), [false, false, true, true, false, false])
  assert.match(flatView(fixtures['progress-copy']), /Stay nearby/)
})

test('the wall switch is named only when the last restart is slow', () => {
  const names = Object.keys(fixtures).filter((name) => fixtures[name].running &&
    /off and on at the wall/.test(flatView(fixtures[name])))
  assert.deepEqual(names, ['progress-slow'])
  assert.doesNotMatch(flatView({...fixtures['progress-restart'], isSlow: true}), /at the wall/)
})

test('finished steps are one line, and Show every step lists them all', () => {
  const rows = (name) => renderParts(fixtures[name]).view.match(/<li class="phase /g).length
  assert.match(flatView(fixtures['progress-running']), /4 steps done.*Find TV channels.*Next: Record a 30-second test/)
  assert.deepEqual([rows('progress-running'), rows('progress-steps')], [3, 8])
})

test('text from the box is escaped', () => {
  const html = renderParts({...fixtures['no-box'], notice: {kind: 'error', title: '<img src=x>'}}).view
  assert.ok(html.includes('&lt;img src=x&gt;'))
})

test('the channel search has the music button with its credit, on and off', () => {
  const on = renderParts(fixtures['progress-running']).view
  assert.match(on, /aria-label="Mute the music" title="Music: “Local Forecast – Elevator” by Kevin MacLeod \(incompetech\.com\), licensed under CC BY 4\.0\."/)
  assert.equal(on.match(/data-action="toggle-music"/g).length, 1)
  assert.match(renderParts(fixtures['progress-muted']).view, /aria-label="Play the music"/)
  assert.doesNotMatch(renderParts(fixtures['progress-copy']).view, /toggle-music/)
})

test('only a running scan step in an install has the music button', () => {
  const failed = renderParts(fixtures.progress).view
  const removal = renderParts({...fixtures['progress-running'], action: 'remove'}).view
  const waiting = renderParts({...fixtures['progress-running'], phases:
    fixtures['progress-running'].phases.map((phase) => ({...phase, status: 'waiting'}))}).view
  for (const view of [failed, removal, waiting]) assert.doesNotMatch(view, /toggle-music/)
})

test('Done ends with Quit', () => {
  assert.match(renderParts(fixtures.done).actions, /data-action="quit">Quit</)
})

test('Done warns about skipped channels only when there are some', () => {
  const warned = renderParts(fixtures['done-weak']).view
  assert.match(warned, /is-warning[\s\S]*<span>SBS has a weak signal, so its 4 channels were skipped\./)
  assert.doesNotMatch(renderParts(fixtures.done).view, /weak signal/)
})

test('a repair without internet warns that the packages were not updated', () => {
  assert.match(renderParts(fixtures['done-repair-offline']).view,
    /is-warning[\s\S]*<span>The recorder packages on the box were not updated/)
  assert.doesNotMatch(renderParts(fixtures['done-repair']).view, /not updated/)
})

test('Confirm itself does not show the ownership check', () => {
  const {view, actions, overlay} = renderParts(fixtures.confirm)
  assert.match(actions, /data-action="install">Install</)
  assert.doesNotMatch(view + overlay, /Is this box yours to change\?|toggle-ownership/)
})

test('the ownership check holds Install back until the box is ticked', () => {
  const before = renderParts(fixtures.ownership).overlay
  assert.match(before, /data-action="confirm-install" disabled>Install</)
  assert.match(before, /role="checkbox" aria-checked="false"\s+data-action="toggle-ownership"/)
  assert.match(before, /data-action="cancel-install">Cancel</)
  const after = renderParts(fixtures['ownership-ticked']).overlay
  assert.match(after, /data-action="confirm-install">Install</)
  assert.match(after, /role="checkbox" aria-checked="true"\s+data-action="toggle-ownership"/)
})

test('the ownership check has the three lines, the tick label and the link', () => {
  const overlay = renderParts(fixtures.ownership).overlay.replace(/\s+/g, ' ')
  assert.match(overlay, /Is this box yours to change\?/)
  assert.match(overlay, /The box is yours: you bought it, or your internet provider let you keep it\. Boxes on hire, or with instalments still owing, belong to the provider until paid off\./)
  assert.match(overlay, /Your Fetch account is closed, not just paused or suspended\. While an account is open, Fetch’s terms limit changes to the box software\./)
  assert.match(overlay, /This box is mine to change, and my Fetch account is closed\./)
  assert.match(overlay, /data-action="open-ownership">Is my box mine to change\?/)
})

test('the way back to Fetch quotes the real labels of Start and Uninstall', () => {
  const overlay = renderParts(fixtures.ownership).overlay.replace(/\s+/g, ' ')
  const quoted = [...overlay.matchAll(/<strong>([^<]+)<\/strong>/g)].map(([, text]) => text)
  const [, startLabel] = renderParts(fixtures.start).view
    .match(/data-action="manage">[\s\S]*?<span class="row-title">([^<]+)</)
  const uninstallLabel = renderParts(fixtures.installed).view.match(
    /<span class="row-title is-danger">([^<]+)</)[1]
  assert.deepEqual(quoted, [startLabel, uninstallLabel])
  assert.match(overlay, /open this installer, click <strong>Freetvbox is already on my box<\/strong>, then <strong>Uninstall<\/strong>\./)
})

test('Update and Repair buttons are never held back by the ownership box', () => {
  for (const name of ['installed', 'installed-same']) {
    assert.doesNotMatch(renderParts(fixtures[name]).actions, /disabled/)
  }
  const installed = renderParts(fixtures.installed)
  assert.doesNotMatch(installed.view + installed.overlay, /Is this box yours to change\?/)
})

test('a box with a problem drive is not ready, and only Search again goes on', () => {
  const {view, actions} = renderParts(fixtures['drive-not-empty'])
  assert.match(view, /is-problem">Can’t use this hard drive</)
  assert.doesNotMatch(view, /Ready to install/)
  assert.match(actions, /data-action="continue" disabled/)
  assert.doesNotMatch(actions, /data-action="search" disabled/)
})

test('no field or drawing shows a made-up address that looks real', () => {
  const placeholder = (name) => renderParts(fixtures[name]).view.match(/placeholder="([^"]+)"/)[1]
  assert.equal(placeholder('find-nothing'), '10.x.x.x')
  assert.equal(placeholder('find-none'), '192.168.x.x')
  const [drawing] = renderParts(fixtures['reach-nearby']).view.match(/<svg viewBox="0 0 200[^]*<\/svg>/)
  assert.match(drawing, /IP 10\.x\.x\.x</)
  assert.doesNotMatch(appSource, /10\.204/)
})

test('Find the box has one main button: Connect beside the field, or Continue below a list', () => {
  const buttons = (name) => {
    const {view, actions} = renderParts(fixtures[name])
    return [/class="btn primary">Connect</.test(view), /data-action="continue"/.test(actions)]
  }
  for (const name of ['reach-nearby', 'find-nothing', 'no-box', 'reach-no-reply', 'reach-another']) {
    assert.deepEqual(buttons(name), [true, false], name)
  }
  for (const name of ['find-the-box', 'find-freetvbox', 'drive-not-empty']) {
    assert.deepEqual(buttons(name), [false, true], name)
  }
  assert.deepEqual(buttons('drive-reading'), [false, false])
})

test('settings come from one source, and the Fetch ticks are out of reach until Fetch is chosen', () => {
  const chosen = (name) => [...renderParts(fixtures[name]).view
    .matchAll(/role="radio" aria-checked="true"\s+tabindex="0" data-action="choose-source" data-choice="([a-z-]+)"/g)]
    .map(([, id]) => id)
  assert.deepEqual(['confirm', 'confirm-fetch', 'confirm-file', 'confirm-fresh'].map(chosen),
    [['last-install'], ['fetch'], ['file'], ['fresh']])
  assert.match(renderParts(fixtures['confirm']).view, /class="fold source-extra" inert/)
  assert.doesNotMatch(renderParts(fixtures['confirm-fetch']).view, / inert/)
})

test('only sources that exist are listed, and a first install has no choice of source', () => {
  const sources = (name) => [...renderParts(fixtures[name]).view
    .matchAll(/data-action="choose-source" data-choice="([a-z-]+)"/g)].map(([, id]) => id)
  assert.deepEqual(sources('confirm'), ['last-install', 'file', 'fresh', 'fetch'])
  const both = renderParts(fixtures['confirm-earlier-install']).view
  assert.match(both, /aria-checked="false"[^>]*data-choice="last-install"/)
  assert.match(both, /aria-checked="true"[^>]*data-choice="earlier-202611020915"/)
  assert.deepEqual(both.match(/as they were on [^<]*/g).length, 2)
  assert.deepEqual(sources('confirm-first-file'), ['file', 'fresh', 'fetch'])
  assert.deepEqual(sources('drive-ready-file'), ['file', 'fresh'])
  assert.deepEqual([sources('confirm-first'), sources('drive-ready')], [[], []])
})

test('Install waits for the backup file', () => {
  assert.match(renderParts(fixtures['confirm-no-file']).actions, /data-action="install" disabled/)
  assert.doesNotMatch(renderParts(fixtures['confirm-file']).actions, /disabled/)
})

test('a reinstall from Fetch without its parental lock says to set the lock again', () => {
  const view = (answers) => renderParts({...fixtures['confirm-fetch'], answers}).view
  assert.match(view({'import-parental': false}), /set it again on the TV/)
  assert.doesNotMatch(view({}), /set it again on the TV/)
})

test('the end page says what is back, what to set again and what is still on the drive', () => {
  const words = (name) => renderParts(fixtures[name]).view.replace(/<[^>]+>/g, ' ').replace(/\s+/g, ' ')
  assert.match(words('done-reinstall'), /Back on the TV 34 TV channels, 12 Freetvbox recordings and 32 Fetch recordings\. Settings, 16 favourite channels and 9 series recordings\./)
  assert.match(words('done-reinstall'), /Still on the hard drive Your Fetch settings\./)
  assert.match(words('done-reinstall-missing'), /These didn’t come back The series recording “Harbour Street”/)
  assert.match(words('done-reinstall-missing'), /Still on the hard drive 12 Freetvbox recordings\./)
  assert.doesNotMatch(words('done'), /Back on the TV|set them up again|Still on/)
})

const controlsOf = (name) => Object.fromEntries([...fullHtml(renderParts(fixtures[name]))
  .matchAll(/<(button|input)\b([^>]*)>\s*([^<]*)/g)].map(([, tag, attributes, text]) =>
  [tag === 'input' ? 'address' : /data-action="([^"]+)"/.exec(attributes)?.[1] ??
    text.trim(), !/\sdisabled/.test(attributes)]))

test('while the app connects, only Cancel works', () => {
  assert.deepEqual(controlsOf('reach-connecting'), {address: false, 'Connecting…': false,
    'cancel-connect': true, 'find-hidden': false, 'back-to-ready': false})
  assert.deepEqual(controlsOf('hidden-looking'), {address: false, Connect: false,
    'cancel-connect': true, 'find-hidden': false, 'back-to-ready': false})
  assert.equal(controlsOf('reach-cancelling')['cancel-connect'], false)
  assert.match(renderParts(fixtures['reach-connecting']).view, /value="10\.204\.236\.90"\s+aria-label="IP address from the TV" disabled/)
})

test('while the app checks a box, the list and the field are off, and Back leaves', () => {
  assert.deepEqual(controlsOf('find-checking'), {'choose-box': false, 'show-address': false,
    'back-to-ready': true, search: false, continue: false})
  assert.deepEqual(controlsOf('installed-reading'), {'choose-option': false, back: false,
    'choose-bring-in': false})
})

test('a failed connection keeps the address, with the message in the same panel', () => {
  for (const name of ['no-box', 'reach-no-reply', 'reach-refused', 'reach-cancelled', 'reach-stopped']) {
    const {view} = renderParts(fixtures[name])
    const [, panel] = view.split('data-form="connect"')
    assert.match(panel, /value="[\d.]+"\s+aria-describedby="address-notice">/, name)
    assert.match(panel, /id="address-notice"><div class="notice/, name)
  }
})
