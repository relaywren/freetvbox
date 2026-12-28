import {NO_RUN_LOG} from './run-log.js'
import {addressFromLastTime, plainWords, reachFailure, stayedAddress} from './reach-words.js'

export const askInTerminal = ({ui, question}) => {
  ui.title(question.title)
  linesOf(question.detail).forEach((line) => ui.info(line))
  return saysYes(ui)
}

export const tellLeftover = async ({ui, note}) => {
  const address = await note.leftover()
  if (!address) return
  ui.info(lineOf(addressFromLastTime({address, platform: process.platform})))
}

export const warnStayed = (ui) => ui.warn(lineOf(stayedAddress(process.platform)))

export const inPlainWords = (error) => {
  if (error.advice) error.advice = plainWords(error.advice)
  error.message = plainWords(error.message)
  return error
}

export const runLogged = ({ui, name, work, isTraced = true}) => {
  const {run, write} = isTraced && ui.runLog ? ui.runLog : NO_RUN_LOG
  return run({name, isLast: false, work: () => work(write)})
}

export const tellLogFile = (ui) => {
  const file = ui.runLog?.file()
  if (file) ui.info(`To ask for help, send this file: ${file}`)
}

export const linesOf = (text, width = 74) => text.split(' ').reduce((lines, word) => {
  const longer = `${lines.at(-1)} ${word}`.trim()
  return longer.length > width ? [...lines, word] : [...lines.slice(0, -1), longer]
}, [''])

export const saysYes = async (ui) => {
  if (!ui.interactive()) return ui.confirm('Continue?')
  const answer = await ui.ask('Continue? (Y/n) ').catch((error) => {
    if (error.code === 'no-answer') return 'no'
    throw error
  })
  return /^(y(es)?)?$/i.test(answer ?? 'no')
}

export const stopOnCtrlC = () => {
  const state = {isStopped: false}
  let onStop
  const stopped = new Promise((_resolve, reject) => {
    onStop = () => {
      state.isStopped = true
      reject(reachFailure({reason: 'stopped'}))
    }
  })
  stopped.catch(() => {})
  process.on('SIGINT', onStop)
  return {stopped, isStopped: () => state.isStopped,
    close: () => process.off('SIGINT', onStop)}
}

const lineOf = ({message, advice}) => plainWords(`${message} ${advice}`)
