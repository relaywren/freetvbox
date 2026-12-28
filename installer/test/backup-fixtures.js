const UUIDS = {abc: 'a'.repeat(32), sbs: 'b'.repeat(32), rule: 'c'.repeat(32), watch: 'd'.repeat(32)}

const channel = (uuid, number, name) => ({uuid, number, name})

export const goodBackup = () => ({
  format: 'freetvbox-backup', version: 1, freetvbox: '0.126.0', saved_at: 1797900000,
  settings: {clock: '24', menu_title_name: 'Café télé', subtitles: '1',
    follow_late_programmes: '0', live_pause_hours: '2',
    skip_back_seconds: '10', skip_forward_seconds: '300', kids_intro: '0', kids_intro_music: '1',
    network_symbol_always: '0',
    from_a_later_version: '3'},
  favourites: [channel(UUIDS.sbs, 3, 'SBS ONE'), channel(UUIDS.abc, 2, 'ABC TV')],
  hidden_channels: [channel(UUIDS.abc, 20, 'ABC TV HD')],
  series: [
    {id: UUIDS.rule, channel: channel(UUIDS.abc, 2, 'ABC TV'), rule: {
      name: 'Harbour Patrol', title: '^Harbour Patrol( ?[-:(].*)?$', comment: 'freetvbox',
      enabled: true, fulltext: false, start: 'Any', start_window: 'Any', start_extra: 5,
      stop_extra: 15, pri: 2, record: 0, maxcount: 0, weekdays: [1, 2, 3, 4, 5, 6, 7]}},
    {id: UUIDS.watch, rule: {name: 'Vera', title: '^Vera( ?[-:(].*)?$',
      comment: 'freetvbox watch', enabled: false, start_extra: 2, stop_extra: 10}},
  ],
  series_left_out: [],
  priority: ['one-offs', UUIDS.watch, UUIDS.rule],
  remote_keys: {up: '0000c200', down: '0000c400', left: '0000c100', right: '0000c300',
    ok: '00001004', back: '0000d500', volup: '00000000', voldown: '00000000'},
  remote_buttons: {netflix: {place: 'guide'},
    apps: {place: 'channel', channel: channel(UUIDS.sbs, 3, 'SBS ONE')}},
})

const changed = (change) => {
  const backup = goodBackup()
  change(backup)
  return JSON.stringify(backup)
}

const firstRule = (backup) => backup.series[0].rule

export const NOT_BACKUPS = {
  'an empty object': '{}',
  'a list': '[]',
  'a web page': '<!doctype html><title>Sign in</title>',
  'half of a backup': JSON.stringify(goodBackup()).slice(0, 700),
  'text after the end': `${JSON.stringify(goodBackup())} {}`,
  'very deep nesting': `{"format":"freetvbox-backup","version":1,"settings":${
    '['.repeat(50000)}${']'.repeat(50000)}}`,
  'another format': changed((backup) => { backup.format = 'freetvbox-kept-settings' }),
}

