import {reachFailure} from './reach-words.js'
import {isMac} from './state.js'

const LEASE_SCRIPT_PATH = '/tmp/freetvbox-lease.sh'
const LEASE = /FREETVBOX_LEASE (\d{1,3}(?:\.\d{1,3}){3})\/\d+/

export const LEASE_SCRIPT = `#!/bin/sh
case "$1" in bound|renew) ;; *) exit 0 ;; esac
ip addr add "$ip/\${mask:-24}" dev "$interface" 2>/dev/null
echo "FREETVBOX_LEASE $ip/\${mask:-24}"
`

export const giveHomeAddress = (access) => withShell({...access,
  work: async (shell) => {
    await shell.upload({data: Buffer.from(LEASE_SCRIPT), path: LEASE_SCRIPT_PATH, mode: '755'})
    const {output} = await shell.run(
      `udhcpc -i eth0 -n -q -t 5 -T 2 -s ${LEASE_SCRIPT_PATH} 2>&1; rm -f ${LEASE_SCRIPT_PATH}`,
      {timeoutMs: 30000})
    const home = LEASE.exec(output)?.[1]
    if (home) return home
    throw reachFailure({reason: /no lease/i.test(output) ? 'no-lease' : 'not-moved'})
  }})

export const readBoxMac = (access) => withShell({...access,
  work: async (shell) => {
    const {output} = await shell.run('cat /sys/class/net/eth0/address', {timeoutMs: 10000})
    const mac = output.trim().toLowerCase()
    return isMac(mac) ? mac : null
  }})

const withShell = async ({host, connect, signal, work}) => {
  const shell = await connect({host})
  if (signal?.aborted) shell.cut()
  signal?.addEventListener('abort', () => shell.cut(), {once: true})
  try {
    return await work(shell)
  } finally {
    shell.close?.()
  }
}
