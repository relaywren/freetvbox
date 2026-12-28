import {showTunerLog, trialStopped} from '../src/install.js'
import {test} from 'node:test'
import assert from 'node:assert/strict'
import {readDynamicSymbols, definedSymbols} from '../src/elf.js'
import {spawnSync} from 'node:child_process'
import {checkIdentity, decideInstall, missingSymbols, buildRequiredSymbols, parseIdentity,
  sameFiles, stopReason, trialRecordingProblem, trialFailureMessage} from '../src/compat.js'
import {boxRangeReader, parseOctalDump, removeTrialFilesCommand} from '../src/compat-check.js'
import {revertTrial} from '../src/install.js'
import {groupByMac} from '../src/discover.js'
import {buildElf} from './elf-fixture.js'

const bufferReader = (bytes) => async (offset, length) => bytes.subarray(offset, offset + length)

const nexus = buildElf({
  needed: ['libc.so.6'],
  symbols: [
    {name: 'NEXUS_Platform_Init_tagged', defined: true},
    {name: 'NEXUS_Recpump_Open', defined: true},
    {name: 'malloc', defined: false, version: 'GLIBC_2.4'},
  ],
  versions: ['GLIBC_2.4'],
})

const libc = buildElf({
  symbols: [{name: 'malloc', defined: true, version: 'GLIBC_2.4'},
    {name: 'memcpy', defined: true, version: 'GLIBC_2.4'}],
  versions: ['GLIBC_2.4'],
})

const daemon = buildElf({
  needed: ['libnexus.so', 'libc.so.6'],
  symbols: [
    {name: 'NEXUS_Recpump_Open', defined: false},
    {name: 'memcpy', defined: false, version: 'GLIBC_2.4'},
    {name: '__gmon_start__', defined: false, weak: true},
  ],
  versions: ['GLIBC_2.4'],
})

const goodIdentity = {model: 'M616T', chips: ['brcm,bcm7439b0'], boltVersion: '1.29.2685',
  factoryVersion: '1.0.1832', tuners: 4}

const passed = {ok: true, problems: []}

test('the ELF reader lists defined symbols with their versions', async () => {
  const parsed = await readDynamicSymbols(bufferReader(libc))
  const defined = definedSymbols(parsed)
  assert.deepEqual([...defined.get('malloc')], ['GLIBC_2.4'])
  assert.ok(defined.has('memcpy'))
})

test('the ELF reader lists needed libraries and imports', async () => {
  const parsed = await readDynamicSymbols(bufferReader(daemon))
  assert.deepEqual(parsed.needed, ['libnexus.so', 'libc.so.6'])
  assert.deepEqual(parsed.symbols.filter((symbol) => !symbol.defined).map((symbol) => symbol.name),
    ['NEXUS_Recpump_Open', 'memcpy', '__gmon_start__'])
})

test('the ELF reader rejects a file that is not ELF', async () => {
  await assert.rejects(readDynamicSymbols(bufferReader(Buffer.alloc(64))), /not an ELF file/)
})

const libraries = async () => [
  {name: 'libnexus.so', path: '/home/hybroad/lib/libnexus.so',
    defined: definedSymbols(await readDynamicSymbols(bufferReader(nexus)))},
  {name: 'libc.so.6', path: '/lib/libc.so.6',
    defined: definedSymbols(await readDynamicSymbols(bufferReader(libc)))},
]

test('required symbols resolve to the vendor library that defines them, weak ones skipped',
  async () => {
    const binary = {name: 'freetvboxd', ...await readDynamicSymbols(bufferReader(daemon))}
    const result = buildRequiredSymbols({binaries: [binary], libraries: await libraries(),
      extraNames: [{binary: 'freetvboxd', name: 'NEXUS_Platform_Init_tagged'}]})
    assert.deepEqual(result.unresolved, [])
    assert.deepEqual(result.libraries, {
      '/home/hybroad/lib/libnexus.so': ['NEXUS_Platform_Init_tagged', 'NEXUS_Recpump_Open'],
      '/lib/libc.so.6': ['memcpy@GLIBC_2.4'],
    })
    assert.deepEqual(result.needed.freetvboxd, ['/home/hybroad/lib/libnexus.so', '/lib/libc.so.6'])
  })

