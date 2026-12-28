cut_phases="apply apply_again trial_start confirm give_up roll_back go_back short_boots"

cut_every_step() {
  local phase=$1 loss=$2 step=0 code=99
  while [ $code = 99 ]; do
    step=$((step + 1))
    what="$phase, $loss, step $step"
    cut_setup
    before_$phase
    sync
    cut_$phase $step $loss
    code=$?
    [ $code = 99 ] || break
    what="$what ($(sed "s#$root/##" $root/cut))"
    after_power_cut $phase
  done
  [ $step -gt 10 ] || fail "$phase: only $step steps cut"
  echo "$phase, $(basename $loss): $((step - 1)) steps cut"
}

before_apply() { :; }
cut_apply() { powered $1 $2 update.sh apply b a; }

before_apply_again() {
  local name previous=$root/disk/freetvbox/update/previous
  mkdir $previous
  for name in $shipped_files; do
    [ $name = $new_in_b ] || shipped $name z > $previous/$name
  done
  echo $new_in_b > $previous/absent
  echo z > $previous/version
}
cut_apply_again() { cut_apply "$@"; }

before_trial_start() { powered 0 keep update.sh apply b a; }
cut_trial_start() { powered $1 $2 boot.sh; }

before_confirm() { before_trial_start; start_box; }
cut_confirm() { powered $1 $2 update.sh watch; }

before_give_up() { : > $root/b-is-sick; before_confirm; }
cut_give_up() { powered $1 $2 update.sh watch; }

before_roll_back() { before_give_up; powered 0 keep update.sh watch; }
cut_roll_back() { powered $1 $2 boot.sh; }

before_go_back() { before_confirm; powered 0 keep update.sh watch; }
cut_go_back() { powered $1 $2 update.sh revert b; }

before_short_boots() { before_go_back; start_box; start_box; }
cut_short_boots() { powered $1 $2 boot.sh; }

after_power_cut() {
  local starts=0 name
  start_box
  while box_unsettled && [ $starts -lt 5 ]; do
    starts=$((starts + 1))
    [ ! -f $root/home/update/trial ] || powered 0 keep update.sh watch
    start_box
  done
  box_unsettled && fail "$what: not settled after 5 starts"
  start_box
  for name in $shipped_files; do
    [ ! -e $root/disk/freetvbox/$name.new ] || fail "$what: $name.new left behind"
  done
  local running=$(running_version)
  if [ $1 = go_back ] && [ "$running" = a ]; then
    expect "$(cat $root/home/update/failed 2> /dev/null)" b "$what: b is not offered again"
  fi
  update_or_go_back "$running"
}

box_unsettled() {
  [ -f $root/home/update/trial ] || [ -f $root/home/update/rollback-pending ] ||
    [ -f $root/home/update/planned-reboot ]
}

update_or_go_back() {
  local previous=$root/disk/freetvbox/update/previous to
  if [ -f $previous/version ]; then
    to=$(cat $previous/version)
    powered 0 keep update.sh revert "$1"
    start_box
    expect "$(running_version)" "$to" "$what: go back from $1 to $to"
  elif [ "$1" = a ] && [ ! -f $root/b-is-sick ]; then
    powered 0 keep update.sh apply b a
    start_box
    powered 0 keep update.sh watch
    expect "$(running_version)" b "$what: the update installs at the next try"
  fi
}

start_box() {
  power_on
  rm -f $root/started
  powered 0 keep boot.sh
  case "$(cat $root/started 2> /dev/null)" in
    a|b|z) ;;
    '') fail "$what: Freetvbox did not start" ;;
    *) fail "$what: started a mix: $(cat $root/started)" ;;
  esac
}

powered() {
  local step=$1 loss=$2 script=$3 code
  shift 3
  CUT_FOLDERS=$root/home:$root/disk PATH=$root/bin:$PATH \
    cut-power $step $loss sh $root/home/$script "$@" > /dev/null 2> $root/errors
  code=$?
  grep '^CUT' $root/errors > $root/cut
  return $code
}

