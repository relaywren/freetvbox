import {test} from 'node:test'
import assert from 'node:assert/strict'
import {boxMacsIn, boxMacsNear, everyAddress, isUsedByAnother, listedAddresses, networkCards} from '../src/reach-network.js'

const ipv4 = (address) => [{family: 'IPv4', address, netmask: '255.255.255.0', internal: false}]

test('Mac: only real cards, the one with the internet first', async () => {
  const interfaces = {lo0: ipv4('127.0.0.1'), en7: ipv4('169.254.3.4'), en0: ipv4('192.168.1.20'),
    utun4: ipv4('10.8.0.2'), bridge100: ipv4('192.168.139.3')}
  const run = async () => '   route to: default\n    gateway: 192.168.1.1\n  interface: en0\n'
  const cards = await networkCards({platform: 'darwin', interfaces, run})
  assert.deepEqual(cards.map(({id}) => id), ['en0', 'en7'])
})

test('Mac: a VPN as the main route leaves the real cards', async () => {
  const cards = await networkCards({platform: 'darwin', interfaces: {en0: ipv4('192.168.1.20'),
    utun4: ipv4('10.8.0.2')}, run: async () => '  interface: utun4\n'})
  assert.deepEqual(cards, [{id: 'en0', name: 'en0', isMain: false}])
})

test('Linux: container, bridge and VPN cards are left out', async () => {
  const interfaces = {docker0: ipv4('172.17.0.1'), 'br-1a2b': ipv4('172.18.0.1'),
    tailscale0: ipv4('100.64.0.2'), eth0: ipv4('192.168.1.8'), wlp2s0: ipv4('192.168.1.9')}
  const readRoutes = async () => 'Iface\tDestination\tGateway\tFlags\tRefCnt\tUse\tMetric\tMask\n' +
    'eth0\t00000000\t0101A8C0\t0003\t0\t0\t700\t00000000\n' +
    'wlp2s0\t00000000\t0101A8C0\t0003\t0\t0\t600\t00000000\n' +
    'eth0\t0001A8C0\t00000000\t0001\t0\t0\t100\t00FFFFFF\n'
  const cards = await networkCards({platform: 'linux', interfaces, readRoutes})
  assert.deepEqual(cards.map(({id}) => id), ['wlp2s0', 'eth0'])
})

test('Windows: cards are numbers, with VPN and virtual cards left out', async () => {
  const line = (...parts) => ['CARD', ...parts].join('\t')
  const text = [line(12, 'Wireless80211', 'True', 'WLAN – Büro', 'Intel(R) Wi-Fi 6 AX201'),
    line(7, 'Ethernet', 'False', 'Ethernet 2', 'Realtek PCIe GbE Family Controller'),
    line(33, 'Ethernet', 'False', 'vEthernet (Default Switch)', 'Hyper-V Virtual Ethernet Adapter'),
    line(21, 'Ethernet', 'True', 'Ethernet 5', 'TAP-Windows Adapter V9'),
    line(9, 'Ethernet', 'False', 'Bluetooth Network Connection', 'Bluetooth Device'),
    line(44, 'Tunnel', 'True', 'Tailscale', 'Tailscale Tunnel')].join('\r\n')
  const cards = await networkCards({platform: 'win32', run: async () => text})
  assert.deepEqual(cards.map(({id, name}) => [id, name]), [['12', 'WLAN – Büro'], ['7', 'Ethernet 2']])
  const bridged = await networkCards({platform: 'win32', run: async () =>
    line(33, 'Ethernet', 'True', 'vEthernet (External)', 'Hyper-V Virtual Ethernet Adapter #2')})
  assert.equal(bridged[0].id, '33')
})

test('a box is known by its MAC in each form that the systems print', () => {
  assert.deepEqual(boxMacsIn('16 bytes from fe80::e56:5cff:fe00:1a2b%en7, icmp_seq=0'),
    ['0c:56:5c:00:1a:2b'])
  assert.deepEqual(boxMacsIn('fe80::1   0C-56-5C-8B-21-D4  Reachable'), ['0c:56:5c:8b:21:d4'])
  assert.deepEqual(boxMacsIn('? (10.1.2.3) at 0:c:56:5c:8b:21 on en0'), [])
  assert.deepEqual(boxMacsIn('? (10.1.2.3) at c:56:5c:8b:21:4 on en0'), ['0c:56:5c:8b:21:04'])
  assert.deepEqual(boxMacsIn('64 bytes from fe80::1c2f:3aff:fe44:5566%eth0'), [])
  assert.deepEqual(boxMacsIn('Request timed out.'), [])
})

test('an address is in use when a device answers there, also with no neighbour table', async () => {
  const isUsed = (answer, table) => isUsedByAnother({host: '10.0.0.88', knock: async () => answer,
    readNeighbours: async () => table})
  assert.equal(await isUsed('refused', ''), true)
  assert.equal(await isUsed('open', ''), true)
  assert.equal(await isUsed('silent', ''), false)
  assert.equal(await isUsed('refused', '? (192.168.1.1) at b0:e4:d5:1:2:3 on en0'), false)
  assert.equal(await isUsed('silent', '? (10.0.0.88) at b0:e4:d5:84:62:95 on en0'), true)
})

