#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bsa_sizes.h"
#include "bt_bsa.h"
#include "maker_library.h"
#include "nexus_sizes.h"
#include "struct_size.h"

#define HANDLE ((void *)(uintptr_t)0x40000)

static int failures;
static int unusable[MAKER_PLACE_COUNT];
static size_t window_bytes = 172;
static size_t clock_bytes = 60;
static size_t display_bytes = 80;
static size_t hid_bytes = 9;
static size_t ble_bytes = 8;

static void expect(int holds, const char *what) {
  if (holds) return;
  failures++;
  printf("maker features: failed: %s\n", what);
}

int maker_place_usable(enum maker_place place) { return !unusable[place]; }

void *maker_handle(enum maker_place place) {
  return unusable[place] ? NULL : HANDLE;
}

#define FILL(name, bytes) \
  void name(void *settings); \
  void name(void *settings) { memset(settings, 0, bytes); }
#define FILL_FROM(name, type, bytes) \
  void name(type from, void *settings); \
  void name(type from, void *settings) { (void)from; memset(settings, 0, bytes); }

FILL(NEXUS_PidChannel_GetDefaultSettings, 32)
FILL(NEXUS_VideoDecoder_GetDefaultStartSettings, 64)
FILL(NEXUS_VideoDecoder_GetDefaultOpenMosaicSettings, 40)
FILL(NEXUS_AudioDecoder_GetDefaultStartSettings, 36)
FILL(NEXUS_Surface_GetDefaultCreateSettings, 52)
FILL(NEXUS_Platform_GetConfiguration, 392)
FILL_FROM(NEXUS_StcChannel_GetDefaultSettings, unsigned, clock_bytes)
FILL_FROM(NEXUS_VideoFormat_GetInfo, uint32_t, 56)
FILL_FROM(NEXUS_ParserBand_GetSettings, uint32_t, 80)
FILL_FROM(NEXUS_VideoWindow_GetSettings, void *, window_bytes)
FILL_FROM(NEXUS_VideoWindow_GetAfdSettings, void *, 12)
FILL_FROM(NEXUS_Display_GetSettings, void *, display_bytes)
FILL_FROM(NEXUS_VideoDecoder_GetSettings, void *, 0)
FILL_FROM(NEXUS_AudioDecoder_GetTrickState, void *, 20)
FILL_FROM(NEXUS_Cec_GetSettings, void *, 52)
FILL_FROM(NEXUS_Recpump_GetSettings, void *, 148)

int NEXUS_AudioOutput_GetSettings(void *output, void *settings);
int NEXUS_AudioOutput_GetSettings(void *output, void *settings) {
  (void)output;
  memset(settings, 0, 48);
  return 0;
}

uint16_t BSA_HhOpenInit(struct bsa_hh_open *request) {
  memset(request, 0, hid_bytes);
  return 0;
}

uint16_t BSA_BleClConnectInit(struct bsa_ble_cl_connect *request) {
  memset(request, 0, ble_bytes);
  return 0;
}

static void test_places(void) {
  expect(maker_can(MAKER_DOLBY_SOUND) && maker_can(MAKER_TWO_FRAMEBUFFERS), "usable places are on");
  unusable[MAKER_AC3_LICENCE] = 1;
  expect(!maker_can(MAKER_DOLBY_SOUND), "a place that cannot be used turns its feature off");
  expect(maker_can(MAKER_TWO_FRAMEBUFFERS), "another feature stays on");
  unusable[MAKER_AC3_LICENCE] = 0;
}

static void test_sizes(void) {
  window_bytes = 192;
  expect(maker_can(MAKER_PICTURE_SHAPE), "a window structure that grew stays on");
  expect(nexus_size_bytes(NEXUS_SIZE_WINDOW, HANDLE) == 192, "the measured size is kept");
  expect(maker_can(MAKER_HELD_PICTURE), "a size that could not be read stays on");
  expect(maker_can(MAKER_PLAYBACK_SPEED), "a speed structure that grew stays on");
  expect(nexus_size_bytes(NEXUS_SIZE_SOUND_OUTPUT, HANDLE) == 48, "all of the settings compare");
  clock_bytes = 24;
  expect(!maker_can(MAKER_PICTURE_IN_PICTURE), "a structure without our fields turns it off");
  display_bytes = NEXUS_SIZE_ROOM + 4;
  expect(!maker_can(MAKER_VIDEO_SCREENSHOT), "a structure larger than our room turns it off");
}

static void test_bluetooth(void) {
  expect(bsa_sizes_fit(BSA_PART_CORE) && bsa_sizes_fit(BSA_PART_BLE), "the known sizes fit");
  expect(bsa_sizes_fit(BSA_PART_SOUND), "functions that are not found prove nothing");
  ble_bytes = 12;
  hid_bytes = 40;
  expect(bsa_sizes_fit(BSA_PART_BLE) && bsa_sizes_fit(BSA_PART_CORE),
    "larger requests that fit our room stay on");
  hid_bytes = 9;
  ble_bytes = 8 + BSA_REQUEST_ROOM + 1;
  expect(!bsa_sizes_fit(BSA_PART_BLE), "a battery request that is too large turns that part off");
  expect(bsa_sizes_fit(BSA_PART_CORE), "the remote stays on");
  hid_bytes = 5;
  expect(bsa_sizes_fit(BSA_PART_CORE), "a request that writes less proves nothing");
  hid_bytes = 9 + BSA_REQUEST_ROOM + 1;
  expect(!bsa_sizes_fit(BSA_PART_CORE), "a request that writes past ours stops Bluetooth");
}

int main(void) {
  test_places();
  test_sizes();
  test_bluetooth();
  printf("maker features: %s\n", failures ? "FAILED" : "all passed");
  return failures != 0;
}
