export const boxLogLines = (output) => output.split('\n')
  .map((line) => line.trim())
  .map((line) => WHOLE.test(line) || ASSERT.test(line) ? line : nameOnly(line))
  .filter((line, index, lines) => line && !(line.endsWith(' …') && line === lines[index - 1]))

export const scriptLines = (output) => output.split('\n')
  .map((line) => line.trim())
  .filter((line) => SCRIPT_LINE.test(line))

const WHOLE = new RegExp('^FREETVBOXD (' + [
  'MAKER_[A-Z_]+', 'FEATURE_OFF', 'START_SETTING', 'BOARD_INIT', 'PLATFORM_INIT', 'PLAYER_START',
  'DISPLAY_START', 'FRONTEND_INIT', 'TUNER', 'TUNER_LAYOUT', 'TUNER_WORDS', 'TUNER_WAKE',
  'TUNE_FAILED', 'TUNE_REFUSED', 'PARSER_BAND', 'PARSER_ERROR', 'RECPUMP_[A-Z_]+', 'STALL',
  'CALLBACK', 'VSYNC', 'EXIT', 'BOOT_CAUSE', 'CHIP_WATCHDOG', 'LVGL_ASSERT',
  'CRASH',
  'INPUT (ODD_EVENT|RESULT|NOT_TRANSLATED|FETCH_KEYMAP|LAYOUT)', 'UI (LAYER|SCREEN|FRAMEBUFFERS?|PRESENT)',
  'PLAYER (DOLBY|SURROUND_SOUND|START|STALLED|RESCUE|RECORDING_TRACKS|TEMPO_ALLOWED|MOTION|' +
    'LIVE_[A-Z]+|RESTARTED_HERE)',
].join('|') + ')([ =]|$)')
const ASSERT = /^!!! Assert at [\w./-]+:\d+$/
const SCRIPT_LINE = new RegExp('^(BOOT_HOOK|STAGE|DISK|PENDING|STOP:|STARTED|ALPINE|TELNET|' +
  'DHCP|UNINSTALL|DISK_SCREEN|\\d{4}-\\d\\d-\\d\\d \\d\\d:\\d\\d:\\d\\d WATCHDOG)( |:|$)')

const nameOnly = (line) => {
  const name = /^FREETVBOXD ([A-Z_]+)([ =]|$)/.exec(line)?.[1]
  return name ? `FREETVBOXD ${name} …` : ''
}
