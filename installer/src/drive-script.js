import crypto from 'node:crypto'

export const CHUNK_BYTES = 65536
export const SAMPLES = 4096
export const MARK_TEXT = 'FREETVBOX DRIVE SETUP'
export const MARK_BLOCK = 255
export const WORK_DIR = '/tmp/freetvbox-drive'

export const driveScript = ({root = '', path = '/sbin:/usr/sbin:/bin:/usr/bin'} = {}) => SCRIPT
  .replaceAll('@ROOT@', root)
  .replaceAll('@PATH@', path)
  .replaceAll('@WORK@', WORK_DIR)
  .replaceAll('@MARK@', MARK_TEXT)
  .replaceAll('@MARK_BLOCK@', String(MARK_BLOCK))
  .replaceAll('@CHUNK@', String(CHUNK_BYTES))
  .replaceAll('@SAMPLES@', String(SAMPLES))
  .replaceAll('@ZERO_CHUNK@', md5(Buffer.alloc(CHUNK_BYTES)))
  .replaceAll('@ZERO_SECTOR@', md5(Buffer.alloc(512)))
  .replaceAll('@ZERO_BLOCK@', md5(Buffer.alloc(4096)))

const md5 = (data) => crypto.createHash('md5').update(data).digest('hex')

const SCRIPT = String.raw`#!/bin/sh
mode=$1
seen_sectors=$2
seen_model=$3
root=@ROOT@
PATH=@PATH@
export PATH
disk=$root/dev/sda
part=$root/dev/sda1
sys=$root/sys/block/sda
work=@WORK@

main() {
  mkdir -p $work || stop no-work-folder
  case $mode in
    look) look ;;
    read) run_alone read_drive ;;
    prepare) run_alone prepare_drive ;;
    *) stop unknown-mode ;;
  esac
}

look() {
  other_run && stop still-running
  check_drive
  echo "SECTORS $sectors"
  echo "MODEL $model"
  [ $marked = yes ] && echo "STATE unfinished" || echo "STATE unread"
}

read_drive() {
  check_drive
  [ $marked = no ] || stop changed
  require_zero_places
  require_zero_samples 0
  echo "STAGE done"
}

prepare_drive() {
  echo "STAGE check"
  require_same_drive
  if [ $marked = yes ] && [ -n "$partition" ]; then
    require_our_table
    require_zero_samples $half_step
    finish_file_system
  else
    require_zero_places
    require_zero_samples $half_step
    require_same_drive
    [ -z "$partition" ] || stop changed
    require_zero_places
    echo "STAGE write"
    [ $marked = yes ] || write_mark
    write_table
    format
  fi
  echo "STAGE test"
  [ $in_use = yes ] || prove
  remove_mark
  echo "STAGE done"
}

require_same_drive() {
  check_drive
  [ "$sectors" = "$seen_sectors" ] && [ "$model" = "$seen_model" ] || stop changed
}

check_drive() {
  require_service_mode
  require_one_internal_drive
  read_facts
  require_free
  read_mark
  find_partition
  [ -z "$partition" ] || [ $marked = yes ] || stop has-partition
}

require_service_mode() {
  level=$(tr ' ' '\n' < $root/proc/cmdline | grep '^runlevel=' | tail -n 1)
  [ "$level" = runlevel=4 ] || stop not-service-mode
  grep -q 'LD_PRELOAD=' $root/proc/cmdline && stop not-service-mode
  pidof freetvboxd > /dev/null && stop not-service-mode
  return 0
}

require_one_internal_drive() {
  internal=
  usb=
  unknown=
  for name in $(ls $root/sys/block | grep '^sd'); do
    link=$(readlink $root/sys/block/$name)
    case "$link" in
      */usb*) usb="$usb $name" ;;
      */ata[0-9]*/host*/block/$name)
        if on_first_port "$link"; then internal="$internal $name"; else unknown="$unknown $link"; fi ;;
      *) unknown="$unknown $link" ;;
    esac
  done
  [ -z "$unknown" ] || stop unknown-port "$unknown"
  [ -n "$internal" ] || { [ -n "$usb" ] && stop only-usb; stop no-drive; }
  [ -z "$usb" ] || stop more-drives
  [ "$internal" = " sda" ] || stop more-drives
}

on_first_port() {
  controller=$(echo "$1" | sed 's|/ata[0-9].*||')
  port=$(echo "$1" | sed 's|.*/ata\([0-9]*\)/.*|\1|')
  ports=$(ls $root/sys/block/$controller | grep '^ata[0-9]*$' | sed 's/^ata//' | sort -n | tr '\n' ' ')
  set -- $ports
  [ $# -eq 2 ] && [ "$1" = "$port" ]
}

read_facts() {
  read -r sectors < $sys/size && read -r sector_bytes < $sys/queue/logical_block_size &&
    read -r number < $sys/dev && read -r read_only < $sys/ro || stop no-facts
  model=$(tr -cd 'A-Za-z0-9 ._-' < $sys/device/model | sed 's/  */ /g; s/ $//')
  [ -b $disk ] && [ "$(number_of $disk)" = "$number" ] || stop no-facts
  [ "$read_only" = 0 ] || stop read-only
  [ "$sector_bytes" = 512 ] || stop sector-size
  size=$(echo "$sectors" | awk '/^[0-9]+$/ { print ($1 < 195312500 ? "small" : ($1 >= 4294967296 ? "big" : "fits")) }')
  case "$size" in
    fits) ;;
    small) stop too-small "$sectors" ;;
    big) stop too-big "$sectors" ;;
    *) stop no-facts ;;
  esac
  set -- $(echo "$sectors" | awk '{
    chunks = int($1 / 128); step = int(chunks / @SAMPLES@)
    printf "%.0f %.0f %.0f %.0f %.0f", chunks, step, int(step / 2), $1 - 128, $1 - 2048 }')
  chunks=$1 step=$2 half_step=$3 tail_sector=$4 part_sectors=$5
  mark="@MARK@ 1 sectors=$sectors model=$model"
}

require_free() {
  grep -q "^$disk" $root/proc/mounts && stop mounted
  return 0
}

read_mark() {
  dd if=$disk bs=4096 skip=@MARK_BLOCK@ count=1 > /dev/null 2>&1 || stop read-error
  marked=no
  found=$(dd if=$disk bs=4096 skip=@MARK_BLOCK@ count=1 2> /dev/null | tr -d '\000')
  case "$found" in
    "$mark") marked=yes ;;
    "@MARK@"*) stop other-mark ;;
  esac
}

find_partition() {
  partition=
  for entry in $sys/sda?*; do
    [ -e $entry ] && partition="$partition $(basename $entry)"
  done
  return 0
}

require_zero_places() {
  dd if=$disk bs=@CHUNK@ skip=0 count=1 > /dev/null 2>&1 || stop read-error
  after_end=$(dd if=$disk bs=512 skip=$sectors count=1 2> /dev/null | wc -c)
  [ $after_end -eq 0 ] || stop bad-seek
  if [ $marked = yes ]; then
    [ "$(hash_of $disk 512 0 1)" = @ZERO_SECTOR@ ] || stop restart-needed
    require_zeros 0 1 15
    [ "$(hash_of $disk 4096 240 15)" = "$(hash_of /dev/zero 4096 0 15)" ] || stop not-empty 0
  else
    require_zeros 0 1 16
  fi
  require_zeros 16 1 240
  require_zeros 49152 1 16
  for quarter in 1 2 3; do
    require_zeros $((chunks / 4 * quarter - 128)) 1 256
  done
  require_zeros $((chunks - 256)) 1 256
  require_zero_read 512 $tail_sector 128
}

require_zero_samples() {
  sample=0
  log_from=$((chunks / 2 - 256))
  log_to=$((chunks / 2 + 1536))
  while [ $sample -lt @SAMPLES@ ]; do
    at=$((sample * step + $1))
    if [ $marked = no ] || [ -z "$partition" ] || [ $at -lt $log_from ] || [ $at -gt $log_to ]; then
      [ $at -lt 16 ] || require_zeros $at 1 1
    fi
    sample=$((sample + 1))
    [ $((sample % 256)) -eq 0 ] && echo "READ $sample @SAMPLES@"
  done
}

require_zeros() {
  next=$1
  left=$3
  while [ $left -gt 0 ]; do
    require_zero_read @CHUNK@ $next 1
    next=$((next + $2))
    left=$((left - 1))
  done
}

require_zero_read() {
  for try in 1 2 3; do
    read_hash=$(hash_of $disk $1 $2 $3)
    [ "$read_hash" = @ZERO_CHUNK@ ] && return 0
    echo "AGAIN $2 $read_hash $(dd if=$disk bs=$1 skip=$2 count=$3 2>&1 > /dev/null | tail -n 1)"
    sleep 1
  done
  dd if=$disk bs=$1 skip=$2 count=$3 > /dev/null 2>&1 || stop read-error "$2"
  read_bytes=$(dd if=$disk bs=$1 skip=$2 count=$3 2> /dev/null | wc -c)
  [ $read_bytes -eq @CHUNK@ ] || stop read-error "$2"
  stop not-empty "$2"
}

hash_of() {
  dd if=$1 bs=$2 skip=$3 count=$4 2> /dev/null | md5sum | cut -c 1-32
}

write_mark() {
  rm -f $work/mark
  { echo "$mark"; dd if=/dev/zero bs=4096 count=1 2> /dev/null; } > $work/mark
  dd if=$work/mark of=$disk bs=4096 seek=@MARK_BLOCK@ count=1 2> /dev/null || stop write-failed
  settle
  read_mark
  [ $marked = yes ] || stop write-failed
}

write_table() {
  printf 'n\np\n1\n2048\n\nw\n' | fdisk -u $disk > $work/fdisk.log 2>&1
  settle
  waited=0
  while [ ! -e $sys/sda1/start ] && [ $waited -lt 20 ]; do
    sleep 1
    waited=$((waited + 1))
  done
  [ -e $sys/sda1/start ] || stop restart-needed
  find_partition
  require_our_table
}

require_our_table() {
  [ "$partition" = " sda1" ] || stop other-table
  read -r start < $sys/sda1/start && read -r length < $sys/sda1/size && read -r number < $sys/sda1/dev ||
    stop other-table
  [ "$start" = 2048 ] && [ "$length" = "$part_sectors" ] || stop other-table
  [ "$(byte_at $disk 450)" = 203 ] && [ "$(byte_at $disk 510)" = 125 ] &&
    [ "$(byte_at $disk 511)" = 252 ] || stop other-table
  waited=0
  while [ ! -b $part ] && [ $waited -lt 10 ]; do
    sleep 1
    waited=$((waited + 1))
  done
  [ -e $part ] || mknod $part b $(echo $number | tr ':' ' ')
  [ -b $part ] && [ "$(number_of $part)" = "$number" ] || stop no-partition-file
}

finish_file_system() {
  first=$(hash_of $part 512 0 1)
  name=$(dd if=$part bs=4 count=1 2> /dev/null | tr -d '\000')
  if [ "$first" = @ZERO_SECTOR@ ]; then
    echo "STAGE write"
    format
  elif [ "$name" = XFSB ] && [ "$(byte_at $part 126)" = 001 ]; then
    echo "STAGE write"
    require_same_drive
    dd if=/dev/zero of=$part bs=4096 count=1 2> /dev/null || stop write-failed
    settle
    format
  elif [ "$name" = XFSB ]; then
    mount_part
    others=$(ls -A $work/mount | grep -v '^freetvbox-drive-test$')
    umount $work/mount || stop test-failed
    [ -z "$others" ] || in_use=yes
  else
    stop other-data
  fi
}

format() {
  require_same_drive
  require_our_table
  [ $marked = yes ] || stop changed
  mkfs.xfs -l size=64m,lazy-count=1 -b size=4k -d agcount=4 $part > $work/mkfs.log 2>&1 ||
    stop format-failed "$(tail -n 1 $work/mkfs.log)"
  settle
}

prove() {
  mount_part
  file=$work/mount/freetvbox-drive-test
  dd if=/dev/urandom of=$work/test bs=1048576 count=4 2> /dev/null || stop test-failed
  written=$(md5sum < $work/test)
  cp $work/test $file || stop test-failed
  rm -f $work/test
  sync
  umount $work/mount || stop test-failed
  settle
  mount_part
  [ "$(md5sum < $file)" = "$written" ] || stop test-failed
  rm $file && sync && umount $work/mount || stop test-failed
}

mount_part() {
  mkdir -p $work/mount
  mount -t xfs $part $work/mount 2> $work/mount.log || stop test-failed "$(tail -n 1 $work/mount.log)"
}

remove_mark() {
  check_drive
  [ $marked = yes ] || stop changed
  require_our_table
  dd if=/dev/zero of=$disk bs=4096 seek=@MARK_BLOCK@ count=1 2> /dev/null || stop write-failed
  settle
  [ "$(hash_of $disk 4096 @MARK_BLOCK@ 1)" = @ZERO_BLOCK@ ] || stop write-failed
}

settle() {
  sync
  echo 3 2> /dev/null > $root/proc/sys/vm/drop_caches
  return 0
}

byte_at() {
  dd if=$1 bs=1 skip=$2 count=1 2> /dev/null | od -v -b | awk 'NR == 1 { print $2 }'
}

number_of() {
  ls -l $1 | awk '{ sub(",", "", $5); print $5 ":" $6 }'
}

run_alone() {
  other_run && stop still-running
  echo $$ > $work/pid
  in_use=no
  $1
  rm -f $work/pid
}

other_run() {
  running=$(cat $work/pid 2> /dev/null) && [ -n "$running" ] && [ "$running" != $$ ] &&
    tr '\000' ' ' 2> /dev/null < /proc/$running/cmdline | grep -q freetvbox-drive
}

stop() {
  echo "STOP $*"
  [ "$(cat $work/pid 2> /dev/null)" = $$ ] && rm -f $work/pid
  exit 3
}

main
`
