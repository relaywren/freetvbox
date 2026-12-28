import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {execFile} from 'node:child_process'
import {makeBox, finalTree, envOf, at, read, write, writeTool, hasCommand, INSTALLED,
  BOOT_SCRIPT} from './uninstall-fixtures.js'

const CUT = 99
const LEVELS = ['a', 'b', 'c']
const EVERY = Number(process.env.CUT_EVERY || 1)
const LOSSES = ['keep', 'lose']
const PARALLEL = Math.max(2, os.cpus().length - 2)
const skip = hasCommand('cut-power') ? false : 'needs cut-power from tools/box-shell'

test('a power cut at every file change of an uninstall ends at the same place', {skip}, async () => {
  for (const level of LEVELS) {
    const reference = await uninstalledTree(level)
    for (const loss of LOSSES) {
      const steps = await cutEveryStep(async (step) => {
        const box = await boxWithRequest(level)
        const cut = await bootBox(box, {step, loss})
        if (cut.code !== CUT) return false
        await finishUninstall(box, level)
        assert.deepEqual(finalTree(box), reference, `level ${level}, ${loss}, ${cut.stderr}`)
        discard(box)
        return true
      })
      assert.ok(steps > 100 / EVERY, `level ${level} had only ${steps} steps`)
      console.log(`uninstall ${level}, ${loss}: ${steps} steps cut`)
    }
  }
})

test('a power cut at every file change of a request leaves Freetvbox or a whole request', {skip}, async () => {
  for (const level of LEVELS) {
    const reference = await uninstalledTree(level)
    for (const loss of LOSSES) {
      const steps = await cutEveryStep(async (step) => {
        const box = bootableBox()
        const cut = await uninstallScript(box, ['request', level], {step, loss})
        if (cut.code !== CUT) return false
        const what = `level ${level}, ${loss}, ${cut.stderr}`
        await bootBox(box)
        if (hasStarted(box)) {
          assert.equal(read(box, 'tmp/sda1/freetvbox/alpine/recordings/Mine.ts'), 'freetvbox video', what)
          const again = await uninstallScript(box, ['request', level])
          assert.equal(again.code, 0, `${what}: ${again.stdout}`)
        }
        await finishUninstall(box, level)
        assert.deepEqual(finalTree(box), reference, what)
        discard(box)
        return true
      })
      assert.ok(steps > 10 / EVERY, `level ${level} had only ${steps} steps`)
      console.log(`request ${level}, ${loss}: ${steps} steps cut`)
    }
  }
})

const cutEveryStep = async (cutAt) => {
  let next = 1
  let done = 0
  let ended = false
  const problems = []
  await Promise.all(Array.from({length: PARALLEL}, async () => {
    while (!ended) {
      const step = next
      next += EVERY
      const wasCut = await cutAt(step).catch((error) => problems.push(error))
      if (wasCut) done++
      else ended = true
    }
  }))
  if (problems.length) {
    problems.slice(0, 5).forEach(({message}) => console.log(message.slice(0, 1500)))
    assert.fail(`${problems.length} of ${done} cuts ended in the wrong place`)
  }
  return done
}

const uninstalledTree = async (level) => {
  const box = await boxWithRequest(level)
  await finishUninstall(box, level)
  const tree = finalTree(box)
  assert.ok(!Object.keys(tree).some((name) => name.startsWith('tmp/sda1/freetvbox/')))
  discard(box)
  return tree
}

const boxWithRequest = async (level) => {
  const box = bootableBox()
  const {code, stdout} = await uninstallScript(box, ['request', level])
  assert.equal(code, 0, stdout)
  return box
}

const bootableBox = () => {
  const box = makeBox()
  const script = fs.readFileSync(BOOT_SCRIPT, 'utf8')
    .replaceAll('/root/freetvbox', at(box, 'root/freetvbox'))
    .replaceAll('/tmp/sda1', at(box, 'tmp/sda1'))
    .replaceAll('/dev/sda1', `${box.tools}/disk`)
    .replaceAll('-b $data_disk', '-e $data_disk')
    .replaceAll('/proc/modules', `${box.tools}/modules`)
  for (const name of ['boot.sh', 'boot.sh.good']) write(box.root, `root/freetvbox/${name}`, script)
  write(box.root, 'tools/modules', 'wakeup_drv\n')
  write(box.root, 'tools/disk', '')
  write(box.root, 'tmp/sda1/freetvbox/start-freetvboxd.sh', `#!/bin/sh\n: > ${box.tools}/started\n`)
  for (const name of ['hostname', 'ip', 'telnetd', 'udhcpc', 'mount', 'killall', 'sleep', 'setsid']) {
    writeTool(box.tools, name, 'exit 0')
  }
  return box
}

const finishUninstall = async (box, level) => {
  for (let start = 0; start < 6; start++) {
    const env = envOf(box.p1)
    if (env.MEMCONFIG === INSTALLED) {
      const {stdout} = await bootBox(box)
      assert.ok(!hasStarted(box), `Freetvbox started in place of the uninstall: ${stdout}`)
      continue
    }
    if (env.RUNLEVEL !== '4' || level === 'c') return
    const {code, stdout} = await uninstallScript(box, ['run', '--finish'])
    assert.equal(code, 0, stdout)
  }
  assert.fail('the uninstall did not finish in 6 starts')
}

const bootBox = (box, cut) => {
  fs.rmSync(path.join(box.tools, 'started'), {force: true})
  return powered(box, [at(box, 'root/freetvbox/boot.sh')], cut)
}

const uninstallScript = (box, args, cut) =>
  powered(box, [at(box, 'root/freetvbox/uninstall.sh'), ...args], cut)

const powered = (box, command, {step = 0, loss = 'keep'} = {}) => new Promise((resolve) => {
  const env = {...box.environment, CUT_FOLDERS: `${at(box, 'root')}:${at(box, 'tmp')}`}
  execFile('cut-power', [String(step), loss, 'sh', ...command], {encoding: 'utf8', env},
    (error, stdout, stderr) => resolve({code: error ? error.code : 0, stdout, stderr}))
})

const hasStarted = (box) => fs.existsSync(path.join(box.tools, 'started'))

const discard = (box) => fs.rmSync(box.root, {recursive: true, force: true})
