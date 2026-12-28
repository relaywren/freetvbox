#!/bin/sh
set -eu
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../../.." && pwd)
image=freetvbox-reach-test
docker build -q -t "$image" "$here" > /dev/null
docker run --rm --init --privileged --sysctl net.ipv6.conf.all.disable_ipv6=0 \
  -v "$repo/installer:/installer:ro" -v "$repo/install.sh:/install.sh:ro" ${BASELINE:+-v "$BASELINE:/baseline:ro"} \
  -e ONLY -e FILES ${PROGRAM:+-v "$PROGRAM:/reach-program:ro" -e REACH_PROGRAM=/reach-program} \
  "$image" sh /installer/test/containers/inside.sh
