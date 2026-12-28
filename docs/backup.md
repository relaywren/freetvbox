---
title: Back up and restore
description: Save your Freetvbox settings, favourites and series recordings in a file, and put them back after a new hard drive or a fresh install.
---

# Back up and restore

A backup saves you from setting up the box all over again after a [new hard drive](/hard-drive), a reset or a fresh install. It's a small file that you download from the [web app](/using-web-app) and keep on your phone or computer.

Your recordings aren't in it, so [download](/using-web-app#downloads) the ones you want to keep.

## Make a backup

1. In the web app, open Settings › System › Back up and restore.
2. Press Download a backup.

Do it once the box is set up the way you like it, and again after you change your favourites, series recordings, streams or remote buttons. The box doesn't make backups by itself. If the date next to Last backup is older than your last change, it's time for a new one.

The file has no passwords or PINs in it, but it does list the shows you record, so you may not want to share it.

## What's in it

| Saved                                                  | Not saved                            |
| ------------------------------------------------------ | ------------------------------------ |
| Settings                                               | Recordings, and what you've watched  |
| Favourite and hidden channels                          | Wi-Fi password                       |
| Series recordings and the Watchlist                    | Settings PIN and parental controls   |
| [Your streams](/your-streams), but not their logos     | Picture resolution                   |
| Remote buttons, and the keys of a remote you've set up | Paired phones, computers and AI apps |
|                                                        | Away from home sign-in               |
|                                                        | Fixed IP addresses                   |

## Restore a backup

A restore replaces the settings, favourites, streams and series recordings on the box with the ones in the file. Your recordings stay.

The box restarts at the end, so wait until nothing's recording. On a fresh install, let the box find its channels first, because it can only bring back a series if it has the channel.

1. In the web app, open Settings › System › Back up and restore.
2. Press Choose a backup file and pick your backup.
3. Check the date, then press Restore. If your settings are locked, type the PIN.

The web app tells you if a series was left out or paused. You can start a paused one again in Recordings › Scheduled.

If it says the backup needs a newer version of Freetvbox, [update the box](/updates) and try again.

### While you install

You can also restore during the [install](/install). In the installer, click **Choose file** and pick it. Your settings then come from the file and nowhere else.

![The page before the install, with a backup file chosen for the settings](/installer/installer-backup-file.png)

On the command line, add it to the install command:

```sh
freetvbox install --backup ~/Downloads/freetvbox-backup-2026-12-21.json
```

## After a restore

These aren't in the backup, so you may have to do them again:

- join your Wi-Fi network
- set your PIN and [parental controls](/parental-controls)
- pair your phones and computers
- pair the [Fetch Bluetooth remote](/remotes#fetch-bluetooth-remote)
- set a [fixed IP address](/settings#fixed-ip-address)
- turn on [Away from home](/away-from-home) and sign in