test('a symbol no vendor library defines is reported as unresolved', async () => {
  const binary = {name: 'freetvboxd', ...await readDynamicSymbols(bufferReader(daemon))}
  const result = buildRequiredSymbols({binaries: [binary], libraries: await libraries(),
    extraNames: [{binary: 'freetvboxd', name: 'NEXUS_Gone'}]})
  assert.deepEqual(result.unresolved, ['freetvboxd: NEXUS_Gone'])
})

const required = {
  libraries: {'/home/hybroad/lib/libnexus.so': ['NEXUS_Recpump_Open'],
    '/lib/libc.so.6': ['memcpy@GLIBC_2.4']},
  needed: {freetvboxd: ['/home/hybroad/lib/libnexus.so', '/lib/libc.so.6',
    '/home/hybroad/lib/libsrai.so']},
}

test('the symbol checker passes when every library and symbol is present', () => {
  const missing = missingSymbols({required, libraries: {
    '/home/hybroad/lib/libnexus.so': new Map([['NEXUS_Recpump_Open', new Set()]]),
    '/lib/libc.so.6': new Map([['memcpy', new Set(['GLIBC_2.4'])]]),
    '/home/hybroad/lib/libsrai.so': new Map(),
  }})
  assert.deepEqual(missing, [])
})

test('the symbol checker names a missing function, a wrong version and a missing library', () => {
  const missing = missingSymbols({required, libraries: {
    '/home/hybroad/lib/libnexus.so': new Map(),
    '/lib/libc.so.6': new Map([['memcpy', new Set(['GLIBC_2.0'])]]),
  }})
  assert.deepEqual(missing, [
    {library: '/home/hybroad/lib/libnexus.so', symbol: 'NEXUS_Recpump_Open'},
    {library: '/home/hybroad/lib/libsrai.so', symbol: null},
    {library: '/lib/libc.so.6', symbol: 'memcpy@GLIBC_2.4'},
  ])
})

test('identity passes for the Fetch Mighty', () => {
  assert.deepEqual(checkIdentity(goodIdentity), passed)
})

test('identity names each mismatch', () => {
  const check = checkIdentity({...goodIdentity, model: 'H626T', chips: ['brcm,bcm7252s'],
    boltVersion: null, tuners: 2})
  assert.deepEqual(check.problems.map((problem) => problem.field),
    ['Model', 'Main chip', 'BOLT version', 'Tuners'])
  assert.match(stopReason({decision: {reason: 'identity'}, identityCheck: check}),
    /Model is H626T, not M616T/)
})

test('identity reads the model, chip, family id, BOLT and factory versions', () => {
  const identity = parseIdentity({modelLine: 'M616T', compatible: 'BCM97252SSV brcm,bcm7439b0 brcm,brcmstb',
    familyIdOctal: '0000000  164 071 000 022\n0000004', boltTag: 'v1.29',
    etcVersion: 'Version 1.0.1832 -- Thu May 18 10:33:43 CST 2017',
    environment: {BOLT_VERSION: '1.29.2685'}, tuners: 4})
  assert.deepEqual(identity, {model: 'M616T', chips: ['brcm,bcm7439b0'],
    familyId: '74390012', boltVersion: '1.29.2685', boltTag: 'v1.29', factoryVersion: '1.0.1832',
    tuners: 4})
})

const symbolsOk = {libraries: {}, missing: []}

const decisions = [
  ['identity mismatch stops even on known firmware',
    {identity: {ok: false}, firmwareKnown: true}, 'stop', 'identity'],
  ['known checksums install as today', {identity: passed, firmwareKnown: true}, 'install'],
  ['--strict stops an untested version', {identity: passed, strict: true, symbols: symbolsOk},
    'stop', 'strict'],
  ['an untested version with every library function gets a trial boot',
    {identity: passed, symbols: symbolsOk}, 'install-trial'],
  ['missing symbols stop', {identity: passed,
    symbols: {missing: [{library: '/l', symbol: 'x'}]}}, 'stop', 'symbols'],
  ['a list of functions that could not be read goes on to a trial boot',
    {identity: passed, symbols: null}, 'install-trial'],
  ['a proven mismatch stops', {identity: passed, symbols: symbolsOk,
    library: {mismatch: 'channel_facts_too_short'}}, 'stop', 'library'],
  ['a library check that did not run goes on to a trial boot', {identity: passed,
    symbols: symbolsOk, library: {ran: false, mismatch: null}}, 'install-trial'],
  ['a mismatch does not stop an update of a box that has Freetvbox', {identity: passed,
    symbols: symbolsOk, library: {mismatch: 'channel_facts_too_short'}, isInstalled: true},
  'install-trial'],
  ['a version that passed a trial boot before installs without a new trial',
    {identity: passed, accepted: true}, 'install-untested'],
]

