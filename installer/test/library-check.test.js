import {test} from 'node:test'
import assert from 'node:assert/strict'
import {LIBRARY_CHECK_FILE, readLibraryCheck, runLibraryCheck} from '../src/library-check.js'

const ANSWER = ['FREETVBOXD MAKER_LIBRARY OBJECT=104204 CONFIRMED=1 MOVED=1 UNSURE=1',
  'FREETVBOXD MAKER_MISMATCH=none',
  'FREETVBOXD MAKER_PLACE NAME=window STATE=confirmed AT=236 USUAL=236',
  'FREETVBOXD MAKER_PLACE NAME=clock STATE=moved AT=260 USUAL=252',
  'FREETVBOXD MAKER_PLACE NAME=graphics STATE=lost AT=-1 USUAL=444',
  'LIBRARY_CHECK DONE=1']

const shellWith = ({output = '', uploadError, runError}) => {
  const commands = []
  return {commands, upload: async ({path}) => {
    commands.push(`upload ${path}`)
    if (uploadError) throw new Error(uploadError)
  }, run: async (command) => {
    commands.push(command)
    if (runError && command.includes('LD_LIBRARY_PATH')) throw new Error(runError)
    return {code: 0, output}
  }}
}

test('the answer gives each place', () => {
  const check = readLibraryCheck(ANSWER.join('\r\n'))
  assert.equal(check.ran, true)
  assert.equal(check.mismatch, null)
  assert.deepEqual(check.places, {window: {state: 'confirmed', at: 236, usual: 236},
    clock: {state: 'moved', at: 260, usual: 252}, graphics: {state: 'lost', at: -1, usual: 444}})
})

test('a proven mismatch is read, also when a later part stopped', () => {
  const check = readLibraryCheck('FREETVBOXD MAKER_MISMATCH=channel_facts_too_short')
  assert.equal(check.mismatch, 'channel_facts_too_short')
  assert.equal(check.ran, false)
})

const NOT_READ = [
  ['no answer', {output: ''}, /gave no answer/],
  ['a library that does not load', {output: 'LIBRARY_CHECK LOAD_FAILED=no file'}, /gave no answer/],
  ['a failed copy', {uploadError: 'no space'}, /no space/],
  ['a check that hangs', {runError: 'Timed out after 90 s'}, /Timed out/],
]

for (const [name, options, reason] of NOT_READ) {
  test(`${name} is not a mismatch`, async () => {
    const shell = shellWith(options)
    const check = await runLibraryCheck({shell, program: Buffer.from('program')})
    assert.equal(check.ran, false)
    assert.equal(check.mismatch, null)
    assert.match(check.reason, reason)
    assert.match(shell.commands.at(-1), new RegExp(`^rm -f ${LIBRARY_CHECK_FILE}`))
  })
}

test('the check stays in the temporary folder of the box', async () => {
  const shell = shellWith({output: ANSWER.join('\n')})
  await runLibraryCheck({shell, program: Buffer.from('program')})
  assert.equal(shell.commands[0], `upload ${LIBRARY_CHECK_FILE}`)
  assert.match(LIBRARY_CHECK_FILE, /^\/tmp\/[^/]+$/)
})
