import {FINISH_LATE_CHOICES, KEEP_CHOICES, START_EARLY_CHOICES, keepText, minutesText,
  wholeGigabytesText} from './format.js'

export const ON_THE_TV = 'Change this on the TV.'

const BUTTON_CHOICES = [['nothing', 'Nothing'], ['live_tv', 'Live TV'], ['guide', 'Guide'],
  ['recordings', 'Recordings'], ['radio', 'Radio'], ['games', 'Games'], ['search', 'Search']]

const extraButtonRows = Array.from({length: 8}, (_, index) => ({
  name: `extra_button_${index + 1}`, label: `Extra button ${index + 1}`, choices: BUTTON_CHOICES,
  channels: true, onlyWhenKnown: true}))

const SKIP_CHOICES = [[10, '10 seconds'], [30, '30 seconds'], [120, '2 minutes'],
  [300, '5 minutes']]

const TYPICAL_GIGABYTES_PER_HOUR = 2
const LIVE_PAUSE_FILE_MINUTES = 10

const minuteChoices = (values) => values.map((minutes) => [minutes, minutesText(minutes)])

export const SETTING_SECTIONS = [
  {group: 'system', rows: [
    {name: 'clock', label: 'Clock', choices: [[12, '12-hour'], [24, '24-hour']]},
    {name: 'auto_update', label: 'Install updates automatically'},
  ]},
  {group: 'channels', rows: [
    {name: 'favourites_only', label: 'Shown in Live TV and Guide',
      choices: [[false, 'All channels'], [true, 'Favourite channels only']]},
    {name: 'channel_filter', label: 'HD and SD',
      choices: [['all', 'All channels'], ['hd', 'HD only'], ['sd', 'SD only']]},
  ]},
  {group: 'channels', title: 'Radio', rows: [
    {name: 'radio_menu', label: 'Show radio in the menu'},
    {name: 'favourites_only_radio', label: 'Shown in Radio',
      choices: [[false, 'All stations'], [true, 'Favourite stations only']]},
  ]},
  {group: 'channels', title: 'Radio screen', rows: [
    {name: 'radio_move', label: 'Move the details', choices: [['every_minute', 'Every minute'],
      ['every_5_minutes', 'Every 5 minutes'], ['every_15_minutes', 'Every 15 minutes']]},
    {name: 'radio_dim', label: 'Dim the details', choices: [['2_minutes', 'After 2 minutes'],
      ['5_minutes', 'After 5 minutes'], ['10_minutes', 'After 10 minutes'], ['never', 'Never']]},
    {name: 'radio_black', label: 'Turn the screen black', choices: [
      ['10_seconds', 'After 10 seconds'], ['15_minutes', 'After 15 minutes'],
      ['30_minutes', 'After 30 minutes'], ['60_minutes', 'After an hour'], ['never', 'Never']]},
  ]},
  {group: 'channels', title: 'Logos and pictures', note: 'Needs an internet connection.', rows: [
    {name: 'channel_logos', label: 'Channel logos'},
    {name: 'programme_pictures', label: 'Programme pictures and episode text'},
  ]},
  {group: 'picture-and-sound', title: 'Subtitles and audio', rows: [
    {name: 'subtitles', label: 'Subtitles'},
    {name: 'subtitle_size', label: 'Size', choices: [['standard', 'Standard'], ['large', 'Large']]},
    {name: 'subtitle_colour', label: 'Text colour',
      choices: [['white', 'White'], ['yellow', 'Yellow']]},
    {name: 'subtitle_background', label: 'Background', choices: [['box', 'Box'],
      ['rounded_box', 'Rounded box'], ['see_through', 'See-through box'],
      ['rounded_see_through', 'Rounded see-through box'], ['outline', 'Outline with shadow']]},
    {name: 'prefer_audio_description', label: 'Prefer audio description',
      note: 'A narrator describes what happens on screen. On some ABC and SBS programmes.'},
  ]},
  {group: 'picture-and-sound', title: 'Picture', rows: [
    {name: 'resolution', label: 'Resolution', tvOnly: true, choices: [
      ['automatic', 'Automatic'], ['1080p', '1080p'], ['1080i', '1080i'], ['720p', '720p']]},
    {name: 'four_three', label: '4:3 programmes',
      note: 'For older programmes made for square TVs. Widescreen programmes stay the same.',
      choices: [['bars', 'Black bars at the sides'], ['fill', 'Fill the screen'],
        ['stretch', 'Stretch']]},
    {name: 'picture_rate', label: 'Picture rate', tvOnly: true,
      choices: [[50, '50 Hz'], [60, '60 Hz']]},
  ]},
  {group: 'picture-and-sound', title: 'Sound', rows: [
    {name: 'surround_sound', label: 'Surround sound',
      note: 'Choose Stereo only if some channels have no sound.',
      choices: [['automatic', 'Automatic'], ['stereo_only', 'Stereo only']]},
  ]},
  {group: 'picture-and-sound', title: 'Screensaver', rows: [
    {name: 'screensaver', label: 'Screensaver'},
    {name: 'screensaver_minutes', label: 'Start after', choices: minuteChoices([5, 10, 15, 30])},
    {name: 'screensaver_corner_goals', label: 'Corner goals', choices: [['off', 'Off'],
      ['rarely', 'Rarely'], ['sometimes', 'Sometimes'], ['often', 'Often']]},
  ]},
  {group: 'picture-and-sound', rows: [
    {name: 'menu_title', label: 'Menu title', note: 'Type a custom title on the TV.',
      choices: [['freetvbox', 'Freetvbox'], ['greeting', 'Greeting'], ['custom', 'Custom title']]},
    {name: 'menu_title_fade', label: 'Fade the menu title to grey'},
    {name: 'menu_sounds', label: 'Play menu sounds'},
  ]},
  {group: 'picture-and-sound', title: 'Scroll bars', rows: [
    {name: 'hide_scroll_bars', label: 'Show scroll bars',
      choices: [[false, 'Always'], [true, 'Only while scrolling']]},
    {name: 'scroll_bar_inset', label: 'Ends', choices: [[0, 'Level with the rows'],
      ...[1, 2, 3, 4, 5, 6, 8, 12].map((pixels) =>
        [pixels, `${pixels} ${pixels === 1 ? 'pixel' : 'pixels'} shorter`])]},
  ]},
  {group: 'recordings', title: 'Extra recording time', rows: [
    {name: 'record_start_early', label: 'Start early', choices: minuteChoices(START_EARLY_CHOICES)},
    {name: 'record_finish_late', label: 'Finish late',
      choices: minuteChoices(FINISH_LATE_CHOICES)},
    {name: 'follow_late_programmes', label: 'Keep recording when a programme runs late',
      note: 'If a programme runs late, the recording continues to the new end time.'},
  ]},
  {group: 'recordings', rows: [
    {name: 'keep_episodes', label: 'Episodes to keep',
      choices: KEEP_CHOICES.map((keep) => [keep, keepText(keep)])},
    {name: 'watch_channels', label: 'Watchlist channels',
      choices: [['both', 'Both'], ['hd', 'HD only'], ['sd', 'SD only']]},
  ]},
  {group: 'recordings', title: 'Playback', rows: [
    {name: 'skip_back_seconds', label: 'Skip back', choices: SKIP_CHOICES},
    {name: 'skip_forward_seconds', label: 'Skip forward', choices: SKIP_CHOICES},
    {name: 'play_next_episode', label: 'Play the next episode automatically'},
    {name: 'live_pause_hours', label: 'Pause and rewind live TV',
      note: 'Live TV can go back this far, or to when you chose the channel.',
      choices: [[1, 'Up to 1 hour'], [2, 'Up to 2 hours'], [4, 'Up to 4 hours']],
      showsDiskUse: true},
  ]},
  {group: 'recordings', title: 'Ad break detection', rows: [
    {name: 'ad_break_detection', label: 'Find ad breaks'},
    {name: 'skip_ad_breaks', label: 'Skip ad breaks automatically'},
  ]},
  {group: 'recordings', title: 'Share recordings', rows: [
    {name: 'dlna_sharing', label: 'Share with other devices', tvOnly: true},
  ]},
  {group: 'recordings', title: 'Disk space', note: 'When space runs low, recordings in Deleted go ' +
    'first, oldest to newest. Next, watched recordings go 7 days after watching. Protected ' +
    'recordings stay.', rows: [
    {name: 'make_room_for_recordings', label: 'Make room for new recordings'},
    {name: 'auto_delete_watched', label: 'Auto-delete watched recordings',
      note: 'Deletes each recording 7 days after you finish watching it.'},
    {name: 'keep_deleted_recordings', label: 'Keep deleted recordings'},
  ]},
  {group: 'power-and-remote', title: 'Power', rows: [
    {name: 'tv_control', label: 'TV power', note: 'Turn the TV on and off with Freetvbox.'},
    {name: 'follow_tv_standby', label: 'Standby with the TV',
      note: 'Go to standby when the TV turns off.'},
    {name: 'standby_after_minutes', label: 'Standby after no use',
      choices: [[0, 'Off'], [60, '1 hour'], [120, '2 hours'], [240, '4 hours']]},
  ]},
  {group: 'power-and-remote', rows: [
    {name: 'bluetooth', label: 'Fetch Bluetooth remote', tvOnly: true},
    {name: 'voice_search', label: 'Voice search'},
    {name: 'tv_remote', label: 'Use the TV remote'},
    {name: 'remote_learning', label: 'Use another remote', tvOnly: true},
  ]},
  {group: 'power-and-remote', title: 'Remote buttons',
    note: 'Press one of these buttons at any time to open the place you choose.',
    footnote: 'Add or remove buttons on the TV.', rows: [
      {name: 'netflix_button', label: 'Netflix button', choices: BUTTON_CHOICES, channels: true},
      {name: 'apps_button', label: 'Apps button', choices: BUTTON_CHOICES, channels: true},
      ...extraButtonRows,
    ]},
  {group: 'network', rows: [
    {name: 'wifi', label: 'Wi-Fi', tvOnly: true},
    {name: 'ip_address', label: 'IP address', tvOnly: true},
    {name: 'network_symbol_always', label: 'Always show network symbol',
      note: 'The symbol is near the clock on the TV. When this is off, it shows for a moment ' +
        'when the connection changes, and for as long as there is no connection.'},
  ]},
  {group: 'games', rows: [
    {name: 'games_menu', label: 'Show games in the menu'},
    {name: 'games_free_play', label: 'Allow free play'},
    {name: 'game_fill_screen', label: 'Picture size',
      choices: [[false, 'Sharp pixels'], [true, 'Fill the screen']]},
    {name: 'game_background_effects', label: 'Show background effects'},
  ]},
]

