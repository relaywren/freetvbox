#!/bin/sh
home=/root/freetvbox
data=/tmp/sda1/freetvbox
legacy_data=/tmp/sda1/mighty
log=$home/boot.log
disk_reboots=$home/disk-reboots
disk_retry_seconds=600
disk_retry_pause_seconds=30
disk_reboot_limit=3
disk_last_chance_seconds=120
forced_reboot_seconds=90
update_self_check_answer="update.sh ok"
update_script_last_line='main "$@"'
update_check_seconds=10
update_boot_seconds=30
disk_screen_shown=0
data_disk=/dev/sda1
disk_check=/tmp/freetvbox-disk-check.$$

main() {
  [ -f $log ] && mv $log $home/boot.previous.log
  exec > $log 2>&1
  unset LD_PRELOAD
  hostname "$(box_hostname)"
  echo "BOOT_HOOK uptime=$(uptime_seconds) mode=$(boot_mode) cmdline=$(cat /proc/cmdline)"
  if [ "$(boot_mode)" = probe ]; then
    echo "PROBE_OK uptime=$(uptime_seconds)" > $home/probe-ok
    echo "BOOT_HOOK probe only, stock boot continues"
    exit 0
  fi
  uninstall_requested && uninstall_boot
  bring_up_ethernet
  stage ethernet
  restore_update_script
  restore_dhcp_script
  update_step boot
  undo_pending_install
  wait_for 60 drivers_loaded || stop "drivers not loaded"
  stage drivers
  start_dhcp
  set_root_password
  restrict_telnet
  disk_test_wanted && disk_failed "disk test flag set"
  disk_retry_test_wanted && retry_disk "disk retry test flag set"
  wait_for 60 sata_present || retry_disk "/dev/sda1 missing"
  mount_data || retry_disk "mount failed"
  forget_disk_reboots
  stage data
  move_legacy_data
  update_step data-ready
  apply_kept_settings
  ewindow_expected && stop "runlevel $(cmdline_runlevel) starts eWindow, not starting freetvboxd"
  ewindow_running && stop "eWindow running, not starting freetvboxd"
  start_freetvboxd || { disk_readable || unreadable_disk; stop "no start script worked"; }
  stage freetvboxd
  [ -f $data/start-alpine.sh ] && sh $data/start-alpine.sh
  echo "BOOT_HOOK done uptime=$(uptime_seconds)"
  keep_good_copy
  exit 0
}

apply_kept_settings() {
  [ -f $data/.kept-restore/ready ] || return 0
  sh $home/uninstall.sh restore-settings || echo "KEPT_SETTINGS not restored; trying again at the next start"
}

uninstall_requested() {
  [ -f $home/uninstall/requested ] || return 1
  [ -f $home/pending ] && { echo "UNINSTALL skipped: an install is in progress"; return 1; }
  return 0
}

uninstall_boot() {
  stage uninstall
  sh -n $home/uninstall.sh 2>/dev/null || { echo "UNINSTALL uninstall.sh missing; normal start"; return 0; }
  bring_up_ethernet
  wait_for 60 drivers_loaded || echo "UNINSTALL drivers not loaded"
  start_dhcp
  set_root_password
  wait_for 60 sata_present && mount_data
  sh $home/uninstall.sh check
  [ $? = 3 ] && { echo "UNINSTALL did not start; normal start"; return 0; }
  commit_boot
  show_uninstall_screen
  sh $home/uninstall.sh run
  stop "uninstall ended with $?"
}

commit_boot() { : > /tmp/.freetvbox-boot-committed; }

show_uninstall_screen() {
  local screen=$home/uninstall-screen
  [ -x $screen ] || return 0
  ewindow_running && return 0
  (cd /home/hybroad/bin &&
    LD_LIBRARY_PATH=/lib:/usr/lib:/home/hybroad/lib B_REFSW_BOXMODE=2 bmem=970m@2099m \
      FREETVBOX_SCREEN_FILE=$home/uninstall/screen \
      setsid $screen < /dev/null > $home/uninstall/disk-screen.log 2>&1 &)
  echo "UNINSTALL_SCREEN shown uptime=$(uptime_seconds)"
}

disk_test_wanted() {
  [ -f $home/disk-screen.test ] || return 1
  rm -f $home/disk-screen.test
  sync
}

disk_failed() {
  show_disk_screen
  stop "$1"
}

