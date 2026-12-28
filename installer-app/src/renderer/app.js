import {renderParts, isQuietSearch, searchLine, DRIVE_STEPS, INSTALL_STEPS, INSTALLED_STEPS} from './views.js'
import {fixtures} from './fixtures.js'
import {DARK_TV, SEVERAL_BOXES, stayedAddress} from '../../../installer/src/reach-words.js'
import {answersFor, firstSource, firstTicks, hasSourceToOffer, sourceNote, sourceRows}
  from '../../../installer/src/source-choice.js'
import {nameButton} from '../advice.js'
import {spokenNote} from './settings-source.js'
import {createNameQueue, isSlow, liveWords, planOf, progressAt, quietWords, timeWords}
  from './run-progress.js'
import {createHoldMusic, HOLD_MUSIC_SRC, loadHoldMusicMuted, saveHoldMusicMuted}
  from './hold-music.js'

const bridge = globalThis.freetvbox
const state = {screen: 'start', flow: 'install', visit: 0, steps: INSTALL_STEPS, step: 1, musicOn: false}

const musicStorage = {
  getItem: (key) => localStorage.getItem(key),
  setItem: (key, value) => localStorage.setItem(key, value)
}

const holdMusic = createHoldMusic({
  makeAudio: () => new Audio(HOLD_MUSIC_SRC),
  onAudibleChange: (musicAudible) => update({musicAudible})
})

const musicWanted = () => state.screen === 'progress' && state.action === 'install' &&
  !state.musicMuted && state.phases?.some(({title, status}) =>
    title === 'Find TV channels' && status === 'running')

const syncMusic = () => {
  const wanted = Boolean(musicWanted())
  if (wanted === state.musicOn) return
  state.musicOn = wanted
  if (wanted) holdMusic.start()
  else holdMusic.stop()
}

const toggleMusic = () => {
  const musicMuted = Boolean(state.musicAudible)
  saveHoldMusicMuted(musicStorage, musicMuted)
  if (!musicMuted) state.musicOn = false
  update({musicMuted})
}

const render = () => {
  const mark = focusMark()
  const caret = caretPlace()
  const hadOverlay = Boolean(document.querySelector('#overlay').firstElementChild)
  const foldBefore = foldShape()
  const parts = renderParts(state)
  if (parts.overlay && !hadOverlay) state.focusBefore = mark
  document.querySelector('#steps').innerHTML = parts.steps
  document.querySelector('#view').innerHTML = parts.view
  document.querySelector('#actions').innerHTML = parts.actions
  document.querySelector('#overlay').innerHTML = parts.overlay
  for (const id of ['top', 'view', 'actions', 'bottom']) {
    document.getElementById(id).inert = Boolean(parts.overlay)
  }
  document.querySelector('#about-line').textContent = parts.about
  document.body.classList.toggle('is-start', state.screen === 'start')
  moveFold(foldBefore)
  tick()
  if (parts.overlay) return focusOverlay(hadOverlay ? mark : null)
  focusAgain(hadOverlay ? state.focusBefore : mark)
  if (!hadOverlay) putCaret(caret)
}

const FOCUS_KEYS = ['id', 'data-choice', 'data-host', 'data-option', 'data-answer', 'data-action']

const focusMark = () => {
  const element = document.activeElement
  if (!element?.closest('#view, #actions, #overlay')) return null
  const key = FOCUS_KEYS.find((name) => element.getAttribute(name))
  return key ? `[${key}="${CSS.escape(element.getAttribute(key))}"]` : null
}

const focusAgain = (mark) => {
  const element = mark && document.querySelector(mark)
  if (!element || element.closest('[inert]')) return
  element.focus({preventScroll: true})
}

const caretPlace = () => {
  const {selectionStart, selectionEnd} = document.activeElement ?? {}
  return Number.isInteger(selectionStart) ? [selectionStart, selectionEnd] : null
}

const putCaret = (place) => {
  if (place && Number.isInteger(document.activeElement?.selectionStart)) {
    document.activeElement.setSelectionRange(...place)
  }
}

const focusChoice = (key) => focusAgain(`#view [data-choice="${key}"]`)

const focusOverlay = (mark) => {
  const overlay = document.querySelector('#overlay')
  const element = (mark && overlay.querySelector(mark)) ??
    overlay.querySelector('input, [role="checkbox"], [aria-checked="true"], .btn.primary')
  element?.focus()
}

const closeOverlay = () => {
  if (state.ownershipOpen || state.prompt) bridge.note({action: 'escape'})
  if (state.ownershipOpen) return update({ownershipOpen: false})
  if (!state.prompt || state.prompt.kind === 'choose') return
  answerPrompt(state.prompt.kind === 'confirm' ? false : null)
}

const FOLD_MS = 180
const FOLD_EASE = 'cubic-bezier(0.4, 0, 0.2, 1)'

const foldShape = () => {
  const fold = document.querySelector('.fold')
  return fold && {height: fold.getBoundingClientRect().height, opacity: getComputedStyle(fold).opacity}
}

