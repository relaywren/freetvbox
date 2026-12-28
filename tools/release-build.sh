#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
version=${1:?usage: tools/release-build.sh <version>}
out=build/release/v$version

main() {
  FREETVBOX_NEEDS_MAKER_LIBRARY=1 sh freetvboxd/tests/run.sh
  ./freetvbox-games/build.sh > /dev/null
  ./freetvbox-media/build.sh > /dev/null
  ./recorder/build.sh > /dev/null
  ./freetvboxd/build.sh > /dev/null
  ./web-app/build.sh > /dev/null
  collect_update_set
  sh tools/licences.sh "$out/licences"
  sh tools/source-bundle.sh "$version" "build/release/v$version-source" third-party
  collect_game_art
}

collect_update_set() {
  rm -rf "$out"
  mkdir -p "$out"
  cp freetvboxd/freetvboxd freetvboxd/start-freetvboxd.sh freetvboxd/wifi-up.sh \
    freetvboxd/watchdog.sh web-app/freetvbox-web freetvbox-games/freetvbox-games \
    freetvbox-media/freetvbox-media recorder/freetvbox-recorder \
    alpine/start-alpine.sh "$out/"
}

collect_game_art() {
  local art_tag
  art_tag=$(sed -n 's/^#define GAME_ART_PACK_TAG "\(.*\)"$/\1/p' build/generated/game_art_pack_tag.h)
  [ -n "$art_tag" ] || { echo "No GAME_ART_PACK_TAG in build/generated/game_art_pack_tag.h" >&2; exit 1; }
  rm -rf "build/release/$art_tag"
  cp -R "build/game-art/$art_tag" "build/release/$art_tag"
}

main
