#!/usr/bin/env node
import fs from 'node:fs/promises'
import path from 'node:path'
import {fileURLToPath} from 'node:url'
import {DESKTOP_APPS, versionedAppName} from './desktop-app-sums.mjs'

export const DOWNLOAD_PAGES = ['README.md', 'docs/install.md']
export const VERSION_FILES = ['freetvboxd/freetvboxd.c', 'installer/package.json',
  ...DOWNLOAD_PAGES]

const RELEASES = 'https://github.com/furey/freetvbox/releases'
const RELEASE_VERSION = /^[1-9]\d*\.\d+\.\d+$/
const DOWNLOAD_TABLE_TOP =
  /^(\| Computer +\|)( Download +)\|\n(\| -+ \|)( -+ )\|\n(\|[^|\n]+\|)([^|\n]+)\|/m
const USAGE = `set-version.mjs: set the version of a public release

Usage:
  node tools/set-version.mjs <version> [folder of the repository]

It writes the version into ${VERSION_FILES.slice(0, 2).join(' and ')}, and into the names and
links of the desktop apps in ${DOWNLOAD_PAGES.join(' and ')}. It commits nothing.`

export const setVersion = async ({root, version}) => {
  if (!RELEASE_VERSION.test(version)) {
    throw new Error(`${version} is not the version of a public release, such as 1.0.12.`)
  }
  const changes = await Promise.all(VERSION_FILES.map(async (file) => {
    const text = await fs.readFile(path.join(root, file), 'utf8')
    return {file, text: withVersion({file, text, version})}
  }))
  for (const {file, text} of changes) await fs.writeFile(path.join(root, file), text)
}

const withVersion = ({file, text, version}) => {
  if (DOWNLOAD_PAGES.includes(file)) return withVersionedLinks({file, text, version})
  const place = file.endsWith('.json')
    ? /^( {2}"version": ")[^"]*(",)$/m
    : /^(#define FREETVBOXD_VERSION ")[^"]*(")$/m
  if (!place.test(text)) throw new Error(`${file} has no version.`)
  return text.replace(place, (_, before, after) => `${before}${version}${after}`)
}

const withVersionedLinks = ({file, text, version}) =>
  withFittedHeader(DESKTOP_APPS.reduce((page, app) => {
    const link = linkPattern(app)
    if (!link.test(page)) throw new Error(`${file} has no download link for ${app}.`)
    const name = versionedAppName({app, version})
    return page.replaceAll(link, `[${name}](${RELEASES}/download/v${version}/${name})`)
  }, text))

const withFittedHeader = (page) => page.replace(DOWNLOAD_TABLE_TOP,
  (_, title, titleCell, line, lineCell, row, rowCell) => {
    const width = rowCell.length
    return `${title}${titleCell.trimEnd().padEnd(width)}|\n${line} ${'-'.repeat(width - 2)} |\n` +
      `${row}${rowCell}|`
  })

const linkPattern = (app) => {
  const name = versionedAppName({app, version: 'VERSION'}).replaceAll('.', '\\.')
    .replace('VERSION-', '(?:\\d+\\.\\d+\\.\\d+-)?')
  return new RegExp(`\\[${name}\\]\\(${RELEASES.replaceAll('.', '\\.')}/[^)\\s]+/${name}\\)`, 'g')
}

const main = async () => {
  const [version, folder] = process.argv.slice(2)
  if (!version) {
    console.error(USAGE)
    process.exitCode = 2
    return
  }
  const root = folder ?? path.dirname(path.dirname(fileURLToPath(import.meta.url)))
  await setVersion({root, version})
  console.log(`Set the version to ${version} in ${VERSION_FILES.join(', ')}.`)
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(error.message)
    process.exitCode = 1
  })
}
