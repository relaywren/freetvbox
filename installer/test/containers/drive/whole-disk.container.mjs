import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import path from 'node:path'
import {spawn, spawnSync} from 'node:child_process'
import * as box from '../../../src/box.js'
import {DRIVE_FUNCTIONS, wholeDiskCommand} from '../../../src/fetch-drive.js'
import {forgetKept} from '../../../src/kept.js'
import {inspectDrive} from '../../../src/drive-setup.js'
import {driveScript} from '../../../src/drive-script.js'
import {openShell} from '../../../src/telnet.js'
import {assertUninstalled, boot, makeBox, requestOk} from '../../uninstall-fixtures.js'
import {attach, BOX_PATH, DD_OF_THE_BOX, GB, hashOf, KEEP_LOOP, makeImage, SATA, tool, USB, writeAt}
  from './pretend-drive.mjs'

const BOOT_SCRIPT = fs.readFileSync('/v/boot-hook/boot.sh', 'utf8')
const UNINSTALL_SCRIPT = '/v/boot-hook/uninstall.sh'
const RECORDINGS = {'PVR/record1.mpg': 'a Fetch recording', 'PVR/record1.mda': 'its details',
  'chrome_config/db': 'the Fetch database', 'sql_backup_recordings.txt': 'a list', 'TMP_DOWNLOADS/x': 'x'}

const EMULATED = process.arch === 'arm' && 'the 32-bit emulator has no XFS shutdown and no telnetd'
const LINE_OF_A_SHORT_NAME = '/box/df "$@" | tr "\\n" " " | sed "s/.*Mounted on//"'

const wholeDisk = (image) => {
  tool(`mkfs.xfs -q ${image}`)
  fill({image})
}

const onePartition = (image) => {
  tool(`echo '2048,,83' | sfdisk -q ${image}`)
  tool(`loop=$(losetup --show -f -o 1048576 ${image}); mkfs.xfs -q $loop; losetup -d $loop`)
  fill({image, offset: 1048576})
}

const fill = ({image, offset = 0}) => {
  const folder = fs.mkdtempSync('/var/tmp/fill-')
  tool(`mount -t xfs -o loop,offset=${offset} ${image} ${folder}`)
  for (const [name, text] of Object.entries(RECORDINGS)) {
    fs.mkdirSync(path.dirname(path.join(folder, name)), {recursive: true})
    fs.writeFileSync(path.join(folder, name), text)
  }
  tool(`umount ${folder}`)
}

const pluggedIn = ({image, hidden = false, ...layout}) => {
  const pretend = attach({image, ...layout})
  const {root, loop} = pretend
  const partition = `/sys/block/${path.basename(loop)}/${path.basename(loop)}p1/dev`
  const showPartition = () => fs.existsSync(partition) &&
    tool(`mknod ${root}/dev/sda1 b $(tr ':' ' ' < ${partition})`)
  if (!hidden) showPartition()
  const shims = path.join(root, 'shims')
  const calls = path.join(root, 'calls')
  fs.mkdirSync(shims)
  const shim = (name, script) => fs.writeFileSync(path.join(shims, name),
    `#!/bin/sh\necho "${name} $*" >> ${calls}\n${script}\n`, {mode: 0o755})
  shim('umount', KEEP_LOOP)
  shim('dd', DD_OF_THE_BOX)
  shim('readlink', 'exec /box/readlink "$@"')
  shim('mount', 'exec /box/mount "$@"')
  shim('df', LINE_OF_A_SHORT_NAME)
  const mountPoint = path.join(root, 'tmp/sda1')
  const onBox = (text) => text
    .replaceAll('/dev/sda', `${root}/dev/sda`)
    .replaceAll('/sys/block', `${root}/sys/block`)
    .replaceAll('/tmp/sda1', mountPoint)
  const sh = (command, {env = {}} = {}) => {
    const {status, stdout} = spawnSync('/bin/sh', ['-c', onBox(command)],
      {encoding: 'utf8', env: {PATH: `${shims}:${BOX_PATH}`, ...env}})
    return {code: status, output: stdout.trim()}
  }
  const unmount = () => tool(`! grep -q ' ${mountPoint} ' /proc/mounts || umount ${mountPoint}`)
  return {root, loop, mountPoint, shim, sh, showPartition, unmount, onBox,
    shell: {run: async (command) => sh(command), close: () => {}},
    calls: (name) => fs.existsSync(calls) ? fs.readFileSync(calls, 'utf8').split('\n')
      .filter((line) => line.startsWith(`${name} `)) : [],
    files: () => Object.fromEntries(Object.keys(RECORDINGS)
      .map((name) => [name, fs.readFileSync(path.join(mountPoint, name), 'utf8')])),
    mountedFrom: () => tool(`grep ' ${mountPoint} ' /proc/mounts | cut -d' ' -f1 || true`)
      .replace(root, ''),
    pullOut: () => {
      unmount()
      pretend.close()
    }}
}

