#!/bin/sh
uninstall_script_version=2
root=${UNINSTALL_ROOT:-}
home=$root/root/freetvbox
legacy_home=$root/root/mighty
disk=$root/tmp/sda1
data=$disk/freetvbox
legacy_data=$disk/mighty
kept=$disk/freetvbox-kept
install_hold=$data/installing
pvr=$disk/PVR
originals=$pvr/fetch-originals
imported=$data/alpine/recordings/Imported
recordings=$data/alpine/recordings
dvr=$data/alpine/var/lib/tvheadend/dvr
relink_hold=$data/fetch-relink-hold
games=$data/games
tvheadend_config=$data/alpine/var/lib/tvheadend
staged_settings=$data/kept-settings.txt
waiting=$data/.kept-restore
kept_settings_name=settings.txt
kept_settings_format=freetvbox-kept-settings
kept_settings_version=1
kept_text_files="settings.conf favourites.txt reminders.txt recording-priority.txt remote-keys.txt
  dlna-name progress.txt deleted.txt pinned.txt stopped-episodes.txt recorded-episodes.txt
  hidden-channels.txt remote-buttons streams.json"
kept_markers="dlna-disabled audio-tracks.disabled"
dropped_on_keep="web-app-pairing tailscale bluetooth-remote wifi-password developer-keys"
state=$home/uninstall
requested=$state/requested
unread_note=$home/uninstall-unread
plan_file=$state/plan
done_file=$state/done
failures_file=$state/failures
started_file=$state/started
changed_file=$state/freetvbox-changed
handover_file=$state/handover
screen_copy=$home/uninstall-screen
cancelled_file=$state/cancelled
screen_file=$state/screen
log_file=$state/log
ram_cancelled=${UNINSTALL_RAM_NOTE:-/tmp/freetvbox-uninstall-cancelled}
mounts=${UNINSTALL_MOUNTS:-/proc/mounts}
env_copies=${UNINSTALL_ENV_COPIES:-/dev/mmcblk0p1 /dev/mmcblk0p2}
splash_target=${UNINSTALL_SPLASH_TARGET:-/dev/mmcblk0p3}
splash_source=${UNINSTALL_SPLASH_SOURCE:-/dev/mmcblk0p4}
hook_path=/root/freetvbox/hook.so
disk_devices="/dev/sda1 /dev/sda"
steps="check fetch keep delete trim splash boot-settings hook restart"
eMMC_keep="hook.so boot.sh boot.sh.good uninstall.sh uninstall uninstall-screen memconfig.original
  root.hash udhcpc.script mode boot.log boot.previous.log"
boot_marker_token=uninstall_boot
failure_limit=3
retry_wait_seconds=${UNINSTALL_RETRY_WAIT:-60}
env_attempts=5
env_retry_seconds=${UNINSTALL_ENV_RETRY_WAIT:-2}
request_lifetime_seconds=600
tvheadend_stop_seconds=30
clock_floor=1577836800
soon_seconds=1800
splash_first_block=256
splash_blocks=1620
splash_bytes=829440
min_free_kb=1024
action_count=0
dry_run=0
reason=
stopped_advice="Don't unplug the box. Plug in a network cable, then uninstall again from a computer: furey.github.io/freetvbox/uninstall."
computer_needed="This box needs a computer to uninstall. See furey.github.io/freetvbox/uninstall."

main() {
  case "$1" in
    plan) dry_run=1; plan_report "${2:-b}" ;;
    summary) dry_run=1; summary "${2:-b}" ;;
    request) request "${2:-}" ;;
    check) check_command ;;
    run) run_command "$2" ;;
    cancel) cancel_command ;;
    expire) expire_command ;;
    status) status_command ;;
    export) dry_run=1; export_settings "${2:-$staged_settings}" ;;
    kept) dry_run=1; kept_command ;;
    kept-read) dry_run=1; kept_read_command "$2" "$3" ;;
    bring-back) bring_back_command "$2" ;;
    bring-back-games) bring_back_games_command "$2" ;;
    restore-settings) restore_settings_command "$2" ;;
    forget) forget_command "$2" "$3" ;;
    entries-done) entries_done_command "$2" ;;
    setting) setting_command "$2" ;;
    version) echo "$uninstall_script_version" ;;
    *) echo "Use: uninstall.sh plan <a|b|c> | summary <a|b|c> | request <a|b|c> | check |" \
      "run [--finish] | cancel | expire | status | export [file] | kept | kept-read <id> [dvr] |" \
      "bring-back <id> | bring-back-games <id> | entries-done <id> | restore-settings | forget <id> [--brought-back] |" \
      "setting <file> | version" >&2
      exit 2 ;;
  esac
}

request() {
  local level=$1 code
  valid_level "$level" || refuse_request 2 "Unknown uninstall level \"$level\"."
  request_blocker
  code=$?
  [ $code = 0 ] || refuse_request $code "$reason"
  boot_files_handle_uninstall || refuse_request 6 "$computer_needed"
  rm -f $staged_settings $staged_settings.new
  local plan
  plan=$(build_plan "$level") || refuse_request 5 "$(plan_refusal)"
  printf '%s\n' "$plan" | plan_paths_allowed > /dev/null || refuse_request 5 "$(plan_refusal)"
  [ "$level" = b ] || export_settings $staged_settings ||
    refuse_request 5 "The settings to keep couldn't be written to the hard disk. Nothing was deleted. Free some space, then try again."
  [ "$level" = b ] || unread_files_told || refuse_request 5 "$reason"
  save_request "$level" "$plan" ||
    refuse_request 5 "The box's settings storage can't be written to. Restart the box and try again."
  printf '%s\n' "$plan" | summary_of_plan
  kept_summary "$level"
  echo "plan_id=$(plan_value id)"
  log "requested level $level"
}

request_blocker() {
  [ -f $requested ] && { reason="An uninstall is already waiting for the box to restart."; return 4; }
  [ -f $home/update/trial ] && { reason="An update is being checked. Try again in 10 minutes."; return 5; }
  [ -f $home/pending ] && {
    reason="The install isn't finished. Run the installer again, then uninstall."
    return 5
  }
  clock_is_set || { reason="The box clock isn't set yet. Try again in a few minutes."; return 5; }
  recording_soon && return 7
  start_settings_ok || return 5
  storage_writable || return 5
  layout_ok || return 5
  return 0
}

plan_refusal() {
  echo "Some Freetvbox recordings can't be matched to the Fetch folder. Run the Freetvbox installer's uninstall command with --dry-run from a computer to see them."
}

refuse_request() {
  [ ! -f $staged_settings ] || [ -f $requested ] || rm -f $staged_settings
  echo "REFUSED $2"
  exit $1
}

save_request() {
  rm -rf $state.new || return 1
  mkdir -p $state.new || return 1
  printf '%s\n' "$2" > $state.new/plan || return 1
  echo "$1 $(date +%s)" > $state.new/requested.new || return 1
  sync
  rm -rf $state && mv $state.new $state || return 1
  mv $state/requested.new $requested || return 1
  sync
  [ -s $plan_file ] && [ -s $requested ]
}

check_command() {
  install_pending && { echo "UNINSTALL_CHECK skipped: an install is in progress"; return 3; }
  if ! load_request; then
    echo "UNINSTALL_CHECK no valid request: $reason"
    may_cancel || return 1
    cancel_request "$reason"
    return 3
  fi
  if ! step_check; then
    echo "UNINSTALL_CHECK refused: $reason"
    may_cancel || return 1
    cancel_request "$reason"
    return 3
  fi
  echo "UNINSTALL_CHECK ok level=$level"
}

may_cancel() {
  started && return 1
  freetvbox_intact
}

freetvbox_intact() {
  [ -f $changed_file ] && return 1
  disk_mounted || return 0
  [ -f $data/start-freetvboxd.sh ]
}

install_pending() {
  [ -f $home/pending ]
}

run_command() {
  install_pending && { echo "UNINSTALL_RUN skipped: an install is in progress"; return 3; }
  if [ "$1" = --finish ]; then
    started || { echo "REFUSED No started uninstall to finish on this box."; return 4; }
    rm -f $failures_file
  fi
  load_request || { show_screen stopped "Uninstall stopped" "$reason"; return 2; }
  rm -f $install_hold
  log "run level $level"
  [ -f $handover_file ] && { hand_over; return $?; }
  local step result
  for step in $steps; do
    step_done $step && continue
    show_progress $step
    reason=
    if ! run_step $step; then
      failed_step $step
      result=$?
      [ $result = 5 ] || return $result
      hand_over
      return $?
    fi
    mark_done $step
    [ "$UNINSTALL_STOP_AFTER" = $step ] && exit 137
  done
  return 0
}

