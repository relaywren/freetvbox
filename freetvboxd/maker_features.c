#include <stddef.h>
#include <stdio.h>
#include "maker_library.h"
#include "nexus_sizes.h"

#define PLACE_LIMIT 9
#define SIZE_LIMIT 9
#define LAST_PLACE MAKER_PLACE_COUNT
#define LAST_SIZE NEXUS_SIZE_COUNT

struct feature_needs {
  const char *name;
  int places[PLACE_LIMIT];
  int sizes[SIZE_LIMIT];
};

static const struct feature_needs needs[MAKER_FEATURE_COUNT] = {
  [MAKER_TWO_FRAMEBUFFERS] = {"two framebuffers", {MAKER_BUFFER_COUNT, MAKER_HD_FRAMEBUFFERS,
    MAKER_SD_FRAMEBUFFERS, MAKER_HD_FRAMEBUFFER_INDEX, MAKER_SD_DISPLAY, LAST_PLACE},
    {LAST_SIZE}},
  [MAKER_PICTURE_IN_PICTURE] = {"picture in picture", {MAKER_WINDOW, MAKER_VIDEO_DECODER,
    MAKER_AUDIO_DECODER, MAKER_PASSTHROUGH_DECODER, MAKER_PCM_ACTIVE, MAKER_PASSTHROUGH_ACTIVE,
    MAKER_EXTRA_WINDOW, MAKER_EXTRA_SD_WINDOW, LAST_PLACE}, {NEXUS_SIZE_PID_CHANNEL,
    NEXUS_SIZE_CLOCK, NEXUS_SIZE_VIDEO_START, NEXUS_SIZE_MOSAIC_OPEN, NEXUS_SIZE_AUDIO_START,
    NEXUS_SIZE_WINDOW, NEXUS_SIZE_DISPLAY, NEXUS_SIZE_FORMAT, LAST_SIZE}},
  [MAKER_PICTURE_SHAPE] = {"picture shape", {MAKER_WINDOW, LAST_PLACE},
    {NEXUS_SIZE_WINDOW, NEXUS_SIZE_WINDOW_SHAPE, LAST_SIZE}},
  [MAKER_VIDEO_SCREENSHOT] = {"screenshots of the TV picture", {MAKER_GRAPHICS, MAKER_WINDOW,
    MAKER_DISPLAY, LAST_PLACE}, {NEXUS_SIZE_SURFACE, NEXUS_SIZE_WINDOW, NEXUS_SIZE_DISPLAY,
    NEXUS_SIZE_FORMAT, LAST_SIZE}},
  [MAKER_PLAYBACK_SPEED] = {"playback speed", {MAKER_CLOCK, MAKER_AUDIO_DECODER,
    MAKER_PASSTHROUGH_DECODER, LAST_PLACE}, {NEXUS_SIZE_SOUND_SPEED, LAST_SIZE}},
  [MAKER_SOUND_CHOICE] = {"surround sound choice", {MAKER_HDMI_AUDIO_MODE, MAKER_SPDIF_MODE,
    LAST_PLACE}, {LAST_SIZE}},
  [MAKER_DOLBY_SOUND] = {"Dolby sound", {MAKER_AC3_LICENCE, MAKER_DDP_LICENCE, LAST_PLACE},
    {LAST_SIZE}},
  [MAKER_TV_NAME] = {"name of the box on the TV", {LAST_PLACE},
    {NEXUS_SIZE_CONFIGURATION, LAST_SIZE}},
  [MAKER_HELD_PICTURE] = {"last picture during a channel change", {LAST_PLACE},
    {NEXUS_SIZE_VIDEO_DECODER, LAST_SIZE}},
};

static int is_off_noted[MAKER_FEATURE_COUNT];

static const char *missing_need(const struct feature_needs *needed, int *has_no_handle);
static void *handle_for(enum nexus_size size);
static void note_off(enum maker_feature feature, const char *reason);

int maker_can(enum maker_feature feature) {
  int has_no_handle = 0;
  const char *missing = missing_need(&needs[feature], &has_no_handle);
  if (missing && !has_no_handle) note_off(feature, missing);
  return !missing;
}

static const char *missing_need(const struct feature_needs *needed, int *has_no_handle) {
  for (int i = 0; needed->places[i] != LAST_PLACE; i++) {
    const enum maker_place place = (enum maker_place)needed->places[i];
    if (!maker_place_usable(place)) return maker_place_name(place);
  }
  for (int i = 0; needed->sizes[i] != LAST_SIZE; i++) {
    const enum nexus_size size = (enum nexus_size)needed->sizes[i];
    void *handle = handle_for(size);
    if (nexus_size_fits(size, handle)) continue;
    const int needs_handle = size >= NEXUS_SIZE_WINDOW;
    *has_no_handle = needs_handle && !handle;
    return nexus_size_name(size);
  }
  return NULL;
}

static void *handle_for(enum nexus_size size) {
  if (size == NEXUS_SIZE_WINDOW || size == NEXUS_SIZE_WINDOW_SHAPE) {
    return maker_handle(MAKER_WINDOW);
  }
  if (size == NEXUS_SIZE_DISPLAY) return maker_handle(MAKER_DISPLAY);
  if (size == NEXUS_SIZE_VIDEO_DECODER) return maker_handle(MAKER_VIDEO_DECODER);
  if (size == NEXUS_SIZE_SOUND_SPEED) return maker_handle(MAKER_AUDIO_DECODER);
  return NULL;
}

static void note_off(enum maker_feature feature, const char *reason) {
  if (__atomic_exchange_n(&is_off_noted[feature], 1, __ATOMIC_ACQ_REL)) return;
  printf("FREETVBOXD FEATURE_OFF NAME=\"%s\" REASON=%s\n", needs[feature].name, reason);
}