const moveFold = (before) => {
  const fold = document.querySelector('.fold')
  const isStill = matchMedia('(prefers-reduced-motion: reduce)').matches
  if (!before || !fold || isStill) return
  const height = fold.inert ? 0 : fold.scrollHeight
  if (Math.abs(before.height - height) < 1) return
  const shown = {visibility: 'visible', overflow: 'clip', overflowClipMargin: '0px'}
  fold.animate([
    {...shown, height: `${before.height}px`, opacity: before.opacity},
    {...shown, height: `${height}px`, opacity: fold.inert ? 0 : 1}
  ], {duration: FOLD_MS, easing: FOLD_EASE})
}

const saySource = () => {
  const {screen, sources, source} = state
  if (!['confirm', 'bring-in'].includes(screen)) return say(busyText())
  const now = `${source} ${sources.file?.name ?? ''}`
  const before = state.spokenSource
  state.spokenSource = now
  if (before && before !== now) say(spokenNote(state))
}

const busyText = () => {
  const {screen, checking, searching, boxes = [], running, phases = []} = state
  if (screen === 'progress' && running) {
    return phases.find(({status}) => status === 'running')?.title ?? ''
  }
  const isBusy = screen === 'find-the-box' && (checking || searching) && !isQuietSearch(state)
  return isBusy ? searchLine({...state, count: boxes.length}) : ''
}

const say = (text) => {
  const spoken = document.querySelector('#spoken')
  if (spoken.textContent !== text) spoken.textContent = text
}

const SETTLE_MS = 500

const placeOf = ({screen, prompt, ownershipOpen}) =>
  [screen, prompt?.id ?? '', Boolean(ownershipOpen)].join('|')

const settle = () => {
  const place = placeOf(state)
  if (place === state.place) return
  state.place = place
  clearTimeout(state.settling)
  document.body.classList.add('is-settling')
  state.settling = setTimeout(() => {
    state.settling = null
    document.body.classList.remove('is-settling')
  }, SETTLE_MS)
}

const update = (changes) => {
  Object.assign(state, changes)
  render()
  saySource()
  settle()
  syncMusic()
}

const go = (screen, changes = {}) => {
  if (screen === 'start') nextVisit()
  if (state.prompt) dismiss(state.prompt)
  if (screen !== state.screen) bridge.note({screen})
  update({prompt: null, ownershipOpen: false, stopping: false, goingBack: false, ...changes, screen})
  document.querySelector('#view').scrollTop = 0
  flashScrollBar()
}

const FLASH_MS = 1800

const endFlash = () => document.querySelector('#scroll-hint').getAnimations()
  .forEach((flash) => flash.cancel())

const flashScrollBar = () => {
  const view = document.querySelector('#view')
  const bar = document.querySelector('#scroll-hint')
  endFlash()
  const isTall = view.scrollHeight > view.clientHeight + 1
  const hasOwnBar = view.offsetWidth > view.clientWidth
  if (!isTall || hasOwnBar) return
  const {top, height} = view.getBoundingClientRect()
  Object.assign(bar.style, {top: `${top}px`,
    height: `${Math.round(height * view.clientHeight / view.scrollHeight)}px`})
  bar.animate([{opacity: 1}, {opacity: 1, offset: 0.8}, {opacity: 0}], FLASH_MS)
}

const dismiss = ({id}) => bridge.answerPrompt({id, answer: null})

const isAwaited = () => state.running || state.askingVisit === state.visit

const askingVisit = () => {
  state.askingVisit = nextVisit()
  return state.askingVisit
}

const search = async () => {
  const visit = nextVisit()
  update({searching: true, notice: null, addressNotice: null, hiddenNotice: null, isAddressOpen: false, isNearby: false,
    cleaned: false})
  const {boxes} = await bridge.findBoxes()
  if (visit !== state.visit) return
  const known = state.boxes ?? []
  const merged = mergeBoxes(boxes, stillListed(known))
  if (state.flow === 'manage') return showOwnBoxes({merged, known, visit})
  const {isNearby} = merged.length ? {} : await bridge.hasNearbyBox()
  if (visit !== state.visit) return
  const isTyping = Boolean(state.address)
  update({searching: false, boxes: merged, isNearby: Boolean(isNearby), isAddressOpen: isTyping,
    chosen: chosenOf({boxes: merged, known})})
  if (!merged.length) return document.querySelector('#address')?.focus()
  if (!isTyping && isOnlyChoice(merged)) return continueWithBox()
}

const stillListed = (known) => known.filter(({kind, isTyped}) => kind !== 'service-mode' || isTyped)
  .map((box) => ({...box, isTyped: false}))

const chosenOf = ({boxes, known}) => {
  const isIn = (list, host) => list.some((box) => box.host === host)
  const added = boxes.find(({host}) => !isIn(known, host))
  if (added) return added.host
  return isIn(boxes, state.chosen) ? state.chosen : boxes[0]?.host ?? null
}

const isOnlyChoice = ([only, ...others]) => !others.length && only.kind === 'service-mode' &&
  !only.problem && only.host !== state.box?.host

const nextVisit = () => {
  state.visit += 1
  return state.visit
}

const hasFreetvbox = ({kind}) => ['installed', 'unfinished', 'locked'].includes(kind)

