#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. tools/build-cache.sh
./freetvboxd/build-lvgl.sh
./ui/embed-fonts.sh > /dev/null
./ui/embed-game-art.sh > /dev/null
node tools/game-sounds.mjs --c build/generated/sound_clips.c > /dev/null
node tools/game-music.mjs --c build/generated/game_music.c > /dev/null
embed_script() {
  echo '#include "boot_script.h"'
  echo "const char $1[] = {"
  od -An -v -tx1 "$2" | sed -E 's/ ([0-9a-f]{2})/0x\1,/g'
  echo '0};'
  echo "const size_t $1_size = sizeof $1 - 1;"
}
{
  echo '#include "kids_intro_sound.h"'
  echo 'const unsigned char kids_intro_clips[] = {'
  od -An -v -tx1 freetvboxd/sounds/kids-intros.snd | sed -E 's/ ([0-9a-f]{2})/0x\1,/g'
  echo '};'
  echo 'const size_t kids_intro_clips_size = sizeof kids_intro_clips;'
} > build/generated/kids_intro_clips.c
embed_script boot_script boot-hook/boot.sh > build/generated/boot_script.c
embed_script uninstall_script boot-hook/uninstall.sh > build/generated/uninstall_script.c
embed_script update_script boot-hook/update.sh > build/generated/update_script.c
embed_script dhcp_script boot-hook/udhcpc.script > build/generated/dhcp_script.c
embed_script log_cap_script freetvboxd/log-cap.sh > build/generated/log_cap_script.c
sh tools/licences.sh build/licences
node tools/embed-licences.mjs build/licences build/generated/licences.c
runner=freetvbox-games/freetvbox-games
runner_sha256=$( [ -f $runner ] && shasum -a 256 $runner | cut -d' ' -f1 || true)
[ -n "$runner_sha256" ] || echo "Warning: no $runner, so freetvboxd starts any games runner it finds" >&2
printf 'const char games_runner_sha256[] = "%s";\n' "$runner_sha256" > build/generated/games_runner_hash.c
echo "GAMES_RUNNER_SHA256 ${runner_sha256:-none}"
media=freetvbox-media/freetvbox-media
media_sha256=$( [ -f $media ] && shasum -a 256 $media | cut -d' ' -f1 || true)
[ -n "$media_sha256" ] || echo "Warning: no $media, so freetvboxd starts any media helper it finds" >&2
printf 'const char media_helper_sha256[] = "%s";\n' "$media_sha256" > build/generated/media_helper_hash.c
echo "MEDIA_HELPER_SHA256 ${media_sha256:-none}"
mkdir -p build/arm/freetvboxd-obj
docker run --rm -v "$PWD":/v $arm_ccache freetvbox-re sh -c '
set -eu
v=/v/vendor-harvest
h=$v/home/hybroad/lib
l=$v/lib
S=/usr/arm-linux-gnueabihf/lib
B=$(arm-linux-gnueabihf-gcc -print-file-name=crtbegin.o)
E=$(arm-linux-gnueabihf-gcc -print-file-name=crtend.o)
cc=arm-linux-gnueabihf-gcc
command -v ccache > /dev/null && cc="ccache $cc"
flags="-std=gnu11 -Wall -Wextra -Werror -O2 -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 \
  -nostdlib -fno-builtin -fno-stack-protector -fno-pie -no-pie \
  -marm -march=armv7-a -mfpu=vfpv3-d16 -mfloat-abi=hard \
  -DLV_CONF_INCLUDE_SIMPLE -I/v/ui -I/v/third-party/lvgl -I/v/third-party -I/v/build/generated -I/v/freetvboxd -I/v/freetvbox-games"
sources="/v/freetvboxd/*.c /v/ui/ui*.c /v/freetvboxd/cjson/cJSON.c /v/freetvboxd/lodepng/lodepng.c /v/freetvbox-games/jpeg_decode.c \
  /v/build/generated/fonts.c /v/build/generated/boot_script.c /v/build/generated/uninstall_script.c /v/build/generated/update_script.c /v/build/generated/dhcp_script.c /v/build/generated/log_cap_script.c /v/build/generated/games_runner_hash.c /v/build/generated/media_helper_hash.c /v/build/generated/sound_clips.c /v/build/generated/game_music.c /v/build/generated/kids_intro_clips.c /v/build/generated/licences.c /v/build/generated/game_art_files.c /v/build/generated/game_art_pack_table.c"
objects=
for source in $sources; do objects="$objects /v/build/arm/freetvboxd-obj/$(echo $source | tr / _).o"; done
printf "%s\n" $sources | xargs -P "$(nproc)" -n 1 sh -c "$cc $flags -c \"\$1\" -o /v/build/arm/freetvboxd-obj/\$(echo \"\$1\" | tr / _).o" sh
arm-linux-gnueabihf-gcc $flags \
  -Wl,--dynamic-linker=/lib/ld-linux-armhf.so.3 -Wl,--build-id=none -Wl,--no-as-needed -Wl,--hash-style=both \
  -Wl,-rpath-link,$h:$l \
  -o /v/freetvboxd/freetvboxd $S/crt1.o $S/crti.o $B $objects /v/build/arm/liblvgl.a \
  $l/libz.so.1 $l/libfreetype.so.6 $h/libjson.so.0 $h/libsqlite3.so.0 $h/libb_os.so -L$h -l:libbsa.so \
  -l:libsrai.so -l:libpolar_scbt.so $h/libnexus.so -l:libzebra.so \
  $l/librt.so.1 $l/libm.so.6 $l/libdl.so.2 $l/libpthread.so.0 $l/libc.so.6 -lgcc $E $S/crtn.o
cd /v/freetvboxd
arm-linux-gnueabihf-readelf -h freetvboxd | grep -E "Flags:"
arm-linux-gnueabihf-readelf -d freetvboxd | grep NEEDED | sed "s/.*library: //" | tr "\n" " "; echo
arm-linux-gnueabihf-nm -D --undefined-only freetvboxd | grep -E "@GLIBC_2\.(19|2[0-9]|3[0-9])|__isoc23|64@" && { echo "ERROR: symbol newer than glibc 2.18"; exit 1; } || true
arm-linux-gnueabihf-readelf -rW freetvboxd | grep R_ARM_COPY | grep -vE " (stdout|stderr|stdin)@GLIBC" && { echo "ERROR: the program holds its own copy of data from a library of the box"; exit 1; } || true
arm-linux-gnueabihf-nm -D --undefined-only freetvboxd | grep " w " | grep -vE " (__gmon_start__|_ITM_[A-Za-z]+|__cxa_finalize|_Jv_RegisterClasses)(@|$)" && { echo "ERROR: a weak function can be missing on the box, and the check for it is always true here: use maker_function"; exit 1; } || true
arm-linux-gnueabihf-nm -D --defined-only freetvboxd | grep -q " T BHDM_HDCP_GetHdcpVersion$" || { echo "ERROR: libnexus would use its own HDCP version check"; exit 1; }
arm-linux-gnueabihf-nm -D --undefined-only freetvboxd | grep GLIBC | sed "s/.*@//" | sort | uniq -c
'