hand_over() {
  : > $handover_file
  sync
  log "handing over to the Fetch software with Freetvbox files left on the disk"
  local step
  for step in boot-settings hook restart; do
    step_done $step && continue
    show_screen running "Uninstalling Freetvbox" \
      "Some Freetvbox files couldn't be deleted and stay on the hard disk. The Fetch software starts when this is done. Don't unplug the box."
    [ $step = restart ] && [ -z "$UNINSTALL_NO_RETRY" ] && sleep $retry_wait_seconds
    reason=
    if ! run_step $step; then
      log "handover step $step failed: $reason"
      show_screen stopped "Uninstall stopped" \
        "$reason $stopped_advice"
      return 2
    fi
    mark_done $step
  done
  return 0
}

run_step() {
  case $1 in
    check) step_check ;;
    fetch) step_fetch ;;
    keep) step_keep ;;
    delete) step_delete ;;
    trim) step_trim ;;
    splash) step_splash ;;
    boot-settings) step_boot_settings ;;
    hook) step_hook ;;
    restart) step_restart ;;
  esac
}

cancel_command() {
  started && { echo "REFUSED The uninstall has started and can't be cancelled."; return 4; }
  rm -rf $state $screen_copy $staged_settings
  sync
  echo "CANCELLED"
}

expire_command() {
  [ -f $requested ] || return 0
  started && return 0
  local asked=$(cut -d' ' -f2 $requested 2> /dev/null) now=$(date +%s)
  case "$asked" in ''|*[!0-9]*) asked=0 ;; esac
  [ "$now" -ge $clock_floor ] || return 0
  [ $((now - asked)) -ge $request_lifetime_seconds ] || [ "$asked" -gt "$now" ] || return 0
  cancel_request "The box didn't restart within 10 minutes of the request, so the uninstall was cancelled. Try again."
  rm -f $screen_copy
  echo "EXPIRED"
}

status_command() {
  [ -f $requested ] || { echo "requested none"; return 0; }
  echo "requested $(cat $requested)"
  echo "done $(tr '\n' ' ' < $done_file 2> /dev/null)"
  echo "failures $(number_in $failures_file)"
  echo "started $(started && echo yes || echo no)"
  [ -f $screen_file ] && sed -n '2,3p' $screen_file
  return 0
}

step_check() {
  storage_writable || return 1
  start_settings_ok || return 1
  step_done delete || disk_ready || return 1
  step_done delete || layout_ok || return 1
  step_done delete || nothing_mounted_under $data || return 1
  step_done delete || stop_tvheadend || return 1
  step_done fetch || moves_consistent || return 1
  return 0
}

step_fetch() {
  disk_ready || return 1
  folders_readable || return 1
  mark_started || return 1
  local kind source target bytes
  while IFS='	' read -r kind source target bytes; do
    case $kind in
      move) put_back "$source" "$target" || return 1 ;;
      aside) put_aside "$source" "$target" || return 1 ;;
    esac
  done < $plan_file
  fetch_files_all_back && targets_verified
}

step_keep() {
  [ "$level" = b ] && return 0
  disk_ready || return 1
  local destination=$kept/$plan_id
  fetch_files_all_back || return 1
  targets_verified || return 1
  mark_changed || return 1
  make_directory $destination || return 1
  if [ ! -f $destination/$kept_settings_name ] && ! settings_whole $staged_settings; then
    act "write the kept settings file" export_settings $staged_settings || {
      reason="The settings couldn't be written to the hard disk."
      return 1
    }
  fi
  move_once $staged_settings $destination/$kept_settings_name || return 1
  move_once $recordings $destination/recordings || return 1
  move_once $games $destination/games || return 1
  move_once $dvr $destination/dvr
}

step_delete() {
  disk_ready || return 1
  fetch_files_all_back || return 1
  targets_verified || return 1
  nothing_mounted_under $data || return 1
  mark_changed || return 1
  remove_tree $data || return 1
  if [ -L $legacy_data ]; then act "delete link $legacy_data" rm -f $legacy_data || return 1; fi
  if [ "$level" = b ]; then remove_tree $kept || return 1; fi
  if [ -d $originals ] && [ -z "$(ls -A $originals 2> /dev/null)" ]; then
    act "delete empty folder $originals" rmdir $originals || return 1
  fi
  return 0
}

step_trim() {
  local name
  for name in $(ls -A $home); do
    keep_on_emmc "$name" && continue
    act "delete $home/$name" rm -rf "$home/$name" || return 1
  done
  if [ -L $legacy_home ]; then act "delete link $legacy_home" rm -f $legacy_home || return 1; fi
  remove_tree $legacy_home
}

step_splash() {
  splash_needs_copy || return 0
  local header_before=$(splash_header_md5 $splash_target)
  act "copy the Fetch start-up picture from $splash_source to $splash_target" \
    copy_splash_pixels || true
  sync
  splash_copied "$header_before" && return 0
  log "splash copy did not verify; trying once more"
  act "copy the Fetch start-up picture again" copy_splash_pixels || true
  sync
  splash_copied "$header_before" && return 0
  [ "$(splash_header_md5 $splash_target)" = "$header_before" ] || {
    reason="The start-up picture area changed in a way that wasn't expected."
    return 1
  }
  log "splash not restored; the Freetvbox picture stays at start-up"
  splash_note="The start-up picture couldn't be changed back. The box still works."
  return 0
}

step_boot_settings() {
  local original=$(cat $home/memconfig.original 2> /dev/null)
  original_valid "$original" || { reason="The saved Fetch start-up setting is damaged."; return 1; }
  resume_files_present || return 1
  ensure_env MEMCONFIG "$original" || return 1
  ensure_env RUNLEVEL "$(target_runlevel)"
}

step_hook() {
  local original=$(cat $home/memconfig.original 2> /dev/null) copy
  original_valid "$original" || { reason="The saved Fetch start-up setting is damaged."; return 1; }
  for copy in $env_copies; do
    [ "$(read_env MEMCONFIG $copy)" = "$original" ] || {
      reason="A start-up setting copy still starts Freetvbox."
      return 1
    }
    [ "$(read_env RUNLEVEL $copy)" = "$(target_runlevel)" ] || {
      reason="A start-up setting copy has the wrong run level."
      return 1
    }
  done
  rm -f $requested
  sync
  [ ! -e $requested ] || { reason="The uninstall request couldn't be removed."; return 1; }
  remove_tree $legacy_home || return 1
  remove_tree $home || return 1
  sync
}

step_restart() {
  sync
  act "restart the box" restart_box
}

put_back() {
  if [ -e "$2" ]; then
    [ -e "$1" ] || return 0
    reason="A Fetch recording file name is already taken: $2."
    return 1
  fi
  [ -e "$1" ] || { reason="A Fetch recording is missing: neither $1 nor $2 exists."; return 1; }
  act "move $1 to $2" mv "$1" "$2" || { reason="A Fetch recording couldn't be moved back."; return 1; }
  [ -e "$2" ] || { reason="A Fetch recording didn't arrive in the Fetch folder."; return 1; }
}

put_aside() {
  [ -d $originals ] || make_directory $originals || return 1
  put_back "$1" "$2"
}

move_once() {
  if [ -e "$2" ]; then
    [ -e "$1" ] || return 0
    reason="$2 already exists."
    return 1
  fi
  [ -e "$1" ] || return 0
  act "move $1 to $2" mv "$1" "$2" || { reason="Recordings couldn't be moved aside."; return 1; }
}

make_directory() {
  [ -d "$1" ] && return 0
  act "make folder $1" mkdir -p "$1" || { reason="A folder couldn't be made on the hard disk."; return 1; }
}

remove_tree() {
  [ -e "$1" ] || [ -L "$1" ] || return 0
  [ -L "$1" ] && { reason="$1 is a link, not a folder."; return 1; }
  act "delete $1" rm -rf "$1" || { reason="Files couldn't be deleted from $1."; return 1; }
  [ ! -e "$1" ] || { reason="Some files in $1 couldn't be deleted."; return 1; }
}

folders_readable() {
  local folder
  for folder in $data $recordings $imported $relink_hold; do
    [ -e $folder ] || continue
    ls -A $folder > /dev/null 2>&1 || {
      reason="A Freetvbox folder can't be read: $folder."
      return 1
    }
  done
}

