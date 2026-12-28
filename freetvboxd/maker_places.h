#ifndef MAKER_PLACES_H
#define MAKER_PLACES_H

#include "maker_code.h"

#define MAKER_EVENT_ROOM 64

enum maker_place {
  MAKER_SPDIF_MODE,
  MAKER_HDMI_AUDIO_MODE,
  MAKER_BUFFER_COUNT,
  MAKER_HDCP_MODE,
  MAKER_SPDIF_OFF,
  MAKER_ANALOG_OFF,
  MAKER_HDMI_OFF,
  MAKER_GRAPHIC_MODE,
  MAKER_AC3_LICENCE,
  MAKER_DDP_LICENCE,
  MAKER_DISPLAY,
  MAKER_SD_DISPLAY,
  MAKER_WINDOW,
  MAKER_CLOCK,
  MAKER_VIDEO_DECODER,
  MAKER_AUDIO_DECODER,
  MAKER_PASSTHROUGH_DECODER,
  MAKER_HD_FRAMEBUFFERS,
  MAKER_SD_FRAMEBUFFERS,
  MAKER_HD_FRAMEBUFFER_INDEX,
  MAKER_GRAPHICS,
  MAKER_PCM_ACTIVE,
  MAKER_PASSTHROUGH_ACTIVE,
  MAKER_MPEG_INFO,
  MAKER_VIDEO_COUNT,
  MAKER_VIDEO_PID,
  MAKER_VIDEO_CODEC,
  MAKER_AUDIO_COUNT,
  MAKER_AUDIO_PID,
  MAKER_AUDIO_CODEC,
  MAKER_PCR_PID,
  MAKER_EXTRA_WINDOW,
  MAKER_EXTRA_SD_WINDOW,
  MAKER_PLACE_COUNT,
};

enum maker_state { MAKER_UNSURE, MAKER_CONFIRMED, MAKER_MOVED, MAKER_LOST, MAKER_STATE_COUNT };

struct maker_finding {
  enum maker_state state;
  int offset;
};

struct maker_mpeg_layout {
  enum maker_state state;
  int copied_bytes;
  int is_too_short;
  int names_fit;
  int video_count;
  int video_pid;
  int video_codec;
  int audio_count;
  int audio_pid;
  int audio_codec;
  int pcr_pid;
};

struct maker_event_layout {
  enum maker_state state;
  int kind;
  int code;
  int raw;
};

struct maker_places {
  struct maker_finding found[MAKER_PLACE_COUNT];
  struct maker_mpeg_layout mpeg;
  int decoder_places_read;
  struct maker_event_layout event;
};

void maker_places_read(const struct maker_image *image, struct maker_places *places);
const char *maker_places_mismatch(const struct maker_places *places);
const char *maker_place_name(enum maker_place place);
int maker_place_offset_in(const struct maker_places *places, enum maker_place place,
  uint32_t settop_size);
int maker_place_holds(const struct maker_places *places, enum maker_place place, uint32_t word);
int maker_place_usual(enum maker_place place);
const char *maker_state_name(enum maker_state state);

#endif