const showOwnBoxes = async ({merged, known, visit}) => {
  const own = merged.filter(hasFreetvbox)
  const boxes = own.length ? own : merged
  update({searching: false, boxes, chosen: chosenOf({boxes, known}),
    notice: own.length ? null : NO_FREETVBOX_NOTICE})
  if (own.length === 1) return continueWithBox()
  if (own.length) return
  const {cleaned} = await bridge.cleanUpReturned({macs: merged.map(({mac}) => mac).filter(Boolean)})
  if (cleaned && visit === state.visit) update({cleaned: true})
}

const NO_FREETVBOX_NOTICE = {kind: 'plain', title: 'No box with Freetvbox on this network.',
  text: 'Check that the box is on. If the TV is black, wait 2 minutes, then click Search again. ' +
    'If the TV shows “Uninstall stopped”, plug a network cable ' +
    'into the box, then click Search again. If the TV shows the Fetch software, Freetvbox is ' +
    'already gone.'}

const noticeOf = ({kind, words, hasLog}) => ({kind, title: words.message, text: words.advice, hasLog})

const sameMac = (left, right) => Boolean(left && right) &&
  left.toLowerCase() === right.toLowerCase()

const mergeBoxes = (found, known) => [...found,
  ...known.filter((box) => !found.some(({host, mac}) => host === box.host || sameMac(mac, box.mac)))]

const connect = async (address) => {
  if (state.checking) return
  const visit = askingVisit()
  update({address, searching: false, checking: true, reaching: 'connecting', connecting: null,
    notice: null, hiddenNotice: null})
  const reply = await reachOrConnect(address)
  const isCancelled = state.reaching === 'cancelling'
  Object.assign(state, {connecting: null, reaching: null,
    leftoverAddress: (await bridge.leftoverAddress()).address})
  if (visit !== state.visit) return
  if (isCancelled && reply.box) return failConnect(CANCELLED_NOTICE)
  if (reply.error === 'invalid-address') {
    return failConnect({kind: 'error',
      title: address ? `\`${address.replaceAll('`', '')}\` is not an IP address.`
        : 'Type the IP address of the box first.',
      text: `Type the four numbers from the TV, with dots. They look like \`${exampleAddress()}\`.`})
  }
  if (reply.error === 'already-reaching') return failConnect(BUSY_NOTICE)
  if (reply.error === 'not-reached') {
    const isPlain = ['cancelled', 'stopped'].includes(reply.reason)
    return failConnect(noticeOf({kind: isPlain ? 'plain' : 'error',
      words: {message: reply.failure.message, advice: reply.failure.advice}, hasLog: reply.hasLog}))
  }
  if (reply.error) {
    return failConnect(isCancelled ? CANCELLED_NOTICE : {kind: 'error', hasLog: reply.hasLog,
      title: `No reply from \`${address}\`.`, text: 'Check the address on the TV and that the ' +
        'box has its network cable in. Then click Connect again.'})
  }
  update({checking: false, address: '', addressNotice: null, isAddressOpen: false,
    boxes: mergeBoxes([{...reply.box, isTyped: true}], state.boxes ?? []), chosen: reply.box.host})
  const notice = reply.isLeftover
    ? noticeOf({kind: 'warning', words: stayedAddress(state.platform)}) : null
  const isWrongPath = state.flow === 'manage' && reply.box.kind === 'service-mode'
  return isWrongPath ? update({notice}) : continueWithBox({notice})
}

const findHidden = async () => {
  if (state.checking) return
  const visit = askingVisit()
  update({searching: false, checking: true, reaching: 'connecting', isFinding: true,
    connecting: null, notice: null, addressNotice: null, hiddenNotice: null})
  const reply = await bridge.findHiddenBoxes()
  const isCancelled = state.reaching === 'cancelling'
  Object.assign(state, {connecting: null, reaching: null, isFinding: false,
    leftoverAddress: (await bridge.leftoverAddress()).address})
  if (visit !== state.visit) return
  const hiddenNotice = hiddenNoticeOf({reply, isCancelled})
  if (hiddenNotice) return update({checking: false, hiddenNotice})
  const boxes = mergeBoxes(reply.boxes, state.boxes ?? [])
  update({checking: false, address: '', isAddressOpen: false, boxes, chosen: reply.boxes[0].host})
  const notice = reply.isLeftover
    ? noticeOf({kind: 'warning', words: stayedAddress(state.platform)}) : null
  return reply.boxes.length > 1 ? update({notice: 
    notice ?? noticeOf({kind: 'plain', words: SEVERAL_BOXES})})
    : continueWithBox({notice})
}

const hiddenNoticeOf = ({reply, isCancelled}) => {
  if (reply.error === 'already-reaching') return forFinding(BUSY_NOTICE)
  if (reply.error) {
    return noticeOf({kind: ['cancelled', 'stopped'].includes(reply.reason) ? 'plain' : 'error',
      words: reply.failure, hasLog: reply.hasLog})
  }
  return isCancelled ? forFinding(CANCELLED_NOTICE) : null
}

const forFinding = (notice) => ({...notice,
  text: notice.text.replace('Connect', DARK_TV.button)})

const failConnect = (addressNotice) => {
  update({checking: false, addressNotice})
  document.querySelector('#address')?.select()
}

const cancelConnect = () => {
  update({reaching: 'cancelling', prompt: null})
  return bridge.cancelReach()
}

