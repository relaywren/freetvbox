export const CONNECTING = 'Connecting to the box…'
export const MOVING = 'Moving the box to your home network…'

export const LOOKING = 'Looking for the box… This can take a minute.'

export const DARK_TV = {
  title: 'Is the TV black, or is there no IP address on it?',
  text: 'After the keys, that usually means the box is in Service Mode and not dead. The ' +
    'installer can look for the address itself.',
  button: 'Find it for me',
}

export const SEVERAL_BOXES = {
  message: 'More than one box is in Service Mode.',
  advice: 'Choose the one to install Freetvbox on. If you\'re not sure which is which, switch the ' +
    'other one off at the wall, then click Search again.',
}

export const boxName = (mac) => `The box with a MAC that ends in ${macEnd(mac)}`

export const macEnd = (mac) => mac.toUpperCase().split(':').slice(-3).join(':')

export const NEARBY_BOX = {
  message: 'Your box is on this network.',
  advice: 'Type its IP address from the TV.',
}

export const USING_LAST_ADDRESS = 'This computer still has the second address from last time, ' +
  'so it needs no password now.'

export const stayedAddress = (platform) => ({
  message: 'The second address is still on this computer.',
  advice: `Your usual address is unchanged. ${restartAdvice(platform)}`,
})

export const addressFromLastTime = ({address, platform}) => ({
  message: 'There\'s a spare address on this computer.',
  advice: `${exact(address)} is left over from last time. Your usual address is unchanged. ` +
    restartAdvice(platform),
})

export const MAC_PASSWORD_LINE = 'Freetvbox Installer needs your password to give this Mac a ' +
  'second network address for up to 2 minutes.'

export const secondAddressQuestion = (platform) => {
  const {computer, permission} = computerOn(platform)
  return {
    title: 'Let the installer reach the box',
    detail: `In Service Mode, this ${computer} can't reach the box on its own. To carry on, ` +
      `the installer adds a second network address to this ${computer} for up to 2 minutes, ` +
      `then takes it away again. Your Wi-Fi and internet keep working. ${permission}`,
    yesLabel: 'Continue',
    noLabel: 'Cancel',
  }
}

export const findQuestion = (platform) => {
  const {computer, permission} = computerOn(platform)
  return {
    title: 'Let the installer find the box',
    detail: 'In Service Mode, the box has a random network address. To find it, the installer adds ' +
      `a second network address to this ${computer} for up to 2 minutes, then takes it away ` +
      `again. Your Wi-Fi and internet keep working. ${permission}`,
    yesLabel: 'Continue',
    noLabel: 'Cancel',
  }
}

export const passwordPrompt = (platform) =>
  `Your ${platform === 'darwin' ? 'Mac ' : ''}password, to add the address: `

export const reachFailure = ({reason, ...details}) => {
  const {message, advice} = FAILURES[reason](details)
  const {isHidden = false} = details
  return Object.assign(new Error(message), {code: reason, isHidden,
    advice: (isHidden && HIDDEN_ADVICE[reason]) || advice})
}

export const asHidden = (error) => Object.assign(error, {isHidden: true,
  advice: HIDDEN_ADVICE[error.code] ?? error.advice})

export const plainWords = (text) => String(text ?? '').replaceAll('`', '')

const restartAdvice = (platform) => platform === 'win32'
  ? 'To clear the second one, choose Restart in Windows, not Shut down.'
  : 'A restart clears the second one.'

const exact = (text) => `\`${plainWords(text)}\``

const removalAdvice = ({platform = globalThis.process?.platform, name, address, netmask}) => {
  if (platform === 'win32') {
    return 'To take it off, choose Restart in Windows, not Shut down. If it comes back, open ' +
      `Settings › Network & internet, open ${exact(name)}, click Edit beside IP assignment and ` +
      'choose Automatic (DHCP).'
  }
  if (platform === 'darwin') {
    return 'To take it off, restart this Mac. If it comes back, open System Settings › Network, ' +
      'open that connection, then Details › TCP/IP, and set Configure IPv4 to Using DHCP.'
  }
  const command = `sudo ip addr del ${address}/${prefixOf(netmask)} dev ${name}`
  return `To take it off, enter ${exact(command)}. If it ` +
    `comes back, set IPv4 for ${exact(name)} to Automatic in the network settings.`
}

const prefixOf = (netmask = '') => netmask.split('.')
  .reduce((bits, part) => bits + Number(part).toString(2).replaceAll('0', '').length, 0)

const COMPUTERS = {
  darwin: {computer: 'Mac', permission: 'You\'ll need your Mac password.'},
  win32: {computer: 'PC', permission: 'Click Yes when Windows asks about Windows PowerShell.'},
  linux: {computer: 'computer', permission: 'You\'ll need your password.'},
}

const computerOn = (platform) => COMPUTERS[platform] ?? COMPUTERS.linux

const RESTART_AND_WAIT = 'Switch the box off and on at the wall, wait a minute, then try again.'

const WITHOUT_HDMI = 'If that doesn\'t help, unplug the HDMI cable from the box, switch the box ' +
  'off and on at the wall, wait a minute, then try once more.'

const macPermission = (platform) => platform === 'darwin'
  ? ' In System Settings › Privacy & Security › Local Network, turn on Freetvbox Installer if ' +
    'it\'s listed.'
  : ''

const HIDDEN_ADVICE = {
  unavailable: 'Turn off any VPN and try again, or install from another computer.',
  'not-moved': RESTART_AND_WAIT,
  'asks-password': `A box in Service Mode doesn't. ${RESTART_AND_WAIT}`,
  'too-slow': `Check the cable from the box to your router. ${RESTART_AND_WAIT}`,
}

