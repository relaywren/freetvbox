---
title: Install
description: Put Freetvbox on a Fetch Mighty from a computer at home, with the installer or via the command line.
---

# Install

You put Freetvbox on the box once, from a computer at home. On a Mac or a Windows PC, the easy way is to [download the installer](#download-the-installer) and follow the steps on the screen. You can also install [via the command line](#via-the-command-line), which works on Linux too.

Allow about half an hour. You're only busy for the first few minutes, and then it's mostly waiting while the box looks for TV channels. Your Fetch recordings stay on the box, and if you change your mind you can [go back to the Fetch software](/uninstall).

## Requirements

- A Fetch Mighty (model `M616T`) that [belongs to you](/faq#is-my-box-mine-to-change). Other Fetch boxes won't work, and neither will the newer Mighty (model `M681T`). [Check your model](/faq#which-fetch-boxes-does-it-work-on).
- A closed Fetch account. Paused or suspended [isn't enough](/faq#does-my-fetch-account-have-to-be-closed).
- The Fetch remote.
- A network (Ethernet) cable that reaches from the box to your router. [Wi-Fi won't work for the install](/faq#can-i-install-over-wi-fi), but you can switch to it afterwards.
- The TV aerial cable, plugged into the box. The install needs it to find your channels. Your computer can be in another room, as long as it's on the same home network.
- A Mac (macOS 13 or later), a Windows 10 or 11 PC, or a [Linux PC](#via-the-command-line), on the same home network. It's fine if the computer is on Wi-Fi. You'll need an administrator account on it.
- An internet connection, for about 160&nbsp;MB of downloads as well as the installer.

If you've put PhoenixDVR on the box, read [Move from PhoenixDVR](/from-phoenix) first.

## Download the installer

| Computer                             | Download                                                                                                                                                          |
| ------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Mac with Apple silicon (M1 or later) | [Freetvbox-Installer-1.0.12-Mac-Apple-silicon.dmg](https://github.com/furey/freetvbox/releases/download/v1.0.12/Freetvbox-Installer-1.0.12-Mac-Apple-silicon.dmg) |
| Mac with an Intel processor          | [Freetvbox-Installer-1.0.12-Mac-Intel.dmg](https://github.com/furey/freetvbox/releases/download/v1.0.12/Freetvbox-Installer-1.0.12-Mac-Intel.dmg)                 |
| Windows 10 or 11                     | [Freetvbox-Installer-1.0.12-Windows.exe](https://github.com/furey/freetvbox/releases/download/v1.0.12/Freetvbox-Installer-1.0.12-Windows.exe)                     |

If you're not sure which Mac you have, choose Apple menu › **About This Mac**. It lists a **Chip** if it's Apple silicon, or a **Processor** if it's Intel.

### First open

The first time you open the installer, your computer warns you about it. That's because it has no paid signing certificate, and you only have to get past the warning once.

#### Mac

1. Open the `.dmg` and drag **Freetvbox Installer** to Applications.
2. Open **Freetvbox Installer**. At "Not Opened", click **Done**.

   ![The macOS "Not Opened" message with the Done button](/installer/first-open-mac-1.png)

3. In **System Settings** › **Privacy & Security**, click **Open Anyway**.

   ![Privacy & Security with the Open Anyway button](/installer/first-open-mac-2.png)

4. Click **Open Anyway** again and type your Mac password.
5. When the Mac asks to find devices on local networks, click **Allow**. The installer needs this to reach the box.

   ![The local network question with the Allow button](/installer/first-open-mac-3.png)

On macOS 14 or earlier, Control-click the installer, choose **Open**, then click **Open**.

#### Windows

1. Open the `.exe`. At "Windows protected your PC", click **More info**.

   ![The SmartScreen message with the More info link](/installer/first-open-windows-1.png)

2. Click **Run anyway**, and the installer opens.

   ![The SmartScreen message with the Run anyway button](/installer/first-open-windows-2.png)

3. If Windows Firewall asks about network access, tick **Private networks**, then click **Allow access**.

   ![The Windows Firewall question with Private networks ticked](/installer/first-open-windows-3.png)

Now go to [Steps](#steps).

## Via the command line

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

Then follow the prompts, which take you through the same [steps](#steps).

This video shows the whole install on the command line, with the wait of about 20 minutes cut short:

<FilmPlayer name="install-cli" label="Install Freetvbox on the command line" />

When it asks for the IP address, type the one from the top right of the TV. If the TV is black, type `find` instead. It may then ask for your computer's password, or for a **Yes** in Windows, to make a [temporary network change](/service-mode#find-the-box).

On Linux you'll need a 64-bit system such as Ubuntu, Debian, Fedora, Arch or the 64-bit Raspberry Pi OS, but not Alpine Linux. Some work and school PCs block PowerShell, and then you'll have to use another computer.

## Steps

This video shows the whole install with the installer, with the wait of about 20 minutes cut short:

<FilmPlayer name="install-app" label="Install Freetvbox with the installer" />

### 1. Connect the box

1. Open **Freetvbox Installer** on the computer and click **Install Freetvbox**.

   ![The first screen of the installer, with Install Freetvbox and Freetvbox is already on my box](/installer/installer-start.png)

2. Plug one end of the network cable into the port labelled **INTERNET** on the back of the box, and push until it clicks.
3. Plug the other end into a free port on the back of your router or modem. Those ports are usually in a row, labelled **LAN** or numbered 1 to 4. Leave the one labelled **WAN** or **INTERNET** on the router alone.
4. Check that the TV aerial cable is in the box.
5. Turn on the TV and choose the input for the box.
6. If the box is yours to change, tick the line that says so and click **Next**. If you're not sure, read [Is my box mine to change?](/faq#is-my-box-mine-to-change)

### 2. Put the box in Service Mode

The box only lets the installer in while it's in Service Mode, a test mode that the factory left on it. You open it with the remote, and you only have 14 seconds to press the keys, so read these steps through before you start. The installer asks which remote you have and shows the keys for it. If yours has a 123 button instead of number keys, read the box under the steps too.

1. Switch the box off at the wall, then on again.
2. Wait for "Welcome to Fetch" on the TV. The 14 seconds start here.
3. On the Fetch remote, press Up, Down, Left, Right on the ring around OK, then `6`, `9`, `1`, `5` and Red ●.
4. Wait for the box to restart. The TV shows the Service Mode screen, which is in Chinese.

![The Service Mode page of the installer, with the keys for a remote that has number keys](/installer/installer-service-mode.png)

> [!WARNING]<br>
> Put the remote down now. The number keys start factory tests on that screen, and some of those can erase data on the box.

> [!IMPORTANT]<br>
> On a remote with a 123 button, cover the remote each time you press 123. Otherwise its signal breaks the sequence. After Up, Down, Left, Right:
>
> 1. Cover the front of the remote with your hand and press 123.
> 2. Uncover the remote and press `6`, `9`, `1`, `5` straight away. Number mode lasts about 4 seconds.
> 3. Cover the remote again and press 123 to leave number mode.
> 4. Uncover the remote and press Red ●.

You'll know within a few seconds of the last key, because the box restarts by itself. If it doesn't, the keys didn't work, so switch the box off and on and have another go. It often takes a few tries.

If the TV goes black after the keys and stays that way, carry on to the next step. It usually means the box is in Service Mode and not dead. If the installer then can't find it, unplug the HDMI cable from the box, switch the box off and on at the wall, wait a minute and search again. There's more help on the [Service Mode](/service-mode) page.

### 3. Install Freetvbox

1. In the installer, click **Find the box**.
2. Type the IP address from the top right of the TV and click **Connect**. If the installer lists your box instead, choose it and click **Continue**.
   If the TV is black or shows no IP address, click **Find it for me** instead.

3. If you see "Let the installer reach the box" or "Let the installer find the box", click **Continue**, then type your Mac password, or click **Yes** in Windows. The installer needs this to [reach the box](/service-mode#find-the-box).

   ![The "Let the installer reach the box" window on a Mac, with Continue and Cancel](/installer/installer-network-change.png)

4. Untick anything you don't want from Fetch. If you've had Freetvbox before or you choose a [backup file](/backup), pick the recordings you want, then the one place your settings come from: your last install, a backup file, a fresh start or Fetch.

   ![The page before the install, with Fetch recordings, series recordings, favourite channels, settings and the parental lock ticked](/installer/installer-confirm.png)

5. Click **Install**.
6. Stay nearby until the box is back from its first restart. After that you can leave it, as long as the computer and the box stay on and the installer stays open. Don't touch the remote while the TV shows "Installing".

It usually takes about 20 minutes. You're done when the installer shows "Freetvbox is ready". If Fetch was on your Wi-Fi, the box joins it again and you can unplug the network cable; the installer tells you when that's safe. If Fetch used a cable, leave it in for now.

![The last page of the installer, with what to do on the TV and on your phone, and that you can unplug the network cable](/installer/installer-ready.png)

Now pick up the remote and go to [First-run setup](/first-run).

## If the install stops

The installer shows what went wrong and how to fix it. Do that, then click **Try again**. If you closed it by accident or the computer lost power, open it again and find the box. It offers **Finish the install**, with the choices you made the first time.

If the box doesn't come back after its first restart, switch it off at the wall and on again. The TV may then show the Service Mode screen with a new IP address, so click **Find the box again** and type that one. If there's no TV signal, check that the aerial cable is in the RF IN socket on the back of the box.

If it still won't finish, click **Copy the details for a bug report** and paste them into a thread in [Discussions](https://github.com/furey/freetvbox/discussions) on GitHub. There are no passwords in there.

## Fetch recordings

You can bring these across from Fetch, even if you closed your Fetch account long ago:

- your recordings
- your series recordings
- your favourite channels, in the same order
- the subtitle and picture settings
- the parental lock, with the same PIN and the same rating limit

The recordings move on the same hard drive, so they don't take any extra space. If you skip something now and want it later, open the installer, click **Freetvbox is already on my box** and choose **Bring in recordings or settings**. If you've already picked favourites in Freetvbox, leave the Fetch ones unticked, because they'd replace yours.

There's a [command](#run-commands-later) for it too:

```sh
freetvbox import-fetch <box-address>
```

## Reinstall

If Freetvbox is already on the box and you want to repair or update it, open the installer and click **Freetvbox is already on my box**. If you have more than one box, choose yours and click **Continue**. Then choose **Repair**, or **Update to** and the new version. You don't need Service Mode for this, and your recordings, channels and settings stay as they are.

The box updates itself but the installer doesn't, so an old copy may tell you to get the newest installer first.

If you [uninstalled](/uninstall) Freetvbox and want it back, just do the steps on this page again. You can [restore your recordings and settings](/uninstall#restore-kept-recordings) if you kept them, or load the settings from a [backup file](/backup).

### Another computer

If you use a different computer from the one you installed with, it has to pair with the box first. Turn on the TV with Freetvbox showing, then start the repair, update or command. A code shows on the TV: type it on the computer, then press OK on the remote.

A paired computer has full control of the box, so only pair one that you trust. You can remove it with Red ● in Settings › Network › Paired computers.

> [!WARNING]<br>
> The installer saves the box's login details in the folder `~/.config/freetvbox` on your computer. Keep that folder private.

## Run commands later

After an install via the command line, the computer has a `freetvbox` command. For example:

```sh
freetvbox check <box-address>
```

On Windows, open a new PowerShell window first.

If you don't have the command on macOS or Linux, put the same words after the install command instead:

```sh
curl -fsSL https://github.com/furey/freetvbox/releases/latest/download/install.sh | sh -s -- check <box-address>
```

If you don't have the command on Windows, get it like this:

1. Run the [install command](#via-the-command-line).
2. At its first question, press Ctrl+C. The computer has the `freetvbox` command by then, and nothing on the box has changed.
3. Open a new PowerShell window and run `freetvbox check <box-address>`.

### Commands

| Command                  | What it does                                                                                |
| ------------------------ | ------------------------------------------------------------------------------------------- |
| `find`                   | Lists the Fetch and Freetvbox boxes on your network                                         |
| `check <address>`        | Checks a box                                                                                |
| `install [address]`      | Installs, repairs or updates                                                                |
| `bring-in <address>`     | Brings in recordings or settings that are still on the hard drive                           |
| `import-fetch <address>` | Imports Fetch recordings and settings. Add `--dry-run` to see the list first                |
| `reset-pin <address>`    | Turns the Settings lock off when you [forget the PIN](/troubleshooting#forgot-your-pin)     |
| `doctor <address>`       | Prints details for a bug report, with no passwords                                          |
| `uninstall [address]`    | [Uninstalls](/uninstall#uninstall-from-a-computer) Freetvbox                                |
| `forget-kept <address>`  | Deletes recordings that an uninstall [kept](/uninstall#delete-kept-recordings)              |
| `start-fetch [address]`  | Starts the Fetch software on a box with a [dead hard drive](/hard-drive#drive-already-dead) |
| `update`                 | Updates the command itself                                                                  |

There are [options for these](/building#installer-options), and a way to [install a particular version](/building#set-version).

## Box checks

Freetvbox is tested on factory version `1.0.1832`. If your box has another one, the installer checks it over and gives Freetvbox a trial start. If it can't start, record and play TV, the box goes back to Service Mode with the Fetch software, and your Fetch recordings aren't touched. On anything that isn't a Fetch Mighty, the installer stops before it changes a thing.
