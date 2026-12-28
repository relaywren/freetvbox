<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://furey.github.io/freetvbox/media/freetvbox-logo-dark.gif"/>
    <img src="https://furey.github.io/freetvbox/media/freetvbox-logo-light.gif" alt="Freetvbox" width="400"/>
  </picture>
</p>

<p align="center">
  <strong>Free-to-air TV on your old Fetch box, rebuilt to be quick, simple and free.</strong><br/>
  Freetvbox replaces the software on a Fetch Mighty set-top box. Watch live TV, browse the guide, set up recordings and skip the ad breaks. There's a companion web app with mobile remote, built-in games, parental controls and so much more. No Fetch&nbsp;account required.
</p>

<p align="center">
  <img alt="Licence: GPL-3.0" src="https://img.shields.io/badge/licence-GPL--3.0-f28c28.svg?style=flat-square"/>
  <img alt="Box: Fetch Mighty M616T" src="https://img.shields.io/badge/box-Fetch%20Mighty%20M616T-3ba4ff.svg?style=flat-square"/>
  <a href="https://furey.github.io/freetvbox/"><img alt="Documentation" src="https://img.shields.io/badge/docs-vitepress-3ba4ff.svg?style=flat-square"/></a>
</p>

<p align="center">
  <img src="https://furey.github.io/freetvbox/media/hero.webp" alt="Freetvbox on a TV: Live TV, the TV guide, a recording set, Recordings, Games and voice search" width="800"/>
</p>

<p align="center">
  <a href="https://furey.github.io/freetvbox/"><strong>Read the documentation →</strong></a>
</p>

> [!IMPORTANT]<br>
> Freetvbox only works on the Fetch Mighty (model `M616T`). It's tested on factory version `1.0.1832`, which Service Mode shows as 厂测版本. If yours has another version, the installer checks the box and tries Freetvbox once. If the box can't start it and record TV, it goes back to the Fetch software. On any other box, the installer stops before it changes anything.

## Contents