const FAILURES = {
  'hidden-no-reply': () => ({
    message: 'The box is on your network, but its address didn\'t show up.',
    advice: `${RESTART_AND_WAIT} ${WITHOUT_HDMI} You can also plug this computer into the ` +
      'router with a cable, or plug the box into another TV or a computer monitor. If you then see the IP address, type it. You don\'t need the remote ' +
      'keys again.'}),
  'hidden-not-here': ({platform = globalThis.process?.platform}) => ({
    message: 'There\'s no sign of the box on this network.',
    advice: 'Check that the box is on, and that its cable goes to your router. Use your main ' +
      `Wi-Fi, not a guest network, and turn off any VPN.${macPermission(platform)} Then try ` +
      `again. ${WITHOUT_HDMI} You can also plug this computer into the router.`}),
  'address-in-use': () => ({message: `Another device on your network uses ${exact('10.0.0.88')}.`,
    advice: 'The installer needs that address to find the box. The page of your router shows ' +
      'which device has it. Switch that device off for now, then try again.'}),
  vpn: () => ({message: 'A VPN on this computer is in the way.',
    advice: 'Turn it off, then try again. You can turn it on again after the install.'}),
  'wide-network': ({name, address}) => ({
    message: 'The installer can\'t search this network for the box.',
    advice: `${exact(name)} on this computer has the address ${exact(address)}, and its network ` +
      'uses the same addresses as Service Mode. If you typed that address in yourself, set it ' +
      'back to automatic, then try again. If not, try the box on another TV or HDMI input. If ' +
      'you then see the IP address, type it.'}),
  'own-address': ({isHidden, ...entry}) => ({
    message: `This computer already has the address ${exact(entry.address)}.`,
    advice: (isHidden ? 'The installer needs that address to find the box. '
      : 'Check the address on the TV. If the TV shows the same one, this computer can\'t keep ' +
        'it. ') + `The address is on ${exact(entry.name)}. ${removalAdvice(entry)} Then try again.`}),
  'other-card': ({isConnected, ...entry}) => ({
    message: 'Another network on this computer uses the same addresses as the box.',
    advice: isConnected
      ? `${exact(entry.name)} has the address ${exact(entry.address)}. Pull out its cable, or ` +
        'turn off that Wi-Fi or VPN, then try again. You can connect it again after the install.'
      : `${exact(entry.name)} isn\'t connected, but it still has the address ` +
        `${exact(entry.address)}. ${removalAdvice(entry)} Then try again.`}),
  'address-taken': ({platform = globalThis.process?.platform}) => ({
    message: 'This computer already has an address in the range of the box.',
    advice: 'If the installer is open twice, close one and try again. If not, ' +
      (platform === 'win32' ? 'choose Restart in Windows, not Shut down' : 'restart this computer') +
      ', then try again.'}),
  cancelled: () => ({message: 'You cancelled, so nothing was changed on this computer.',
    advice: 'The installer needs the second network address to reach the box. Run the same ' +
      'command to try again.'}),
  stopped: ({isUndone, isCancel}) => ({
    message: `${isCancel ? 'You cancelled the connection.' : 'You pressed Ctrl+C.'}${isUndone ? ' The network change is undone.' : ''}`,
    advice: 'Run the same command to try again.'}),
  refused: () => ({message: 'The network change wasn\'t allowed.',
    advice: 'Check the password, and that this account is an administrator of this computer. ' +
      'Then try again.'}),
  unavailable: () => ({message: 'This computer didn\'t take the second address.',
    advice: 'Try again, or install from another computer.'}),
  'no-sudo': ({card, address}) => ({message: 'This computer has no sudo.',
    advice: 'As root, enter this line, then try again: ' +
      exact(`ip addr add ${address}/${address === '10.0.0.88' ? 8 : 24} dev ${card} valid_lft 1800 preferred_lft 1800`)}),
  'no-reply': ({host}) => ({message: `No reply from ${exact(host)}.`,
    advice: 'The box is on your network, so check the address on the TV. It changes each time ' +
      'the box restarts.'}),
  'not-here': ({platform = globalThis.process?.platform}) => ({
    message: 'The box isn\'t on this network.',
    advice: 'Check the cable from the box to your router. Use your main Wi-Fi, not a guest ' +
      `network, and turn off any VPN.${macPermission(platform)} If that doesn't help, plug this ` +
      'computer into the router too.'}),
  busy: () => ({message: 'Another installer may be using this box.',
    advice: 'Close it, wait a moment, then try again.'}),
  overlaps: ({host}) => ({message: `This computer can't use ${exact(host)}.`,
    advice: 'Switch the box off and on at the wall. The TV then shows a new address to type.'}),
  'no-lease': () => ({message: 'Your router didn\'t give the box an address.',
    advice: 'Plug the box into your router, not into this computer. Then try again.'}),
  'not-moved': () => ({message: 'The box didn\'t take a home address.',
    advice: 'Switch the box off and on at the wall. Then type the new address from the TV.'}),
  'asks-password': ({host}) => ({message: `${exact(host)} asks for a password.`,
    advice: 'A box in Service Mode doesn\'t. Check the address on the TV, then try again.'}),
  'other-network': () => ({message: 'The box is on a different network.',
    advice: 'Connect the box and this computer to the same router, then try again.'}),
  'too-slow': () => ({message: 'The box stopped answering.',
    advice: 'Check the cable from the box to your router and the address on the TV, then try ' +
      'again.'}),
}
