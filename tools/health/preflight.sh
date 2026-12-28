#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."

logs=build/health/preflight
status=$logs/status
full_stamp=build/health/preflight-passed
quick_stamp=build/health/preflight-quick-passed
stop_grace_seconds=10
checks=
build_mac_inputs="third-party vendor-harvest alpine/alpine-rootfs.tar.gz boot-hook/hook.so
  installer/payload reference"
shared_files='./ui/embed-fonts.sh && ./ui/embed-game-art.sh && ./ui/host/build-lvgl.sh'
build_mac=${FTB_REMOTE:-$HOME/.local/bin/ftb-remote}
[ -x "$build_mac" ] && [ -z "${FREETVBOX_LOCAL_ONLY:-}" ] || build_mac=

main() {
  local tier stamp key commit started clean_at_start=yes
  tier=$(tier_from "${1:-}")
  stamp=$full_stamp
  [ "$tier" = full ] || stamp=$quick_stamp
  key=$(sh tools/health/content-key.sh)
  commit=$(git rev-parse HEAD)
  git diff --quiet HEAD || clean_at_start=no
  started=$(date +%s)
  rm -f $stamp
  rm -rf $logs
  mkdir -p $status
  trap stop_and_exit INT TERM
  echo "Preflight, $tier tier, $(place_name)"
  [ -z "$build_mac" ] || run_serial build-mac prepare_build_mac
  run_serial prepare in_checkout sh -c "$shared_files"
  set -m
  "${tier}_checks"
  set +m
  if ! wait_for_checks; then
    report_failure "$started"
    exit 1
  fi
  print_table
  echo "PREFLIGHT PASSED in $(duration $(($(date +%s) - started)))"
  stamp_tree "$stamp" "$key" "$commit" "$clean_at_start"
}

tier_from() {
  case "$1" in
    "") echo full ;;
    --quick) echo quick ;;
    *) echo "Usage: sh tools/health/preflight.sh [--quick]" >&2; exit 2 ;;
  esac
}

full_checks() {
  start sanitize-leak-walk sh tools/health/host-sanitize.sh leak-walk
  start sanitize-asan-walk sh tools/health/host-sanitize.sh asan-walk
  start sanitize-leak-tests sh tools/health/host-sanitize.sh leak-tests
  start sanitize-asan-tests sh tools/health/host-sanitize.sh asan-tests
  start host-preview-1080 env FREETVBOX_HOST_SCALE=1.5 HOST_OUT=build/host-1080 ./ui/host/build-host.sh
  start soak sh tools/health/host-soak.sh
  quick_checks
}

quick_checks() {
  start_in_order games-build freetvboxd-build web-app-build
  start host-preview ./ui/host/build-host.sh
  start host-plain-look sh tools/health/host-plain-look.sh
  start games-host-build ./freetvbox-games/build-host.sh
  start unit-tests env FREETVBOX_NEEDS_MAKER_LIBRARY=1 sh freetvboxd/tests/run.sh
  start web-app-tests sh tools/health/web-tests.sh
  start release-tests sh -c 'node --test tools/release.test.mjs'
  start installer-tests sh -c 'cd installer && npm test'
  start powershell-tests sh tools/test-powershell.sh
}

place_name() {
  [ -n "$build_mac" ] && echo "on the build Mac" || echo "on this Mac"
}

prepare_build_mac() {
  FTB_SUFFIX=-preflight FTB_INPUTS="$build_mac_inputs" FTB_NO_COPY_BACK=1 \
    "$build_mac" "$PWD" "sh tools/health/build-mac.sh ready"
}

in_checkout() {
  if [ -n "$build_mac" ]; then
    FTB_SUFFIX=-preflight FTB_NO_SYNC=1 FTB_NO_COPY_BACK=1 \
      "$build_mac" "$PWD" "$(remote_command "$@")"
  else
    "$@"
  fi
}

remote_command() {
  local word
  printf 'mkdir -p build/health && ps -o pgid= -p $$ >> build/health/build-mac-groups &&'
  printf ' BUILDX_NO_DEFAULT_ATTESTATIONS=1'
  for word in "$@"; do printf ' %s' "$(printf '%s' "$word" | sed 's/[^A-Za-z0-9_./=-]/\\&/g')"; done
}

stop_build_mac() {
  [ -z "$build_mac" ] || FTB_SUFFIX=-preflight FTB_NO_SYNC=1 FTB_NO_COPY_BACK=1 \
    "$build_mac" "$PWD" "sh tools/health/build-mac.sh stop" || :
}

fetch_build_mac_results() {
  [ -z "$build_mac" ] || FTB_SUFFIX=-preflight FTB_NO_SYNC=1 FTB_BACK_SKIP="host host-1080" \
    "$build_mac" "$PWD" true || :
}

