import fs from 'node:fs/promises'
import path from 'node:path'
import {DATA_DIR, INSTALL_DIR} from './box.js'
import {boxLogLines, scriptLines} from './log-lines.js'
import {redactSecrets} from './redact.js'
import {STATE_ROOT} from './state.js'

export const REPORT_DIRECTORY = path.join(STATE_ROOT, 'reports')

export const makeFailureReport = async ({shell, fingerprint, failedPart, reason, parts = []}) =>
  redactSecrets({
    made: new Date().toISOString(),
    failedPart,
    reason,
    parts,
    ...fingerprint,
    box: shell ? await readBoxDetails(shell) : 'The box could not be reached.',
  })

export const saveFailureReport = async ({report, directory = REPORT_DIRECTORY}) => {
  const version = String(report.identity?.factoryVersion ?? 'unknown').replace(/[^\w.]/g, '')
  const time = report.made.slice(0, 19).replace(/\D/g, '')
  await fs.mkdir(directory, {recursive: true, mode: 0o700})
  const file = path.join(directory, `freetvbox-report-${version}-${time}.json`)
  await fs.writeFile(file, `${JSON.stringify(report, null, 2)}\n`, {mode: 0o600})
  return file
}

export const readBoxDetails = async (shell) => {
  const details = {}
  for (const [name, {command, lines = linesOf}] of Object.entries(DETAILS)) {
    details[name] = await shell.run(command, {timeoutMs: DETAIL_MS})
      .then(({output}) => lines(output), (error) => [`Not read: ${error.message}`])
  }
  return details
}

const DETAIL_MS = 30000
const LOG = `${DATA_DIR}/freetvboxd.log`
const TUNER_CONFIG = '/home/hybroad/share/.DTV_frontend_config.cfg'
const FOUND_LINES = 'MAKER_|FEATURE_OFF|START_SETTING|BOARD_INIT|PLATFORM_INIT|PLAYER_START|' +
  'DISPLAY_START|MAKER_START|FRONTEND_INIT|TUNER|TUNE_|VSYNC|FRAMEBUFFERS|DOLBY|SURROUND_SOUND|INPUT |CRASH '

const BUTTON_PRESS = 'FREETVBOXD KEY CODE=(digit|[0-9a-f]+ RAW=1[0e][0-9a-f]{6}) KIND=[0-9] '

export const remoteCommand = () => `echo "Button presses: $(grep -acE '${BUTTON_PRESS}' ${LOG} ` +
  `2>/dev/null)"; grep -a 'FREETVBOXD INPUT ' ${LOG} 2>/dev/null | head -20`

const DETAILS = {
  libraries: {command: 'md5sum /home/hybroad/lib/*.so* /home/hybroad/lib/*.ko 2>/dev/null'},
  versions: {command: 'cat /etc/version; uname -r; strings -n 6 /home/hybroad/lib/libzebra.so | ' +
    "grep -m3 -E '^[0-9]+[.][0-9]+[.][0-9]{3,5}$'"},
  drive: {command: "grep ' sd' /proc/partitions; readlink /sys/block/sda; grep '^/dev/sd' /proc/mounts"},
  tunerSettings: {command: `readlink ${TUNER_CONFIG}; grep -E ` +
    `'^(tunerName|tunerTag|I2Cport|inputBand|parserBand|DemodulatorAdd|TunerAdd)=' ${TUNER_CONFIG}`},
  found: {command: `grep -aE '${FOUND_LINES}' ${LOG} 2>/dev/null | sort -u | head -300`,
    lines: (output) => boxLogLines(output).filter((line) => !line.endsWith(' …'))},
  remote: {command: remoteCommand()},
  keymaps: {command: 'ls /home/hybroad/share/keymap 2>/dev/null'},
  lastLines: {command: `tail -n 1500 ${LOG} 2>/dev/null`,
    lines: (output) => boxLogLines(output).slice(-150)},
  earlierLines: {command: `tail -n 600 ${DATA_DIR}/freetvboxd.previous.log 2>/dev/null`,
    lines: (output) => boxLogLines(output).slice(-60)},
  olderLines: {command: `tail -n 600 ${DATA_DIR}/freetvboxd.older.log 2>/dev/null`,
    lines: (output) => boxLogLines(output).slice(-60)},
  bootLog: {command: `tail -n 60 ${INSTALL_DIR}/boot.log 2>/dev/null`, lines: scriptLines},
  watchdogLog: {command: `tail -n 40 ${DATA_DIR}/watchdog.log 2>/dev/null`, lines: scriptLines},
}

const linesOf = (output) => output.split('\n').map((line) => line.trimEnd()).filter(Boolean)