const cutThePower = (drive) => {
  fs.writeFileSync(path.join(drive.mountPoint, 'last-recording.ts'), 'written before the cut')
  tool(`xfs_io -x -c 'syncfs' -c 'shutdown -f' ${drive.mountPoint}`)
  drive.unmount()
}

const hasDirtyLog = (device) => /dirty log|needs to be replayed|contains metadata changes/i.test(
  spawnSync('/usr/sbin/xfs_repair', ['-n', device], {encoding: 'utf8'}).stderr +
  spawnSync('/usr/sbin/xfs_logprint', ['-t', device], {encoding: 'utf8'}).stdout
    .replace(/.*<DIRTY>.*/, 'dirty log'))

const layoutOf = (image) => tool(`dd if=${image} bs=1 count=128 2> /dev/null | od -v -b; ` +
  `dd if=${image} bs=1 skip=510 count=2 2> /dev/null | od -b`)

const DRIVES = {
  'with no partition table': {build: wholeDisk, device: '/dev/sda'},
  'with one partition': {build: onePartition, device: '/dev/sda1'},
}

for (const [name, {build, device}] of Object.entries(DRIVES)) {
  test(`the installer mounts a Fetch drive ${name}, twice, and changes no Fetch file`, async () => {
    const image = makeImage({build})
    const before = layoutOf(image)
    const drive = pluggedIn({image})
    try {
      for (const run of [1, 2, 3]) {
        const storage = await box.checkStorage(drive.shell)
        assert.deepEqual([storage.ok, storage.reason, storage.device, storage.oldRecordings],
          [true, null, device, 1], `run ${run}`)
        assert.equal(drive.mountedFrom(), device)
        assert.deepEqual(drive.files(), RECORDINGS)
        if (run === 2) drive.unmount()
      }
      drive.unmount()
      for (const run of [1, 2]) {
        assert.equal(drive.sh(box.mountDriveCommand()).code, 0, `run ${run}`)
        assert.equal(drive.mountedFrom(), device)
      }
      assert.equal(tool(`grep -c ' ${drive.mountPoint} ' /proc/mounts`), '1')
    } finally {
      drive.pullOut()
    }
    assert.equal(layoutOf(image), before)
    fs.rmSync(image)
  })

  test(`a power cut on a drive ${name} is repaired by the same mount`, {skip: EMULATED}, async () => {
    const image = makeImage({build})
    const drive = pluggedIn({image})
    try {
      for (const way of ['installer', 'boot']) {
        assert.equal((await box.checkStorage(drive.shell)).ok, true)
        cutThePower(drive)
        const node = device === '/dev/sda' ? drive.loop : `${drive.root}/dev/sda1`
        assert.ok(hasDirtyLog(node), 'the test made no dirty log')
        if (way === 'installer') assert.equal((await box.checkStorage(drive.shell)).ok, true)
        else assert.equal(bootMount(drive).code, 0)
        assert.equal(drive.mountedFrom(), device)
        assert.equal(fs.readFileSync(path.join(drive.mountPoint, 'last-recording.ts'), 'utf8'),
          'written before the cut')
        assert.deepEqual(drive.files(), RECORDINGS)
        drive.unmount()
        tool(`xfs_repair -n ${node}`)
      }
    } finally {
      drive.pullOut()
    }
    fs.rmSync(image)
  })

  test(`the start of the box mounts a drive ${name}, twice`, () => {
    const image = makeImage({build})
    const drive = pluggedIn({image})
    try {
      for (const start of [1, 2]) {
        const {code, output} = bootMount(drive)
        assert.equal(code, 0, output)
        assert.equal(drive.mountedFrom(), device, `start ${start}`)
        assert.deepEqual(drive.files(), RECORDINGS)
        assert.equal(bootMount(drive).code, 0, 'a drive that is already mounted')
        drive.unmount()
      }
      if (device === '/dev/sda1') {
        assert.deepEqual([...drive.calls('dd'), ...drive.calls('readlink')], [],
          'a normal drive needs no reading of its first sector')
      }
    } finally {
      drive.pullOut()
    }
    fs.rmSync(image)
  })

  test(`the forget-kept command mounts a drive ${name}`, async () => {
    const image = makeImage({build})
    const drive = pluggedIn({image})
    const ui = {step: async (label, action) => action(), info: () => {}}
    const script = fs.readFileSync(UNINSTALL_SCRIPT)
    try {
      for (const run of [1, 2]) {
        await forgetKept({host: 'box', ui, connect: async () => ({...drive.shell, upload: async () => {}}),
          readPayload: async () => ({home: {'uninstall.sh': script}})}).catch(() => {})
        assert.equal(drive.mountedFrom(), device, `run ${run}`)
      }
    } finally {
      drive.pullOut()
    }
    fs.rmSync(image)
  })

  for (const level of ['b', 'a']) {
    test(`uninstall level ${level} works on a drive ${name}`, () => {
      const image = makeImage({build})
      const before = layoutOf(image)
      const drive = pluggedIn({image})
      const pretendBox = makeBox()
      try {
        assert.equal(bootMount(drive).code, 0)
        const data = path.join(pretendBox.root, 'tmp/sda1')
        tool(`cp -a ${data}/. ${drive.mountPoint}/ && rm -rf ${data} && mkdir ${data} && ` +
          `mount --bind ${drive.mountPoint} ${data}`)
        fs.writeFileSync(pretendBox.mounts, fs.readFileSync('/proc/mounts', 'utf8')
          .replaceAll(`${drive.root}/dev/`, '/dev/'))
        assert.ok(fs.readFileSync(pretendBox.mounts, 'utf8').includes(`${device} ${data} xfs `))
        requestOk(pretendBox, level)
        const result = boot(pretendBox)
        assert.equal(result.status, 0, result.stdout + result.stderr)
        assertUninstalled(pretendBox, {runlevel: '1'})
        assert.deepEqual(drive.files(), RECORDINGS)
        assert.equal(fs.readFileSync(path.join(data, 'PVR/record54.mpg'), 'utf8'), 'fetch video 54')
        tool(`umount ${data}`)
        drive.unmount()
        assert.equal(layoutOf(image), before)
        tool(`xfs_repair -n ${device === '/dev/sda' ? drive.loop : `${drive.root}/dev/sda1`}`)
      } finally {
        spawnSync('/usr/bin/umount', [path.join(pretendBox.root, 'tmp/sda1')])
        drive.pullOut()
      }
      fs.rmSync(pretendBox.root, {recursive: true})
      fs.rmSync(image)
    })
  }
}