const CANCELLED_NOTICE = {kind: 'plain', title: 'You cancelled the connection.',
  text: 'Click Connect to try again.'}

const BUSY_NOTICE = {kind: 'plain', title: 'The installer is still connecting to the box.',
  text: 'Wait a minute, then click Connect again.'}

const exampleAddress = () => state.flow === 'manage' ? '192.168.x.x' : '10.x.x.x'

const reachOrConnect = async (address) => {
  const reply = await bridge.connectToBox({address})
  const isWaiting = reply.error === 'no-answer' || reply.box?.kind === 'service-mode'
  if (!isWaiting || !address.startsWith('10.') || state.reaching === 'cancelling') return reply
  return bridge.reachBox({address, isReachable: Boolean(reply.box)})
}

const chosenBox = () => state.boxes?.find((box) => box.host === state.chosen)

const continueWithBox = async ({notice = null} = {}) => {
  const box = chosenBox()
  if (!box || box.problem) return
  if (box.unfinished) return showUnfinishedInstall({box, notice})
  if (box.kind === 'installed') return openBox(box)
  if (box.kind === 'unfinished') return continueUninstall(box)
  if (box.kind === 'locked') return update({notice: null})
  return checkForInstall({box, notice})
}

const showUnfinishedInstall = ({box, notice}) => {
  const isInstall = box.unfinished.action === 'install'
  go('unfinished-install', {checking: false, box, notice, step: isInstall ? 3 : 2,
    steps: isInstall ? INSTALL_STEPS : INSTALLED_STEPS})
}

const checkForInstall = async ({box: chosen, steps = INSTALL_STEPS, notice = null,
  isOwnChoice = false}) => {
  let box = chosen
  const visit = askingVisit()
  update({checking: true, connecting: null, notice: null})
  const reply = await bridge.checkBox({host: box.host})
  if (visit !== state.visit) return
  if (reply.error) {
    const {boxProblem = null} = reply.error
    return go('find-the-box', {checking: false, connecting: null, steps: INSTALL_STEPS, step: 2,
      boxes: state.boxes.map((known) => (known.host === box.host ? {...known, problem: boxProblem} : known)),
      notice: {kind: 'error', title: reply.error.message, hasGuide: reply.error.hasGuide,
        text: nameButton({text: reply.error.advice,
          buttons: boxProblem ? ['Search again'] : ['Continue', 'Search again']})}})
  }
  if (reply.drive) {
    return go('empty-drive', {checking: false, connecting: null, driveTicked: false, box,
      steps: DRIVE_STEPS, step: DRIVE_STEPS.indexOf('Set up the drive') + 1, drive: reply.drive})
  }
  const {facts, sources, unfinished} = reply
  box = {...box, mac: facts.mac, unfinished}
  update({boxes: state.boxes.map((known) => (known.host === box.host ? box : known))})
  if (unfinished && !isOwnChoice) return showUnfinishedInstall({box, notice})
  go('confirm', {checking: false, connecting: null, steps,
    step: steps.indexOf('Confirm') + 1, box, notice, facts, sources, spokenSource: null,
    ...choicesOn({place: 'confirm', mac: facts.mac, sources, ticks: {}})})
}

const choicesOn = ({place, mac, sources, ticks}) => {
  const choicesFor = `${place} ${mac}`.toLowerCase()
  const isSame = state.choicesFor === choicesFor
  const isPicked = isSame && state.source !== state.offeredSource &&
    sourceRows(sources).some(({id}) => id === state.source)
  const offeredSource = firstSource(sources)
  return {choicesFor, offeredSource, source: isPicked ? state.source : offeredSource,
    answers: isSame ? state.answers : ticks}
}

const openBox = async (box) => {
  const visit = nextVisit()
  update({checking: true, connecting: null, notice: null})
  const {facts} = await bridge.readFacts({host: box.host, mac: box.mac})
  if (visit !== state.visit) return
  go('installed', {checking: false, steps: INSTALLED_STEPS, step: 2, box, chosen: 'keep',
    boxFacts: facts ?? UNKNOWN_FACTS})
}

const UNKNOWN_FACTS = {signedIn: false, sources: null, recordings: null, canFinish: false}

const continueUninstall = (box) => {
  if (box.uninstall === 'waiting') return update({notice: WAITING_NOTICE})
  update({box, steps: INSTALLED_STEPS})
  if (box.uninstall === 'running') return startRun({action: 'follow', level: box.level})
  return go('unfinished', {step: 2, notice: null})
}

const WAITING_NOTICE = {kind: 'plain', title: 'An uninstall is waiting for the box to restart.',
  text: 'Switch the box off and on at the wall. The uninstall then runs.'}

const chooseBringIn = async () => {
  if (state.boxFacts.sources) return showBringIn(state.boxFacts)
  const visit = askingVisit()
  update({checking: true, notice: null})
  const {facts, error, cancelled} = await bridge.readFacts({host: state.box.host,
    mac: state.box.mac, mayAsk: true})
  if (visit !== state.visit) return
  if (cancelled) return update({checking: false, prompt: null})
  if (error || !facts.sources) {
    return update({checking: false, prompt: null, notice: {kind: 'error',
      title: error?.message ?? 'The recordings and settings on the hard drive couldn’t be read.',
      text: nameButton({text: error?.advice, buttons: ['Next']}) ||
        'Wait a minute, then try again.'}})
  }
  update({checking: false, prompt: null, boxFacts: facts})
  if (hasSourceToOffer(facts.sources)) return showBringIn(facts)
  update({chosen: 'keep', notice: NOTHING_LEFT_NOTICE})
}

