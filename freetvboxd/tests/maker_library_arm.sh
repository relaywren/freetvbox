#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
out=/tmp/maker-library
cc="arm-linux-gnueabihf-gcc -std=gnu11 -Wall -Wextra -Werror -O2 -march=armv7-a -mfpu=vfpv3-d16
  -mfloat-abi=hard"
root=/usr/arm-linux-gnueabihf/lib

main() {
  try usual -DHDCP_AT=76
  try moved -DHDCP_AT=80
  try none -DHDCP_AT=76 -DWITHOUT_WITNESSES
  try other -DHDCP_AT=76 -DOTHER_SETTINGS
  build_raw_button
  run_raw_button usual
  run_raw_button older
  check_crash_note
}

build_raw_button() {
  mkdir -p $out/raw-usual $out/raw-older
  $cc -mthumb -shared -fPIC -Wl,-soname,libfake.so -o $out/raw-usual/libfake.so \
    freetvboxd/tests/raw_button_library.c
  $cc -mthumb -shared -fPIC -Wl,-soname,libfake.so -DWITHOUT_RAW_BUTTON \
    -o $out/raw-older/libfake.so freetvboxd/tests/raw_button_library.c
  $cc -marm -fno-pie -no-pie -Ifreetvboxd -Iui -o $out/raw-test \
    freetvboxd/tests/raw_button_test.c freetvboxd/raw_button.c freetvboxd/input_shape.c \
    freetvboxd/remote.c freetvboxd/monotonic.c freetvboxd/maker_library.c \
    freetvboxd/maker_places.c freetvboxd/maker_code.c freetvboxd/struct_size.c \
    freetvboxd/crash_note.c $out/raw-usual/libfake.so -ldl -lpthread
}

run_raw_button() {
  $root/ld-linux-armhf.so.3 --library-path $out/raw-$1:$root $out/raw-test $1
}

check_crash_note() {
  local status=0
  $root/ld-linux-armhf.so.3 --library-path $out/raw-usual:$root $out/raw-test crash \
    > $out/crash.log 2>&1 || status=$?
  [ $status = 139 ] || { echo "crash note: the exit is $status, not 139"; exit 1; }
  grep -qE '^FREETVBOXD CRASH SIGNAL=11 AT=0 FROM=[^ ]+$' $out/crash.log ||
    { echo "crash note: failed"; cat $out/crash.log; exit 1; }
  echo "crash note: all passed"
}

try() {
  local name=$1
  shift
  mkdir -p $out/$name
  $cc -mthumb -shared -fPIC -Wl,-soname,libfake.so "$@" -o $out/$name/libfake.so \
    freetvboxd/tests/maker_fake_library.c
  $cc -marm -fPIC -pie -Ifreetvboxd -o $out/$name/test \
    freetvboxd/tests/maker_library_test.c freetvboxd/maker_library.c freetvboxd/maker_places.c \
    freetvboxd/maker_code.c freetvboxd/struct_size.c $out/$name/libfake.so -ldl -lpthread
  $root/ld-linux-armhf.so.3 --library-path $out/$name:$root $out/$name/test $name
}

main "$@"
