import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import {spawn} from 'node:child_process'
import {MAC_PASSWORD_LINE, passwordPrompt, reachFailure} from './reach-words.js'

export const LONGEST_SECONDS = 120
export const FACTORY_SERVER = '10.0.0.88'
export const FIXED_ADDRESS = '10.0.0.77'

export const addSecondAddress = async ({card, address, host, old = null,
  seconds = LONGEST_SECONDS, inWindow = false, platform = process.platform,
  stopped = new Promise(() => {}), hasAddress = addressOnComputer, startHelper = startElevated, removeWaitMs = 12000}) => {
  if (hasAddress(address)) throw reachFailure({reason: 'address-taken'})
  const watched = startWatched(platform)
  const ended = new Promise((resolve) => watched.on('close', resolve).on('error', resolve))
  const release = async () => {
    watched.stdin.end()
    watched.kill()
    await ended
    return waitUntil({check: () => !hasAddress(address), timeoutMs: removeWaitMs})
  }
  try {
    const values = checkedValues({card, address, pid: watched.pid, seconds, platform, old})
    const helper = startHelper({platform, values, inWindow})
    const stopping = {isStopped: false}
    const added = waitForAddress({helper, address, hasAddress, stopping,
      failure: (exit) => helperFailure({...exit, platform, card, address, host})})
    added.catch(() => {})
    await Promise.race([added, stopped]).catch((error) => {
      stopping.isStopped = true
      helper.stop?.()
      throw error
    })
    return {release}
  } catch (error) {
    await release()
    throw error
  }
}

export const checkedValues = ({card, address, pid, seconds, platform, old}) => {
  const isGood = CARD_PATTERNS[platform]?.test(String(card)) && SECOND_ADDRESS.test(address) &&
    Number.isInteger(pid) && pid > 1 &&
    Number.isInteger(seconds) && seconds >= 1 && seconds <= LONGEST_SECONDS
  if (!isGood) throw reachFailure({reason: 'unavailable'})
  const isOldGood = typeof old?.card === 'string' && CARD_PATTERNS[platform].test(old.card) &&
    isSecondAddress(old.address)
  return {card: String(card), address, pid: String(pid), seconds: String(seconds),
    oldCard: isOldGood ? String(old.card) : '', oldAddress: isOldGood ? old.address : ''}
}

export const isSecondAddress = (address) => typeof address === 'string' &&
  SECOND_ADDRESS.test(address)

export const elevatedCommand = ({platform, values, inWindow, isRoot = process.getuid?.() === 0,
  sudo = sudoPath()}) => {
  const {card, address, pid, seconds, oldCard, oldAddress} = values
  if (platform === 'win32') {
    return {file: windowsProgram('WindowsPowerShell\\v1.0\\powershell.exe'),
      args: ['-NoProfile', '-NonInteractive', '-Command', WINDOWS_PROMPT],
      env: {FREETVBOX_HELPER: windowsHelper(values)}}
  }
  const helperArgs = [unixHelper(platform), 'freetvbox-address', card, address, pid, seconds,
    oldCard, oldAddress]
  if (isRoot) return {file: '/bin/sh', args: ['-c', ...helperArgs]}
  if (platform === 'darwin' && inWindow) {
    return {file: '/usr/bin/osascript',
      args: ['-e', macPrompt(), ...helperArgs, MAC_PASSWORD_LINE]}
  }
  if (!sudo) throw reachFailure({reason: 'no-sudo', card, address})
  return {file: sudo, showsErrors: true,
    args: ['-k', '-p', passwordPrompt(platform), '/bin/sh', '-c', ...helperArgs]}
}

export const helperFailure = ({platform, code, stderr = '', ...details}) => {
  const inMessage = platform === 'darwin' && /\((-?\d+)\)\s*$/.exec(stderr)?.[1]
  const helperCode = inMessage ? Number(inMessage) : code
  const unknown = platform === 'win32' ? 'unavailable' : 'refused'
  return Object.assign(reachFailure({...details, reason: REASONS[helperCode] ?? unknown}), {helperCode})
}

export const macPrompt = ({asAdmin = true} = {}) => `on run argv
  set helperLine to "/bin/sh -c"
  repeat with position from 1 to 8
    set helperLine to helperLine & " " & quoted form of (item position of argv)
  end repeat
  do shell script helperLine${asAdmin
    ? ' with prompt (item 9 of argv) with administrator privileges' : ''}
end run`

