import {KNOWN_FIRMWARE, FINGERPRINT_FILES} from './firmware.js'
import {markCommand} from './drive-setup.js'
import {mountCommand, wholeDiskCommand} from './fetch-drive.js'

export const ENV_PARTITIONS = ['/dev/mmcblk0p1', '/dev/mmcblk0p2']
export const VENDOR_PATH = 'LD_LIBRARY_PATH=/lib:/usr/lib:/home/hybroad/lib'
export const ENV_TOOL = `cd /home/hybroad/bin && ${VENDOR_PATH} ./yuxing-utility.elf -env`
export const INSTALL_DIR = '/root/freetvbox'
export const DATA_DIR = '/tmp/sda1/freetvbox'
export const LEGACY_INSTALL_DIR = '/root/mighty'
export const LEGACY_DATA_DIR = '/tmp/sda1/mighty'
export const MOUNT_POINT = '/tmp/sda1'
export const MIN_FREE_GB = 4

export const readEnvironment = async (shell) => {
  const copies = []
  for (const partition of ENV_PARTITIONS) {
    const {output} = await shell.run(`strings ${partition} | grep -E '^[A-Z][A-Z0-9_]*='`)
    copies.push(parseEnvironment(output))
  }
  const [primary, backup] = copies
  return {values: primary, copies, copiesMatch: sameEnvironment(primary, backup)}
}

export const writeEnvironmentValue = async ({shell, name, value}) => {
  if (/['\n]/.test(value)) {
    throw new Error(`${name} was not written: the value has a quote or a line break.`)
  }
  const {code, output} = await shell.run(`${ENV_TOOL} ${name} '${value}' 2>&1 | tail -1; sync`)
  if (code !== 0 || !/congratulation, ok/.test(output)) {
    throw new Error(`The box did not confirm writing ${name} (${output.split('\n').pop()}).`)
  }
  const {values, copiesMatch} = await readEnvironment(shell)
  if (values[name] !== value) throw new Error(`${name} reads back differently after writing it.`)
  if (!copiesMatch) throw new Error('The two boot-setting copies disagree after the write.')
  return values
}

export const fingerprint = async (shell) => {
  const {output} = await shell.run(`md5sum ${FINGERPRINT_FILES.join(' ')} 2>/dev/null`)
  const hashes = Object.fromEntries(output.split('\n').filter(Boolean).map((line) => {
    const [hash, path] = line.trim().split(/\s+/)
    return [path, hash]
  }))
  const match = KNOWN_FIRMWARE.find((firmware) =>
    FINGERPRINT_FILES.every((path) => firmware.files[path] === hashes[path]))
  return {hashes, firmware: match || null}
}

export const describeBox = async (shell) => {
  const facts = await shell.run([
    'cat /sys/class/net/eth0/address',
    'cat /etc/version',
    'cat /proc/cmdline',
    "grep -c '^tunerName' /home/hybroad/share/.DTV_frontend_config.cfg",
    "readlink /home/hybroad/share/.DTV_frontend_config.cfg",
    "ls -l /proc/[0-9]*/exe 2>/dev/null | grep -c eWindow",
    `[ -f ${INSTALL_DIR}/boot.sh ] || [ -f ${LEGACY_INSTALL_DIR}/boot.sh ] && echo installed || echo absent`,
    `[ -d ${LEGACY_INSTALL_DIR} ] && echo legacy || echo current`,
    `[ -d ${LEGACY_DATA_DIR} ] && [ ! -L ${LEGACY_DATA_DIR} ] && [ ! -e ${DATA_DIR} ] && echo legacy || echo current`,
    "ip -4 addr show eth0 | grep -o 'inet [0-9./]*' | cut -d' ' -f2 | tr '\\n' ' '",
  ].join('; echo "@@"; '))
  const [mac, version, cmdline, tuners, tunerConfig, ewindow, install, legacyHome, legacyData,
    addresses] =
    facts.output.split('@@').map((part) => part.trim())
  return {
    mac, version, cmdline,
    tuners: Number(tuners) || 0,
    tunerConfig,
    ewindowRunning: Number(ewindow) > 0,
    installed: install === 'installed',
    legacyHome: legacyHome === 'legacy',
    legacyData: legacyData === 'legacy',
    addresses: addresses.split(/\s+/).filter(Boolean),
  }
}

export const checkStorage = async (shell) => {
  const {output: blocks} = await shell.run('[ -b /dev/sda1 ] && echo present || echo missing')
  const isPartition = blocks === 'present'
  if (!isPartition && !await isWholeDisk(shell)) return {ok: false, reason: 'no-drive'}
  const device = isPartition ? '/dev/sda1' : '/dev/sda'
  const {output: mounts} = await shell.run(`grep ' ${MOUNT_POINT} ' /proc/mounts | head -1 | cut -d' ' -f3`)
  if (!mounts) {
    if (isPartition && await isUnfinished(shell)) return {ok: false, reason: 'unfinished-drive'}
    const {code} = await shell.run(`mkdir -p ${MOUNT_POINT} && mount -t xfs ${device} ${MOUNT_POINT}`)
    if (code !== 0) return {ok: false, reason: 'mount-failed', device}
  }
  const {output: df} = await shell.run(`df -k ${MOUNT_POINT} | tail -1`)
  const [, sizeKb, usedKb, freeKb] = df.trim().split(/\s+/).map(Number)
  const {output: recordings} = await shell.run(
    `ls ${MOUNT_POINT}/PVR/*.mpg 2>/dev/null | wc -l`)
  const freeGb = freeKb / 1048576
  return {
    ok: freeGb >= MIN_FREE_GB,
    reason: freeGb >= MIN_FREE_GB ? null : 'full',
    device,
    sizeGb: sizeKb / 1048576, usedGb: usedKb / 1048576, freeGb,
    oldRecordings: Number(recordings) || 0,
  }
}

export const mountDriveCommand = () => mountCommand(MOUNT_POINT)

export const checkPersistentHome = async (shell) => {
  const {output} = await shell.run(`grep ' /root ' /proc/mounts | head -1 | cut -d' ' -f3`)
  if (output !== 'ext4') return {ok: false, reason: 'not-mounted'}
  const {code} = await shell.run('touch /root/.fm-write-test && rm /root/.fm-write-test')
  return {ok: code === 0, reason: code === 0 ? null : 'read-only'}
}

const isWholeDisk = async (shell) =>
  /^WHOLE_DISK$/m.test((await shell.run(wholeDiskCommand())).output)

const isUnfinished = async (shell) =>
  /UNFINISHED/.test((await shell.run(markCommand())).output)

const parseEnvironment = (text) => Object.fromEntries(text.split('\n')
  .map((line) => line.trim())
  .filter((line) => /^[A-Z][A-Z0-9_]*=/.test(line))
  .map((line) => [line.slice(0, line.indexOf('=')), line.slice(line.indexOf('=') + 1)]))

const sameEnvironment = (a, b) => {
  const keys = new Set([...Object.keys(a), ...Object.keys(b)])
  return [...keys].every((key) => a[key] === b[key])
}
