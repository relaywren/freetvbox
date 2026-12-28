import {computed, createApp, onMounted, onUnmounted, ref, watch} from '/vendor/vue.runtime.esm-browser.prod.js'
import {toast} from '../dom.js'
import {setSettingsSummary} from '../settings.js'
import {onOff} from '../settings-routes.js'
import {saveSetting, settingsStore, statusStore} from '../stores/settings.js'
import {ChoiceRow} from './setting-fields.js'
import {copyTunerAddress, refreshTunerSharing, tunerSharingStore} from '../tuner-sharing.js'

const REFRESH_MS = 10000

export const mountTunerSharingView = (target) => createApp(TunerSharingView).mount(target)

const COUNTS = [[1, '1 channel'], [2, '2 channels'], [3, '3 channels'], [4, '4 channels']]

const TunerSharingView = {
  components: {ChoiceRow},
  template: `
    <section class="card">
      <p class="detail">Plex and Jellyfin can show live TV from this box on your home network.</p>
      <p class="detail">The TV and your recordings always come first. If one of them needs a tuner, a
        channel in Plex or&nbsp;Jellyfin&nbsp;stops.</p>
      <p v-if="on && store.watching.length" class="tuner-sharing-now">In use now: {{
        store.watching.join(', ') }}</p>
      <button v-if="on === false" class="button primary" type="button" :disabled="saving"
        @click="turn(true)">Turn on</button>
      <button v-if="on" class="button danger" type="button" :disabled="saving"
        @click="turn(false)">Turn off</button>
    </section>
    <section v-if="on" class="card settings-section">
      <choice-row label="Channels at the same time" note="Each channel can use one of the 4 tuners."
        :choices="counts" :value="count" :busy="saving" @choose="chooseCount" />
    </section>
    <section v-if="on" class="card">
      <h2>Address</h2>
      <p class="tuner-sharing-address">{{ address || 'Not connected' }}</p>
      <p v-if="address" class="detail">Tuner type: HDHomeRun</p>
      <button v-if="address" class="button quiet" type="button"
        @click="copyTunerAddress(address)">Copy the address</button>
    </section>
    <section v-if="on" class="card">
      <h2>Set it up</h2>
      <p class="detail"><strong>Plex:</strong> open Settings, then Live TV &amp; DVR, and
        add&nbsp;a&nbsp;tuner.</p>
      <p class="detail"><strong>Jellyfin:</strong> open Dashboard, then Live TV, and add a
        tuner&nbsp;device.</p>
      <p class="detail">Record on Freetvbox, not in these apps. A recording in Plex or Jellyfin also
        stops when the box needs&nbsp;the&nbsp;tuner.</p>
    </section>
  `,
  setup() {
    const saving = ref(false)
    const on = computed(() => settingsStore.values?.share_tuners)
    const count = computed(() => settingsStore.values?.share_tuner_count ?? 1)
    const address = computed(() => statusStore.reply?.network?.address ?? '')
    watch(on, (sharing) => {
      if (sharing !== undefined) setSettingsSummary('plex-and-jellyfin', onOff(sharing))
    }, {immediate: true})
    const save = async (name, wanted) => {
      saving.value = true
      try {
        await saveSetting(name, wanted)
        await refreshTunerSharing()
      } catch (error) {
        toast(error.message)
      } finally {
        saving.value = false
      }
    }
    const turn = (wanted) => save('share_tuners', wanted)
    const chooseCount = (wanted) => save('share_tuner_count', wanted)
    const refreshWhileShown = () => {
      if (settingsStore.page.key === 'plex-and-jellyfin' && on.value && !document.hidden) {
        refreshTunerSharing().catch(() => {})
      }
    }
    let timer = 0
    onMounted(() => { timer = setInterval(refreshWhileShown, REFRESH_MS) })
    onUnmounted(() => clearInterval(timer))
    return {store: tunerSharingStore, counts: COUNTS, saving, on, count, address, turn, chooseCount,
      copyTunerAddress}
  },
}
