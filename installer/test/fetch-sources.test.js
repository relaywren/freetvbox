import {test} from 'node:test'
import assert from 'node:assert/strict'
import fs from 'node:fs/promises'
import os from 'node:os'
import path from 'node:path'
import {execFileSync} from 'node:child_process'
import {fileURLToPath} from 'node:url'
import {DatabaseSync} from 'node:sqlite'
import {parseDumpRows, parseDumps, parseWebSql, parseDvb, snapshotCommand, SNAPSHOT_DIR,
  sqliteOpener} from '../src/fetch-sources.js'

const ROW = 'INSERT INTO recordings(id,meta_data,name,description,episodeTitle) VALUES ("9565012","' +
  '{""channelName"":""10 HD"",""diskId"":12,""name"":""Example Show"",""episodeTitle"":' +
  '""Episode 1 of Season 2"",""seriesNumber"":""2"",""episodeNumber"":""1"",""startDate"":' +
  '1771490000000,""endDate"":1771494550000,""description"":""Say \\""hi\\"""",""pendingDelete"":false}",' +
  '"Example Show","two\nlines",NULL);'

const SETTINGS = {GEN2_FAVORITE_CHANNELS: [10111111], CAPTIONS: {language: 'Off'},
  AUTO_RESOLUTION: true, LAST_CHANNEL_ID: '10111111', GUID: 'synthetic-device-id'}
const quoted = (value) => `"${JSON.stringify(value).replace(/"/g, '""')}"`

test('parses the doubled-quote JSON inside the Fetch SQL dump', () => {
  const [row] = parseDumpRows(`DELETE FROM recordings;\n${ROW}\n`, 'recordings')
  assert.equal(row.id, '9565012')
  assert.equal(row.description, 'two\nlines')
  assert.equal(row.episodeTitle, null)
  const meta = JSON.parse(row.meta_data)
  assert.equal(meta.description, 'Say "hi"')
  assert.equal(meta.diskId, 12)
})

test('keeps only the settings the import uses from the dumps', () => {
  const dataStore = [
    `INSERT INTO data_store(name,value) VALUES ("LOCAL_SETTINGS",${quoted(SETTINGS)});`,
    `INSERT INTO data_store(name,value) VALUES ("MW_CACHE_LOGIN",${quoted({token: 'x'})});`,
    `INSERT INTO data_store(name,value) VALUES ("LAST_WATCHED",${quoted([
      {type: 'CHANNEL', id: '20222222', title: 'Nine'}, {type: 'PVR', id: 1, title: 'Show'}])});`,
  ].join('\n')
  const tables = parseDumps({recordings: ROW, data_store: dataStore})
  assert.equal(tables.source, 'dumps')
  assert.equal(tables.recordings.length, 1)
  assert.deepEqual(Object.keys(tables.localSettings).sort(),
    ['AUTO_RESOLUTION', 'CAPTIONS', 'GEN2_FAVORITE_CHANNELS', 'LAST_CHANNEL_ID'])
  assert.deepEqual(tables.lastWatched, [{id: '20222222', title: 'Nine'}])
  assert.equal(JSON.stringify(tables).includes('token'), false)
})

const writeWebSqlFixture = async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'fetch-websql-test-'))
  const file = path.join(directory, '1')
  const database = new DatabaseSync(file)
  database.exec(`CREATE TABLE recordings (id integer, meta_data, name, description, episodeTitle);
    CREATE TABLE series_tag (id integer, meta_data);
    CREATE TABLE data_store(name, value);
    CREATE TABLE programs (id integer PRIMARY KEY, epg_id integer, title);`)
  database.prepare('INSERT INTO recordings VALUES (?, ?, ?, ?, ?)').run(1,
    JSON.stringify({diskId: 12, name: 'Example Show'}), 'Example Show', '', '')
  database.prepare('INSERT INTO series_tag VALUES (?, ?)').run(2,
    JSON.stringify({id: '0011', name: 'Example Show'}))
  database.prepare('INSERT INTO data_store VALUES (?, ?)').run('LOCAL_SETTINGS',
    JSON.stringify(SETTINGS))
  database.prepare('INSERT INTO data_store VALUES (?, ?)').run('MW_CACHE_LOGIN', '{"token":"x"}')
  database.prepare('INSERT INTO programs (epg_id, title) VALUES (?, ?)').run(111111, 'News ')
  database.prepare('INSERT INTO programs (epg_id, title) VALUES (?, ?)').run(111111, 'Quiz')
  database.close()
  const data = await fs.readFile(file)
  await fs.rm(directory, {recursive: true, force: true})
  return data
}

const assertFixtureTables = (tables) => {
  assert.equal(tables.source, 'websql')
  assert.equal(tables.recordings[0].diskId, 12)
  assert.equal(tables.seriesTags[0].name, 'Example Show')
  assert.equal(tables.localSettings.GUID, undefined)
  assert.deepEqual([...tables.guideTitles.get('111111')], ['news', 'quiz'])
  if (tables.guideShows instanceof Map) {
    assert.deepEqual(tables.guideShows.get('111111'), ['News', 'Quiz'])
  }
}

