import {test} from 'node:test'
import {missingLines} from '../src/not-restored.js'
import assert from 'node:assert/strict'
import fs from 'node:fs/promises'
import os from 'node:os'
import path from 'node:path'
import {BACKUP_BYTES_LIMIT, buttonsText, contentsOf, parseBackup, readBackupFile,
  repeatsAKey, restoreBackupFile, titleWrittenByBox} from '../src/backup-file.js'
import {BOX_TITLES, DAMAGED_BACKUPS, FOREIGN_TITLES, LEFT_OUT_SETTINGS, NEWER_BACKUP, NOT_BACKUPS,
  REPEATED_KEYS, goodBackup}
  from './backup-fixtures.js'

const CHANNELS = [{uuid: '1'.repeat(32), number: 2, name: 'ABC TV'},
  {uuid: '2'.repeat(32), number: 3, name: 'SBS ONE'}]

const fakeUi = () => {
  const said = []
  const say = (text) => said.push(text)
  return {said, info: say, warn: say, step: (label, action) => {
    say(label)
    return action()
  }}
}

const fakeClient = ({rules = [], failing = false} = {}) => ({rules, call: async (route, body) => {
  if (failing) throw new Error('TVHeadend did not answer.')
  if (route === 'dvr/autorec/create') {
    rules.push({uuid: `${rules.length + 7}`.repeat(32), ...body.conf})
    return {}
  }
  if (route.startsWith('channel/grid')) return {entries: CHANNELS}
  if (route.startsWith('dvr/autorec/grid')) return {entries: rules}
  if (route.startsWith('dvr/config/grid')) return {entries: [{uuid: 'config', name: ''}]}
  return {entries: []}
}})

const fakeShell = (files = {}) => {
  const uploads = {}
  return {uploads,
    run: async (command) => {
      const [, file] = /\b(?:cat|uninstall\.sh setting) ([^\s;]+)/.exec(command) ?? []
      return {code: 0, output: files[path.posix.basename(file ?? '')] ?? ''}
    },
    upload: async ({data, path: target}) => { uploads[path.posix.basename(target)] = String(data) }}
}

test('a good backup is read from its file', async () => {
  const folder = await fs.mkdtemp(path.join(os.tmpdir(), 'backup-file-'))
  const file = path.join(folder, 'freetvbox-backup-2026-12-21.json')
  await fs.writeFile(file, JSON.stringify(goodBackup()))
  assert.deepEqual(await readBackupFile(file),
    {name: 'freetvbox-backup-2026-12-21.json', backup: goodBackup()})
  await fs.writeFile(file, 'x'.repeat(BACKUP_BYTES_LIMIT + 1))
  await assert.rejects(readBackupFile(file), /not a Freetvbox backup/)
  await fs.writeFile(file, Buffer.from([0x7b, 0xff, 0x7d]))
  await assert.rejects(readBackupFile(file), /not a Freetvbox backup/)
  await fs.rm(folder, {recursive: true})
})

test('a damaged or hostile file is refused, the same as on the box', () => {
  for (const [name, text] of Object.entries(NOT_BACKUPS)) {
    assert.throws(() => parseBackup(text), /not a Freetvbox backup|file is damaged/, name)
  }
  for (const [name, text] of Object.entries(DAMAGED_BACKUPS)) {
    assert.throws(() => parseBackup(text), /This backup file is damaged/, name)
  }
  assert.throws(() => parseBackup(NEWER_BACKUP), /needs a newer version/)
})

test('a repeated key is refused at any depth, also when one is written with escapes', () => {
  for (const [name, text] of Object.entries(REPEATED_KEYS)) {
    assert.throws(() => parseBackup(text), /This backup file is damaged/, name)
  }
  assert.equal(repeatsAKey('{"a":{"b":"\\"b\\":1"},"b":[{"a":1},{"a":2}]}'), false)
})

test('only a title pattern that the box writes comes back switched on', async () => {
  for (const title of BOX_TITLES) assert.equal(titleWrittenByBox(title), true, title)
  for (const title of FOREIGN_TITLES) assert.equal(titleWrittenByBox(title), false, title)
  const backup = goodBackup()
  backup.series[0].rule.title = FOREIGN_TITLES[0]
  const client = fakeClient()
  const ui = fakeUi()
  await restoreBackupFile({shell: fakeShell(), client, ui,
    chosen: {name: 'a.json', backup: parseBackup(JSON.stringify(backup))}})
  assert.equal(client.rules[0].enabled, false)
  assert.ok(ui.said.some((text) => /paused.*Harbour Patrol/.test(text)))
})

test('settings that belong to one box are left out', () => {
  const text = contentsOf(parseBackup(LEFT_OUT_SETTINGS)).text['settings.conf']
  assert.doesNotMatch(text, /away_from_home|share_tuners|resolution|picture_rate/)
  assert.match(text, /^clock=24$/m)
})