disk_readable() {
  local starter=$data/start-freetvboxd.sh
  lists_whole /tmp/sda1 || return 1
  [ -d $data ] || return 0
  lists_whole $data || return 1
  [ ! -f $starter ] || cat $starter > /dev/null 2>&1
}

lists_whole() { [ -z "$(ls -l $1 2>&1 > /dev/null)" ]; }

unreadable_disk() {
  umount -l /tmp/sda1
  disk_failed "disk mounted but can't be read; disk screen stays"
}

disk_retry_test_wanted() {
  [ -f $home/disk-retry.test ] || return 1
  rm -f $home/disk-retry.test
  sync
}

retry_disk() {
  echo "DISK $1; retrying every ${disk_retry_pause_seconds}s for ${disk_retry_seconds}s"
  disk_reboots_done && mount_late_disk $disk_last_chance_seconds && return 0
  show_disk_screen
  mount_late_disk $disk_retry_seconds && return 0
  reboot_for_disk "$1"
}

mount_late_disk() {
  local waited=0
  while [ $waited -lt $1 ]; do
    sleep $disk_retry_pause_seconds
    waited=$((waited + disk_retry_pause_seconds))
    sata_present && mount_data && { disk_came_back $waited; return 0; }
  done
  return 1
}

disk_came_back() {
  echo "DISK mounted after ${1}s uptime=$(uptime_seconds)"
  [ $disk_screen_shown = 1 ] || { forget_disk_reboots; return 0; }
  reboot_for_disk "disk mounted after the disk screen opened NEXUS"
}

reboot_for_disk() {
  local reboots=$(cat $disk_reboots 2>/dev/null)
  case "$reboots" in ''|*[!0-9]*) reboots=0 ;; esac
  [ $reboots -ge $disk_reboot_limit ] && stop "$1; $disk_reboot_limit reboots done, disk screen stays"
  echo $((reboots + 1)) > $disk_reboots
  sync
  clean_reboot "$1; disk reboot $((reboots + 1)) of $disk_reboot_limit"
  stop "$1; clean reboot $((reboots + 1)) of $disk_reboot_limit"
}

disk_reboots_done() { [ "$(cat $disk_reboots 2>/dev/null)" = $disk_reboot_limit ]; }

forget_disk_reboots() {
  [ -f $disk_reboots ] || return 0
  rm -f $disk_reboots
  sync
}

clean_reboot() {
  if [ -f $home/update.sh ] && sh -n $home/update.sh; then
    sh $home/update.sh clean-reboot "$1"
    return 0
  fi
  echo "BOOT_HOOK no update.sh; plain reboot: $1"
  sync
  setsid sh -c "sleep $forced_reboot_seconds; sync; reboot -f" < /dev/null > /dev/null 2>&1 &
  reboot
}

show_disk_screen() {
  commit_boot
  [ -x $home/disk-screen ] || return 0
  ewindow_expected && return 0
  ewindow_running && return 0
  (cd /home/hybroad/bin &&
    LD_LIBRARY_PATH=/lib:/usr/lib:/home/hybroad/lib B_REFSW_BOXMODE=2 bmem=970m@2099m \
      setsid $home/disk-screen < /dev/null > $home/disk-screen.log 2>&1 &)
  disk_screen_shown=1
  echo "DISK_SCREEN shown uptime=$(uptime_seconds)"
}

start_freetvboxd() {
  commit_boot
  for starter in $data/start-freetvboxd.sh $data/update/previous/start-freetvboxd.sh \
    $data/start-core.sh $data/start-bridge.sh; do
    [ -f $starter ] || continue
    sh -n $starter || { echo "BOOT_HOOK $starter does not parse; trying the next"; continue; }
    sh $starter && return 0
    echo "BOOT_HOOK $starter failed with $?; trying the next"
  done
  return 1
}

update_step() {
  [ -f $home/update.sh ] || return 0
  sh -n $home/update.sh || { echo "BOOT_HOOK update.sh does not parse; skipped"; return 0; }
  if [ "$1" = boot ]; then
    within $update_boot_seconds sh $home/update.sh "$@"
  else
    sh $home/update.sh "$@"
  fi || echo "BOOT_HOOK update.sh $1 failed with $? (137: time limit); boot continues"
}

within() {
  local seconds=$1 pid watcher code
  shift
  "$@" &
  pid=$!
  (sleep $seconds; kill -9 $pid 2>/dev/null) &
  watcher=$!
  wait $pid
  code=$?
  kill $watcher 2>/dev/null
  return $code
}