test('Windows asks the neighbour list of the same card after the ping', async () => {
  const calls = []
  const run = async (file, args) => {
    calls.push(`${file.split('\\').pop()} ${args.join(' ')}`)
    return file.endsWith('netsh.exe') ? 'fe80::e56:5cff:fe00:1a2b  0c-56-5c-00-1a-2b  Stale' : ''
  }
  assert.deepEqual(await boxMacsNear({card: {id: '12'}, platform: 'win32', run}), ['0c:56:5c:00:1a:2b'])
  assert.deepEqual(calls, ['ping.exe -6 -n 2 -w 1000 ff02::1%12',
    'netsh.exe interface ipv6 show neighbors interface=12'])
})

const listedOn = (platform, text) => listedAddresses({platform, run: async () => text})

test('Windows lists each address, also on a card that is not connected', async () => {
  const listed = await listedOn('win32', ['ADDRESS\t10.0.0.5\t255.0.0.0\tFalse\tEthernet – Büro',
    'ADDRESS\t192.168.1.20\t255.255.255.0\tTrue\tWi-Fi', 'ADDRESS\t127.0.0.1\t255.0.0.0\tTrue\tLoopback',
    ''].join('\r\n'))
  assert.deepEqual(listed, [
    {name: 'Ethernet – Büro', address: '10.0.0.5', netmask: '255.0.0.0', isUp: false},
    {name: 'Wi-Fi', address: '192.168.1.20', netmask: '255.255.255.0', isUp: true}])
})

test('Mac and Linux list each address, its mask and the state of its card', async () => {
  const mac = await listedOn('darwin', `lo0: flags=8049<UP,LOOPBACK,RUNNING,MULTICAST> mtu 16384
	inet 127.0.0.1 netmask 0xff000000
en0: flags=8863<UP,BROADCAST,SMART,RUNNING,SIMPLEX,MULTICAST> mtu 1500
	inet 192.168.1.20 netmask 0xffffff00 broadcast 192.168.1.255
	status: active
en7: flags=8863<UP,BROADCAST,SMART,RUNNING,SIMPLEX,MULTICAST> mtu 1500
	inet 10.0.0.5 netmask 0xff000000 broadcast 10.255.255.255
	status: inactive
utun4: flags=8051<UP,POINTOPOINT,RUNNING,MULTICAST> mtu 1380
	inet 10.8.0.2 --> 10.8.0.1 netmask 0xffffffff
`)
  assert.deepEqual(mac.map(({name, address, netmask, isInactive}) => [name, address, netmask, isInactive]),
    [['en0', '192.168.1.20', '255.255.255.0', false], ['en7', '10.0.0.5', '255.0.0.0', true],
      ['utun4', '10.8.0.2', '255.255.255.255', false]])
  const linux = await listedOn('linux', `1: lo: <LOOPBACK,UP,LOWER_UP> mtu 65536
    inet 127.0.0.1/8 scope host lo
2: eth0@if5: <BROADCAST,MULTICAST,UP,LOWER_UP> mtu 1500
    inet 192.168.1.20/22 brd 192.168.3.255 scope global eth0
3: eth1: <NO-CARRIER,BROADCAST,MULTICAST,UP> mtu 1500
    inet 10.0.0.5/24 scope global eth1
4: eth2: <BROADCAST,MULTICAST> mtu 1500
    inet 10.0.0.6/30 scope global eth2
5: tun0: <POINTOPOINT,UP,LOWER_UP> mtu 1420
    inet 10.8.0.2 peer 10.8.0.1/32 scope global tun0
`)
  assert.deepEqual(linux.map(({name, address, netmask, isUp}) => [name, address, netmask, isUp]),
    [['eth0', '192.168.1.20', '255.255.252.0', true], ['eth1', '10.0.0.5', '255.255.255.0', true],
      ['eth2', '10.0.0.6', '255.255.255.252', false], ['tun0', '10.8.0.2', '255.255.255.255', true]])
})

test('an address that Node leaves out, or on an inactive card, is not connected', () => {
  const [home] = ipv4('192.168.1.20')
  const [old] = ipv4('10.0.0.5')
  const listed = [{name: 'en7', address: '10.0.0.5', netmask: '255.255.255.0', isUp: true, isInactive: true},
    {name: 'en8', address: '10.0.0.6', netmask: '255.255.255.0', isUp: false}]
  const entries = everyAddress({interfaces: {en0: [home], en7: [old]}, listed})
  assert.deepEqual(entries.map(({name, isUp, isConnected}) => [name, isUp, isConnected]),
    [['en0', true, true], ['en7', true, false], ['en8', false, false]])
})
