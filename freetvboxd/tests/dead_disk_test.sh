#!/bin/sh
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
source_script=$repo/boot-hook/update.sh
root=/var/tmp/dead-disk-test
device=freetvbox-dead-disk-$(hostname)
image=/var/tmp/$device.img
image_bytes=419430400
failures=0
. $repo/freetvboxd/tests/update_cuts.sh

main() {
  command -v dmsetup > /dev/null && command -v cut-power > /dev/null || {
    echo "dead_disk_test: skipped, need the image of installer/test/containers/drive"
    exit 0
  }
  trap remove_disk EXIT
  make_disk
  test_good_disk_starts
  test_whole_disk_starts
  test_missing_disk_shows_the_screen
  test_late_disk_starts_after_a_restart
  test_unreadable_disk_shows_the_screen
  test_disk_that_fails_after_the_mount_shows_the_screen
  test_good_disk_without_freetvbox_shows_no_disk_screen
  test_read_only_disk_still_starts
  test_disk_fails_at_every_step_of_an_update
  [ $failures = 0 ] || { echo "dead_disk_test: $failures failures"; exit 1; }
  echo "dead_disk_test: all passed"
}

test_good_disk_starts() {
  boot_setup
  boot_box
  expect "$(cat $root/started 2> /dev/null)" a "good disk: Freetvbox starts"
  expect "$(count_of screens) $(count_of reboots)" "0 0" "good disk: no screen, no restart"
}

test_whole_disk_starts() {
  boot_setup
  whole_disk_only
  for start in 1 2; do
    boot_box
    expect "$(cat $root/started 2> /dev/null)" a "whole disk: Freetvbox starts at start $start"
    expect "$(grep -c "^$root/dev/sda $root/disk xfs" /proc/mounts)" 1 "whole disk: mounted at start $start"
  done
  expect "$(count_of screens) $(count_of reboots)" "0 0" "whole disk: no screen, no restart"
  expect "$(grep -c 'no partition table' $root/home/boot.log)" 1 "whole disk: one line in the log"
  rm $root/sys/block/sda
  for start in 1 2; do
    boot_box
    expect "$(count_of screens) $(count_of reboots)" "$start $start" "whole disk elsewhere: start $start"
  done
}

whole_disk_only() {
  local controller=devices/platform/strict-ahci.0
  local disk=$controller/ata1/host0/target0:0:0/0:0:0:0/block/sda
  mv $root/dev/sda1 $root/dev/sda
  mkdir -p $root/sys/block $root/sys/$disk $root/sys/$controller/ata2
  ln -s ../$disk $root/sys/block/sda
  printf '#!/bin/sh\n[ "$1" = 77 ] && exec %s 30\nexec %s 0.05\n' "$(command -v sleep)" \
    "$(command -v sleep)" > $root/bin/sleep
}

test_missing_disk_shows_the_screen() {
  boot_setup
  rm $root/dev/sda1
  for start in 1 2 3; do
    boot_box
    expect "$(count_of screens) $(count_of reboots)" "$start $start" "missing disk: start $start"
  done
  boot_box
  expect "$(count_of screens) $(count_of reboots)" "4 3" "missing disk: the screen stays at start 4"
  expect "$(cat $root/started 2> /dev/null)" "" "missing disk: Freetvbox does not start"
  expect "$(grep -c 'STAGE ethernet' $root/home/boot.log)" 1 "missing disk: the network is up"
  node_of_disk
  boot_box
  expect "$(cat $root/started 2> /dev/null)" a "missing disk: starts once the disk is back"
  expect "$(test -f $root/home/disk-reboots && echo kept)" "" "missing disk: the count is cleared"
}

test_late_disk_starts_after_a_restart() {
  boot_setup
  disk_appears_at_wait 5
  boot_box
  expect "$(cat $root/started 2> /dev/null)" a "disk 5 seconds late: Freetvbox starts"
  expect "$(count_of screens) $(count_of reboots)" "0 0" "disk 5 seconds late: no screen, no restart"
  boot_setup
  disk_appears_at_wait 63
  boot_box
  expect "$(count_of screens) $(count_of reboots)" "1 1" "late disk: screen, then a restart"
  boot_box
  expect "$(cat $root/started 2> /dev/null)" a "late disk: Freetvbox starts after the restart"
  expect "$(count_of screens) $(count_of reboots)" "1 1" "late disk: no second screen or restart"
}

disk_appears_at_wait() {
  mv $root/dev/sda1 $root/dev/later
  cat > $root/bin/sleep <<END
#!/bin/sh
echo >> $root/waits
[ \$(wc -l < $root/waits) = $1 ] && mv $root/dev/later $root/dev/sda1
exit 0
END
}

test_unreadable_disk_shows_the_screen() {
  boot_setup
  $root/fail-disk
  boot_box
  expect "$(count_of screens) $(count_of reboots)" "1 1" "unreadable disk: screen, then a restart"
  heal_disk
  boot_box
  expect "$(cat $root/started 2> /dev/null)" a "unreadable disk: starts once the disk reads again"
}

