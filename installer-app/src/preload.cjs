const {contextBridge, ipcRenderer} = require('electron')

const invoke = (channel) => (args) => ipcRenderer.invoke(channel, args)

const subscribe = (channel) => (listener) => {
  const handler = (_event, payload) => listener(payload)
  ipcRenderer.on(channel, handler)
  return () => ipcRenderer.removeListener(channel, handler)
}

contextBridge.exposeInMainWorld('freetvbox', {
  appInfo: invoke('app:info'),
  windowDrawn: invoke('window:drawn'),
  findBoxes: invoke('boxes:find'),
  connectToBox: invoke('boxes:connect'),
  hasNearbyBox: invoke('boxes:nearby'),
  leftoverAddress: invoke('address:leftover'),
  reachBox: invoke('boxes:reach'),
  findHiddenBoxes: invoke('boxes:find-hidden'),
  cancelReach: invoke('boxes:cancel-reach'),
  checkBox: invoke('box:check'),
  readFacts: invoke('box:facts'),
  goBackToFetch: invoke('box:fetch'),
  cleanUpReturned: invoke('boxes:returned'),
  chooseBackup: invoke('backup:choose'),
  deleteKept: invoke('kept:delete'),
  startRun: invoke('run:start'),
  stopWaiting: invoke('run:stop-waiting'),
  answerPrompt: invoke('prompt:answer'),
  copyDetails: invoke('details:copy'),
  postOnGithub: invoke('log:post'),
  note: invoke('log:note'),
  openLink: invoke('link:open'),
  quit: invoke('app:quit'),
  onRunEvent: subscribe('run:event')
})