- [Overview](#overview)
- [Demo](#demo)
- [Screenshots](#screenshots)
- [Prerequisites](#prerequisites)
- [Quick start](#quick-start)
- [Features](#features)
- [Freetvarr](#freetvarr)
- [Uninstall](#uninstall)
- [Developer tools](#developer-tools)
- [Troubleshooting](#troubleshooting)
- [Disclaimer](#disclaimer)
- [Support](#support)
- [Licence](#licence)

## Overview

Freetvbox is free software that turns a Fetch Mighty into a free-to-air TV box and recorder. It replaces the Fetch software, so you don't need a Fetch account or a subscription, and it works with the Fetch remote you already have. It's built for speed, with none of the old clutter.

You can change your mind, too. Your Fetch recordings and the Fetch software both stay on the box, so you can [go back to Fetch](#uninstall).

> [!TIP]<br>
> Not sure if the box is yours to change? Read [Is my box mine to change?](https://furey.github.io/freetvbox/faq#is-my-box-mine-to-change) before you install.

## Demo

Watch [what it does in three minutes](https://furey.github.io/freetvbox/overview), or the [full walkthrough](https://furey.github.io/freetvbox/using).

Prefer to read? The [guide](https://furey.github.io/freetvbox/overview) is on the website, and there's a [PDF](https://furey.github.io/freetvbox/freetvbox-guide.pdf) to print or keep.

## Screenshots

<p align="center">
  <img src="https://furey.github.io/freetvbox/screens/home.png" alt="The Freetvbox menu with Live TV, Guide, Recordings, Radio, Games, Kids and Settings" width="100%"/>
  <br/><em>Menu</em>
</p>

<p align="center">
  <img src="https://furey.github.io/freetvbox/screens/live-tv.png" alt="The Live TV channel list with the programme on now and next" width="100%"/>
  <br/><em>Live TV</em>
</p>

<p align="center">
  <img src="https://furey.github.io/freetvbox/screens/guide.png" alt="The TV guide grid with channels down the side and times across the top" width="100%"/>
  <br/><em>TV guide</em>
</p>

<p align="center">
  <img src="https://furey.github.io/freetvbox/screens/guide-details.png" alt="The details of a programme with Record, Record series and Remind me" width="100%"/>
  <br/><em>Programme details</em>
</p>

<p align="center">
  <img src="https://furey.github.io/freetvbox/screens/recordings.png" alt="The Recordings tab with a recording in progress and series folders" width="100%"/>
  <br/><em>Recordings</em>
</p>

<p align="center">
  <img src="https://furey.github.io/freetvbox/screens/radio-list.png" alt="The Live radio list with a station on now and next" width="100%"/>
  <br/><em>Radio</em>
</p>

<p align="center">
  <img src="https://furey.github.io/freetvbox/screens/voice-results.png" alt="Voice search results for a programme in the guide and in recordings" width="100%"/>
  <br/><em>Voice search</em>
</p>

<p align="center">
  <img src="https://furey.github.io/freetvbox/screens/game-strip.webp" alt="The built-in games in play: Snake, Tennis, Bricks, Runner, Mini golf and Racer" width="100%"/>
  <br/><em>Built-in games</em>
</p>

<p align="center">
  <img src="https://furey.github.io/freetvbox/screens/settings.png" alt="The Settings groups" width="100%"/>
  <br/><em>Settings</em>
</p>

<p align="center">
  <img src="https://furey.github.io/freetvbox/screens/web-remote.png" alt="The Remote page of the web app on a phone" width="32%"/>
  <img src="https://furey.github.io/freetvbox/screens/web-guide.png" alt="The Guide page of the web app on a phone" width="32%"/>
  <img src="https://furey.github.io/freetvbox/screens/web-status.png" alt="The Status page of the web app settings on a phone" width="32%"/>
  <br/><em>Web app on a phone: Remote, Guide and Status</em>
</p>

## Prerequisites

- A Fetch Mighty (`M616T`) that [belongs to you](https://furey.github.io/freetvbox/faq#is-my-box-mine-to-change), with its hard drive inside and at least 4&nbsp;GB free.
- A closed Fetch account. Paused or suspended [isn't enough](https://furey.github.io/freetvbox/faq#does-my-fetch-account-have-to-be-closed).
- The Fetch remote.
- A TV with HDMI, and the aerial cable that the Fetch box used.
- A network cable from the box to your router. If the box was on Wi-Fi, you only need the cable during the install.
- A Mac, Windows PC or Linux PC on the same network, with an internet connection for about 160&nbsp;MB of downloads as well as the installer.

## Quick start

- [Download the installer](#download-the-installer) or install [via the command line](#via-the-command-line)
- [Install Freetvbox](#install-freetvbox)
- [Set up the TV](#set-up-the-tv)

### Download the installer

This is the easy way on a Mac or a Windows PC:

| Computer                             | Download                                                                                                                                                          |
| ------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Mac with Apple silicon (M1 or later) | [Freetvbox-Installer-1.0.12-Mac-Apple-silicon.dmg](https://github.com/furey/freetvbox/releases/download/v1.0.12/Freetvbox-Installer-1.0.12-Mac-Apple-silicon.dmg) |
| Mac with an Intel processor          | [Freetvbox-Installer-1.0.12-Mac-Intel.dmg](https://github.com/furey/freetvbox/releases/download/v1.0.12/Freetvbox-Installer-1.0.12-Mac-Intel.dmg)                 |
| Windows 10 or 11                     | [Freetvbox-Installer-1.0.12-Windows.exe](https://github.com/furey/freetvbox/releases/download/v1.0.12/Freetvbox-Installer-1.0.12-Windows.exe)                     |

The first time you open it, your computer warns you that it has no paid signing certificate. [First open](https://furey.github.io/freetvbox/install#first-open) shows how to get past that.

### Via the command line

macOS or Linux:

```sh
curl -fsSL https://github.com/furey/freetvbox/releases/latest/download/install.sh | sh
```

Linux without `curl`:

```sh
wget -nv -O - https://github.com/furey/freetvbox/releases/latest/download/install.sh | sh
```

Windows, in PowerShell:

```powershell
irm https://github.com/furey/freetvbox/releases/latest/download/install.ps1 | iex
```

This downloads the installer, checks its signature and starts it. It also leaves a `freetvbox` command on the computer for later. The [installer guide](installer/README.md#install) has the options.

### Install Freetvbox

1. Plug the box into your router with a network cable.
2. Switch the box off and on at the wall, and wait for "Welcome to Fetch" on the TV.
3. Enter the Service Mode sequence on the Fetch remote. You have 14 seconds from "Welcome to Fetch", so read these steps first. If your remote has its own number keys, skip the two steps with <kbd>123</kbd>.
   1. Press <kbd>Up</kbd> <kbd>Down</kbd> <kbd>Left</kbd> <kbd>Right</kbd> on the ring around <kbd>OK</kbd>, not on the number keys.
   2. Cover the IR transmitter at the front of the remote with your hand, and press <kbd>123</kbd> while it is covered.
   3. Uncover it, and press <kbd>6</kbd> <kbd>9</kbd> <kbd>1</kbd> <kbd>5</kbd> straight away.
   4. Cover it again, and press <kbd>123</kbd> to turn the numbers off.
   5. Uncover it, and press <kbd>Red</kbd>.

   The box restarts within a second or two. It opens Service Mode, a factory test mode that accepts a network login.
4. Follow the steps in the installer. If the box isn't in the list, type the IP address shown at the top right of the TV. The installer may then ask for your computer's password, to make a [temporary network change](https://furey.github.io/freetvbox/service-mode#find-the-box).
5. Leave the remote alone until the installer finishes, because the number keys start tests in Service Mode, and some of those can erase data. The channel search takes a few minutes, and the box restarts twice.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/public/diagrams/service-mode-dark.svg"/>
    <img src="docs/public/diagrams/service-mode-light.svg" alt="Timeline. Switch the box on, wait for the Welcome to Fetch screen, then press Up, Down, Left, Right, 6, 9, 1, 5, and Red within 14 seconds. The box restarts into Service Mode. Remotes with a 123 button cover the remote and press 123 before 6 and again before Red." width="560"/>
  </picture>
</p>

> [!IMPORTANT]<br>
> The <kbd>123</kbd> button sends a signal that breaks the sequence. Your hand stops that signal from reaching the box. The numbers stay on for only about 4 seconds.

> [!TIP]<br>
> Press each key once, firmly, at a quick pace. The box restarts by itself within a few seconds of the last key. If it doesn't, switch it off and on, and start again. It can take a few tries. See [Service Mode](https://furey.github.io/freetvbox/service-mode).

The installer can bring across your Fetch recordings, series recordings, favourite channels, picture settings and parental lock, even if you closed your Fetch account long ago. [Install](https://furey.github.io/freetvbox/install) has every step.

### Set up the TV

When the TV shows **Freetvbox is ready**, press OK for a two-minute welcome video, or Back to go straight to the menu. If you see **Set up your remote** first, follow the steps on the screen. [First-run setup](https://furey.github.io/freetvbox/first-run) covers the rest, such as Wi-Fi, your phone and your favourite channels.

## Features

Freetvbox does the free-to-air jobs of the old Fetch software, and a fair bit more. There are no streaming apps, movie store or multiroom.

On the TV:

- Watch [live TV](https://furey.github.io/freetvbox/live-tv) with pause and rewind, and keep an eye on a second channel in the corner of the screen.
- See what's on this week in the [TV guide](https://furey.github.io/freetvbox/tv-guide), or go back to see what you missed. It comes in through the aerial, so it doesn't need the internet.
- [Record](https://furey.github.io/freetvbox/recordings) one show or the whole series on up to four tuners, and let the box detect the ad breaks.
- Add [internet radio and TV streams](https://furey.github.io/freetvbox/your-streams) next to the regular channels.
- Play [videos, music and photos](https://furey.github.io/freetvbox/your-media) from a USB stick or a computer at home (DLNA).
- Say what you want to watch with the [Fetch Bluetooth remote](https://furey.github.io/freetvbox/search-and-voice).
- Play the [built-in games](https://furey.github.io/freetvbox/games), or add your own console games.
- Set up a [kids menu](https://furey.github.io/freetvbox/kids) with only what you pick, and [parental controls](https://furey.github.io/freetvbox/parental-controls) with a PIN.

On your phone and other screens:

- Use the [web app](https://furey.github.io/freetvbox/using-web-app) as a remote, to set recordings and to change settings.
- Take it with you with [Away from home](https://furey.github.io/freetvbox/away-from-home), which connects through [Tailscale](https://tailscale.com).
- Watch recordings and live TV on [another TV, phone or computer](https://furey.github.io/freetvbox/other-screens).

The box [updates itself](https://furey.github.io/freetvbox/updates) while nobody's using it, and goes back to the previous version if the new one doesn't start.

If you like to tinker, there are [developer tools](https://furey.github.io/freetvbox/developer-tools) as well: an [MCP server](https://furey.github.io/freetvbox/mcp-server) for AI apps such as Claude, an [HTTP API](https://furey.github.io/freetvbox/http-api) and [SSH access](https://furey.github.io/freetvbox/developer-mode). The box has the full API reference at `http://<box-address>/api`, and the OpenAPI files are in [`docs/api`](docs/api/README.md).

## Freetvarr

[Freetvarr](https://github.com/furey/freetvarr) is my other TV project. It runs on a home server and records free-to-air TV into a media library for Plex, Jellyfin or Kodi. It can use a Freetvbox as its tuner and recorder, with or without a TV attached. See [Use with Freetvarr](https://furey.github.io/freetvbox/freetvarr).

## Uninstall

You can go back to the Fetch software from the TV, with the installer or via the command line. [Uninstall](https://furey.github.io/freetvbox/uninstall) has the steps for each.

- In the installer, click **Freetvbox is already on my box**, then choose **Uninstall**.
- On the TV, open Settings › System › About and press Red ●.
- Via the command line, run this in Terminal on macOS or Linux:

  ```sh
  curl -fsSL https://github.com/furey/freetvbox/releases/latest/download/uninstall.sh | sh
  ```

  Or this in PowerShell on Windows:

  ```powershell
  irm https://github.com/furey/freetvbox/releases/latest/download/uninstall.ps1 | iex
  ```

If you might use Freetvbox again, choose to keep your recordings and settings. They stay on the box, and a reinstall can bring them back. Your Fetch recordings go back where they were either way, but the Fetch service needs a Fetch subscription.

> [!TIP]<br>
> Keep the computer that you installed from until the box shows the Fetch software again.

## Developer tools

An AI app, a script or a terminal can use the box too, with the [MCP server](https://furey.github.io/freetvbox/mcp-server), the [HTTP API](https://furey.github.io/freetvbox/http-api) and [SSH access](https://furey.github.io/freetvbox/developer-mode). To build Freetvbox yourself, see [Building and deploying](https://furey.github.io/freetvbox/building).

## Troubleshooting

If the TV turns off but not on, turn on the HDMI-CEC wake option in the TV's own settings. On a Panasonic, that's VIERA Link and "Power on Link". See [TV power](https://furey.github.io/freetvbox/tv-power).

If the web app won't open, check that your phone is on the home network, then check the address in Settings › Network › Web app.

For anything else, Settings › System › Status shows problems with the signal, disk and network, and [Troubleshooting](https://furey.github.io/freetvbox/troubleshooting) has the fixes.

You can also ask in [Discussions](https://github.com/furey/freetvbox/discussions). For a bug, add the report from `freetvbox doctor <box-address>`. There are no passwords in it.

## Disclaimer

Freetvbox:

- Is licensed under [GPL-3.0](./LICENSE), with a permission to link with the vendor libraries on the box.
- Is not affiliated with or endorsed by Fetch TV, Telstra, Freeview or any broadcaster.
- Receives only unencrypted free-to-air broadcasts and has no decryption.
- Comes with no console games. Add only games you have the right to play.
- Changes the software on your box, which may breach the terms of a Fetch or Telstra service. You install it by your own choice.
- Shows sample programme titles in its screenshots for demonstration only.
- Is written with the help of AI and has no warranty. Use it at your own risk.

Fetch and Telstra are trade marks of their owners.

## Support

If you hit a problem, have an idea or want to compare notes, start a thread in [Discussions](https://github.com/furey/freetvbox/discussions). This is a one-person project, so issues and pull requests are turned off: we talk it through there, and I make the fix if it needs one. You're welcome to fork Freetvbox and change your own copy.

To report a security problem in private, see [SECURITY.md](SECURITY.md).

To support the author's work on this project:

[Buy Me a Coffee](https://www.buymeacoffee.com/furey) | [GitHub Sponsorship](https://github.com/sponsors/furey)

## Licence

GPL-3.0, with an additional permission to link the program with the proprietary Broadcom NEXUS and Fetch libraries that ship on the set-top box. See [LICENSE](LICENSE).