export const DAMAGED_BACKUPS = Object.fromEntries(Object.entries({
  'no settings': (backup) => { delete backup.settings },
  'settings as a list': (backup) => { backup.settings = [] },
  'a number as a setting': (backup) => { backup.settings.clock = 24 },
  'a line break in a setting': (backup) => {
    backup.settings.menu_title_name = 'TV\naway_from_home=1'
  },
  'a line break in a setting name': (backup) => { backup.settings['clock=12\nx'] = '1' },
  'text in a number setting': (backup) => { backup.settings.clock = '12; reboot' },
  'a huge number': (backup) => { backup.settings.clock = '99999999999999999999' },
  'a number of 2,000 digits': (backup) => { backup.settings.clock = '0'.repeat(1999) + '1' },
  'favourites as an object': (backup) => { backup.favourites = {} },
  'a tab in a channel name': (backup) => { backup.favourites[0].name = 'SBS\t1\tFake' },
  'a path as a channel id': (backup) => { backup.favourites[0].uuid = '../../etc/passwd' },
  'too many favourites': (backup) => {
    backup.favourites = Array.from({length: 401}, () => backup.favourites[0])
  },
  'a negative channel number': (backup) => { backup.hidden_channels[0].number = -1 },
  'a bad version': (backup) => { backup.version = 'one' },
  'no date': (backup) => { delete backup.saved_at },
  'a date of zero': (backup) => { backup.saved_at = 0 },
  'a bad date': (backup) => { backup.saved_at = -5 },
  'an unknown rule field': (backup) => { firstRule(backup).directory = '/etc' },
  'a rule with another recorder profile': (backup) => { firstRule(backup).config_name = 'x' },
  'a rule with no title': (backup) => { firstRule(backup).title = '' },
  'a list of left-out series without ids': (backup) => { backup.series_left_out = [{name: 'x'}] },
  'no list of left-out series': (backup) => { delete backup.series_left_out },
  'too many settings': (backup) => {
    for (let i = 0; i < 401; i++) backup.settings[`extra_${i}`] = '1'
  },
  'extra time of a month': (backup) => { firstRule(backup).stop_extra = 43200 },
  'half a minute': (backup) => { firstRule(backup).start_extra = 1.5 },
  'an eighth weekday': (backup) => { firstRule(backup).weekdays = [8] },
  'a start time of 25:00': (backup) => { firstRule(backup).start = '25:00' },
  'a switch as text': (backup) => { firstRule(backup).enabled = 'yes' },
  'a null channel': (backup) => { backup.series[0].channel = null },
  'too many series': (backup) => {
    backup.series = Array.from({length: 201}, () => backup.series[0])
  },
  'a priority that is not an id': (backup) => { backup.priority = ['../x'] },
  'no Up key': (backup) => { delete backup.remote_keys.up },
  'one code for two keys': (backup) => { backup.remote_keys.down = backup.remote_keys.up },
  'an extra button with the code of a remote key': (backup) => {
    backup.remote_buttons = {extra_1: {place: 'games', code: backup.remote_keys.ok}}
  },
  'an unknown key': (backup) => { backup.remote_keys.power = '00000001' },
  'a code that is not a code': (backup) => { backup.remote_keys.ok = '1004\nup 0' },
  'an unknown button': (backup) => { backup.remote_buttons.red = {place: 'guide'} },
  'an unknown place': (backup) => { backup.remote_buttons.netflix = {place: 'shell'} },
  'a place with a channel it does not use': (backup) => {
    backup.remote_buttons.netflix.channel = backup.favourites[0]
  },
}).map(([name, change]) => [name, changed(change)]))

const good = JSON.stringify(goodBackup())
const doubled = (key, second) => good.replace(`"${key}":`, `"${key}":${second},"${key}":`)

export const REPEATED_KEYS = {
  'the title of a rule twice': doubled('title', '"(a+)+$"'),
  'the title twice, once as escapes': good.replace('"title":',
    '"\\u0074itle":"(a+)+$","title":'),
  'a setting twice': doubled('clock', '"12"'),
  'the settings twice': doubled('settings', '{}'),
  'a key twice in a channel': doubled('number', '1'),
}

export const FOREIGN_TITLES = ['^(a+)+$', '.*.*.*.*.*x', '^Vera', 'Vera|News', '\\d+',
  '^Vera( ?[-:(].*)?$x', '\\bVera\\b.*']
export const BOX_TITLES = ['^Vera( ?[-:(].*)?$', '^What\\?( ?[-:(].*)?$', '\\bgrand final\\b',
  '\\bC\\+\\+', 'Café']

export const NEWER_BACKUP = changed((backup) => { backup.version = 2 })

export const LEFT_OUT_SETTINGS = changed((backup) => {
  Object.assign(backup.settings, {away_from_home: '1', share_tuners: '1',
    share_tuner_count: '4', resolution: '1', picture_rate: '1'})
})
