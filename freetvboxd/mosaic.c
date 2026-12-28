#define _GNU_SOURCE
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "maker_library.h"
#include "mosaic.h"
#include "video_capture.h"
#include "volume.h"

typedef uint32_t word;

int ymm_decoder_videoDecoderClose(int index);
int ymm_decoder_videoDecoderOpen(int index);
int ys_changeto_brcm_videocodec(int codec);
int ys_changeto_brcm_audiocodec(int codec);
int ys_set_audio_output(void);
int ys_set_audio_all_change(void);
int NEXUS_AudioDecoder_GetStatus(void *decoder, void *status);
int NEXUS_VideoDecoder_GetStatus(void *decoder, void *status);
int NEXUS_VideoDecoder_GetStreamInformation(void *decoder, void *stream_information);
int ys_set_mpeg_info(void *mpeg_info);
int ys_get_decoder_start(void);
int ys_gpio78_mute_control(int mute);
int yhw_vout_setOutputStatus(int output, int enabled);
int yhw_aout_getMute(int *muted);
int yhw_aout_getVolume(int *level);
void NEXUS_VideoDecoder_GetDefaultOpenMosaicSettings(void *settings);
void *NEXUS_VideoDecoder_OpenMosaic(unsigned parent_index, unsigned index, const void *settings);
void *NEXUS_VideoWindow_OpenMosaic(void *parent_window, unsigned index);
void *NEXUS_VideoDecoder_GetConnector(void *decoder);
int NEXUS_VideoWindow_AddInput(void *window, void *input);
int NEXUS_VideoWindow_RemoveInput(void *window, void *input);
void NEXUS_VideoWindow_GetSettings(void *window, void *settings);
int NEXUS_VideoWindow_SetSettings(void *window, const void *settings);
void NEXUS_VideoWindow_Close(void *window);
void NEXUS_VideoInput_Shutdown(void *input);
void NEXUS_VideoDecoder_Close(void *decoder);
void NEXUS_VideoDecoder_GetDefaultStartSettings(void *settings);
int NEXUS_VideoDecoder_Start(void *decoder, const void *settings);
void NEXUS_VideoDecoder_Stop(void *decoder);
void NEXUS_PidChannel_GetDefaultSettings(void *settings);
void *NEXUS_PidChannel_Open(unsigned parser_band, unsigned pid, const void *settings);
void NEXUS_PidChannel_Close(void *pid_channel);
void NEXUS_Display_GetSettings(void *display, void *settings);
void NEXUS_VideoFormat_GetInfo(word format, void *info);
void NEXUS_StcChannel_GetDefaultSettings(unsigned index, void *settings);
void *NEXUS_StcChannel_Open(unsigned index, const void *settings);
void NEXUS_StcChannel_GetSettings(void *stc_channel, void *settings);
int NEXUS_StcChannel_SetSettings(void *stc_channel, const void *settings);
void NEXUS_StcChannel_Close(void *stc_channel);
void NEXUS_AudioDecoder_GetDefaultStartSettings(void *settings);
int NEXUS_AudioDecoder_Start(void *decoder, const void *settings);
int NEXUS_DisplayModule_SetUpdateMode(word mode);
void NEXUS_AudioDecoder_Stop(void *decoder);