test_disk_that_fails_after_the_mount_shows_the_screen() {
  boot_setup
  printf '#!/bin/sh\n%s "$@" && %s/fail-disk\n' "$(command -v mount)" $root > $root/bin/mount
  chmod 755 $root/bin/mount
  boot_box
  expect "$(count_of screens) $(count_of reboots)" "1 0" "disk fails after the mount: the screen stays"
  expect "$(grep -c 'STOP: .*disk screen stays$' $root/home/boot.log)" 1 \
    "disk fails after the mount: start-fetch can put Fetch back"
  expect "$(grep -c " $root/disk " /proc/mounts)" 0 "disk fails after the mount: not in use"
  rm $root/bin/mount
  heal_disk
  boot_box
  expect "$(cat $root/started 2> /dev/null)" a "disk fails after the mount: the next start is normal"
}

test_good_disk_without_freetvbox_shows_no_disk_screen() {
  boot_setup
  mount_disk
  rm -r $root/disk/freetvbox
  boot_box
  expect "$(count_of screens) $(count_of reboots)" "0 0" "no Freetvbox on the disk: no disk screen"
  boot_setup
  mount_disk
  printf 'exit 1\n' > $root/disk/freetvbox/start-freetvboxd.sh
  boot_box
  expect "$(count_of screens) $(count_of reboots)" "0 0" "start script fails: no disk screen"
}

test_read_only_disk_still_starts() {
  boot_setup
  remake_disk --readonly
  boot_box
  expect "$(cat $root/started 2> /dev/null)" a "read-only disk: Freetvbox starts"
  expect "$(count_of screens) $(count_of reboots)" "0 0" "read-only disk: no screen, no restart"
  powered 0 keep update.sh apply b a
  expect "$? $(running_version)" "1 a" "read-only disk: an update stops and changes nothing"
  expect "$(test -f $root/home/update/trial && echo trial)" "" "read-only disk: no trial starts"
  unmount_disk
  remake_disk
}

remake_disk() {
  dmsetup --noudevsync remove $device
  dmsetup --noudevsync create "$@" $device --table "0 $sectors linear $loop 0"
  node_of_disk
}

test_disk_fails_at_every_step_of_an_update() {
  local phase
  for phase in $cut_phases; do cut_every_step $phase $root/fail-disk; done
}

boot_setup() {
  cut_setup
  rm $root/bin/mount
  unmount_disk
  node_of_disk
  mkdir -p /home/hybroad/bin
  printf '#!/bin/sh\n' > $root/home/disk-screen
  chmod 755 $root/home/disk-screen
  rm $root/bin/setsid
  printf '#!/bin/sh\nexec %s -D "$@"\n' "$(command -v umount)" > $root/bin/umount
  chmod 755 $root/bin/umount
}

boot_box() {
  unmount_disk
  rm -f $root/started
  powered 0 keep boot.sh
  grep '^DISK_SCREEN shown' $root/home/boot.log >> $root/screens
}

count_of() { grep -c . $root/$1 2> /dev/null || [ -f $root/$1 ] || echo 0; }

make_disk() {
  mkdir -p $root/disk
  truncate -s $image_bytes $image
  mkfs.xfs -q $image
  loop=$(PATH=/usr/sbin:/sbin:/usr/bin:/bin losetup --show -f $image)
  sectors=$((image_bytes / 512))
  dmsetup --noudevsync create $device --table "0 $sectors linear $loop 0"
}

node_of_disk() {
  local number=$(dmsetup info -c --noheadings --separator ' ' -o major,minor $device)
  mkdir -p $root/dev
  rm -f $root/dev/sda1
  mknod $root/dev/sda1 b $number
}

heal_disk() {
  unmount_disk
  switch_disk "linear $loop 0"
}

switch_disk() {
  dmsetup --noudevsync suspend --nolockfs --noflush $device
  dmsetup --noudevsync reload $device --table "0 $sectors $1"
  dmsetup --noudevsync resume $device
}

unmount_disk() {
  ! grep -q " $root/disk " /proc/mounts || umount -D $root/disk || fail "$root/disk stays mounted"
}

mount_disk() {
  grep -q " $root/disk " /proc/mounts || mount -t xfs $root/dev/sda1 $root/disk
}

empty_folders() {
  heal_disk
  rm -rf $root
  mkdir -p $root/disk
  node_of_disk
  mount_disk
  rm -rf $root/disk/*
  {
    echo '#!/bin/sh'
    echo "PATH=$PATH device=$device sectors=$sectors"
    sed -n '/^switch_disk() {/,/^}/p' $repo/freetvboxd/tests/dead_disk_test.sh
    echo 'switch_disk error'
    echo 'echo 3 > /proc/sys/vm/drop_caches'
  } > $root/fail-disk
  chmod 755 $root/fail-disk
}

power_on() {
  heal_disk
  mount_disk
}

remove_disk() {
  unmount_disk
  dmsetup --noudevsync remove $device
  PATH=/usr/sbin:/sbin losetup -d $loop
  rm -rf $image $root
}

main
