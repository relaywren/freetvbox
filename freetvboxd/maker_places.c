#include <string.h>
#include "maker_places.h"

#define WITNESS_LIMIT 2
#define WORD_BYTES 4
#define MPEG_ROOM 4096
#define EVENT_FUNCTION "yhw_input_getEvent"
#define EVENT_WORDS 5
#define COUNT_OF(list) (sizeof(list) / sizeof(list)[0])
#define ALL_OF(list) list, COUNT_OF(list)
#define IN 4
#define HALF 2
#define OUT (4 | MAKER_STORE)
#define ITEM (4 | MAKER_INDEXED)
#define HALF_ITEM (2 | MAKER_INDEXED)
#define HANDLE 0xffffffffu
#define ANY 0xfffffffeu
#define LOWEST_HANDLE 0x10000u
#define ITEM_OUT (4 | MAKER_STORE | MAKER_INDEXED)

enum witness_name {
  NO_WITNESS,
  LAYER_MEMORY,
  HD_BUFFERS,
  SD_BUFFERS,
  SCREEN_SIZE,
  DECODE_PLACES,
  HDMI_MODE,
  SPDIF_MODE,
  HDMI_CODEC,
  AUDIO_OUTPUTS,
  HDCP_MODE,
  CHANNEL_FACTS,
  THREE_D,
  DECODER_CLOSE,
  BOARD_END,
  CHANNEL_CLOSE,
  DISPLAY_HANDLE,
  WINDOW_HANDLE,
  VIDEO_HANDLE,
  AUDIO_HANDLE,
  WITNESS_COUNT,
};

struct witness {
  const char *function;
  const struct maker_access *accesses;
  int count;
};

struct sighting {
  enum witness_name witness;
  int index;
};

struct place_facts {
  const char *name;
  int usual;
  uint32_t highest;
  struct sighting sightings[WITNESS_LIMIT];
};

static const struct maker_access layer_memory[] = {
  {436, IN}, {420, ITEM}, {440, IN}, {428, ITEM}, {444, IN}, {0, IN}, {444, IN},
};
static const struct maker_access hd_buffers[] = {
  {420, IN}, {228, IN}, {420, IN}, {228, IN}, {228, IN}, {436, IN}, {228, IN}, {420, ITEM},
};
static const struct maker_access sd_buffers[] = {
  {428, IN}, {68, IN}, {68, IN}, {428, OUT}, {432, IN}, {432, OUT}, {232, IN}, {68, IN}, {68, IN},
  {428, ITEM_OUT}, {424, ITEM}, {424, ITEM_OUT}, {428, IN}, {232, IN}, {232, IN}, {440, IN},
  {232, IN}, {428, ITEM},
};
static const struct maker_access screen_size[] = {{420, IN}, {144, IN}};
static const struct maker_access decode_places[] = {
  {460, IN}, {256, IN}, {452, IN}, {260, IN}, {456, IN}, {264, IN},
};
static const struct maker_access hdmi_mode[] = {{92, IN}};
static const struct maker_access spdif_mode[] = {{20, IN}};
static const struct maker_access hdmi_codec[] = {
  {92, IN}, {148, IN}, {156, IN}, {216, IN}, {156, IN}, {216, IN}, {148, IN},
};
static const struct maker_access audio_outputs[] = {
  {112, IN}, {20, IN}, {120, IN}, {116, IN}, {156, IN},
};
static const struct maker_access hdcp_mode[] = {{76, IN}};
static const struct maker_access channel_facts[] = {
  {468, IN}, {4168, IN}, {4172, IN}, {4, HALF_ITEM}, {472, HALF}, {524, HALF}, {1912, HALF},
  {472, HALF}, {476, HALF}, {492, IN}, {472, HALF}, {524, HALF}, {528, HALF}, {592, IN},
};
static const struct maker_access three_d[] = {
  {0, IN}, {99904, IN}, {99904, IN}, {99904, IN}, {99908, IN}, {99904, IN}, {99908, IN},
  {99904, IN}, {99908, IN}, {100076, IN}, {100076, IN},
};
static const struct maker_access decoder_close[] = {
  {256, IN}, {99904, IN}, {256, IN}, {236, IN}, {240, IN}, {256, IN}, {256, IN}, {256, IN},
  {256, OUT},
};
static const struct maker_access board_end[] = {
  {460, IN}, {252, IN}, {248, IN}, {232, IN}, {240, IN}, {232, IN}, {236, IN}, {228, IN},
};
static const struct maker_access channel_close[] = {
  {472, HALF}, {3624, IN}, {524, HALF}, {252, IN}, {252, IN}, {284, IN}, {348, IN},
};
static const struct maker_access display_handle[] = {{228, IN}};
static const struct maker_access window_handle[] = {{236, IN}};
static const struct maker_access video_handle[] = {{256, IN}};
static const struct maker_access audio_handle[] = {{260, IN}};