#define MPEG_INFO_ROOM 8192
#define VOUT_AUDIO_A 5
#define VOUT_AUDIO_B 2
#define AUDIO_STATUS_STARTED 0
#define AUDIO_STATUS_CODEC 4
#define MAIN_DECODER_INDEX 0
#define MOSAIC_PARENT_DECODER 0
#define OPAQUE_BYTES 1024
#define OPEN_MAX_WIDTH 0x20
#define OPEN_MAX_HEIGHT 0x24
#define START_PID_CHANNEL 0x0
#define START_CODEC 0x8
#define START_STC_CHANNEL 0xc
#define AUDIO_START_PID_CHANNEL 0x0
#define AUDIO_START_CODEC 0x4
#define AUDIO_START_STC_CHANNEL 0x8
#define STC_INDEX_BASE 2
#define STC_TIMEBASE 0x0
#define STC_MODE 0x4
#define STC_AUTO_TIMEBASE 0x8
#define STC_OPEN_MODE 0xc
#define STC_PCR_CHANNEL 0x18
#define STC_PCR_OFFSET_THRESHOLD 0x1c
#define STC_PCR_MAX_ERROR 0x20
#define STC_PCR_NO_TIMESTAMP_FIX 0x24
#define STC_PCR_NO_JITTER_FIX 0x25
#define STC_MODE_PCR 0
#define PCR_OFFSET_THRESHOLD 8
#define PCR_MAX_ERROR 0xff
#define PID_CHANNEL_INDEX 0x4
#define PID_CHANNEL_ANY 0xfffffffeU
#define WINDOW_POSITION 0x0
#define WINDOW_VISIBLE 0x28
#define WINDOW_ZORDER 0x2c
#define DISPLAY_FORMAT 0xc
#define FORMAT_WIDTH 0x8
#define FORMAT_HEIGHT 0xc
#define NO_TILE (-1)
#define DISPLAY_UPDATE_AUTO 0
#define DISPLAY_UPDATE_MANUAL 1
#define VIDEO_STATUS_WORDS 1024
#define VIDEO_STATUS_PTS 19

struct tile {
  struct mosaic_tile_spec spec;
  struct pip_rect rect;
  int zorder;
  void *decoder;
  void *window;
  void *connector;
  void *pid_channel;
  void *pcr_channel;
  void *stc_channel;
  int input_added;
  int started;
};

static struct tile tiles[PIP_PICTURES];
static pthread_mutex_t decoders_lock = PTHREAD_MUTEX_INITIALIZER;
static void *parent_window;
static int main_closed;
static int opened;
static const char *failed_at;
static void *audio_channel;
static int audio_started;
static int passthrough_started;
static int sound_tile = NO_TILE;

static struct picture_facts decoder_picture(void *decoder);
static int check_parents(void);
static int close_main_decoder(void);
static int open_decoder(int index);
static int open_window(int index, const struct mosaic_place *place);
static int place_window(int index, const struct mosaic_place *place);
static int start_tile(int index);
static int open_stc(int index);
static void stop_tile(int index);
static void close_tile(int index);
static void *open_pid_channel(word band, unsigned pid);
static void wire_sound_for(const struct tile *tile);
static int start_sound(const uint8_t *settings);
static void show_tiles_in_capture(void);
static void log_output_level(const char *when);
static void stop_every_audio_decoder(void);
static int audio_decoder_running(void *decoder, word *codec);
static void log_audio_state(const char *when);
static void hide_tiles_from_capture(void);
static int fail(const char *where);
static word read_word(const uint8_t *bytes, int offset);
static void put_word(uint8_t *bytes, int offset, word value);
static void put_half(uint8_t *bytes, int offset, uint16_t value);
static void step(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *format, ...) __attribute__((format(printf, 1, 2)));

int mosaic_display_size(int *width, int *height) {
  void *display = maker_handle(MAKER_DISPLAY);
  if (!display) return 1;
  _Alignas(8) uint8_t settings[OPAQUE_BYTES] = {0};
  _Alignas(8) uint8_t info[OPAQUE_BYTES] = {0};
  NEXUS_Display_GetSettings(display, settings);
  NEXUS_VideoFormat_GetInfo(read_word(settings, DISPLAY_FORMAT), info);
  *width = (int)read_word(info, FORMAT_WIDTH);
  *height = (int)read_word(info, FORMAT_HEIGHT);
  return *width > 0 && *height > 0 ? 0 : 2;
}