export const unixHelper = (platform) => [
  'LC_ALL=C PATH=/usr/sbin:/usr/bin:/sbin:/bin; export LC_ALL PATH; unset IFS; cd /',
  'card=$1 address=$2 watched=$3 seconds=$4 old_card=$5 old_address=$6',
  ...UNIX_NETWORK[platform],
  'is_byte() { case "$1" in ""|*[!0-9]*|0?*|????*) return 1 ;; esac; [ "$1" -le 255 ]; }',
  'is_second_address() {',
  '  case "$1" in *[!0-9.]*|*.*.*.*.*) return 1 ;; 10.*.*.*) ;; *) return 1 ;; esac',
  '  last=${1##*.}',
  '  network=${1%.*}',
  '  third=${network##*.}',
  '  second=${network#10.}',
  '  second=${second%.*}',
  '  is_byte "$second" && is_byte "$third" && is_byte "$last" || return 1',
  '  [ "$last" -ge 1 ] && [ "$last" -le 254 ]',
  '}',
  'case "$watched" in ""|0*|1|*[!0-9]*|???????????*) exit 20 ;; esac',
  'case "$seconds" in ""|0*|*[!0-9]*|????*) exit 20 ;; esac',
  `[ "$seconds" -le ${LONGEST_SECONDS} ] || exit 20`,
  'if is_second_address "$old_address"; then remove_old; fi',
  'is_second_address "$address" || exit 20',
  `case "$address" in ${FACTORY_SERVER}) mask=255.0.0.0 bits=8 ;; ` +
    '*) mask=255.255.255.0 bits=24 ;; esac',
  'has_card || exit 20',
  'kill -0 "$watched" 2>/dev/null || exit 21',
  'has_address && exit 22',
  '[ "$bits" = 8 ] || ! card_addresses | grep -F "inet $network." >/dev/null || exit 22',
  'remove_address() {',
  '  for try in 1 2 3 4 5; do',
  '    has_address || return 0',
  '    delete_address && return 0',
  '    sleep 1',
  '  done',
  '}',
  'guard() {',
  '  trap "" HUP INT PIPE',
  '  trap remove_address EXIT',
  '  trap "exit 0" TERM QUIT',
  '  started=$(date +%s)',
  '  turns=0',
  '  while [ "$turns" -lt "$seconds" ] && kill -0 "$watched" 2>/dev/null; do',
  '    age=$(($(date +%s) - started))',
  '    [ "$age" -ge 0 ] && [ "$age" -lt "$seconds" ] || break',
  '    sleep 1',
  '    turns=$((turns + 1))',
  '  done',
  '  exit 0',
  '}',
  'trap remove_address EXIT',
  'trap "exit 23" HUP INT TERM',
  'add_address || exit 23',
  '(guard) </dev/null >/dev/null 2>&1 &',
  'trap - EXIT',
  'exit 0',
].join('\n')

export const windowsHelper = ({card, address, pid, seconds, oldCard, oldAddress}) => [
  '$ErrorActionPreference = \'Stop\'',
  '$PSModuleAutoLoadingPreference = \'None\'',
  `$card = '${card}'; $address = '${address}'; $watched = '${pid}'; $seconds = '${seconds}'`,
  'if ($card -notmatch \'\\A[1-9][0-9]{0,8}\\z\' ' +
    '-or $watched -notmatch \'\\A[1-9][0-9]{0,8}\\z\' ' +
    `-or $seconds -notmatch '\\A[1-9][0-9]{0,2}\\z' -or [int]$seconds -gt ${LONGEST_SECONDS} ` +
    '-or $address -notmatch \'\\A10(\\.(0|[1-9][0-9]{0,2})){3}\\z\') { exit 20 }',
  '$bytes = [Net.IPAddress]::Parse($address).GetAddressBytes()',
  'if ($bytes[0] -ne 10 -or $bytes[3] -lt 1 -or $bytes[3] -gt 254) { exit 20 }',
  '$network = $address.Substring(0, $address.LastIndexOf(\'.\') + 1)',
  '$hasCard = $false',
  `$isWide = $address -eq '${FACTORY_SERVER}'`,
  'foreach ($item in [Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) { ' +
    '$details = $item.GetIPProperties(); $isCard = $false; ' +
    'try { $isCard = $details.GetIPv4Properties().Index -eq [int]$card } catch { }; ' +
    'if ($isCard) { $hasCard = $true }; ' +
    'foreach ($entry in $details.UnicastAddresses) { ' +
    '$used = $entry.Address.ToString(); ' +
    'if ($used -eq $address -or ' +
    '($isCard -and -not $isWide -and $used.StartsWith($network))) { exit 22 } } }',
  'if (-not $hasCard) { exit 20 }',
  ...windowsRemoveOld({oldCard, oldAddress}),
  'try { $process = [Diagnostics.Process]::GetProcessById([int]$watched) } catch { exit 21 }',
  '$assembly = [Reflection.Emit.AssemblyBuilder]::DefineDynamicAssembly(' +
    '[Reflection.AssemblyName]::new(\'FreetvboxAddress\'), \'Run\')',
  '$type = $assembly.DefineDynamicModule(\'FreetvboxAddress\').DefineType(\'Native\', ' +
    '\'Public, Class\')',
  '$out = [uint32].MakeByRefType()',
  '$signatures = @{ AddIPAddress = [Type[]]@([uint32], [uint32], [uint32], $out, $out); ' +
    'DeleteIPAddress = [Type[]]@([uint32]) }',
  'foreach ($name in $signatures.Keys) { ' +
    '$type.DefinePInvokeMethod($name, \'iphlpapi.dll\', \'Public, Static, PinvokeImpl\', ' +
    '\'Standard\', [uint32], $signatures[$name], \'Winapi\', \'Auto\')' +
    '.SetImplementationFlags(\'PreserveSig\') }',
  '$native = $type.CreateType()',
  '[uint32]$mask = 16777215',
  'if ($isWide) { $mask = 255 }',
  '[uint32]$context = 0',
  '[uint32]$instance = 0',
  '$started = [DateTime]::UtcNow',
  '$code = $native::AddIPAddress([BitConverter]::ToUInt32($bytes, 0), $mask, ' +
    '[uint32]$card, [ref]$context, [ref]$instance)',
  'if ($code -ne 0) { exit 23 }',
  'try { for ($turn = 0; $turn -lt [int]$seconds; $turn++) { ' +
    'if ($process.WaitForExit(1000)) { break }; ' +
    '$age = ([DateTime]::UtcNow - $started).TotalSeconds; ' +
    'if ($age -lt 0 -or $age -ge [int]$seconds) { break } } } ' +
    'finally { for ($try = 0; $try -lt 10; $try++) { ' +
    'if ($native::DeleteIPAddress($context) -eq 0) { break }; ' +
    '[Threading.Thread]::Sleep(500) } }',
  'exit 0',
].join('; ')

