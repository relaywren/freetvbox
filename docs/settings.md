---
title: Settings
description: Where to find each Freetvbox setting on the TV, what it's for and which ones are worth changing.
---

# Settings

You don't have to change anything here to use Freetvbox, but there's plenty to play with if you like things a certain way. You can change most of it from your phone too, in the [web app](/using-web-app).

![The Settings groups: System, Channels, Recordings, Picture and sound, Power and remote, Network, Games and Kids.](/screens/settings.png)

If you only look at a few, try these:

- If the ads bug you, turn on Find ad breaks in Recordings › Playback › [Ad break detection](/recordings#ad-breaks).
- Pick your [Favourite channels](/channels), so you don't scroll past the ones you never watch.
- Set a [Rating limit](/parental-controls) if there are kids in the house.

## System

| Setting           | What it's for                                                                                                 |
| ----------------- | ------------------------------------------------------------------------------------------------------------- |
| About             | Shows the version, plays the welcome video again, and has [Uninstall](/uninstall) on Red ●                    |
| Updates           | [Updates](/updates) install by themselves. You can check for one now, or go back to the previous version      |
| Status            | Checks the signal, the hard drive and the network. Look here first when [something's wrong](/troubleshooting) |
| Clock             | 12-hour or 24-hour time                                                                                       |
| Parental controls | Blocks programmes and channels, and locks Settings with a PIN. See [Parental controls](#parental-controls)    |
| Developer         | SSH access, MCP server and HTTP API, for [AI apps, scripts and tinkering](/developer-tools)                   |
| Restart and reset | Restart Freetvbox, or [Reset settings](/reset-settings), which also clears your game saves and scores         |

### Parental controls

| Setting                   | What it's for                                                                    |
| ------------------------- | -------------------------------------------------------------------------------- |
| Rating limit              | Programmes above this need the PIN                                               |
| Blocked channels          | These channels need the PIN whatever is on                                       |
| Programmes with no rating | News and sport have no rating, so they play without the PIN unless you change it |
| When the PIN is needed    | Always, or only between certain hours                                            |
| Unlock duration           | How long something stays unlocked after you type the PIN                         |
| Lock Settings with a PIN  | Keeps the kids out of Settings, on the TV and in the web app                     |

Read [Parental controls and PIN](/parental-controls) before you rely on these, because it also covers what they can't block.

## Channels

| Setting                    | What it's for                                                                                            |
| -------------------------- | -------------------------------------------------------------------------------------------------------- |
| Favourite channels         | [Pick your favourites](/channels#favourites) and put them in order                                       |
| Shown in Live TV and Guide | Favourites or all channels. Yellow ● in Live TV does the same thing                                      |
| HD and SD                  | Hides one copy of the channels that come in both                                                         |
| Hide channels              | [Hides the channels](/channels#hide-channels) you never watch                                            |
| Radio                      | See [Radio settings](#radio-settings)                                                                    |
| Logos and pictures         | Channel logos, programme pictures and episode details from the internet                                  |
| Add channels               | [Scan for channels](/channels#scan-for-channels) if one is missing, or add [Your streams](/your-streams) |
| Update guide               | The guide updates at 2am and 2pm, or you can update it now                                               |

### Radio settings

| Setting                  | What it's for                                                                        |
| ------------------------ | ------------------------------------------------------------------------------------ |
| Show radio in the menu   | Turn it off if you never listen to the radio                                         |
| Favourite radio stations | Works the same way as favourite channels                                             |
| Shown in Radio           | Favourites or all stations                                                           |
| Radio screen             | When to Move the details, Dim the details and Turn the screen black while you listen |

The [radio screen](/your-streams#radio) goes dark on purpose, to protect your TV, and the radio keeps playing.

## Recordings

| Setting                      | What it's for                                                                                                                                                        |
| ---------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Extra recording time         | Recordings start 2 minutes early and finish 10 minutes late, and keep going if the show runs late                                                                    |
| Episodes to keep             | The box keeps every episode of a series. If you choose a number, the older ones move to Deleted as new ones record, or go for good if Keep deleted recordings is off |
| Watchlist channels           | Whether shows on your [Watchlist](/recordings#watchlist) record in HD, SD or both                                                                                    |
| Playback                     | See [Playback settings](#playback-settings)                                                                                                                          |
| Share recordings and live TV | See [Sharing settings](#sharing-settings)                                                                                                                            |
| Disk space                   | See [Disk space settings](#disk-space-settings)                                                                                                                      |

### Playback settings

| Setting                             | What it's for                                                                                               |
| ----------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| Skip length                         | How far Left and Right jump. It starts as 10 seconds back and 30 seconds forward                            |
| Ad break detection                  | Finds the [ad breaks](/recordings#ad-breaks) in your recordings while the box is in standby. Off by default |
| Play the next episode automatically | On by default. Turn it off if you'd rather press OK for the next one                                        |
| Pause and rewind live TV            | How far back you can go: 1, 2 or 4 hours. Longer takes more space on the hard drive                         |

### Sharing settings

| Setting                              | What it's for                                                                                                           |
| ------------------------------------ | ----------------------------------------------------------------------------------------------------------------------- |
| Share with other devices             | Lets smart TVs and apps on your home network [play your recordings](/other-screens), with no password. On by default    |
| Let other apps use recordings        | Makes a login for apps such as [Freetvarr](/freetvarr) and Kodi. Off by default                                         |
| Let Plex and Jellyfin use the tuners | Shows live TV from the box in [Plex or Jellyfin](/other-screens), one to four channels at the same time. Off by default |

An app with the login can play everything, even what [parental controls](/parental-controls#other-devices) block.

### Disk space settings

These decide what gets deleted, so they're worth a look if you like to hang on to things.

| Setting                        | What it's for                                                                                                        |
| ------------------------------ | -------------------------------------------------------------------------------------------------------------------- |
| Make room for new recordings   | When space runs low, deletes the oldest recordings that you finished watching at least 7 days ago. On by default     |
| Auto-delete watched recordings | Deletes every recording 7 days after you've watched it, even if there's plenty of space. Off by default              |
| Keep deleted recordings        | Things you delete go to the [Deleted tab](/recordings#deleted-tab) first, so you can change your mind. On by default |

To keep a recording whatever happens, press Info on it in Recordings and protect it.

> [!WARNING]<br>
> Red ● on this page is Delete all recordings. If Keep deleted recordings is off, you can't get them back. Protected recordings stay, and so does anything that's still recording.

## Picture and sound

| Setting             | What it's for                                                                                        |
| ------------------- | ---------------------------------------------------------------------------------------------------- |
| Subtitles and audio | Subtitles and how they look, and audio description for people who are blind or have low vision       |
| Picture             | See [Picture settings](#picture-settings)                                                            |
| Sound               | Surround sound. Change it to Stereo only if some channels have no sound                              |
| Screensaver         | When it starts, and how often there's confetti                                                       |
| Menu title          | Swap Freetvbox at the top of the menu for a greeting or your own title, such as the name of the room |
| Play menu sounds    | A soft click as you move around. Off by default                                                      |
| Scroll bars         | Show them always, or only while you scroll                                                           |

![The subtitle choices.](/screens/subtitles.png)

### Picture settings

Leave Resolution on Automatic unless the picture looks wrong, because it picks the sharpest one your TV can show. Leave Picture rate on 50 Hz, which is what Australian TV uses. Only try 60 Hz if your TV shows no picture at all.

If you change either one and the screen goes black, don't press anything. The old picture comes back after 15 seconds.

The 4:3 programmes setting is for old shows that were made for square TVs. They normally have black bars at the sides. You can fill the screen instead, but that either cuts off the top and bottom or makes everybody look wider.

## Power and remote

| Setting                | What it's for                                                                                                                                                          |
| ---------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Power                  | [TV power, Standby with the TV, Standby after no use and the Sleep timer](/tv-power#power-settings). The box turns itself off after 4 hours if nobody presses a button |
| Fetch Bluetooth remote | Pair the [Fetch remote with a mic button](/remotes#fetch-bluetooth-remote), or another Bluetooth remote                                                                |
| Voice search           | Turn [voice search](/search-and-voice#voice-search) on or off. You'll see this once a remote with a mic button is paired                                               |
| Remote buttons         | Choose what the [Netflix and Apps buttons](/remotes#remote-buttons) open                                                                                               |
| Use the TV remote      | Work the box with the [remote that came with your TV](/remotes#tv-remote)                                                                                              |
| Use another remote     | Set up a [replacement remote](/remotes#another-remote)                                                                                                                 |

## Network

| Setting                    | What it's for                                                                                                                                              |
| -------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Wi-Fi                      | Join your Wi-Fi. If a network cable is plugged in, the box uses that instead                                                                               |
| IP address                 | Keep the box at the [same address](#fixed-ip-address)                                                                                                      |
| Web app                    | Shows the code to scan to get the [web app](/using-web-app) on your phone                                                                                  |
| Away from home             | Use the web app when you're out, [through Tailscale](/away-from-home)                                                                                      |
| Paired computers           | The computers that can update or uninstall Freetvbox. They have full control of the box, so remove any you don't use with Red ●                            |
| Always show network symbol | The Ethernet or Wi-Fi symbol near the clock. When this is off, it shows for a moment when the connection changes, and for as long as there's no connection |

If you're looking for the box in your router's list of devices, its name starts with `freetvbox-`.

### Fixed IP address

Your router normally picks the address of the box, and it can change. To keep it the same, open Settings › Network › IP address and choose Fixed under Ethernet or Wi-Fi. Each one has its own address.

Set the last number with the arrows or the number keys, then press OK. The box checks that no other device answers at that address, then uses it for 30 seconds. Choose Keep, or it goes back to the old one.

After that, pair your phones and tablets again, and change the address in any other app that uses the box.

- Reserve the same address in your router too, or it can give it to another device later.
- If you take the box to a network where the address doesn't fit, it uses an automatic one there.
- To go back, choose Automatic. That works on the TV even if nothing else can reach the box.

This is for IPv4 addresses. If your network uses IPv6 as well, the router hands those out by itself.

## Games

| Setting                 | What it's for                                                                    |
| ----------------------- | -------------------------------------------------------------------------------- |
| Show games in the menu  | Turn it off if nobody plays                                                      |
| Play a game             | Opens the games, even when they're not in the menu                               |
| Allow free play         | Adds a mode for [little kids](/games#free-play) where crashes don't end the game |
| Your games              | Delete a game you've added, or start it over                                     |
| Add your own games      | Shows how to [add games](/games#your-games) from your phone or a USB stick       |
| Game pad                | Pair a [Bluetooth game pad](/games#game-pads)                                    |
| Picture size            | Sharp pixels or a full screen, for the games you've added                        |
| Show background effects | The blurred sides around the games you've added                                  |

## Kids

A simple menu with only what you pick for the kids.

| Setting                     | What it's for                                                                                      |
| --------------------------- | -------------------------------------------------------------------------------------------------- |
| Show Kids in the menu       | Turn it off if nobody needs it                                                                     |
| Channels, Recordings, Games | Pick what the kids can see                                                                         |
| Kids menu rating limit      | Nothing above this plays, even on a channel you've picked. G and below by default                  |
| Lock the kids menu          | The kids need the PIN to leave. [Choose](/kids#lock) whether the box goes back to it after standby |
| Buttons to leave Kids       | The buttons that bring up the PIN screen                                                           |
| Bedtime                     | Closes the kids menu at night                                                                      |
| Intro                       | The short animation when Kids opens. You can turn off the music, or the whole thing                |

There's more about each one on the [Kids menu](/kids) page.