int mosaic_open(const struct mosaic_tile_spec specs[PIP_PICTURES],
  const struct mosaic_place places[PIP_PICTURES]) {
  failed_at = NULL;
  if (opened) return fail("already_open");
  memset(tiles, 0, sizeof tiles);
  for (int i = 0; i < PIP_PICTURES; i++) tiles[i].spec = specs[i];
  int ready = check_parents() && close_main_decoder();
  for (int i = 0; ready && i < PIP_PICTURES; i++) ready = open_decoder(i);
  for (int i = 0; ready && i < PIP_PICTURES; i++) ready = open_window(i, &places[i]);
  for (int i = 0; ready && i < PIP_PICTURES; i++) ready = start_tile(i);
  opened = 1;
  if (!ready) {
    say("PIP MOSAIC OPEN REFUSED_AT=%s", failed_at);
    mosaic_tear_down();
    mosaic_restore_main_decoder();
    return 1;
  }
  show_tiles_in_capture();
  say("PIP MOSAIC OPEN SIZES=%dx%d,%dx%d", specs[0].size.width, specs[0].size.height,
    specs[1].size.width, specs[1].size.height);
  return 0;
}

int mosaic_restart_tile(int tile, const struct mosaic_tile_spec *spec) {
  failed_at = NULL;
  if (!opened || tile < 0 || tile >= PIP_PICTURES) return fail("not_open");
  if (!pip_size_holds(tiles[tile].spec.size, spec->size)) return fail("size_too_small");
  hide_tiles_from_capture();
  if (sound_tile == tile) mosaic_silence();
  stop_tile(tile);
  const struct pip_size size = tiles[tile].spec.size;
  tiles[tile].spec = *spec;
  tiles[tile].spec.size = size;
  const int started = start_tile(tile);
  say("PIP MOSAIC RESTART TILE=%d BAND=%u VIDEO=%u STARTED=%d", tile, spec->band, spec->video_pid,
    started);
  if (!started) return 1;
  show_tiles_in_capture();
  return 0;
}

int mosaic_move(const struct mosaic_place places[PIP_PICTURES]) {
  failed_at = NULL;
  if (!opened) return fail("not_open");
  const int held = NEXUS_DisplayModule_SetUpdateMode(DISPLAY_UPDATE_MANUAL);
  int placed = 1;
  for (int i = 0; placed && i < PIP_PICTURES; i++) placed = place_window(i, &places[i]);
  const int applied = NEXUS_DisplayModule_SetUpdateMode(DISPLAY_UPDATE_AUTO);
  say("PIP MOVE ONE_UPDATE HOLD_RC=%d APPLY_RC=%d PLACED=%d", held, applied, placed);
  show_tiles_in_capture();
  return placed && !applied ? 0 : 1;
}

int mosaic_sound(int tile) {
  mosaic_silence();
  stop_every_audio_decoder();
  yhw_vout_setOutputStatus(VOUT_AUDIO_A, 1);
  yhw_vout_setOutputStatus(VOUT_AUDIO_B, 1);
  if (!opened || tile < 0 || tile >= PIP_PICTURES) return 1;
  const struct tile *chosen = &tiles[tile];
  void *decoder = maker_handle(MAKER_AUDIO_DECODER);
  if (!chosen->spec.audio_pid || !chosen->spec.audio_codec || !decoder) {
    say("PIP SOUND TILE=%d SKIPPED PID=%u CODEC=%u DECODER=%p", tile, chosen->spec.audio_pid,
      chosen->spec.audio_codec, decoder);
    return 2;
  }
  step("OPEN_AUDIO_CHANNEL TILE=%d", tile);
  audio_channel = open_pid_channel(chosen->spec.band, chosen->spec.audio_pid);
  if (!audio_channel) {
    say("PIP SOUND TILE=%d PID_CHANNEL=none", tile);
    return 3;
  }
  wire_sound_for(chosen);
  _Alignas(8) uint8_t settings[OPAQUE_BYTES] = {0};
  NEXUS_AudioDecoder_GetDefaultStartSettings(settings);
  put_word(settings, AUDIO_START_PID_CHANNEL, (word)(uintptr_t)audio_channel);
  put_word(settings, AUDIO_START_CODEC,
    (word)ys_changeto_brcm_audiocodec((int)chosen->spec.audio_codec));
  put_word(settings, AUDIO_START_STC_CHANNEL, (word)(uintptr_t)chosen->stc_channel);
  const int rc = start_sound(settings);
  sound_tile = rc ? NO_TILE : tile;
  if (rc) mosaic_silence();
  say("PIP SOUND TILE=%d PID=%u RC=%d WIRED_PCM=%u WIRED_PASSTHROUGH=%u PCM=%d PASSTHROUGH=%d",
    tile, chosen->spec.audio_pid, rc, maker_word(MAKER_PCM_ACTIVE),
    maker_word(MAKER_PASSTHROUGH_ACTIVE), audio_started, passthrough_started);
  log_audio_state("AFTER_SWITCH");
  return rc;
}