const windowsRemoveOld = ({oldCard, oldAddress}) => !oldAddress ? [] : [
  '$env:PSModulePath = [Environment]::SystemDirectory + \'\\WindowsPowerShell\\v1.0\\Modules\'',
  '$PSModuleAutoLoadingPreference = \'All\'',
  `$old = @{ IPAddress = '${oldAddress}'; InterfaceIndex = [int]'${oldCard}' }`,
  'try { $entry = Get-NetIPAddress @old -PolicyStore ActiveStore; ' +
    '$saved = Get-NetIPAddress -PolicyStore PersistentStore -ErrorAction Stop | ' +
    'Where-Object { $_.IPAddress -eq $old.IPAddress }; ' +
    'if (-not $saved -and $entry.PrefixLength -eq ' +
    `${oldAddress === FACTORY_SERVER ? 8 : 24} -and ` + '$entry.PrefixOrigin -eq \'Manual\') { ' +
    'Remove-NetIPAddress @old -PolicyStore ActiveStore -Confirm:$false } } catch { }',
  '$PSModuleAutoLoadingPreference = \'None\'',
]

export const WINDOWS_PROMPT = [
  '$start = [Diagnostics.ProcessStartInfo]::new()',
  '$start.FileName = [Environment]::SystemDirectory + ' +
    '\'\\WindowsPowerShell\\v1.0\\powershell.exe\'',
  '$start.Arguments = \'-NoProfile -NonInteractive -Command \' + [char]34 + ' +
    '$env:FREETVBOX_HELPER + [char]34',
  '$start.Verb = \'runas\'',
  '$start.UseShellExecute = $true',
  '$start.WindowStyle = \'Hidden\'',
  'try { $helper = [Diagnostics.Process]::Start($start) } catch { ' +
    'if ($_.Exception.GetBaseException().NativeErrorCode -eq 1223) { exit 30 }; exit 31 }',
  '$helper.WaitForExit()',
  'exit $helper.ExitCode',
].join('; ')

export const windowsProgram = (name) =>
  path.win32.join(process.env.SystemRoot || 'C:\\Windows', 'System32', name)

export const withoutModulePath = (env) => Object.fromEntries(Object.entries(env)
  .filter(([name]) => name.toLowerCase() !== 'psmodulepath'))

const REASONS = {20: 'unavailable', 21: 'unavailable', 22: 'address-taken', 23: 'unavailable',
  30: 'cancelled', 31: 'refused', [-128]: 'cancelled'}

const SECOND_ADDRESS = new RegExp('^10(\\.(25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]?\\d)){2}' +
  '\\.(25[0-4]|2[0-4]\\d|1\\d\\d|[1-9]\\d|[1-9])$')