run_serial() {
  local name=$1
  shift
  checks="$checks $name"
  run_check "$name" "$@"
  passed "$name" || { report_failure "$started"; exit 1; }
}

start() {
  local name=$1
  shift
  checks="$checks $name"
  run_check "$name" in_checkout "$@" &
  echo $! > $status/$name.group
}

start_in_order() {
  local name
  for name in "$@"; do checks="$checks $name"; done
  run_in_order "$@" &
  for name in "$@"; do echo $! > $status/$name.group; done
}

run_in_order() {
  local name
  for name in "$@"; do
    run_check "$name" in_checkout ./$(build_script_of "$name")
    passed "$name" || return 0
  done
}

build_script_of() {
  case "$1" in
    games-build) echo freetvbox-games/build.sh ;;
    freetvboxd-build) echo freetvboxd/build.sh ;;
    web-app-build) echo web-app/build.sh ;;
  esac
}

run_check() {
  local name=$1 check_started result=pass
  shift
  check_started=$(date +%s)
  "$@" > $logs/$name.log 2>&1 < /dev/null || result=FAIL
  echo "$result $(($(date +%s) - check_started))" > $status/$name.result.tmp
  mv $status/$name.result.tmp $status/$name.result
}

wait_for_checks() {
  while ! all_finished; do
    [ -z "$(first_failure)" ] || { stop_checks 2> /dev/null; return 1; }
    sleep 1
  done
  wait
  [ -z "$(first_failure)" ]
}

all_finished() {
  local name
  for name in $checks; do
    [ -f $status/$name.result ] || return 1
  done
}

first_failure() {
  local name
  for name in $checks; do
    if failed "$name"; then
      echo "$name"
      return 0
    fi
  done
}

passed() {
  [ "$(result_of "$1")" = pass ]
}

failed() {
  [ "$(result_of "$1")" = FAIL ]
}

result_of() {
  cut -d ' ' -f 1 $status/$1.result 2>/dev/null || :
}

stop_checks() {
  local groups
  groups=$(running_groups)
  signal_groups TERM $groups
  kill_containers
  stop_build_mac
  wait_until_gone $groups
  signal_groups KILL $groups
  kill_containers
  wait 2>/dev/null || :
}

running_groups() {
  local name
  for name in $checks; do
    [ ! -f $status/$name.group ] || [ -f $status/$name.result ] || cat $status/$name.group
  done
}

signal_groups() {
  local signal=$1 group
  shift
  for group in "$@"; do
    kill -"$signal" -- "-$group" 2>/dev/null || :
    kill -CONT -- "-$group" 2>/dev/null || :
  done
}

kill_containers() {
  local containers
  containers=$(docker ps -q --filter "volume=$PWD" 2>/dev/null || :)
  [ -z "$containers" ] || docker kill $containers > /dev/null 2>&1 || :
}

wait_until_gone() {
  local waited=0
  while any_group_alive "$@" && [ $waited -lt $stop_grace_seconds ]; do
    sleep 1
    waited=$((waited + 1))
  done
}

any_group_alive() {
  local group
  for group in "$@"; do
    pgrep -g "$group" > /dev/null && return 0
  done
  return 1
}

stop_and_exit() {
  trap - INT TERM
  echo
  echo "Preflight interrupted: stopping the checks"
  stop_checks 2> /dev/null
  print_table
  exit 130
}

report_failure() {
  local name
  name=$(first_failure)
  fetch_build_mac_results
  print_table
  echo "== Last lines of $logs/$name.log"
  tail -n 30 $logs/$name.log
  echo "PREFLIGHT FAILED at $name after $(duration $(($(date +%s) - $1))): see $logs/$name.log"
}

print_table() {
  local name result seconds
  for name in $checks; do
    if [ -f $status/$name.result ]; then
      read -r result seconds < $status/$name.result
      printf '%-20s %-8s %s\n' "$name" "$result" "$(duration "$seconds")"
    else
      printf '%-20s %s\n' "$name" stopped
    fi
  done
  grep -sh '^WEB BROWSER TESTS SKIPPED' $logs/web-app-tests.log || :
}

stamp_tree() {
  local stamp=$1 key=$2 commit=$3 clean_at_start=$4
  if [ "$clean_at_start" = no ] || ! git diff --quiet HEAD; then
    echo "Not stamped: the tree has uncommitted changes, so the pass does not match commit $commit"
    return 0
  fi
  if [ "$(sh tools/health/content-key.sh)" != "$key" ]; then
    echo "Not stamped: HEAD changed during the run"
    return 0
  fi
  echo "$key $commit" > $stamp
  echo "Stamped $stamp for the tree of commit $commit (the version line does not count)"
}

duration() {
  printf '%dm %02ds' $(($1 / 60)) $(($1 % 60))
}

main "$@"
