import {reactive} from '/vendor/vue.runtime.esm-browser.prod.js'
import {api, copyText, toast} from './dom.js'

export const tunerSharingStore = reactive({watching: []})

export const refreshTunerSharing = async () => {
  try {
    tunerSharingStore.watching = watchingInApp(await api('GET', 'media'))
  } catch (error) {
    if (error.status === 401) throw error
    tunerSharingStore.watching = []
  }
}

export const watchingInApp = ({app_channels: channels = []}) => channels

export const copyTunerAddress = async (address) =>
  toast(await copyText(address) ? 'Address copied' : 'Select the address, then copy it.')