const bootMount = (drive, {tries = 60, pause = 'exec /usr/bin/sleep 0.05'} = {}) => {
  drive.shim('sleep', pause)
  const functions = drive.onBox(BOOT_SCRIPT).replace(/\nmain\n$/, '\n')
  const file = path.join(drive.root, 'boot-functions.sh')
  fs.writeFileSync(file, functions)
  const log = path.join(drive.root, 'boot.log')
  const {code} = drive.sh(`. ${file}; exec > ${log} 2>&1; wait_for ${tries} sata_present && mount_data`)
  return {code, output: fs.readFileSync(log, 'utf8')}
}

const staleStart = (image) => {
  onePartition(image)
  writeAt(image, 0, Buffer.from('XFSB'))
}

const NOT_WHOLE = {
  'a partitioned drive before its partition appears': {build: onePartition, hidden: true},
  'a partitioned drive with an old XFS name in front of its table': {build: staleStart, hidden: true},
  'a GPT drive with no partition': {build: (image) => tool(`sgdisk -o ${image}`)},
  'ext4 on the whole drive': {build: (image) => tool(`mkfs.ext4 -q -F ${image}`)},
  'NTFS on the whole drive': {build: (image) => tool(`mkntfs -q -Q -F ${image}`)},
  'a blank drive': {},
  'a USB stick with XFS on all of it': {build: wholeDisk, bus: USB},
  'an XFS drive on the second port': {build: wholeDisk, bus: SATA.replace('ata1', 'ata2')},
}