const NOTHING_LEFT_NOTICE = {kind: 'plain', title: 'There’s nothing left to bring in.'}

const showBringIn = ({sources}) => go('bring-in', {sources, notice: null, checking: false,
  spokenSource: null,
  ...choicesOn({place: 'bring-in', mac: state.box.mac, sources, ticks: firstTicks(sources)})})

const deleteKept = async () => {
  const visit = askingVisit()
  const {host, mac} = state.box
  update({checking: true, notice: null})
  const reply = await bridge.deleteKept({host, mac})
  const {facts} = reply.deleted ? await bridge.readFacts({host, mac}) : {}
  if (visit !== state.visit) return
  if (reply.error) {
    return update({checking: false, notice: {kind: 'error', title: reply.error.message,
      text: nameButton({text: reply.error.advice, buttons: ['Delete them']})}})
  }
  if (!reply.deleted) return update({checking: false})
  update({boxFacts: facts ?? UNKNOWN_FACTS})
  if (facts?.sources && hasSourceToOffer(facts.sources)) return showBringIn(facts)
  go('installed', {step: 2, chosen: 'keep', checking: false,
    notice: facts?.sources ? NOTHING_LEFT_NOTICE : null})
}

const chooseFile = async () => {
  const {file, error} = await bridge.chooseBackup()
  if (error) {
    return update({notice: {kind: 'error', title: error.message, text: error.advice}})
  }
  if (!file) return
  update({notice: null, source: 'file', sources: {...state.sources, file}})
  focusChoice('file')
  showResult()
}

const chooseSource = (source) => {
  if (source === 'file' && !state.sources.file) return chooseFile()
  update({source})
  showResult()
}

const SOURCE_KEYS = {ArrowDown: 1, ArrowRight: 1, ArrowUp: -1, ArrowLeft: -1}

const moveSource = (event) => {
  const step = SOURCE_KEYS[event.key]
  const radio = event.target.closest?.('.source-list [role="radio"]')
  if (!step || !radio || state.settling || state.checking || state.goingBack) return
  event.preventDefault()
  const ids = [...document.querySelectorAll('.source-list [role="radio"]')]
    .map(({dataset}) => dataset.choice)
  const source = ids.at((ids.indexOf(radio.dataset.choice) + step) % ids.length)
  update({source})
  focusChoice(source)
  showResult()
}

const showResult = async (ticked = null) => {
  const {sources, source} = state
  const moves = document.querySelector('.fold')?.getAnimations() ?? []
  await Promise.allSettled(moves.map(({finished}) => finished))
  if (sources !== state.sources || source !== state.source) return
  const view = document.querySelector('#view')
  const chosen = view.querySelector(ticked ? `[data-choice="${ticked}"]`
    : '.source-list [aria-checked="true"]')
  const last = view.querySelector('.source-note') ?? view.querySelector('.source-list')
  if (!chosen || !last) return
  const {top, bottom} = view.getBoundingClientRect()
  const below = last.getBoundingClientRect().bottom + SHOWN_GAP - bottom
  const above = chosen.getBoundingClientRect().top - SHOWN_GAP - top
  const isStill = matchMedia('(prefers-reduced-motion: reduce)').matches
  const distance = Math.min(Math.max(below, Math.min(above, 0)), above)
  if (distance) view.scrollBy({top: distance, behavior: isStill ? 'auto' : 'smooth'})
}

const SHOWN_GAP = 12

const toggleChoice = (key) => {
  const on = state.answers?.[key] !== false
  const before = noteText()
  update({answers: {...state.answers, [key]: !on}})
  if (noteText() !== before) showResult(key)
}

const noteText = () => sourceNote({...state, ticks: state.answers}).lines.join(' ')

const startRun = async ({action, keep, answers, level, isCarryingOn = false}) => {
  const box = state.box
  const installFlow = action === 'install'
  const stepOf = (name) => state.steps.indexOf(name) + 1
  const runStep = action === 'drive' ? stepOf('Set up the drive') : installFlow ? stepOf('Install') : 3
  state.lastRun = {action, keep, answers, level, isCarryingOn}
  resetLive()
  go('progress', {step: runStep, failed: false, running: true, action, phases: [], notice: null, trial: null,
    showSteps: false, isSlow: false})
  const mac = action === 'drive' ? state.drive.mac : box.mac ?? state.facts?.mac ?? null
  const reply = await bridge.startRun({host: box.host, mac,
    action, keep, answers, level, isCarryingOn})
  if (reply.cancelled && isCarryingOn && state.box.unfinished) {
    update({running: false})
    return showUnfinishedInstall({box: state.box, notice: null})
  }
  if (reply.cancelled) return go(CANCELLED_SCREENS[action] ?? 'installed', {running: false,
    step: installFlow ? stepOf('Confirm') : 2})
  if (reply.error) {
    if (reply.retry) state.lastRun = {action: reply.retry, level: level ?? (keep ? 'a' : 'b')}
    return update({running: false, failed: true, phases: withFailure(reply.error),
      trial: reply.trial ?? null})
  }
  if (action === 'drive') {
    update({running: false})
    return checkForInstall({box: state.box, steps: DRIVE_STEPS, notice: DRIVE_READY_NOTICE,
      isOwnChoice: true})
  }
  const doneStep = installFlow ? stepOf('Done') : 4
  if (reply.result.outcome) return showOutcome(reply.result)
  if (action === 'bring-in') {
    return go('bring-in-done', {running: false, step: doneStep, result: reply.result})
  }
  go('done', {running: false, step: doneStep, result: reply.result})
}