fetch_files_all_back() {
  local file
  folders_readable || return 1
  for file in $imported/*.ts; do
    [ -e "$file" ] || continue
    reason="A Fetch recording is still in the Freetvbox folder: $file."
    return 1
  done
  for file in $relink_hold/*; do
    [ -e "$file" ] || continue
    case $file in *.json) continue ;; esac
    reason="A Fetch recording is still in the Freetvbox folder: $file."
    return 1
  done
  return 0
}

targets_verified() {
  local kind source target bytes size
  while IFS='	' read -r kind source target bytes; do
    case $kind in move|aside) ;; *) continue ;; esac
    [ -f "$target" ] || { reason="A Fetch recording didn't arrive: $target."; return 1; }
    [ -z "$bytes" ] && continue
    size=$(size_of "$target")
    [ "$size" = "$bytes" ] || {
      reason="A Fetch recording has the wrong size after the move: $target."
      return 1
    }
  done < $plan_file
  return 0
}

moves_consistent() {
  local kind source target bytes
  while IFS='	' read -r kind source target bytes; do
    case $kind in move|aside) ;; *) continue ;; esac
    [ -e "$source" ] && [ -e "$target" ] && {
      reason="A Fetch recording file name is already taken: $target."
      return 1
    }
  done < $plan_file
  return 0
}

ensure_env() {
  local attempt=0
  while [ $attempt -lt $env_attempts ]; do
    env_everywhere "$1" "$2" && return 0
    [ $attempt -gt 0 ] && sleep $env_retry_seconds
    act "set $1 to \"$2\"" write_env "$1" "$2" || true
    sync
    attempt=$((attempt + 1))
  done
  env_everywhere "$1" "$2" && return 0
  reason="The start-up setting $1 couldn't be written."
  return 1
}

env_mid_change() {
  local original=$(cat $home/memconfig.original 2> /dev/null) copy any=0 all=1
  [ -n "$original" ] || return 1
  for copy in $env_copies; do
    if [ "$(read_env MEMCONFIG $copy)" = "$original" ]; then
      any=1
      [ "$(read_env RUNLEVEL $copy)" = "$(target_runlevel)" ] || all=0
    else
      all=0
    fi
  done
  [ $any = 1 ] && [ $all = 0 ]
}

env_everywhere() {
  local copy
  for copy in $env_copies; do
    [ "$(read_env "$1" $copy)" = "$2" ] || return 1
  done
}

write_env() {
  local output
  if [ -n "$UNINSTALL_ENV_TOOL" ]; then
    output=$($UNINSTALL_ENV_TOOL "$1" "$2" 2>&1)
  else
    output=$(cd /home/hybroad/bin && LD_LIBRARY_PATH=/lib:/usr/lib:/home/hybroad/lib \
      ./yuxing-utility.elf -env "$1" "$2" 2>&1)
  fi
  case "$output" in *"congratulation, ok"*) return 0 ;; esac
  log "env tool said: $(printf '%s' "$output" | tail -1)"
  return 1
}

read_env() {
  strings "$2" 2> /dev/null | grep "^$1=" | head -1 | cut -d= -f2-
}

target_runlevel() {
  [ "$level" = c ] && echo 4 || echo 1
}

start_settings_ok() {
  local original copy current
  original=$(cat $home/memconfig.original 2> /dev/null)
  original_valid "$original" || {
    reason="The saved Fetch start-up setting is missing or damaged. Run the Freetvbox installer's uninstall command from a computer."
    return 1
  }
  for copy in $env_copies; do
    [ -r "$copy" ] || { reason="The start-up settings can't be read."; return 1; }
    current=$(read_env MEMCONFIG $copy)
    [ "$current" = "$original" ] && continue
    [ "$(strip_our_tokens "$current")" = "$original" ] && hook_in "$current" && continue
    reason="The start-up setting doesn't match the saved Fetch setting. Run the Freetvbox installer's uninstall command from a computer."
    return 1
  done
}

original_valid() {
  [ -n "$1" ] || return 1
  case "$1" in *vmalloc=*) ;; *) return 1 ;; esac
  case "$1" in *bmem=*) ;; *) return 1 ;; esac
  case "$1" in *"'"*|*'"'*) return 1 ;; esac
  [ "$(printf '%s\n' "$1" | wc -l)" -eq 1 ] || return 1
  [ "$(strip_our_tokens "$1")" = "$1" ]
}

hook_in() {
  case " $1 " in *" LD_PRELOAD=$hook_path "*) return 0 ;; esac
  return 1
}

strip_our_tokens() {
  printf '%s\n' "$1" | awk '{
    out = ""
    for (i = 1; i <= NF; i++) {
      if ($i ~ /^(ip|runlevel|LD_PRELOAD)=/) continue
      out = out == "" ? $i : out " " $i
    }
    print out
  }'
}

storage_writable() {
  writable_folder $home || {
    reason="The box's settings storage can't be written to. Restart the box and try again."
    return 1
  }
  [ "$(free_kb $home)" -ge 64 ] || {
    reason="The box's settings storage is full. Restart the box and try again."
    return 1
  }
}

disk_mounted() {
  awk -v d="$disk" -v devices=" $disk_devices " \
    '$2 == d && index(devices, " " $1 " ") { found = 1 } END { exit !found }' $mounts
}

disk_ready() {
  disk_mounted || { reason="The hard disk wasn't found. Check it's connected, then restart the box."; return 1; }
  writable_folder $disk || {
    reason="The hard disk can't be written to. Restart the box and try again. If this happens again, the hard disk may be failing."
    return 1
  }
  [ "$(free_kb $disk)" -ge $min_free_kb ] || {
    reason="The hard disk is full. Delete some recordings, then try again."
    return 1
  }
}

layout_ok() {
  [ -L $data ] && { reason="The Freetvbox folder is a link. Run the installer's uninstall command from a computer."; return 1; }
  [ -e $legacy_data ] && [ ! -L $legacy_data ] && {
    reason="This box has the old folder layout. Run the Freetvbox installer from a computer to update it first."
    return 1
  }
  [ -L $kept ] && { reason="The kept recordings folder is a link."; return 1; }
  [ -L $pvr ] && { reason="The Fetch recordings folder is a link."; return 1; }
  return 0
}

writable_folder() {
  [ $dry_run = 1 ] && { [ -w "$1" ]; return; }
  local probe=$1/.freetvbox-uninstall-probe
  echo probe > $probe 2> /dev/null && rm -f $probe 2> /dev/null
}

nothing_mounted_under() {
  awk -v d="$1" '$2 == d || index($2, d "/") == 1 { found = 1 } END { exit found }' $mounts || {
    reason="Freetvbox files are still in use. Restart the box and try again."
    return 1
  }
}

stop_tvheadend() {
  tvheadend_running || return 0
  log "TVHeadend running; stopping it"
  act "stop TVHeadend" killall -TERM tvheadend || true
  local waited=0
  while tvheadend_running && [ $waited -lt $tvheadend_stop_seconds ]; do
    sleep 1
    waited=$((waited + 1))
  done
  tvheadend_running || return 0
  reason="The recorder didn't stop. Restart the box and try again."
  return 1
}

tvheadend_running() {
  pidof tvheadend > /dev/null 2>&1
}

recording_soon() {
  local upcoming
  upcoming=$(upcoming_recordings)
  case "$upcoming" in
    *'"entries"'*) ;;
    *)
      tvheadend_running || return 1
      reason="The recorder didn't answer, so recordings can't be checked. Try again in a minute."
      return 0 ;;
  esac
  printf '%s' "$upcoming" | grep -q '"sched_status":"recording' && {
    reason="A recording is in progress. Try again when it finishes."
    return 0
  }
  local now=$(date +%s) start
  for start in $(printf '%s' "$upcoming" | grep -o '"start_real":[0-9]*' | cut -d: -f2); do
    [ "$start" -lt $((now + soon_seconds)) ] && {
      reason="A recording starts within 30 minutes. Try again after it finishes."
      return 0
    }
  done
  return 1
}

upcoming_recordings() {
  if [ -n "$UNINSTALL_UPCOMING_FILE" ]; then cat "$UNINSTALL_UPCOMING_FILE"; return; fi
  wget -q -O - 'http://127.0.0.1:9981/api/dvr/entry/grid_upcoming?limit=200' 2> /dev/null
}

clock_is_set() {
  [ "$(date +%s)" -ge $clock_floor ]
}

boot_files_handle_uninstall() {
  [ -f $home/hook.so ] || return 1
  sh -n $home/uninstall.sh 2> /dev/null || return 1
  local name
  for name in boot.sh boot.sh.good; do
    sh -n $home/$name 2> /dev/null || return 1
    grep -q "$boot_marker_token" $home/$name || return 1
  done
}

resume_files_present() {
  boot_files_handle_uninstall && [ -s $requested ] && [ -s $plan_file ] && return 0
  reason="Files needed to finish the uninstall are missing."
  return 1
}

splash_needs_copy() {
  splash_note=
  [ -b $splash_source ] || [ -f $splash_source ] || {
    log "no $splash_source; start-up picture left as it is"
    return 1
  }
  [ -b $splash_target ] || [ -f $splash_target ] || return 1
  splash_header_valid $splash_source || { log "$splash_source header not valid; picture left"; return 1; }
  splash_header_valid $splash_target || { log "$splash_target header not valid; picture left"; return 1; }
  [ "$(splash_pixels_md5 $splash_target)" != "$(splash_pixels_md5 $splash_source)" ]
}

splash_copied() {
  [ "$(splash_pixels_md5 $splash_target)" = "$(splash_pixels_md5 $splash_source)" ] &&
    [ "$(splash_header_md5 $splash_target)" = "$1" ]
}

copy_splash_pixels() {
  dd if=$splash_source of=$splash_target bs=512 skip=$splash_first_block seek=$splash_first_block \
    count=$splash_blocks 2> /dev/null
}

splash_pixels_md5() {
  dd if=$1 bs=512 skip=$splash_first_block count=$splash_blocks 2> /dev/null | md5sum | cut -d' ' -f1
}

splash_header_md5() {
  dd if=$1 bs=512 count=$splash_first_block 2> /dev/null | md5sum | cut -d' ' -f1
}

splash_header_valid() {
  dd if=$1 bs=128 count=1 2> /dev/null | od -v -b | awk \
    -v width=720 -v height=576 -v format=2 -v block=$splash_first_block -v bytes=$splash_bytes '
    function octal(text,  value, i) {
      value = 0
      for (i = 1; i <= length(text); i++) value = value * 8 + substr(text, i, 1)
      return value
    }
    { for (i = 2; i <= NF; i++) b[n++] = octal($i) }
    function u16(at) { return b[at] + 256 * b[at + 1] }
    function u32(at) { return u16(at) + 65536 * u16(at + 2) }
    END {
      if (n < 128) exit 1
      sum = 0
      for (i = 4; i < 128; i++) sum += b[i]
      ok = u32(0) == sum && u16(66) == width && u16(68) == height && u16(70) == format &&
        u32(56) == block && u32(88) == bytes
      exit !ok
    }'
}

restart_box() {
  if [ -n "$UNINSTALL_REBOOT" ]; then $UNINSTALL_REBOOT; return; fi
  setsid sh -c 'sleep 90; sync; reboot -f' < /dev/null > /dev/null 2>&1 &
  reboot
}

act() {
  local description=$1
  shift
  if [ $dry_run = 1 ]; then
    echo "  would $description"
    return 0
  fi
  action_count=$((action_count + 1))
  if [ -n "$UNINSTALL_STOP_AT" ] && [ "$action_count" -ge "$UNINSTALL_STOP_AT" ]; then
    log "test stop before action $action_count: $description"
    exit 137
  fi
  log "$description"
  "$@"
}

failed_step() {
  local step=$1 count
  count=$(($(number_in $failures_file) + 1))
  echo $count > $failures_file 2> /dev/null
  sync
  [ "$(number_in $failures_file)" = $count ] || count=$failure_limit
  log "step $step failed ($count of $failure_limit): $reason"
  echo "UNINSTALL_FAILED step=$step count=$count reason=$reason"
  if env_step "$step" && env_mid_change; then
    show_screen stopped "Uninstall stopped" \
      "$reason $stopped_advice"
    return 2
  fi
  if [ $count -lt $failure_limit ]; then
    show_screen retrying "Uninstall paused" \
      "$reason The box restarts and tries again in a minute. Don't unplug the box."
    [ -n "$UNINSTALL_NO_RETRY" ] && return 1
    sleep $retry_wait_seconds
    sync
    restart_box
    return 1
  fi
  case $step in
    check|fetch)
      if freetvbox_intact; then
        cancel_request "$reason"
        show_screen cancelled "Uninstall didn't finish" \
          "$reason Freetvbox stays installed and starts after a restart."
        [ -n "$UNINSTALL_NO_RETRY" ] && return 3
        sleep $retry_wait_seconds
        restart_box
        return 3
      fi ;;
    keep|delete|trim|splash)
      step_done fetch && targets_verified && return 5 ;;
  esac
  show_screen stopped "Uninstall stopped" \
    "$reason $stopped_advice"
  return 2
}

env_step() {
  case $1 in boot-settings|hook|restart) return 0 ;; esac
  return 1
}

mark_started() {
  [ -f $started_file ] && return 0
  : > $started_file 2> /dev/null && sync && [ -f $started_file ] || {
    reason="The box's settings storage can't be written to."
    return 1
  }
}

mark_changed() {
  [ -f $changed_file ] && return 0
  : > $changed_file 2> /dev/null && sync && [ -f $changed_file ] || {
    reason="The box's settings storage can't be written to."
    return 1
  }
}

cancel_request() {
  log "cancelled before any change: $1"
  rm -f $staged_settings
  echo "$1" > $ram_cancelled 2> /dev/null
  echo "$1" > $state/cancelled.new 2> /dev/null && mv $state/cancelled.new $cancelled_file 2> /dev/null &&
    rm -f $requested $plan_file $done_file $failures_file $started_file $changed_file
  sync
}

load_request() {
  [ -s $requested ] || { reason="No uninstall was asked for."; return 1; }
  [ -s $plan_file ] || { reason="The uninstall plan is missing."; return 1; }
  level=$(head -1 $requested | cut -d' ' -f1)
  valid_level "$level" || { reason="The uninstall request is damaged."; return 1; }
  [ "$(plan_value level)" = "$level" ] || { reason="The uninstall plan is damaged."; return 1; }
  plan_id=$(plan_value id)
  case "$plan_id" in ''|*[!0-9]*) reason="The uninstall plan is damaged."; return 1 ;; esac
  plan_paths_allowed < $plan_file
}

plan_value() {
  awk -F '\t' -v key="$1" '$1 == key { print $2; exit }' $plan_file
}

plan_paths_allowed() {
  local kind source target bytes
  while IFS='	' read -r kind source target bytes; do
    case $kind in
      level|id) ;;
      move) moved_back_allowed "$source" "$target" || return 1 ;;
      aside) set_aside_allowed "$source" "$target" || return 1 ;;
      *) reason="The uninstall plan has an unknown line."; return 1 ;;
    esac
  done
  return 0
}

moved_back_allowed() {
  local name=$(record_name_of "$2")
  [ -n "$name" ] || { reason="The plan names a file outside the Fetch folder."; return 1; }
  case "$2" in
    "$pvr/$name.mpg") only_child_of $imported "$1" && ends_with "$1" .ts && return 0 ;;
    "$pvr/$name.mda") [ "$1" = "$originals/$name.mda" ] && return 0 ;;
    "$pvr/$name.nav") [ "$1" = "$originals/$name.nav" ] && return 0 ;;
  esac
  reason="The plan moves a file that isn't a Fetch recording."
  return 1
}

set_aside_allowed() {
  only_child_of $originals "$2" || { reason="The plan sets a file aside outside the Fetch folder."; return 1; }
  only_child_of $imported "$1" && return 0
  only_child_of $relink_hold "$1" && return 0
  reason="The plan sets aside a file that isn't a Fetch recording."
  return 1
}

only_child_of() {
  case "$2" in "$1"/*) ;; *) return 1 ;; esac
  local rest=${2#"$1"/}
  case "$rest" in ''|.|..|*/*) return 1 ;; esac
  return 0
}