restore_update_script() {
  local script=$home/update.sh kept=$home/update.sh.previous
  [ -f $kept ] || return 0
  update_script_ready $script && return 0
  cmp -s $script $kept && return 0
  if ! update_script_whole $kept; then
    echo "BOOT_HOOK update.sh and update.sh.previous both fail"
    return 0
  fi
  cp $kept $script.new && chmod 755 $script.new && sync && mv $script.new $script && sync &&
    echo "BOOT_HOOK update.sh failed its self-check; update.sh.previous put back"
}

restore_dhcp_script() {
  local script=$home/udhcpc.script kept=$home/udhcpc.script.previous
  [ -f $kept ] && sh -n $kept 2> /dev/null || return 0
  sh -n $script 2> /dev/null && [ "$(sh $script self-check 2> /dev/null)" = "udhcpc.script ok" ] &&
    return 0
  cp $kept $script.new && chmod 755 $script.new && sync && mv $script.new $script && sync &&
    echo "BOOT_HOOK udhcpc.script failed its self-check; udhcpc.script.previous put back"
}

update_script_ready() {
  local answer=/tmp/freetvbox-update-self-check line=
  update_script_whole $1 || return 1
  rm -f $answer
  within $update_check_seconds sh $1 self-check > $answer 2> /dev/null
  [ $? = 137 ] && echo "BOOT_HOOK $1 self-check stopped after ${update_check_seconds}s"
  read -r line < $answer 2> /dev/null
  [ "$line" = "$update_self_check_answer" ]
}

update_script_whole() {
  [ -s $1 ] && sh -n $1 2> /dev/null && [ "$(sed -n '$p' $1)" = "$update_script_last_line" ]
}

keep_good_copy() {
  [ "$0" = $home/boot.sh ] || return 0
  cmp -s $home/boot.sh $home/boot.sh.good && return 0
  cp $home/boot.sh $home/boot.sh.good.new && mv $home/boot.sh.good.new $home/boot.sh.good && sync
}

boot_mode() { cat $home/mode 2>/dev/null || echo run; }

undo_pending_install() {
  [ -f $home/pending ] || return 0
  local fallback=$(rollback_memconfig_file)
  [ -n "$fallback" ] || { echo "PENDING but no saved MEMCONFIG to fall back to"; return 0; }
  cd /home/hybroad/bin &&
    LD_LIBRARY_PATH=/lib:/usr/lib:/home/hybroad/lib ./yuxing-utility.elf -env MEMCONFIG \
      "$(cat $fallback)" > /dev/null 2>&1
  sync
  cd /
  echo "PENDING install: $(basename $fallback) written back until the installer confirms"
}

rollback_memconfig_file() {
  [ -s $home/memconfig.previous ] && { echo $home/memconfig.previous; return; }
  [ -s $home/memconfig.original ] && echo $home/memconfig.original
}

move_legacy_data() {
  [ -d $legacy_data ] && [ ! -L $legacy_data ] && [ ! -e $data ] || return 0
  mv $legacy_data $data && ln -s freetvbox $legacy_data &&
    echo "MOVED $legacy_data to $data (symlink left behind)"
}

requested_address() {
  sed -n "s/^$1=//p" "${FREETVBOX_FIXED_CONF:-/root/freetvbox/fixed-address.conf}" 2>/dev/null |
    awk -F. 'NR == 1 { if (NF != 4) exit
      for (i = 1; i <= 4; i++) if ($i !~ /^[0-9]+$/ || $i > 255) exit
      print "-r " $0 }'
}

start_dhcp() {
  [ -f $home/udhcpc.script ] || return 0
  kill -0 "$(cat /tmp/freetvbox-udhcpc.pid 2>/dev/null)" 2>/dev/null && return 0
  udhcpc -i eth0 -b -t 5 -T 3 -A 30 -s $home/udhcpc.script -x "hostname:$(hostname)" \
    $(requested_address eth0) -p /tmp/freetvbox-udhcpc.pid >> $home/dhcp.log 2>&1 &
  echo "DHCP started; fallback address stays $(fallback_address)"
}

set_root_password() {
  [ -s $home/root.hash ] || return 0
  local hash=$(cat $home/root.hash)
  awk -F: -v OFS=: -v hash="$hash" '$1 == "root" { $2 = hash } { print }' /etc/passwd \
    > /tmp/passwd.new && cat /tmp/passwd.new > /etc/passwd && rm -f /tmp/passwd.new &&
    echo "ROOT password set"
}

