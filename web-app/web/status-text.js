import {FACT_SEPARATOR, countText, megahertzText, timeText} from './format.js'

export const NO_RESPONSE = 'No response from the box.'
export const CHECKED_NOW_SECONDS = 60
export const ALL_TUNERS_RECORDING =
  'All tuners are recording. Check again after a recording finishes'

export const signalSummary = (signal) => {
  const weak = (signal?.groups ?? []).filter((group) => group.weak)
  if (!weak.length) return ''
  if (weak.length > 2) return `Weak on ${weak.length} channel groups`
  return `Weak on ${weak.map(({name}) => name).join(' and ')}`
}

const LINK_LABELS = [['ethernet', 'Ethernet address'], ['wifi', 'Wi-Fi address']]

export const addressRows = (network) => {
  const rows = LINK_LABELS.filter(([link]) => network[link])
    .map(([link, label]) => [label, linkAddressText(network[link])])
  if (rows.length) return rows
  return network.address ? [['Address', network.address]] : []
}

const linkAddressText = ({address, uses_fixed: usesFixed}) => {
  if (!address) return 'Not connected'
  return [address, usesFixed ? 'Fixed' : 'Automatic'].join(FACT_SEPARATOR)
}

export const signalRow = (group, clock, now = Date.now() / 1000) => ({
  key: group.frequency,
  names: keptWhole(group.names),
  tuning: [megahertzText(group.frequency), checkedText(group, clock, now)]
    .join(FACT_SEPARATOR),
  reading: readingText(group),
  errors: group.checked && group.locked ? errorsText(group.errors) : '',
  weak: Boolean(group.checked && group.weak),
  hasErrors: group.errors > 0,
  percent: group.checked && group.locked ? group.strength : 0,
})

export const speedText = (speed, clock) => {
  if (speed?.state === 'testing') return `Testing · ${countText(speed.seconds_left, 'second')} left`
  if (speed?.state === 'failed') return 'No internet connection'
  if (speed?.state !== 'done') return 'Not tested'
  return `${speed.megabits_per_second} Mbps${FACT_SEPARATOR}tested ${
    timeText(speed.tested_at, clock)}`
}

export const speedNote = (speed) => ({
  done: 'Enough for logos, updates and voice search.',
  failed: 'Live TV and recordings work without the internet.',
})[speed?.state] ?? ''

const keptWhole = (names) => names.split(', ')
  .map((name) => name.replaceAll(' ', '\u00a0')).join(', ')

const checkedText = (group, clock, now) => {
  if (!group.checked) return 'not checked yet'
  if (group.checked_seconds_ago < CHECKED_NOW_SECONDS) return 'checked now'
  return `checked ${timeText(now - group.checked_seconds_ago, clock)}`
}

const readingText = (group) => group.checked && group.locked
  ? `${group.weak ? 'Weak' : 'Strong'} · ${group.strength}%`
  : 'No reading'

const errorsText = (errors) => errors ? `${countText(errors, 'error')} in the last hour` : 'No errors'
