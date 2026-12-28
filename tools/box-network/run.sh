#!/bin/sh
set -eu
repo=$(cd "$(dirname "$0")/../.." && pwd)
image=freetvbox-box-network
docker image inspect freetvbox-box-shell > /dev/null 2>&1 ||
  docker build -q -t freetvbox-box-shell "$repo/tools/box-shell" > /dev/null
docker build -q -t $image "$repo/tools/box-network" > /dev/null
docker run --rm --network none --cap-add NET_ADMIN --cap-add SYS_ADMIN \
  --security-opt apparmor=unconfined -v "$repo:/v:ro" $image \
  sh /v/freetvboxd/tests/fixed_address_network_test.sh
