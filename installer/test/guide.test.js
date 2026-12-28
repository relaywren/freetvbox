import {test} from 'node:test'
import assert from 'node:assert/strict'
import {chooseBox, describeBox, parseBoxChoice, uniqueBoxes, finishSteps, serviceModeSteps,
  showServiceModeSteps} from '../src/guide.js'
import {REMOTES} from '../src/service-mode-words.js'
import {createUi} from '../src/ui.js'

const fakeUi = ({answers = [], interactive = true} = {}) => {
  const said = []
  const queue = [...answers]
  const record = (text = '') => said.push(text)
  return {
    said,
    pauses: 0,
    line: record, info: record, warn: record, title: record,
    interactive: () => interactive,
    ask: async () => queue.shift() ?? null,
    choose: async (_question, _options, chosen = 0) => chosen,
    async pause() { this.pauses += 1 },
    step: async (_label, action) => action(),
  }
}

const serviceBox = (host) => ({host, kind: 'service-mode'})

test('Service Mode steps name the screen, the time limit and the full key order of each remote', () => {
  const [numbers, button123] = REMOTES.map((remote) => serviceModeSteps(remote).join(' '))
  for (const text of [numbers, button123]) assert.match(text, /Welcome to Fetch.*14 seconds/)
  assert.match(numbers, /Up, Down, Left, Right, 6, 9, 1, 5, Red.*ring around OK/)
  assert.doesNotMatch(numbers, /123/)
  assert.match(button123, /Right on the ring around OK, before you press 123\. Cover [^.]*123\. Uncover it and press 6, 9, 1, 5 .* Cover it again and press 123\. Uncover it and press Red\./)
})

test('the command warns about the number keys before it waits for the box', async () => {
  const ui = fakeUi()
  ui.choose = async (question) => {
    ui.said.push(question)
    return 1
  }
  await chooseBox({ui, find: async () => [serviceBox('192.168.1.40')]})
  const text = ui.said.join('\n')
  assert.match(text, /Which remote do you have\?/)
  assert.match(text, /Cover the front of the remote/)
  assert.doesNotMatch(text, /Right, 6, 9/)
  assert.match(text, /Don't press the number keys on this screen\.\nThey start factory tests, and some of those can erase data/)
})

test('without a question both key orders are listed', () => {
  const ui = fakeUi()
  showServiceModeSteps(ui)
  const text = ui.said.join('\n')
  assert.match(text, /\(remote with number keys\)[^]*\(remote with a 123 button\)/)
})

test('choice accepts a listed number and rejects anything else', () => {
  assert.equal(parseBoxChoice({answer: ' 2 ', count: 3}), 1)
  assert.equal(parseBoxChoice({answer: '0', count: 3}), null)
  assert.equal(parseBoxChoice({answer: '4', count: 3}), null)
  assert.equal(parseBoxChoice({answer: '1.5', count: 3}), null)
  assert.equal(parseBoxChoice({answer: '', count: 3}), null)
  assert.equal(parseBoxChoice({answer: null, count: 3}), null)
})

test('describes Service Mode and installed boxes', () => {
  assert.match(describeBox(serviceBox('10.0.0.5')), /^10\.0\.0\.5: .*Service Mode/)
  assert.match(describeBox({host: 'h', kind: 'installed', version: '0.26.0'}), /Freetvbox 0\.26\.0 already/)
  assert.match(describeBox({host: 'h', kind: 'installed'}), /h: Freetvbox already/)
})

test('a box seen on two addresses (cable and Wi-Fi) is listed once', () => {
  const boxes = [{host: 'a', kind: 'installed', mac: 'm1'}, {host: 'b', kind: 'installed', mac: 'm1'},
    serviceBox('c'), serviceBox('d')]
  assert.deepEqual(uniqueBoxes(boxes).map((found) => found.host), ['a', 'c', 'd'])
})

test('waits for Enter, then returns the only box found', async () => {
  const ui = fakeUi()
  const host = await chooseBox({ui, find: async () => [serviceBox('192.168.1.40')]})
  assert.equal(host, '192.168.1.40')
  assert.equal(ui.pauses, 1)
})

test('searches again after Enter when no box is found', async () => {
  const ui = fakeUi()
  const results = [[], [], [serviceBox('192.168.1.41')]]
  const host = await chooseBox({ui, find: async () => results.shift()})
  assert.equal(host, '192.168.1.41')
  assert.equal(ui.pauses, 1)
})

test('the address from the TV can be typed when no box is found', async () => {
  const ui = fakeUi({answers: ['10.204.236', '10.204.236.90']})
  const host = await chooseBox({ui, find: async () => [], hasUnreachedBox: async () => true})
  assert.equal(host, '10.204.236.90')
  assert.ok(ui.said.includes('Your box is on this network.'))
  assert.equal(ui.said.filter((text) => /is not an IP address/.test(text)).length, 1)
})

test('stops with advice when no box is found and nobody can press Enter', async () => {
  const ui = fakeUi({interactive: false})
  await assert.rejects(chooseBox({ui, find: async () => []}), (error) => /address shown on the TV/.test(error.advice))
})

test('with --yes the search stops with advice instead of waiting for Enter', async () => {
  const terminal = process.stdin.isTTY
  process.stdin.isTTY = true
  try {
    const silent = () => {}
    const ui = {...createUi({assumeYes: true}), line: silent, info: silent, title: silent, warn: silent,
      step: async (_label, action) => action()}
    assert.equal(ui.interactive(), false)
    await assert.rejects(chooseBox({ui, find: async () => []}), (error) => /address shown on the TV/.test(error.advice))
    await assert.rejects(chooseBox({ui, find: async () => [serviceBox('a'), serviceBox('b')]}),
      /More than one box found/)
  } finally {
    process.stdin.isTTY = terminal
  }
})

test('asks again until the number matches a listed box', async () => {
  const ui = fakeUi({answers: ['9', 'two', '2']})
  const host = await chooseBox({ui, find: async () => [serviceBox('10.0.0.1'), serviceBox('10.0.0.2')]})
  assert.equal(host, '10.0.0.2')
  assert.equal(ui.said.filter((text) => /Type a number from 1 to 2/.test(text)).length, 2)
})

test('finish steps give the web app address', () => {
  const text = finishSteps({address: '192.168.1.40'}).flat().join(' ')
  assert.match(text, /http:\/\/192\.168\.1\.40\//)
  assert.match(text, /six-digit code/)
})

test('finish steps fit the remote and the network', () => {
  const words = (more) => finishSteps({address: '192.168.1.40', ...more}).map((step) => step.join(': '))
  assert.match(words({remoteLearnt: true})[0], /^On the TV: Pick up the remote\. The arrows/)
  assert.equal(words({remoteLearnt: true, welcomeWaits: true})[0], 'On the TV: Pick up the remote ' +
    'and press OK to watch the welcome video, or Back to skip it.')
  assert.match(words({remoteLearnt: false, welcomeWaits: true})[0], /follow the steps on the screen/)
  assert.match(words({remoteLearnt: false})[0], /follow the steps on the screen/)
  assert.match(words({isOnWifi: true})[2], /you can unplug the cable/)
  assert.match(words({isOnWifi: false})[2], /Leave it in/)
})