ends_with() {
  case "$1" in *"$2") return 0 ;; esac
  return 1
}

record_name_of() {
  local base=${1##*/}
  local name=${base%.*}
  case "$name" in record[0-9]*) ;; *) return 0 ;; esac
  case "${name#record}" in *[!0-9]*) return 0 ;; esac
  [ "$(dirname "$1")" = $pvr ] && echo "$name"
}

build_plan() {
  local level=$1 entries claimed= matched= record file host
  printf 'level\t%s\n' "$level"
  printf 'id\t%s\n' "$(date -u +%Y%m%d%H%M%S)"
  entries=$(fetch_import_entries) || return 1
  while IFS='	' read -r record file; do
    [ -n "$record" ] || continue
    host=$data/alpine$file
    [ -f "$host" ] || continue
    case " $claimed " in *" $record "*) continue ;; esac
    printf '%s\n' "$matched" | grep -Fxq -- "$host" && continue
    if [ -e $pvr/$record.mpg ]; then continue; fi
    claimed="$claimed $record"
    matched="$matched
$host"
    printf 'move\t%s\t%s\t%s\n' "$host" "$pvr/$record.mpg" "$(size_of "$host")"
    [ -f $originals/$record.mda ] && [ ! -e $pvr/$record.mda ] &&
      printf 'move\t%s\t%s\t%s\n' "$originals/$record.mda" "$pvr/$record.mda" \
        "$(size_of $originals/$record.mda)"
    [ -f $originals/$record.nav ] && [ ! -e $pvr/$record.nav ] &&
      printf 'move\t%s\t%s\t%s\n' "$originals/$record.nav" "$pvr/$record.nav" \
        "$(size_of $originals/$record.nav)"
  done << EOF
$entries
EOF
  for file in $imported/*.ts; do
    [ -f "$file" ] || continue
    printf '%s\n' "$matched" | grep -Fxq -- "$file" && continue
    aside_line "$file" "$originals/imported-${file##*/}" || return 1
  done
  for file in $relink_hold/*; do
    [ -f "$file" ] || continue
    case $file in *.json) continue ;; esac
    aside_line "$file" "$originals/relink-${file##*/}.ts" || return 1
  done
}

aside_line() {
  case "$1$2" in *'	'*) reason="A recording file name can't be read."; return 1 ;; esac
  [ -e "$2" ] && { reason="A file name in the Fetch folder is already taken: $2."; return 1; }
  printf 'aside\t%s\t%s\t%s\n' "$1" "$2" "$(size_of "$1")"
}

