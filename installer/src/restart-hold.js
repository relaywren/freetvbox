import {DATA_DIR, INSTALL_DIR} from './box.js'
import {withAdvice} from './ui.js'

export const STOP_FILE = '/tmp/freetvbox-watchdog/stop'

export const holdRestarts = async ({shell, seconds = 300, pauseMs = 5000, onWait = () => {}}) => {
  const deadline = Date.now() + seconds * 1000
  for (let tries = 1; ; tries += 1) {
    const {output} = await shell.run(holdCommand()).catch(() => ({output: ''}))
    if (/^HELD$/m.test(output)) return
    if (Date.now() >= deadline) throw keepsRestarting()
    if (tries === 1) onWait()
    await sleep(pauseMs)
  }
}

export const allowRestarts = async ({shell}) => {
  await shell.run(allowCommand(), {timeoutMs: ALLOW_MS}).catch(() => null)
}

export const holdCommand = () => `mkdir -p ${STOP_FILE.replace(/\/stop$/, '')}; echo installer > ` +
  `${STOP_FILE}; sleep ${SETTLE_SECONDS}; state=HELD; for folder in /proc/[0-9]*; do ` +
  'case "$(tr "\\000" " " < $folder/cmdline 2>/dev/null)" in ' +
  `"sh ${UPDATE_SCRIPT} watch"*) kill -9 \${folder#/proc/} ;; ` +
  `"sh ${UPDATE_SCRIPT} apply"*|"sh ${UPDATE_SCRIPT} clean-reboot"*|` +
  `"sh ${UPDATE_SCRIPT} revert"*|` +
  '"sh -c sleep 90"*) state=RESTARTING ;; esac; ' +
  `done 2>/dev/null; [ -f ${STOP_FILE} ] && echo $state`

export const allowCommand = () => `rm -f ${STOP_FILE}; ` +
  `setsid sh ${UPDATE_SCRIPT} clean-reboot installer </dev/null >/dev/null 2>&1 &`

export const forgetTrialCommand = () => `rm -f ${inState(['trial'])}; sync; rm -f ` +
  `${inState(['attempts', 'rollback-pending', 'trial-files', 'trial-manifest.json',
    'trial-manifest.sig', 'baseline'])}; sync`

export const forgetOldVersionCommand = () => `rm -rf ${DATA_DIR}/update/previous; sync; rm -f ` +
  `${INSTALL_DIR}/watchdog-reboots ${INSTALL_DIR}/watchdog-hang-reboots ` +
  `${inState(['unsettled-boots', 'notice', 'failed', 'failures'])}; sync`

const UPDATE_SCRIPT = `${INSTALL_DIR}/update.sh`
const SETTLE_SECONDS = 2
const ALLOW_MS = 15000

const inState = (names) => names.map((name) => `${INSTALL_DIR}/update/${name}`).join(' ')

const keepsRestarting = () => withAdvice(new Error('The box keeps restarting, so the installer ' +
  'couldn\'t start. Nothing was changed.'), 'Switch the box off and on at the wall. Wait 2 ' +
  'minutes, then run install again.')

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))
