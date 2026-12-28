const BUG_REPORT = 'click “Copy the details for a bug report” and add them to a bug report.'

const phrase = (text) => new RegExp(text.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'))

const RULES = [
  [/ Guide: https:\S+/, ''],
  [/Service Mode again\. Then run install again\./, 'Service Mode again. Then click Search again.'],
  [/(minutes|Service Mode), then run install again\./, '$1, then click Search again.'],
  [/Run the command in a terminal window without --yes\./, 'Click Try again.'],
  [/Run this command on (.+? on the box)\./,
    'Open this installer on $1.'],
  [/Run "freetvbox install" from this computer to repair Freetvbox, then uninstall it\./,
    'Repair Freetvbox with this installer, then uninstall it.'],
  [/ Or add the box address to the command\./, ''],
  [/Add the address of one box to the command\. "freetvbox find" lists them\./,
    'Choose one box in the list.'],
  [/Run it in a terminal window, or add the box address and --yes\./, 'Click Try again.'],
  [/ To stop it, run this command with --cancel first\./, ''],
  [/To finish it as it is, run this command again without your choice\./,
    'To finish it as it is, search for the box again and choose it.'],
  [/([Rr])un this command again/g, (_, letter) => `${letter === 'R' ? 'C' : 'c'}lick Try again`],
  [/Run again with --region [^.]*\./,
    'Set the time zone of this computer to your Australian state, then click Try again.'],
  [/If Freetvbox was installed on this box again, delete (.+), then run the command again\./,
    'If Freetvbox was installed on this box again, delete $1, then click Try again.'],
  [/Run the command again for a new code\. Have the TV on and showing Freetvbox\./,
    'Check that the TV is on and shows Freetvbox. Then click Try again for a new code.'],
  [/Run the newest Freetvbox installer\./,
    'Download the newest Freetvbox Installer and open it.'],
  [/Run the installer again to carry on\./, 'Click Try again to carry on.'],
  [/Run "freetvbox install" from this computer to update the box, then try again\./,
    'Update the box with this installer, then click Try again.'],
  [/Check that the TV shows the Freetvbox menu, then run "freetvbox reset-pin" again\./,
    'Check that the TV shows the Freetvbox menu, then click Try again.'],
  [/Put the box in Service Mode, then run "freetvbox install <address shown on the TV>"\./,
    'Put the box in Service Mode. Then type the IP address shown on the TV in Find the box.'],
  [/Run "freetvbox install <address>" with the one you want\./, 'Choose one box in the list.'],
  [/Run "freetvbox fingerprint(?: <address>)?" and add its output to a bug report\./,
    `To help Freetvbox support this box, ${BUG_REPORT}`],
  [/Check \S+freetvbox-web\.log on the box, then run install again\./,
    `Click Try again. If the install stops at the same part, ${BUG_REPORT}`],
  [phrase('Check the box shows the Service Mode screen (Up, Down, Left, Right, 6, 9, 1, 5, ' +
    'Red on the "Welcome to Fetch" screen) and that the address is right. ' +
    'Run "freetvbox find" to list boxes.'),
    'Check that the TV shows the Service Mode screen and that the IP address is right. ' +
    'Then click Search again.'],
  [phrase('Run this command in a terminal window with the TV on to pair this computer with a ' +
    'code from the TV.'),
    'Turn on the TV, then click Try again. The TV then shows a code to pair this computer.'],
  [/Nothing was changed\. Run again without --strict to try this factory version\./,
    'Nothing was changed.'],
  [/Old Fetch recordings live in \/tmp\/sda1\/PVR\. Copy off any you want, then free space\./,
    'Old Fetch recordings fill the hard drive. Copy off the ones you want, delete some in ' +
    'the Fetch software, then click Try again.'],
  [/Old Fetch recordings live in \/tmp\/sda1\/PVR, and PhoenixDVR recordings in \/tmp\/sda1\/phoenix-pvr\. Copy off any you want, then free space\./,
    'Old Fetch recordings and PhoenixDVR recordings fill the hard drive. Copy off the ones ' +
    'you want, delete some in the Fetch software or in PhoenixDVR, then click Try again.'],
  [/run install again with --(ignore-phoenix-stick|skip-internet-check)\./,
    'try again and choose Install anyway.'],
  [/Nothing was changed\. Restart the box once and try again\./,
    'Nothing was changed. Switch the box off and on at the wall, put it in Service Mode again, ' +
    'then click Try again.'],
  [phrase('Switch the box off and on: it then boots with its original settings. ' +
    'Run install again, or "freetvbox doctor" to collect details.'),
    'Switch the box off and on at the wall. If the TV then shows the Service Mode screen, click ' +
    'Find the box again. If it shows Freetvbox, click Try again.'],
  [/Telnet stays open until the install confirms the boot settings\. Run install again\./,
    'The box keeps its old boot setting until the install confirms the new one. ' +
    'Click Try again.'],
  [phrase('The box needs internet access over HTTPS (port 443) to dl-cdn.alpinelinux.org, ' +
    'and this computer\'s clock must be right. Run install again.'),
    'The box needs internet access to download the recorder, and the clock of this computer ' +
    'must be right. Check both, then click Try again.'],
  [/Check the aerial cable is plugged into the box's RF IN socket, then run install again\./,
    'Check that the aerial cable is in the RF IN socket on the back of the box. ' +
    'Then click Try again.'],
  [/Run "freetvbox install" again to rescan the channels, then import from Fetch\./,
    'Click Try again to scan the channels again.'],
  [/Run the same command to try again\./, 'Click Connect to try again.'],
  [/Download the installer again and run it\./,
    'Download Freetvbox Installer again and open the new copy.'],
  [/Add --keep-recordings to keep them, or --delete-recordings to delete them\./,
    'Choose whether to keep your recordings, then click Try again.'],
  [/The uninstall has started\. Run "freetvbox uninstall \S+ --finish" to finish it\./,
    'The uninstall has started. Switch the box off and on at the wall to let it finish.'],
  [/If the box shows the factory test screen, run "freetvbox install" to reinstall\./,
    'If the TV shows the factory test screen, choose the box again and click Install.'],
  [/run "freetvbox doctor <address>" and add its output to a bug report\./, BUG_REPORT],
  [/, then run install again\./g, '. Then click Try again.'],
  [/Run install again\./g, 'Click Try again.']
]

export const guiAdvice = (advice) => {
  if (!advice) return ''
  return RULES.reduce((text, [pattern, replacement]) => text.replace(pattern, replacement),
    String(advice))
}

export const nameButton = ({text, buttons}) => String(text ?? '')
  .replace(/([Cc]lick )(Try again|Search again|Find the box again)/g, (words, click, label) => {
    if (buttons.includes(label)) return words
    const isLost = label === 'Search again' && buttons.includes('Find the box again')
    return `${click}${isLost ? 'Find the box again' : buttons[0]}`
  })

export const describeFailure = (error) => ({
  message: markExact(error?.cause?.message || error?.message || String(error)),
  advice: markExact(guiAdvice(error?.advice))
})

const EXACT_WORDS = new RegExp([
  String.raw`(?:[A-Z]:|(?<![\w~]))[\\/][^\n,;:"“”]*?[\\/]\.config[\\/]freetvbox(?:[\\/][^\s,;"“”]*[^\s,;:."“”])?`,
  String.raw`(?:~|/(?:tmp|root|dev|home))/[^\s,;"“”]*[^\s,;:."“”]`,
  String.raw`(?<![\w.])\d{1,3}(?:\.\d{1,3}){3}(?![\w]|\.\d)`,
  String.raw`(?<![\w./\\])[\w-]+\.(?:json|log|ts)\b`
].join('|'), 'g')

export const markExact = (text) => String(text).includes('`')
  ? String(text)
  : String(text).replace(EXACT_WORDS, '`$&`')