int mosaic_sound_lost(void) {
  if (!opened || sound_tile == NO_TILE || !audio_started) return 0;
  word codec = 0;
  return !audio_decoder_running(maker_handle(MAKER_AUDIO_DECODER), &codec);
}

void mosaic_silence(void) {
  if (audio_started) NEXUS_AudioDecoder_Stop(maker_handle(MAKER_AUDIO_DECODER));
  if (passthrough_started) NEXUS_AudioDecoder_Stop(maker_handle(MAKER_PASSTHROUGH_DECODER));
  if (audio_channel) NEXUS_PidChannel_Close(audio_channel);
  audio_started = 0;
  passthrough_started = 0;
  audio_channel = NULL;
  sound_tile = NO_TILE;
}

void mosaic_tear_down(void) {
  hide_tiles_from_capture();
  mosaic_silence();
  for (int i = PIP_PICTURES - 1; i >= 0; i--) close_tile(i);
  opened = 0;
}

int mosaic_restore_main_decoder(void) {
  if (maker_handle(MAKER_VIDEO_DECODER)) {
    main_closed = 0;
    return 0;
  }
  if (!main_closed) return 1;
  step("REOPEN_MAIN_DECODER");
  video_capture_hold();
  pthread_mutex_lock(&decoders_lock);
  const int rc = ymm_decoder_videoDecoderOpen(MAIN_DECODER_INDEX);
  const word handle = (word)(uintptr_t)maker_handle(MAKER_VIDEO_DECODER);
  pthread_mutex_unlock(&decoders_lock);
  video_capture_let_go();
  main_closed = !handle;
  say("PIP MAIN_DECODER REOPENED RC=%d HANDLE=%#x%s", rc, handle,
    handle ? "" : " MISSING_REBOOT_NEEDED");
  return handle ? 0 : 2;
}

int mosaic_main_decoder_status(void *status) {
  pthread_mutex_lock(&decoders_lock);
  void *decoder = maker_handle(MAKER_VIDEO_DECODER);
  const int rc = decoder ? NEXUS_VideoDecoder_GetStatus(decoder, status) : -1;
  pthread_mutex_unlock(&decoders_lock);
  return rc;
}

void mosaic_maker_places(uint32_t places[2]) {
  pthread_mutex_lock(&decoders_lock);
  if (maker_handle(MAKER_VIDEO_DECODER)) maker_decoder_places(places);
  pthread_mutex_unlock(&decoders_lock);
}

struct picture_facts mosaic_main_decoder_picture(void) {
  pthread_mutex_lock(&decoders_lock);
  void *decoder = maker_handle(MAKER_VIDEO_DECODER);
  const struct picture_facts facts = decoder ? decoder_picture(decoder) : (struct picture_facts){0};
  pthread_mutex_unlock(&decoders_lock);
  return facts;
}

int mosaic_is_open(void) {
  return opened;
}

uint32_t mosaic_tile_pts(int tile) {
  if (tile < 0 || tile >= PIP_PICTURES) return 0;
  word status[VIDEO_STATUS_WORDS] = {0};
  pthread_mutex_lock(&decoders_lock);
  if (tiles[tile].decoder && tiles[tile].started) {
    NEXUS_VideoDecoder_GetStatus(tiles[tile].decoder, status);
  }
  pthread_mutex_unlock(&decoders_lock);
  return status[VIDEO_STATUS_PTS];
}

enum picture_source mosaic_tile_source(int tile) {
  if (tile < 0 || tile >= PIP_PICTURES) return PICTURE_SOURCE_UNKNOWN;
  struct picture_facts facts = {0};
  pthread_mutex_lock(&decoders_lock);
  if (tiles[tile].decoder && tiles[tile].started) facts = decoder_picture(tiles[tile].decoder);
  pthread_mutex_unlock(&decoders_lock);
  return picture_source_of(&facts);
}

