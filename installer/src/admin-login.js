import {DATA_DIR} from './box.js'
import {loadBoxState, saveBoxState} from './state.js'
import {withAdvice} from './ui.js'

export const ADMIN_PASSWORD_FILE = `${DATA_DIR}/tvheadend-admin.password`

export const readAdminPassword = async ({shell, seconds = 0, pauseMs = 2000}) => {
  const deadline = Date.now() + seconds * 1000
  for (;;) {
    const {output} = await shell.run(`cat ${ADMIN_PASSWORD_FILE} 2>/dev/null`)
    const password = passwordIn(output)
    if (password || Date.now() >= deadline) return password
    await sleep(pauseMs)
  }
}

export const LOGIN_FROM_BOX = 'the password file on the box'
export const LOGIN_FROM_COMPUTER = 'the copy saved on this computer'

export const boxAdminPassword = async (options) => (await boxAdminLogin(options)).password

export const boxAdminLogin = async ({shell, mac, seconds = 0, pauseMs}) => {
  const fromBox = await readAdminPassword({shell, seconds, pauseMs})
  const saved = await loadBoxState(mac) || {}
  if (fromBox) {
    if (saved.tvheadendPassword !== fromBox) {
      await saveBoxState({mac, state: {...saved, mac, tvheadendPassword: fromBox}})
    }
    return {password: fromBox, loginSource: LOGIN_FROM_BOX}
  }
  if (saved.tvheadendPassword) {
    return {password: saved.tvheadendPassword, loginSource: LOGIN_FROM_COMPUTER}
  }
  throw withAdvice(new Error('The box has no TVHeadend login yet.'),
    'Run "freetvbox install" from this computer to update the box, then try again.')
}

export const passwordIn = (output = '') => {
  const line = output.split('\n').map((text) => text.trim()).find(Boolean) || ''
  return /^\S{8,}$/.test(line) ? line : null
}

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))