for (const [name, input, verdict, reason] of decisions) {
  test(`decision: ${name}`, () => {
    const decision = decideInstall(input)
    assert.equal(decision.verdict, verdict)
    if (reason) assert.equal(decision.reason, reason)
  })
}

test('a proven mismatch is explained in plain words', () => {
  assert.equal(stopReason({decision: {reason: 'library'}, identity: {factoryVersion: '1.0.1900'}}),
    'Freetvbox doesn\'t work with the TV software on this box (factory version 1.0.1900).')
})

test('the trial gate needs a test recording with TV data', () => {
  assert.match(trialRecordingProblem(undefined), /did not run/)
  assert.match(trialRecordingProblem({bytes: 0}), /almost no TV data \(0 bytes\)/)
  assert.equal(trialRecordingProblem({bytes: 27000000, errors: 0}), null)
})

test('a failed trial names the factory version and the cause', () => {
  assert.equal(trialFailureMessage({factoryVersion: '1.0.1900', cause: 'No TV signal.'}),
    'Freetvbox did not work on this box version (factory version 1.0.1900): No TV signal.')
})

test('the trial file removal parses as shell, stops processes, then deletes only when unmounted',
  () => {
    const command = removeTrialFilesCommand({dataDir: '/tmp/sda1/freetvbox',
      installDir: '/root/freetvbox'})
    assert.equal(spawnSync('sh', ['-n', '-c', command]).status, 0)
    assert.ok(command.indexOf('kill -TERM') < command.indexOf('umount'))
    assert.ok(command.indexOf('TRIAL_FILES_MOUNTED') < command.indexOf('rm -rf'))
    assert.ok(!/ALRM|PVR/.test(command))
  })

const trialShell = ({memconfig}) => {
  const commands = []
  let current = memconfig
  return {commands, close: () => {}, run: async (command) => {
    commands.push(command)
    if (command.startsWith('strings /dev/mmcblk0p')) return {code: 0, output: `MEMCONFIG=${current}`}
    if (command.includes('yuxing-utility.elf -env MEMCONFIG')) {
      current = command.match(/MEMCONFIG '([^']*)'/)[1]
      return {code: 0, output: 'congratulation, ok'}
    }
    if (command.includes('TRIAL_FILES')) return {code: 0, output: 'TRIAL_FILES_REMOVED'}
    return {code: 0, output: ''}
  }}
}

const freshFacts = {original: 'vmalloc=380m', installed: false, legacyHome: false,
  legacyData: false, dataExisted: false, homeExisted: false}

test('a failed trial on a fresh box keeps the Fetch boot setting, removes its files, restarts',
  async () => {
    const shell = trialShell({memconfig: 'vmalloc=380m'})
    const result = await revertTrial({shell, facts: freshFacts})
    assert.deepEqual(result, {filesRemoved: true})
    assert.ok(!shell.commands.some((command) => command.includes('yuxing-utility')))
    assert.ok(shell.commands.some((command) => command.includes('TRIAL_FILES')))
    assert.match(shell.commands.at(-1), /reboot/)
  })

test('a failed trial writes the Fetch boot setting back if the box still has ours', async () => {
  const shell = trialShell({memconfig: 'vmalloc=380m LD_PRELOAD=/root/freetvbox/hook.so'})
  await revertTrial({shell, facts: freshFacts})
  assert.ok(shell.commands.some((command) =>
    command.includes("yuxing-utility.elf -env MEMCONFIG 'vmalloc=380m'")))
})

