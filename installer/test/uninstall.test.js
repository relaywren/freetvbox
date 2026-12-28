import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {spawnSync} from 'node:child_process'
import {REPO, SCRIPT, BOOT_SCRIPT, STOCK, INSTALLED, STOPPED, CANCELLED, IMPORTED_NAME, makeBox,
  requestOk, boot, resumeUntilDone, assertBootable, assertUninstalled, finishedTree, finalTree,
  stockHashes, treeHashes, dvrEntry, corruptHeader, sliceHash, envOf, screen, planPath, at, read, TVHEADEND,
  write} from './uninstall-fixtures.js'

test('the dry run lists every move and env change and changes nothing', () => {
  const box = makeBox()
  const before = treeHashes(box.root)
  const result = box.sh(['plan', 'b'])
  assert.equal(result.status, 0, result.stderr)
  assert.deepEqual(treeHashes(box.root), before)
  assert.match(result.stdout, /would move .*Imported\/Show's Night - S01E01 - 2026-02-19\.ts\n\s+to .*PVR\/record54\.mpg/)
  assert.match(result.stdout, /would move .*fetch-originals\/record54\.mda\n\s+to .*PVR\/record54\.mda/)
  assert.match(result.stdout, /would set MEMCONFIG to "vmalloc=380m bmem=768m@1279m bmem=970m@2099m"/)
  assert.match(result.stdout, /would set RUNLEVEL to "1"/)
  assert.match(result.stdout, /would write .*p3 blocks 256 to 1875/)
  assert.match(result.stdout, /fetch_recordings=1/)
  assert.match(result.stdout, /freetvbox_recordings=1/)
})

test('level b puts Fetch recordings back, deletes only allow-listed paths and starts Fetch', () => {
  const box = makeBox()
  const stockBefore = stockHashes(box)
  requestOk(box, 'b')
  assert.equal(boot(box).status, 0)
  assertUninstalled(box, {runlevel: '1'})
  assert.deepEqual(stockHashes(box), stockBefore)
  assert.equal(read(box, 'tmp/sda1/PVR/record54.mpg'), 'fetch video 54')
  assert.equal(read(box, 'tmp/sda1/PVR/record54.mda'), 'mda 54')
  assert.equal(read(box, 'tmp/sda1/PVR/record54.nav'), 'nav 54')
  assert.equal(read(box, 'tmp/sda1/PVR/fetch-originals/record99.mda'), 'orphan mda')
  assert.equal(fs.existsSync(at(box, 'tmp/sda1/freetvbox-kept')), false)
  assert.equal(read(box, 'tmp/sda1/phoenix-pvr/recordings/x.ts'), 'phoenix video')
  assert.equal(read(box, 'tmp/sda1/alpine-system/storage-id.txt'), 'phoenix system')
  assert.deepEqual(box.envWrites(), ['MEMCONFIG', 'RUNLEVEL'])
  assert.equal(box.reboots(), 1)
})

test('level b does the same on a hard drive with no partition table', () => {
  const boxWith = (device) => {
    const box = makeBox()
    fs.writeFileSync(box.mounts, fs.readFileSync(box.mounts, 'utf8').replace('/dev/sda1', device))
    requestOk(box, 'b')
    return box
  }
  for (const other of ['/dev/sdb', '/dev/sdb1', '/dev/sda2', '/dev/sd']) {
    assert.equal(boxWith(other).sh(['check']).status, CANCELLED, other)
  }
  const box = boxWith('/dev/sda')
  assert.equal(boot(box).status, 0)
  assertUninstalled(box, {runlevel: '1'})
  assert.deepEqual(finalTree(box), finishedTree('b'))
})

test('the start-up picture pixels come back from config1 and the header is never written', () => {
  const box = makeBox()
  const headerBefore = sliceHash(box.p3, 0, 256)
  requestOk(box, 'b')
  boot(box)
  assert.equal(sliceHash(box.p3, 256, 1620), sliceHash(box.p4, 256, 1620))
  assert.equal(sliceHash(box.p3, 0, 256), headerBefore)
})

test('a missing config1 or a damaged config1 header leaves the picture and still finishes', () => {
  for (const damage of ['missing', 'header']) {
    const box = makeBox()
    if (damage === 'missing') fs.rmSync(box.p4)
    else corruptHeader(box.p4)
    const pixels = sliceHash(box.p3, 256, 1620)
    requestOk(box, 'b')
    assert.equal(boot(box).status, 0)
    assert.equal(sliceHash(box.p3, 256, 1620), pixels)
    assertUninstalled(box, {runlevel: '1'})
  }
})

test('level c keeps Freetvbox recordings aside and leaves RUNLEVEL at 4', () => {
  const box = makeBox()
  requestOk(box, 'c')
  assert.equal(boot(box).status, 0)
  assertUninstalled(box, {runlevel: '4'})
  const [planId] = fs.readdirSync(at(box, 'tmp/sda1/freetvbox-kept'))
  assert.equal(read(box, `tmp/sda1/freetvbox-kept/${planId}/recordings/Mine.ts`), 'freetvbox video')
  assert.ok(fs.existsSync(at(box, `tmp/sda1/freetvbox-kept/${planId}/dvr/log/entry-1`)))
  assert.deepEqual(box.envWrites(), ['MEMCONFIG'])
})

test('an uninstall deletes the install hold flag and never keeps it', () => {
  const box = makeBox()
  write(box.root, 'tmp/sda1/freetvbox/installing', '1\n')
  requestOk(box, 'c')
  assert.equal(boot(box).status, 0)
  assertUninstalled(box, {runlevel: '4'})
  assert.equal(fs.existsSync(at(box, 'tmp/sda1/freetvbox/installing')), false)
  const kept = at(box, 'tmp/sda1/freetvbox-kept')
  const keptFiles = fs.readdirSync(kept, {recursive: true}).map(String)
  assert.ok(!keptFiles.some((name) => path.basename(name) === 'installing'))
  const settings = keptFiles.filter((name) => path.basename(name) === 'settings.txt')
    .map((name) => fs.readFileSync(path.join(kept, name), 'utf8')).join('')
  assert.doesNotMatch(settings, /installing/)
})

test('a stop after every step boundary resumes to the same end state', () => {
  for (const level of ['a', 'b', 'c']) {
    const reference = finishedTree(level)
    for (const step of ['check', 'fetch', 'keep', 'delete', 'trim', 'splash', 'boot-settings',
      'hook', 'restart']) {
      const box = makeBox()
      requestOk(box, level)
      const stopped = boot(box, {UNINSTALL_STOP_AFTER: step})
      if (stopped.status !== STOPPED) assert.equal(stopped.status, 0)
      assertBootable(box, level)
      resumeUntilDone(box, level)
      assert.deepEqual(finalTree(box), reference, `level ${level} stopped after ${step}`)
    }
  }
})

test('a resumed uninstall runs no finished step again', () => {
  const steps = ['check', 'fetch', 'keep', 'delete', 'trim', 'splash', 'boot-settings']
  for (const level of ['a', 'b', 'c']) {
    const box = makeBox()
    requestOk(box, level)
    for (const [index, step] of steps.entries()) {
      assert.equal(box.sh(['run'], {UNINSTALL_STOP_AFTER: step}).status, STOPPED)
      assert.deepEqual(read(box, 'root/freetvbox/uninstall/done').trim().split('\n'),
        steps.slice(0, index + 1), `level ${level} after ${step}`)
    }
  }
})

test('a stop before every single action resumes, and every stop leaves a bootable box', () => {
  for (const level of ['b', 'c']) {
    const reference = finishedTree(level)
    let stops = 0
    for (let action = 1; ; action++) {
      const box = makeBox()
      requestOk(box, level)
      const result = boot(box, {UNINSTALL_STOP_AT: String(action)})
      if (result.status === 0) break
      assert.equal(result.status, STOPPED, result.stdout + result.stderr)
      stops++
      assertBootable(box, level)
      resumeUntilDone(box, level)
      assert.deepEqual(finalTree(box), reference, `level ${level} stopped before action ${action}`)
    }
    assert.ok(stops >= 10, `level ${level} had only ${stops} actions`)
  }
})

test('a request refuses a second uninstall, an update trial, an unfinished install and a recording', () => {
  const box = makeBox()
  requestOk(box, 'b')
  assert.equal(box.sh(['request', 'b']).status, 4)
  for (const [file, code] of [['root/freetvbox/update/trial', 5], ['root/freetvbox/pending', 5]]) {
    const other = makeBox()
    fs.writeFileSync(at(other, file), '0.70.0\n')
    const result = other.sh(['request', 'b'])
    assert.equal(result.status, code)
    assert.equal(fs.existsSync(at(other, 'root/freetvbox/uninstall/requested')), false)
  }
  const recording = makeBox()
  fs.writeFileSync(recording.upcoming, '{"entries":[{"sched_status":"recording","start_real":1}]}')
  const refused = recording.sh(['request', 'b'])
  assert.equal(refused.status, 7)
  assert.match(refused.stdout, /A recording is in progress/)
  const soon = makeBox()
  const start = Math.floor(Date.now() / 1000) + 600
  fs.writeFileSync(soon.upcoming, `{"entries":[{"sched_status":"scheduled","start_real":${start}}]}`)
  assert.match(soon.sh(['request', 'b']).stdout, /starts within 30 minutes/)
})

test('the summary reports a blocker instead of counts', () => {
  const box = makeBox()
  fs.writeFileSync(at(box, 'root/freetvbox/update/trial'), '0.70.0\n')
  const result = box.sh(['summary', 'b'])
  assert.equal(result.status, 0)
  assert.match(result.stdout, /^blocked=An update is being checked/m)
  const clear = makeBox().sh(['summary', 'b'])
  assert.match(clear.stdout, /^fetch_recordings=1$/m)
  assert.match(clear.stdout, /^freetvbox_recordings=1$/m)
})

test('old boot files still get a summary, but a request refuses them', () => {
  const box = makeBox()
  fs.writeFileSync(at(box, 'root/freetvbox/boot.sh.good'), '#!/bin/sh\necho old\n')
  const summary = box.sh(['summary', 'b'])
  assert.match(summary.stdout, /^fetch_recordings=1$/m)
  assert.doesNotMatch(summary.stdout, /blocked=/)
  const result = box.sh(['request', 'b'])
  assert.equal(result.status, 6)
  assert.match(result.stdout, /needs a computer/)
})

test('a resume with the hard disk missing fails without marking any disk step done', () => {
  const box = makeBox()
  requestOk(box, 'b')
  boot(box, {UNINSTALL_STOP_AFTER: 'check'})
  const mounts = fs.readFileSync(box.mounts, 'utf8')
  fs.writeFileSync(box.mounts, '')
  fs.renameSync(at(box, 'tmp/sda1'), at(box, 'tmp/away'))
  fs.mkdirSync(at(box, 'tmp/sda1'))
  const result = box.sh(['run'])
  assert.equal(result.status, 1)
  assert.equal(read(box, 'root/freetvbox/uninstall/done'), 'check\n')
  assert.match(screen(box), /hard disk wasn't found/)
  assert.equal(envOf(box.p1).MEMCONFIG, INSTALLED)
  fs.rmdirSync(at(box, 'tmp/sda1'))
  fs.renameSync(at(box, 'tmp/away'), at(box, 'tmp/sda1'))
  fs.writeFileSync(box.mounts, mounts)
  resumeUntilDone(box, 'b')
  assert.deepEqual(finalTree(box), finishedTree('b'))
})

test('a recorder that does not answer blocks the request', () => {
  const box = makeBox()
  fs.writeFileSync(box.upcoming, '')
  fs.writeFileSync(path.join(box.root, 'tools', 'pidof'), '#!/bin/sh\nexit 0\n')
  const result = box.sh(['request', 'b'])
  assert.equal(result.status, 7)
  assert.match(result.stdout, /recorder didn't answer/)
})

test('the check cancels before any change for each unsafe box, and Freetvbox starts as normal', () => {
  const cases = {
    'a plan path outside the allow-list': (box) => fs.appendFileSync(planPath(box),
      `move\t${at(box, 'tmp/sda1/chrome_config/state')}\t${at(box, 'tmp/sda1/PVR/record1.mpg')}\t1\n`),
    'a plan that moves into a stock folder': (box) => fs.appendFileSync(planPath(box),
      `aside\t${at(box, 'tmp/sda1/freetvbox/alpine/recordings/Imported/x.ts')}\t` +
      `${at(box, 'tmp/sda1/chrome_config/x.ts')}\t1\n`),
    'a data folder that is a link': (box) => {
      fs.renameSync(at(box, 'tmp/sda1/freetvbox'), at(box, 'tmp/sda1/elsewhere'))
      fs.symlinkSync(at(box, 'tmp/sda1/elsewhere'), at(box, 'tmp/sda1/freetvbox'))
    },
    'a mount under the data folder': (box) => fs.appendFileSync(box.mounts,
      `proc ${at(box, 'tmp/sda1/freetvbox/alpine/proc')} proc rw 0 0\n`),
    'a missing saved MEMCONFIG': (box) => fs.rmSync(at(box, 'root/freetvbox/memconfig.original')),
    'a saved MEMCONFIG that does not match the box': (box) =>
      fs.writeFileSync(at(box, 'root/freetvbox/memconfig.original'), 'vmalloc=1m bmem=2m\n'),
    'a hard disk that is not mounted': (box) => fs.writeFileSync(box.mounts, ''),
    'a read-only hard disk': (box) => fs.chmodSync(at(box, 'tmp/sda1'), 0o555),
    'a Fetch file name already taken': (box) => fs.writeFileSync(at(box, 'tmp/sda1/PVR/record54.mpg'),
      'someone else'),
  }
  for (const [name, damage] of Object.entries(cases)) {
    const box = makeBox()
    requestOk(box, 'b')
    damage(box)
    const before = treeHashes(box.root, ['root/freetvbox/uninstall', 'ram-note'])
    const result = box.sh(['check'])
    fs.chmodSync(at(box, 'tmp/sda1'), 0o755)
    assert.equal(result.status, CANCELLED, `${name}: ${result.stdout}`)
    assert.deepEqual(treeHashes(box.root, ['root/freetvbox/uninstall', 'ram-note']), before, name)
    assert.equal(fs.existsSync(at(box, 'root/freetvbox/uninstall/requested')), false, name)
    assert.ok(read(box, 'root/freetvbox/uninstall/cancelled').length > 10, name)
    assert.ok(read(box, 'ram-note').length > 10, name)
    assert.equal(box.envWrites().length, 0, name)
  }
})

test('a name already taken in PVR at plan time sets the recording aside, never over the Fetch file', () => {
  const box = makeBox()
  fs.writeFileSync(at(box, 'tmp/sda1/PVR/record54.mpg'), 'fetch own file')
  requestOk(box, 'b')
  assert.equal(boot(box).status, 0)
  assert.equal(read(box, 'tmp/sda1/PVR/record54.mpg'), 'fetch own file')
  assert.equal(read(box, `tmp/sda1/PVR/fetch-originals/imported-${IMPORTED_NAME}`), 'fetch video 54')
})

test('a failing env write retries at each boot, then stops with a message for the installer', () => {
  const box = makeBox({envToolFails: true})
  requestOk(box, 'b')
  for (const attempt of [1, 2]) {
    const result = boot(box)
    assert.equal(result.status, 1, `attempt ${attempt}`)
    assert.match(screen(box), /^retrying\nUninstall paused\n.*tries again/s)
  }
  assert.equal(boot(box).status, 2)
  assert.match(screen(box), /^stopped\nUninstall stopped\n.*uninstall again from a computer/s)
  assertBootable(box, 'b')
  box.fixEnvTool()
  assert.equal(box.sh(['run', '--finish']).status, 0)
  assertUninstalled(box, {runlevel: '1'})
})

test('cancel works before the run starts and is refused after', () => {
  const box = makeBox()
  requestOk(box, 'b')
  assert.equal(box.sh(['cancel']).status, 0)
  assert.equal(fs.existsSync(at(box, 'root/freetvbox/uninstall')), false)
  requestOk(box, 'b')
  boot(box, {UNINSTALL_STOP_AFTER: 'fetch'})
  assert.equal(box.sh(['cancel']).status, 4)
})

test('boot.sh runs the uninstall before the update step and never starts Freetvbox after it', () => {
  const text = fs.readFileSync(BOOT_SCRIPT, 'utf8')
  const main = text.slice(text.indexOf('main() {'), text.indexOf('\n}\n', text.indexOf('main() {')))
  assert.ok(main.indexOf('uninstall_requested && uninstall_boot') < main.indexOf('update_step boot'))
  const body = text.slice(text.indexOf('uninstall_boot() {'))
  assert.match(body.slice(0, body.indexOf('\n}\n')), /sh \$home\/uninstall\.sh run\n  stop /)
})

test('installer helpers map options to levels and read the script output', async () => {
  const {levelOf, parseSummary, refusalIn} = await import('../src/uninstall.js')
  assert.equal(levelOf({}), null)
  assert.equal(levelOf({deleteRecordings: true}), 'b')
  assert.throws(() => levelOf({deleteRecordings: true, keepRecordings: true}), /can't go with/)
  assert.equal(levelOf({keepRecordings: true}), 'a')
  assert.equal(levelOf({keepRecordings: true, serviceMode: true}), 'c')
  assert.equal(levelOf({serviceMode: true}), 'c')
  assert.deepEqual(parseSummary('fetch_recordings=32\nset_aside=0\nnoise\n'),
    {fetch_recordings: 32, set_aside: 0})
  assert.equal(refusalIn('x\nREFUSED A recording is in progress.\n'), 'A recording is in progress.')
  assert.equal(refusalIn('blocked=The box clock isn\'t set yet.\n'), 'The box clock isn\'t set yet.')
  assert.equal(refusalIn('fetch_recordings=1\n'), null)
})

const HOOK_SOURCE = path.join(REPO, 'boot-hook/hook.c')
const KEPT_RECORDING = 'tmp/sda1/freetvbox-kept/20261201000000/recordings/Old.ts'

const bootUntilSettled = (box, limit = 4) => {
  const results = []
  for (let attempt = 0; attempt < limit; attempt++) {
    const result = boot(box)
    results.push(result.status)
    if (result.status !== 1) break
  }
  return results
}

const setPlanBytes = (box, pattern, bytes) => {
  const lines = fs.readFileSync(planPath(box), 'utf8').split('\n').map((line) => {
    const fields = line.split('\t')
    return fields[0] === 'move' && pattern.test(fields[2]) ? [...fields.slice(0, 3), bytes].join('\t') : line
  })
  fs.writeFileSync(planPath(box), lines.join('\n'))
}

test('review 1: a data folder missing at boot never deletes anything and stops for the installer', () => {
  const box = makeBox()
  requestOk(box, 'b')
  fs.renameSync(at(box, 'tmp/sda1/freetvbox'), at(box, 'tmp/sda1/elsewhere'))
  fs.rmSync(at(box, 'tmp/sda1/mighty'))
  const results = bootUntilSettled(box)
  assert.deepEqual(results.slice(-1), [2])
  assert.equal(envOf(box.p1).MEMCONFIG, INSTALLED)
  assert.equal(read(box, `tmp/sda1/elsewhere/alpine/recordings/Imported/${IMPORTED_NAME}`), 'fetch video 54')
  assert.match(screen(box), /^stopped\n.*\n.*missing/s)
})

test('review 1: an unreadable Imported folder fails the fetch step and deletes nothing', () => {
  const box = makeBox()
  requestOk(box, 'b')
  const imported = at(box, 'tmp/sda1/freetvbox/alpine/recordings/Imported')
  fs.chmodSync(imported, 0o000)
  const result = boot(box)
  fs.chmodSync(imported, 0o755)
  assert.equal(result.status, 1)
  assert.ok(fs.existsSync(at(box, 'tmp/sda1/freetvbox/start-freetvboxd.sh')))
  assert.equal(envOf(box.p1).MEMCONFIG, INSTALLED)
  resumeUntilDone(box, 'b')
  assert.equal(read(box, 'tmp/sda1/PVR/record54.mpg'), 'fetch video 54')
})

test('review 1 and 9: a moved recording of the wrong size keeps everything, then cancels after 3 tries', () => {
  const box = makeBox()
  requestOk(box, 'b')
  setPlanBytes(box, /record54\.mpg$/, '999')
  assert.deepEqual(bootUntilSettled(box), [1, 1, 3])
  assert.ok(fs.existsSync(at(box, 'tmp/sda1/freetvbox/start-freetvboxd.sh')))
  assert.equal(envOf(box.p1).MEMCONFIG, INSTALLED)
  assert.equal(fs.existsSync(at(box, 'root/freetvbox/uninstall/requested')), false)
  assert.match(read(box, 'root/freetvbox/uninstall/cancelled'), /wrong size/)
  assert.match(screen(box), /^cancelled\n/)
})

test('review 2: the hook step removes the request before it deletes the hook files', () => {
  const box = makeBox()
  requestOk(box, 'b')
  boot(box, {UNINSTALL_STOP_AFTER: 'trim'})
  fs.mkdirSync(at(box, 'root/mighty/locked2'), {recursive: true})
  fs.writeFileSync(at(box, 'root/mighty/locked2/file'), 'x')
  fs.chmodSync(at(box, 'root/mighty/locked2'), 0o555)
  const result = box.sh(['run'])
  fs.chmodSync(at(box, 'root/mighty/locked2'), 0o755)
  assert.equal(result.status, 1)
  assert.equal(envOf(box.p1).MEMCONFIG, STOCK)
  assert.equal(fs.existsSync(at(box, 'root/freetvbox/uninstall/requested')), false)
})

test('review 2: an install in progress skips the uninstall and the installer clears old requests', async () => {
  for (const stop of ['splash', 'boot-settings']) {
    const box = makeBox()
    requestOk(box, 'b')
    boot(box, {UNINSTALL_STOP_AFTER: stop})
    for (const copy of [box.p1, box.p2]) {
      fs.writeFileSync(copy, `MEMCONFIG=${INSTALLED}\nRUNLEVEL=4\nMIGHTYTEST=alpha\n`)
    }
    write(box.root, 'tmp/sda1/freetvbox/start-freetvboxd.sh', 'new install')
    write(box.root, 'root/freetvbox/pending', '')
    assert.equal(box.sh(['check']).status, CANCELLED)
    assert.equal(box.sh(['run']).status, CANCELLED)
    assert.equal(envOf(box.p1).MEMCONFIG, INSTALLED)
    assert.equal(read(box, 'tmp/sda1/freetvbox/start-freetvboxd.sh'), 'new install')
    const {clearUninstallCommand} = await import('../src/install.js')
    const cleared = spawnSync('sh', ['-c', clearUninstallCommand({installDir: at(box, 'root/freetvbox')})])
    assert.equal(cleared.status, 0)
    assert.equal(fs.existsSync(at(box, 'root/freetvbox/uninstall')), false)
  }
  const text = fs.readFileSync(BOOT_SCRIPT, 'utf8')
  const requested = text.slice(text.indexOf('uninstall_requested() {'))
  assert.match(requested.slice(0, requested.indexOf('\n}\n')), /\$home\/pending/)
})

test('review 3: a failing RUNLEVEL write after MEMCONFIG retries in place and never restarts', () => {
  const box = makeBox()
  requestOk(box, 'b')
  const tool = path.join(box.tools, 'env-tool')
  fs.writeFileSync(tool, fs.readFileSync(tool, 'utf8')
    .replace('#!/bin/sh\n', `#!/bin/sh\n[ "$1" = RUNLEVEL ] && { echo try >> '${box.root}/runlevel-tries'; exit 1; }\n`))
  const result = boot(box, {UNINSTALL_NO_RETRY: ''})
  assert.equal(result.status, 2)
  assert.equal(box.reboots(), 0)
  assert.equal(envOf(box.p1).MEMCONFIG, STOCK)
  assert.equal(read(box, 'runlevel-tries').trim().split('\n').length, 5)
  assert.match(screen(box), /^stopped\n.*uninstall again from a computer/s)
  assert.ok(fs.existsSync(at(box, 'root/freetvbox/uninstall.sh')))
})

test('review 4: recordings kept by an earlier uninstall are counted before level b deletes them', () => {
  const box = makeBox()
  write(box.root, KEPT_RECORDING, 'old kept')
  assert.match(box.sh(['summary', 'b']).stdout, /^kept_recordings=1$/m)
  assert.match(box.sh(['summary', 'c']).stdout, /^kept_recordings=0$/m)
  assert.match(box.sh(['plan', 'b']).stdout, /kept_recordings=1/)
  assert.match(requestOk(box, 'b').stdout, /^kept_recordings=1$/m)
})

test('review 5: an unstarted request expires after 10 minutes and a started one never does', () => {
  const box = makeBox()
  requestOk(box, 'b')
  assert.doesNotMatch(box.sh(['expire']).stdout, /EXPIRED/)
  const old = Math.floor(Date.now() / 1000) - 601
  fs.writeFileSync(at(box, 'root/freetvbox/uninstall/requested'), `b ${old}\n`)
  assert.match(box.sh(['expire']).stdout, /EXPIRED/)
  assert.equal(fs.existsSync(at(box, 'root/freetvbox/uninstall/requested')), false)
  assert.match(read(box, 'root/freetvbox/uninstall/cancelled'), /10 minutes/)
  const started = makeBox()
  requestOk(started, 'b')
  boot(started, {UNINSTALL_STOP_AFTER: 'fetch'})
  fs.writeFileSync(at(started, 'root/freetvbox/uninstall/requested'), `b ${old}\n`)
  assert.doesNotMatch(started.sh(['expire']).stdout, /EXPIRED/)
  assert.ok(fs.existsSync(at(started, 'root/freetvbox/uninstall/requested')))
})

test('review 5: --finish refuses a box whose uninstall has not started, and changes nothing', () => {
  const box = makeBox()
  requestOk(box, 'b')
  fs.appendFileSync(box.mounts, `proc ${at(box, 'tmp/sda1/freetvbox/alpine/proc')} proc rw 0 0\n`)
  const before = treeHashes(box.root, ['tools'])
  assert.equal(box.sh(['run', '--finish']).status, 4)
  assert.deepEqual(treeHashes(box.root, ['tools']), before)
  assert.equal(box.sh(['cancel']).status, 0)
})

test('review 6: a failures count that cannot be written stops at once, with no restart loop', () => {
  const box = makeBox({envToolFails: true})
  requestOk(box, 'b')
  fs.mkdirSync(at(box, 'root/freetvbox/uninstall/failures'))
  const result = boot(box, {UNINSTALL_NO_RETRY: ''})
  assert.equal(result.status, 2)
  assert.equal(box.reboots(), 0)
})

test('"Uninstall stopped" on the TV names the page with the one-line command', () => {
  const box = makeBox({envToolFails: true})
  requestOk(box, 'b')
  for (let attempt = 0; attempt < 3 && boot(box).status !== 2; attempt++);
  assert.match(screen(box), /^Uninstall stopped$/m)
  assert.match(screen(box), /uninstall again from a computer: furey\.github\.io\/freetvbox\/uninstall\.$/m)
  assert.doesNotMatch(screen(box), /--finish/)
})

test('review 7: a durable started marker stops a cancel even when the step list is lost', () => {
  const box = makeBox()
  requestOk(box, 'b')
  boot(box, {UNINSTALL_STOP_AFTER: 'delete'})
  fs.writeFileSync(at(box, 'root/freetvbox/uninstall/done'), '')
  fs.writeFileSync(box.mounts, '')
  assert.equal(box.sh(['check']).status, 1)
  assert.ok(fs.existsSync(at(box, 'root/freetvbox/uninstall/requested')))
  const missing = makeBox()
  requestOk(missing, 'b')
  fs.rmSync(at(missing, 'tmp/sda1/freetvbox/start-freetvboxd.sh'))
  fs.writeFileSync(at(missing, 'tmp/sda1/PVR/record54.mpg'), 'taken')
  assert.equal(missing.sh(['check']).status, 1)
  assert.ok(fs.existsSync(at(missing, 'root/freetvbox/uninstall/requested')))
})

test('review Q2: three failed deletes hand over to Fetch through the verified steps', () => {
  const box = makeBox()
  write(box.root, 'tmp/sda1/freetvbox/stuck/file', 'x')
  requestOk(box, 'b')
  fs.chmodSync(at(box, 'tmp/sda1/freetvbox/stuck'), 0o555)
  const results = bootUntilSettled(box)
  fs.chmodSync(at(box, 'tmp/sda1/freetvbox/stuck'), 0o755)
  assert.deepEqual(results, [1, 1, 0])
  assert.equal(envOf(box.p1).MEMCONFIG, STOCK)
  assert.equal(envOf(box.p2).RUNLEVEL, '1')
  assert.equal(read(box, 'tmp/sda1/PVR/record54.mpg'), 'fetch video 54')
  assert.equal(fs.existsSync(at(box, 'root/freetvbox')), false)
  assert.equal(box.reboots(), 1)
})

test('review Q2: a failing splash before the fetch is verified never hands over', () => {
  const box = makeBox()
  requestOk(box, 'b')
  boot(box, {UNINSTALL_STOP_AFTER: 'trim'})
  fs.rmSync(at(box, 'tmp/sda1/PVR/record54.mpg'))
  const tool = path.join(box.tools, 'md5sum')
  fs.writeFileSync(tool, '#!/bin/sh\necho "$RANDOM$$  -"\n', {mode: 0o755})
  const results = bootUntilSettled(box)
  assert.equal(results.at(-1), 2)
  assert.equal(envOf(box.p1).MEMCONFIG, INSTALLED)
})

test('review 10: a damaged saved MEMCONFIG stops the boot-settings step before any write', () => {
  const box = makeBox()
  requestOk(box, 'b')
  boot(box, {UNINSTALL_STOP_AFTER: 'splash'})
  fs.writeFileSync(at(box, 'root/freetvbox/memconfig.original'), "vmalloc=1m bmem=2m LD_PRELOAD=x\n")
  assert.equal(box.sh(['run']).status, 1)
  assert.equal(envOf(box.p1).MEMCONFIG, INSTALLED)
  assert.deepEqual(box.envWrites(), [])
})

const runHook = ({body, oldStyle = false}) => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'hook-'))
  const script = path.join(directory, 'boot.sh')
  const committed = path.join(directory, 'committed')
  const good = path.join(directory, 'good-ran')
  fs.writeFileSync(`${script}.good`, `echo good > '${good}'\n`)
  const marker = oldStyle ? '' : `commit() { : > '${committed}'; }\n`
  fs.writeFileSync(script, `${marker}${body.replaceAll('COMMIT', 'commit')}\n`)
  const launch = hookLaunchCommand().replaceAll('/root/freetvbox/boot.sh', script)
    .replaceAll('/tmp/.freetvbox-boot-committed', committed)
  spawnSync('sh', ['-c', launch])
  return fs.existsSync(good)
}

test('Q1: the hook falls back to boot.sh.good only before boot.sh commits to a start', () => {
  const cases = [
    ['exit 0', false], ['exit 3', false], ['exit 1', true], ['undefined_command_x; exit 127', true],
    ['if then fi (', true], ['COMMIT; exit 1', false], ['COMMIT; kill -9 $$', false],
    ['COMMIT; : "${missing_value?boom}"; exit 0', false], ['kill -9 $$', true],
  ]
  for (const [body, fallback] of cases) assert.equal(runHook({body}), fallback, body)
})

test('review 2.1: a new hook never runs boot.sh.good after an old boot.sh stops with exit 1', () => {
  assert.equal(runHook({body: 'exit 1', oldStyle: true}), false)
  assert.equal(runHook({body: 'kill -9 $$', oldStyle: true}), false)
})

test('review 2.1: boot.sh commits before every screen, the uninstall run and the start', () => {
  const text = fs.readFileSync(BOOT_SCRIPT, 'utf8')
  const body = (name) => {
    const start = text.indexOf(`${name}() {`)
    return text.slice(start, text.indexOf('\n}\n', start))
  }
  for (const name of ['show_disk_screen', 'start_freetvboxd']) {
    assert.match(body(name), new RegExp(`^${name}\\(\\) \\{\\n  commit_boot`), name)
  }
  assert.match(body('uninstall_boot'), /commit_boot\n  show_uninstall_screen\n  sh \$home\/uninstall\.sh run/)
  assert.match(text, /commit_boot\(\) \{ : > \/tmp\/\.freetvbox-boot-committed; \}/)
})

test('review 2.2: Tailscale sign-out comes only after the request succeeds', () => {
  const source = fs.readFileSync(path.join(REPO, 'freetvboxd/uninstall.c'), 'utf8')
  const body = source.slice(source.indexOf('static void *request(void *argument) {'))
  const request = body.indexOf('run_command(command, output')
  const refused = body.indexOf('if (status) {', request)
  const signOut = body.indexOf('sign_out_of_tailscale();')
  assert.ok(request > 0 && refused > request && signOut > refused)
})

test('review 2.4: a folder that fails a real read stops the fetch step', () => {
  const box = makeBox()
  requestOk(box, 'b')
  fs.writeFileSync(path.join(box.tools, 'ls'),
    '#!/bin/sh\nfor a; do case $a in *Imported*) exit 1 ;; esac; done\nexec /bin/ls "$@"\n', {mode: 0o755})
  assert.equal(boot(box).status, 1)
  assert.match(screen(box), /can't be read/)
  assert.ok(fs.existsSync(at(box, `tmp/sda1/freetvbox/alpine/recordings/Imported/${IMPORTED_NAME}`)))
})

test('review 2.5: a stock env copy does not stop a fetch failure from retrying', () => {
  const box = makeBox()
  requestOk(box, 'b')
  setPlanBytes(box, /record54\.mpg$/, '999')
  fs.writeFileSync(box.p1, `MEMCONFIG=${STOCK}\nRUNLEVEL=4\nMIGHTYTEST=alpha\n`)
  assert.equal(boot(box).status, 1)
  assert.match(screen(box), /^retrying\n/)
})

test('review 2.6: two DVR entries for one file with different records move it once', () => {
  const box = makeBox()
  write(box.root, 'tmp/sda1/freetvbox/alpine/var/lib/tvheadend/dvr/log/entry-0', dvrEntry({
    comment: 'fetch-import 1 record53',
    filename: `/recordings/Imported/${IMPORTED_NAME}`}))
  requestOk(box, 'b')
  const moves = fs.readFileSync(planPath(box), 'utf8').split('\n')
    .filter((line) => line.startsWith('move\t') && line.includes(IMPORTED_NAME))
  assert.equal(moves.length, 1)
  assert.equal(boot(box).status, 0)
  assertUninstalled(box, {runlevel: '1'})
})

const hookLaunchCommand = () => {
  const source = fs.readFileSync(HOOK_SOURCE, 'utf8')
  const names = {
    SCRIPT: /#define SCRIPT "([^"]+)"/.exec(source)[1],
    COMMITTED: /#define COMMITTED "([^"]+)"/.exec(source)[1],
  }
  const macro = source.slice(source.indexOf('#define LAUNCH'), source.indexOf('\n\n', source.indexOf('#define LAUNCH')))
  const pieces = macro.replace('#define LAUNCH', '').replace(/\\\n/g, ' ')
    .match(/"(?:[^"\\]|\\.)*"|SCRIPT|COMMITTED/g)
  return pieces.map((piece) => names[piece] ?? JSON.parse(piece)).join('')
}

test('every level deletes the TVHeadend passwords and paired computer keys', () => {
  for (const level of ['b', 'c']) {
    const box = makeBox()
    requestOk(box, level)
    assert.equal(boot(box).status, 0)
    for (const name of ['tvheadend-admin.password', 'tvheadend-apps.password',
      'ssh/maintenance_keys', 'ssh/computers', 'alpine/root/.ssh/authorized_keys']) {
      assert.equal(fs.existsSync(at(box, `tmp/sda1/freetvbox/${name}`)), false, `${level} ${name}`)
    }
    const kept = at(box, 'tmp/sda1/freetvbox-kept')
    const keptFiles = fs.existsSync(kept) ? fs.readdirSync(kept, {recursive: true}).map(String) : []
    assert.equal(keptFiles.some((name) => /password|maintenance_keys|computers/.test(name)), false)
  }
})

const FULL_DISK = `#!/bin/sh
/usr/bin/tee "$@" > /dev/null
head -c 200 "$1" > "$1.cut" && mv "$1.cut" "$1"
`

test('an uninstall that keeps the settings stops when they are not saved whole', () => {
  const box = makeBox()
  const before = treeHashes(box.root, ['tools'])
  fs.writeFileSync(path.join(box.tools, 'tee'), FULL_DISK, {mode: 0o755})
  const refused = box.sh(['request', 'a'])
  assert.equal(refused.status, 5)
  assert.match(refused.stdout, /^REFUSED The settings to keep couldn't be written to the hard disk\. Nothing was deleted\./m)
  assert.equal(box.sh(['status']).stdout.trim(), 'requested none')
  assert.deepEqual(treeHashes(box.root, ['tools']), before)
  assert.equal(box.sh(['request', 'b']).status, 0)
})

const unreadableTool = (pattern) => `#!/bin/sh
for file in "$@"; do case "$file" in ${pattern}) echo "cat: read error: I/O error" >&2; exit 1 ;; esac; done
exec /bin/cat "$@"
`

test('an unreadable recorder entry is named and skipped, and the uninstall goes on', () => {
  const box = makeBox()
  const [entry] = fs.readdirSync(at(box, `${TVHEADEND}/dvr/log`))
  fs.writeFileSync(path.join(box.tools, 'cat'), unreadableTool(`*/log/${entry}`), {mode: 0o755})
  requestOk(box, 'a')
  const kept = read(box, 'tmp/sda1/freetvbox/kept-settings.txt')
  assert.match(kept, new RegExp(`^unread recording/${entry}$`, 'm'))
  assert.match(kept, /^file favourites\.txt$/m)
  assert.match(kept, /\nend\n$/)
})

test('an unreadable settings file is named first, and the second try goes on without it', () => {
  const box = makeBox()
  fs.writeFileSync(path.join(box.tools, 'cat'), unreadableTool('*/favourites.txt'), {mode: 0o755})
  const before = treeHashes(box.root, ['tools', 'root'])
  const refused = box.sh(['request', 'a'])
  assert.equal(refused.status, 5)
  assert.match(refused.stdout, /^REFUSED The box couldn't read the favourite channels\. Nothing was deleted\. Restart the box, then uninstall again\./m)
  assert.doesNotMatch(refused.stdout, /Free some space/)
  assert.deepEqual(treeHashes(box.root, ['tools', 'root']), before)
  requestOk(box, 'a')
  assert.match(read(box, 'tmp/sda1/freetvbox/kept-settings.txt'), /^unread favourites\.txt$/m)
  assert.equal(boot(box).status, 0)
  assertUninstalled(box, {runlevel: '1'})
})

test('two unreadable settings files are both named', () => {
  const box = makeBox()
  fs.writeFileSync(path.join(box.tools, 'cat'), unreadableTool('*/favourites.txt|*/settings.conf'), {mode: 0o755})
  const refused = box.sh(['request', 'a'])
  assert.match(refused.stdout, /^REFUSED The box couldn't read the favourite channels, the settings\. /m)
  requestOk(box, 'a')
  assert.match(read(box, 'tmp/sda1/freetvbox/kept-settings.txt'), /^unread settings\.conf$/m)
})

test('a cancelled uninstall leaves no old copy of the settings for the next one', () => {
  const box = makeBox()
  const staged = at(box, 'tmp/sda1/freetvbox/kept-settings.txt')
  requestOk(box, 'a')
  assert.ok(fs.existsSync(staged))
  assert.equal(box.sh(['cancel']).status, 0)
  assert.equal(fs.existsSync(staged), false)
  fs.writeFileSync(staged, 'freetvbox-kept-settings 1\nend\n')
  requestOk(box, 'a')
  assert.match(fs.readFileSync(staged, 'utf8'), /file favourites\.txt/)
})

test('a damaged copy of the settings is written again before anything is deleted', () => {
  const box = makeBox()
  requestOk(box, 'a')
  fs.writeFileSync(at(box, 'tmp/sda1/freetvbox/kept-settings.txt'), 'freetvbox-kept-settings 1\nfile x\n')
  assert.equal(boot(box).status, 0)
  const kept = at(box, 'tmp/sda1/freetvbox-kept')
  const text = fs.readFileSync(path.join(kept, fs.readdirSync(kept)[0], 'settings.txt'), 'utf8')
  assert.match(text, /file favourites\.txt[^]*\nend\n$/)
})