struct pip_size mosaic_tile_size(int tile) {
  if (!opened || tile < 0 || tile >= PIP_PICTURES) return (struct pip_size){0, 0};
  return tiles[tile].spec.size;
}

const char *mosaic_failed_at(void) {
  return failed_at ? failed_at : "";
}

static struct picture_facts decoder_picture(void *decoder) {
  word status[VIDEO_STATUS_WORDS] = {0};
  NEXUS_VideoDecoder_GetStatus(decoder, status);
  struct picture_facts facts = picture_facts_read(status);
  if (!picture_facts_need_sample(&facts)) return facts;
  word stream[VIDEO_STATUS_WORDS] = {0};
  if (!NEXUS_VideoDecoder_GetStreamInformation(decoder, stream)) {
    picture_facts_add_sample(&facts, stream);
  }
  return facts;
}

static int check_parents(void) {
  if (!maker_can(MAKER_PICTURE_IN_PICTURE)) return fail("maker_library");
  parent_window = maker_handle(MAKER_WINDOW);
  if (!parent_window) return fail("no_hd_window");
  if (!maker_handle(MAKER_VIDEO_DECODER)) return fail("no_main_decoder");
  if (maker_word(MAKER_EXTRA_WINDOW) || maker_word(MAKER_EXTRA_SD_WINDOW)) {
    return fail("extra_windows_open");
  }
  return 1;
}

static int close_main_decoder(void) {
  step("CLOSE_MAIN_DECODER");
  video_capture_hold();
  pthread_mutex_lock(&decoders_lock);
  const int rc = ymm_decoder_videoDecoderClose(MAIN_DECODER_INDEX);
  const word left = (word)(uintptr_t)maker_handle(MAKER_VIDEO_DECODER);
  pthread_mutex_unlock(&decoders_lock);
  video_capture_let_go();
  main_closed = !left;
  say("PIP MAIN_DECODER CLOSED RC=%d HANDLE_AFTER=%#x", rc, left);
  return left ? fail("main_decoder_still_open") : 1;
}

static int open_decoder(int index) {
  struct tile *tile = &tiles[index];
  _Alignas(8) uint8_t settings[OPAQUE_BYTES] = {0};
  NEXUS_VideoDecoder_GetDefaultOpenMosaicSettings(settings);
  put_word(settings, OPEN_MAX_WIDTH, (word)tile->spec.size.width);
  put_word(settings, OPEN_MAX_HEIGHT, (word)tile->spec.size.height);
  step("OPEN_MOSAIC_DECODER TILE=%d", index);
  tile->decoder = NEXUS_VideoDecoder_OpenMosaic(MOSAIC_PARENT_DECODER, (unsigned)index, settings);
  say("PIP DECODER TILE=%d SIZE=%dx%d HANDLE=%p", index, tile->spec.size.width,
    tile->spec.size.height, tile->decoder);
  return tile->decoder ? 1 : fail("open_decoder");
}

static int open_window(int index, const struct mosaic_place *place) {
  struct tile *tile = &tiles[index];
  step("OPEN_MOSAIC_WINDOW TILE=%d", index);
  tile->window = NEXUS_VideoWindow_OpenMosaic(parent_window, (unsigned)index);
  if (!tile->window) return fail("open_window");
  tile->connector = NEXUS_VideoDecoder_GetConnector(tile->decoder);
  if (!tile->connector) return fail("connector");
  step("ADD_INPUT TILE=%d", index);
  const int rc = NEXUS_VideoWindow_AddInput(tile->window, tile->connector);
  say("PIP WINDOW TILE=%d HANDLE=%p CONNECTOR=%p ADD_INPUT=%d", index, tile->window,
    tile->connector, rc);
  if (rc) return fail("add_input");
  tile->input_added = 1;
  return place_window(index, place);
}

