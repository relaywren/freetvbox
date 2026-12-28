import {computed, createApp, ref, watchEffect} from '/vendor/vue.runtime.esm-browser.prod.js'
import {$, toast} from '../dom.js'
import {awayDetails} from '../away.js'
import {countText, sizeText, tunerText} from '../format.js'
import {BLOCKED_NOTE, DURATION_NOTE, GROUP_NOTE, HOURS_NOTE, LIMIT_NOTE, NO_LOCK_NOTE, PIN_TIMES,
  RATING_LIMITS, UNLOCK_DURATIONS, UNRATED_CHOICES, UNRATED_NOTE, blockableChannels, changeParental,
  hourChoices, parental} from '../parental.js'
import {SETTINGS_GROUPS, pageAddress, pagesIn} from '../settings-routes.js'
import {ON_THE_TV, rowChoices, sectionsOf, shownRows, valueText} from '../settings-rows.js'
import {settingsMarks} from '../settings.js'
import {NO_RESPONSE, addressRows} from '../status-text.js'
import {canRestore, confirmRestore, removeDeveloperKey, saveSetting, settingsStore, statusStore}
  from '../stores/settings.js'
import {ExactText} from './exact-text.js'
import {TrashIcon} from './icons.js'
import {IndexRow} from './index-row.js'
import {KidsMenu} from './kids-view.js'
import {ChoiceRow, TimeField} from './setting-fields.js'
import {InternetSpeed, SignalGroups} from './status-checks-view.js'

export const mountSettingsViews = () => {
  createApp(SettingsIndex).mount($('settings-index'))
  createApp(SettingsGroup).mount($('settings-group'))
  createApp(StatusCards).mount($('settings-cards'))
  createApp(ParentalControls).mount($('parental-body'))
  createApp(KidsMenu).mount($('kids'))
  createApp(DeveloperState).mount($('developer-state'))
  createApp(DeveloperKeys).mount($('developer-keys'))
}

const SettingsIndex = {
  components: {IndexRow},
  template: `
    <div class="card index-list">
      <index-row v-for="group in groups" :key="group.key" :page="group.key" :label="group.label"
        :href="'#settings/' + group.key" :current="store.page.group === group.key" />
    </div>
  `,
  setup: () => ({groups: SETTINGS_GROUPS, store: settingsStore}),
}

const SettingText = {
  props: {label: String, note: String},
  template: `
    <span class="setting-text">
      <span class="setting-label">{{ label }}</span>
      <span v-if="note" class="setting-note">{{ note }}</span>
    </span>
  `,
}

const SettingRow = {
  components: {SettingText},
  props: {row: {type: Object, required: true}},
  template: `
    <div v-if="row.tvOnly" class="setting-row tv-only-row">
      <span class="setting-text">
        <span class="setting-label">{{ row.label }}</span>
        <span class="setting-note">{{ onTheTv }}</span>
      </span>
      <span v-if="known" class="setting-value">{{ valueText(row, value) }}</span>
    </div>
    <label v-else-if="row.choices" class="setting-row choice-row">
      <setting-text :label="row.label" :note="row.note" />
      <select class="select setting-select" :value="chosen" :disabled="saving"
        @change="choose($event.target)">
        <option v-for="(choice, index) in choices.slice(0, placeCount)" :key="index"
          :value="String(index)">{{ choice[1] }}</option>
        <optgroup v-if="choices.length > placeCount" label="Favourite channels">
          <option v-for="(choice, index) in choices.slice(placeCount)" :key="index"
            :value="String(placeCount + index)">{{ choice[1] }}</option>
        </optgroup>
      </select>
    </label>
    <label v-else class="setting-row switch-row">
      <setting-text :label="row.label" :note="row.note" />
      <input class="switch" type="checkbox" role="switch" :checked="Boolean(value)"
        :disabled="saving" @change="flip($event.target)">
    </label>
  `,
  setup(props) {
    const saving = ref(false)
    const value = computed(() => settingsStore.values[props.row.name])
    const known = computed(() => props.row.name in settingsStore.values)
    const choices = computed(() => rowChoices({row: props.row, value: value.value,
      channels: settingsStore.favourites,
      gigabytesPerHour: statusStore.reply?.freetvboxd?.sensors?.recording_gb_per_hour}))
    const placeCount = computed(() => props.row.channels
      ? props.row.choices.length
      : choices.value.length)
    const chosen = computed(() =>
      String(Math.max(0, choices.value.findIndex(([choice]) => choice === value.value))))
    const save = async ({wanted, shown}) => {
      saving.value = true
      try {
        await saveSetting(props.row.name, wanted)
      } catch (error) {
        shown()
        toast(error.message)
      } finally {
        saving.value = false
      }
    }
    const flip = (field) => save({wanted: field.checked,
      shown: () => { field.checked = Boolean(value.value) }})
    const choose = (field) => save({wanted: choices.value[Number(field.value)][0],
      shown: () => { field.value = chosen.value }})
    return {saving, value, known, choices, placeCount, chosen, flip, choose, valueText, onTheTv: ON_THE_TV}
  },
}

