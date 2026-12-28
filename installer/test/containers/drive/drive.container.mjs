import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs'
import path from 'node:path'
import {spawnSync} from 'node:child_process'
import {inspectDrive, setUpDrive, markCommand} from '../../../src/drive-setup.js'
import {driveScript, WORK_DIR} from '../../../src/drive-script.js'
import {attach, BOX_PATH, DD_OF_THE_BOX, GB, hashOf, KEEP_LOOP, makeImage, MODEL, ONE_TB, SATA,
  SERVICE_MODE, SMALL, tool, USB, writeAt} from './pretend-drive.mjs'

const shellFor = ({root, shims = {}}) => {
  const shimFolder = path.join(root, 'shims')
  fs.mkdirSync(shimFolder, {recursive: true})
  for (const [name, script] of Object.entries({umount: KEEP_LOOP, dd: DD_OF_THE_BOX, ...shims})) {
    fs.writeFileSync(path.join(shimFolder, name), `#!/bin/sh\n${script}\n`, {mode: 0o755})
  }
  const script = driveScript({root, path: `${shimFolder}:${BOX_PATH}`})
  return {
    run: async (command) => {
      const {status, stdout} = spawnSync('/bin/sh', ['-c', command],
        {encoding: 'utf8', env: {PATH: BOX_PATH}})
      return {code: status, output: stdout.trim()}
    },
    upload: async ({path: target}) => fs.writeFileSync(target, script),
  }
}

const ui = {step: async (label, action) => action()}
const POLL = {pollMs: 50}

const codeOf = (promise) => promise.then(() => 'done', (error) => {
  if (!error.code?.startsWith?.('drive-')) throw error
  if (error.detail) console.log(`${error.code}: ${error.detail}`)
  return error.code.slice('drive-'.length)
})

const wantedFrom = (box) => ({model: MODEL,
  sectors: fs.readFileSync(path.join(box.root, 'sys/block/sda/size'), 'utf8').trim()})

const refuses = async ({image, expected, layout = {}, inspected = expected}) => {
  const before = hashOf(image)
  const box = attach({image, ...layout})
  try {
    const shell = shellFor(box)
    assert.equal(await codeOf(inspectDrive({shell, ...POLL})), inspected)
    const drive = fs.existsSync(path.join(box.root, 'sys/block/sda/size'))
      ? wantedFrom(box) : {model: MODEL, sectors: '1953525168'}
    assert.equal(await codeOf(setUpDrive({shell, ui, drive, ...POLL})), expected)
  } finally {
    box.close()
  }
  assert.equal(hashOf(image), before, 'the image changed')
  fs.rmSync(image)
}

const partitionOf = ({loop}) => {
  const partition = `${loop}p1`
  tool(`rm -f ${partition}; mknod ${partition} b ` +
    `$(cat /sys/block/${path.basename(loop)}/${path.basename(loop)}p1/dev | tr ':' ' ')`)
  return partition
}

const isReady = ({image, files = []}) => {
  const box = attach({image})
  try {
    const partition = partitionOf(box)
    assert.match(tool(`sfdisk -d ${box.loop}`), /label: dos[\s\S]*start= +2048, size= +\d+, type=83/)
    tool(`xfs_repair -n ${partition}`)
    tool(`mkdir -p /mnt/ready && mount -t xfs ${partition} /mnt/ready`)
    assert.deepEqual(fs.readdirSync('/mnt/ready').sort(), files)
    const kilobytes = Number(tool('df -k --output=size /mnt/ready | tail -1'))
    tool('umount /mnt/ready')
    const mark = spawnSync('/bin/sh', ['-c', markCommand({root: box.root})],
      {encoding: 'utf8', env: {PATH: BOX_PATH}}).stdout
    assert.equal(mark, '')
    return kilobytes
  } finally {
    box.close()
  }
}

const setUp = async ({image, shims, layout}) => {
  const box = attach({image, ...layout})
  try {
    const shell = shellFor({root: box.root, shims})
    const inspected = await inspectDrive({shell, ...POLL}).catch((error) => error)
    if (inspected instanceof Error) return {inspected}
    return {inspected, code: await codeOf(setUpDrive({shell, ui, drive: inspected, ...POLL}))}
  } finally {
    box.close()
  }
}