for (const [name, {build, ...layout}] of Object.entries(NOT_WHOLE)) {
  test(`never mounted and never changed: ${name}`, async () => {
    const image = makeImage({build})
    const before = hashOf(image)
    const drive = pluggedIn({image, ...layout})
    try {
      for (const run of [1, 2]) {
        assert.deepEqual(await box.checkStorage(drive.shell), {ok: false, reason: 'no-drive'}, `run ${run}`)
        assert.notEqual(drive.sh(box.mountDriveCommand()).code, 0)
        assert.notEqual(bootMount(drive, {tries: 20}).code, 0)
      }
      assert.deepEqual(drive.calls('mount'), [])
    } finally {
      drive.pullOut()
    }
    assert.equal(hashOf(image), before)
    fs.rmSync(image)
  })
}

test('a partition that appears late is the one that the box mounts', () => {
  for (const build of [onePartition, staleStart]) {
    const image = makeImage({build})
    const drive = pluggedIn({image, hidden: true})
    const waits = path.join(drive.root, 'waits')
    const number = tool(`tr ':' ' ' < /sys/block/${path.basename(drive.loop)}/${path.basename(drive.loop)}p1/dev`)
    try {
      const {code} = bootMount(drive, {pause: `echo >> ${waits}\n[ $(wc -l < ${waits}) -eq 15 ] && ` +
        `/box/mknod ${drive.root}/dev/sda1 b ${number}\nexec /usr/bin/sleep 0.05`})
      assert.equal(code, 0)
      assert.equal(drive.mountedFrom(), '/dev/sda1')
      assert.equal(drive.calls('mount').length, 1)
      assert.equal(fs.readFileSync(waits, 'utf8').length, 15, 'no wait after the partition is there')
    } finally {
      drive.pullOut()
    }
    fs.rmSync(image)
  }
})

test('a first sector that can not be read never holds up the start of the box', () => {
  const image = makeImage({build: wholeDisk})
  const drive = pluggedIn({image})
  try {
    drive.shim('dd', 'exec /usr/bin/sleep 60')
    const started = Date.now()
    assert.notEqual(bootMount(drive, {tries: 60, pause: 'exec /usr/bin/sleep 0.01'}).code, 0)
    assert.ok(Date.now() - started < 10000)
    assert.equal(drive.calls('dd').length, 1, 'one reading at a time')
    drive.shim('dd', 'exit 1')
    assert.notEqual(bootMount(drive, {tries: 20}).code, 0)
  } finally {
    spawnSync('/usr/bin/pkill', ['-f', 'sleep 60'])
    drive.pullOut()
  }
  fs.rmSync(image)
})

const DAMAGED = {
  'a damaged first sector': (image) => writeAt(image, 4, Buffer.alloc(100)),
  'a format that stopped part way': (image) => writeAt(image, 126, Buffer.from([1])),
}