const DRIVE_READY_NOTICE = {kind: 'good', title: 'The hard drive is ready.',
  text: 'A test file was written to it and read back.'}

const CANCELLED_SCREENS = {install: 'confirm', finish: 'unfinished', 'bring-in': 'bring-in'}

const showOutcome = (result) => {
  const {outcome, level, reason, isWaitStopped = false} = result
  const box = {...state.box, level: level ?? state.box.level}
  if (outcome === 'silent') {
    return go('no-reply', {box, running: false, checking: false, step: 3, isWaitStopped})
  }
  if (outcome === 'stopped') {
    return go('unfinished', {box, running: false, checking: false, step: 2,
      notice: reason ? {kind: 'error', title: 'The box stopped the uninstall.', text: reason} : null})
  }
  go('uninstalled', {box, running: false, checking: false, step: 5, result})
}

const checkAgain = async () => {
  const {box} = state
  update({checking: true, stopping: false})
  const reply = await bridge.startRun({host: box.host, mac: box.mac ?? null, action: 'follow',
    level: box.level ?? null, checkAgain: true})
  if (!reply.error) return showOutcome(reply.result)
  state.lastRun = {action: 'uninstall', keep: box.level !== 'b'}
  go('progress', {checking: false, running: false, failed: true, action: 'uninstall', step: 3,
    phases: [{title: 'Uninstall Freetvbox', status: 'failed', error: reply.error.message,
      advice: reply.error.advice}]})
}

const withFailure = (error) => {
  const phases = state.phases.length ? state.phases : [{title: 'Check the box', status: 'waiting'}]
  if (phases.some(({status}) => status === 'failed')) return phases
  const index = Math.max(phases.findIndex(({status}) => status === 'running'), 0)
  return phases.map((phase, at) => at === index
    ? {...phase, status: 'failed', error: error.message, advice: error.advice} : phase)
}

const onRunEvent = (event) => {
  if (event.type === 'start') {
    return update({phases: event.phases.map((title) => ({title, status: 'waiting'})),
      box: {...state.box, host: event.host}})
  }
  if (event.type === 'progress') return noteProgress(event)
  if (event.type === 'phase') {
    if (event.status === 'running') startPhase()
    return update({phases: phaseUpdate(event), isSlow: false})
  }
  if (event.type === 'detail') {
    Object.assign(live, {event: null, newsAt: performance.now()})
    return update({phases: state.phases.map((phase, index) =>
      index === event.index ? {...phase, detail: event.text} : phase)})
  }
  if (event.type === 'going-back') return update({goingBack: true})
  if (event.type === 'connecting') return update({connecting: event.text})
  if (event.type === 'prompt' && !isAwaited()) return dismiss(event)
  if (event.type === 'prompt') update({prompt: event})
}

const TICK_MS = 200
const live = {}

const resetLive = () => {
  const now = performance.now()
  Object.assign(live, {event: null, index: 0, phaseAt: now, newsAt: now, overall: 0,
    names: createNameQueue()})
}

const startPhase = () => {
  const now = performance.now()
  Object.assign(live, {event: null, phaseAt: now, newsAt: now, names: createNameQueue()})
}

const noteProgress = ({type, ...event}) => {
  Object.assign(live, {event, newsAt: performance.now()})
  live.names.add(event.channels)
}

const tick = () => {
  if (state.screen !== 'progress' || !state.running) return
  const index = state.phases.findIndex(({status}) => status === 'running')
  if (index < 0) return
  const plan = planOf(state.action)
  const now = performance.now()
  const secondsInPhase = (now - live.phaseAt) / 1000
  const {event} = live
  if (plan) {
    const {overall, secondsLeft} = progressAt({plan, index, event, secondsInPhase, before: live.overall})
    live.overall = overall
    if (plan === planOf('install')) setLive('time', timeWords(secondsLeft))
  }
  setBar(plan ? live.overall : index / state.phases.length)
  const words = liveWords({event, channel: event?.kind === 'channels' ? live.names.next() : null})
  if (words) {
    setLive('main', words.main)
    setLive('side', words.side)
  }
  setLive('quiet', quietWords({quietSeconds: (now - live.newsAt) / 1000, secondsInPhase}))
  if (!state.isSlow && isSlow({plan, index, secondsInPhase})) update({isSlow: true})
}

const setLive = (name, text) => {
  const node = document.querySelector(`[data-live="${name}"]`)
  if (node && node.textContent !== text) node.textContent = text
}

const setBar = (share) => {
  const bar = document.querySelector('[data-live="bar"]')
  const place = `scaleX(${share.toFixed(3)})`
  if (bar && bar.style.transform !== place) bar.style.transform = place
}

