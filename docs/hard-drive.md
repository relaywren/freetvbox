---
title: Failed hard drive
description: Back up before the hard drive in your Fetch Mighty fails, spot the signs, and put in a new drive when it does.
---

# Failed hard drive

The hard drive in a Fetch Mighty is probably getting on in years. Your recordings, settings and Freetvbox itself are on it, so when it dies, live TV stops too.

If Freetvbox no longer starts, go to [Drive already dead](#drive-already-dead).

## Before it fails

[Save a backup](/backup) of your settings today, and a new one whenever you've changed something you'd hate to redo. It doesn't include recordings, so [download](/using-web-app#downloads) the ones you want to keep. They'll play on a computer, but you can't put them back on the box.

Keep a private copy of the `~/.config/freetvbox` folder from the computer that installed Freetvbox too. It has the login for your box, and [you'll need that](#drive-already-dead) if the drive dies.

## Signs

The box checks the drive every hour and warns you on the TV. You can also open Settings › System › Status and press OK on Disk health.

| Health                            | What it means                                                    |
| --------------------------------- | ---------------------------------------------------------------- |
| "Good · old, no worn areas found" | Still working, but after about 8 years of use, don't rely on it  |
| "Worn areas found"                | Parts of the drive no longer hold data. Save your recordings now |
| "Failing"                         | The drive could stop any day. Save your recordings now           |

## Which drive to buy

> [!IMPORTANT]<br>
> Installing Freetvbox on a new drive is currently untested. The steps come from owners who changed the drive in a box with the Fetch software.

Get a new 1&nbsp;TB, 3.5-inch SATA hard drive. Either of these should suit:

- [WD Purple `WD11PURZ`](https://www.amazon.com.au/dp/B0DSPH6XR6?tag=freetvarr-22) is a newer model, made for security recorders that write to it day and night. That's close to what this box does, so it's the one I'd go for.
- [WD AV-GP `WD10EURX`](https://www.amazon.com.au/dp/B006IMFT32?tag=freetvarr-22) is the same model as the original drive in my box. It's an older design, but you know it fits.

> [!NOTE]<br>
> The Amazon links are affiliate links: as an Amazon Associate I earn from qualifying purchases, at no extra cost to you.

Some owners couldn't get a 2&nbsp;TB drive to work with the Fetch software, so don't go bigger. [One owner](https://michael.mckinnon.au/2026/04/15/when-a-fetch-tv-mighty-dies-upgrading-to-ssd/) fitted a 1&nbsp;TB SATA SSD in a 3.5-inch caddy, and that worked.

## Swap the drive

Only open a box that [belongs to you](/faq#is-my-box-mine-to-change). If it's still under warranty, ask the seller first: the Fetch warranties I've read don't cover faults caused by opening the case.

Stick to this order, even if the old drive is dead:

1. Put the box back on the Fetch software.
2. Change the drive.
3. Set up the new drive.
4. Install Freetvbox again.

### 1. Go back to Fetch

The Fetch software isn't on the hard drive. It's in memory on the box's main board, the way a phone keeps its system, and it's still there after you install Freetvbox. That's why a dead drive doesn't take it away, and why there's nothing to download or reinstall.

Freetvbox is on the hard drive, and the box is set to start it from there. Put an empty drive in now and there'd be nothing on it to start, so you'd get no menu and no way into Service Mode with the remote. Change that setting back first.

#### Freetvbox still starts

[Uninstall it from a computer](/uninstall#uninstall-from-a-computer) and choose **Keep them**, which also saves a copy of your settings on that computer. When the TV shows "Welcome to Fetch", [change the drive](#_2-change-the-drive).

#### Drive already dead

Switch the box off at the wall, wait a minute and switch it on again, a few times if you have to. If Freetvbox starts, save a backup and your recordings straight away, then uninstall it as above.

If it doesn't, you can't uninstall, but the `start-fetch` command can still change the setting over a network cable. The box then starts the Fetch software from its own memory. This command is currently untested on a box with a dead drive.

1. Use the computer that last installed Freetvbox, because it has the saved password for the box. If it doesn't have the `freetvbox` command, see [Run commands later](/install#run-commands-later).
2. Connect it straight to the box with a network cable, and turn off Wi-Fi on the computer.
3. Switch the box on and run a check:

   ```sh
   freetvbox start-fetch --dry-run
   ```

4. If the check passes, run the command and type `y`:

   ```sh
   freetvbox start-fetch
   ```

It can take 15 minutes. If it stops or the power goes out, do what the message says and run it again.

The TV may show an error about the hard drive once the box is back on Fetch. That's fine: [change the drive](#_2-change-the-drive) next.

> [!WARNING]<br>
> If you no longer have that computer, or a copy of its `~/.config/freetvbox` folder, I don't know of a way to get the box back on Fetch. [Ask me](https://github.com/furey/freetvbox/discussions) before you buy a drive.

### 2. Change the drive

> [!WARNING]<br>
> Unplug the box from the wall before you open it. Keep it unplugged until the case is closed.

You need a `T10H` screwdriver bit (a Torx bit with a hole in the tip), a Phillips screwdriver and an anti-static wrist strap. [This video](https://www.youtube.com/watch?v=Wle9Z8rr-Ok) shows another owner doing it on the same model.

1. Unplug every cable and turn the box upside down, with the front towards you.
2. Slide the base towards the back and lift it off, then pull off the front and side panels. They're held on by clips.

   <Diagram single name="drive-base" alt="The box upside down with its front at the bottom. In picture 1, an arrow shows the base sliding towards the back. In picture 2, the front panel and both side panels pull straight off." />

3. Undo the five `T10H` screws: one near each corner, and one near the middle under a warranty sticker.

   <Diagram single name="drive-case-screws" alt="The bottom of the box without its base, front at the bottom. Orange dots mark a screw near each corner and one near the middle, which is under a yellow sticker." />

4. Hold the case together, turn it the right way up and lift off the lid. The drive is under the steel cage with holes in it, at the front left.
5. Undo the five Phillips screws around the cage, then lift the cage off. There are two along the back, two along the front, and one low down on the left. Leave the silver heatsink behind it alone.

   <Diagram single name="drive-cage" alt="The open box from above, front at the bottom. The cage is at the front left, with the finned heatsink behind it. Orange dots mark two screws behind the cage, two in front of it and one at its left end." />

6. The drive sits on a metal tray and plugs straight into the main board, with no cable. Slide the drive and tray to the right until they come off the connector, then lift them out.

   <Diagram single name="drive-lift" alt="The open box without the cage. An arrow shows the blue drive and its tray sliding right, away from the yellow connector on the left side of the main board." />

7. Turn the tray over and undo the four Phillips screws. Fit the new drive the same way round as the old one.

   <Diagram single name="drive-tray" alt="The bottom of the metal tray, with the blue drive behind it. Orange dots mark two screws on each long side." />

8. Push the new drive onto the connector, then put everything back in the opposite order.

The old drive still has your recordings and your Wi-Fi password on it. Wipe it or destroy it before you throw it out.

### 3. Set up the drive

The Freetvbox installer can set up an empty drive. This feature is currently untested, so have a capable, current AI model beside you. Give it this page and each message you see, let it help you judge each step, and stop if something doesn't match.

1. Take every USB drive out of the box.
2. Switch the box on and put it in [Service Mode](/service-mode).
3. Open the installer, choose the box and click **Continue**. It takes a few minutes to check that the drive is empty.
4. Compare the name and size on the screen with the label on your new drive.
5. Tick the box and click **Set up the drive**.

On [the command line](/install#run-commands-later), run `freetvbox install <box-address>` and type `set up` when it asks.

The installer never erases a drive with something on it. If you see "The hard drive in this box isn't empty" and you want to use that drive, wipe all of it on a computer first. A quick format or deleted partitions leave old data behind, so they aren't enough. On Windows, use `clean all` in `diskpart`. On a Mac, use `diskutil zeroDisk`. Both erase the disk you pick for good, so check its name and size first. A 1&nbsp;TB drive takes a few hours. But if it's an old drive that may still have recordings on it, look at it on a computer before you decide, because the installer only reads parts of it.

If you see that message with the drive that came with the box, don't wipe it. [Tell me](https://github.com/furey/freetvbox/discussions) instead.

If the set-up stops or the power goes out, switch the box off and on at the wall, put it in Service Mode and start again.

#### If that doesn't work

The Fetch software may be able to set up the drive instead, but it may need an open Fetch account. Switch the box on and wait for "Welcome to Fetch". Don't leave it there for long, because Fetch can [update itself](/faq#can-i-install-on-a-box-with-the-newest-fetch-firmware) while it's online.

If the TV shows "Critical Hardware Fault" or "HDD failed to mount" instead, reset the box. It can take a few tries. The reset erases the drive, so only do it with the new one in.

1. Switch it off at the wall, wait 30 seconds and switch it on again.
2. At "Preparing System", press Blue ●, Yellow ●, Green ●, Red ● on the Fetch remote, over and over, until the light on the front flashes red.

### 4. Install Freetvbox

When the drive is ready, the installer goes straight on to the [normal install](/install#steps). Click **Choose file** and pick your backup, or choose **Your last install** if the installer lists it. You'll have to [pair your phones and set your PIN](/backup#after-a-restore) again.

If it says the box has no hard drive, unplug the box and check that the drive is pushed all the way onto the connector. If you're stuck, or if it all works, [tell me how it went](https://github.com/furey/freetvbox/discussions).

## What you can't get back

Recordings and game saves on a dead drive are gone. Without a backup, you'll also have to set up your favourites and series recordings again.