test('a failed trial leaves files alone on a box that had Freetvbox folders before', async () => {
  const shell = trialShell({memconfig: 'vmalloc=380m'})
  const result = await revertTrial({shell, facts: {...freshFacts, dataExisted: true}})
  assert.deepEqual(result, {filesRemoved: false})
  assert.ok(!shell.commands.some((command) => command.includes('TRIAL_FILES')))
})

test('octal dumps from busybox od turn back into bytes', () => {
  const bytes = parseOctalDump('0000000 177 105 114 106 001\n0000005\n')
  assert.deepEqual([...bytes], [0x7f, 0x45, 0x4c, 0x46, 1])
})

test('the box range reader reads whole blocks and returns the asked range', async () => {
  const file = Buffer.from(Array.from({length: 2000}, (_, i) => i % 256))
  const commands = []
  const shell = {run: async (command) => {
    commands.push(command)
    const [, skip, count] = command.match(/skip=(\d+) count=(\d+)/).map(Number)
    const block = file.subarray(skip * 512, (skip + count) * 512)
    const lines = []
    for (let at = 0; at < block.length; at += 16) {
      lines.push(`${at.toString(8).padStart(7, '0')} ${[...block.subarray(at, at + 16)]
        .map((byte) => byte.toString(8).padStart(3, '0')).join(' ')}`)
    }
    return {code: 0, output: lines.join('\n')}
  }}
  const read = await boxRangeReader({shell, path: '/lib/libc.so.6', chunkBytes: 600})(700, 1000)
  assert.deepEqual([...read], [...file.subarray(700, 1700)])
  assert.equal(commands.length, 2)
})

test('saved fingerprint files match only when every checksum matches', () => {
  assert.equal(sameFiles({a: '1', b: '2'}, {b: '2', a: '1'}), true)
  assert.equal(sameFiles({a: '1', b: '2'}, {a: '1', b: '3'}), false)
  assert.equal(sameFiles(null, {a: '1'}), false)
})

test('find shows one box on Ethernet and Wi-Fi once, Ethernet first', () => {
  const grouped = groupByMac([
    {host: '192.168.1.60', kind: 'installed', mac: 'aa', wifiAddress: '192.168.1.60'},
    {host: '10.1.2.3', kind: 'service-mode'},
    {host: '192.168.1.41', kind: 'installed', mac: 'aa', wifiAddress: '192.168.1.60'},
  ])
  assert.equal(grouped.length, 2)
  assert.equal(grouped[0].host, '192.168.1.41')
  assert.deepEqual(grouped[0].addresses, [{host: '192.168.1.41', network: 'Ethernet'},
    {host: '192.168.1.60', network: 'Wi-Fi'}])
  assert.deepEqual(grouped[1].addresses, [{host: '10.1.2.3', network: 'Ethernet'}])
})

test('a stopped trial tells whether the box was put back to Service Mode', () => {
  const details = {factoryVersion: '1.0.1900', cause: 'No TV signal.'}
  assert.equal(trialStopped({...details, reverted: {filesRemoved: true}}).code, 'trial-reverted')
  const left = trialStopped({...details, reverted: null})
  assert.equal(left.code, 'trial-failed')
  assert.match(left.advice, /switching the box off at the wall/)
})

test('a failed trial keeps the tuner lines of the box log, each one once', async () => {
  const shown = []
  const shell = {run: async (command) => {
    if (command.startsWith('readlink')) return {output: '.DTV_frontend_config.cfg_DVBT_mxl_4\n'}
    assert.match(command, /freetvboxd\.log/)
    return {output: 'FREETVBOXD GUIDE SERIES TITLE=Tuner Tales CHANNEL=x\nFREETVBOXD TUNE_FAILED TUNER=1 RC=-1\nFREETVBOXD TUNE_FAILED TUNER=1 RC=-1\n'}
  }}
  await showTunerLog({shell, ui: {info: (text) => shown.push(text)}})
  assert.equal(shown.length, 1)
  assert.match(shown[0], /cfg_DVBT_mxl_4/)
  assert.equal(shown[0].match(/TUNE_FAILED/g).length, 1)
  assert.doesNotMatch(shown[0], /Tuner Tales/)
  await showTunerLog({shell: {run: async () => { throw new Error('gone') }}, ui: {info: assert.fail}})
})
