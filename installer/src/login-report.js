import {ADMIN_PASSWORD_FILE} from './admin-login.js'
import {DATA_DIR} from './box.js'
import {redactSecrets} from './redact.js'

const ALPINE_DIR = `${DATA_DIR}/alpine`
const TVHEADEND_DIR = `${ALPINE_DIR}/var/lib/tvheadend`
const REPORT_TIMEOUT_MS = 30000
const MEANINGS = {
  401: 'The login failed before TVHeadend checked the password (HTTP 401).',
  403: 'TVHeadend did not accept the password, the rights or the network address (HTTP 403).',
}

export const showLoginReport = async ({error, shell, ui}) => {
  const refusal = refusalIn(error)
  if (!refusal || !shell) return
  const output = await shell.run(loginReportCommand(), {timeoutMs: REPORT_TIMEOUT_MS})
    .then((reply) => reply.output, () => 'The box gave no login details.')
  ui.info(redactSecrets(['TVHeadend login report:', MEANINGS[refusal.status],
    `Login read from: ${refusal.loginSource || 'unknown'}`,
    `Same login challenge twice: ${refusal.challengeRepeated ? 'yes' : 'no'}`,
    `Installer program: ${runtimeName()}`, output].join('\n')))
}

export const loginReportCommand = () => [
  'echo "Box time: $(date \'+%F %T\'), $(cut -d. -f1 /proc/uptime) s after the start"',
  'for pid in $(pidof tvheadend); do echo "TVHeadend $pid started ' +
    '$(($(cut -d" " -f22 /proc/$pid/stat) / 100)) s after the start of the box"; done',
  `echo "Password file: $(ls -l ${ADMIN_PASSWORD_FILE} 2>&1)"`,
  `echo "Unconfirmed password: $([ -f ${DATA_DIR}/tvheadend-admin.new ] && echo yes || echo no)"`,
  `echo "Login from the box itself: HTTP $(${loginCheck()})"`,
  `tail -n 5 ${TVHEADEND_DIR}/exits.log ${TVHEADEND_DIR}/program.log 2>/dev/null`,
  `grep TVHEADEND_LOGINS ${DATA_DIR}/freetvboxd.log 2>/dev/null | tail -n 15`,
  `grep tvheadend ${DATA_DIR}/watchdog.log 2>/dev/null | tail -n 10`,
].join('; ')

const loginCheck = () => `printf 'user = "admin:%s"\\n' "$(cat ${ADMIN_PASSWORD_FILE})" | ` +
  `/sbin/chroot ${ALPINE_DIR} /usr/bin/curl -s -o /dev/null -w '%{http_code}' --max-time 10 ` +
  '--digest -K - "http://$(cut -d/ -f1 /tmp/freetvbox-lan-address):9981/api/config/load"'

const refusalIn = (error) => [error, error?.cause].find((entry) => MEANINGS[entry?.status])

const runtimeName = () => process.versions.bun
  ? `Bun ${process.versions.bun}`
  : `Node ${process.versions.node}`