for (const [name, damage] of Object.entries(DAMAGED)) {
  test(`${name} stops the install with the drive unchanged`, async () => {
    const image = makeImage({build: (file) => { wholeDisk(file); damage(file) }})
    const before = hashOf(image)
    const drive = pluggedIn({image})
    try {
      for (const run of [1, 2]) {
        assert.deepEqual(await box.checkStorage(drive.shell),
          {ok: false, reason: 'mount-failed', device: '/dev/sda'}, `run ${run}`)
      }
    } finally {
      drive.pullOut()
    }
    assert.equal(hashOf(image), before)
    fs.rmSync(image)
  })
}

test('the format of the tool near the age of the one on the box is known as a whole drive', () => {
  const image = makeImage({bytes: 1000 * GB, build: (file) =>
    tool(`/old/mkfs.xfs -q -l size=64m,lazy-count=1 -b size=4k -d agcount=4 ${file}`)})
  const drive = pluggedIn({image})
  try {
    assert.equal(drive.sh(`${DRIVE_FUNCTIONS}fetch_disk`).output, `${drive.root}/dev/sda`)
  } finally {
    drive.pullOut()
  }
  fs.rmSync(image)
})

test('the set-up of an empty drive still refuses a whole drive with XFS', async () => {
  const image = makeImage({build: wholeDisk})
  const before = hashOf(image)
  const drive = pluggedIn({image})
  try {
    const script = driveScript({root: drive.root, path: `${drive.root}/shims:${BOX_PATH}`})
    const shell = {run: async (command) => {
      const {status, stdout} = spawnSync('/bin/sh', ['-c', command], {encoding: 'utf8', env: {PATH: BOX_PATH}})
      return {code: status, output: stdout.trim()}
    }, upload: async ({path: target}) => fs.writeFileSync(target, script)}
    await assert.rejects(inspectDrive({shell, pollMs: 50}), {code: 'drive-not-empty'})
  } finally {
    drive.pullOut()
  }
  assert.equal(hashOf(image), before)
  fs.rmSync(image)
})

for (const program of ['/bin/sh', '/bin/bash --posix']) {
  test(`the commands work over telnet, as typed into ${program}`, {skip: EMULATED}, async () => {
    const port = 2324
    const images = [makeImage({build: wholeDisk}), makeImage({build: onePartition})]
    fs.writeFileSync('/login.sh', '#!/bin/sh\nprintf "M616T login: "\nread -r name\n' +
      `PS1="# " exec ${program} -i\n`, {mode: 0o755})
    const telnetd = spawn('/box/busybox', ['telnetd', '-F', '-p', String(port), '-l', '/login.sh'])
    await new Promise((resolve) => setTimeout(resolve, 500))
    try {
      for (const [index, device] of ['/dev/sda', '/dev/sda1'].entries()) {
        const drive = pluggedIn({image: images[index]})
        const telnet = await openShell({host: '127.0.0.1', port})
        const shell = {run: (command) => telnet.run(drive.onBox(command), {timeoutMs: 10000})}
        try {
          await shell.run(`PATH=${drive.root}/shims:${BOX_PATH}`)
          for (const run of [1, 2]) {
            assert.deepEqual(await shell.run(wholeDiskCommand()),
              {code: 0, output: index === 0 ? 'WHOLE_DISK' : ''}, `run ${run}`)
            assert.deepEqual(await shell.run(box.mountDriveCommand()), {code: 0, output: ''}, `run ${run}`)
            assert.equal(drive.mountedFrom(), device)
            assert.equal((await box.checkStorage(shell)).device, device)
            drive.unmount()
            assert.equal((await box.checkStorage(shell)).ok, true)
            drive.unmount()
          }
        } finally {
          telnet.close()
          drive.pullOut()
        }
      }
    } finally {
      telnetd.kill()
      images.forEach((image) => fs.rmSync(image))
    }
  })
}