const fakeSqliteModule = ({className, opened}) => ({
  [className]: class {
    constructor(file, options) { opened.push({className, file, options}) }
  },
})

test('reads a Fetch WebSQL file', async () => {
  assertFixtureTables(await parseWebSql(await writeWebSqlFixture()))
  assert.equal(await parseWebSql(Buffer.from('not a database')), null)
})

test('reads WebSQL through any opener with the prepare, get, all, and close calls', async () => {
  const opened = []
  const loadOpener = async () => (file) => {
    opened.push(file)
    return new DatabaseSync(file, {readOnly: true})
  }
  assertFixtureTables(await parseWebSql(await writeWebSqlFixture(), {loadOpener}))
  assert.equal(opened.length, 1)
})

test('a temporary folder that Windows keeps locked does not lose the tables', async (t) => {
  const {rm} = fs
  const folders = []
  const fixture = await writeWebSqlFixture()
  t.mock.method(fs, 'rm', async (folder) => {
    folders.push(folder)
    throw Object.assign(new Error('EBUSY: resource busy or locked'), {code: 'EBUSY'})
  })
  const tables = await parseWebSql(fixture)
  t.mock.restoreAll()
  await Promise.all(folders.map((folder) => rm(folder, {recursive: true, force: true})))
  assert.equal(folders.length > 0, true)
  assertFixtureTables(tables)
})

test('without SQLite the WebSQL read returns nothing, so the dump files are used', async () => {
  assert.equal(await parseWebSql(await writeWebSqlFixture(), {loadOpener: async () => null}), null)
})

test('Bun opens bun:sqlite read-only and Node opens node:sqlite read-only', async () => {
  const opened = []
  const importModule = async (name) => ({
    'bun:sqlite': fakeSqliteModule({className: 'Database', opened}),
    'node:sqlite': fakeSqliteModule({className: 'DatabaseSync', opened}),
  })[name]
  ;(await sqliteOpener({versions: {bun: '1.2.19'}, importModule}))('a.db')
  ;(await sqliteOpener({versions: {node: '24.0.0'}, importModule}))('b.db')
  assert.deepEqual(opened, [
    {className: 'Database', file: 'a.db', options: {readonly: true}},
    {className: 'DatabaseSync', file: 'b.db', options: {readOnly: true}},
  ])
  const missing = async () => { throw new Error('no module') }
  assert.equal(await sqliteOpener({versions: {bun: '1.2.19'}, importModule: missing}), null)
})

const bunInstalled = (() => {
  try {
    execFileSync('bun', ['--version'], {stdio: 'ignore'})
    return true
  } catch {
    return false
  }
})()

test('the compiled installer runtime reads WebSQL with bun:sqlite and leaves no statement open', {skip: !bunInstalled && 'bun is not installed'},
  async () => {
    const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'fetch-websql-bun-'))
    const file = path.join(directory, 'fetch.db')
    await fs.writeFile(file, await writeWebSqlFixture())
    const source = fileURLToPath(new URL('../src/fetch-sources.js', import.meta.url))
    const script = `const {parseWebSql, sqliteOpener} = await import(${JSON.stringify(source)})
const fs = await import('node:fs/promises')
const open = await sqliteOpener()
const openStrictly = (file) => {
  const database = open(file)
  const close = database.close.bind(database)
  database.close = () => close(true)
  return database
}
const tables = await parseWebSql(await fs.readFile(${JSON.stringify(file)}),
  {loadOpener: async () => openStrictly})
console.log(JSON.stringify({...tables, guideTitles: [...tables.guideTitles].map(([key, titles]) => [key, [...titles]])}))`
    const output = execFileSync('bun', ['--eval', script], {encoding: 'utf8'})
    await fs.rm(directory, {recursive: true, force: true})
    const tables = JSON.parse(output)
    assertFixtureTables({...tables, guideTitles: new Map(tables.guideTitles.map(([key, titles]) => [key, new Set(titles)]))})
  })

test('reads the Fetch channel scan', () => {
  assert.deepEqual(parseDvb('[{"lcn":7,"triplet":"4115:1282:1312","name":""},{"lcn":"x"}]'),
    [{lcn: 7, onid: 4115, tsid: 1282, sid: 1312}])
  assert.deepEqual(parseDvb(''), [])
})

test('the snapshot never overwrites an earlier one', () => {
  const command = snapshotCommand()
  assert.match(command, new RegExp(`^if \\[ -e ${SNAPSHOT_DIR}/taken \\]; then echo SNAPSHOT_KEPT`))
  assert.match(command, /chmod 700/)
  assert.equal(command.includes('hybroad_wifi'), false)
})
