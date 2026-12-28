export const INSTALL_PHASES = [
  'Check the box',
  'Copy Freetvbox to the box',
  'Restart the box',
  'Set up the recorder',
  'Find TV channels',
  'Record a 30-second test',
  'Bring in your recordings and settings',
  'Restart and check'
]

export const INSTALL_SECONDS = [20, 60, 60, 360, 300, 90, 120, 60]
export const UNINSTALL_SECONDS = [10, 20, 60, 120, 90]

export const roundedMinutes = (seconds) =>
  Math.max(SHOWN_MINUTES, Math.round(seconds / 60 / SHOWN_MINUTES) * SHOWN_MINUTES)

export const usualMinutes = (seconds = INSTALL_SECONDS) =>
  roundedMinutes(seconds.reduce((sum, each) => sum + each, 0))

const SHOWN_MINUTES = 5
const UNINSTALL_PHASE = 'Uninstall Freetvbox'
const FETCH_PHASE = 'Start the Fetch software'

export const UNINSTALL_PHASES = [
  'Check the box',
  'Get the box ready',
  'Restart the box',
  UNINSTALL_PHASE,
  FETCH_PHASE
]

export const FINISH_PHASES = [
  'Check the box',
  'Finish the uninstall',
  FETCH_PHASE
]

export const FOLLOW_PHASES = [
  UNINSTALL_PHASE,
  FETCH_PHASE
]

export const BRING_IN_PHASES = [
  'Check the box',
  'Bring in your recordings and settings',
  'Finish'
]

export const DRIVE_PHASES = [
  'Check again that the hard drive is empty',
  'Set up the hard drive',
  'Write and read a test file'
]

export const FOLLOW_LABEL = 'Follow the uninstall on the box'
export const FETCH_LABEL = 'Wait for the box to start the Fetch software'

const INSTALL_LABELS = [
  [/^Connect to the box at /, 0],
  [/^Check the box$/, 0],
  [/^Check the box libraries/, 0],
  [/^Read the recordings and settings on the hard drive$/, 0],
  [/^Save the box details and logins on this computer$/, 0],
  [/^Copy settings from the old mighty folder$/, 0],
  [/^Back up the boot settings on the box$/, 0],
  [/^Save a copy of the Fetch settings on the box$/, 0],
  [/^Copy Freetvbox to the box$/, 1],
  [/^Set the Freetvbox start-up picture$/, 1],
  [/^Set the boot settings /, 1],
  [/^Restart the box$/, 2],
  [/^Wait for the box to come back on the network$/, 2],
  [/^Reconnect at /, 2],
  [/^Check that everything started after the restart$/, 2],
  [/^Remove the files of the old Freetvbox version$/, 2],
  [/^Save the release source for updates$/, 3],
  [/^Copy game art$/, 3],
  [/^Build Alpine Linux on the box/, 3],
  [/^Install the SSH key for this computer$/, 3],
  [/^Start TVHeadend$/, 3],
  [/^Read the TVHeadend login from the box$/, 3],
  [/^Confirm the boot settings once SSH works$/, 3],
  [/^Set up voice search/, 3],
  [/^Find TV channels on each frequency/, 4],
  [/^Set up TVHeadend and scan channels$/, 4],
  [/^Record a 30 second test$/, 5],
  [/^Wait for TVHeadend to restart with the live channel list$/, 5],
  [/^Try live TV, a channel change and the test recording$/, 5],
  [/^Restore the kept recordings and settings$/, 6],
  [/^Restore the settings from /, 6],
  [/^Read the Fetch recordings and settings$/, 6],
  [/^Import old Fetch recordings$/, 6],
  [/^Fix the imported recordings$/, 6],
  [/^Add the series recordings$/, 6],
  [/^Save the favourite channels in /, 6],
  [/^Save the settings in /, 6],
  [/^Import the Fetch parental lock$/, 6],
  [/^Copy the welcome video$/, 6],
  [/^Copy the hard drive message to the box$/, 6],
  [/^Restart once more to prove everything starts by itself$/, 7],
  [/^Remove the old mighty folder and link$/, 7],
  [/^Read the Wi-Fi address$/, 7]
]