static const struct witness witnesses[WITNESS_COUNT] = {
  [LAYER_MEMORY] = {"ygp_layer_getMemory", ALL_OF(layer_memory)},
  [HD_BUFFERS] = {"ygp_layer_recreate_framebuffer", ALL_OF(hd_buffers)},
  [SD_BUFFERS] = {"ygp_layer_recreate_framebuffer_sd", ALL_OF(sd_buffers)},
  [SCREEN_SIZE] = {"ygp_layer_setScreenSize", ALL_OF(screen_size)},
  [DECODE_PLACES] = {"ys_get_decode_status_pts", ALL_OF(decode_places)},
  [HDMI_MODE] = {"yhw_aout_getHDMIAudioMode", ALL_OF(hdmi_mode)},
  [SPDIF_MODE] = {"yhw_aout_getSpdifOutputMode", ALL_OF(spdif_mode)},
  [HDMI_CODEC] = {"ys_get_hdmi_preferred_audio_mode_by_codec", ALL_OF(hdmi_codec)},
  [AUDIO_OUTPUTS] = {"ys_get_audio_output_status", ALL_OF(audio_outputs)},
  [HDCP_MODE] = {"ys_get_hdcp_mode", ALL_OF(hdcp_mode)},
  [CHANNEL_FACTS] = {"ys_set_mpeg_info", ALL_OF(channel_facts)},
  [THREE_D] = {"yhw_vout_setVideo3DFormat", ALL_OF(three_d)},
  [DECODER_CLOSE] = {"ymm_decoder_videoDecoderClose", ALL_OF(decoder_close)},
  [BOARD_END] = {"ys_uninit", ALL_OF(board_end)},
  [CHANNEL_CLOSE] = {"ys_dvb_play_closepidchannel", ALL_OF(channel_close)},
  [DISPLAY_HANDLE] = {"yhw_vout_getHybroadNexusDisplayHandle", ALL_OF(display_handle)},
  [WINDOW_HANDLE] = {"yhw_vout_getHybroadNexusWindowHandle", ALL_OF(window_handle)},
  [VIDEO_HANDLE] = {"yhw_vout_getHybroadNexusVideoDecoder", ALL_OF(video_handle)},
  [AUDIO_HANDLE] = {"yhw_vout_getHybroadNexusAudioDecoder", ALL_OF(audio_handle)},
};