test('a blank 1 TB drive gets one partition with an empty XFS file system', async () => {
  const image = makeImage({bytes: ONE_TB})
  const {inspected, code} = await setUp({image})
  assert.deepEqual([inspected.state, inspected.name, inspected.isBig, code],
    ['empty', `${MODEL}, 1 TB`, false, 'done'])
  assert.ok(isReady({image}) > 976000000)
  fs.rmSync(image)
})

test('the old format tool, near the age of the one on the box, makes a sound file system', async () => {
  const image = makeImage({bytes: ONE_TB})
  const {code} = await setUp({image, shims: {'mkfs.xfs': 'exec /old/mkfs.xfs "$@"'}})
  assert.equal(code, 'test-failed', 'the kernel of this machine does not mount the old XFS version')
  const box = attach({image})
  try {
    const partition = partitionOf(box)
    tool(`xfs_repair -n ${partition}`)
    const geometry = tool(`xfs_db -r -c 'sb 0' -c 'p versionnum agcount blocksize logblocks inprogress' ${partition}`)
    assert.match(geometry, /agcount = 4\nblocksize = 4096\nlogblocks = 16384\ninprogress = 0/)
  } finally {
    box.close()
  }
  fs.rmSync(image)
})

test('a blank drive on the first port works when the box counted its ports again', async () => {
  const image = makeImage()
  const layout = {bus: SATA.replace('ata1/host0/target0:0:0/0:0:0:0', 'ata3/host2/target2:0:0/2:0:0:0'),
    ports: ['ata3', 'ata4']}
  const {inspected, code} = await setUp({image, layout})
  assert.deepEqual([inspected.state, code], ['empty', 'done'])
  fs.rmSync(image)
})

test('the look and the reading write nothing to a blank drive', async () => {
  const image = makeImage()
  const before = hashOf(image)
  const box = attach({image})
  assert.equal((await inspectDrive({shell: shellFor(box), ...POLL})).state, 'empty')
  box.close()
  assert.equal(hashOf(image), before)
  fs.rmSync(image)
})

test('a blank 2 TB drive works, and is told as bigger than 1 TB', async () => {
  const image = makeImage({bytes: 3907029168 * 512})
  const {inspected, code} = await setUp({image})
  assert.deepEqual([inspected.isBig, code], [true, 'done'])
  assert.ok(isReady({image}) > 1950000000)
  fs.rmSync(image)
})