const SettingsGroup = {
  components: {IndexRow, SettingRow},
  template: `
    <template v-if="group">
      <div class="settings-sections">
        <p v-if="showsProblem" class="card detail">{{ store.problem }}</p>
        <template v-else-if="store.values">
          <section v-for="(section, index) in sections" :key="section.title ?? index"
            class="card settings-section">
            <h2 v-if="section.title" class="settings-section-title">{{ section.title }}</h2>
            <p v-if="section.note" class="detail settings-section-note">{{ section.note }}</p>
            <setting-row v-for="row in shownRows(section, store.values)" :key="row.name"
              :row="row" />
            <p v-if="section.footnote" class="detail settings-section-footnote">{{
              section.footnote }}</p>
          </section>
        </template>
      </div>
      <div v-if="pages.length" class="card index-list settings-links">
        <index-row v-for="page in pages" :key="page.key" :page="page.key" :label="page.label"
          :href="pageAddress(page)" />
      </div>
    </template>
  `,
  setup() {
    const store = settingsStore
    const group = computed(() => store.page.shownGroup)
    const sections = computed(() => sectionsOf(group.value))
    const pages = computed(() => pagesIn(group.value))
    const networkCardShowsIt = computed(() =>
      group.value === 'network' && Boolean(statusStore.reply) && !statusStore.reply.network)
    const showsProblem = computed(() => Boolean(store.problem) && !networkCardShowsIt.value)
    watchEffect(() => { $('settings-group').dataset.group = group.value ?? '' })
    return {store, group, sections, pages, pageAddress, shownRows, showsProblem}
  },
}

const PageCard = {
  props: {page: {type: String, required: true}, title: {type: String, required: true}},
  template: `
    <section :class="['card', marks]" :data-settings-page="page">
      <h2>{{ title }}</h2>
      <slot />
    </section>
  `,
  setup: (props) => ({marks: computed(() =>
    settingsMarks(props.page, props.title, settingsStore.page))}),
}

const InfoRow = {
  props: {label: String, value: String},
  template: `<div class="row"><span class="row-label">{{ label }}</span><span
    class="row-value">{{ value }}</span></div>`,
}