static const struct place_facts facts[MAKER_PLACE_COUNT] = {
  [MAKER_SPDIF_MODE] = {"spdif_mode", 20, 3, {{SPDIF_MODE, 0}, {AUDIO_OUTPUTS, 1}}},
  [MAKER_HDMI_AUDIO_MODE] = {"hdmi_audio_mode", 92, 2, {{HDMI_MODE, 0}, {HDMI_CODEC, 0}}},
  [MAKER_BUFFER_COUNT] = {"buffer_count", 68, 3, {{SD_BUFFERS, 1}}},
  [MAKER_HDCP_MODE] = {"hdcp_mode", 76, 1, {{HDCP_MODE, 0}}},
  [MAKER_SPDIF_OFF] = {"spdif_off", 112, 1, {{AUDIO_OUTPUTS, 0}}},
  [MAKER_ANALOG_OFF] = {"analog_off", 116, 1, {{AUDIO_OUTPUTS, 3}}},
  [MAKER_HDMI_OFF] = {"hdmi_off", 120, 1, {{AUDIO_OUTPUTS, 2}}},
  [MAKER_GRAPHIC_MODE] = {"graphic_mode", 144, 6, {{SCREEN_SIZE, 1}}},
  [MAKER_AC3_LICENCE] = {"ac3_licence", 148, 1, {{HDMI_CODEC, 1}}},
  [MAKER_DDP_LICENCE] = {"ddp_licence", 216, 1, {{HDMI_CODEC, 3}}},
  [MAKER_DISPLAY] = {"display", 228, HANDLE, {{DISPLAY_HANDLE, 0}, {HD_BUFFERS, 1}}},
  [MAKER_SD_DISPLAY] = {"sd_display", 232, HANDLE, {{SD_BUFFERS, 6}, {BOARD_END, 3}}},
  [MAKER_WINDOW] = {"window", 236, HANDLE, {{WINDOW_HANDLE, 0}, {BOARD_END, 6}}},
  [MAKER_CLOCK] = {"clock", 252, HANDLE, {{BOARD_END, 1}, {CHANNEL_CLOSE, 3}}},
  [MAKER_VIDEO_DECODER] = {"video_decoder", 256, HANDLE, {{VIDEO_HANDLE, 0}, {DECODE_PLACES, 1}}},
  [MAKER_AUDIO_DECODER] = {"audio_decoder", 260, HANDLE, {{AUDIO_HANDLE, 0}, {DECODE_PLACES, 3}}},
  [MAKER_PASSTHROUGH_DECODER] = {"passthrough_decoder", 264, HANDLE, {{DECODE_PLACES, 5}}},
  [MAKER_HD_FRAMEBUFFERS] = {"hd_framebuffers", 420, HANDLE, {{LAYER_MEMORY, 1}, {HD_BUFFERS, 0}}},
  [MAKER_SD_FRAMEBUFFERS] = {"sd_framebuffers", 428, HANDLE, {{LAYER_MEMORY, 3}, {SD_BUFFERS, 0}}},
  [MAKER_HD_FRAMEBUFFER_INDEX] = {"hd_framebuffer_index", 436, 2,
    {{LAYER_MEMORY, 0}, {HD_BUFFERS, 5}}},
  [MAKER_GRAPHICS] = {"graphics", 444, HANDLE, {{LAYER_MEMORY, 4}}},
  [MAKER_PCM_ACTIVE] = {"pcm_active", 452, 1, {{DECODE_PLACES, 2}}},
  [MAKER_PASSTHROUGH_ACTIVE] = {"passthrough_active", 456, 1, {{DECODE_PLACES, 4}}},
  [MAKER_MPEG_INFO] = {"mpeg_info", 468, ANY, {{CHANNEL_FACTS, 0}}},
  [MAKER_VIDEO_COUNT] = {"video_count", 472, ANY, {{CHANNEL_FACTS, 4}, {CHANNEL_CLOSE, 0}}},
  [MAKER_VIDEO_PID] = {"video_pid", 476, ANY, {{CHANNEL_FACTS, 8}}},
  [MAKER_VIDEO_CODEC] = {"video_codec", 492, ANY, {{CHANNEL_FACTS, 9}}},
  [MAKER_AUDIO_COUNT] = {"audio_count", 524, ANY, {{CHANNEL_FACTS, 5}, {CHANNEL_CLOSE, 2}}},
  [MAKER_AUDIO_PID] = {"audio_pid", 528, ANY, {{CHANNEL_FACTS, 12}}},
  [MAKER_AUDIO_CODEC] = {"audio_codec", 592, ANY, {{CHANNEL_FACTS, 13}}},
  [MAKER_PCR_PID] = {"pcr_pid", 1912, ANY, {{CHANNEL_FACTS, 6}}},
  [MAKER_EXTRA_WINDOW] = {"extra_window", 99904, HANDLE, {{THREE_D, 1}, {DECODER_CLOSE, 1}}},
  [MAKER_EXTRA_SD_WINDOW] = {"extra_sd_window", 99908, HANDLE, {{THREE_D, 4}}},
};