const REFUSED = {
  'an old MBR with a partition': {expected: 'has-partition',
    build: (image) => tool(`echo ',,83' | sfdisk -q ${image}`)},
  'an old MBR with no partition': {expected: 'not-empty',
    build: (image) => writeAt(image, 510, Buffer.from([0x55, 0xaa]))},
  'a GPT with a partition': {expected: 'has-partition',
    build: (image) => tool(`sgdisk -n 1:0:0 ${image}`)},
  'the backup GPT header only': {expected: 'not-empty', build: (image) => {
    tool(`sgdisk -o ${image}`)
    tool(`dd if=/dev/zero of=${image} bs=512 count=34 conv=notrunc`)
  }},
  'XFS with no partition': {expected: 'not-empty', build: (image) => tool(`mkfs.xfs -q ${image}`)},
  'ext4 with no partition': {expected: 'not-empty', build: (image) => tool(`mkfs.ext4 -q -F ${image}`)},
  'NTFS with no partition': {expected: 'not-empty', build: (image) => tool(`mkntfs -q -Q -F ${image}`)},
  'NTFS with a wiped start': {expected: 'not-empty', build: (image) => {
    tool(`mkntfs -q -Q -F ${image}`)
    tool(`dd if=/dev/zero of=${image} bs=1M count=64 conv=notrunc`)
  }},
  '1 GB of data deep in a 1 TB drive, with no table': {expected: 'not-empty', bytes: ONE_TB,
    build: (image) => tool(`dd if=/dev/urandom of=${image} bs=1M count=1024 seek=611111 conv=notrunc`)},
  'a wiped table with XFS and data behind it': {expected: 'not-empty', build: (image) => {
    tool(`dd if=/dev/urandom of=${image} bs=1M count=300 seek=70000 conv=notrunc`)
    tool(`mkfs.xfs -q -f ${image}`)
    tool(`dd if=/dev/zero of=${image} bs=1M count=32 conv=notrunc`)
  }},
  'a damaged file system in a partition': {expected: 'has-partition', build: (image) => {
    tool(`echo '2048,,83' | sfdisk -q ${image}`)
    writeAt(image, 1048576, Buffer.from('XFSBdamaged'))
  }},
  'a mark for another drive': {expected: 'other-mark',
    build: (image) => writeAt(image, 1044480, Buffer.from('FREETVBOX DRIVE SETUP 1 sectors=5 model=X\n'))},
  'a drive that is too small': {expected: 'too-small', bytes: 64 * GB},
  'a drive over 2 TiB': {expected: 'too-big', bytes: 3000 * GB},
  'a drive with 4096-byte sectors': {expected: 'sector-size', layout: {sectorBytes: 4096}},
  'a USB drive with no internal drive': {expected: 'only-usb', layout: {bus: USB}},
  'an internal drive and a USB drive': {expected: 'more-drives',
    layout: {others: [{name: 'sdb', bus: USB}]}},
  'a USB drive that took the first name': {expected: 'more-drives',
    layout: {bus: USB, others: [{name: 'sdb', bus: SATA}]}},
  'two internal drives': {expected: 'more-drives', layout: {others: [{name: 'sdb', bus: SATA}]}},
  'another port': {expected: 'unknown-port', layout: {bus: SATA.replace('ata1', 'ata2')}},
  'the second port after the ports were counted again': {expected: 'unknown-port',
    layout: {bus: SATA.replace('ata1/host0/target0', 'ata4/host3/target3'), ports: ['ata3', 'ata4']}},
  'a controller with one port': {expected: 'unknown-port', layout: {ports: ['ata1']}},
  'a drive in use': {expected: 'mounted', layout: {isMounted: true}},
  'a box that starts Fetch': {expected: 'not-service-mode',
    layout: {cmdline: SERVICE_MODE.replace('runlevel=4', 'runlevel=1')}},
  'a box that starts Freetvbox': {expected: 'not-service-mode',
    layout: {cmdline: `${SERVICE_MODE} runlevel=9 LD_PRELOAD=/root/freetvbox/hook.so`}},
}

for (const [name, {build, bytes, expected, layout}] of Object.entries(REFUSED)) {
  test(`refused with nothing changed: ${name}`, () =>
    refuses({image: makeImage({bytes, build}), expected, layout}))
}

const withBadPart = ({from, length}) => ({loop, id}) => {
  const name = `drive-${process.pid}-${id}`
  const sectors = Number(tool(`blockdev --getsz ${loop}`))
  const after = from + length
  const table = [from && `0 ${from} linear ${loop} 0`, `${from} ${length} error`,
    after < sectors && `${after} ${sectors - after} linear ${loop} ${after}`].filter(Boolean)
  tool(`printf '%s\\n' ${table.map((line) => `'${line}'`).join(' ')} | dmsetup --noudevsync create ${name}`)
  tool('dmsetup mknodes')
  return {node: `/dev/mapper/${name}`, close: () => tool(`dmsetup --noudevsync remove ${name}`)}
}

const BAD_PARTS = {
  'the start': {from: 0, length: 8},
  'one sample deep in the drive': {from: 100000000, length: 600000},
  'the last sector': {from: Math.floor(SMALL / 512) - 8, length: 8},
}

for (const [name, bad] of Object.entries(BAD_PARTS)) {
  test(`refused with nothing changed: a read error at ${name}`, () => refuses({image: makeImage(),
    expected: 'read-error', layout: {over: withBadPart(bad)}}))
}

