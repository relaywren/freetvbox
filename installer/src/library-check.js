export const LIBRARY_CHECK_FILE = '/tmp/freetvbox-library-check'

export const runLibraryCheck = async ({shell, program}) => {
  if (!program) return notRun('the installer has no library check')
  try {
    await shell.upload({data: program, path: LIBRARY_CHECK_FILE, mode: '755'})
    const {output} = await shell.run(libraryCheckCommand(), {timeoutMs: RUN_MS})
    return readLibraryCheck(output)
  } catch (error) {
    return notRun(error.message)
  } finally {
    await shell.run(`rm -f ${LIBRARY_CHECK_FILE} ${LIBRARY_CHECK_FILE}.part`).catch(() => null)
  }
}

export const libraryCheckCommand = () => 'LD_LIBRARY_PATH=/lib:/usr/lib:/home/hybroad/lib ' +
  `${LIBRARY_CHECK_FILE} 2>/dev/null | grep -E "^(FREETVBOXD MAKER_|LIBRARY_CHECK )"`

export const readLibraryCheck = (output) => {
  const lines = output.split('\n').map((line) => line.trim()).filter((line) => OUR_LINE.test(line))
  const valueOf = (pattern) => lines.map((line) => pattern.exec(line)?.[1]).find(Boolean)
  const places = lines.map((line) => PLACE.exec(line)?.groups).filter(Boolean)
  const mismatch = valueOf(/^FREETVBOXD MAKER_MISMATCH=(\w+)$/)
  const isDone = valueOf(/^LIBRARY_CHECK DONE=(\d)$/) === '1'
  if (!mismatch) return {...notRun('the library check gave no answer'), lines}
  return {
    ran: isDone,
    reason: isDone ? null : 'the library check did not finish',
    mismatch: mismatch === 'none' ? null : mismatch,
    places: Object.fromEntries(places.map(({name, state, at, usual}) =>
      [name, {state, at: Number(at), usual: Number(usual)}])),
    lines,
  }
}

const RUN_MS = 90000
const OUR_LINE = /^(FREETVBOXD MAKER_|LIBRARY_CHECK )/
const PLACE = new RegExp('^FREETVBOXD MAKER_PLACE NAME=(?<name>\\w+) STATE=(?<state>\\w+) ' +
  'AT=(?<at>-?\\d+) USUAL=(?<usual>\\d+)$')

const notRun = (reason) => ({ran: false, reason, mismatch: null, places: {}, lines: []})