running_version() {
  local name version versions=
  for name in $shipped_files; do
    version=$(sed -n '2s/.* //p' $root/disk/freetvbox/$name 2> /dev/null)
    versions="$versions $name=${version:-none}"
  done
  case "$versions" in
    "$(all_of a)") echo a ;;
    "$(all_of b)") echo b ;;
    "$(all_of z)") echo z ;;
    *) echo "$versions" ;;
  esac
}

all_of() {
  local name versions=
  for name in $shipped_files; do
    [ $1 != b ] && [ $name = $new_in_b ] && { versions="$versions $name=none"; continue; }
    versions="$versions $name=$1"
  done
  echo "$versions"
}

cut_setup() {
  local name data=$root/disk/freetvbox
  empty_folders
  mkdir -p $root/home/update $root/bin $root/run $root/dev $data/update/next
  eval "$(sed -n '/^data_files="/,/"$/p' $source_script)"
  shipped_files=$(echo $data_files)
  new_in_b=${shipped_files##* }
  sed -e "s#/root/freetvbox#$root/home#g" -e "s#/tmp/sda1#$root/disk#g" \
    -e "s#^watchdog_run=.*#watchdog_run=$root/run#" $source_script > $root/home/update.sh
  sed -e "s#/root/freetvbox#$root/home#g" -e "s#/tmp/sda1#$root/disk#g" \
    -e "s#/dev/sda#$root/dev/sda#g" -e "s#/sys/block#$root/sys/block#g" -e "s#/proc/modules#$root/modules#g" \
    -e "s#^update_boot_seconds=.*#update_boot_seconds=77#" \
    $repo/boot-hook/boot.sh > $root/home/boot.sh
  echo wakeup_drv > $root/modules
  [ -b $root/dev/sda1 ] || mknod $root/dev/sda1 b 8 1
  for name in $shipped_files; do
    [ $name = $new_in_b ] || shipped $name a > $data/$name
    shipped $name b > $data/update/next/$name
  done
  chmod 755 $data/*
  echo a > $root/home/update/installed
  echo b > $data/update/next/version
  echo '{}' > $data/update/next/manifest.json
  echo sig > $data/update/next/manifest.sig
  cut_tools
}

shipped() {
  echo '#!/bin/sh'
  echo "# $1 $2"
  [ $1 != start-freetvboxd.sh ] || echo ". $root/note-start"
}

cut_tools() {
  local name
  for name in hostname ip telnetd udhcpc mount killall setsid; do
    printf '#!/bin/sh\nexit 0\n' > $root/bin/$name
  done
  printf '#!/bin/sh\necho "clean reboot" >> %s/reboots\n' $root > $root/bin/reboot
  printf '#!/bin/sh\nexit 1\n' > $root/bin/pidof
  printf '#!/bin/sh\n[ "$1" = 77 ] && exec %s 30\nexit 0\n' "$(command -v sleep)" > $root/bin/sleep
  cat > $root/bin/wget <<EOF
#!/bin/sh
version=\$(sed -n '2s/.* //p' $root/disk/freetvbox/freetvboxd)
[ "\$version" = b ] && [ -f $root/b-is-sick ] && exit 1
case "\$*" in *:9990/status*) printf '{"health":"ok","version":"%s","self_check":"ok"}' "\$version" ;; esac
EOF
  chmod 755 $root/bin/*
  {
    echo "root=$root shipped_files='$shipped_files' new_in_b=$new_in_b"
    echo ". $repo/freetvboxd/tests/update_cuts.sh"
    echo "running_version > $root/started"
  } > $root/note-start
}

empty_folders() { rm -rf $root; }
power_on() { :; }

expect() {
  [ "$1" = "$2" ] || fail "$3: got '$1', want '$2'"
}

fail() {
  failures=$((failures + 1))
  echo "FAIL $1"
}