test('a drive that changes between the reading and the agreement is refused', async () => {
  const image = makeImage()
  const before = hashOf(image)
  const box = attach({image})
  const shell = shellFor(box)
  const drive = await inspectDrive({shell, ...POLL})
  assert.equal(await codeOf(setUpDrive({shell, ui, drive: {...drive, model: 'OTHER'}, ...POLL})), 'changed')
  assert.equal(await codeOf(setUpDrive({shell, ui, drive: {...drive, sectors: '9'}, ...POLL})), 'changed')
  box.close()
  assert.equal(hashOf(image), before)
  writeAt(image, 60 * GB, Buffer.alloc(100 * 1048576, 7))
  const filled = hashOf(image)
  const again = attach({image})
  assert.equal(await codeOf(setUpDrive({shell: shellFor(again), ui, drive, ...POLL})), 'not-empty')
  again.close()
  assert.equal(hashOf(image), filled)
  fs.rmSync(image)
})

const CUT = 'kill -9 $PPID'
const MKFS = '/new/mkfs.xfs "$@"'
const partOf = 'for part; do :; done'
const STOPS = {
  'before the table': {fdisk: CUT},
  'after the table': {fdisk: `/box/fdisk "$@"\n${CUT}`},
  'at the start of the format': {'mkfs.xfs': CUT},
  'in the middle of the format': {'mkfs.xfs': `${MKFS}\n${partOf}\n` +
    `printf '\\001' | dd of=$part bs=1 seek=126 conv=notrunc\n${CUT}`},
  'after the format': {mount: CUT},
  'with the test file on the drive': {umount: CUT},
  'by a format that fails': {'mkfs.xfs': 'exit 1'},
}

for (const [name, shims] of Object.entries(STOPS)) {
  test(`a set-up that stopped ${name} finishes at the next run`, async () => {
    const image = makeImage()
    const {code} = await setUp({image, shims})
    assert.notEqual(code, 'done')
    const {inspected, code: secondCode} = await setUp({image})
    assert.deepEqual([inspected.state, secondCode], ['unfinished', 'done'])
    isReady({image})
    fs.rmSync(image)
  })
}

const markLine = (image) => Buffer.from(`FREETVBOX DRIVE SETUP 1 sectors=${
  fs.statSync(image).size / 512} model=${MODEL}\n`)

test('a mark never erases a drive that works and has files', async () => {
  const image = makeImage()
  await setUp({image})
  const box = attach({image})
  tool(`mkdir -p /mnt/ready; mount -t xfs ${partitionOf(box)} /mnt/ready; ` +
    'echo film > /mnt/ready/film.ts; umount /mnt/ready')
  box.close()
  writeAt(image, 1044480, markLine(image))
  assert.equal((await setUp({image})).code, 'done')
  isReady({image, files: ['film.ts']})
  fs.rmSync(image)
})

const refusesMarked = async ({change, expected}) => {
  const image = makeImage()
  await setUp({image})
  writeAt(image, 1044480, markLine(image))
  change(image)
  const before = hashOf(image)
  const {inspected, code} = await setUp({image})
  assert.equal(inspected.code?.slice('drive-'.length) ?? code, expected)
  assert.equal(hashOf(image), before)
  fs.rmSync(image)
}

test('a mark does not erase a drive with data and a wiped file system start', () => refusesMarked({
  expected: 'not-empty', change: (image) => {
    writeAt(image, 1048576, Buffer.alloc(4096))
    writeAt(image, 80 * GB, Buffer.alloc(100 * 1048576, 7))
  }}))

test('a mark does not erase another file system in the partition', () => refusesMarked({
  expected: 'other-data', change: (image) => writeAt(image, 1048576, Buffer.from('NTFS'))}))

test('a mark does not erase a finished file system that can not be mounted', () => refusesMarked({
  expected: 'test-failed', change: (image) => writeAt(image, 1048576 + 4, Buffer.alloc(100))}))

test('a mark with another table is refused', () => refusesMarked({
  expected: 'other-table', change: (image) => tool(`echo '4096,,83' | sfdisk -q ${image}`)}))