fetch_import_entries() {
  local log
  for log in $dvr/log/*; do
    [ -f "$log" ] || continue
    awk '
      /"comment": *"fetch-import [0-9]+ record[0-9]+"/ {
        match($0, /record[0-9]+/)
        record = substr($0, RSTART, RLENGTH)
      }
      /"filename": *"/ {
        files++
        line = $0
        sub(/^[^"]*"filename": *"/, "", line)
        sub(/",?[ \t]*$/, "", line)
        file = line
      }
      END {
        if (record == "" || files != 1) exit
        gsub(/\\\//, "/", file)
        if (file ~ /\\/ || file ~ /\t/) exit
        if (index(file, "/recordings/Imported/") != 1) exit
        rest = substr(file, length("/recordings/Imported/") + 1)
        if (rest == "" || rest ~ /\// || rest == "." || rest == "..") exit
        print record "\t" file
      }' "$log"
  done
}

size_of() {
  ls -ln "$1" 2> /dev/null | awk '{ print $5 }'
}

free_kb() {
  df -P -k "$1" 2> /dev/null | awk 'NR > 1 { value = $4 } END { print value + 0 }'
}

summary() {
  local plan
  request_blocker || { echo "blocked=$reason"; return 0; }
  plan=$(build_plan "$1") || { echo "blocked=$(plan_refusal)"; return 0; }
  printf '%s\n' "$plan" | summary_of_plan
  kept_summary "$1"
}

summary_of_plan() {
  awk -F '\t' '
    $1 == "move" && $3 ~ /\.mpg$/ { back++; back_bytes += $4 }
    $1 == "aside" { aside++; aside_bytes += $4 }
    END {
      printf "fetch_recordings=%d\nfetch_bytes=%.0f\nset_aside=%d\nset_aside_bytes=%.0f\n",
        back, back_bytes, aside, aside_bytes
    }'
  freetvbox_recordings
}

kept_summary() {
  [ "$1" = b ] || { echo "kept_recordings=0"; return 0; }
  local count=0
  [ -d $kept ] && count=$(find $kept -type f -name '*.ts' 2> /dev/null | wc -l)
  echo "kept_recordings=$((count + 0))"
}

freetvbox_recordings() {
  local count=0 bytes=0 file size
  if [ -d $recordings ]; then
    for file in $(find $recordings -type f -name '*.ts' 2> /dev/null | grep -v "^$imported/" |
      sed 's/ /\\040/g'); do
      file=$(printf '%s' "$file" | sed 's/\\040/ /g')
      size=$(size_of "$file")
      count=$((count + 1))
      bytes=$(awk -v a="$bytes" -v b="${size:-0}" 'BEGIN { printf "%.0f", a + b }')
    done
  fi
  echo "freetvbox_recordings=$count"
  echo "freetvbox_bytes=$bytes"
}

plan_report() {
  level=$1
  local plan
  valid_level "$level" || { echo "Unknown level \"$level\". Use a, b or c." >&2; return 2; }
  echo "Freetvbox uninstall dry run: nothing on the box is changed."
  echo "Level: $level ($(level_meaning $level))"
  echo "Box: $(hostname 2> /dev/null), Freetvbox $(cat $home/update/installed 2> /dev/null)"
  echo "Time: $(date)"
  echo
  report_checks
  echo
  plan=$(build_plan "$level") || { echo "The plan can't be made: $reason"; return 5; }
  report_fetch "$plan"
  report_keep "$level"
  report_delete "$level"
  report_trim
  report_splash
  report_boot_settings "$level"
  echo "Step 8: remove the start-up hook"
  echo "  would delete $home (the last Freetvbox files on the box's settings storage)"
  [ -e $legacy_home ] && echo "  would delete $legacy_home"
  echo "Step 9: restart"
  echo "  would restart the box (reboot, never poweroff)$([ "$level" = c ] && echo ' into Service Mode' || echo ' into the Fetch software')"
  echo
  report_left_alone
  echo
  echo "Summary:"
  { printf '%s\n' "$plan" | summary_of_plan; kept_summary "$level"; } | sed 's/^/  /'
}

level_meaning() {
  case $1 in
    a) echo "keep Freetvbox recordings aside in $kept; start the Fetch software" ;;
    b) echo "delete everything Freetvbox made; start the Fetch software" ;;
    c) echo "keep Freetvbox recordings aside in $kept; restart into Service Mode" ;;
  esac
}

report_checks() {
  echo "Checks the uninstall makes (as the box is now):"
  report_check "box settings storage writable" storage_writable
  report_check "start-up setting matches the saved Fetch setting" start_settings_ok
  report_check "hard disk mounted, writable, not full" disk_ready
  report_check "folder layout" layout_ok
  report_check "boot files run the uninstall at start-up" boot_files_report
  report_check "no recording now or within 30 minutes" no_recording_soon
  report_check "no update being checked" no_update_trial
  report_check "install finished (no pending start-up setting)" no_pending_install
  if nothing_mounted_under $data; then echo "  ok    nothing mounted inside $data"
  else
    echo "  note  folders are mounted inside $data now. That is expected while Freetvbox runs;"
    echo "        the uninstall runs at the next start, before anything is mounted, and checks again."
  fi
  tvheadend_running && echo "  note  TVHeadend runs now; the uninstall runs at the next start, before TVHeadend starts."
  return 0
}

report_check() {
  local label=$1
  shift
  reason=
  if "$@"; then echo "  ok    $label"; else echo "  FAIL  $label: $reason"; fi
}

no_recording_soon() { ! recording_soon; }
boot_files_report() {
  boot_files_handle_uninstall && return 0
  reason="boot.sh, boot.sh.good or uninstall.sh on the box lacks the uninstall branch; the TV shows \"Uninstall from a computer\", and the installer copies them before it asks"
  return 1
}
no_update_trial() { [ ! -f $home/update/trial ] || { reason="update trial running"; return 1; }; }
no_pending_install() { [ ! -f $home/pending ] || { reason="pending file present"; return 1; }; }

report_fetch() {
  echo "Step 1: check (as above, again at the next start)"
  echo "Step 2: put the Fetch recordings back into $pvr"
  printf '%s\n' "$1" | awk -F '\t' '
    $1 == "move" { printf "  would move %s\n        to %s (%s bytes)\n", $2, $3, $4; moves++ }
    $1 == "aside" { printf "  would set aside %s\n        to %s (%s bytes; no Fetch link)\n", $2, $3, $4; aside++ }
    END { if (!moves && !aside) print "  nothing to move" }'
  report_unmoved "$1"
}

report_unmoved() {
  local record file host seen=
  echo "  Fetch-import entries not moved (file missing, name taken, or a second entry):"
  local any=0
  while IFS='	' read -r record file; do
    [ -n "$record" ] || continue
    host=$data/alpine$file
    case " $seen " in
      *" $record "*) any=1; echo "    $record: a second DVR entry for $host; moved once"; continue ;;
    esac
    seen="$seen $record"
    printf '%s\n' "$1" | grep -Fq "	$host	" && continue
    any=1
    if [ ! -f "$host" ]; then echo "    $record: no file $host"
    elif [ -e $pvr/$record.mpg ]; then echo "    $record: $pvr/$record.mpg already exists; $host handled as above"
    else echo "    $record: $host is claimed by another entry"
    fi
  done << EOF
$(fetch_import_entries)
EOF
  [ $any = 1 ] || echo "    none"
  local orphan
  for orphan in $originals/*; do
    [ -f "$orphan" ] || continue
    local name=${orphan##*/}
    printf '%s\n' "$1" | grep -Fq "$originals/$name	" && continue
    echo "  stays in $originals: $name (no recording file to go with it)"
  done
}

report_keep() {
  echo "Step 3: keep Freetvbox recordings aside"
  if [ "$1" = b ]; then echo "  nothing (level b deletes them)"; return 0; fi
  echo "  would move $recordings to $kept/<plan id>/recordings"
  echo "  would move $dvr to $kept/<plan id>/dvr"
}

report_delete() {
  echo "Step 4: delete Freetvbox files on the hard disk"
  report_tree $data
  [ -L $legacy_data ] && echo "  would delete link $legacy_data"
  [ "$1" = b ] && [ -e $kept ] && report_tree $kept
  [ -d $originals ] && echo "  would delete $originals if it is empty after step 2"
  printf '%s\n' "$(freetvbox_recordings)" | sed 's/^/  includes /'
  return 0
}

report_tree() {
  local files=$(find "$1" 2> /dev/null | wc -l)
  local kb=$(du -sk "$1" 2> /dev/null | cut -f1)
  echo "  would delete $1 ($files entries, ${kb:-0} KB)"
}

