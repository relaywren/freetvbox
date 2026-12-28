import {reachBox, hasUnreachedBox} from '../../installer/src/reach.js'
import {findHiddenBoxes} from '../../installer/src/find-hidden-box.js'
import {createNote} from '../../installer/src/reach-note.js'
import {findEveryBox, probeEveryBox} from '../../installer/src/silent-box.js'
import {install, findBoxAgain, requireInstallable, connectToBox} from '../../installer/src/install.js'
import {bringInOnBox, check, deleteKeptOnBox, setUpEmptyDrive} from '../../installer/src/manage.js'
import {uninstall} from '../../installer/src/uninstall.js'
import {labelBoxes} from '../../installer/src/uninstall-target.js'
import {readInstallSources} from '../../installer/src/install-choices.js'
import {readBoxFacts} from '../../installer/src/box-facts.js'
import {followUninstall} from '../../installer/src/follow-uninstall.js'
import {findReturnedBoxes} from '../../installer/src/wifi-proof.js'
import {cleanUpComputer} from '../../installer/src/computer-files.js'
import {goBackToFetch} from '../../installer/src/back-to-fetch.js'
import {forgetUnfinishedInstall, noteUnfinishedInstall, unfinishedInstall}
  from '../../installer/src/unfinished-install.js'
import {requireStickOut} from '../../installer/src/phoenix-dvr.js'

export const reachCore = {
  hasUnreachedBox,
  leftoverAddress: () => createNote().leftover(),
  reachBox: (args) => reachBox({...args, inWindow: true}),
  findHiddenBoxes: (args) => findHiddenBoxes({...args, inWindow: true})
}

export const realCore = {findBoxes: findEveryBox, probeHost: probeEveryBox, check,
  requireInstallable, install, uninstall,
  findBoxAgain, connectToBox, labelBoxes, readInstallSources, requireStickOut,
  setUpEmptyDrive, readBoxFacts, bringInOnBox, deleteKeptOnBox, followUninstall, findReturnedBoxes,
  cleanUpComputer, goBackToFetch, forgetUnfinishedInstall, noteUnfinishedInstall, unfinishedInstall}