static int place_window(int index, const struct mosaic_place *place) {
  struct tile *tile = &tiles[index];
  if (!tile->window) return fail("no_window");
  _Alignas(8) uint8_t settings[OPAQUE_BYTES] = {0};
  NEXUS_VideoWindow_GetSettings(tile->window, settings);
  put_half(settings, WINDOW_POSITION, (uint16_t)place->rect.x);
  put_half(settings, WINDOW_POSITION + 2, (uint16_t)place->rect.y);
  put_half(settings, WINDOW_POSITION + 4, (uint16_t)place->rect.width);
  put_half(settings, WINDOW_POSITION + 6, (uint16_t)place->rect.height);
  settings[WINDOW_VISIBLE] = 1;
  put_word(settings, WINDOW_ZORDER, (word)place->zorder);
  step("PLACE_WINDOW TILE=%d", index);
  const int rc = NEXUS_VideoWindow_SetSettings(tile->window, settings);
  say("PIP PLACE TILE=%d RECT=%d,%d %dx%d Z=%d RC=%d", index, place->rect.x, place->rect.y,
    place->rect.width, place->rect.height, place->zorder, rc);
  if (rc) return fail("place_window");
  tile->rect = place->rect;
  tile->zorder = place->zorder;
  return 1;
}

static int start_tile(int index) {
  struct tile *tile = &tiles[index];
  step("OPEN_PID_CHANNEL TILE=%d", index);
  tile->pid_channel = open_pid_channel(tile->spec.band, tile->spec.video_pid);
  if (!tile->pid_channel) return fail("pid_channel");
  if (!open_stc(index)) return 0;
  _Alignas(8) uint8_t start[OPAQUE_BYTES] = {0};
  NEXUS_VideoDecoder_GetDefaultStartSettings(start);
  const int codec = ys_changeto_brcm_videocodec((int)tile->spec.video_codec);
  put_word(start, START_PID_CHANNEL, (word)(uintptr_t)tile->pid_channel);
  put_word(start, START_CODEC, (word)codec);
  put_word(start, START_STC_CHANNEL, (word)(uintptr_t)tile->stc_channel);
  step("START_DECODER TILE=%d", index);
  const int rc = NEXUS_VideoDecoder_Start(tile->decoder, start);
  say("PIP START TILE=%d BAND=%u PID=%u CODEC=%d RC=%d", index, tile->spec.band,
    tile->spec.video_pid, codec, rc);
  if (rc) return fail("start_decoder");
  tile->started = 1;
  return 1;
}

static int open_stc(int index) {
  struct tile *tile = &tiles[index];
  if (!tile->spec.pcr_pid) return fail("no_pcr");
  step("OPEN_PCR_CHANNEL TILE=%d", index);
  tile->pcr_channel = open_pid_channel(tile->spec.band, tile->spec.pcr_pid);
  if (!tile->pcr_channel) return fail("pcr_channel");
  const unsigned stc_index = STC_INDEX_BASE + (unsigned)index;
  _Alignas(8) uint8_t settings[OPAQUE_BYTES] = {0};
  NEXUS_StcChannel_GetDefaultSettings(stc_index, settings);
  put_word(settings, STC_TIMEBASE, 0);
  settings[STC_AUTO_TIMEBASE] = 0;
  put_word(settings, STC_OPEN_MODE, 0);
  step("OPEN_STC TILE=%d", index);
  tile->stc_channel = NEXUS_StcChannel_Open(stc_index, settings);
  if (!tile->stc_channel) return fail("stc_open");
  NEXUS_StcChannel_GetSettings(tile->stc_channel, settings);
  put_word(settings, STC_MODE, STC_MODE_PCR);
  settings[STC_AUTO_TIMEBASE] = 0;
  put_word(settings, STC_PCR_CHANNEL, (word)(uintptr_t)tile->pcr_channel);
  put_word(settings, STC_PCR_OFFSET_THRESHOLD, PCR_OFFSET_THRESHOLD);
  put_word(settings, STC_PCR_MAX_ERROR, PCR_MAX_ERROR);
  settings[STC_PCR_NO_TIMESTAMP_FIX] = 0;
  settings[STC_PCR_NO_JITTER_FIX] = 0;
  step("SET_STC TILE=%d", index);
  const int rc = NEXUS_StcChannel_SetSettings(tile->stc_channel, settings);
  say("PIP STC TILE=%d INDEX=%u HANDLE=%p RC=%d", index, stc_index, tile->stc_channel, rc);
  return rc ? fail("stc_settings") : 1;
}