report_trim() {
  echo "Step 5: delete Freetvbox files on the box's settings storage, except the start-up files"
  local name
  for name in $(ls -A $home 2> /dev/null); do
    keep_on_emmc "$name" && continue
    echo "  would delete $home/$name"
  done
  [ -e $legacy_home ] && echo "  would delete $legacy_home"
  echo "  keeps until step 8: $(echo $eMMC_keep)"
}

report_splash() {
  echo "Step 6: start-up picture"
  if [ ! -b $splash_source ] && [ ! -f $splash_source ]; then
    echo "  $splash_source missing: picture left as it is (not an error)"
    return 0
  fi
  local source_ok=no target_ok=no
  splash_header_valid $splash_source && source_ok=yes
  splash_header_valid $splash_target && target_ok=yes
  local source_md5=$(splash_pixels_md5 $splash_source) target_md5=$(splash_pixels_md5 $splash_target)
  echo "  $splash_source header valid: $source_ok; pixels md5 $source_md5"
  echo "  $splash_target header valid: $target_ok; pixels md5 $target_md5; header md5 $(splash_header_md5 $splash_target)"
  if [ "$source_md5" = "$target_md5" ]; then
    echo "  pixels already match: no write"
  elif [ $source_ok = yes ] && [ $target_ok = yes ]; then
    echo "  would write $splash_target blocks $splash_first_block to $((splash_first_block + splash_blocks - 1))" \
      "($splash_bytes bytes, 512-byte blocks) from the same blocks of $splash_source; header blocks 0 to $((splash_first_block - 1)) never written"
  else
    echo "  header not valid: picture left as it is (not an error)"
  fi
}

report_boot_settings() {
  local copy original=$(cat $home/memconfig.original 2> /dev/null)
  echo "Step 7: start-up settings (MEMCONFIG first, then RUNLEVEL; each read back from both copies)"
  for copy in $env_copies; do
    echo "  $copy MEMCONFIG now: \"$(read_env MEMCONFIG $copy)\""
    echo "  $copy RUNLEVEL now:  \"$(read_env RUNLEVEL $copy)\""
  done
  echo "  would set MEMCONFIG to \"$original\""
  echo "  would set RUNLEVEL to \"$(target_runlevel)\""
}

report_left_alone() {
  echo "Left alone: everything else in $disk, including:"
  local entry
  for entry in $(ls -A $disk 2> /dev/null); do
    case $entry in freetvbox|mighty|freetvbox-kept) continue ;; esac
    echo "  $disk/$entry"
  done
  echo "  $pvr: $(ls $pvr 2> /dev/null | grep -c '\.mpg$') .mpg files now; none deleted"
}

show_progress() {
  local number=0 name
  for name in $steps; do
    number=$((number + 1))
    [ $name = $1 ] && break
  done
  show_screen running "Uninstalling Freetvbox" \
    "Stage $number of 9: $(stage_name $1). Don't unplug the box. $(after_text)${splash_note:+ $splash_note}"
}

after_text() {
  [ "$level" = c ] && echo "The box restarts in Service Mode when this is done." ||
    echo "The Fetch software starts when this is done."
}

stage_name() {
  case $1 in
    check) echo "checking the box" ;;
    fetch) echo "putting Fetch recordings back" ;;
    keep) echo "keeping recordings aside" ;;
    delete) echo "deleting Freetvbox files" ;;
    trim) echo "deleting Freetvbox settings" ;;
    splash) echo "putting the Fetch start-up picture back" ;;
    boot-settings) echo "setting the box to start the Fetch software" ;;
    hook) echo "removing the last Freetvbox files" ;;
    restart) echo "restarting" ;;
  esac
}

show_screen() {
  [ $dry_run = 0 ] && [ -d $state ] || return 0
  printf '%s\n%s\n%s\n' "$1" "$2" "$3" > $screen_file.new 2> /dev/null &&
    mv $screen_file.new $screen_file 2> /dev/null
}

keep_on_emmc() {
  local name
  for name in $eMMC_keep; do [ "$1" = "$name" ] && return 0; done
  return 1
}

step_done() {
  grep -Fqx "$1" $done_file 2> /dev/null
}

started() {
  [ -f $started_file ] || [ -f $changed_file ]
}

mark_done() {
  [ -d $state ] || return 0
  echo "$1" >> $done_file
  sync
}

valid_level() {
  case "$1" in a|b|c) return 0 ;; esac
  return 1
}

number_in() {
  local value=$(cat $1 2> /dev/null)
  case "$value" in ''|*[!0-9]*) echo 0 ;; *) echo $value ;; esac
}

log() {
  [ $dry_run = 0 ] && [ -d $state ] || return 0
  echo "$(date '+%F %T') UNINSTALL $*" >> $log_file 2> /dev/null
}

export_settings() {
  if [ "$1" = - ]; then settings_text; return; fi
  local sent=$(settings_text 2> /dev/null | tee "$1.new" 2> /dev/null | md5sum)
  if settings_whole "$1.new" && [ "$sent" = "$(md5sum < "$1.new")" ]; then
    sync && mv "$1.new" "$1" && sync && return 0
  fi
  rm -f "$1.new"
  return 1
}

settings_whole() {
  [ "$(tail -n 1 "$1" 2> /dev/null)" = end ]
}

settings_text() {
  local name file network
  echo "$kept_settings_format $kept_settings_version"
  echo "kept $(date '+%Y-%m-%dT%H:%M:%S%z')"
  echo "freetvbox $(head -1 $home/update/installed 2> /dev/null)"
  network=$(sed -n 's/^ssid=//p' $data/wifi.conf 2> /dev/null | head -1 | tr -d '\r\t')
  [ -z "$network" ] || echo "wifi-network $network"
  for name in $dropped_on_keep; do echo "dropped $name"; done
  for name in $kept_markers; do marker_wanted $name && echo "marker $name"; done
  for name in $kept_text_files; do embed_settings_file "$name"; done
  embed_channels
  embed_file channel-list.txt $data/channel-list.txt
  embed_dvr $dvr
  echo end
}

marker_wanted() {
  [ -e $data/$1 ] && return 0
  [ -f $waiting/ready ] && [ -f $waiting/markers ] || return 1
  case " $(echo $(cat $waiting/markers)) " in *" $1 "*) return 0 ;; esac
  return 1
}

embed_settings_file() {
  if changed_while_waiting "$1"; then
    echo "file $1"
    joined_lines "$1" | awk '{ print "|" $0 }'
  elif [ -f $waiting/ready ] && [ -f "$waiting/$1" ]; then embed_file "$1" "$waiting/$1"
  else embed_file "$1" "$data/$1"
  fi
}

changed_while_waiting() {
  case $1 in favourites.txt|reminders.txt|progress.txt|pinned.txt|recorded-episodes.txt|settings.conf) ;; *) return 1 ;; esac
  [ -f $waiting/ready ] && [ -f $waiting/$1 ] && [ -f $data/$1 ] && [ $data/$1 -nt $waiting/$1 ]
}

joined_lines() {
  local newer=$data/$1 restored=$waiting/$1
  case $1 in
    progress.txt) awk -F '\t' '!seen[$1]++' $newer $restored ;;
    pinned.txt) awk '!seen[$0]++' $restored $newer ;;
    recorded-episodes.txt) awk '!seen[substr($0, index($0, " ") + 1)]++' $newer $restored | sort -n ;;
    settings.conf) joined_settings $newer $restored ;;
    *) awk -F '\t' '!seen[$1 FS $5]++' $newer $restored ;;
  esac
}

joined_settings() {
  [ -f $waiting/settings.before ] || { cat $2; return; }
  awk -F '=' 'part == 1 { before[$1] = $0; next }
    part == 2 { if (($1 in before) && before[$1] != $0) changed[$1] = $0; next }
    { line = $0; if ($1 in changed) line = changed[$1]; print line }' \
    part=1 $waiting/settings.before part=2 $1 part=3 $2
}

setting_command() {
  case "$1" in ''|*/*) echo "REFUSED \"$1\" isn't a settings file." >&2; return 4 ;; esac
  if changed_while_waiting "$1"; then joined_lines "$1"
  elif [ -f $waiting/ready ] && [ -f "$waiting/$1" ]; then cat "$waiting/$1"
  elif [ -f "$data/$1" ]; then cat "$data/$1"
  fi
}

unread_files_told() {
  local files
  files=$(sed -n 's/^unread //p' $staged_settings | grep -v '^recording/' | sort)
  if [ -z "$files" ] || [ "$files" = "$(cat $unread_note 2> /dev/null)" ]; then
    rm -f $unread_note
    return 0
  fi
  printf '%s\n' "$files" > $unread_note && sync
  reason="The box couldn't read $(printf '%s\n' "$files" | unread_words). Nothing was deleted. Restart the box, then uninstall again. If it still can't be read, the uninstall goes on without it."
  return 1
}

unread_words() {
  sed -e 's/^autorec\/.*/a series recording/' -e 's/^settings.conf$/the settings/' \
    -e 's/^favourites.txt$/the favourite channels/' -e 's/^hidden-channels.txt$/the hidden channels/' \
    -e 's/^reminders.txt$/the reminders/' -e 's/^streams.json$/the streams/' \
    -e 's/^remote-.*/the remote buttons/' | awk '!seen[$0]++ { text = text comma $0; comma = ", " } END { print text }'
}

