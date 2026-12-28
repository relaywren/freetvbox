#ifndef MAKER_LIBRARY_H
#define MAKER_LIBRARY_H

#include <stdint.h>
#include "maker_places.h"

enum maker_feature {
  MAKER_TWO_FRAMEBUFFERS,
  MAKER_PICTURE_IN_PICTURE,
  MAKER_PICTURE_SHAPE,
  MAKER_VIDEO_SCREENSHOT,
  MAKER_PLAYBACK_SPEED,
  MAKER_SOUND_CHOICE,
  MAKER_DOLBY_SOUND,
  MAKER_TV_NAME,
  MAKER_HELD_PICTURE,
  MAKER_FEATURE_COUNT,
};

struct maker_library_facts {
  uint32_t settop_size;
  uint32_t settings_bytes;
  int settings_at_the_start;
  struct maker_places places;
};

const struct maker_library_facts *maker_library_read(void);
void *maker_function(const char *name);
void maker_library_report(int names_every_place);
void maker_library_check_running(void);
int maker_can(enum maker_feature feature);
int maker_place_offset(enum maker_place place);
int maker_place_usable(enum maker_place place);
int maker_settings_offset(enum maker_place place);
uint32_t maker_word(enum maker_place place);
uint32_t maker_word_at(enum maker_place place, int index);
int maker_decoder_places(uint32_t places[2]);
void *maker_handle(enum maker_place place);
int maker_put_word(enum maker_place place, uint32_t value);

#endif
