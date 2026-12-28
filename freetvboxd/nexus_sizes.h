#ifndef NEXUS_SIZES_H
#define NEXUS_SIZES_H

#include <stddef.h>

#define NEXUS_SIZE_ROOM 1024

enum nexus_size {
  NEXUS_SIZE_PID_CHANNEL,
  NEXUS_SIZE_CLOCK,
  NEXUS_SIZE_VIDEO_START,
  NEXUS_SIZE_MOSAIC_OPEN,
  NEXUS_SIZE_AUDIO_START,
  NEXUS_SIZE_SURFACE,
  NEXUS_SIZE_CONFIGURATION,
  NEXUS_SIZE_FORMAT,
  NEXUS_SIZE_WINDOW,
  NEXUS_SIZE_WINDOW_SHAPE,
  NEXUS_SIZE_DISPLAY,
  NEXUS_SIZE_VIDEO_DECODER,
  NEXUS_SIZE_SOUND_SPEED,
  NEXUS_SIZE_SOUND_OUTPUT,
  NEXUS_SIZE_CEC,
  NEXUS_SIZE_RECPUMP,
  NEXUS_SIZE_PARSER_BAND,
  NEXUS_SIZE_COUNT,
};

int nexus_size_fits(enum nexus_size size, void *handle);
size_t nexus_size_bytes(enum nexus_size size, void *handle);
const char *nexus_size_name(enum nexus_size size);

#endif
