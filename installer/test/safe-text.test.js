import {test} from 'node:test'
import assert from 'node:assert/strict'
import {describeError, redact, withoutSecrets} from '../src/safe-text.js'

const WINDOWS_PERSON = {home: 'C:\\Users\\jo smith', name: 'jo smith'}
const clean = (text, person = WINDOWS_PERSON) => redact({text, person})

test('the log has no home folder and no user name', () => {
  assert.equal(clean('C:\\Users\\jo smith\\AppData\\main.mjs'), '~\\AppData\\main.mjs')
  assert.equal(clean('file:///C:/Users/jo%20smith/app/main.mjs:3:1'), 'file:///~/app/main.mjs:3:1')
  assert.equal(clean('c:\\users\\JOSMIT~1\\Temp'), '~\\Temp')
  assert.equal(clean('EPERM for jo smith.'), 'EPERM for <user>.')
  assert.equal(clean('/Users/sam/x and /home/sam/y', {home: '/Users/sam', name: 'sam'}), '~/x and ~/y')
})

test('the log has no name of the computer, on its own or in a longer name', () => {
  const person = {home: '/Users/sam', name: 'sam', computer: 'Lounge-iMac'}
  assert.equal(clean('Paired with lounge-imac.local for sam', person),
    'Paired with <computer>.local for <user>')
})

test('the log has no address of a box and no MAC', () => {
  assert.equal(clean('connect 192.168.1.20:22 to fe80::1c2:3ff:fe4:5%en0'),
    'connect <address>:22 to <address>')
  assert.equal(clean('00:1A:2b:3c:4d:5e and 00-1a-2b-3c-4d-5e'), '<mac> and <mac>')
})

test('versions, drivers and times stay in the log', () => {
  const text = 'version 0.133.0 on win32 (10.0.19045), Electron 44.10.2, driver 32.0.15.9636 at 08:20:57'
  assert.equal(clean(text), text)
})

test('an error is logged by its name, code and place, with no message', () => {
  const error = Object.assign(new TypeError('password hunter2'), {code: 'E_TEST'})
  assert.match(describeError(error), /^TypeError E_TEST\n\s+at /)
  assert.doesNotMatch(describeError(error), /hunter2/)
  assert.doesNotMatch(describeError('hunter2'), /hunter2/)
})

test('the place of an error has no folder', () => {
  const error = new Error('x')
  error.stack = ['Error: x', '    at work (file:///Users/jo/app/dist/main.mjs:3:14)',
    '    at C:\\Users\\jo smith\\app\\main.mjs:5:1', '    at node:net:1:2'].join('\n')
  assert.equal(describeError(error),
    'Error\n    at work main.mjs:3:14\n    at main.mjs:5:1\n    at net:1:2'.replace('net:1:2', 'node:net:1:2'))
})

test('a stop has no serial number, no path of this computer and no name of a backup file', () => {
  assert.equal(withoutSecrets('No reply. serial: ABC123'), 'No reply. serial: ********')
  assert.equal(withoutSecrets("EACCES: permission denied, open '/Users/jo/My box/a.txt'"),
    "EACCES: permission denied, open '<path>'")
  assert.equal(withoutSecrets('open C:\\Users\\jo smith\\a.txt'), 'open <path>')
  assert.equal(withoutSecrets('The backup file from last time can\'t be read: `mum.json`.'),
    'The backup file from last time can\'t be read: a backup file.')
  assert.equal(withoutSecrets('Restore the settings from Jo and Sam.json'),
    'Restore the settings from a backup file')
  assert.equal(withoutSecrets('No space on /tmp/sda1/freetvbox'), 'No space on /tmp/sda1/freetvbox')
})