restrict_telnet() {
  local fallback=$(fallback_address)
  [ -n "$fallback" ] || return 0
  [ -s $home/root.hash ] || { echo "TELNET left open: no root password saved"; return 0; }
  [ -f $home/pending ] && { echo "TELNET open on all addresses until the installer confirms"; return 0; }
  killall telnetd 2>/dev/null
  telnetd -b "$fallback" && echo "TELNET limited to $fallback"
}

mount_data() {
  mkdir -p /tmp/sda1
  grep -q ' /tmp/sda1 ' /proc/mounts || mount -t xfs $data_disk /tmp/sda1
}

bring_up_ethernet() {
  local fallback=$(fallback_address)
  ip link set eth0 up
  [ -n "$fallback" ] || return 0
  ip -4 addr show eth0 | grep -q "inet $fallback/" && return 0
  ip addr add "$fallback/16" dev eth0 && echo "FALLBACK $fallback added"
}

box_hostname() {
  local mac=$(echo "${1:-$(cat /sys/class/net/eth0/address 2>/dev/null)}" | tr -d ':' |
    tr 'A-F' 'a-f')
  local suffix=${mac#${mac%????}}
  case "$suffix" in
    [0-9a-f][0-9a-f][0-9a-f][0-9a-f]) echo "freetvbox-$suffix" ;;
    *) echo freetvbox ;;
  esac
}

fallback_address() {
  local mac=$(cat /sys/class/net/eth0/address 2>/dev/null)
  [ -n "$mac" ] || return 0
  local fifth=$(link_local_octet "$(echo $mac | cut -d: -f5)")
  local sixth=$(link_local_octet "$(echo $mac | cut -d: -f6)")
  echo "169.254.$fifth.$sixth"
}

link_local_octet() {
  local value=$((0x$1))
  [ $value -lt 1 ] && value=1
  [ $value -gt 254 ] && value=254
  echo $value
}

stage() { echo "STAGE $1 uptime=$(uptime_seconds)"; }
uptime_seconds() { cut -d' ' -f1 /proc/uptime; }
drivers_loaded() { grep -q wakeup_drv /proc/modules; }

sata_present() {
  data_disk=/dev/sda1
  [ -b $data_disk ] && return 0
  data_disk=/dev/sda
  [ -b $data_disk ] && whole_disk_known
}

whole_disk_known() {
  case "$(cat $disk_check 2>/dev/null)" in
    whole) return 0 ;;
    reading) return 1 ;;
  esac
  echo reading > $disk_check
  (if whole_disk; then
    echo "DISK /dev/sda holds XFS with no partition table"
    echo whole > $disk_check
  else
    echo other > $disk_check
  fi) &
  return 1
}

whole_disk() {
  internal_disk || return 1
  dd if=/dev/sda bs=512 count=1 2> /dev/null | od -v -b | awk '
    $1 == "0000000" { xfs = $2 $3 $4 $5 == "130106123102" }
    $1 == "0000760" { table = $16 $17 == "125252" }
    END { exit xfs && table == 0 ? 0 : 1 }'
}

internal_disk() {
  local link=$(readlink /sys/block/sda) port
  case "$link" in
    */usb*) return 1 ;;
    */ata[0-9]*/host*/block/sda) ;;
    *) return 1 ;;
  esac
  port=$(echo "$link" | sed 's|.*/ata\([0-9]*\)/.*|\1|')
  set -- $(ls "/sys/block/$(echo "$link" | sed 's|/ata[0-9].*||')" |
    sed -n 's/^ata\([0-9]*\)$/\1/p' | sort -n)
  [ $# -eq 2 ] && [ "$1" = "$port" ]
}

ewindow_running() { ls -l /proc/[0-9]*/exe 2>/dev/null | grep -q eWindow; }

cmdline_runlevel() {
  awk '{ for (i = 1; i <= NF; i++) if ($i ~ /^runlevel=/) level = substr($i, 10) }
    END { print level }' /proc/cmdline
}

ewindow_expected() {
  case "$(cmdline_runlevel)" in
    [1-6]|255) return 0 ;;
  esac
  return 1
}

stop() { echo "STOP: $1"; exit 3; }

wait_for() {
  local tries=$1
  shift
  while [ $tries -gt 0 ]; do
    "$@" && return 0
    tries=$((tries - 1))
    sleep 1
  done
  return 1
}

main