static int same_shape(const struct witness *witness, const struct maker_reading *reading);
static int order_of(uint32_t left, uint32_t right);
static struct maker_finding judge(enum maker_place place, const struct maker_reading *readings,
  const int *readable);
static struct maker_mpeg_layout mpeg_layout(const struct maker_places *places, uint32_t copied);
static int mpeg_fits(const struct maker_mpeg_layout *layout);
static struct maker_event_layout event_layout(const struct maker_image *image);

void maker_places_read(const struct maker_image *image, struct maker_places *places) {
  static struct maker_reading readings[WITNESS_COUNT];
  int readable[WITNESS_COUNT] = {0};
  memset(places, 0, sizeof *places);
  memset(readings, 0, sizeof readings);
  for (int i = NO_WITNESS + 1; i < WITNESS_COUNT; i++) {
    const int count = maker_code_read(image, witnesses[i].function, &readings[i]);
    readable[i] = count == witnesses[i].count && same_shape(&witnesses[i], &readings[i]);
  }
  for (int i = 0; i < MAKER_PLACE_COUNT; i++) {
    places->found[i] = judge((enum maker_place)i, readings, readable);
  }
  places->decoder_places_read = readable[DECODE_PLACES];
  places->event = event_layout(image);
  places->mpeg = mpeg_layout(places, readings[CHANNEL_FACTS].copied_bytes);
}

const char *maker_places_mismatch(const struct maker_places *places) {
  return places->mpeg.is_too_short ? "channel_facts_too_short" : NULL;
}

const char *maker_place_name(enum maker_place place) {
  return facts[place].name;
}

int maker_place_offset_in(const struct maker_places *places, enum maker_place place,
  uint32_t settop_size) {
  const struct maker_finding *found = &places->found[place];
  if (found->state == MAKER_LOST) return -1;
  const int offset = found->state == MAKER_UNSURE ? facts[place].usual : found->offset;
  return (uint32_t)offset + WORD_BYTES <= settop_size ? offset : -1;
}

int maker_place_holds(const struct maker_places *places, enum maker_place place, uint32_t word) {
  const uint32_t highest = facts[place].highest;
  const enum maker_state state = places->found[place].state;
  if (highest == ANY || state == MAKER_CONFIRMED) return 1;
  if (highest != HANDLE) return state != MAKER_MOVED || word <= highest;
  return state == MAKER_MOVED || !word || (word >= LOWEST_HANDLE && !(word & 3));
}

int maker_place_usual(enum maker_place place) {
  return facts[place].usual;
}

const char *maker_state_name(enum maker_state state) {
  static const char *const names[] = {"unsure", "confirmed", "moved", "lost"};
  return names[state];
}

static int same_shape(const struct witness *witness, const struct maker_reading *reading) {
  for (int i = 0; i < witness->count; i++) {
    if (witness->accesses[i].kind != reading->accesses[i].kind) return 0;
    for (int j = 0; j < i; j++) {
      const int usual = order_of(witness->accesses[i].offset, witness->accesses[j].offset);
      if (usual != order_of(reading->accesses[i].offset, reading->accesses[j].offset)) return 0;
    }
  }
  return 1;
}

static int order_of(uint32_t left, uint32_t right) {
  return (left > right) - (left < right);
}