embed_channels() {
  channel_grid | awk '{
    count = split($0, entry, /\{"uuid": ?"/)
    for (at = 2; at <= count; at++) {
      name = ""
      number = 0
      if (match(entry[at], /"name": ?"([^"\\]|\\.)*"/)) {
        name = substr(entry[at], RSTART, RLENGTH)
        sub(/^"name": ?"/, "", name)
        sub(/"$/, "", name)
      }
      if (match(entry[at], /"number": ?[0-9]+/)) {
        number = substr(entry[at], RSTART, RLENGTH)
        sub(/.*[: ]/, "", number)
      }
      uuid = entry[at]
      sub(/".*/, "", uuid)
      print "file channel/" uuid
      print "|{\"name\": \"" name "\", \"number\": " number + 0 "}"
    }
  }'
}

channel_grid() {
  if [ -n "$UNINSTALL_CHANNELS_FILE" ]; then cat "$UNINSTALL_CHANNELS_FILE" 2> /dev/null; return; fi
  wget -q -O - 'http://127.0.0.1:9981/api/channel/grid?limit=2000' 2> /dev/null
}

embed_dvr() {
  local file
  for file in $1/autorec/*; do embed_file "autorec/${file##*/}" "$file"; done
  for file in $1/log/*; do embed_file "recording/${file##*/}" "$file"; done
}

embed_file() {
  [ -f "$2" ] || return 0
  if ! cat "$2" > /dev/null 2>&1; then
    echo "unread $1"
    log "couldn't read $2, so it isn't kept"
    return 0
  fi
  echo "file $1"
  awk '{ print "|" $0 }' "$2"
}

kept_command() {
  [ -d $kept ] && [ ! -L $kept ] || return 0
  rmdir $kept 2> /dev/null && return 0
  local set id
  for set in $kept/*; do
    id=${set##*/}
    kept_set_ok "$id" || continue
    echo "set $id recordings=$(kept_recording_count $set) kb=$(du -sk $set 2> /dev/null | cut -f1)" \
      "settings=$(kept_settings_version_of $set) partway=$(part_way $set) shared=$(shared_recordings $set)"
  done
  return 0
}

part_way() {
  [ -f $1/moves ] && ! entries_made $1 && echo 1 || echo 0
}

kept_recording_count() {
  if [ -f $1/moves ] && { ! entries_made $1 || recordings_wait $1; }; then
    grep -c '\.ts	' $1/moves
    return 0
  fi
  find $1/recordings -type f -name '*.ts' 2> /dev/null | wc -l | tr -d ' '
}

shared_recordings() {
  [ -f $1/moves ] || { echo 0; return; }
  local relative bytes target
  while IFS='	' read -r relative bytes target; do
    [ -e "$1/$relative" ] || ! in_another_set $1 "$target" "$bytes" || echo "$target"
  done < $1/moves | wc -l | tr -d ' '
}

in_another_set() {
  case "$2" in *.ts) ;; *) return 1 ;; esac
  local other
  for other in $kept/*; do
    [ "$other" != "$1" ] && [ "$(size_of "$other/$2")" = "$3" ] && return 0
  done
  return 1
}

recordings_wait() {
  [ -f $1/$kept_settings_name ] || return 0
  [ "$(tail -n 1 $1/$kept_settings_name 2> /dev/null)" = end ] || return 1
  grep -q '^left recordings$' $1/$kept_settings_name && return 0
  ! grep -q -e '^left ' -e '^rest 1' $1/$kept_settings_name
}

kept_settings_version_of() {
  local first=$(head -1 $1/$kept_settings_name 2> /dev/null)
  case "$first" in
    "$kept_settings_format "*) echo "${first#"$kept_settings_format "}" ;;
    *) echo 0 ;;
  esac
}

kept_read_command() {
  kept_set_ok "$1" || { echo "REFUSED $reason"; return 4; }
  local set=$kept/$1
  if [ "$2" != dvr ] && [ -f $set/$kept_settings_name ]; then
    cat $set/$kept_settings_name
    return 0
  fi
  echo "$kept_settings_format 0"
  embed_dvr $set/dvr
  echo end
}

bring_back_command() {
  kept_set_ok "$1" || { echo "REFUSED $reason"; return 4; }
  disk_ready || { echo "REFUSED $reason"; return 5; }
  [ -d $recordings ] && [ ! -L $data ] && [ ! -L $recordings ] || {
    echo "REFUSED Freetvbox isn't installed on this box."
    return 5
  }
  local set=$kept/$1 relative bytes target
  if [ ! -f $set/moves ]; then
    act "list the kept files in $set" write_moves $set "$1" || {
      echo "REFUSED The list of kept files couldn't be written."
      return 1
    }
  fi
  targets_free $set "$1" || { echo "REFUSED $reason"; return 1; }
  while IFS='	' read -r relative bytes target; do
    bring_back_file "$set/$relative" "$(target_of "$target")" "$set" || { echo "REFUSED $reason"; return 1; }
  done < $set/moves
  moves_verified $set || { echo "REFUSED $reason"; return 1; }
  files_came_back $set || act "note that every file of $set came back" touch $set/files.back || {
    echo "REFUSED The list of kept files couldn't be written."
    return 1
  }
  sync
  while IFS='	' read -r relative bytes target; do
    [ "$(size_of "$(target_of "$target")")" != "$bytes" ] || printf 'present\t%s\t%s\n' "$relative" "$target"
  done < $set/moves
}

bring_back_games_command() {
  kept_set_ok "$1" || { echo "REFUSED $reason"; return 4; }
  disk_ready || { echo "REFUSED $reason"; return 5; }
  [ -d $data ] && [ ! -L $data ] && [ ! -L $games ] || {
    echo "REFUSED Freetvbox isn't installed on this box."
    return 5
  }
  local set=$kept/$1 relative target
  (cd $set && find games -type f 2> /dev/null) > $set/games.files
  while IFS= read -r relative; do
    target=$(target_of "$relative") || { echo "REFUSED A kept game file has a name that can't be used."; return 1; }
    bring_back_game "$set/$relative" "$target" || { echo "REFUSED $reason"; return 1; }
  done < $set/games.files
  rm -f $set/games.files
  sync
  echo GAMES_BACK
}

write_moves() {
  local relative group
  (cd $1 && find recordings -type f 2> /dev/null) | while IFS= read -r relative; do
    target_of "$relative" > /dev/null || continue
    printf '%s\t%s\n' "$relative" "$(size_of "$1/$relative")"
  done > $1/moves.files
  : > $1/moves.new
  cut -f1 $1/moves.files | while IFS= read -r relative; do group_of "$relative"; done | awk '!seen[$0]++' |
    while IFS= read -r group; do
      plan_group $1 "$2" "$group" 0 $1/moves.new >> $1/moves.new || return 1
    done
  rm -f $1/moves.files
  [ -s $1/moves.new ] || [ -z "$(find $1/recordings -type f 2> /dev/null | head -1)" ] ||
    return 1
  sync && mv $1/moves.new $1/moves && sync
}

group_of() {
  local base=${1##*/}
  case "$base" in ?*.*) echo "${1%/*}/${base%.*}" ;; *) echo "$1" ;; esac
}

members_of() {
  group="$2" awk -F '\t' '{
    group = ENVIRON["group"]
    base = $1; sub(/.*\//, "", base)
    key = base ~ /^.+\./ ? $1 : $1 "."
    sub(/\.[^.\/]*$/, "", key)
    if (key == group) print
  }' $1
}

plan_group() {
  local number=$4 relative bytes
  while ! group_free $1/moves.files "$2" "$3" $number "$5"; do number=$((number + 1)); done
  members_of $1/moves.files "$3" | while IFS='	' read -r relative bytes; do
    printf '%s\t%s\t%s\n' "$relative" "$bytes" "$(name_for "$relative" "$2" $number)"
  done
}

group_free() {
  local relative bytes candidate
  members_of $1 "$3" | {
    while IFS='	' read -r relative bytes; do
      candidate=$(name_for "$relative" "$2" $4)
      [ -e "$(target_of "$candidate")" ] && exit 1
      cut -f3 "$5" 2> /dev/null | grep -Fxq -- "$candidate" && exit 1
    done
    exit 0
  }
}

name_for() {
  [ "$3" = 0 ] && { echo "$1"; return; }
  kept_name "$1" "$2" $3
}

kept_name() {
  local folder=${1%/*} base=${1##*/} stem extension= suffix="kept $2"
  [ $3 -gt 1 ] && suffix="$suffix $3"
  stem=$base
  case "$base" in ?*.*) stem=${base%.*}; extension=.${base##*.} ;; esac
  echo "$folder/$stem ($suffix)$extension"
}