const CARD_PATTERNS = {
  darwin: /^en\d{1,3}$/,
  linux: /^[A-Za-z0-9][A-Za-z0-9._-]{0,14}$/,
  win32: /^[1-9]\d{0,8}$/,
}

const UNIX_NETWORK = {
  darwin: [
    'case "$card" in en[0-9]|en[0-9][0-9]|en[0-9][0-9][0-9]) ;; *) exit 20 ;; esac',
    'has_card() { /sbin/ifconfig "$card" >/dev/null 2>&1; }',
    'addresses() { /sbin/ifconfig -a; }',
    'card_addresses() { /sbin/ifconfig "$card"; }',
    'add_address() { /sbin/ifconfig "$card" inet "$address" netmask "$mask" alias; }',
    'has_address() { addresses | grep -F "inet $address " >/dev/null; }',
    'delete_address() { /sbin/ifconfig "$card" inet "$address" -alias; }',
    'remove_old() {',
    '  case "$old_card" in en[0-9]|en[0-9][0-9]|en[0-9][0-9][0-9]) ;; *) return 0 ;; esac',
    '  [ "$(/usr/sbin/ipconfig getifaddr "$old_card")" != "$old_address" ] || return 0',
    `  case "$old_address" in ${FACTORY_SERVER}) old_mask=0xff000000 ;; ` +
      '*) old_mask=0xffffff00 ;; esac',
    '  /sbin/ifconfig "$old_card" | grep -F "inet $old_address netmask $old_mask" >/dev/null ||',
    '    return 0',
    '  /sbin/ifconfig "$old_card" inet "$old_address" -alias',
    '}',
  ],
  linux: [
    'case "$card" in ""|[!A-Za-z0-9]*|*[!A-Za-z0-9._-]*) exit 20 ;; esac',
    '[ "${#card}" -le 15 ] || exit 20',
    'has_card() { [ -d "/sys/class/net/$card" ]; }',
    'addresses() { ip -4 addr show; }',
    'card_addresses() { ip -4 addr show dev "$card"; }',
    'add_address() { ip addr add "$address/$bits" dev "$card" valid_lft "$seconds" ' +
      'preferred_lft "$seconds"; }',
    'has_address() { addresses | grep -F "inet $address/" >/dev/null; }',
    'delete_address() { ip addr del "$address/$bits" dev "$card"; }',
    'remove_old() { :; }',
  ],
}

const SUDO_PATHS = ['/usr/bin/sudo', '/run/wrappers/bin/sudo', '/usr/local/bin/sudo']

const sudoPath = () => SUDO_PATHS.find((file) => fs.existsSync(file)) ?? null

const startWatched = (platform) => {
  const [file, options] = platform === 'win32'
    ? [windowsProgram('sort.exe'), {windowsHide: true}] : ['/bin/cat', {}]
  const watched = spawn(file, [], {stdio: ['pipe', 'ignore', 'ignore'], ...options})
  watched.on('error', () => {})
  watched.stdin.on('error', () => {})
  return watched
}

const startElevated = ({platform, values, inWindow}) => {
  const {file, args, env, showsErrors} = elevatedCommand({platform, values, inWindow})
  const child = spawn(file, args, {windowsHide: true,
    env: {...withoutModulePath(process.env), ...env},
    stdio: ['ignore', 'ignore', showsErrors ? 'inherit' : 'pipe']})
  let stderr = ''
  child.stderr?.on('data', (data) => { stderr += data })
  const exited = new Promise((resolve) => {
    child.on('error', () => resolve({code: 23, stderr}))
    child.on('close', (code) => resolve({code: code ?? 1, stderr}))
  })
  return {exited, stop: () => child.kill()}
}

const waitForAddress = async ({helper, address, hasAddress, failure, stopping}) => {
  const state = {exit: null}
  helper.exited.then((exit) => { state.exit = exit })
  await waitUntil({check: () => stopping.isStopped || state.exit || hasAddress(address)})
  if (stopping.isStopped) return
  if (state.exit?.code) throw failure(state.exit)
  if (!await waitUntil({check: () => hasAddress(address), timeoutMs: 5000})) {
    throw reachFailure({reason: 'unavailable'})
  }
}

export const addressOnComputer = (address) => Object.values(os.networkInterfaces()).flat()
  .some((entry) => entry?.address === address)

export const waitUntil = async ({check, timeoutMs = Infinity, pauseMs = 200}) => {
  const deadline = Date.now() + timeoutMs
  while (!check()) {
    if (Date.now() >= deadline) return false
    await new Promise((resolve) => setTimeout(resolve, pauseMs))
  }
  return true
}
