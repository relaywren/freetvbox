#include <string.h>
#include "maker_library.h"
#include "maker_pretend.h"
#include "nexus_sizes.h"

#define MPEG_USUAL_BYTES 1480
#define PRETEND_OBJECT_BYTES 0x1970c

extern char gSettopParams[];

static struct maker_library_facts facts;
static int is_ready;
static int features_off[MAKER_FEATURE_COUNT];

static uint32_t word_at(int offset);
static void get_ready(void);

void maker_pretend_state(enum maker_place place, enum maker_state state) {
  get_ready();
  facts.places.found[place].state = state;
}

void maker_pretend_feature(enum maker_feature feature, int is_on) {
  features_off[feature] = !is_on;
}

const struct maker_library_facts *maker_library_read(void) {
  get_ready();
  return &facts;
}

static void get_ready(void) {
  if (is_ready) return;
  is_ready = 1;
  facts.settop_size = PRETEND_OBJECT_BYTES;
  for (int i = 0; i < MAKER_PLACE_COUNT; i++) {
    const enum maker_place place = (enum maker_place)i;
    facts.places.found[i] = (struct maker_finding){MAKER_CONFIRMED, maker_place_usual(place)};
  }
  const int base = maker_place_usual(MAKER_MPEG_INFO);
  facts.places.mpeg = (struct maker_mpeg_layout){MAKER_CONFIRMED, MPEG_USUAL_BYTES, 0, 1,
    maker_place_usual(MAKER_VIDEO_COUNT) - base, maker_place_usual(MAKER_VIDEO_PID) - base,
    maker_place_usual(MAKER_VIDEO_CODEC) - base, maker_place_usual(MAKER_AUDIO_COUNT) - base,
    maker_place_usual(MAKER_AUDIO_PID) - base, maker_place_usual(MAKER_AUDIO_CODEC) - base,
    maker_place_usual(MAKER_PCR_PID) - base};
}

int maker_can(enum maker_feature feature) {
  return !features_off[feature];
}

int maker_place_offset(enum maker_place place) {
  return maker_place_offset_in(&maker_library_read()->places, place, facts.settop_size);
}

uint32_t maker_word(enum maker_place place) {
  const int offset = maker_place_offset(place);
  return offset < 0 ? 0 : word_at(offset);
}

static uint32_t word_at(int offset) {
  uint32_t value;
  memcpy(&value, gSettopParams + offset, sizeof value);
  return value;
}

void *maker_handle(enum maker_place place) {
  void *handle;
  memcpy(&handle, gSettopParams + maker_place_usual(place), sizeof handle);
  return handle;
}

int maker_decoder_places(uint32_t places[2]) {
  places[0] = 0;
  places[1] = 0;
  return 0;
}

int maker_put_word(enum maker_place place, uint32_t value) {
  if (maker_place_offset(place) < 0 || !maker_place_holds(&facts.places, place, maker_word(place))) return -1;
  memcpy(gSettopParams + maker_place_usual(place), &value, sizeof value);
  return 0;
}

int nexus_size_fits(enum nexus_size size, void *handle) {
  (void)size;
  (void)handle;
  return 1;
}

size_t nexus_size_bytes(enum nexus_size size, void *handle) {
  (void)handle;
  return size == NEXUS_SIZE_SOUND_OUTPUT ? 44 : 12;
}
