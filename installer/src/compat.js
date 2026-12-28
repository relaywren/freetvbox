import {requiredImports} from './elf.js'
import {EXPECTED_IDENTITY} from './firmware.js'

export const MIN_TRIAL_RECORDING_BYTES = 1000000

export const checkIdentity = (identity) => {
  const problems = [
    identity.model !== EXPECTED_IDENTITY.model &&
      {field: 'Model', expected: EXPECTED_IDENTITY.model, found: identity.model},
    !identity.chips?.includes(EXPECTED_IDENTITY.chip) &&
      {field: 'Main chip', expected: EXPECTED_IDENTITY.chip, found: identity.chips?.join(' ')},
    !identity.boltVersion &&
      {field: 'BOLT version', expected: 'readable', found: identity.boltVersion},
    !identity.factoryVersion &&
      {field: 'Factory version', expected: 'readable', found: identity.factoryVersion},
    identity.tuners !== EXPECTED_IDENTITY.tuners &&
      {field: 'Tuners', expected: EXPECTED_IDENTITY.tuners, found: identity.tuners},
  ].filter(Boolean)
  return {ok: problems.length === 0, problems}
}

export const decideInstall = ({identity, firmwareKnown, strict, symbols, accepted, library,
  isInstalled}) => {
  if (!identity.ok) return stop('identity')
  if (firmwareKnown) return {verdict: 'install'}
  if (strict) return stop('strict')
  if (accepted) return {verdict: 'install-untested'}
  if (symbols?.missing.length) return stop('symbols')
  if (library?.mismatch && !isInstalled) return stop('library')
  return {verdict: 'install-trial'}
}

export const trialRecordingProblem = (recording) => {
  if (!recording) return 'the test recording did not run'
  if (!(recording.bytes >= MIN_TRIAL_RECORDING_BYTES)) {
    return `the test recording got almost no TV data (${recording.bytes || 0} bytes)`
  }
  return null
}

export const trialFailureMessage = ({factoryVersion, cause}) =>
  `Freetvbox did not work on this box version (factory version ${factoryVersion}): ${cause}`

export const stopReason = ({decision, identity, identityCheck, symbols}) => {
  const reasons = {
    identity: () => `Freetvbox cannot use this box: ${identityCheck.problems
      .map(({field, expected, found}) => `${field} is ${found ?? 'unreadable'}, not ${expected}`)
      .join('; ')}.`,
    strict: () => 'This factory version is untested, and --strict allows tested versions only.',
    library: () => 'Freetvbox doesn\'t work with the TV software on this box (factory version ' +
      `${identity?.factoryVersion ?? 'unknown'}).`,
    symbols: () => `The box libraries lack ${symbols.missing.length} functions Freetvbox uses ` +
      `(first: ${describeMissing(symbols.missing[0])}).`,
  }
  return reasons[decision.reason]()
}

export const librariesToCheck = (required) => [...new Set([
  ...Object.keys(required.libraries), ...Object.values(required.needed || {}).flat()])]
  .filter(Boolean).sort()

export const missingSymbols = ({required, libraries}) => librariesToCheck(required)
  .flatMap((library) => {
    const defined = libraries[library]
    if (!defined) return [{library, symbol: null}]
    return (required.libraries[library] || []).filter((entry) => !hasSymbol(defined, entry))
      .map((symbol) => ({library, symbol}))
  })

export const buildRequiredSymbols = ({binaries, libraries, extraNames = []}) => {
  const required = {}
  const unresolved = []
  const needed = {}
  for (const binary of binaries) {
    const searchPath = binary.needed.map((name) => findLibrary(libraries, name))
    needed[binary.name] = searchPath.map((library) => library?.path || null)
    const missingLibraries = binary.needed.filter((_, index) => !searchPath[index])
    unresolved.push(...missingLibraries.map((name) => `${binary.name}: library ${name}`))
    const loaded = searchPath.filter(Boolean)
    const wanted = [...importsOf({binary, loaded}), ...extraNamesFor({binary, extraNames})]
    for (const entry of wanted) {
      const owner = loaded.find((library) => hasSymbol(library.defined, symbolKey(entry)))
      if (!owner) {
        unresolved.push(`${binary.name}: ${symbolKey(entry)}`)
        continue
      }
      required[owner.path] = [...new Set([...(required[owner.path] || []), symbolKey(entry)])]
    }
  }
  for (const path of Object.keys(required)) required[path].sort()
  return {libraries: required, needed, unresolved}
}

export const parseIdentity = ({modelLine, compatible, familyIdOctal, boltTag, etcVersion,
  environment, tuners}) => ({
  model: modelLine?.trim() || null,
  chips: (compatible || '').split(/\s+/).filter((part) => part.startsWith('brcm,bcm')),
  familyId: familyIdFrom(familyIdOctal),
  boltVersion: environment.BOLT_VERSION || null,
  boltTag: boltTag?.trim() || null,
  factoryVersion: etcVersion?.match(/Version\s+(\S+)/)?.[1] || environment.FACTORYTESTVERSION ||
    null,
  tuners,
})

export const buildFingerprint = ({identity, hashes, symbols, library, installerBuilt,
  collected = new Date().toISOString()}) => ({
  collected,
  installer: installerBuilt || null,
  identity,
  files: hashes,
  libraries: symbols ? {checked: Object.keys(symbols.libraries).length,
    missing: symbols.missing.map(describeMissing)} : null,
  libraryCheck: library || null,
})

export const sameFiles = (a, b) => Boolean(a && b) &&
  Object.keys(a).length === Object.keys(b).length &&
  Object.keys(a).every((path) => a[path] === b[path])

const stop = (reason) => ({verdict: 'stop', reason})

const describeMissing = ({library, symbol}) => symbol
  ? `${symbol} in ${library}`
  : `the library ${library}`

const COPIED_NAMES_SKIPPED = new Set(['_init', '_fini', '_end', '_edata', '__bss_start',
  '__data_start', '_start', 'main', '__libc_csu_init', '__libc_csu_fini', ''])

const importsOf = ({binary, loaded}) => {
  const copied = binary.symbols
    .filter((symbol) => symbol.defined && !COPIED_NAMES_SKIPPED.has(symbol.name))
    .filter((symbol) => symbol.version ||
      loaded.some((library) => library.defined.has(symbol.name)))
    .map(({name, version}) => ({name, version}))
  return [...requiredImports(binary), ...copied]
}

const extraNamesFor = ({binary, extraNames}) => extraNames
  .filter((entry) => entry.binary === binary.name)
  .map(({name}) => ({name, version: null}))

const findLibrary = (libraries, name) => libraries.find((library) => library.name === name)

const symbolKey = (entry) => typeof entry === 'string'
  ? entry
  : entry.version ? `${entry.name}@${entry.version}` : entry.name

const hasSymbol = (defined, key) => {
  const [name, version] = key.split('@')
  const versions = defined.get(name)
  if (!versions) return false
  return !version || versions.has(version)
}

const familyIdFrom = (octal) => {
  const bytes = (octal || '').split('\n')[0].trim().split(/\s+/).slice(1)
    .map((value) => parseInt(value, 8)).filter((value) => !Number.isNaN(value))
  if (bytes.length !== 4) return null
  return bytes.map((byte) => byte.toString(16).padStart(2, '0')).join('')
}
