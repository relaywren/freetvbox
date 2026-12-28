import {test} from 'node:test'
import assert from 'node:assert/strict'
import {wideNeighbours} from '../src/discover.js'

const interfaces = {
  en0: [
    {family: 'IPv4', address: '192.168.50.246', netmask: '255.255.255.0', internal: false},
    {family: 'IPv4', address: '10.0.0.88', netmask: '255.0.0.0', internal: false},
  ],
  lo0: [{family: 'IPv4', address: '127.0.0.1', netmask: '255.0.0.0', internal: true}],
}

const ARP = `? (192.168.50.1) at 0:11:22:33:44:55 on en0 ifscope [ethernet]
? (10.204.236.90) at 0:c:56:5c:8b:21 on en0 ifscope [ethernet]
? (10.0.0.88) at 0:aa:bb:cc:dd:ee on en0 permanent [ethernet]
? (10.255.255.255) at ff:ff:ff:ff:ff:ff on en0 ifscope [ethernet]
? (224.0.0.251) at 1:0:5e:0:0:fb on en0 ifscope permanent [ethernet]`

test('a Service Mode box on a random 10.x address is found through the ARP table', async () => {
  assert.deepEqual(await wideNeighbours({interfaces, readArp: async () => ARP}),
    ['10.204.236.90'])
})

test('with no wide network the ARP table is not read', async () => {
  let read = false
  const narrow = {en0: [interfaces.en0[0]]}
  assert.deepEqual(await wideNeighbours({interfaces: narrow,
    readArp: async () => { read = true; return ARP }}), [])
  assert.equal(read, false)
})

test('with no ARP table, a wide network is searched near the address of the computer', async () => {
  const wide = {en0: [{family: 'IPv4', address: '10.1.7.20', netmask: '255.255.0.0', internal: false}]}
  for (const readArp of [async () => '', async () => { throw new Error('no arp') }]) {
    const hosts = await wideNeighbours({interfaces: wide, readArp})
    assert.equal(hosts.length, 253)
    assert.ok(hosts.includes('10.1.7.57') && !hosts.includes('10.1.7.20'))
  }
})
