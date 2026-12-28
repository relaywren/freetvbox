#include <stdint.h>
#include <stdio.h>
#include "nexus_sizes.h"
#include "struct_size.h"

#define NOT_READ 0
#define FITS 1
#define DIFFERS 2
#define FIRST_ITEM 0

void NEXUS_PidChannel_GetDefaultSettings(void *settings);
void NEXUS_StcChannel_GetDefaultSettings(unsigned index, void *settings);
void NEXUS_VideoDecoder_GetDefaultStartSettings(void *settings);
void NEXUS_VideoDecoder_GetDefaultOpenMosaicSettings(void *settings);
void NEXUS_AudioDecoder_GetDefaultStartSettings(void *settings);
void NEXUS_Surface_GetDefaultCreateSettings(void *settings);
void NEXUS_Platform_GetConfiguration(void *configuration);
void NEXUS_VideoFormat_GetInfo(uint32_t format, void *info);
void NEXUS_VideoWindow_GetSettings(void *window, void *settings);
void NEXUS_VideoWindow_GetAfdSettings(void *window, void *settings);
void NEXUS_Display_GetSettings(void *display, void *settings);
void NEXUS_VideoDecoder_GetSettings(void *decoder, void *settings);
void NEXUS_AudioDecoder_GetTrickState(void *decoder, void *state);
int NEXUS_AudioOutput_GetSettings(void *output, void *settings);
void NEXUS_Cec_GetSettings(void *cec, void *settings);
void NEXUS_Recpump_GetSettings(void *pump, void *settings);
void NEXUS_ParserBand_GetSettings(uint32_t parser_band, void *settings);

struct size_facts {
  const char *name;
  size_t usual;
  size_t needed;
  struct_fill_fn fill;
  int needs_handle;
};

static int states[NEXUS_SIZE_COUNT];
static size_t measured[NEXUS_SIZE_COUNT];

static void fill_pid_channel(void *handle, void *bytes);
static void fill_clock(void *handle, void *bytes);
static void fill_video_start(void *handle, void *bytes);
static void fill_mosaic_open(void *handle, void *bytes);
static void fill_audio_start(void *handle, void *bytes);
static void fill_surface(void *handle, void *bytes);
static void fill_configuration(void *handle, void *bytes);
static void fill_format(void *handle, void *bytes);
static void fill_sound_output(void *handle, void *bytes);
static void fill_parser_band(void *handle, void *bytes);

static const struct size_facts facts[NEXUS_SIZE_COUNT] = {
  [NEXUS_SIZE_PID_CHANNEL] = {"pid_channel", 32, 8, fill_pid_channel, 0},
  [NEXUS_SIZE_CLOCK] = {"clock", 60, 38, fill_clock, 0},
  [NEXUS_SIZE_VIDEO_START] = {"video_start", 64, 16, fill_video_start, 0},
  [NEXUS_SIZE_MOSAIC_OPEN] = {"mosaic_open", 40, 40, fill_mosaic_open, 0},
  [NEXUS_SIZE_AUDIO_START] = {"audio_start", 36, 12, fill_audio_start, 0},
  [NEXUS_SIZE_SURFACE] = {"surface", 52, 48, fill_surface, 0},
  [NEXUS_SIZE_CONFIGURATION] = {"configuration", 392, 264, fill_configuration, 0},
  [NEXUS_SIZE_FORMAT] = {"format", 56, 16, fill_format, 0},
  [NEXUS_SIZE_WINDOW] = {"window", 172, 52, NEXUS_VideoWindow_GetSettings, 1},
  [NEXUS_SIZE_WINDOW_SHAPE] = {"window_shape", 12, 12, NEXUS_VideoWindow_GetAfdSettings, 1},
  [NEXUS_SIZE_DISPLAY] = {"display", 80, 20, NEXUS_Display_GetSettings, 1},
  [NEXUS_SIZE_VIDEO_DECODER] = {"video_decoder", 216, 12, NEXUS_VideoDecoder_GetSettings, 1},
  [NEXUS_SIZE_SOUND_SPEED] = {"sound_speed", 12, 12, NEXUS_AudioDecoder_GetTrickState, 1},
  [NEXUS_SIZE_SOUND_OUTPUT] = {"sound_output", 44, 44, fill_sound_output, 1},
  [NEXUS_SIZE_CEC] = {"cec", 52, 48, NEXUS_Cec_GetSettings, 1},
  [NEXUS_SIZE_RECPUMP] = {"recpump", 148, 56, NEXUS_Recpump_GetSettings, 1},
  [NEXUS_SIZE_PARSER_BAND] = {"parser_band", 80, 76, fill_parser_band, 1},
};

int nexus_size_fits(enum nexus_size size, void *handle) {
  const int known = __atomic_load_n(&states[size], __ATOMIC_ACQUIRE);
  if (known != NOT_READ) return known == FITS;
  if (facts[size].needs_handle && !handle) return 0;
  const size_t bytes = struct_size_written(facts[size].fill, handle);
  const int fits = !bytes || (bytes >= facts[size].needed && bytes <= NEXUS_SIZE_ROOM);
  __atomic_store_n(&measured[size], bytes, __ATOMIC_RELEASE);
  if (__atomic_exchange_n(&states[size], fits ? FITS : DIFFERS, __ATOMIC_ACQ_REL) == NOT_READ) {
    printf("FREETVBOXD MAKER_SIZE NAME=%s BYTES=%u USUAL=%u FITS=%d\n", facts[size].name,
      (unsigned)bytes, (unsigned)facts[size].usual, fits);
  }
  return fits;
}

size_t nexus_size_bytes(enum nexus_size size, void *handle) {
  if (!nexus_size_fits(size, handle)) return 0;
  const size_t bytes = __atomic_load_n(&measured[size], __ATOMIC_ACQUIRE);
  return bytes ? bytes : facts[size].usual;
}

const char *nexus_size_name(enum nexus_size size) {
  return facts[size].name;
}

static void fill_pid_channel(void *handle, void *bytes) {
  (void)handle;
  NEXUS_PidChannel_GetDefaultSettings(bytes);
}

static void fill_clock(void *handle, void *bytes) {
  (void)handle;
  NEXUS_StcChannel_GetDefaultSettings(FIRST_ITEM, bytes);
}

static void fill_video_start(void *handle, void *bytes) {
  (void)handle;
  NEXUS_VideoDecoder_GetDefaultStartSettings(bytes);
}

static void fill_mosaic_open(void *handle, void *bytes) {
  (void)handle;
  NEXUS_VideoDecoder_GetDefaultOpenMosaicSettings(bytes);
}

static void fill_audio_start(void *handle, void *bytes) {
  (void)handle;
  NEXUS_AudioDecoder_GetDefaultStartSettings(bytes);
}

static void fill_surface(void *handle, void *bytes) {
  (void)handle;
  NEXUS_Surface_GetDefaultCreateSettings(bytes);
}

static void fill_configuration(void *handle, void *bytes) {
  (void)handle;
  NEXUS_Platform_GetConfiguration(bytes);
}

static void fill_format(void *handle, void *bytes) {
  (void)handle;
  NEXUS_VideoFormat_GetInfo(FIRST_ITEM, bytes);
}

static void fill_sound_output(void *handle, void *bytes) {
  NEXUS_AudioOutput_GetSettings(handle, bytes);
}

static void fill_parser_band(void *handle, void *bytes) {
  NEXUS_ParserBand_GetSettings((uint32_t)(uintptr_t)handle, bytes);
}