static void stop_tile(int index) {
  struct tile *tile = &tiles[index];
  step("STOP_TILE TILE=%d", index);
  const int was_started = tile->started;
  pthread_mutex_lock(&decoders_lock);
  tile->started = 0;
  pthread_mutex_unlock(&decoders_lock);
  if (was_started) NEXUS_VideoDecoder_Stop(tile->decoder);
  if (tile->pid_channel) NEXUS_PidChannel_Close(tile->pid_channel);
  if (tile->stc_channel) NEXUS_StcChannel_Close(tile->stc_channel);
  if (tile->pcr_channel) NEXUS_PidChannel_Close(tile->pcr_channel);
  tile->pid_channel = NULL;
  tile->stc_channel = NULL;
  tile->pcr_channel = NULL;
}

static void close_tile(int index) {
  struct tile *tile = &tiles[index];
  stop_tile(index);
  step("CLOSE_TILE TILE=%d", index);
  if (tile->input_added) NEXUS_VideoWindow_RemoveInput(tile->window, tile->connector);
  if (tile->window) NEXUS_VideoWindow_Close(tile->window);
  if (tile->connector) NEXUS_VideoInput_Shutdown(tile->connector);
  say("PIP TORN_DOWN TILE=%d INPUT=%d WINDOW=%d DECODER=%d", index, tile->input_added,
    tile->window != NULL, tile->decoder != NULL);
  pthread_mutex_lock(&decoders_lock);
  if (tile->decoder) NEXUS_VideoDecoder_Close(tile->decoder);
  memset(tile, 0, sizeof *tile);
  pthread_mutex_unlock(&decoders_lock);
}

static void *open_pid_channel(word band, unsigned pid) {
  _Alignas(8) uint8_t settings[OPAQUE_BYTES] = {0};
  NEXUS_PidChannel_GetDefaultSettings(settings);
  put_word(settings, PID_CHANNEL_INDEX, PID_CHANNEL_ANY);
  return NEXUS_PidChannel_Open(band, pid, settings);
}

static void wire_sound_for(const struct tile *tile) {
  static uint8_t mpeg_info[MPEG_INFO_ROOM];
  const struct maker_mpeg_layout *places = &maker_library_read()->places.mpeg;
  memset(mpeg_info, 0, sizeof mpeg_info);
  put_half(mpeg_info, places->video_count, 1);
  put_half(mpeg_info, places->video_pid, tile->spec.video_pid);
  put_word(mpeg_info, places->video_codec, tile->spec.video_codec);
  put_half(mpeg_info, places->audio_count, 1);
  put_half(mpeg_info, places->audio_pid, tile->spec.audio_pid);
  put_word(mpeg_info, places->audio_codec, tile->spec.audio_codec);
  put_half(mpeg_info, places->pcr_pid, tile->spec.pcr_pid);
  step("SET_MPEG_INFO VENDOR_DECODER_START=%d", ys_get_decoder_start());
  ys_set_mpeg_info(mpeg_info);
  step("SET_AUDIO_OUTPUT");
  ys_set_audio_all_change();
  ys_set_audio_output();
}

static int start_sound(const uint8_t *settings) {
  step("START_AUDIO");
  const word passthrough_active = maker_word(MAKER_PASSTHROUGH_ACTIVE);
  int rc = 0;
  if (maker_word(MAKER_PCM_ACTIVE) || !passthrough_active) {
    rc = NEXUS_AudioDecoder_Start(maker_handle(MAKER_AUDIO_DECODER), settings);
    audio_started = !rc;
  }
  if (!rc) {
    log_output_level("BEFORE_UNMUTE");
    ys_gpio78_mute_control(0);
    volume_apply();
    log_output_level("AFTER_UNMUTE");
  }
  void *passthrough = maker_handle(MAKER_PASSTHROUGH_DECODER);
  if (!rc && passthrough && passthrough_active) {
    passthrough_started = !NEXUS_AudioDecoder_Start(passthrough, settings);
  }
  return rc;
}