const phaseUpdate = ({index, status, message, advice}) => state.phases.map((phase, at) =>
  at === index ? {...phase, status, detail: status === 'running' ? phase.detail : null,
    ...(status === 'failed' ? {error: message, advice} : {})}
  : phase)

const answerPrompt = async (answer) => {
  const {id} = state.prompt
  update({prompt: null})
  await bridge.answerPrompt({id, answer})
}

const promptAnswer = (form) => {
  const {kind, cautious} = state.prompt
  if (kind === 'confirm') return !cautious
  if (kind === 'choose') {
    const picked = form.querySelector('[aria-checked="true"]')?.dataset.option ?? 'option-0'
    return Number(picked.replace('option-', ''))
  }
  return form.elements.answer.value
}

const ACTIONS = {
  begin: () => go('before-you-start', {...FRESH, flow: 'install', steps: INSTALL_STEPS, step: 1}),
  manage: () => {
    go('find-the-box', {...FRESH, flow: 'manage', steps: INSTALLED_STEPS, step: 1})
    search()
  },
  'toggle-music': () => toggleMusic(),
  'toggle-steps': () => update({showSteps: !state.showSteps}),
  'begin-again': () => go('before-you-start', {step: 1}),
  'show-service-mode': () => state.ownershipTicked && go('service-mode', {step: 1}),
  'choose-remote': (button) => {
    update({remote: button.dataset.option})
    document.querySelector(`[data-option="${button.dataset.option}"]`)?.focus()
  },
  find: () => {
    go('find-the-box', {step: 2, steps: INSTALL_STEPS})
    search()
  },
  search: () => search(),
  'cancel-connect': () => cancelConnect(),
  'find-hidden': () => findHidden(),
  'show-address': () => {
    update({isAddressOpen: true})
    document.querySelector('#address')?.focus()
  },
  'choose-box': (button) => update({chosen: button.dataset.host, isAddressOpen: false,
    addressNotice: null}),
  'back-to-ready': () => {
    nextVisit()
    go('service-mode', {step: 1, searching: false, checking: false, notice: null})
  },
  continue: () => continueWithBox(),
  back: () => goBack(),
  install: () => state.ownershipTicked ? install() : update({ownershipOpen: true}),
  'confirm-install': () => state.ownershipTicked && install(),
  'cancel-install': () => update({ownershipOpen: false}),
  'toggle-ownership': () => update({ownershipTicked: !state.ownershipTicked}),
  'toggle-drive': () => update({driveTicked: !state.driveTicked}),
  'set-up-drive': () => state.driveTicked && startRun({action: 'drive'}),
  'open-drive-guide': () => bridge.openLink({name: 'drive'}),
  'open-ownership': () => bridge.openLink({name: 'ownership'}),
  'toggle-choice': (button) => toggleChoice(button.dataset.choice),
  'choose-file': () => chooseFile(),
  'choose-source': (button) => chooseSource(button.dataset.choice),
  'choose-option': (button) => chooseOption(button.dataset.option),
  update: () => startRun({action: state.box.action === 'repair' ? 'repair' : 'update'}),
  'choose-bring-in': () => chooseBringIn(),
  'delete-kept': () => deleteKept(),
  'bring-in': () => startRun({action: 'bring-in',
    answers: answersFor({...state, ticks: state.answers})}),
  'choose-uninstall': () => go('uninstall-confirm', {keep: true, notice: null}),
  uninstall: () => startRun({action: 'uninstall', keep: state.keep}),
  'finish-uninstall': () => startRun({action: 'finish', level: state.box.level}),
  'check-again': () => checkAgain(),
  'stop-waiting': () => {
    update({stopping: true})
    return bridge.stopWaiting()
  },
  'try-again': () => startRun({...state.lastRun, isCarryingOn: true}),
  'carry-on': () => carryOn(),
  'go-back-to-fetch': () => goBackToFetch(),
  'other-way': () => state.box.kind === 'installed' ? openBox(state.box)
    : checkForInstall({box: state.box, isOwnChoice: true}),
  'find-again': () => {
    const isInstall = state.action === 'install'
    go('find-the-box', {boxes: [], chosen: null, box: null, notice: null, failed: false,
      flow: isInstall ? 'install' : 'manage', steps: isInstall ? INSTALL_STEPS : INSTALLED_STEPS,
      step: isInstall ? 2 : 1})
    search()
  },
  'copy-details': async (button) => {
    await bridge.copyDetails({hasResult: ['done', 'bring-in-done'].includes(state.screen)})
    button.textContent = 'Copied'
  },
  'post-on-github': () => bridge.postOnGithub(),
  'open-newest': () => bridge.openLink({name: 'newest'}),
  help: () => bridge.openLink({name: 'help'}),
  command: () => bridge.openLink({name: 'command'}),
  'start-over': () => go('start', {...FRESH, flow: 'install', steps: INSTALL_STEPS, step: 1}),
  quit: () => bridge.quit()
}

const install = () => startRun({action: 'install',
  answers: answersFor({...state, ticks: state.answers})})

