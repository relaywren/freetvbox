# freetvbox-installer

The installer turns a Fetch Mighty in Service Mode into a Freetvbox. It runs once on a Mac, Windows PC, or Linux PC on the same network as the box.

## Contents

- [Install](#install)
- [Uninstall](#uninstall)
- [Service Mode](#service-mode)
- [Other commands](#other-commands)
- [Run from source](#run-from-source)
- [Release builds](#release-builds)
- [Tests](#tests)

## Install

Connect the Fetch box to your router with a network cable. You need a network cable for the install. When the install finishes, the box is on the Wi-Fi network that Fetch used, and you can unplug the cable. Then run this on a computer on the same network. Nothing else needs to be installed first.

macOS or Linux (Terminal):

```sh
curl -fsSL https://github.com/furey/freetvbox/releases/latest/download/install.sh | sh
```

Linux without `curl` (Ubuntu and Debian desktops come without it):

```sh
wget -nv -O - https://github.com/furey/freetvbox/releases/latest/download/install.sh | sh
```

Windows (PowerShell):

```powershell
irm https://github.com/furey/freetvbox/releases/latest/download/install.ps1 | iex
```

The command downloads the installer for your computer from the latest GitHub release and checks it before it starts it. The installer shows how to put the box in Service Mode and searches the network for the box. It asks once before it changes anything. The step names are the ones of the installer app; add `--details` to see every technical step. At the end it says what to do next on the TV, on your phone and with the network cable.

To install a set version, set `FREETVBOX_VERSION` first:

```sh
curl -fsSL https://github.com/furey/freetvbox/releases/latest/download/install.sh | FREETVBOX_VERSION=1.0.0 sh
```

```powershell
$env:FREETVBOX_VERSION = '1.0.0'; irm https://github.com/furey/freetvbox/releases/latest/download/install.ps1 | iex
```

## Uninstall

macOS or Linux (Terminal):

```sh
curl -fsSL https://github.com/furey/freetvbox/releases/latest/download/uninstall.sh | sh
```

Windows (PowerShell):

```powershell
irm https://github.com/furey/freetvbox/releases/latest/download/uninstall.ps1 | iex
```

The command searches the network for the box, asks what to keep, and asks once more before it changes the box. It checks the download in the same way as the install, runs it from a temporary folder and saves no program on the computer. If an uninstall stopped, run it again to finish it. That needs a network cable in the box and the computer that installed Freetvbox, because the login is on it.

Without a terminal, add the box address, `--yes` and either `--keep-recordings` or `--delete-recordings`.

## Service Mode

The installer asks which remote you have, then shows the steps for that remote:

1. Plug the box into your router with a network cable. Wi-Fi doesn't work in Service Mode.
2. Check that the TV aerial cable is in the box, and choose the input for the box on the TV.
3. Switch the box off and on at the wall.
4. Wait for "Welcome to Fetch" on the TV. You then have 14 seconds for the keys.
5. On a remote with number keys, press Up, Down, Left, Right, `6`, `9`, `1`, `5`, Red.
6. The box restarts, and the TV shows the Service Mode screen, in Chinese.

> [!WARNING]<br>
> Don't press the number keys on the Service Mode screen. They start factory tests, and some of those can erase data on the box.

On a remote with a 123 button, the button sends a code that breaks the sequence, so cover the front of the remote with your hand each time you press it. After Right, cover the remote and press 123, then uncover it and press `6`, `9`, `1`, `5` straight away. The numbers work for about 4 seconds. Cover it again and press 123, then uncover it and press Red.

## Other commands

The install leaves a `freetvbox` command on the computer, so run `freetvbox find`, `freetvbox check <address>` and the rest directly. On macOS and Linux the program is in `~/.local/share/freetvbox` and the launcher is in `~/.local/bin`; if that folder is not on your PATH, the installer prints the line to add. On Windows both are in `%LOCALAPPDATA%\freetvbox`, which the installer adds to your user PATH; open a new PowerShell window afterwards. `freetvbox update` installs the latest release, and `freetvbox --version` prints the installed version.

Without the command, put the installer command after `sh -s --` on macOS and Linux:

```sh
curl -fsSL https://github.com/furey/freetvbox/releases/latest/download/install.sh | sh -s -- find
```

On Windows, run the install command and press Ctrl+C at its first question. That leaves the `freetvbox` command on the computer. Then run `freetvbox find` in a new PowerShell window.

`freetvbox --help` lists the commands. [Building and deploying](https://furey.github.io/freetvbox/building#installer-options) lists the options.

## Run from source

The installer needs Node.js 22.13 or later and a built payload:

```sh
installer/scripts/build-payload.sh
node installer/bin/freetvbox.js install <box-ip>
```

## Release builds

`tools/build-installer-release.sh` builds the payload, then compiles a single-file installer with `bun build --compile` for these targets:

- macOS `arm64` and `x64`
- Linux `x64` and `arm64`
- Windows `x64`

The Mac programs need macOS 13 or later. The Linux programs need a 64-bit system with glibc.

The installer has no npm packages to install. Its SSH client is ssh2, bundled into `vendor/ssh2/ssh2.cjs`. To rebuild that file, run `npm ci --ignore-scripts && npm run build` in `tools/ssh2-vendor/`.

The script writes the installers, `install.sh`, `install.ps1` and a signed list of checksums to `dist/`. It also makes `uninstall.sh` and `uninstall.ps1` from the install scripts, with `tools/make-uninstall-scripts.sh`. It prints the `gh release` command that publishes them. The install scripts download from the latest release, or from `v<FREETVBOX_VERSION>`, so each release must carry these files.

For your own releases you need your own signing key. Set `FREETVBOX_INSTALLER_SIGNING_KEY` to a file outside the repository and run `node tools/installer-signing.mjs keygen` once. It makes the key and writes the public key into `install.sh` and `install.ps1`. Keep the variable set for each build.

Set `FREETVBOX_RELEASES` to another release address to test the install scripts against a local server.

### Desktop app

The script also writes the embedded payload as `freetvbox-installer-payload.js`, listed in the signed checksums. When a release with that file is published, the `Desktop installer` workflow (`.github/workflows/desktop-installer.yml`) builds `Freetvbox-Installer-Mac-Apple-silicon.dmg` (arm64), `Freetvbox-Installer-Mac-Intel.dmg` (x64) and `Freetvbox-Installer-Windows.exe` (NSIS) from `installer-app/`, and attaches them to the release. It attaches each app twice: under that fixed name, which old links use, and under a name with the version, such as `Freetvbox-Installer-1.0.12-Windows.exe`. GitHub saves a download under the name of the release file, so one file can't have both names. If the files went onto an existing release with `gh release upload`, start the workflow by hand with `gh workflow run desktop-installer.yml -f tag=v<version>`.

The signed list of checksums is made before the workflow runs, so it does not cover the `.dmg` and `.exe` files. To list them, download the six files of the release (`gh release download v<version> -p 'Freetvbox-Installer-*'`) into a folder and run `node tools/desktop-app-sums.mjs <folder> <version>`. It writes `freetvbox-desktop-SHA256SUMS.txt` and prints the commands that sign and publish that list.

To set the version of a release, run `node tools/set-version.mjs <version>`. It writes the version into `freetvboxd/freetvboxd.c` and `installer/package.json`, and into the download links in `README.md` and `docs/install.md`. The installer tests fail when a public version has download links without that version.

To build both apps on a Mac from a local payload, run `npm ci` and then `npm run dist -- --mac --win` in `installer-app/`. They go to `build/desktop-installer/`. The Windows build from a Mac keeps the default Electron icon. `npm run fake` opens the app against a fake box, and `npm test` and `npm run test:e2e` test it.

## Tests

```sh
cd installer && npm test
../tools/test-powershell.sh
```

`installer/test/containers/run.sh` tests the way to a box in Service Mode with real addresses, a pretend box and a pretend router in a Linux container. `installer/test/containers/windows/run.sh` runs the Windows helper against a pretend `iphlpapi.dll`. Both need Docker.

`installer/test/containers/restore/run.sh` uninstalls with "Keep them", installs again and restores, with the real TVHeadend and the BusyBox version of the box, and compares the series, favourites and remote buttons.

`installer/test/containers/drive/run.sh` tests the set-up of an empty hard drive on image files in a privileged Linux container: drives that must stay untouched, read errors, and a set-up that stops part way. It also mounts, starts from and uninstalls from Fetch drives with one partition and with no partition table. Add `linux/arm/v7` to run it as 32-bit ARM programs. This feature is currently untested on a real drive.

`installer/test/containers/copy/run.sh` builds the small ARM program that receives the files (`installer/receiver`) and sends files to it through the telnet server of BusyBox 1.21.1: broken and silent connections, changed bytes, a full drive, a slow link, and an installer that is stopped or killed. Set `PAYLOAD` to a payload folder to compare its time with the slower way.

`installer/test/windows/path-registry.ps1` tests the Path code of `install.ps1` in the registry of a real Windows PC. It uses a made-up key under `HKCU\Software`, deletes that key, and checks that the real user Path did not change:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File installer\test\windows\path-registry.ps1
```