const UNINSTALL_LABELS = [
  [/^Connect to the box at /, 0],
  [/^Read what the uninstall would do$/, 0],
  [/^Copy the Fetch start-up setting to the box$/, 1],
  [/^Copy the uninstall start-up files to the box$/, 1],
  [/^Read the settings to keep$/, 1],
  [/^Start the uninstall and restart the box$/, 2],
  [/^Follow the uninstall on the box$/, 3],
  [/^Wait for the box to start the Fetch software$/, 4]
]

const FINISH_LABELS = [
  [/^Connect to the box at /, 0],
  [/^Copy the Fetch start-up setting to the box$/, 0],
  [/^Run the remaining uninstall steps$/, 1],
  [/^Wait for the box to start the Fetch software$/, 2]
]

const FOLLOW_LABELS = [
  [/^Follow the uninstall on the box$/, 0],
  [/^Wait for the box to start the Fetch software$/, 1]
]

const BRING_IN_LABELS = [
  [/^Connect to the box at /, 0],
  [/^Read the TVHeadend login from the box$/, 0],
  [/^Save a copy of the Fetch settings on the box$/, 0],
  [/^Restore the kept recordings and settings$/, 1],
  [/^Read the Fetch recordings and settings$/, 1],
  [/^Import old Fetch recordings$/, 1],
  [/^Add the series recordings$/, 1],
  [/^Save the favourite channels in /, 1],
  [/^Save the settings in /, 1],
  [/^Import the Fetch parental lock$/, 1],
  [/^Restart the box to use the settings$/, 2]
]

const DRIVE_LABELS = [
  [/^Connect to the box at /, 0],
  [/^Check the box$/, 0],
  [/^Check the box libraries/, 0],
  [/^Check again that the hard drive is empty$/, 0],
  [/^Set up the hard drive$/, 1],
  [/^Write and read a test file on the hard drive$/, 2]
]

const STEP_LINES = [
  [/^Save a copy of the Fetch settings on the box$/, 'Saving a copy of the Fetch settings'],
  [/^Wait for the box to come back on the network$/,
    'The TV goes black for a bit, then the picture comes back'],
  [/^Reconnect at /, 'The box is back'],
  [/^Copy game art$/, 'Copying the pictures for the games'],
  [/^Build Alpine Linux on the box/, 'Downloading the recorder'],
  [/^Start TVHeadend$/, 'Starting the recorder'],
  [/^Set up voice search/, 'Downloading voice search'],
  [/^Find TV channels on each frequency/, 'Looking for a signal'],
  [/^Record a 30 second test$/, 'Recording 30 seconds of TV'],
  [/^Wait for TVHeadend to restart with the live channel list$/, 'Checking the channel list'],
  [/^Try live TV, a channel change and the test recording$/, 'Trying live TV and the recording'],
  [/^Restore the kept recordings and settings$/, 'Restoring your recordings and settings'],
  [/^Restore the settings from /, 'Restoring your settings'],
  [/^Read the Fetch recordings and settings$/, 'Looking for recordings and settings from Fetch'],
  [/^Copy the welcome video$/, 'Copying the welcome video'],
  [/^Restart once more to prove everything starts by itself$/, 'The TV goes black for a bit, then the picture comes back'],
]

export const LABELS_WITHOUT_PHASE = [
  /^Check this network for a box from an earlier install$/,
  /^Put the box back to Service Mode with the Fetch software$/,
  /^Turn the Settings lock off$/,
  /^Search this network for Freetvbox$/,
  /^Delete kept set /
]

export const installPlan = {phases: INSTALL_PHASES, labels: INSTALL_LABELS}

export const uninstallPlan = {phases: UNINSTALL_PHASES, labels: UNINSTALL_LABELS}

export const finishPlan = {phases: FINISH_PHASES, labels: FINISH_LABELS}

export const followPlan = {phases: FOLLOW_PHASES, labels: FOLLOW_LABELS}

export const bringInPlan = {phases: BRING_IN_PHASES, labels: BRING_IN_LABELS}

export const drivePlan = {phases: DRIVE_PHASES, labels: DRIVE_LABELS}

export const phaseOfLabel = ({plan, label}) =>
  plan.labels.find(([pattern]) => pattern.test(label))?.[1] ?? null

export const stepLine = (label) =>
  STEP_LINES.find(([pattern]) => pattern.test(label))?.[1] ?? null
