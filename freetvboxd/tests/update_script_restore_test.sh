#!/bin/sh
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
failures=0

main() {
  test_same_answer_everywhere
  test_passing_script_left_alone
  test_failing_script_gets_the_previous_copy
  test_cut_short_script_gets_the_previous_copy
  test_broken_previous_copy_left_out
  test_no_previous_copy_no_change
  test_empty_previous_copy_left_out
  test_hung_self_check_is_stopped
  test_hung_boot_step_is_stopped
  test_failing_dhcp_script_gets_the_previous_copy
  test_good_dhcp_script_left_alone
  test_dhcp_script_with_no_previous_copy_left_alone
  [ $failures = 0 ] || { echo "update_script_restore_test: $failures failures"; exit 1; }
  echo "update_script_restore_test: all passed"
}

test_same_answer_everywhere() {
  setup
  load
  expect "$(sh $repo/boot-hook/update.sh self-check)" "$update_self_check_answer" \
    "answer: update.sh gives what boot.sh expects"
  expect "$(grep -c "UPDATE_SCRIPT_SELF_CHECK_ANSWER \"$update_self_check_answer\"" \
    $repo/freetvboxd/boot_files.h)" 1 "answer: freetvboxd expects the same"
}

test_failing_dhcp_script_gets_the_previous_copy() {
  local broken
  for broken in 'if then fi (' 'exit 1' ''; do
    setup
    printf '%s\n' "$broken" > $home/udhcpc.script
    echo 'echo old' > $home/udhcpc.script.previous
    restore_dhcp
    expect "$(cat $home/udhcpc.script)" 'echo old' "dhcp script \"$broken\": previous copy put back"
  done
}

test_good_dhcp_script_left_alone() {
  setup
  cp $repo/boot-hook/udhcpc.script $home/udhcpc.script
  echo 'echo old' > $home/udhcpc.script.previous
  restore_dhcp
  expect "$(cmp -s $repo/boot-hook/udhcpc.script $home/udhcpc.script && echo same)" same \
    "dhcp script: a good one stays"
}

test_dhcp_script_with_no_previous_copy_left_alone() {
  setup
  echo 'echo old' > $home/udhcpc.script
  restore_dhcp
  expect "$(cat $home/udhcpc.script)" 'echo old' "dhcp script: no previous copy, no change"
}

test_passing_script_left_alone() {
  setup
  cp $repo/boot-hook/update.sh $home/update.sh
  echo 'echo old' > $home/update.sh.previous
  restore
  expect "$(cmp -s $repo/boot-hook/update.sh $home/update.sh && echo same)" same \
    "passing: update.sh kept"
  expect "$(grep -c 'put back' $root/out)" 0 "passing: nothing logged"
}

test_failing_script_gets_the_previous_copy() {
  setup
  printf '#!/bin/sh\nexit 1\n' > $home/update.sh
  cp $repo/boot-hook/update.sh $home/update.sh.previous
  restore
  expect "$(cmp -s $repo/boot-hook/update.sh $home/update.sh && echo same)" same \
    "failing: previous copy put back"
  expect "$(grep -c 'update.sh.previous put back' $root/out)" 1 "failing: logged"
  expect "$(test -x $home/update.sh && echo executable)" executable "failing: executable"
}

test_cut_short_script_gets_the_previous_copy() {
  setup
  sed '$d' $repo/boot-hook/update.sh > $home/update.sh
  cp $repo/boot-hook/update.sh $home/update.sh.previous
  restore
  expect "$(cmp -s $repo/boot-hook/update.sh $home/update.sh && echo same)" same \
    "cut short: previous copy put back"
}

test_broken_previous_copy_left_out() {
  setup
  printf '#!/bin/sh\nexit 1\n' > $home/update.sh
  printf 'if then fi (\n' > $home/update.sh.previous
  restore
  expect "$(cat $home/update.sh)" "$(printf '#!/bin/sh\nexit 1')" "broken previous: no change"
  expect "$(grep -c 'both fail' $root/out)" 1 "broken previous: logged"
}

test_no_previous_copy_no_change() {
  setup
  printf '#!/bin/sh\nexit 1\n' > $home/update.sh
  restore
  expect "$(cat $home/update.sh)" "$(printf '#!/bin/sh\nexit 1')" "no previous: no change"
}

test_empty_previous_copy_left_out() {
  setup
  printf '#!/bin/sh\nexit 1\n' > $home/update.sh
  : > $home/update.sh.previous
  restore
  expect "$(cat $home/update.sh)" "$(printf '#!/bin/sh\nexit 1')" "empty previous: no change"
  expect "$(grep -c 'both fail' $root/out)" 1 "empty previous: logged"
}

test_hung_self_check_is_stopped() {
  setup
  printf '#!/bin/sh\nmain() { sleep 30; }\nmain "$@"\n' > $home/update.sh
  cp $repo/boot-hook/update.sh $home/update.sh.previous
  local started=$(date +%s)
  restore
  expect "$(( $(date +%s) - started < 10 ))" 1 "hung self-check: stopped at the limit"
  expect "$(grep -c 'self-check stopped after 1s' $root/out)" 1 "hung self-check: logged"
  expect "$(cmp -s $repo/boot-hook/update.sh $home/update.sh && echo same)" same \
    "hung self-check: previous copy put back"
}

test_hung_boot_step_is_stopped() {
  setup
  printf '#!/bin/sh\nsleep 30\n' > $home/update.sh
  local started=$(date +%s)
  (load; update_step boot) > $root/out 2>&1
  expect "$(( $(date +%s) - started < 10 ))" 1 "hung boot step: stopped at the limit"
  expect "$(grep -c 'update.sh boot failed with 137' $root/out)" 1 "hung boot step: logged"
}

setup() {
  root=$(mktemp -d)
  home=$root/home
  mkdir -p $home
}

load() {
  eval "$(grep -E '^(update_self_check_answer|update_script_last_line)=' $repo/boot-hook/boot.sh)"
  update_check_seconds=1
  update_boot_seconds=1
  local name code
  for name in restore_update_script update_script_ready update_script_whole within update_step \
    restore_dhcp_script; do
    code=$(sed -n "/^$name() [{]/,/^[}]/p" $repo/boot-hook/boot.sh)
    eval "$code"
  done
  sync() { :; }
}

restore() {
  (load; restore_update_script) > $root/out 2>&1
}

restore_dhcp() {
  (load; restore_dhcp_script) > $root/out 2>&1
}

expect() {
  [ "$1" = "$2" ] && return 0
  failures=$((failures + 1))
  echo "FAIL $3: got '$1', want '$2'"
}

main
