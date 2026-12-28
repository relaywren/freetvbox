#!/bin/sh
set -eu
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../../../.." && pwd)
platform=${1:-linux/arm64}
suffix=$(echo "$platform" | tr '/' '-')
shell_image=freetvbox-box-shell-$suffix
image=freetvbox-drive-$suffix

docker build -q --platform "$platform" -t "$shell_image" "$repo/tools/box-shell" > /dev/null
docker build -q --platform "$platform" --build-arg BOX_SHELL="$shell_image" -t "$image" "$here" > /dev/null
docker run --rm --init --privileged --platform "$platform" -v "$repo:/v:ro" "$image" \
  node --test --test-concurrency=1 --test-reporter=spec --test-name-pattern="${2:-.}" /v/installer/test/containers/drive/drive.container.mjs \
  /v/installer/test/containers/drive/whole-disk.container.mjs
docker run --rm --init --privileged --platform "$platform" -v "$repo:/v:ro" "$image" sh /v/freetvboxd/tests/dead_disk_test.sh