static struct maker_finding judge(enum maker_place place, const struct maker_reading *readings,
  const int *readable) {
  const int usual = facts[place].usual;
  int offset = -1;
  int answers = 0;
  int says_usual = 0;
  for (int i = 0; i < WITNESS_LIMIT; i++) {
    const struct sighting sighting = facts[place].sightings[i];
    if (sighting.witness == NO_WITNESS || !readable[sighting.witness]) continue;
    const int seen = (int)readings[sighting.witness].accesses[sighting.index].offset;
    says_usual |= seen == usual;
    answers += seen != offset;
    offset = seen;
  }
  if (!answers) return (struct maker_finding){MAKER_UNSURE, usual};
  if (answers > 1) return (struct maker_finding){says_usual ? MAKER_UNSURE : MAKER_LOST, usual};
  return (struct maker_finding){says_usual ? MAKER_CONFIRMED : MAKER_MOVED, offset};
}

static struct maker_mpeg_layout mpeg_layout(const struct maker_places *places, uint32_t copied) {
  int offsets[MAKER_PLACE_COUNT] = {0};
  int is_sure = 1;
  int has_moved = 0;
  for (int i = MAKER_MPEG_INFO; i <= MAKER_PCR_PID; i++) {
    const enum maker_state state = places->found[i].state;
    if (state == MAKER_UNSURE || state == MAKER_LOST) is_sure = 0;
  }
  const int base = is_sure ? places->found[MAKER_MPEG_INFO].offset : facts[MAKER_MPEG_INFO].usual;
  for (int i = MAKER_MPEG_INFO; i <= MAKER_PCR_PID; i++) {
    offsets[i] = (is_sure ? places->found[i].offset : facts[i].usual) - base;
    if (offsets[i] != facts[i].usual - facts[MAKER_MPEG_INFO].usual) has_moved = 1;
  }
  struct maker_mpeg_layout layout = {
    .copied_bytes = (int)copied,
    .video_count = offsets[MAKER_VIDEO_COUNT],
    .video_pid = offsets[MAKER_VIDEO_PID],
    .video_codec = offsets[MAKER_VIDEO_CODEC],
    .audio_count = offsets[MAKER_AUDIO_COUNT],
    .audio_pid = offsets[MAKER_AUDIO_PID],
    .audio_codec = offsets[MAKER_AUDIO_CODEC],
    .pcr_pid = offsets[MAKER_PCR_PID],
  };
  layout.state = !is_sure ? MAKER_UNSURE : has_moved ? MAKER_MOVED : MAKER_CONFIRMED;
  layout.names_fit = !has_moved;
  layout.is_too_short = is_sure && copied > 0 && !mpeg_fits(&layout);
  return layout;
}

static int mpeg_fits(const struct maker_mpeg_layout *layout) {
  const int ends[] = {layout->video_count, layout->video_pid, layout->video_codec,
    layout->audio_count, layout->audio_pid, layout->audio_codec, layout->pcr_pid};
  for (size_t i = 0; i < COUNT_OF(ends); i++) {
    if (ends[i] < 0 || ends[i] + WORD_BYTES > MPEG_ROOM) return 0;
    if (ends[i] + HALF > layout->copied_bytes) return 0;
  }
  return 1;
}

static struct maker_event_layout event_layout(const struct maker_image *image) {
  static const uint32_t usual[EVENT_WORDS] = {0, 8, 12, 16, 4};
  static struct maker_reading reading;
  struct maker_event_layout layout = {MAKER_UNSURE, 2, 3, 4};
  const int read = maker_code_read(image, EVENT_FUNCTION, &reading) >= 0;
  if (!read || reading.answer_count != EVENT_WORDS) return layout;
  int differ = 0;
  for (int i = 0; i < EVENT_WORDS; i++) {
    const uint32_t at = reading.answers[i];
    if ((at & 3) || at / WORD_BYTES >= MAKER_EVENT_ROOM) return layout;
    for (int j = 0; j < i; j++) {
      if (order_of(usual[i], usual[j]) != order_of(at, reading.answers[j])) return layout;
    }
    differ += at != usual[i];
  }
  return (struct maker_event_layout){differ ? MAKER_MOVED : MAKER_CONFIRMED,
    (int)reading.answers[1] / WORD_BYTES, (int)reading.answers[2] / WORD_BYTES,
    (int)reading.answers[3] / WORD_BYTES};
}