const StatusCards = {
  components: {ExactText, InfoRow, InternetSpeed, PageCard, SignalGroups},
  template: `
    <template v-if="reply">
      <page-card v-if="box?.player_stopped" class="stopped-player" page="status"
        :title="box.player_stopped.title">
        <p class="detail">{{ box.player_stopped.detail }}</p>
      </page-card>
      <page-card v-if="reply.disk" page="status" title="Storage">
        <div class="meter" role="meter" :aria-valuenow="used" aria-valuemin="0"
          aria-valuemax="100" aria-label="Disk used"><span
          :style="{width: used + '%'}"></span></div>
        <p class="detail">{{ sizeText(reply.disk.free_bytes) }} free of {{
          sizeText(reply.disk.total_bytes) }}</p>
      </page-card>
      <page-card page="status" title="Signal"><signal-groups /></page-card>
      <page-card page="status" title="Tuners">
        <template v-if="box">
          <info-row v-for="tuner in box.tuners" :key="tuner.tuner" :label="'Tuner ' + tuner.tuner"
            :value="tunerText(tuner)" />
        </template>
        <p v-else class="detail">{{ noResponse }}</p>
      </page-card>
      <page-card page="network" title="Network">
        <template v-if="reply.network">
          <info-row label="Connection" :value="connection" />
          <info-row v-for="[label, value] in addresses" :key="label" :label="label"
            :value="value" />
          <internet-speed />
        </template>
        <p v-else class="detail">{{ noResponse }}</p>
      </page-card>
      <page-card v-if="away" page="away-from-home" title="Away from home">
        <info-row v-for="[label, value] in away.rows" :key="label" :label="label" :value="value" />
        <p class="detail"><exact-text :text="away.detail" /></p>
      </page-card>
      <page-card page="status" title="Software">
        <info-row label="Freetvbox" :value="box?.version || noResponse" />
        <info-row label="Recorder" :value="recorder" />
        <button v-if="canRestore(box?.update)" class="button quiet" type="button"
          @click="confirmRestore(box.update)">Restore previous version</button>
      </page-card>
    </template>
  `,
  setup() {
    const reply = computed(() => statusStore.reply)
    const box = computed(() => reply.value?.freetvboxd)
    const used = computed(() => {
      const {free_bytes: free, total_bytes: total} = reply.value.disk
      return total ? Math.round(((total - free) / total) * 100) : 0
    })
    const connection = computed(() => {
      const {network} = reply.value
      const kind = {wifi: 'Wi-Fi', ethernet: 'Ethernet'}[network.kind] || 'Offline'
      return network.kind === 'wifi' && network.ssid ? `${kind} · ${network.ssid}` : kind
    })
    const addresses = computed(() => addressRows(reply.value.network))
    const away = computed(() => awayDetails(box.value?.tailnet))
    const recorder = computed(() =>
      reply.value.tvheadend?.sw_version?.split('~')[0] || NO_RESPONSE)
    return {reply, box, used, connection, addresses, away, recorder, sizeText, tunerText, canRestore,
      confirmRestore, noResponse: NO_RESPONSE}
  },
}