targets_free() {
  local relative bytes target group clashing=
  while IFS='	' read -r relative bytes target; do
    target_of "$target" > /dev/null || { reason="The list of kept files is damaged."; return 1; }
    if [ -e "$1/$relative" ] && [ -e "$(target_of "$target")" ]; then
      clashing="$clashing$(group_of "$relative")
"
    elif [ ! -e "$1/$relative" ] && [ ! -e "$(target_of "$target")" ]; then
      in_another_set $1 "$target" "$bytes" && { reason="A recording of this set is in another kept set: $target."; return 1; }
      files_came_back $1 || { reason="A kept file is missing: $1/$relative."; return 1; }
    fi
  done < $1/moves
  [ -n "$clashing" ] || return 0
  printf '%s' "$clashing" | awk '!seen[$0]++' | while IFS= read -r group; do
    rename_group $1 "$2" "$group" || exit 1
  done || { reason="Kept files with a clashing name couldn't get a new name."; return 1; }
}

rename_group() {
  local number relative bytes target new others
  cut -f1,2 $1/moves > $1/moves.files
  others=$1/moves.others
  group="$3" awk -F '\t' '{
    group = ENVIRON["group"]
    base = $1; sub(/.*\//, "", base)
    key = base ~ /^.+\./ ? $1 : $1 "."
    sub(/\.[^.\/]*$/, "", key)
    if (key != group) print
  }' $1/moves > $others
  number=1
  while ! group_free $1/moves.files "$2" "$3" $number $others; do number=$((number + 1)); done
  members_of $1/moves "$3" | while IFS='	' read -r relative bytes target; do
    new=$(name_for "$relative" "$2" $number)
    if [ ! -e "$1/$relative" ] && [ -e "$(target_of "$target")" ]; then
      act "rename $(target_of "$target") to $(target_of "$new")" \
        mv "$(target_of "$target")" "$(target_of "$new")" || exit 1
    fi
    printf '%s\t%s\t%s\n' "$relative" "$bytes" "$new"
  done > $1/moves.group || return 1
  cat $others $1/moves.group > $1/moves.new && sync &&
    act "give clashing kept files new names in $1/moves" mv $1/moves.new $1/moves || return 1
  rm -f $1/moves.files $1/moves.group $others
}

files_came_back() {
  [ -f $1/files.back ]
}

entries_made() {
  [ -f $1/entries.done ]
}

entries_done_command() {
  kept_set_ok "$1" || { echo "REFUSED $reason"; return 4; }
  [ -f $kept/$1/moves ] || { echo "REFUSED The kept files weren't moved back."; return 1; }
  entries_made $kept/$1 && { echo ENTRIES_DONE; return 0; }
  act "mark the recordings of $kept/$1 as listed" touch $kept/$1/entries.done || return 1
  sync
  echo ENTRIES_DONE
}

target_of() {
  case "/$1/" in */../*|*/./*|*'	'*) return 1 ;; esac
  case "$1" in
    recordings/?*) echo "$recordings/${1#recordings/}" ;;
    games/?*) echo "$games/${1#games/}" ;;
    *) return 1 ;;
  esac
}

bring_back_game() {
  [ -e "$1" ] || return 0
  if [ ! -e "$2" ]; then
    bring_back_file "$1" "$2" ""
    return
  fi
  case "$2" in
    */games/scores.txt)
      merged_scores "$2" "$1" > "$2.new" && act "add kept high scores to $2" mv "$2.new" "$2" || {
        reason="The kept high scores couldn't be added."
        return 1
      } ;;
  esac
  log "kept game file $1 not brought back: $2 is newer on the box"
  act "delete the kept copy $1" rm -f "$1" || { reason="A kept game file couldn't be deleted."; return 1; }
}

merged_scores() {
  awk -F '=' 'FNR == NR { if (NF >= 2) { order[++count] = $1; best[$1] = $2 + 0 }; next }
    NF >= 2 && !($1 in best) { order[++count] = $1; best[$1] = $2 + 0; next }
    NF >= 2 && $2 + 0 > best[$1] { best[$1] = $2 + 0 }
    END { for (i = 1; i <= count; i++) print order[i] "=" best[order[i]] }' "$1" "$2"
}

bring_back_file() {
  [ -n "$2" ] || { reason="The list of kept files names a file outside the kept folders."; return 1; }
  if [ -e "$2" ]; then
    [ -e "$1" ] || return 0
    reason="A file is already where a kept file goes back: $2."
    return 1
  fi
  if [ ! -e "$1" ]; then
    files_came_back $3 && { log "kept file $1 is gone after the bring-back"; return 0; }
    reason="A kept file is missing: $1."
    return 1
  fi
  local folder=$(dirname "$2")
  if [ ! -d "$folder" ]; then
    act "make folder $folder" mkdir -p "$folder" || { reason="A folder couldn't be made: $folder."; return 1; }
  fi
  act "move $1 to $2" mv "$1" "$2" || { reason="A kept file couldn't be moved back: $1."; return 1; }
  [ -e "$2" ] || { reason="A kept file didn't arrive: $2."; return 1; }
}

moves_verified() {
  local relative bytes target path
  while IFS='	' read -r relative bytes target; do
    path=$(target_of "$target") || { reason="The list of kept files is damaged."; return 1; }
    [ ! -e "$1/$relative" ] || { reason="A kept file is still in the kept folder: $1/$relative."; return 1; }
    if [ -f "$path" ] && [ "$(size_of "$path")" = "$bytes" ]; then continue; fi
    if files_came_back $1; then
      log "kept file $path is gone or changed after the bring-back"
      continue
    fi
    [ -f "$path" ] || { reason="A kept file didn't arrive: $path."; return 1; }
    reason="A kept file has the wrong size after the move: $path."
    return 1
  done < $1/moves
  return 0
}

restore_settings_command() {
  local staged=$waiting name
  [ -d $data ] && [ ! -L $data ] && [ -d $staged ] && [ ! -L $staged ] && [ -f $staged/ready ] || {
    echo "REFUSED No settings are waiting to be restored."
    return 4
  }
  for name in $kept_text_files; do
    [ -f $staged/$name ] || continue
    join_changed $name || { echo "REFUSED $name couldn't be restored."; return 1; }
    act "move $staged/$name to $data/$name" mv "$staged/$name" "$data/$name" || {
      echo "REFUSED $name couldn't be restored."
      return 1
    }
  done
  if [ -f $staged/markers ]; then
    for name in $(cat $staged/markers); do
      case " $(echo $kept_markers) " in *" $name "*) ;; *) continue ;; esac
      [ -e $data/$name ] && continue
      act "make $data/$name" touch $data/$name || { echo "REFUSED $name couldn't be restored."; return 1; }
    done
    act "delete $staged/markers" rm -f $staged/markers || return 1
  fi
  act "delete folder $staged" rm -rf $staged || return 1
  sync
  echo RESTORED
}

join_changed() {
  changed_while_waiting $1 || return 0
  if [ "$(joined_lines $1 | tee $data/$1.joined 2> /dev/null | md5sum)" = "$(md5sum < $data/$1.joined)" ]; then
    sync && act "add the waiting lines of $1 to the newer ones" mv $data/$1.joined $waiting/$1 && return 0
  fi
  rm -f $data/$1.joined
  return 1
}

forget_command() {
  kept_set_ok "$1" || { echo "REFUSED $reason"; return 4; }
  disk_mounted || { echo "REFUSED The hard disk wasn't found."; return 5; }
  local set=$kept/$1
  if [ -f $set/moves ] && ! entries_made $set && [ "$2" != --everything ]; then
    echo "REFUSED A bring-back of $set is part way. Run the Freetvbox installer again to finish it," \
      "or run forget-kept to clear it."
    return 1
  fi
  if [ "$2" = --brought-back ]; then
    [ ! -f $set/moves ] || moves_verified $set || { echo "REFUSED $reason"; return 1; }
    [ -z "$(find $set/recordings $set/games -type f 2> /dev/null | head -1)" ] || {
      echo "REFUSED Some kept files are still in $set."
      return 1
    }
  fi
  act "delete $set" rm -rf "$set" || { echo "REFUSED $set couldn't be deleted."; return 1; }
  [ ! -e "$set" ] || { echo "REFUSED Some files in $set couldn't be deleted."; return 1; }
  if [ -z "$(ls -A $kept 2> /dev/null)" ]; then
    act "delete empty folder $kept" rmdir $kept || true
  fi
  echo FORGOTTEN
}

kept_set_ok() {
  case "$1" in ''|*[!0-9]*) reason="\"$1\" isn't a kept set."; return 1 ;; esac
  [ ! -L $kept ] || { reason="The kept recordings folder is a link."; return 1; }
  [ -d $kept/$1 ] && [ ! -L $kept/$1 ] || { reason="There is no kept set $1 on this box."; return 1; }
}

main "$@"
