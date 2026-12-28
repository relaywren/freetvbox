---
title: Watch on other screens
description: Play your recordings and live TV from Freetvbox on a smart TV, phone, tablet, computer or Apple TV, or through Plex and Jellyfin.
---

# Watch on other screens

You can watch your recordings and live TV on the bedroom TV, a phone or a laptop, as long as it's on your home network.

| Watch on                       | Recordings                             | Live TV                                         |
| ------------------------------ | -------------------------------------- | ----------------------------------------------- |
| Smart TV                       | [The TV's own media player](#smart-tv) | No                                              |
| Phone, tablet or computer      | [VLC](#phone-tablet-or-computer)       | [VLC](#phone-tablet-or-computer)                |
| Apple TV                       | [VLC or Infuse](#apple-tv)             | [VLC](#apple-tv)                                |
| Anything with Plex or Jellyfin | Record on the box instead              | [Through your media server](#plex-and-jellyfin) |

To watch a recording away from home, [download it](#take-a-recording-with-you) before you go.

## Smart TV

1. Connect the smart TV to your home network.
2. Open its list of media servers. Every brand puts this somewhere different, so look for DLNA, Media server or Media player, or check the list of inputs.
3. Choose `Freetvbox`, then `Recordings`, then a recording.

If you gave the menu your own title, the box shows up under that name. Recordings you brought across from Fetch are in the `Imported` folder.

## Phone, tablet or computer

[VLC](https://www.videolan.org) is a free video player. With the playlist from the web app, it shows all your channels and recordings.

1. Install VLC on the device you want to watch on.
2. On that device, open the [web app](/using-web-app) and go to Settings › Recordings › Watch on another screen.
3. Choose Copy URL.
4. In VLC, choose Open Network and paste the URL.
5. Pick a channel or a recording from the playlist.

Don't share the URL, because anyone on your network who has it can play your recordings.

## Apple TV

VLC on the Apple TV finds the box by itself:

1. Install VLC from the App Store and open it.
2. Choose Local Network.
3. For live TV, choose the server that starts with `Freetvbox Live TV`, then a channel. For recordings, choose `Freetvbox`, then `Recordings`.

To change channel, press Back and pick another one. VLC doesn't show a guide, so use the [web app](/using-web-app) to see what's on.

### Infuse

If you already use Infuse on an Apple TV, iPhone, iPad or Mac, it can play your recordings too, but not live TV:

1. In Infuse, choose the Add button, then Shares.
2. Choose `Freetvbox`, and leave the username and password empty.
3. Choose Add Favorites, hold Select on `Recordings` and add it. Do the same for `Imported` if you brought recordings across from Fetch. On an Apple TV, Infuse only plays videos from favourites.

Recordings from SD channels may play without sound in Infuse. If that happens, use VLC.

## Plex and Jellyfin

If you run Plex or Jellyfin at home, it can use the box as a TV tuner.

1. On the TV, open Settings › Recordings › Share recordings and live TV › Let Plex and Jellyfin use the tuners, and choose On. The page shows an address.
2. In Plex, open Settings › Live TV & DVR and add a tuner. In Jellyfin, open Dashboard › Live TV, add a tuner device and choose HDHomeRun as the type.
3. Type the address from the TV. The apps can't find the box by themselves.

Plex and Jellyfin can show one channel at a time to begin with. To allow up to four, choose Channels at the same time on the same page.

Jellyfin has only been tested with sample recordings and Plex only as far as the channel list, so tell me in [Discussions](https://github.com/furey/freetvbox/discussions) if something doesn't work.

Record on the box and not in the app, because the app gets cut off when the box needs the tuner.

## Take a recording with you

In the web app, open Recordings and press the download button next to the one you want. The file plays in VLC, even with no internet. HD recordings are big, so download them at home on Wi-Fi.

## When live TV stops

The TV on the box and your recordings come first. If one of them needs a tuner, live TV on the other screen stops, and you can start it again when a tuner is free.

Only one phone or computer can watch live TV at a time. Plex and Jellyfin can show more if you [allow it](#plex-and-jellyfin). VLC on an Apple TV is the exception, and the box can't stop it to get a tuner back for the TV. If the TV says the tuners are busy, close VLC.

## Who can watch

Smart TVs, VLC on an Apple TV, Infuse, Plex and Jellyfin connect without a password, so anyone on your home network can watch this way.

- To stop sharing recordings, open Settings › Recordings › Share recordings and live TV › Share with other devices on the TV and choose "Don't share with other devices". The web app's playlist and downloads still work.
- Sharing with other devices also pauses while you use [parental controls](/parental-controls) or lock the [kids menu](/kids).

## Problems

| Problem                                                | Try this                                                                                                                                                                                                                                                           |
| ------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `Freetvbox` isn't in the list                          | Check that both devices are on the same home network and that sharing is on. Parental controls and a locked kids menu pause it. Then restart the app                                                                                                               |
| VLC on an Apple TV shows computers but not `Freetvbox` | Install any update in the Apple TV's Settings › System › Software Updates, which also restarts it, then open VLC again. If it still isn't there, choose Network Stream in VLC and type the [playlist URL](#phone-tablet-or-computer), or use Infuse for recordings |
| A channel won't start, or it stops                     | Another screen is watching live TV, or the tuners are busy. Stop one, or wait for a recording to finish                                                                                                                                                            |
| There's a picture but no sound                         | Some players have no sound on SD channels. Use VLC                                                                                                                                                                                                                 |
| Subtitles don't show                                   | Most other players can't show the subtitles on Australian TV. Watch on the box if you need them                                                                                                                                                                    |
