#!/usr/bin/env node
import crypto from 'node:crypto'
import fs from 'node:fs/promises'
import path from 'node:path'
import {fileURLToPath} from 'node:url'

export const DESKTOP_APPS = ['Freetvbox-Installer-Mac-Apple-silicon.dmg',
  'Freetvbox-Installer-Mac-Intel.dmg', 'Freetvbox-Installer-Windows.exe']
export const DESKTOP_SUMS_FILE = 'freetvbox-desktop-SHA256SUMS.txt'

export const versionedAppName = ({app, version}) =>
  app.replace('Freetvbox-Installer-', `Freetvbox-Installer-${version}-`)

export const desktopAppFiles = (version) =>
  [...DESKTOP_APPS, ...DESKTOP_APPS.map((app) => versionedAppName({app, version}))]

const USAGE = `desktop-app-sums.mjs: list the checksums of the desktop apps

Usage:
  node tools/desktop-app-sums.mjs <folder with the apps of the release> <version>

The folder holds each app twice, under its fixed name and under its name with the version.
It writes ${DESKTOP_SUMS_FILE} into the folder and prints the commands that sign and publish it.
It signs nothing and uploads nothing.`

export const writeDesktopSums = async ({folder, version}) => {
  if (!/^\d+\.\d+\.\d+$/.test(version)) throw new Error(`${version} is not a version such as 1.0.1.`)
  const sums = {}
  for (const name of desktopAppFiles(version)) sums[name] = sha256(await readApp({folder, name}))
  for (const app of DESKTOP_APPS) {
    const versioned = versionedAppName({app, version})
    if (sums[versioned] === sums[app]) continue
    throw new Error(`${versioned} is not the same file as ${app}.`)
  }
  const lines = Object.entries(sums).map(([name, sum]) => `${sum}  ${name}`)
  const sumsFile = path.join(folder, DESKTOP_SUMS_FILE)
  await fs.writeFile(sumsFile, `# Freetvbox ${version}\n${lines.join('\n')}\n`)
  return sumsFile
}

const readApp = ({folder, name}) => fs.readFile(path.join(folder, name))
  .catch(() => { throw new Error(`${name} is not in ${folder}.`) })

const sha256 = (data) => crypto.createHash('sha256').update(data).digest('hex')

const nextCommands = ({sumsFile, version}) => `Wrote ${sumsFile}

Sign it on the computer that holds the installer signing key, then publish it:
  node tools/installer-signing.mjs sign ${sumsFile}
  gh release upload v${version} --repo furey/freetvbox ${sumsFile} ${sumsFile}.sig`

const main = async () => {
  const [folder, version] = process.argv.slice(2)
  if (!folder || !version) {
    console.error(USAGE)
    process.exitCode = 2
    return
  }
  const sumsFile = await writeDesktopSums({folder, version})
  console.log(nextCommands({sumsFile, version}))
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(error.message)
    process.exitCode = 1
  })
}