test('a restore makes the series and puts every file in place for the next start', async () => {
  const client = fakeClient()
  const shell = fakeShell({'settings.conf': 'clock=12\naway_from_home=0\n'})
  const ui = fakeUi()
  const result = await restoreBackupFile({shell, client, ui,
    chosen: {name: 'a.json', backup: goodBackup()}})
  assert.equal(result.brought, true)
  assert.equal(result.favourites, 2)
  const [harbour, vera] = client.rules
  assert.equal(harbour.channel, CHANNELS[0].uuid)
  assert.equal(harbour.config_name, 'config')
  assert.equal(vera.channel, undefined)
  const {uploads} = shell
  assert.equal(uploads.ready, 'ready\n')
  assert.match(uploads['settings.conf'], /^clock=24\naway_from_home=0\n/)
  assert.equal(uploads['favourites.txt'],
    `${CHANNELS[1].uuid}\t3\tSBS ONE\n${CHANNELS[0].uuid}\t2\tABC TV\n`)
  assert.equal(uploads['recording-priority.txt'], `one-offs\n${vera.uuid}\n${harbour.uuid}\n`)
  assert.match(uploads['remote-keys.txt'], /^up 0000c200\n/)
  assert.equal(uploads['remote-buttons'], `netflix=guide\napps=channel ${CHANNELS[1].uuid}\n`)
  assert.match(uploads['hidden-channels.txt'], /\t20\tABC TV HD\n$/)
})

test('a restore that fails does not stop the install', async () => {
  const ui = fakeUi()
  const shell = fakeShell()
  const result = await restoreBackupFile({shell, client: fakeClient({failing: true}), ui,
    chosen: {name: 'a.json', backup: goodBackup()}})
  assert.deepEqual(result, {brought: false, failed: true, reason: 'TVHeadend did not answer.'})
  assert.match(ui.said.at(-1), /TVHeadend did not answer\. The backup file is unchanged/)
  assert.deepEqual(shell.uploads, {})
})

test('learnt buttons keep their codes, and a button without its channel does nothing', () => {
  const backup = goodBackup()
  const gone = {uuid: 'e'.repeat(32), number: 999, name: 'Nowhere TV'}
  backup.remote_buttons = {netflix: {place: 'channel', channel: gone},
    extra_1: {place: 'games', code: '0115bf00'},
    extra_2: {place: 'channel', code: '0000d000', channel: backup.favourites[0]},
    extra_8: {place: 'channel', code: '0000d700', channel: gone}}
  const {remote_buttons: buttons} = parseBackup(JSON.stringify(backup))
  assert.equal(buttonsText({buttons, index: {channels: CHANNELS}}), 'extra_1 0115bf00=games\n' +
    `extra_2 0000d000=channel ${CHANNELS[1].uuid}\nextra_8 0000d700=nothing\n`)
  for (const change of [(all) => { all.extra_1.code = '0000d000' }, (all) => {
    delete all.extra_1.code
  }, (all) => { all.extra_1.code = '00000000' }, (all) => { all.netflix.code = '0115bf00' },
  (all) => { all.extra_9 = {place: 'games', code: '0115bf01'} }]) {
    const broken = structuredClone(backup)
    change(broken.remote_buttons)
    assert.throws(() => parseBackup(JSON.stringify(broken)), /file is damaged/, String(change))
  }
})

test('the word rules of the Watchlist keep their title, fulltext and comment', async () => {
  const backup = goodBackup()
  const rule = {name: 'Mentions “Matildas”', title: '\\bMatildas\\b', fulltext: true,
    comment: 'freetvbox watch words', enabled: true}
  backup.series = [{id: 'c'.repeat(32), rule}]
  const client = fakeClient()
  await restoreBackupFile({shell: fakeShell(), client, ui: fakeUi(),
    chosen: {name: 'a.json', backup: parseBackup(JSON.stringify(backup))}})
  const {name, title, fulltext, comment, enabled} = client.rules[0]
  assert.deepEqual({name, title, fulltext, comment, enabled}, rule)
})

test('a backup finds its channels by name on a box with new channel ids, and names the lost ones', async () => {
  const backup = goodBackup()
  const channels = [{uuid: 'f'.repeat(32), number: 2, name: 'ABC TV'}]
  const rules = []
  const client = {call: async (path, fields) => {
    if (path === 'dvr/autorec/create') rules.push({...fields.conf, uuid: `rule-${rules.length}`})
    if (path.startsWith('channel/grid')) return {entries: channels}
    return {entries: path.startsWith('dvr/autorec/grid') ? rules : []}
  }}
  const result = await restoreBackupFile({shell: fakeShell({}), client, ui: fakeUi(),
    chosen: {name: 'a.json', backup}})
  assert.equal(rules.find(({name}) => name === 'Harbour Patrol').channel, 'f'.repeat(32))
  assert.deepEqual([result.missing.favourites, result.missing.buttons, result.missing.series],
    [['SBS ONE'], ['Apps button'], []])
  assert.deepEqual(missingLines(result.missing),
    ['Favourite channels: SBS ONE.', 'Remote buttons: Apps button.'])
})

test('a folder in place of a backup file gets a plain message', async () => {
  await assert.rejects(readBackupFile(os.tmpdir()), /That is a folder, not a backup file/)
})
