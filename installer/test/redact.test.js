import {test} from 'node:test'
import assert from 'node:assert/strict'
import {redactSecrets} from '../src/redact.js'
import {enableFeatureMarkers} from '../src/install.js'

test('masks Wi-Fi keys written as name=value', () => {
  assert.equal(redactSecrets('ssid=Home\npsk=hunter2\npasswd=abc def'),
    'ssid=Home\npsk=********\npasswd=******** def')
})

test('masks keys passed to the wl tool', () => {
  assert.equal(redactSecrets('wl -i wlan0 set_pmk "my secret"'), 'wl -i wlan0 set_pmk ********')
})

test('masks nested report values and keeps other fields', () => {
  assert.deepEqual(redactSecrets({host: '192.168.1.60', logs: ['psk=x'], count: 3}),
    {host: '192.168.1.60', logs: ['psk=********'], count: 3})
})

test('masks a whole MAC address and the box name made from it', () => {
  assert.equal(redactSecrets('eth0 02:00:5E:10:20:3a up'), 'eth0 ******** up')
  assert.equal(redactSecrets('box 02-00-5e-10-20-3a'), 'box ********')
  assert.equal(redactSecrets('box 02005e10203a end'), 'box ******** end')
  assert.equal(redactSecrets('HOSTNAME freetvbox-203a'), 'HOSTNAME freetvbox-****')
  assert.equal(redactSecrets('17:50:00.258 freetvbox-games started'),
    '17:50:00.258 freetvbox-games started')
  assert.equal(redactSecrets('0123456789abcdef0123456789abcdef'), '0123456789abcdef0123456789abcdef')
})

test('masks quoted and JSON passwords', () => {
  assert.equal(redactSecrets('psk="my long secret" x'), 'psk=******** x')
  assert.equal(redactSecrets('{"password":"a \\"b\\" c","n":1}'), '{"password":"********","n":1}')
  assert.equal(redactSecrets('{"wifi_psk": "abc"}'), '{"wifi_psk": "********"}')
  assert.equal(redactSecrets('psk: abc'), 'psk: ********')
  assert.deepEqual(redactSecrets({rootPassword: 'abc', mac: 'x'}),
    {rootPassword: '********', mac: '********'})
})

test('masks serial numbers in text and in fields', () => {
  assert.equal(redactSecrets('SERIALNO=ABC123 next'), 'SERIALNO=******** next')
  assert.deepEqual(redactSecrets({SERIAL: 'ABC123', ETHADDR: '02005E102030', TUNERS: 4}),
    {SERIAL: '********', ETHADDR: '********', TUNERS: 4})
})

test('masks public addresses and keeps home addresses and versions', () => {
  assert.equal(redactSecrets('from 203.0.113.9 to 192.168.1.60 and 10.1.2.3'),
    'from ******** to 192.168.1.60 and 10.1.2.3')
  for (const address of ['2001:db8:1:2::9', 'fe80::200:5eff:fe10:203a', 'fe80::1%eth0', 'fd12::1',
    '2001:db8:1:2:3:4:5:6', '::1']) {
    assert.equal(redactSecrets(`home ${address} end`), 'home ******** end')
  }
  assert.equal(redactSecrets('FALLBACK 169.254.32.58 added'), 'FALLBACK ******** added')
  assert.equal(redactSecrets('Version 1.0.1832, BOLT 1.29.2685'),
    'Version 1.0.1832, BOLT 1.29.2685')
})

test('feature markers clear a stale Wi-Fi attempt and turn Wi-Fi on', () => {
  const command = enableFeatureMarkers({dataDir: '/tmp/sda1/freetvbox'})
  assert.match(command, /touch \/tmp\/sda1\/freetvbox\/display\.enabled/)
  assert.match(command, /\/tmp\/sda1\/freetvbox\/freetvbox-web\.enabled/)
  assert.match(command, /rm -f \/tmp\/sda1\/freetvbox\/wifi\.attempt; touch \/tmp\/sda1\/freetvbox\/wifi\.enabled/)
})
