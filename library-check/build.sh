#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
docker run --rm -v "$PWD":/v freetvbox-re sh -c '
set -eu
l=/v/vendor-harvest/lib
f=/v/freetvboxd
out=/v/library-check/library-check
S=/usr/arm-linux-gnueabihf/lib
B=$(arm-linux-gnueabihf-gcc -print-file-name=crtbegin.o)
E=$(arm-linux-gnueabihf-gcc -print-file-name=crtend.o)
arm-linux-gnueabihf-gcc -std=gnu11 -Wall -Wextra -Werror -Os -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 \
  -nostdlib -fno-builtin -fno-stack-protector -fno-pie -no-pie \
  -marm -march=armv7-a -mfpu=vfpv3-d16 -mfloat-abi=hard -I$f \
  -Wl,--dynamic-linker=/lib/ld-linux-armhf.so.3 -Wl,--build-id=none -Wl,--hash-style=both -s -Wl,-rpath-link,$l \
  -o $out $S/crt1.o $S/crti.o $B /v/library-check/library-check.c $f/bsa_sizes.c \
  $f/maker_code.c $f/maker_codecs.c $f/maker_library.c $f/maker_places.c $f/nexus_sizes.c \
  $f/struct_size.c $l/libdl.so.2 $l/libpthread.so.0 $l/libc.so.6 -lgcc $E $S/crtn.o
arm-linux-gnueabihf-nm -D --undefined-only $out | grep -E "@GLIBC_2\.(19|2[0-9]|3[0-9])|__isoc23|64@" && { echo "ERROR: symbol newer than glibc 2.18" >&2; exit 1; } || true
[ "$(wc -c < $out)" -lt 65536 ] || { echo "library-check is too big for the copy over telnet" >&2; exit 1; }
echo "library-check $(wc -c < $out) bytes"
'
