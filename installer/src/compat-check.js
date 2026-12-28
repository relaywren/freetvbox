import {readDynamicSymbols, definedSymbols} from './elf.js'
import {checkIdentity, decideInstall, librariesToCheck, missingSymbols, parseIdentity,
  buildFingerprint, sameFiles} from './compat.js'
import {runLibraryCheck} from './library-check.js'
import {loadBoxState, saveBoxFile, saveBoxState} from './state.js'

export const FINGERPRINT_FILE = 'fingerprint.json'

export const assessCompatibility = async ({shell, facts, ui, compat, options = {}}) => {
  const identity = facts.identity
  const identityCheck = checkIdentity(identity)
  const firmwareKnown = Boolean(facts.firmware)
  const saved = await loadBoxState(facts.mac)
  const accepted = !firmwareKnown && saved?.firmware === 'untested' &&
    sameFiles(saved.untestedFiles, facts.hashes)
  const needsSymbols = identityCheck.ok && !firmwareKnown && !options.strict && !accepted
  const isTrialAsked = process.env.FREETVBOX_TRIAL === '1'
  const checksLibraries = needsSymbols || options.checkLibraries || isTrialAsked
  const symbols = checksLibraries && compat?.required
    ? await ui.step('Check the box libraries have every function Freetvbox uses',
      () => symbolsOrNothing({shell, ui, required: compat.required}))
    : null
  const library = checksLibraries
    ? await ui.step('Check the box libraries keep their settings in place',
      () => runLibraryCheck({shell, program: compat?.libraryCheck}))
    : null
  if (library && !library.ran) ui.info?.(`Library check: ${library.reason}. The trial start will ` +
    'show if Freetvbox works.')
  const decision = decideInstall({identity: identityCheck, firmwareKnown, strict: options.strict,
    symbols, accepted, library, isInstalled: Boolean(facts.installed)})
  const fingerprint = buildFingerprint({identity, hashes: facts.hashes, symbols, library,
    installerBuilt: compat?.built})
  return {decision, identity, identityCheck, firmwareKnown, accepted, symbols, library, fingerprint}
}

const symbolsOrNothing = ({shell, ui, required}) => checkLibrariesOnBox({shell, required})
  .catch((error) => {
    ui.info?.(`The list of functions could not be read: ${error.message}`)
    return null
  })

export const saveTrialResult = async ({mac, fingerprint, trial}) => {
  const file = await saveBoxFile({mac, name: FINGERPRINT_FILE,
    data: `${JSON.stringify({...fingerprint, trialBoot: trial}, null, 2)}\n`})
  if (trial.result === 'passed') {
    await saveBoxState({mac, state: {...(await loadBoxState(mac)), mac, firmware: 'untested',
      untestedFiles: fingerprint.files}})
  }
  return file
}

export const readIdentity = async ({shell, environment, tuners}) => {
  const {output} = await shell.run([
    "dd if=/dev/mmcblk0p3 bs=128 count=1 2>/dev/null | strings -n 4 | " +
      "grep -m1 -E '^[A-Z][A-Z0-9]{3,7}$'",
    "tr '\\000' ' ' < /proc/device-tree/compatible",
    'od -b /proc/device-tree/bolt/family-id',
    "tr -d '\\000' < /proc/device-tree/bolt/tag",
    'cat /etc/version',
  ].map((command) => `${command} 2>/dev/null`).join('; echo "@@"; '))
  const [modelLine, compatible, familyIdOctal, boltTag, etcVersion] =
    output.split('@@').map((part) => part.trim())
  return parseIdentity({modelLine, compatible, familyIdOctal, boltTag, etcVersion, environment,
    tuners})
}

export const checkLibrariesOnBox = async ({shell, required}) => {
  const libraries = {}
  for (const library of librariesToCheck(required)) {
    const {code} = await shell.run(`[ -f '${library}' ]`)
    if (code !== 0) continue
    libraries[library] = required.libraries[library]
      ? definedSymbols(await readDynamicSymbols(boxRangeReader({shell, path: library})))
      : new Map()
  }
  return {libraries: required.libraries, missing: missingSymbols({required, libraries})}
}

export const boxRangeReader = ({shell, path, chunkBytes = 32768}) => async (offset, length) => {
  const parts = []
  for (let at = offset; at < offset + length; at += chunkBytes) {
    parts.push(await readBlock({shell, path, offset: at,
      length: Math.min(chunkBytes, offset + length - at)}))
  }
  return Buffer.concat(parts)
}

export const parseOctalDump = (text) => Buffer.from(text.split('\n')
  .flatMap((line) => line.trim().split(/\s+/).slice(1))
  .filter((value) => /^[0-7]{3}$/.test(value))
  .map((value) => parseInt(value, 8)))

export const removeTrialFilesCommand = ({dataDir, installDir}) => [
  `data=${dataDir}; home=${installDir};`,
  'ours() { for p in /proc/[0-9]*; do pid=${p#/proc/}; [ "$pid" = $$ ] && continue;',
  '  case "$(readlink $p/exe 2>/dev/null) $(tr "\\000" " " < $p/cmdline 2>/dev/null)" in',
  '  *"$data/"*|*"$home/"*) echo $pid;; esac; done; };',
  'for pid in $(ours); do kill -TERM $pid 2>/dev/null; done;',
  'for i in 1 2 3 4 5 6 7 8 9 10; do [ -z "$(ours)" ] && break; sleep 1; done;',
  'for pid in $(ours); do kill -KILL $pid 2>/dev/null; done;',
  'for m in $(grep " $data/" /proc/mounts | cut -d" " -f2 | sort -r); do',
  '  umount "$m" 2>/dev/null || umount -l "$m"; done;',
  'if grep -q " $data[/ ]" /proc/mounts; then echo TRIAL_FILES_MOUNTED;',
  'else rm -rf "$data" "$home"; sync; echo TRIAL_FILES_REMOVED; fi',
].join(' ')

const readBlock = async ({shell, path, offset, length}) => {
  const block = 512
  const skip = Math.floor(offset / block)
  const count = Math.ceil((offset + length) / block) - skip
  const {code, output} = await shell.run(
    `dd if='${path}' bs=${block} skip=${skip} count=${count} 2>/dev/null | od -v -b`)
  if (code !== 0) throw new Error(`Could not read ${path} on the box.`)
  const bytes = parseOctalDump(output)
  const start = offset - skip * block
  if (bytes.length < start + length) throw new Error(`Short read of ${path} on the box.`)
  return bytes.subarray(start, start + length)
}
