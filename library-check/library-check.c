#define _GNU_SOURCE
#include <dlfcn.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#include "bsa_sizes.h"
#include "maker_codecs.h"
#include "maker_library.h"
#include "nexus_sizes.h"

#define MAIN_LIBRARY "libzebra.so"
#define PART_SECONDS 5
#define ALL_SECONDS 60
#define PRETEND_BYTES 65536
#define LOAD_FAILED 3
#define FUNCTION_NAME_BYTES 96
#define FILL(name) \
  void name(void *bytes); \
  void name(void *bytes) { ((fill_fn)(uintptr_t)inner(#name))(bytes); }
#define FILL_FROM(name) \
  void name(const void *handle, void *bytes); \
  void name(const void *handle, void *bytes) { \
    ((fill_from_fn)(uintptr_t)inner(#name))(handle, bytes); \
  }
#define FILL_NUMBER(name) \
  void name(uint32_t number, void *bytes); \
  void name(uint32_t number, void *bytes) { \
    ((fill_number_fn)(uintptr_t)inner(#name))(number, bytes); \
  }

typedef void (*fill_fn)(void *bytes);
typedef void (*fill_from_fn)(const void *handle, void *bytes);
typedef void (*fill_number_fn)(uint32_t number, void *bytes);

static const char *const earlier_libraries[] = {
  "libz.so.1", "libfreetype.so.6", "libjson.so.0", "libsqlite3.so.0", "libb_os.so", "libbsa.so",
  "libnexus.so", "libsrai.so", "libpolar_scbt.so",
};

static enum nexus_size size_now;

static void load_earlier_libraries(void);
static void check_places(void);
static void check_codecs(void);
static void check_bluetooth(void);
static void check_size(void);
static int in_a_child(const char *name, void (*part)(void));
static void *pretend_handle(void);
static void *inner(const char *name);

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  const struct rlimit no_core = {0, 0};
  setrlimit(RLIMIT_CORE, &no_core);
  alarm(ALL_SECONDS);
  load_earlier_libraries();
  if (!dlopen(MAIN_LIBRARY, RTLD_LAZY | RTLD_GLOBAL)) {
    printf("LIBRARY_CHECK LOAD_FAILED=%s\n", dlerror());
    return LOAD_FAILED;
  }
  const int places = in_a_child("places", check_places);
  in_a_child("codecs", check_codecs);
  for (int i = 0; i < NEXUS_SIZE_COUNT; i++) {
    size_now = (enum nexus_size)i;
    in_a_child(nexus_size_name(size_now), check_size);
  }
  in_a_child("bluetooth", check_bluetooth);
  printf("LIBRARY_CHECK DONE=%d\n", !places);
  return 0;
}

static void load_earlier_libraries(void) {
  for (size_t i = 0; i < sizeof earlier_libraries / sizeof earlier_libraries[0]; i++) {
    if (dlopen(earlier_libraries[i], RTLD_LAZY | RTLD_GLOBAL)) continue;
    printf("LIBRARY_CHECK NOT_LOADED=%s\n", dlerror());
  }
}

static void check_places(void) {
  maker_library_report(1);
}

static void check_codecs(void) {
  maker_codecs_report();
}

static void check_bluetooth(void) {
  bsa_sizes_fit(BSA_PART_CORE);
  bsa_sizes_fit(BSA_PART_BLE);
  bsa_sizes_fit(BSA_PART_SOUND);
}

void NEXUS_VideoDecoder_GetSettings(const void *decoder, void *bytes);

void NEXUS_VideoDecoder_GetSettings(const void *decoder, void *bytes) {
  void *function = dlsym(RTLD_DEFAULT, "NEXUS_VideoDecoder_P_GetSettings_Common");
  if (!function) _exit(1);
  ((fill_from_fn)(uintptr_t)function)(decoder, bytes);
}

static void check_size(void) {
  nexus_size_fits(size_now, pretend_handle());
}

static int in_a_child(const char *name, void (*part)(void)) {
  const pid_t child = fork();
  if (!child) {
    alarm(PART_SECONDS);
    part();
    _exit(0);
  }
  int status = 0;
  if (child > 0) waitpid(child, &status, 0);
  if (child > 0 && !status) return 0;
  printf("LIBRARY_CHECK NOT_READ=%s STATUS=%#x\n", name, (unsigned)status);
  return -1;
}

static void *pretend_handle(void) {
  static _Alignas(16) uint8_t room[PRETEND_BYTES];
  return room;
}

static void *inner(const char *name) {
  char full[FUNCTION_NAME_BYTES];
  snprintf(full, sizeof full, "%s_impl", name);
  void *function = dlsym(RTLD_DEFAULT, full);
  if (!function) _exit(1);
  return function;
}

FILL(NEXUS_PidChannel_GetDefaultSettings)
FILL(NEXUS_VideoDecoder_GetDefaultStartSettings)
FILL(NEXUS_VideoDecoder_GetDefaultOpenMosaicSettings)
FILL(NEXUS_AudioDecoder_GetDefaultStartSettings)
FILL(NEXUS_Surface_GetDefaultCreateSettings)
FILL(NEXUS_Platform_GetConfiguration)
FILL_NUMBER(NEXUS_StcChannel_GetDefaultSettings)
FILL_NUMBER(NEXUS_VideoFormat_GetInfo)
FILL_NUMBER(NEXUS_ParserBand_GetSettings)
FILL_FROM(NEXUS_VideoWindow_GetSettings)
FILL_FROM(NEXUS_VideoWindow_GetAfdSettings)
FILL_FROM(NEXUS_Display_GetSettings)
FILL_FROM(NEXUS_AudioDecoder_GetTrickState)
FILL_FROM(NEXUS_AudioOutput_GetSettings)
FILL_FROM(NEXUS_Cec_GetSettings)
FILL_FROM(NEXUS_Recpump_GetSettings)
