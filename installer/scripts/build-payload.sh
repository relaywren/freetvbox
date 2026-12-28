#!/bin/sh
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
repo=$(cd "$here/.." && pwd)
payload=$here/payload
version=$(sed -n 's/^#define FREETVBOXD_VERSION "\(.*\)"/\1/p' "$repo/freetvboxd/freetvboxd.c")
[ -n "$version" ] || { echo "No FREETVBOXD_VERSION in freetvboxd/freetvboxd.c" >&2; exit 1; }
release=$repo/build/release/v$version
if [ "${FREETVBOX_PAYLOAD_FROM_BUILD:-}" = 1 ]; then
  "$repo/freetvbox-games/build.sh" > /dev/null
  "$repo/freetvbox-media/build.sh" > /dev/null
  "$repo/recorder/build.sh" > /dev/null
  "$repo/freetvboxd/build.sh" > /dev/null
  "$repo/web-app/build.sh" > /dev/null
  box_binaries=$repo
else
  [ -d "$release" ] || {
    echo "No signed release at $release; build it with tools/release-build.sh $version, or set FREETVBOX_PAYLOAD_FROM_BUILD=1 for a dev payload." >&2
    exit 1
  }
  box_binaries=$release
fi
"$repo/boot-hook/build.sh" > /dev/null
"$here/receiver/build.sh" > /dev/null
"$repo/library-check/build.sh" > /dev/null
alpine_packages=$("$repo/alpine/fetch-bootstrap-packages.sh")
rm -rf "$payload"
mkdir -p "$payload/home" "$payload/data" "$payload/welcome" "$payload/compat" "$payload/copy"
cp "$here/receiver/receive-files" "$payload/copy/"
cp "$repo/library-check/library-check" "$payload/compat/"
cp "$repo/boot-hook/hook.so" "$repo/boot-hook/boot.sh" "$repo/boot-hook/update.sh" \
  "$repo/boot-hook/uninstall.sh" "$repo/boot-hook/udhcpc.script" "$payload/home/"
if [ -f "$repo/boot-hook/update-key.pub" ]; then cp "$repo/boot-hook/update-key.pub" "$payload/home/"
else echo "No boot-hook/update-key.pub: boxes installed from this payload do not update" >&2
fi
if [ "$box_binaries" = "$release" ]; then
  cp "$release/freetvboxd" "$release/start-freetvboxd.sh" "$release/wifi-up.sh" \
    "$release/watchdog.sh" "$release/freetvbox-web" "$release/freetvbox-games" \
    "$release/freetvbox-media" "$release/freetvbox-recorder" \
    "$release/start-alpine.sh" "$payload/data/"
else
  cp "$repo/freetvboxd/freetvboxd" "$repo/freetvboxd/start-freetvboxd.sh" "$repo/freetvboxd/wifi-up.sh" \
    "$repo/freetvboxd/watchdog.sh" "$repo/web-app/freetvbox-web" "$repo/freetvbox-games/freetvbox-games" \
    "$repo/freetvbox-media/freetvbox-media" "$repo/recorder/freetvbox-recorder" \
    "$repo/alpine/start-alpine.sh" "$payload/data/"
fi
cp "$repo/freetvboxd/log-cap.sh" "$repo/alpine/bootstrap-alpine.sh" "$repo/boot-hook/boot-splash.raw" \
  "$payload/data/"
set -- $alpine_packages
cp "$repo/$1" "$payload/data/apk-tools-static.apk"
cp "$repo/$2" "$payload/data/alpine-keys.apk"
cp "$repo/$3" "$payload/data/ca-certificates-bundle.apk"
welcome_video=${WELCOME_VIDEO:-$repo/build/welcome/welcome.ts}
if [ -f "$welcome_video" ]; then cp "$welcome_video" "$payload/welcome/welcome.ts"
else echo "No $welcome_video: boxes installed from this payload download the welcome video instead" >&2
fi
node "$here/scripts/required-symbols.mjs" "$repo/vendor-harvest" "$payload/compat/required-symbols.json" \
  "$payload/data/freetvboxd" "$payload/data/freetvbox-web" "$payload/data/freetvbox-games" \
  "$repo/boot-hook/hook.so"
cd "$payload"
VERSION="$version" node -e '
const fs = require("fs"), crypto = require("crypto"), path = require("path")
const files = {}
for (const dir of ["home", "data", "welcome", "compat", "copy"]) for (const name of fs.readdirSync(dir).sort()) {
  const data = fs.readFileSync(path.join(dir, name))
  files[`${dir}/${name}`] = {md5: crypto.createHash("md5").update(data).digest("hex"), bytes: data.length}
}
const tagHeader = fs.readFileSync(process.argv[1], "utf8")
const gameArtTag = (tagHeader.match(/GAME_ART_PACK_TAG "(game-art-[0-9a-f]{8})"/) || [])[1]
fs.writeFileSync("manifest.json", JSON.stringify({built: new Date().toISOString(),
  version: process.env.VERSION, gameArtTag, files}, null, 2) + "\n")
console.log(Object.entries(files).map(([name, f]) => `${name} ${f.bytes}`).join("\n"))
' "$repo/build/generated/game_art_pack_tag.h"
