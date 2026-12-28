---
title: Service Mode
description: Put a Fetch Mighty into Service Mode with the remote, find its address, and read the factory test screen.
---

# Service Mode

Before you can [install Freetvbox](/install), you have to put your Fetch Mighty into Service Mode, its built-in factory test mode. You do that by pressing nine keys on the Fetch remote within 14 seconds, so read the whole sequence before you switch the box on. If your remote has a 123 button instead of number keys, read [the steps for it](#remotes-with-a-123-button) too.

## Contents

- [Key sequence](#key-sequence)
- [Remotes with a 123 button](#remotes-with-a-123-button)
- [If nothing happens](#if-nothing-happens)
- [Black screen](#black-screen)
- [No welcome screen](#no-welcome-screen)
- [Reading the screen](#reading-the-screen)
- [Find the box](#find-the-box)
- [Leave Service Mode](#leave-service-mode)

## Key sequence

<Diagram name="service-mode" alt="Timeline. Switch the box on, wait for the Welcome to Fetch screen, then press Up, Down, Left, Right, 6, 9, 1, 5, and Red within 14 seconds. The box restarts into Service Mode. Remotes with a 123 button cover the remote and press 123 before 6 and again before Red." />

1. Switch the box off at the wall, then on again.
2. Wait for the "Welcome to Fetch" screen. The 14 seconds start here.
3. Press Up, Down, Left, Right, `6`, `9`, `1`, `5`, then Red ●, in that order. Up, Down, Left and Right are on the ring around OK.
4. Wait a second or two for the box to restart.

> [!NOTE]<br>
> If yours says "Welcome. System is ready" instead of "Welcome to Fetch", try the keys there. If neither screen comes up, start the keys earlier. One person got in from the Fetch logo, and another while the box was checking the internet.

## Remotes with a 123 button

> [!IMPORTANT]<br>
> Some remotes have a 123 button instead of number keys. The 123 button sends a signal that breaks the sequence, so cover the remote each time you press it:
>
> 1. Press Up, Down, Left, Right on the ring around OK, before you touch 123. The small marks that light up on the corners of `1`, `3`, `7` and `9` aren't arrows.
> 2. Cover the front of the remote with your hand and press 123.
> 3. Uncover the remote and press `6`, `9`, `1`, `5` straight away. Number mode lasts about 4 seconds.
> 4. Cover the remote again and press 123 to leave number mode.
> 5. Uncover the remote and press Red ●.

The installer shows the same keys when you choose **It has a 123 button**:

![The keys for a remote with a 123 button, with "cover" under each 123](/installer/installer-service-mode-123.png)

## If nothing happens

After the last key, the box restarts by itself within a few seconds. If you're still waiting after that, the keys didn't work. Switch the box off and on, wait for "Welcome to Fetch" and try again. Press each key once, firmly and at a quick, steady pace. It usually fails because a key got pressed too slowly, twice or by mistake, and it can take a few tries.

## Black screen

With some TVs and monitors, the screen shows "Preparing system" after the keys, then goes black or says that there's no signal. That usually means the box is in Service Mode and not dead. You just can't see its screen, or the IP address on it. The box won't be in your router's list of devices either, because it picks its own address in Service Mode.

1. Leave the box on, with its network cable in your router, and put the remote down.
2. Wait a minute.
3. In the installer, click **Find the box**, then **Find it for me**. On the command line, run `freetvbox find`.

If it finds nothing:

- On a Mac, open System Settings › Privacy & Security › Local Network and turn on **Freetvbox Installer** if it's listed. Then quit the installer and open it again.
- Turn off any VPN, and use your main Wi-Fi, not a guest network. If you can, plug the computer into the router too.
- Plug the box straight into another TV or a computer monitor, then switch it off and on at the wall. An ordinary 1080p screen can work when a newer TV doesn't.
- If that doesn't help, unplug the HDMI cable from the box, switch the box off and on again, wait a minute and search again.

The installer looks for the address itself, so you don't have to type one. There's more on what it does in [Find the box](#find-the-box).

## No welcome screen

On my box the keys work on "Welcome to Fetch". Some boxes show something else when they start, such as "Your Account is Currently Suspended" or "This Fetch box has not been activated".

If yours doesn't show "Welcome to Fetch":

1. Check that your Fetch account is [closed](/faq#does-my-fetch-account-have-to-be-closed), not just suspended. Freetvbox is only for boxes with a closed account.
2. Switch the box off at the wall, then on again, and watch the whole start. The screen might only show for a moment.
3. Try the keys earlier: start at the Fetch logo, or while the box is checking the internet.
4. If that doesn't work, tell me what the TV shows in [Discussions](https://github.com/furey/freetvbox/discussions).

## Reading the screen

Once you're in, the TV shows a factory test screen in Chinese. All you need from it is the address next to "IP", at the top right.

<Diagram name="service-screen" alt="Mock-up of the Service Mode screen with blue label boxes on a dark background and two yellow bars at the bottom. Callout 1 marks the box address, 2 the factory test menu, 3 the box details, 4 the test stream and video mode, 5 the channel and volume hint, and 6 the test counters." />

> [!WARNING]<br>
> Don't press the number keys on this screen. They start factory tests, and some of them, such as Disk test and Boot mode, can change or erase data on the box.

::: details What the Chinese text means

- `频道:udp://…`: Channel (a test stream address)
- `720P50HZ`: Video output mode
- `IP`: Network address of the box
- `[1] 扫描串号`: Scan serial number
- `[2] 系统信息`: System information
- `[3] Tuner测试`: Tuner test
- `[4] Disk测试`: Disk test
- `[5] WIFI测试`: Wi-Fi test
- `[6] 检查测试结果`: Check test results
- `[7] 确认串号`: Confirm serial number
- `[8] 启动模式`: Boot mode
- `[0] 其他测试`: Other tests
- `串号`: Serial number
- `MAC`: Network hardware address
- `产品ID`: Product ID (`M616T` is the Fetch Mighty)
- `主芯片版本`: Main chip version (Broadcom BCM7439 B0)
- `kernel0` / `root0`: Version of the first firmware slot
- `kernel1` / `root1`: Version of the second firmware slot
- `厂测版本`: Factory test version
- `BOLT版本`: Bootloader version
- `板标`: Board label
- `[左][右] 切换频道`: Left and Right change channel
- `[上][下] 调节音量`: Up and Down change the volume
- `测试项通过数 … 剩余数`: Tests passed and tests remaining
- `老化时间`: Burn-in time (days, hours, minutes)

:::

## Find the box

The installer looks for the box on your network, but it can miss a box in Service Mode. If it doesn't find yours, type the IP address from the TV and click **Connect**, or run `freetvbox install <address>` if you're on the command line.

![The Find the box page of the installer, with a field for the IP address and Connect](/installer/installer-find-the-box.png)

If the TV is black, or there's no IP address on it, click **Find it for me** instead. On the command line, run `freetvbox find`, or type `find` when `freetvbox install` asks for the address. It can take a minute or so. If you have two boxes in Service Mode, the installer lists both, with the end of each MAC address.

The address changes each time the box enters Service Mode, so check the TV again if you've restarted it.

In Service Mode the address starts with `10.`, but most home networks use `192.168.`, so your computer can't reach the box as it is. That's why the installer asks to make a temporary network change. It gives your computer a second address for up to 2 minutes, then takes it away again. Your Wi-Fi and internet keep working.

You'll need your Mac or Linux password for that, or a click on **Yes** in Windows. If it can't find the box or connect to it, see [The installer can't reach the box](/troubleshooting#the-installer-can-t-reach-the-box).

## Leave Service Mode

Switching the box off and on doesn't get you out of Service Mode. If you've decided not to install after all, you can switch the box back to the Fetch software from a terminal on a computer:

1. Run `freetvbox check <address>` with the address from the TV. It installs nothing. If it tells you the box is now at another address, use that one in the next step. If you don't have the command, see [Run commands later](/install#run-commands-later).
2. Connect to the box with `nc <address> 23`. Sign in as `root`, with no password.
3. Run these commands:

   ```sh
   LD_LIBRARY_PATH=/lib:/usr/lib:/home/hybroad/lib /home/hybroad/bin/yuxing-utility.elf -env RUNLEVEL 1
   reboot
   ```

If Freetvbox is already on the box, [uninstall](/uninstall) it instead.
