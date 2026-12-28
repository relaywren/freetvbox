import {after, test} from 'node:test'
import assert from 'node:assert/strict'
import {spawnSync} from 'node:child_process'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {fileURLToPath} from 'node:url'

const CLI = fileURLToPath(new URL('../bin/freetvbox.js', import.meta.url))

const home = fs.mkdtempSync(path.join(os.tmpdir(), 'freetvbox-options-'))
after(() => fs.rmSync(home, {recursive: true, force: true}))

const runCli = (...args) => spawnSync(process.execPath, [CLI, ...args],
  {encoding: 'utf8', timeout: 10000, env: {...process.env, NO_COLOR: '1',
    FREETVBOX_HOME: home}})

test('restore with --purge stops before it connects and names the removed option', () => {
  const result = runCli('restore', '192.0.2.1', '--purge')
  assert.equal(result.status, 1)
  const output = result.stdout + result.stderr
  assert.match(output, /The --purge option was removed\./)
  assert.match(output, /freetvbox uninstall <address>" instead/)
  assert.doesNotMatch(output, /Connect to the box/)
})

test('--purge=true is rejected the same way', () => {
  const result = runCli('restore', '192.0.2.1', '--purge=true')
  assert.equal(result.status, 1)
  assert.match(result.stdout + result.stderr, /The --purge option was removed\./)
})

test('the help text no longer offers --purge', () => {
  const result = runCli('--help')
  assert.equal(result.status, 0)
  assert.doesNotMatch(result.stdout, /purge/)
})

for (const [args, problem] of [
  [['--version'], /There is no option --version\./],
  [['find', '-x'], /There is no option -x\./],
  [['install', '--region'], /The option --region is not used that way\./],
  [['install', '--yes=no'], /The option --yes is not used that way\./],
]) {
  test(`"${args.join(' ')}" gets a plain message with no stack trace`, () => {
    const result = runCli(...args)
    const output = result.stdout + result.stderr
    assert.equal(result.status, 1)
    assert.match(output, problem)
    assert.match(output, /freetvbox --help/)
    assert.doesNotMatch(output, /ERR_PARSE_ARGS|node:internal|positional/)
  })
}
