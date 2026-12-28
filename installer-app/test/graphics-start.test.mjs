import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {createLaunchGuard} from '../src/launch-guard.js'
import {createStartWatch, isOneColour, relaunchArgs, relaunchedRung} from '../src/start-watch.js'

const MAX_RUNG = 2

const freshFolder = (t) => {
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'freetvbox-start-'))
  t.after(() => fs.rmSync(folder, {recursive: true, force: true}))
  return folder
}

const openApp = ({folder, argv = ['installer'], isRunning = false, electronVersion = '1.0.0'}) => {
  const seen = {gaveUp: 0, relaunch: null, log: []}
  const guard = createLaunchGuard({folder, maxRung: MAX_RUNG, electronVersion})
  const start = guard.begin({pid: 1, relaunchedRung: relaunchedRung({argv, maxRung: MAX_RUNG})})
  const watch = createStartWatch({guard, rung: start.rung, log: (line) => seen.log.push(line),
    isRunning: () => isRunning,
    relaunch: (rung) => { seen.relaunch = [argv[0], ...relaunchArgs({argv, rung})] },
    giveUp: () => { seen.gaveUp += 1 }})
  return {...start, watch, seen}
}

const failUntilItStops = ({folder, reason}) => {
  const rungs = []
  let argv = ['installer']
  while (argv && rungs.length < 10) {
    const {rung, watch, seen} = openApp({folder, argv})
    rungs.push(rung)
    watch.fail(reason)
    watch.fail('The GPU process stopped')
    argv = seen.relaunch
    if (!argv) assert.equal(seen.gaveUp, 1)
  }
  return rungs
}

test('a blank window goes through each graphics step once, then the app gives up', (t) => {
  assert.deepEqual(failUntilItStops({folder: freshFolder(t), reason: 'Blank'}), [0, 1, 2])
})

test('the steps end also when the app can’t save a file', (t) => {
  const file = path.join(freshFolder(t), 'not-a-folder')
  fs.writeFileSync(file, '')
  assert.deepEqual(failUntilItStops({folder: file, reason: 'Blank'}), [0, 1, 2])
})

test('a blank window is not kept as a good start, and the step that draws is', (t) => {
  const folder = freshFolder(t)
  openApp({folder}).watch.fail('Blank')
  openApp({folder, argv: ['installer', '--graphics-rung=1']}).watch.succeed()
  assert.equal(openApp({folder}).rung, 1)
})

test('a start that closed at once moves the next start one step, and past the last step it runs out', (t) => {
  const folder = freshFolder(t)
  const starts = [1, 2, 3, 4, 5].map(() => openApp({folder}))
  assert.deepEqual(starts.map(({rung, hasRunOut}) => [rung, hasRunOut]),
    [[0, false], [1, false], [2, false], [2, true], [0, false]])
})

test('a quit before the window has drawn is not a failed start', (t) => {
  const folder = freshFolder(t)
  openApp({folder}).watch.quit()
  assert.equal(openApp({folder}).rung, 0)
})

test('a new Electron version starts with normal graphics again', (t) => {
  const folder = freshFolder(t)
  openApp({folder, argv: ['installer', '--graphics-rung=2']}).watch.succeed()
  assert.equal(openApp({folder}).rung, 2)
  assert.equal(openApp({folder, electronVersion: '2.0.0'}).rung, 0)
})

test('a run on a box is never cut off by a relaunch', (t) => {
  const {watch, seen} = openApp({folder: freshFolder(t), isRunning: true})
  watch.fail('The GPU process stopped')
  assert.deepEqual([seen.relaunch, seen.gaveUp], [null, 0])
  assert.match(seen.log.at(-1), /A run is active, so the app stays open\./)
})

test('a fault after a good start changes no step, and a late window at the last step is good', (t) => {
  const folder = freshFolder(t)
  const good = openApp({folder})
  good.watch.succeed()
  good.watch.fail('The GPU process stopped')
  assert.deepEqual([good.seen.relaunch, good.seen.gaveUp], [null, 0])
  const late = openApp({folder, argv: ['installer', '--graphics-rung=2']})
  late.watch.fail('Blank')
  late.watch.succeed()
  assert.equal(late.watch.isGood(), true)
  assert.equal(openApp({folder}).rung, 2)
})

test('the relaunch keeps the other arguments and only one step argument', () => {
  assert.deepEqual(relaunchArgs({argv: ['installer', '.', '--graphics-rung=1'], rung: 2}),
    ['.', '--graphics-rung=2'])
  assert.equal(relaunchedRung({argv: ['installer', '--graphics-rung=9'], maxRung: 2}), 2)
  assert.equal(relaunchedRung({argv: ['installer', '--graphics-rung=x'], maxRung: 2}), null)
})

test('a picture of one colour is blank', () => {
  const picture = Buffer.alloc(400, Buffer.from([23, 17, 11, 255]))
  assert.equal(isOneColour(picture), true)
  picture[201] = 200
  assert.equal(isOneColour(picture), false)
  assert.equal(isOneColour(Buffer.alloc(0)), false)
})