const carryOn = async () => {
  const visit = askingVisit()
  update({checking: true, connecting: null, notice: null})
  const {error, facts, sources} = await bridge.checkBox({host: state.box.host})
  if (visit !== state.visit) return
  if (error) {
    return update({checking: false, notice: {kind: 'error', title: error.message,
      text: nameButton({text: error.advice, buttons: [`Finish the ${state.box.unfinished.action}`]})}})
  }
  if (sources?.isUnread && state.box.unfinished.action === 'install') {
    return update({checking: false, notice: UNREAD_NOTICE})
  }
  update({checking: false, facts})
  startRun({...state.box.unfinished, isCarryingOn: true})
}

const UNREAD_NOTICE = {kind: 'error',
  title: 'The recordings and settings on the hard drive couldn’t be read.',
  text: 'Wait a minute, then click Finish the install again.'}

const goBackToFetch = async () => {
  const visit = askingVisit()
  const {box, facts} = state
  const {cancelled, error} = await bridge.goBackToFetch({host: box.host, mac: facts.mac})
  if (visit !== state.visit || cancelled) return
  if (!error) return go('back-to-fetch', {notice: null})
  update({goingBack: false, notice: {kind: 'error', title: error.message,
    text: nameButton({text: error.advice, buttons: ['Cancel and go back to Fetch']})}})
}

const FRESH = {ownershipTicked: false, boxes: [], chosen: null, box: null, boxFacts: null, facts: null, notice: null,
  address: '', failed: false, searching: false, checking: false, cleaned: false,
  reaching: null, isFinding: false, addressNotice: null, hiddenNotice: null, isAddressOpen: false,
  isNearby: false}

const goBack = () => {
  nextVisit()
  if (state.screen === 'uninstall-confirm') return go('installed', {step: 2, chosen: 'uninstall'})
  if (state.screen === 'bring-in') return go('installed', {step: 2, chosen: 'bring-in'})
  if (state.flow === 'manage' && state.boxes.length < 2) return ACTIONS['start-over']()
  const steps = state.flow === 'manage' ? INSTALLED_STEPS : INSTALL_STEPS
  go('find-the-box', {step: steps.indexOf('Find the box') + 1, steps, notice: null,
    chosen: state.box?.host ?? state.chosen})
}

const chooseOption = (option) => {
  if (state.prompt) {
    const list = document.querySelectorAll('#overlay [data-option]')
    list.forEach((item) =>
      item.setAttribute('aria-checked', String(item.dataset.option === option)))
    return
  }
  if (option === 'keep-recordings' || option === 'delete-recordings') {
    return update({keep: option === 'keep-recordings'})
  }
  update({chosen: option})
}

const listen = () => {
  document.addEventListener('click', (event) => {
    const button = event.target.closest('[data-action], [data-answer]')
    if (!button || button.disabled || state.settling) return
    if (event.detail > 1 && !button.matches('.choice, .music-toggle')) return
    noteButton(button)
    if (button.dataset.answer === 'cancel') return answerPrompt(null)
    if (button.dataset.answer) return answerPrompt(button.dataset.answer === 'yes')
    ACTIONS[button.dataset.action]?.(button)
  })
  document.addEventListener('keydown', moveSource)
  document.querySelector('#view').addEventListener('scroll', ({target}) => {
    if (target.scrollTop) endFlash()
  })
  document.addEventListener('keydown', (event) => {
    if (event.key === 'Escape' && !state.settling) closeOverlay()
  })
  document.addEventListener('input', ({target}) => {
    if (target.id === 'address') state.address = target.value
  })
  document.addEventListener('submit', (event) => {
    event.preventDefault()
    if (state.settling) return
    const form = event.target
    bridge.note({action: form.dataset.form === 'connect' ? 'connect' : 'answer'})
    if (form.dataset.form === 'connect') return connect(form.elements.address.value.trim())
    if (form.dataset.form === 'prompt') answerPrompt(promptAnswer(form))
  })
  bridge.onRunEvent(onRunEvent)
}

const noteButton = ({dataset: {action, answer, choice, option}}) =>
  bridge.note({action: action ?? `answer-${answer}`, choice: choice ?? option})

const startApp = async () => {
  const info = await bridge.appInfo()
  Object.assign(state, {version: info.version, platform: info.platform, folder: info.folder,
    musicMuted: loadHoldMusicMuted(musicStorage)})
  listen()
  render()
  reportFirstPaint()
  setInterval(tick, TICK_MS)
  const {address} = await bridge.leftoverAddress()
  if (address) update({leftoverAddress: address})
}

const reportFirstPaint = () => {
  const observer = new PerformanceObserver((list) => {
    if (!list.getEntriesByName('first-contentful-paint').length) return
    observer.disconnect()
    bridge.windowDrawn()
  })
  observer.observe({type: 'paint', buffered: true})
}

const showFixture = () => {
  const name = new URLSearchParams(location.search).get('screen') ?? 'start'
  Object.assign(state, fixtures[name])
  resetLive()
  if (state.live) Object.assign(live, state.live, {phaseAt: performance.now() -
    1000 * (state.live.secondsInPhase ?? 0), newsAt: performance.now() - 1000 * (state.live.quietSeconds ?? 0)})
  live.names.add(state.live?.event?.channels)
  render()
}

if (bridge) startApp()
else showFixture()
