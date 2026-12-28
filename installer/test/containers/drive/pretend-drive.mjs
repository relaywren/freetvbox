import fs from 'node:fs'
import path from 'node:path'
import {execFileSync, spawnSync} from 'node:child_process'
import {WORK_DIR} from '../../../src/drive-script.js'

export const TOOLS = '/usr/sbin:/sbin:/usr/bin:/bin'
export const BOX_PATH = '/box:/new:/usr/bin:/bin'
export const GB = 1e9
export const ONE_TB = 1953525168 * 512
export const SMALL = 120 * GB
export const MODEL = 'WDC WD10EURX-63U'
export const SERVICE_MODE = 'HYBROAD_7252 rw runlevel=4 vmalloc=380m bmem=768m@1279m HYBROAD_SECURE_BOOT'
export const SATA = 'devices/platform/strict-ahci.0/ata1/host0/target0:0:0/0:0:0:0/block'
export const USB = 'devices/f0470500.ehci/usb4/4-1/4-1:1.0/host2/target2:0:0/2:0:0:0/block'

let folder = 0

export const tool = (command) => execFileSync('/bin/bash', ['-c', `set -e -o pipefail; ${command}`],
  {encoding: 'utf8', env: {PATH: TOOLS}, stdio: ['ignore', 'pipe', 'pipe']}).trim()

export const makeImage = ({bytes = SMALL, build = () => {}} = {}) => {
  const image = `/var/tmp/drive-${process.pid}-${folder++}.img`
  fs.writeFileSync(image, '')
  fs.truncateSync(image, Math.floor(bytes / 512) * 512)
  build(image)
  return image
}

export const writeAt = (image, offset, data) => {
  const file = fs.openSync(image, 'r+')
  fs.writeSync(file, data, 0, data.length, offset)
  fs.closeSync(file)
}

export const hashOf = (image) => tool(`sync; tar --sparse --mtime=@0 -cf - -C /var/tmp ${path.basename(image)} | sha256sum`)

export const attach = ({image, bus = SATA, name = 'sda', cmdline = SERVICE_MODE, others = [], over = null,
  sectorBytes = 512, isMounted = false, ports = ['ata1', 'ata2']}) => {
  const root = fs.mkdtempSync('/var/tmp/box-')
  const loop = tool(`losetup --show -f -P -b ${sectorBytes} ${image}`)
  const device = over ? over({loop, id: folder++}) : {node: loop, close: () => {}}
  const number = tool(`lsblk -dno MAJ:MIN ${device.node}`)
  const add = ({name: diskName, bus: diskBus}) => {
    const place = path.join(root, 'sys', diskBus, diskName)
    for (const port of ports) {
      fs.mkdirSync(path.join(root, 'sys/devices/platform/strict-ahci.0', port), {recursive: true})
    }
    fs.mkdirSync(path.join(place, 'queue'), {recursive: true})
    fs.mkdirSync(path.join(place, 'device'), {recursive: true})
    fs.writeFileSync(path.join(place, 'size'), tool(`blockdev --getsz ${device.node}`) + '\n')
    fs.writeFileSync(path.join(place, 'queue/logical_block_size'), `${sectorBytes}\n`)
    fs.writeFileSync(path.join(place, 'dev'), `${number}\n`)
    fs.writeFileSync(path.join(place, 'ro'), '0\n')
    fs.writeFileSync(path.join(place, 'device/model'), `${MODEL}\n`)
    fs.mkdirSync(path.join(root, 'sys/block'), {recursive: true})
    fs.symlinkSync(`../${diskBus}/${diskName}`, path.join(root, 'sys/block', diskName))
    fs.symlinkSync(`/sys/block/${path.basename(loop)}/${path.basename(loop)}p1`,
      path.join(place, `${diskName}1`))
  }
  for (const disk of [{name, bus}, ...others]) add(disk)
  fs.mkdirSync(path.join(root, 'proc/sys/vm'), {recursive: true})
  fs.writeFileSync(path.join(root, 'proc/cmdline'), `${cmdline}\n`)
  if (isMounted) fs.writeFileSync(path.join(root, 'proc/mounts'), `${root}/dev/sda1 /mnt/usb1 xfs rw 0 0\n`)
  else fs.symlinkSync('/proc/mounts', path.join(root, 'proc/mounts'))
  fs.symlinkSync('/proc/sys/vm/drop_caches', path.join(root, 'proc/sys/vm/drop_caches'))
  fs.mkdirSync(path.join(root, 'dev'))
  tool(`mknod ${root}/dev/sda b ${number.replace(':', ' ')}`)
  const close = () => {
    const log = fs.existsSync(`${WORK_DIR}/log`) ? fs.readFileSync(`${WORK_DIR}/log`, 'utf8') : ''
    const readAgain = log.split('\n').filter((line) => line.startsWith('AGAIN'))
    if (readAgain.length) console.log(readAgain.join('; '), 'size now', tool(`blockdev --getsz ${device.node}`),
      tool('losetup -a'), tool('dmesg | grep loop | tail -12'))
    spawnSync('/bin/bash', ['-c', `umount ${WORK_DIR}/mount; rm -rf ${WORK_DIR}/mount; sync`],
      {env: {PATH: TOOLS}})
    device.close()
    tool(`losetup -d ${loop}`)
    fs.rmSync(root, {recursive: true})
  }
  return {root, loop, close}
}

export const KEEP_LOOP = 'exec /box/umount -D "$@"'
export const DD_OF_THE_BOX = 'case " $* " in *" conv="*) echo "Usage: dd" >&2; exit 1 ;; esac; exec /box/dd "$@"'
