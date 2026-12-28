const RUNG_ARGUMENT = '--graphics-rung='

export const createStartWatch = ({guard, rung, log, isRunning, relaunch, giveUp}) => {
  let outcome = 'waiting'

  const succeed = () => {
    if (!['waiting', 'given-up'].includes(outcome)) return
    outcome = 'good'
    guard.succeed(rung)
    log(`The window has drawn with graphics step ${rung}.`)
  }

  const fail = (reason) => {
    if (outcome !== 'waiting') return
    if (isRunning()) return log(`${reason}. A run is active, so the app stays open.`)
    const nextRung = guard.fail(rung)
    outcome = nextRung === null ? 'given-up' : 'relaunching'
    log(`${reason}. ${nextRung === null
      ? 'That was the last graphics step.'
      : `The app opens again with graphics step ${nextRung}.`}`)
    if (nextRung === null) giveUp()
    else relaunch(nextRung)
  }

  const quit = () => {
    if (outcome === 'waiting') guard.clearPending()
  }

  return {succeed, fail, quit, isWaiting: () => outcome === 'waiting', isGood: () => outcome === 'good'}
}

export const relaunchArgs = ({argv, rung}) =>
  [...argv.slice(1).filter((arg) => !arg.startsWith(RUNG_ARGUMENT)), `${RUNG_ARGUMENT}${rung}`]

export const relaunchedRung = ({argv, maxRung}) => {
  const text = argv.find((arg) => arg.startsWith(RUNG_ARGUMENT))?.slice(RUNG_ARGUMENT.length)
  return /^\d$/.test(text ?? '') ? Math.min(maxRung, Number(text)) : null
}

export const isOneColour = (bitmap) => {
  if (bitmap.length < 8) return false
  for (let at = 4; at < bitmap.length; at++) {
    if (bitmap[at] !== bitmap[at % 4]) return false
  }
  return true
}
