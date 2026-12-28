import {test} from 'node:test'
import assert from 'node:assert/strict'
import {addressRows, signalRow} from '../web/status-text.js'

const group = {frequency: 557.5e6, names: 'C44', checked: true, locked: true, weak: true,
  strength: 22, checked_seconds_ago: 10}

test('a weak signal with no errors is weak and has no errors to mark', () => {
  const row = signalRow({...group, errors: 0}, 12)
  assert.equal(row.weak, true)
  assert.equal(row.hasErrors, false)
  assert.equal(row.errors, 'No errors')
})

test('a weak signal with errors marks the errors', () => {
  const row = signalRow({...group, errors: 212}, 12)
  assert.equal(row.hasErrors, true)
  assert.equal(row.errors, '212 errors in the last hour')
})

test('both addresses show, each with its type', () => {
  assert.deepEqual(addressRows({address: '192.168.1.60',
    ethernet: {address: '192.168.1.60', fixed: '192.168.1.60', uses_fixed: true},
    wifi: {address: '192.168.1.51', fixed: '', uses_fixed: false}}),
  [['Ethernet address', '192.168.1.60\u00a0· Fixed'], ['Wi-Fi address', '192.168.1.51\u00a0· Automatic']])
})

test('a fixed address that is not in use shows as Automatic or not connected', () => {
  assert.deepEqual(addressRows({address: '10.0.0.41',
    ethernet: {address: '10.0.0.41', fixed: '192.168.1.60', uses_fixed: false},
    wifi: {address: '', fixed: '192.168.1.61', uses_fixed: false}}),
  [['Ethernet address', '10.0.0.41\u00a0· Automatic'], ['Wi-Fi address', 'Not connected']])
})

test('an older freetvboxd shows one address, or none', () => {
  assert.deepEqual(addressRows({address: '192.168.1.50'}), [['Address', '192.168.1.50']])
  assert.deepEqual(addressRows({address: ''}), [])
})