static void show_tiles_in_capture(void) {
  struct video_capture_source sources[PIP_PICTURES];
  int count = 0;
  for (int z = 0; z < PIP_PICTURES; z++) {
    for (int i = 0; i < PIP_PICTURES; i++) {
      const struct tile *tile = &tiles[i];
      if (!tile->decoder || tile->zorder != z) continue;
      sources[count++] = (struct video_capture_source){tile->decoder, tile->rect.x, tile->rect.y,
        tile->rect.width, tile->rect.height};
    }
  }
  video_capture_use_sources(sources, count);
}

static void log_output_level(const char *when) {
  int muted = -1;
  int level = -1;
  const int mute_rc = yhw_aout_getMute(&muted);
  const int level_rc = yhw_aout_getVolume(&level);
  say("PIP OUTPUT %s MUTED=%d RC=%d LEVEL=%d RC=%d", when, muted, mute_rc, level, level_rc);
}

static void stop_every_audio_decoder(void) {
  const enum maker_place decoders[] = {MAKER_AUDIO_DECODER, MAKER_PASSTHROUGH_DECODER};
  for (size_t i = 0; i < sizeof decoders / sizeof decoders[0]; i++) {
    void *decoder = maker_handle(decoders[i]);
    word codec = 0;
    if (!decoder || !audio_decoder_running(decoder, &codec)) continue;
    step("STOP_AUDIO_DECODER NAME=%s", maker_place_name(decoders[i]));
    NEXUS_AudioDecoder_Stop(decoder);
  }
  log_audio_state("ALL_STOPPED");
}

static int audio_decoder_running(void *decoder, word *codec) {
  _Alignas(8) uint8_t status[OPAQUE_BYTES] = {0};
  if (!decoder || NEXUS_AudioDecoder_GetStatus(decoder, status)) return 0;
  *codec = read_word(status, AUDIO_STATUS_CODEC);
  return status[AUDIO_STATUS_STARTED] != 0;
}

static void log_audio_state(const char *when) {
  word codec = 0;
  word passthrough_codec = 0;
  const int main_running = audio_decoder_running(maker_handle(MAKER_AUDIO_DECODER), &codec);
  const int passthrough_running = audio_decoder_running(maker_handle(MAKER_PASSTHROUGH_DECODER),
    &passthrough_codec);
  say("PIP AUDIO %s DECODER=%d/%u PASSTHROUGH=%d/%u WIRED=%u/%u OFF=%u/%u/%u", when,
    main_running, codec, passthrough_running, passthrough_codec, maker_word(MAKER_PCM_ACTIVE),
    maker_word(MAKER_PASSTHROUGH_ACTIVE), maker_word(MAKER_SPDIF_OFF),
    maker_word(MAKER_ANALOG_OFF), maker_word(MAKER_HDMI_OFF));
}

static void hide_tiles_from_capture(void) {
  video_capture_use_sources(NULL, 0);
}

static int fail(const char *where) {
  if (!failed_at) failed_at = where;
  return 0;
}

static word read_word(const uint8_t *bytes, int offset) {
  word value;
  memcpy(&value, bytes + offset, sizeof value);
  return value;
}

static void put_word(uint8_t *bytes, int offset, word value) {
  memcpy(bytes + offset, &value, sizeof value);
}

static void put_half(uint8_t *bytes, int offset, uint16_t value) {
  memcpy(bytes + offset, &value, sizeof value);
}

static void step(const char *format, ...) {
  va_list args;
  va_start(args, format);
  fputs("FREETVBOXD PIP STEP ", stdout);
  vfprintf(stdout, format, args);
  fputc('\n', stdout);
  va_end(args);
  fflush(stdout);
}

static void say(const char *format, ...) {
  va_list args;
  va_start(args, format);
  fputs("FREETVBOXD ", stdout);
  vfprintf(stdout, format, args);
  fputc('\n', stdout);
  va_end(args);
  fflush(stdout);
}