const ParentalControls = {
  components: {ChoiceRow, TimeField},
  template: `
    <p v-if="store.unavailable" class="detail">Change this on the TV.</p>
    <template v-else-if="store.state">
      <p class="detail">{{ notes.group }}</p>
      <p v-if="!store.state.lock_on" class="detail parental-lock-note">{{ notes.noLock }}</p>
      <choice-row label="Rating limit" :note="notes.limit" :choices="ratingLimits"
        :value="store.state.rating_limit" :busy="store.busy"
        @choose="(value) => change({rating_limit: value})" />
      <choice-row label="Programmes with no rating" :note="notes.unrated" :choices="unrated"
        :value="store.state.unrated_needs_pin" :busy="store.busy"
        @choose="(value) => change({unrated_needs_pin: value})" />
      <choice-row label="When the PIN is needed" :note="notes.hours" :choices="pinTimes"
        :value="store.state.pin_needed" :busy="store.busy"
        @choose="(value) => change({pin_needed: value})" />
      <div v-if="store.state.pin_needed === 'set_hours'" class="time-fields">
        <time-field label="From" :choices="fromChoices" :value="store.state.pin_from"
          :busy="store.busy" @choose="(value) => change({pin_from: value})" />
        <time-field label="Until" :choices="untilChoices" :value="store.state.pin_until"
          :busy="store.busy" @choose="(value) => change({pin_until: value})" />
      </div>
      <choice-row label="Unlock duration" :note="notes.duration" :choices="durations"
        :value="store.state.unlock_minutes" :busy="store.busy"
        @choose="(value) => change({unlock_minutes: value})" />
      <h3 class="settings-section-title">Blocked channels</h3>
      <p class="detail settings-section-note">{{ notes.blocked }}</p>
      <label v-for="channel in channels" :key="channel.uuid" class="setting-row switch-row">
        <span class="setting-text"><span class="setting-label"><span class="channel-number">{{
          channel.number }}</span>{{ channel.name }}</span></span>
        <input class="switch" type="checkbox" role="switch" :aria-label="'Block ' + channel.name"
          :checked="store.state.blocked_channels.includes(channel.uuid)" :disabled="store.busy"
          @change="block(channel, $event.target)">
      </label>
    </template>
  `,
  setup() {
    const channels = computed(() => blockableChannels(parental.channels))
    const clock = computed(() => settingsStore.values?.clock)
    const fromChoices = computed(() => hourChoices({clock: clock.value,
      other: parental.state.pin_until}))
    const untilChoices = computed(() => hourChoices({clock: clock.value,
      other: parental.state.pin_from}))
    const block = (channel, field) => {
      const blocked = field.checked
      field.checked = parental.state.blocked_channels.includes(channel.uuid)
      changeParental({channel: {uuid: channel.uuid, blocked}})
    }
    return {store: parental, channels, block, change: changeParental, ratingLimits: RATING_LIMITS,
      unrated: UNRATED_CHOICES, pinTimes: PIN_TIMES, durations: UNLOCK_DURATIONS, fromChoices,
      untilChoices, notes: {group: GROUP_NOTE, noLock: NO_LOCK_NOTE, limit: LIMIT_NOTE,
        unrated: UNRATED_NOTE, hours: HOURS_NOTE, duration: DURATION_NOTE, blocked: BLOCKED_NOTE}}
  },
}

const DeveloperState = {
  components: {ExactText},
  template: `<exact-text :text="text" />`,
  setup() {
    const text = computed(() => {
      const developer = statusStore.reply?.freetvboxd?.developer
      if (!statusStore.reply) return ''
      if (!developer) return NO_RESPONSE
      return developerStateText(developer, statusStore.developerKeys.length,
        statusStore.reply.network?.address)
    })
    return {text}
  },
}

const DeveloperKeys = {
  components: {TrashIcon},
  template: `
    <div v-for="key in keys" :key="key.id" class="episode">
      <div class="episode-text">
        <p class="episode-name">{{ key.name }}</p>
        <p class="detail">{{ key.type }}</p>
      </div>
      <button class="icon-button" type="button" :aria-label="'Remove ' + key.name"
        @click="remove(key)"><trash-icon /></button>
    </div>
  `,
  setup: () => ({keys: computed(() => statusStore.developerKeys), remove: removeDeveloperKey}),
}

const sshCommand = (address) => (address ? `\`ssh root@${address}\`` : 'SSH')

const developerStateText = (developer, count, address) => {
  if (developer.ready && !developer.applied) {
    return 'The sign-in keys did not update. Check the recordings disk, ' +
      'then choose SSH access on the TV again.'
  }
  if (!developer.enabled && count) {
    return 'Off. These keys do not work until you turn on SSH access on the TV ' +
      '(Settings › System › Developer).'
  }
  if (!developer.enabled) {
    return 'Off. To add an SSH key, turn on SSH access on the TV first ' +
      '(Settings › System › Developer).'
  }
  if (!developer.ready) {
    return 'On, but developer keys do not work because this box has no maintenance key. ' +
      'Run the Freetvbox installer again with an SSH key.'
  }
  return count
    ? `On. ${countText(count, 'key')} added. Sign in with ${sshCommand(address)}.`
    : 'On. Paste a public key below to let you or an AI agent sign in with SSH.'
}