export const sectionsOf = (group) => SETTING_SECTIONS.filter((section) => section.group === group)

export const shownRows = ({rows}, values) =>
  rows.filter(({name, onlyWhenKnown}) => !onlyWhenKnown || name in values)

export const choicesFor = (row, value) => {
  const known = value === undefined || row.choices.some(([choice]) => choice === value)
  return known ? row.choices : [...row.choices, [value, String(value)]]
}

export const channelChoices = (channels) => channels
  .filter(({radio}) => !radio)
  .map(({uuid, number, name}) => [`channel:${uuid}`, `${number} ${name}`])

export const livePauseGigabytes = (hours, gigabytesPerHour) =>
  Math.ceil((gigabytesPerHour || TYPICAL_GIGABYTES_PER_HOUR) *
    (hours * 60 + LIVE_PAUSE_FILE_MINUTES) / 60)

const diskUseChoices = (choices, gigabytesPerHour) => choices.map(([hours, text]) =>
  [hours, `${text}, about ${
    wholeGigabytesText(livePauseGigabytes(hours, gigabytesPerHour))}`])

export const rowChoices = ({row, value, channels, gigabytesPerHour}) => {
  if (row.channels) {
    return choicesFor({choices: [...row.choices, ...channelChoices(channels)]}, value)
  }
  if (row.showsDiskUse) {
    return choicesFor({choices: diskUseChoices(row.choices, gigabytesPerHour)}, value)
  }
  return choicesFor(row, value)
}

export const valueText = (row, value) => {
  if (!row.choices) return value ? 'On' : 'Off'
  return choicesFor(row, value).find(([choice]) => choice === value)?.[1] ?? ''
}
