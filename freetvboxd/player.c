#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "captions.h"
#include "freetvboxd.h"
#include "growing_recording.h"
#include "guide_grab.h"
#include "large_file.h"
#include "library.h"
#include "maker_library.h"
#include "media_helper.h"
#include "media_progress.h"
#include "media_session.h"
#include "media_subtitles.h"
#include "mosaic.h"
#include "nexus_sizes.h"
#include "own_stream_player.h"
#include "picture_shape.h"
#include "pip_rules.h"
#include "playback_tempo.h"
#include "settings.h"
#include "player.h"
#include "player_wishes.h"
#include "settings.h"
#include "sound_output.h"
#include "struct_size.h"
#include "surround_sound.h"
#include "timeshift.h"
#include "timeshift_readers.h"
#include "timeshift_rules.h"
#include "tuner_layout.h"
#include "tvh.h"
#include "vendor_call_log.h"
#include "vendor_player.h"
#include "volume.h"

typedef uint32_t word;

int DTV_frontend_ConnectParserBand(word *module, word parser_band);
int ymm_decoder_setDvbAvsyncMode(int mode);
int ymm_decoder_setVideoFreeze(int freeze);
int ys_set_audio_all_change(void);
int ys_set_audio_output(void);
int ys_dvb_play_start(word parser_band, void *mpeg_info);
int ys_dvb_play_stop(void);
int ys_gpio78_mute_control(int mute);
int yhw_vout_setOutputStatus(int output, int enabled);
int ymm_decoder_setSTCTrickModeDisable(int slot);
int ymm_decoder_setAudioPIDIndex(int index);
int ymm_decoder_getAudioPIDIndex(int *index);
int ymm_decoder_getNumOfAudio(int *count);
int ymm_decoder_getAudioPIDFromIndex(int index, int *pid);
int ymm_decoder_getAudioPID(int *pid);
int NEXUS_VideoDecoder_GetStatus(void *decoder, void *status);
int NEXUS_VideoDecoder_GetSettings(void *decoder, void *settings);
int NEXUS_VideoDecoder_SetSettings(void *decoder, const void *settings);
int NEXUS_VideoDecoder_SetStartPts(void *decoder, word pts);
int NEXUS_VideoDecoder_Start(void *decoder, const void *settings);
int NEXUS_AudioOutput_GetSettings(void *output, void *settings);
int NEXUS_AudioOutput_SetSettings(void *output, const void *settings);
int NEXUS_AudioDecoder_GetStatus(void *decoder, void *status);

#define MPEG_INFO_ROOM 8192
#define MPEG_AUDIO_LANGUAGE 252
#define MPEG_AUDIO_LANGUAGE_BYTES 4
#define AUDIO_TRACKS_OFF_MARKER "/tmp/sda1/freetvbox/audio-tracks.disabled"
#define AUDIO_APPLY_ATTEMPTS 10
#define TRACKS_READ_BYTES (2 * 1024 * 1024)
#define AUDIO_LABEL_TEXT 48
#define VIDEO_STATUS_WIDTH 1
#define VIDEO_STATUS_HEIGHT 2
#define VIDEO_STATUS_FRAME_RATE 8
#define VIDEO_STATUS_PTS 19
#define AVSYNC_MODE 0
#define DECODER_STATUS_WORDS 1024
#define VOUT_AUDIO_A 5
#define VOUT_AUDIO_B 2
#define TARGET_TEXT 320
#define RECORDINGS_ROOT "/tmp/sda1/freetvbox/alpine"
#define MAIN_DECODER_SLOT 0
#define MODE_UNKNOWN -1
#define SKIP_END_MARGIN_MS 5000
#define SEEK_ATTEMPTS 10
#define SEEK_RETRY_US 300000
#define POSITION_TICK_MS 1000
#define POSITION_NOTE_TICKS 10
#define SEEK_CHECKS 6
#define SEEK_TOLERANCE_MS 30000U
#define SEEK_ARRIVES_MS 1500
#define LIVE_RETURN_MS 1500
#define RECORDING_OPENS_MS 10000
#define LOOKUP_ATTEMPTS 4
#define LOOKUP_RETRY_US 1000000
#define TVH_STARTING_WAIT_SECONDS 60
#define LOOKUP_NO_ANSWER 1
#define LIVE_TICK_MS 1000
#define SHIFT_TICK_MS 500
#define SHIFT_MARGIN_MS 3000
#define LIVE_EDGE_MS 3000
#define REWIND_START_MS 1500
#define REWIND_EDGE_MS 1500
#define SEEK_MIN_MS 1000
#define STILL_TOLERANCE_MS 100
#define STILL_TICKS 4
#define CHANGE_MODE_MUTE 0
#define CHANGE_MODE_HOLD_UNTIL_FIRST_PICTURE 3
#define DECODER_SETTINGS_WORDS 256
#define DECODER_CHANGE_MODE_WORD 2
#define HOLD_BACKOFF_MS 1000
#define FIRST_PICTURE_WAIT_MS 3000
#define PRESS_WAIT_MS 1000
#define PICTURE_POLL_MS 20
#define FILM_START_POLL_MS 100
#define FILM_PICTURE_LIMIT_MS 30000
#define MOTION_WAIT_MS 1500
#define MOTION_POLL_MS 50
#define PTS_PER_MS 45
#define TEMPO_WATCH_MS 15000
#define GROWING_REOPEN_MS 15000
#define GROWING_REOPEN_BYTES (8U * 1024 * 1024)
#define TEMPO_JOIN_MS 400
#define TEMPO_SOUND_LOSS_LIMIT 3
#define STATUS_STARTED 0
#define STATUS_DISPLAYED 30
#define KEEP_OUTPUTS_GRACE_MS 800
#define STREAM_LOG_TICKS 4
#define STREAM_JUMP_MS 2000
#define STREAM_URL "http://127.0.0.1:9990/timeshift/stream?from_ms=%lld"
#define MEDIA_URL "http://127.0.0.1:9990/media/stream?session=%u&run=%u&from_ms=%u&after_ms=%u"
#define MEDIA_STILL_TICKS 3
#define MEDIA_NOTE_TICKS 10
#define MEDIA_SKIP_BACK_MS 1500
#define PLACE_ROUNDING_MS 2
#define FIRST_PICTURES_MS 500
#define PIP_QUEUE_LIMIT 16
#define PIP_SOUND_RESTART_LIMIT 3
#define PIP_SOUND_RESTART_WINDOW_MS 60000
#define PIP_NO_TUNER_TEXT "No tuner is free for that channel"
#define PIP_UNAVAILABLE_TEXT "Picture in picture isn't available"
#define PIP_CHANNEL_REFUSED_TEXT "This channel can't play in picture in picture"
#define STREAM_PICTURE_URL "http://127.0.0.1:9990/timeshift/stream?segment=%u&offset=%llu"

struct codec_name {
  const char *type;
  word codec;
};

static const struct codec_name video_codecs[] = {{"MPEG2VIDEO", 1}, {"H264", 2}, {"HEVC", 14}};
static const struct codec_name audio_codecs[] = {
  {"MPEG2AUDIO", 1}, {"AAC", 3}, {"AAC-LATM", 4}, {"AC3", 5}, {"EAC3", 6},
};

struct playback {
  enum player_media media;
  int paused;
  int tag;
  word parser_band;
  struct tvh_live_service service;
  int64_t started_ms;
  unsigned request;
  int position_trusted;
  int opened;
  int began;
  int growth_known;
  int end_told;
  struct ts_tracks tracks;
  uint16_t audio_pid_wanted;
  int audio_pending;
  int audio_attempts;
};

struct media_play {
  unsigned session;
  int has_video;
  int finished;
  unsigned from_ms;
  unsigned position_ms;
  int still_ticks;
  unsigned ticks;
  word old_pts;
  int picture_came;
  int start_told;
  int64_t start_told_ms;
  int64_t followed_ms;
};

struct shift {
  int active;
  int held;
  int frozen;
  int silenced;
  int file_open;
  int streaming;
  int paused;
  int speed;
  int opened_closed;
  int64_t paused_at_ms;
  int64_t position_ms;
  int64_t stream_from_ms;
  word playtime_ms;
  unsigned stream_ticks;
  word frozen_pts;
  int switching;
  word displayed_before;
  word last_shown_pts;
  word pts_before_open;
  int64_t switch_began_ms;
  int resume_known;
  word resume_pts;
  word target_pts;
  int target_known;
  int64_t last_offset_ms;
  int still_ticks;
  unsigned total_ms;
  struct timeshift_spot spot;
};

enum pip_kind {
  PIP_SHOW,
  PIP_TUNE,
  PIP_SWAP,
  PIP_CORNER,
  PIP_FOCUS,
  PIP_CLOSE,
};

struct pip_command {
  enum pip_kind kind;
  int value;
  unsigned id;
  unsigned after_request;
  char target[TARGET_TEXT];
};

struct pip_picture {
  struct tvh_live_service service;
  char uuid[PLAYER_SERVICE_TEXT];
  int tag;
  word band;
  enum picture_source source;
};

struct pip_state {
  int open;
  int big;
  int focus;
  int corner;
  int unavailable;
  struct pip_picture pictures[PIP_PICTURES];
};

struct live_return {
  int waiting;
  word old_pts;
  int64_t at_ms;
};

struct taken_wishes {
  struct player_moves moves;
  int tempo_wanted;
  int tempo;
  int audio_wanted;
  int audio_track;
  int surround_wanted;
  int pip_first;
  int pip_count;
  unsigned pip_last;
  struct pip_command pip[PIP_QUEUE_LIMIT];
};

static pthread_mutex_t player_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t player_wake = PTHREAD_COND_INITIALIZER;
static unsigned requested;
static unsigned handled;
static int play_wanted;
static enum player_media wanted_media;
static char wanted_target[TARGET_TEXT];
static unsigned wanted_start_ms;
static struct player_wishes wishes = {.speed = 1};
static int media_expected;
static struct live_return live_return;
static unsigned claiming_for;
static int pause_seen;
static unsigned pip_seen;
static unsigned key_after_pip;
static unsigned audio_requests;
static unsigned audio_requests_done;
static int wanted_audio_track;
static unsigned surround_requests;
static unsigned surround_requests_done;
static enum ui_surround_sound wanted_surround;
static enum ui_surround_sound surround_choice;
static unsigned tempo_requests;
static unsigned tempo_requests_done;
static int wanted_tempo = PLAYBACK_TEMPO_NORMAL;
static int tempo_chosen = PLAYBACK_TEMPO_NORMAL;
static int stereo_held;
static unsigned tempo_guard_uses;
static int tempo_pending;
static int64_t tempo_due_ms;
static int64_t tempo_changed_ms;
static struct playback_seek last_seek;
static int tempo_sound_losses;
static int trick_speed = 1;
static struct growing_recording growing;
static int waits_for_more;
static struct playback_watch tempo_watch;
static int64_t tempo_watched_until_ms;
static unsigned shape_requests;
static unsigned shape_requests_done;
static struct player_view published;
static struct playback current;
static struct shift shift;
static int shift_moves_by_itself;
static struct media_play media;
static unsigned media_requests;
static unsigned media_requests_done;
static int wanted_media_subtitle;
static int media_subtitle_wanted;
static int playing;
static uint8_t mpeg_info[MPEG_INFO_ROOM];
static volatile int start_pts_armed;
static volatile word start_pts_target;
static volatile int start_pts_rc;
static volatile int keeping_outputs;
static struct pip_command pip_queue[PIP_QUEUE_LIMIT];
static int pip_queued;
static unsigned pip_sent;
static struct pip_state pip = {.corner = PIP_TOP_RIGHT};
static char current_uuid[PLAYER_SERVICE_TEXT];
static volatile int outputs_kept;
static int64_t keep_outputs_until_ms;

static void *player_thread(void *argument);
static unsigned queue_pip(enum pip_kind kind, int value, const char *target);
static int take_pip_commands(struct pip_command *out, unsigned *last_id);
static void run_pip_commands(const struct pip_command *commands, int count, unsigned keep_after,
  unsigned last_id);
static void run_pip_command(const struct pip_command *command);
static void show_window(const char *uuid, int corner);
static void open_pip(const char *uuid, int corner);
static void tune_picture(int index, const char *uuid);
static int reopen_mosaic(void);
static void swap_pictures(void);
static void move_window(int corner);
static void focus_picture(int window);
static void end_pip(const char *message, int restart_big);
static void restart_big_alone(void);
static int read_pip_service(const char *uuid, struct pip_picture *picture);
static int take_tuner(const struct pip_tuner_plan *plan, uint32_t frequency_hz,
  struct pip_picture *picture, int notify);
static int take_tuner_after_release(int index, struct pip_tuner_plan *plan,
  struct pip_picture *picture);
static int structural_failure(const char *failed_at);
static struct pip_tuners pip_tuners_now(void);
static void pip_specs(struct mosaic_tile_spec specs[PIP_PICTURES]);
static struct mosaic_tile_spec pip_spec_of(const struct pip_picture *picture);
static void pip_places(struct mosaic_place places[PIP_PICTURES]);
static void follow_picture_shape(void);
static void follow_tile_shapes(void);
static int window_has_bars(void);
static void adopt_big_picture(void);
static void stop_live_decoding(void);
static void restore_lost_sound(void);
static void publish_pip(void);
static void pip_notice(const char *message);
static void *main_decoder(void);
static unsigned request(int play, enum player_media media, const char *target, unsigned start_ms);
static int work_waiting(void);
static void wait_for_work(void);
static long tick_ms(void);
static void note_key(void);
static int window_is_queued(void);
static int key_waits_for_pip(void);
static int press_waits(void);
static int press_ends_wait(int waited_ms);
static int file_wanted(void);
static void follow_playback(void);
static int recording_opens(void);
static int live_picture_returns(void);
static int look_for_the_live_picture(void);
static int look_for_an_open_recording(void);
static void apply_wishes(void);
static int take_wishes(struct taken_wishes *taken);
static void take_common_wishes(struct taken_wishes *taken);
static struct player_moves next_moves(void);
static int seek_arrives(void);
static int key_waits_for_a_seek(void);
static void apply_pause_wish(void);
static void settle_wishes(void);
static int now_paused(void);
static int now_speed(void);
static void start_wanted(void);
static void start_target(unsigned id, enum player_media wanted, const char *target,
  unsigned start_ms);
static int stream_opening(void);
static int wait_until_open(void);
static void hold_opening_stream(void);
static void hold_opening_media(void);
static void follow_growth(void);
static void begin_growth(void);
static void look_at_growth(void);
static void want_recorder_asked(void);
static void tell_no_signal(void);
static void take_growth(void);
static void leave_fast_forward_at_the_end(void);
static void wait_at_the_live_end(void);
static int recording_over(void);
static int ended_unseen(void);
static void open_the_rest(void);
static int recording_total(unsigned *total_ms);
static void apply_skip(int delta_ms);
static void note_speed_that_ended(void);
static void skip_live(int64_t delta_ms);
static void sample_position(int note);
static void tell_recording_place(unsigned at_ms);
static int seek_to(unsigned request_id, unsigned start_ms);
static int seek_landed(unsigned request_id, unsigned start_ms);
static void toggle_pause(void);
static void publish_paused(int paused);
static void apply_speed(int speed);
static void apply_tempo(int percent);
static void join_tempo(int percent);
static void apply_due_tempo(void);
static int recording_position(unsigned *position_ms);
static void note_seek(unsigned target_ms);
static void normal_clock(void);
static void fall_to_normal(void);
static void run_at_chosen_tempo(void);
static void rest_tempo(void);
static void resume_tempo(void);
static void forget_tempo(void);
static void watch_tempo(void);
static void keep_sound_at_tempo(void);
static void restart_recording_here(void);
static void restart_recording_at(unsigned at_ms);
static void restart_in_step(int known, unsigned position_ms);
static void follow_tempo_limits(void);
static enum ui_surround_sound sound_choice(void);
static int set_trick(int speed);
static void watch_live(void);
static void toggle_live_pause(void);
static void resume_stream(void);
static void apply_live_speed(int speed);
static int64_t shift_position_ms(void);
static void hold_live(void);
static void leave_live(void);
static void freeze_picture(void);
static int settle_picture(int fresh_decoder);
static void play_stream(int64_t at_ms);
static void play_stream_at(int64_t at_ms, int target_known, word target_pts);
static int open_stream(int64_t at_ms, int target_known, word target_pts);
static void begin_switch(void);
static void end_switch(void);
static void wait_for_motion(word first_pts, int64_t began_ms);
static void retry_untargeted(void);
static void read_decoder_status(word *status);
static int new_picture_shown(int *fresh, word *pts);
static int set_change_mode(word mode);
static void arm_start_pts(word pts);
static int start_outputs(void);
static int read_stream_position(void);
static void follow_stream(void);
static int kept_part_is_over(void);
static word stream_place_pts(void);
static int open_buffer(int64_t at_ms, int speed);
static int open_spot(const struct timeshift_spot *spot, int speed);
static void close_buffer(void);
static void read_shift_position(void);
static void follow_buffer(void);
static int playback_stuck(int64_t offset_ms);
static void step_forward(int known, int64_t at_ms);
static void step_back(int known);
static void return_to_live(const char *reason);
static void show_live(enum ui_player_state state);
static void publish_shift(void);
static void tell_live_place(int64_t at_ms, int speed);
static void tell_live_again(void);
static void settle_wishes_without_a_key(void);
static void describe_shift(struct ui_timeshift *out);
static word video_pts(void);
static word shown_pts(void);
static void keep_shown_pts(word pts);
static int guide_grab_holds_tuners(void);
static int start_decoder(struct playback *playback, word *module);
static int begin_timeshift(const struct playback *playback);
static int start_recording(unsigned request_id, const char *path, unsigned start_ms, char *message,
  size_t size);
static void publish(unsigned request_id, enum ui_player_state state, const char *message);
static void mark_handled(unsigned request_id);
static int superseded(unsigned request_id);
static int newer_request_within(unsigned request_id, int wait_us);
static int claim_live_tuner(unsigned request_id, uint32_t frequency_hz, word **module);
static int live_given_up(void);
static int start_media(unsigned request_id, unsigned session, unsigned start_ms, char *message,
  size_t size);
static void show_media_tracks(const struct media_facts *facts);
static int open_media(unsigned from_ms, unsigned after_ms);
static int take_subtitles(int id);
static void apply_media_request(int seek_wanted, unsigned to_ms);
static void seek_media(unsigned to_ms);
static void resume_media(void);
static void reopen_media(unsigned from_ms, unsigned after_ms);
static void note_media_place(void);
static void follow_media(void);
static void publish_media_place(const struct media_session_view *view);
static void tell_film_start(void);
static int film_picture_waits(void);
static void look_for_the_film_picture(void);
static void tell_film_picture(void);
static int skip_has_no_room(long long target_ms);
static int start_own_stream(unsigned request_id, const char *id, char *message, size_t size);
static void follow_own_stream(void);
static int open_own_stream(const char *url);
static void close_own_stream(void);
static int64_t wall_seconds(void);
static void read_media_position(const struct media_session_view *view);
static void note_media_progress(int finished);
static void end_media(int finished, const char *message);
static void stop_media(void);
static const char *media_name(enum player_media which);
static void stop_playback(void);
static int start_live(unsigned request_id, const char *service_uuid, char *message,
  size_t size);
static word codec_of(const struct codec_name *names, size_t count, const char *type);
static void fill_mpeg_info(const struct tvh_live_service *service, int every_track);
static int audio_tracks_allowed(void);
static void choose_audio_track(int index);
static void prefer_audio(struct playback *playback);
static void mark_audio_pending(void);
static void apply_surround_sound(const char *reason);
static void apply_audio_choice(const char *reason);
static int vendor_index_of(uint16_t pid, int count);
static void publish_choices(void);
static void describe_choices(struct ui_audio_choices *out);
static void describe_subtitles(struct ui_subtitle_tracks *out);
static int read_file_tracks(const char *path, struct ts_tracks *tracks);
static void enable_dolby_decode(void);
static long monotonic_seconds(void);
static void say(const char *format, ...)
  __attribute__((format(printf, 1, 2)));

int NEXUS_VideoDecoder_Start(void *decoder, const void *settings) {
  static int (*real_start)(void *, const void *);
  if (!real_start) {
    *(void **)&real_start = dlsym(RTLD_NEXT, "NEXUS_VideoDecoder_Start");
    if (!real_start) return -1;
  }
  const int rc = real_start(decoder, settings);
  if (rc || !start_pts_armed) return rc;
  start_pts_armed = 0;
  start_pts_rc = NEXUS_VideoDecoder_SetStartPts(decoder, start_pts_target);
  return rc;
}

int NEXUS_AudioOutput_SetSettings(void *output, const void *settings) {
  static int (*real_set)(void *, const void *);
  if (!real_set) {
    *(void **)&real_set = dlsym(RTLD_NEXT, "NEXUS_AudioOutput_SetSettings");
    if (!real_set) return -1;
  }
  const int64_t keep_until = __atomic_load_n(&keep_outputs_until_ms, __ATOMIC_RELAXED);
  if (keeping_outputs || timeshift_now_ms() < keep_until) {
    unsigned char current[STRUCT_SIZE_ROOM] = {0};
    NEXUS_AudioOutput_GetSettings(output, current);
    const size_t bytes = nexus_size_bytes(NEXUS_SIZE_SOUND_OUTPUT, output);
    if (bytes && !memcmp(current, settings, bytes)) {
      outputs_kept++;
      return 0;
    }
  }
  return real_set(output, settings);
}

int player_start(void) {
  enable_dolby_decode();
  timeshift_clear_leftovers();
  freetvboxd_live_given_up_source(live_given_up);
  vendor_close_source_with(timeshift_readers_cut);
  pthread_t thread;
  if (pthread_create(&thread, NULL, player_thread, NULL)) return 1;
  pthread_detach(thread);
  return 0;
}

unsigned player_play(enum player_media media, const char *target) {
  return request(1, media, target, 0);
}

unsigned player_play_recording(const char *path, unsigned start_ms) {
  return request(1, PLAYER_RECORDING, path, start_ms);
}

unsigned player_stop(void) {
  return request(0, PLAYER_LIVE, "", 0);
}

int player_play_wanted(void) {
  pthread_mutex_lock(&player_lock);
  const int wanted = play_wanted;
  pthread_mutex_unlock(&player_lock);
  return wanted;
}

void player_set_speed(int speed) {
  pthread_mutex_lock(&player_lock);
  note_key();
  player_wishes_speed(&wishes, speed);
  pthread_cond_signal(&player_wake);
  pthread_mutex_unlock(&player_lock);
}

void player_set_tempo(int percent) {
  pthread_mutex_lock(&player_lock);
  wanted_tempo = percent;
  tempo_requests++;
  pthread_cond_signal(&player_wake);
  pthread_mutex_unlock(&player_lock);
}

void player_skip(int seconds) {
  pthread_mutex_lock(&player_lock);
  note_key();
  player_wishes_skip(&wishes, seconds * 1000);
  pthread_cond_signal(&player_wake);
  pthread_mutex_unlock(&player_lock);
}

unsigned player_play_media(unsigned session, unsigned start_ms) {
  char target[16];
  snprintf(target, sizeof target, "%u", session);
  return request(1, PLAYER_MEDIA, target, start_ms);
}

void player_seek_media(unsigned to_ms) {
  pthread_mutex_lock(&player_lock);
  note_key();
  player_wishes_seek(&wishes, (int)to_ms);
  pthread_cond_signal(&player_wake);
  pthread_mutex_unlock(&player_lock);
}

void player_choose_subtitles(int id) {
  pthread_mutex_lock(&player_lock);
  wanted_media_subtitle = id;
  media_subtitle_wanted = 1;
  media_requests++;
  player_wishes_reopen(&wishes);
  pthread_cond_signal(&player_wake);
  pthread_mutex_unlock(&player_lock);
}

void player_set_paused(int paused) {
  pthread_mutex_lock(&player_lock);
  note_key();
  player_wishes_pause(&wishes, paused);
  pthread_cond_signal(&player_wake);
  pthread_mutex_unlock(&player_lock);
}

void player_expect_media(int expected) {
  pthread_mutex_lock(&player_lock);
  if (expected || media_expected) player_wishes_reset(&wishes);
  media_expected = expected;
  pthread_mutex_unlock(&player_lock);
}

void player_read(struct player_view *view) {
  pthread_mutex_lock(&player_lock);
  *view = published;
  view->wanted_paused = wishes.paused;
  view->wanted_speed = wishes.speed;
  pthread_mutex_unlock(&player_lock);
}

void player_describe_json(char *out, size_t size) {
  static const char *const state_names[] = {"idle", "tuning", "playing", "failed", "paused",
    "starting"};
  struct player_view view;
  player_read(&view);
  word video[DECODER_STATUS_WORDS] = {0};
  word audio[DECODER_STATUS_WORDS] = {0};
  word passthrough[DECODER_STATUS_WORDS] = {0};
  uint32_t maker_pts[2] = {0};
  pthread_mutex_lock(&player_lock);
  const int active = playing;
  const struct playback shown = current;
  pthread_mutex_unlock(&player_lock);
  if (active) {
    mosaic_main_decoder_status(video);
    mosaic_maker_places(maker_pts);
    void *const audio_decoder = maker_handle(MAKER_AUDIO_DECODER);
    void *const passthrough_decoder = maker_handle(MAKER_PASSTHROUGH_DECODER);
    if (audio_decoder) NEXUS_AudioDecoder_GetStatus(audio_decoder, audio);
    if (passthrough_decoder) NEXUS_AudioDecoder_GetStatus(passthrough_decoder, passthrough);
  }
  if (active && shown.media == PLAYER_OWN_STREAM && view.stream.state == UI_STREAM_SILENT) {
    snprintf(view.message, sizeof view.message, "%s. %s.",
      library_channel_radio(view.stream.id) ? UI_STATION_SILENT_TEXT : UI_CHANNEL_SILENT_TEXT,
      UI_STREAM_CHECK_TEXT);
  }
  snprintf(out, size,
    "{\"request\":%u,\"state\":\"%s\",\"message\":\"%s\",\"media\":\"%s\",\"paused\":%d,"
    "\"tuner\":%d,\"frequency\":%u,"
    "\"video_pid\":%u,\"video_type\":\"%s\",\"audio_pid\":%u,\"audio_type\":\"%s\",\"pcr_pid\":%u,"
    "\"width\":%u,\"height\":%u,\"pts\":%u,\"audio_status\":[%u,%u,%u,%u,%u,%u,%u,%u],"
    "\"passthrough_status\":[%u,%u,%u],\"pcm_active\":%u,\"passthrough_active\":%u,"
    "\"hdmi_audio_mode\":%u,\"spdif_mode\":%u,\"maker_pts\":[%u,%u],"
    "\"tempo\":{\"percent\":%d,\"allowed\":%d,\"sound_rate\":%u},"
    "\"timeshift\":{\"ready\":%d,\"shifted\":%d,\"paused\":%d,\"speed\":%d,\"behind_s\":%d,"
    "\"hours\":%d,\"disk_full\":%d},"
    "\"pip\":{\"open\":%d,\"big\":%d,\"focus\":%d,\"corner\":%d,\"tags\":[%d,%d],"
    "\"services\":[\"%s\",\"%s\"],\"unavailable\":%d}}",
    view.request, state_names[view.state], view.message,
    media_name(shown.media), active && shown.paused,
    active ? shown.tag : 0,
    active ? shown.service.frequency_hz : 0, shown.service.video_pid, shown.service.video_type,
    shown.service.audio_pid, shown.service.audio_type, shown.service.pcr_pid,
    video[VIDEO_STATUS_WIDTH], video[VIDEO_STATUS_HEIGHT], video[VIDEO_STATUS_PTS], audio[0],
    audio[1], audio[2], audio[3], audio[4], audio[5], audio[6], audio[7], passthrough[0],
    passthrough[1], passthrough[2], maker_word(MAKER_PCM_ACTIVE),
    maker_word(MAKER_PASSTHROUGH_ACTIVE), maker_word(MAKER_HDMI_AUDIO_MODE),
    maker_word(MAKER_SPDIF_MODE), maker_pts[0], maker_pts[1], playback_tempo(), view.tempo_allowed,
    PLAYBACK_TEMPO_SWITCHED_ON && active ? playback_tempo_sound_rate() : 0, view.timeshift.ready, view.timeshift.shifted,
    view.timeshift.paused, view.timeshift.speed, view.timeshift.behind_seconds,
    timeshift_hours_now(), timeshift_disk_full(), pip.open, pip.big,
    pip.focus, pip.corner, pip.pictures[0].tag, pip.pictures[1].tag, pip.pictures[0].uuid,
    pip.pictures[1].uuid, pip.unavailable);
}

unsigned player_live_picture_height(unsigned request_id) {
  pthread_mutex_lock(&player_lock);
  const int live = playing && current.media == PLAYER_LIVE && current.request == request_id;
  pthread_mutex_unlock(&player_lock);
  if (!live) return 0;
  word video[DECODER_STATUS_WORDS] = {0};
  mosaic_main_decoder_status(video);
  return video[VIDEO_STATUS_HEIGHT];
}

void player_set_audio_track(int index) {
  pthread_mutex_lock(&player_lock);
  wanted_audio_track = index;
  note_key();
  audio_requests++;
  if (file_wanted()) player_wishes_reopen(&wishes);
  pthread_cond_signal(&player_wake);
  pthread_mutex_unlock(&player_lock);
}

void player_set_surround_sound(enum ui_surround_sound choice) {
  pthread_mutex_lock(&player_lock);
  wanted_surround = choice;
  surround_requests++;
  pthread_cond_signal(&player_wake);
  pthread_mutex_unlock(&player_lock);
}

void player_apply_four_three(void) {
  pthread_mutex_lock(&player_lock);
  shape_requests++;
  pthread_cond_signal(&player_wake);
  pthread_mutex_unlock(&player_lock);
}

uint32_t player_video_pts(void) {
  pthread_mutex_lock(&player_lock);
  const int active = playing;
  const int big = published.pip.open ? pip.big : -1;
  pthread_mutex_unlock(&player_lock);
  if (big >= 0) return mosaic_tile_pts(big);
  return active ? video_pts() : 0;
}

unsigned player_pip_show(const char *service_uuid, int corner) {
  return queue_pip(PIP_SHOW, corner, service_uuid);
}

unsigned player_pip_tune(const char *service_uuid) {
  return queue_pip(PIP_TUNE, 0, service_uuid);
}

unsigned player_pip_swap(void) {
  return queue_pip(PIP_SWAP, 0, "");
}

unsigned player_pip_corner(int corner) {
  return queue_pip(PIP_CORNER, corner, "");
}

unsigned player_pip_focus(int window) {
  return queue_pip(PIP_FOCUS, window != 0, "");
}

unsigned player_pip_close(const char *message) {
  return queue_pip(PIP_CLOSE, 0, message);
}

int player_is_stopped(void) {
  pthread_mutex_lock(&player_lock);
  const int stopped = handled == requested && !playing && !published.pip.open && !pip_queued &&
    published.pip.settled == pip_sent;
  pthread_mutex_unlock(&player_lock);
  return stopped;
}

int player_pip_close_and_wait(int timeout_ms) {
  pthread_mutex_lock(&player_lock);
  const int settled_closed = !published.pip.open && !pip_queued &&
    published.pip.settled == pip_sent;
  pthread_mutex_unlock(&player_lock);
  if (settled_closed) return 0;
  const unsigned id = player_pip_close("");
  for (int waited_ms = 0; waited_ms < timeout_ms; waited_ms += PICTURE_POLL_MS) {
    pthread_mutex_lock(&player_lock);
    const int closed = published.pip.settled >= id && !published.pip.open;
    pthread_mutex_unlock(&player_lock);
    if (closed) return 0;
    usleep(PICTURE_POLL_MS * 1000);
  }
  return 1;
}

void player_describe_audio_json(char *out, size_t size) {
  pthread_mutex_lock(&player_lock);
  const int active = playing;
  const struct playback shown = current;
  pthread_mutex_unlock(&player_lock);
  int count = 0;
  int index = -1;
  int pid = 0;
  if (active) {
    ymm_decoder_getNumOfAudio(&count);
    ymm_decoder_getAudioPIDIndex(&index);
    ymm_decoder_getAudioPID(&pid);
  }
  size_t used = (size_t)snprintf(out, size,
    "{\"playing\":%d,\"media\":\"%s\",\"vendor_count\":%d,\"vendor_index\":%d,"
    "\"vendor_pid\":%d,\"wanted_pid\":%u,\"pending\":%d,\"teletext_pid\":%u,"
    "\"subtitle_page\":\"%x\",\"tracks\":[", active,
    media_name(shown.media), count, index, pid,
    shown.audio_pid_wanted, shown.audio_pending, shown.tracks.teletext_pid,
    shown.tracks.subtitle_page);
  for (int i = 0; active && i < shown.tracks.audio_count && used < size; i++) {
    const struct ts_audio_track *track = &shown.tracks.audio[i];
    char label[AUDIO_LABEL_TEXT];
    ts_tracks_label(&shown.tracks, i, label, sizeof label);
    used += (size_t)snprintf(out + used, size - used,
      "%s{\"index\":%d,\"pid\":%u,\"codec\":\"%s\",\"language\":\"%.3s\","
      "\"description\":%d,\"label\":\"%s\"}", i ? "," : "", i, track->pid, track->codec,
      track->language, track->description, label);
  }
  if (used < size) snprintf(out + used, size - used, "]}\n");
}

static void note_key(void) {
  const int after_a_window = pip_queued && key_after_pip != pip_sent && window_is_queued();
  if (after_a_window) player_wishes_reset(&wishes);
  key_after_pip = pip_sent;
}

static int window_is_queued(void) {
  for (int i = 0; i < pip_queued; i++) {
    if (pip_queue[i].kind == PIP_SHOW) return 1;
  }
  return 0;
}

static unsigned request(int play, enum player_media media, const char *target, unsigned start_ms) {
  pthread_mutex_lock(&player_lock);
  play_wanted = play;
  wanted_media = media;
  wanted_start_ms = start_ms;
  snprintf(wanted_target, sizeof wanted_target, "%s", target);
  media_subtitle_wanted = 0;
  audio_requests_done = audio_requests;
  tempo_requests_done = tempo_requests;
  if (!media_expected || !play || media != PLAYER_MEDIA) player_wishes_reset(&wishes);
  media_expected = 0;
  key_after_pip = pip_sent;
  const unsigned id = ++requested;
  pthread_cond_signal(&player_wake);
  pthread_mutex_unlock(&player_lock);
  return id;
}

static void *player_thread(void *argument) {
  (void)argument;
  for (;;) {
    pthread_mutex_lock(&player_lock);
    wait_for_work();
    const int waiting = work_waiting();
    const int newer = handled != requested;
    pthread_mutex_unlock(&player_lock);
    if (!waiting) follow_playback();
    else if (newer) start_wanted();
    else apply_wishes();
    settle_wishes();
    tell_no_signal();
  }
  return NULL;
}

static void follow_playback(void) {
  if (recording_opens() && !look_for_an_open_recording()) return;
  if (live_picture_returns() && !look_for_the_live_picture()) return;
  if (key_waits_for_a_seek()) {
    unsigned position_ms = 0;
    recording_position(&position_ms);
    return;
  }
  if (film_picture_waits()) {
    tell_film_start();
    look_for_the_film_picture();
    if (timeshift_now_ms() - media.followed_ms < POSITION_TICK_MS) return;
  }
  apply_due_tempo();
  note_speed_that_ended();
  follow_growth();
  sample_position(0);
  follow_media();
  follow_own_stream();
  follow_tempo_limits();
  watch_tempo();
  watch_live();
  follow_picture_shape();
  apply_audio_choice("TICK");
}

static int recording_opens(void) {
  return playing && current.media == PLAYER_RECORDING && !current.opened;
}

static int live_picture_returns(void) {
  return playing && current.media == PLAYER_LIVE && live_return.waiting;
}

static int look_for_the_live_picture(void) {
  const word pts = video_pts();
  const int late = timeshift_now_ms() - live_return.at_ms >= LIVE_RETURN_MS;
  live_return.waiting = !late && (!pts || pts == live_return.old_pts);
  return !live_return.waiting;
}

static int look_for_an_open_recording(void) {
  int mode = MODE_UNKNOWN;
  const int asked = !vendor_status(&mode);
  const int late = timeshift_now_ms() - current.started_ms >= RECORDING_OPENS_MS;
  current.began = asked && (mode == VENDOR_MODE_PLAYING || (late && ended_unseen()));
  current.opened = !asked || current.began || late;
  if (!current.opened) return 0;
  const struct vendor_call call = vendor_call_begin(VENDOR_GROW);
  begin_growth();
  vendor_call_end(&call, 0);
  return current.opened;
}

static void apply_wishes(void) {
  static struct taken_wishes taken;
  if (!take_wishes(&taken)) return;
  if (taken.pip_first) {
    run_pip_commands(taken.pip, taken.pip_count, 0, taken.pip_last);
    return;
  }
  const struct player_moves *moves = &taken.moves;
  if (moves->speed_wanted && !moves->speed_after_place) apply_speed(moves->speed);
  if (taken.tempo_wanted) join_tempo(taken.tempo);
  if (moves->place == PLAYER_PLACE_BY) apply_skip(moves->place_ms);
  if (moves->speed_wanted && moves->speed_after_place) apply_speed(moves->speed);
  apply_media_request(moves->place == PLAYER_PLACE_TO, (unsigned)moves->place_ms);
  apply_due_tempo();
  if (taken.audio_wanted) choose_audio_track(taken.audio_track);
  apply_pause_wish();
  if (taken.surround_wanted && !stereo_held) apply_surround_sound("CHANGE");
  run_pip_commands(taken.pip, taken.pip_count, 0, taken.pip_last);
  follow_picture_shape();
}

static int take_wishes(struct taken_wishes *taken) {
  pthread_mutex_lock(&player_lock);
  const int current_session = handled == requested;
  if (current_session && key_waits_for_pip()) {
    *taken = (struct taken_wishes){.pip_first = 1};
    take_common_wishes(taken);
  } else if (current_session) {
    taken->pip_first = 0;
    taken->moves = media_expected ? (struct player_moves){0} : next_moves();
    taken->audio_wanted = audio_requests_done != audio_requests;
    taken->audio_track = wanted_audio_track;
    audio_requests_done = audio_requests;
    taken->tempo_wanted = tempo_requests_done != tempo_requests;
    taken->tempo = wanted_tempo;
    tempo_requests_done = tempo_requests;
    take_common_wishes(taken);
  }
  pthread_mutex_unlock(&player_lock);
  return current_session;
}

static struct player_moves next_moves(void) {
  const int recording = playing && current.media == PLAYER_RECORDING;
  return recording
    ? player_wishes_take_step(&wishes, seek_arrives())
    : player_wishes_take_moves(&wishes);
}

static int seek_arrives(void) {
  return playing && current.media == PLAYER_RECORDING && !current.paused && last_seek.waiting &&
    timeshift_now_ms() - last_seek.at_ms < SEEK_ARRIVES_MS;
}

static int key_waits_for_a_seek(void) {
  return seek_arrives() && player_wishes_wait(&wishes);
}

static int key_waits_for_pip(void) {
  const int key_waits = player_wishes_wait(&wishes) || audio_requests_done != audio_requests;
  return key_waits && pip_queued && (int)(key_after_pip - pip_queue[0].id) >= 0;
}

static void take_common_wishes(struct taken_wishes *taken) {
  taken->surround_wanted = surround_requests_done != surround_requests;
  if (taken->surround_wanted) surround_choice = wanted_surround;
  surround_requests_done = surround_requests;
  shape_requests_done = shape_requests;
  taken->pip_last = 0;
  taken->pip_count = take_pip_commands(taken->pip, &taken->pip_last);
  pause_seen = wishes.paused;
  pip_seen = pip_sent;
}

static void apply_pause_wish(void) {
  pthread_mutex_lock(&player_lock);
  const int choice_waits = audio_requests_done != audio_requests ||
    media_requests_done != media_requests;
  const int due = handled == requested && !media_expected && !seek_arrives() && !choice_waits &&
    !key_waits_for_pip() && player_wishes_take_pause(&wishes);
  const int paused = wishes.paused;
  pthread_mutex_unlock(&player_lock);
  if (due && paused != now_paused()) toggle_pause();
}

static void settle_wishes(void) {
  pthread_mutex_lock(&player_lock);
  if (handled == requested && !media_expected) {
    player_wishes_settle(&wishes, now_paused(), now_speed());
    if (!player_wishes_wait(&wishes)) pause_seen = wishes.paused;
  }
  pthread_mutex_unlock(&player_lock);
}

static int now_paused(void) {
  if (!playing) return 0;
  return current.media == PLAYER_LIVE ? shift.paused : current.paused;
}

static int now_speed(void) {
  if (!playing) return 1;
  if (current.media == PLAYER_RECORDING) return trick_speed;
  return current.media == PLAYER_LIVE && shift.active && !shift.paused && shift.speed
    ? shift.speed
    : 1;
}

static void start_wanted(void) {
  static struct taken_wishes taken;
  char target[TARGET_TEXT];
  pthread_mutex_lock(&player_lock);
  take_common_wishes(&taken);
  const unsigned id = requested;
  const int play = play_wanted;
  const enum player_media wanted = wanted_media;
  const unsigned start_ms = wanted_start_ms;
  snprintf(target, sizeof target, "%s", wanted_target);
  pthread_mutex_unlock(&player_lock);
  stop_playback();
  forget_tempo();
  live_return.waiting = 0;
  if (play) start_target(id, wanted, target, start_ms);
  else publish(id, UI_PLAYER_IDLE, "");
  mark_handled(id);
  run_pip_commands(taken.pip, taken.pip_count, id, taken.pip_last);
  if (play) follow_picture_shape();
}

static void start_target(unsigned id, enum player_media wanted, const char *target,
  unsigned start_ms) {
  sound_output_hold(SOUND_HOLD_PLAYER, 1);
  publish(id, UI_PLAYER_TUNING, "");
  apply_surround_sound("START");
  char message[96] = "";
  const int failed = wanted == PLAYER_RECORDING
    ? start_recording(id, target, start_ms, message, sizeof message)
    : wanted == PLAYER_MEDIA
    ? start_media(id, (unsigned)strtoul(target, NULL, 10), start_ms, message, sizeof message)
    : wanted == PLAYER_OWN_STREAM
    ? start_own_stream(id, target, message, sizeof message)
    : start_live(id, target, message, sizeof message);
  const int connecting = !failed && wanted == PLAYER_OWN_STREAM;
  if (failed && superseded(id)) return;
  if (!connecting) publish(id, failed ? UI_PLAYER_FAILED : UI_PLAYER_PLAYING, message);
}

static int work_waiting(void) {
  if (handled != requested) return 1;
  if (recording_opens() || live_picture_returns()) return 0;
  return (!media_expected && player_wishes_step_ready(&wishes, seek_arrives())) ||
    audio_requests_done != audio_requests || surround_requests_done != surround_requests ||
    shape_requests_done != shape_requests || media_requests_done != media_requests ||
    tempo_requests_done != tempo_requests || pip_queued;
}

static int file_wanted(void) {
  return media_expected || (handled == requested ? current.media : wanted_media) == PLAYER_MEDIA;
}

static int press_waits(void) {
  return player_wishes_move_waits(&wishes) || wishes.paused != pause_seen || pip_sent != pip_seen;
}

static int press_ends_wait(int waited_ms) {
  if (current.media != PLAYER_LIVE) return superseded(current.request);
  pthread_mutex_lock(&player_lock);
  const int pressed = waited_ms >= PRESS_WAIT_MS && press_waits();
  pthread_mutex_unlock(&player_lock);
  return pressed || superseded(current.request);
}

static void wait_for_work(void) {
  while (!work_waiting()) {
    const long wait_ms = tick_ms();
    if (!wait_ms) {
      pthread_cond_wait(&player_wake, &player_lock);
      continue;
    }
    struct timespec deadline;
    clock_gettime(CLOCK_REALTIME, &deadline);
    const long nanoseconds = deadline.tv_nsec + (wait_ms % 1000) * 1000000L;
    deadline.tv_sec += wait_ms / 1000 + nanoseconds / 1000000000L;
    deadline.tv_nsec = nanoseconds % 1000000000L;
    if (pthread_cond_timedwait(&player_wake, &player_lock, &deadline)) return;
  }
}

static long tick_ms(void) {
  if (!playing) return 0;
  if (recording_opens() || live_picture_returns() || key_waits_for_a_seek()) return PICTURE_POLL_MS;
  if (tempo_pending) {
    const int64_t left_ms = tempo_due_ms - timeshift_now_ms();
    return left_ms < 1 ? 1 : (long)left_ms;
  }
  if (film_picture_waits()) return FILM_START_POLL_MS;
  if (current.media != PLAYER_LIVE) return POSITION_TICK_MS;
  return shift.active ? SHIFT_TICK_MS : LIVE_TICK_MS;
}

static void sample_position(int note) {
  static unsigned quiet_samples;
  if (!playing || current.media != PLAYER_RECORDING) return;
  if (!current.position_trusted) return;
  word position_ms = 0;
  word total_ms = 0;
  const int position_rc = !recording_position(&position_ms);
  const int total_rc = !recording_total(&total_ms);
  const int noting = note || ++quiet_samples % POSITION_NOTE_TICKS == 0;
  if (noting) {
    say("PLAYER POSITION MS=%u RC=%d TOTAL_MS=%u RC=%d", position_ms, position_rc, total_ms,
      total_rc);
  }
  if (position_rc) return;
  pthread_mutex_lock(&player_lock);
  published.position_request = current.request;
  published.position_ms = position_ms;
  published.total_ms = total_rc ? 0 : total_ms;
  if (noting) published.position_samples++;
  pthread_mutex_unlock(&player_lock);
}

static void tell_recording_place(unsigned at_ms) {
  pthread_mutex_lock(&player_lock);
  published.position_request = current.request;
  published.position_ms = at_ms;
  published.position_samples++;
  pthread_mutex_unlock(&player_lock);
}

static void note_speed_that_ended(void) {
  int mode = MODE_UNKNOWN;
  if (!playing || current.media != PLAYER_RECORDING) return;
  if (trick_speed == 1 || current.paused) return;
  if (vendor_status(&mode) || (mode != VENDOR_MODE_PLAYING && !recording_over())) return;
  say("PLAYER SPEED_ENDED FROM=%d", trick_speed);
  trick_speed = 1;
  resume_tempo();
}

static void follow_growth(void) {
  if (!playing || current.media != PLAYER_RECORDING || !current.growth_known) return;
  if (!growing.followed) return;
  if (vendor_reads_now()) return;
  const int over = recording_over();
  const struct vendor_call call = vendor_call_begin(VENDOR_GROW);
  look_at_growth();
  if (!over) take_growth();
  vendor_call_end(&call, 0);
  if (over) {
    if (!current.end_told) want_recorder_asked();
    current.end_told = 1;
    open_the_rest();
    return;
  }
  leave_fast_forward_at_the_end();
  wait_at_the_live_end();
}

static void look_at_growth(void) {
  const int was_written = growing.written;
  growing_recording_look(&growing, timeshift_now_ms());
  if (!was_written || growing.written) return;
  say("PLAYER GROWING ENDED LENGTH_MS=%lld", (long long)growing.total_ms);
  want_recorder_asked();
}

static void tell_no_signal(void) {
  const int follows = playing && current.media == PLAYER_RECORDING && !current.paused &&
    current.growth_known && growing.followed;
  const int at_the_end = follows && (waits_for_more || recording_over());
  const int stands = at_the_end &&
    growing_recording_stands_still(&growing, timeshift_now_ms());
  pthread_mutex_lock(&player_lock);
  published.recording_no_signal = stands;
  pthread_mutex_unlock(&player_lock);
}

static void want_recorder_asked(void) {
  pthread_mutex_lock(&player_lock);
  published.recorder_questions++;
  pthread_mutex_unlock(&player_lock);
}

static void begin_growth(void) {
  char path[TARGET_TEXT + sizeof RECORDINGS_ROOT];
  uint64_t length = 0;
  unsigned total_ms = 0;
  current.growth_known = 1;
  growing.followed = 0;
  if (vendor_file_length(&length)) return;
  vendor_total(&total_ms);
  pthread_mutex_lock(&player_lock);
  snprintf(path, sizeof path, "%s%s", RECORDINGS_ROOT, wanted_target);
  pthread_mutex_unlock(&player_lock);
  if (superseded(current.request)) return;
  growing_recording_begin(&growing, path, length, total_ms, timeshift_now_ms());
  vendor_wait_at_the_end(growing.written);
  if (growing.followed) say("PLAYER GROWING LENGTH_MS=%u WRITTEN=%d", total_ms, growing.written);
}

static void take_growth(void) {
  const int rc = vendor_grow(growing.size, (unsigned)growing.total_ms);
  if (rc == VENDOR_BUSY) return;
  vendor_wait_at_the_end(growing.written && !rc);
  if (rc && !growing.refused) say("PLAYER GROWING REFUSED RC=%d", rc);
  growing.refused = rc != 0;
}

static void leave_fast_forward_at_the_end(void) {
  unsigned position_ms = 0;
  if (trick_speed <= 1 || current.paused || !recording_position(&position_ms)) return;
  if (growing_recording_too_near(&growing, position_ms, trick_speed)) apply_speed(1);
}

static void wait_at_the_live_end(void) {
  unsigned position_ms = 0;
  if (current.paused || trick_speed != 1 || !recording_position(&position_ms)) return;
  if (last_seek.waiting) return;
  const int waits = growing_recording_waits(&growing, position_ms, waits_for_more);
  if (waits == waits_for_more) return;
  if (waits) rest_tempo();
  const int rc = waits ? vendor_pause() : vendor_resume();
  say("PLAYER %s AT_MS=%u LENGTH_MS=%lld RC=%d", waits ? "WAITS_FOR_MORE" : "PLAYS_ON",
    position_ms, (long long)growing.total_ms, rc);
  if (!rc) waits_for_more = waits;
  if (waits_for_more) want_recorder_asked();
  if (!waits_for_more) resume_tempo();
}

static int recording_over(void) {
  return playing && current.media == PLAYER_RECORDING && current.began && stream_opening();
}

static int ended_unseen(void) {
  unsigned total_ms = 0;
  return stream_opening() && !vendor_total(&total_ms);
}

static void open_the_rest(void) {
  uint64_t length = 0;
  const int64_t left_ms = growing.total_ms - published.position_ms;
  if (vendor_file_length(&length) || length >= growing.size) return;
  const int enough = growing.total_ms ? left_ms >= GROWING_REOPEN_MS
    : growing.size - length >= GROWING_REOPEN_BYTES;
  if (growing.written && !enough) return;
  restart_recording_here();
}

static int recording_total(unsigned *total_ms) {
  if (!current.growth_known || !growing.followed) return !vendor_total(total_ms);
  *total_ms = (unsigned)growing.total_ms;
  return 1;
}

static void apply_skip(int delta_ms) {
  if (pip.open) return;
  if (playing && current.media == PLAYER_LIVE && delta_ms) {
    skip_live(delta_ms);
    return;
  }
  if (playing && current.media == PLAYER_MEDIA && delta_ms) {
    if (!current.paused) note_media_place();
    const long long target_ms = (long long)media.position_ms + delta_ms;
    if (delta_ms > 0 && skip_has_no_room(target_ms)) return;
    seek_media(target_ms > 0 ? (unsigned)target_ms : 0);
    return;
  }
  if (!playing || current.media != PLAYER_RECORDING || !delta_ms) return;
  word position_ms = 0;
  word total_ms = 0;
  if (!recording_position(&position_ms)) return;
  const int total_known = recording_total(&total_ms) && total_ms;
  long long target_ms = (long long)position_ms + delta_ms;
  const long long last_ms = total_known ? (long long)total_ms - SKIP_END_MARGIN_MS : target_ms;
  if (target_ms > last_ms) target_ms = last_ms;
  const int live_end = growing.followed && growing.written && current.growth_known;
  if (live_end && delta_ms > 0 && target_ms < position_ms) target_ms = position_ms;
  if (target_ms < 0) target_ms = 0;
  if (recording_over()) {
    if (delta_ms < 0) restart_recording_at((unsigned)target_ms);
    return;
  }
  const int rc = vendor_seek((int)target_ms);
  say("PLAYER SKIP DELTA_MS=%d FROM_MS=%u TO_MS=%lld RC=%d", delta_ms, position_ms, target_ms, rc);
  if (!rc) note_seek((unsigned)target_ms);
  if (!rc && current.paused) {
    publish_paused(0);
    if (trick_speed == 1) resume_tempo();
  }
  tempo_watch = (struct playback_watch){0};
  tempo_changed_ms = timeshift_now_ms();
  sample_position(1);
}

static int seek_to(unsigned request_id, unsigned start_ms) {
  int rc = -1;
  for (int attempt = 0; rc && attempt < SEEK_ATTEMPTS && !superseded(request_id); attempt++) {
    if (attempt && newer_request_within(request_id, SEEK_RETRY_US)) return 0;
    rc = vendor_seek((int)start_ms);
    say("PLAYER SEEK MS=%u ATTEMPT=%d RC=%d", start_ms, attempt, rc);
    if (rc == VENDOR_REFUSED) return 0;
  }
  return !rc && seek_landed(request_id, start_ms);
}

static int seek_landed(unsigned request_id, unsigned start_ms) {
  for (int check = 0; check < SEEK_CHECKS; check++) {
    if (newer_request_within(request_id, SEEK_RETRY_US)) return 0;
    word position_ms = 0;
    const int rc = vendor_place(&position_ms);
    say("PLAYER SEEK CHECK WANTED_MS=%u AT_MS=%u RC=%d", start_ms, position_ms, rc);
    const unsigned distance = position_ms > start_ms
      ? position_ms - start_ms
      : start_ms - position_ms;
    if (!rc && distance < SEEK_TOLERANCE_MS) return 1;
  }
  return 0;
}

static void publish(unsigned request_id, enum ui_player_state state, const char *message) {
  if (state == UI_PLAYER_IDLE || state == UI_PLAYER_FAILED) {
    sound_output_hold(SOUND_HOLD_PLAYER, 0);
  }
  pthread_mutex_lock(&player_lock);
  if (published.request != request_id) published.tempo_allowed = 0;
  published.request = request_id;
  published.state = state;
  snprintf(published.message, sizeof published.message, "%s", message);
  pthread_mutex_unlock(&player_lock);
}

static void mark_handled(unsigned request_id) {
  pthread_mutex_lock(&player_lock);
  handled = request_id;
  pthread_mutex_unlock(&player_lock);
}

static void toggle_pause(void) {
  if (pip.open) return;
  if (playing && current.media == PLAYER_LIVE) {
    toggle_live_pause();
    return;
  }
  if (!playing || current.media == PLAYER_LIVE || current.media == PLAYER_OWN_STREAM) return;
  const int pausing = !current.paused;
  if (!pausing && current.media == PLAYER_MEDIA) {
    resume_media();
    return;
  }
  if (pausing && current.media == PLAYER_MEDIA && stream_opening()) {
    hold_opening_media();
    return;
  }
  if (pausing && current.media == PLAYER_MEDIA) note_media_place();
  if (pausing && !wait_until_open()) {
    say("PLAYER PAUSE REFUSED STILL_OPENING");
    return;
  }
  if (pausing) rest_tempo();
  const int rc = pausing ? vendor_pause() : vendor_resume();
  say("PLAYER %s RC=%d", pausing ? "PAUSE" : "RESUME", rc);
  if (rc) {
    if (pausing && trick_speed == 1) resume_tempo();
    return;
  }
  waits_for_more = 0;
  publish_paused(pausing);
  if (!pausing && trick_speed == 1) resume_tempo();
}

static void publish_paused(int paused) {
  if (current.paused && !paused) last_seek.at_ms = timeshift_now_ms();
  pthread_mutex_lock(&player_lock);
  current.paused = paused;
  published.state = paused ? UI_PLAYER_PAUSED : UI_PLAYER_PLAYING;
  pthread_mutex_unlock(&player_lock);
  tell_film_picture();
}

static void apply_speed(int speed) {
  if (pip.open) return;
  if (playing && current.media == PLAYER_LIVE) {
    apply_live_speed(speed);
    return;
  }
  if (!playing || current.media != PLAYER_RECORDING) return;
  unsigned position_ms = 0;
  const int known = recording_position(&position_ms);
  if (known && current.growth_known && growing_recording_too_near(&growing, position_ms, speed)) {
    say("PLAYER SPEED=%d NEAR_THE_LIVE_END AT_MS=%u", speed, position_ms);
    speed = 1;
  }
  if (speed != 1) rest_tempo();
  if (set_trick(speed)) {
    if (trick_speed == 1 && !current.paused) resume_tempo();
    return;
  }
  if (speed == 1 && trick_speed != 1 && known) note_seek(position_ms);
  if (speed != 1) last_seek.waiting = 0;
  trick_speed = speed;
  waits_for_more = 0;
  pthread_mutex_lock(&player_lock);
  current.paused = 0;
  published.state = UI_PLAYER_PLAYING;
  pthread_mutex_unlock(&player_lock);
  if (speed != 1) return;
  resume_tempo();
  sample_position(1);
}

static void join_tempo(int percent) {
  if (!playing || current.media != PLAYER_RECORDING || !playback_tempo_known(percent)) return;
  tempo_pending = percent;
  tempo_due_ms = timeshift_now_ms() + TEMPO_JOIN_MS;
}

static void apply_due_tempo(void) {
  if (!tempo_pending || timeshift_now_ms() < tempo_due_ms) return;
  const int percent = tempo_pending;
  tempo_pending = 0;
  apply_tempo(percent);
}

static void apply_tempo(int percent) {
  if (!playing || current.media != PLAYER_RECORDING || !playback_tempo_known(percent)) return;
  if (percent == tempo_chosen) return;
  say("PLAYER TEMPO=%d FROM=%d", percent, tempo_chosen);
  tempo_chosen = percent;
  stereo_held = 1;
  tempo_sound_losses = 0;
  if (!current.paused && trick_speed == 1) run_at_chosen_tempo();
}

static int recording_position(unsigned *position_ms) {
  word vendor_ms = 0;
  const int known = !vendor_place(&vendor_ms);
  const int64_t now_ms = current.paused ? last_seek.at_ms : timeshift_now_ms();
  const struct playback_reading reading = {known, vendor_ms, video_pts(), now_ms};
  return playback_seek_position(&last_seek, &reading, position_ms);
}

static void note_seek(unsigned target_ms) {
  waits_for_more = 0;
  last_seek = (struct playback_seek){1, target_ms, video_pts(), timeshift_now_ms()};
}

static void run_at_chosen_tempo(void) {
  unsigned position_ms = 0;
  const int known = recording_position(&position_ms);
  playback_tempo_use(tempo_chosen);
  apply_surround_sound("TEMPO");
  restart_in_step(known, position_ms);
  tempo_watch = (struct playback_watch){0};
  tempo_changed_ms = timeshift_now_ms();
  tempo_watched_until_ms = tempo_changed_ms + TEMPO_WATCH_MS;
}

static void rest_tempo(void) {
  tempo_watched_until_ms = 0;
  if (playback_tempo() == PLAYBACK_TEMPO_NORMAL) return;
  playback_tempo_use(PLAYBACK_TEMPO_NORMAL);
  apply_surround_sound("TEMPO_REST");
}

static void resume_tempo(void) {
  if (tempo_chosen != PLAYBACK_TEMPO_NORMAL) run_at_chosen_tempo();
}

static void restart_in_step(int known, unsigned position_ms) {
  const int rc = known
    ? vendor_seek((int)position_ms)
    : ymm_decoder_setSTCTrickModeDisable(MAIN_DECODER_SLOT);
  if (known && !rc) note_seek(position_ms);
  say("PLAYER RESTART_IN_STEP AT_MS=%u KNOWN=%d RC=%d", position_ms, known, rc);
}

static void normal_clock(void) {
  if (!stereo_held || current.paused || trick_speed != 1) return;
  playback_tempo_use(PLAYBACK_TEMPO_NORMAL);
  say("PLAYER NORMAL_CLOCK RC=%d", ymm_decoder_setSTCTrickModeDisable(MAIN_DECODER_SLOT));
}

static void fall_to_normal(void) {
  pthread_mutex_lock(&player_lock);
  published.tempo_falls++;
  pthread_mutex_unlock(&player_lock);
}

static void forget_tempo(void) {
  tempo_chosen = PLAYBACK_TEMPO_NORMAL;
  stereo_held = 0;
  trick_speed = 1;
  waits_for_more = 0;
  tempo_pending = 0;
  last_seek = (struct playback_seek){0};
  tempo_watched_until_ms = 0;
  playback_tempo_use(PLAYBACK_TEMPO_NORMAL);
}

static void watch_tempo(void) {
  const int watched = playing && current.media == PLAYER_RECORDING && !current.paused &&
    trick_speed == 1 && !waits_for_more && timeshift_now_ms() < tempo_watched_until_ms;
  if (!watched) return;
  const struct playback_sight sight = {video_pts(), timeshift_now_ms() - tempo_changed_ms,
    published.position_ms, published.total_ms};
  if (!playback_tempo_stuck(&tempo_watch, &sight)) {
    keep_sound_at_tempo();
    return;
  }
  say("PLAYER TEMPO_STUCK CHOSEN=%d PTS=%u USES=%u", tempo_chosen, sight.pts, ++tempo_guard_uses);
  if (tempo_chosen != PLAYBACK_TEMPO_NORMAL) fall_to_normal();
  restart_recording_here();
}

static void keep_sound_at_tempo(void) {
  const unsigned wanted = (unsigned)tempo_chosen * 10;
  if (tempo_chosen == PLAYBACK_TEMPO_NORMAL || playback_tempo_sound_rate() == wanted) return;
  say("PLAYER TEMPO_SOUND_LOST RATE=%u LOSSES=%d", playback_tempo_sound_rate(), tempo_sound_losses);
  if (++tempo_sound_losses > TEMPO_SOUND_LOSS_LIMIT) {
    fall_to_normal();
    apply_tempo(PLAYBACK_TEMPO_NORMAL);
    return;
  }
  const int64_t until_ms = tempo_watched_until_ms;
  run_at_chosen_tempo();
  tempo_watched_until_ms = until_ms;
}

static void restart_recording_here(void) {
  unsigned at_ms = published.position_ms;
  unsigned seen_ms = 0;
  if (recording_position(&seen_ms)) at_ms = seen_ms;
  restart_recording_at(at_ms);
}

static void restart_recording_at(unsigned at_ms) {
  const struct playback before = current;
  const int held = stereo_held;
  char path[TARGET_TEXT];
  char message[96] = "";
  pthread_mutex_lock(&player_lock);
  snprintf(path, sizeof path, "%s", wanted_target);
  pthread_mutex_unlock(&player_lock);
  if (superseded(before.request)) return;
  normal_clock();
  forget_tempo();
  stereo_held = held;
  captions_stop();
  tell_recording_place(at_ms);
  begin_switch();
  const int stop_rc = vendor_stop();
  apply_surround_sound("START");
  const int failed = start_recording(before.request, path, at_ms, message, sizeof message);
  start_outputs();
  if (held && !failed) note_seek(at_ms);
  say("PLAYER RESTARTED_HERE AT_MS=%u STOP_RC=%d FAILED=%d", at_ms, stop_rc, failed);
  if (failed) {
    pthread_mutex_lock(&player_lock);
    playing = 0;
    pthread_mutex_unlock(&player_lock);
    publish(before.request, UI_PLAYER_FAILED, message);
    return;
  }
  pthread_mutex_lock(&player_lock);
  current.audio_pid_wanted = before.audio_pid_wanted;
  current.audio_pending = before.audio_pid_wanted != 0;
  current.audio_attempts = 0;
  pthread_mutex_unlock(&player_lock);
  publish_choices();
}

static void follow_tempo_limits(void) {
  if (!PLAYBACK_TEMPO_SWITCHED_ON) return;
  if (!playing || current.media != PLAYER_RECORDING) return;
  word status[DECODER_STATUS_WORDS] = {0};
  read_decoder_status(status);
  if (!(status[STATUS_STARTED] & 0xff) || !status[VIDEO_STATUS_HEIGHT]) return;
  const int fits = maker_can(MAKER_PLAYBACK_SPEED) && playback_tempo_fits_picture(status[VIDEO_STATUS_HEIGHT],
    status[VIDEO_STATUS_FRAME_RATE]);
  pthread_mutex_lock(&player_lock);
  const int changed = published.tempo_allowed != fits;
  published.tempo_allowed = fits;
  pthread_mutex_unlock(&player_lock);
  if (!changed) return;
  say("PLAYER TEMPO_ALLOWED=%d HEIGHT=%u RATE_CODE=%u", fits, status[VIDEO_STATUS_HEIGHT],
    status[VIDEO_STATUS_FRAME_RATE]);
}

static enum ui_surround_sound sound_choice(void) {
  return stereo_held ? UI_SURROUND_STEREO_ONLY : surround_choice;
}

static int set_trick(int speed) {
  const int rc = vendor_speed(speed);
  say("PLAYER SPEED=%d MODE=%d RC=%d", speed, vendor_speed_mode(speed), rc);
  return rc;
}

static void watch_live(void) {
  if (!playing || current.media != PLAYER_LIVE) return;
  if (pip.open && mosaic_sound_lost()) restore_lost_sound();
  shift_moves_by_itself = 1;
  if (shift.streaming) follow_stream();
  else if (shift.file_open) follow_buffer();
  shift_moves_by_itself = 0;
  if (!shift.active) timeshift_restart_with_space();
  publish_shift();
}

static void toggle_live_pause(void) {
  if (!shift.active) {
    if (!timeshift_ready()) {
      say("PLAYER SHIFT_NOT_READY");
      return;
    }
    hold_live();
    shift.paused = 1;
    shift.speed = 1;
    shift.paused_at_ms = timeshift_now_ms() - HOLD_BACKOFF_MS;
    shift.resume_known = shift.frozen_pts != 0;
    shift.resume_pts = shift.frozen_pts;
    show_live(UI_PLAYER_PAUSED);
    return;
  }
  if (shift.streaming && shift.paused) {
    resume_stream();
    return;
  }
  if (!shift.streaming) {
    play_stream_at(shift_position_ms(), shift.resume_known, shift.resume_pts);
    return;
  }
  if (stream_opening()) {
    hold_opening_stream();
    return;
  }
  read_stream_position();
  const int rc = vendor_pause();
  usleep(PICTURE_POLL_MS * 1000);
  shift.resume_pts = stream_place_pts();
  shift.resume_known = !rc && shift.resume_pts;
  say("PLAYER STREAM_PAUSE AT_MS=%lld POSITION_MS=%lld PTS=%u RC=%d",
    (long long)timeshift_now_ms(), (long long)shift.position_ms, shift.resume_pts, rc);
  if (rc) return;
  shift.paused = 1;
  show_live(UI_PLAYER_PAUSED);
}

static int stream_opening(void) {
  int mode = MODE_UNKNOWN;
  return !vendor_status(&mode) && mode == VENDOR_MODE_OPENING;
}

static int wait_until_open(void) {
  if (current.opened) return 1;
  int opening = stream_opening();
  for (int polls = FIRST_PICTURE_WAIT_MS / PICTURE_POLL_MS; opening && polls; polls--) {
    if (superseded(current.request)) return 0;
    usleep(PICTURE_POLL_MS * 1000);
    opening = stream_opening();
  }
  return !opening;
}

static void hold_opening_stream(void) {
  shift.resume_pts = stream_place_pts();
  shift.resume_known = shift.resume_pts != 0;
  shift.paused_at_ms = shift.position_ms;
  close_buffer();
  shift.paused = 1;
  say("PLAYER STREAM_HELD POSITION_MS=%lld PTS=%u", (long long)shift.position_ms,
    shift.resume_pts);
  show_live(UI_PLAYER_PAUSED);
}

static void resume_stream(void) {
  say("PLAYER STREAM_RESUME AT_MS=%lld POSITION_MS=%lld PAUSED_PTS=%u",
    (long long)timeshift_now_ms(), (long long)shift.position_ms, shift.resume_pts);
  shift.paused = 0;
  show_live(UI_PLAYER_PLAYING);
  play_stream_at(shift.position_ms, shift.resume_known, shift.resume_pts);
}

static void apply_live_speed(int speed) {
  if (!shift.active && (speed >= 1 || !timeshift_ready())) return;
  if (speed == 1) {
    if (shift.streaming && shift.paused) toggle_live_pause();
    else if (shift.active && !shift.streaming) {
      const word shown = shown_pts();
      play_stream_at(shift_position_ms(), shown != 0, shown);
    }
    return;
  }
  if (shift.file_open && !shift.streaming) {
    if (set_trick(speed)) return;
    shift.speed = speed;
    shift.paused = 0;
    show_live(UI_PLAYER_PLAYING);
    return;
  }
  const int64_t at_ms = shift.active ? shift_position_ms() : timeshift_now_ms() - REWIND_START_MS;
  leave_live();
  if (open_buffer(at_ms, speed)) return_to_live("NO_BUFFER");
  else show_live(UI_PLAYER_PLAYING);
}

static void skip_live(int64_t delta_ms) {
  if (!shift.active && (delta_ms > 0 || !timeshift_ready())) return;
  const int64_t now_ms = timeshift_now_ms();
  const int64_t target_ms = (shift.active ? shift_position_ms() : now_ms) + delta_ms;
  const word shown = shift.paused && shift.resume_known ? shift.resume_pts
    : shift.streaming ? stream_place_pts() : shown_pts();
  const word target_pts = shown + (word)(delta_ms * PTS_PER_MS);
  say("PLAYER SHIFT_SKIP DELTA_MS=%lld BEHIND_AFTER_MS=%lld PTS=%u TARGET_PTS=%u",
    (long long)delta_ms, (long long)(now_ms - target_ms), shown, target_pts);
  if (now_ms - target_ms < LIVE_EDGE_MS) {
    return_to_live("SKIPPED_TO_LIVE");
    return;
  }
  play_stream_at(target_ms, shown != 0, target_pts);
}

static int64_t shift_position_ms(void) {
  if (shift.streaming) read_stream_position();
  else if (shift.file_open) read_shift_position();
  else return shift.paused_at_ms;
  return shift.position_ms;
}

static void hold_live(void) {
  freeze_picture();
  volume_silence(1);
  shift.silenced = 1;
  shift.active = 1;
  shift.held = 1;
  say("PLAYER LIVE_HOLD AT_MS=%lld FROZEN=%d PTS=%u", (long long)timeshift_now_ms(), shift.frozen,
    shift.frozen_pts);
}

static void leave_live(void) {
  begin_switch();
  if (shift.held || !shift.active) {
    const int stopped = ys_dvb_play_stop();
    say("PLAYER LIVE_LEAVE AT_MS=%lld STOP=%d", (long long)timeshift_now_ms(), stopped);
  }
  shift.held = 0;
  shift.active = 1;
}

static void freeze_picture(void) {
  if (shift.frozen) return;
  shift.frozen_pts = video_pts();
  shift.frozen = !ymm_decoder_setVideoFreeze(1);
}

static void begin_switch(void) {
  freeze_picture();
  if (shift.switching) return;
  shift.switching = 1;
  shift.switch_began_ms = timeshift_now_ms();
  word status[DECODER_STATUS_WORDS] = {0};
  read_decoder_status(status);
  shift.displayed_before = status[STATUS_DISPLAYED];
  outputs_kept = 0;
  keeping_outputs = 1;
  if (!shift.silenced) {
    volume_silence(1);
    shift.silenced = 1;
  }
  const int mode = set_change_mode(CHANGE_MODE_HOLD_UNTIL_FIRST_PICTURE);
  say("PLAYER SWITCH_BEGIN AT_MS=%lld HOLD_RC=%d", (long long)shift.switch_began_ms, mode);
}

static void end_switch(void) {
  if (!shift.switching) return;
  shift.switching = 0;
  keeping_outputs = 0;
  __atomic_store_n(&keep_outputs_until_ms, timeshift_now_ms() + KEEP_OUTPUTS_GRACE_MS,
    __ATOMIC_RELAXED);
  const int mode = set_change_mode(CHANGE_MODE_MUTE);
  say("PLAYER SWITCH_END AT_MS=%lld MODE_RC=%d OUTPUTS_KEPT=%d", (long long)timeshift_now_ms(),
    mode,
    outputs_kept);
}

static int settle_picture(int fresh_decoder) {
  if (!shift.frozen && !shift.switching) return 0;
  const int unfreeze = shift.frozen ? ymm_decoder_setVideoFreeze(0) : 0;
  shift.frozen = 0;
  int waited_ms = 0;
  int fresh = 0;
  int shown = !fresh_decoder;
  word pts = video_pts();
  while (!shown && waited_ms < FIRST_PICTURE_WAIT_MS && !press_ends_wait(waited_ms)) {
    usleep(PICTURE_POLL_MS * 1000);
    waited_ms += PICTURE_POLL_MS;
    shown = new_picture_shown(&fresh, &pts);
    tell_film_start();
  }
  end_switch();
  const int64_t now_ms = timeshift_now_ms();
  const int32_t error_pts = (int32_t)(pts - shift.target_pts);
  say("PLAYER PICTURE_SETTLED AT_MS=%lld SHOWN=%d WAITED_MS=%d SWITCH_MS=%lld PTS=%u TARGETED=%d "
    "TARGET_PTS=%u ERROR_MS=%d START_PTS_RC=%d UNFREEZE=%d", (long long)now_ms, shown, waited_ms,
    (long long)(now_ms - shift.switch_began_ms), pts, shift.target_known,
    shift.target_known ? shift.target_pts : 0, shift.target_known ? error_pts / PTS_PER_MS : 0,
    start_pts_rc, unfreeze);
  const int missed = fresh_decoder && !shown && shift.target_known && !press_ends_wait(waited_ms);
  if (fresh_decoder && shown) wait_for_motion(pts, shift.switch_began_ms);
  shift.target_known = 0;
  shift.target_pts = 0;
  start_pts_rc = 0;
  return missed;
}

static void wait_for_motion(word first_pts, int64_t began_ms) {
  int waited_ms = 0;
  word pts = video_pts();
  while (waited_ms < MOTION_WAIT_MS && (pts == first_pts || !pts) &&
    !superseded(current.request)) {
    usleep(MOTION_POLL_MS * 1000);
    waited_ms += MOTION_POLL_MS;
    pts = video_pts();
  }
  const int64_t now_ms = timeshift_now_ms();
  say("PLAYER MOTION AT_MS=%lld SINCE_KEY_MS=%lld HELD_MS=%d FROM_PTS=%u PTS=%u STEP_MS=%d",
    (long long)now_ms, (long long)(now_ms - began_ms), waited_ms, first_pts, pts,
    (int)((int32_t)(pts - first_pts) / PTS_PER_MS));
}

static void play_stream(int64_t at_ms) {
  play_stream_at(at_ms, 0, 0);
}

static void play_stream_at(int64_t at_ms, int target_known, word target_pts) {
  leave_live();
  if (open_stream(at_ms, target_known, target_pts)) return_to_live("NO_BUFFER");
  else show_live(UI_PLAYER_PLAYING);
}

static int open_stream(int64_t at_ms, int target_known, word target_pts) {
  struct timeshift_picture picture = {0};
  const int by_picture = target_known && !timeshift_find_picture(target_pts, &picture);
  const int64_t wanted_ms = by_picture ? picture.at_ms : at_ms;
  struct timeshift_spot spot;
  if (timeshift_find(wanted_ms, &spot)) {
    say("PLAYER SHIFT_NO_BUFFER");
    return 1;
  }
  const int64_t from_ms = by_picture ? picture.at_ms : spot.started_ms + spot.offset_ms;
  tell_live_place(from_ms, 1);
  begin_switch();
  close_buffer();
  char url[128];
  if (by_picture) snprintf(url, sizeof url, STREAM_PICTURE_URL, picture.segment, picture.offset);
  else snprintf(url, sizeof url, STREAM_URL, (long long)from_ms);
  shift.target_known = by_picture;
  shift.target_pts = by_picture ? target_pts : 0;
  if (by_picture) arm_start_pts(target_pts);
  shift.pts_before_open = video_pts();
  ys_set_audio_all_change();
  const int64_t started_ms = timeshift_now_ms();
  const int rc = vendor_start(url);
  say("PLAYER STREAM_OPEN AT_MS=%lld FROM_MS=%lld BEHIND_MS=%lld TARGETED=%d TARGET_PTS=%u "
    "PICTURE_PTS=%u LEAD_MS=%d SEGMENT=%u OFFSET=%llu RC=%d", (long long)started_ms,
    (long long)from_ms, (long long)(started_ms - from_ms), by_picture, shift.target_pts,
    picture.pts, by_picture ? (int)((int32_t)(target_pts - picture.pts) / PTS_PER_MS) : 0,
    by_picture ? picture.segment : spot.segment, picture.offset, rc);
  if (rc) {
    start_pts_armed = 0;
    shift.target_known = 0;
    return 1;
  }
  shift.file_open = 1;
  shift.streaming = 1;
  shift.spot = spot;
  shift.stream_from_ms = from_ms;
  shift.playtime_ms = 0;
  shift.stream_ticks = 0;
  shift.resume_known = 0;
  shift.last_shown_pts = shift.target_pts;
  if (start_outputs()) retry_untargeted();
  mark_audio_pending();
  apply_audio_choice("STREAM_OPEN");
  return 0;
}

static void retry_untargeted(void) {
  say("PLAYER TARGET_MISSED FROM_MS=%lld", (long long)shift.stream_from_ms);
  open_stream(shift.stream_from_ms, 0, 0);
}

static void arm_start_pts(word pts) {
  start_pts_rc = 0;
  start_pts_target = pts;
  start_pts_armed = 1;
}

static int start_outputs(void) {
  ys_gpio78_mute_control(0);
  yhw_vout_setOutputStatus(VOUT_AUDIO_A, 1);
  yhw_vout_setOutputStatus(VOUT_AUDIO_B, 1);
  const int missed = settle_picture(1);
  start_pts_armed = 0;
  if (!shift.silenced) return missed;
  volume_silence(0);
  shift.silenced = 0;
  return missed;
}

static int new_picture_shown(int *fresh, word *pts) {
  word status[DECODER_STATUS_WORDS] = {0};
  read_decoder_status(status);
  *pts = status[VIDEO_STATUS_PTS];
  const word displayed = status[STATUS_DISPLAYED];
  if (!status[STATUS_STARTED] || !displayed || displayed < shift.displayed_before) *fresh = 1;
  return *fresh && status[STATUS_STARTED] && displayed;
}

static void read_decoder_status(word *status) {
  mosaic_main_decoder_status(status);
}

static int set_change_mode(word mode) {
  void *decoder = maker_handle(MAKER_VIDEO_DECODER);
  if (!decoder || !maker_can(MAKER_HELD_PICTURE)) return -1;
  word settings[DECODER_SETTINGS_WORDS] = {0};
  NEXUS_VideoDecoder_GetSettings(decoder, settings);
  settings[DECODER_CHANGE_MODE_WORD] = mode;
  return NEXUS_VideoDecoder_SetSettings(decoder, settings);
}

static int read_stream_position(void) {
  if (shift.paused) return 0;
  word playtime_ms = 0;
  if (vendor_place(&playtime_ms)) return 0;
  if (playtime_ms + STREAM_JUMP_MS < shift.playtime_ms) return 1;
  shift.playtime_ms = playtime_ms;
  shift.position_ms = shift.stream_from_ms + (int64_t)playtime_ms;
  return 0;
}

static void follow_stream(void) {
  const word shown = video_pts();
  const int restarted = read_stream_position();
  if (!restarted) keep_shown_pts(shown);
  const int logging = !(shift.stream_ticks++ % STREAM_LOG_TICKS);
  if (logging || restarted) {
    say("PLAYER STREAM_TICK POSITION_MS=%lld BEHIND_MS=%lld PLAYTIME_MS=%u PAUSED=%d "
      "RESTARTED=%d PTS=%u", (long long)(shift.position_ms - shift.spot.started_ms),
      (long long)(timeshift_now_ms() - shift.position_ms), shift.playtime_ms, shift.paused,
      restarted, video_pts());
  }
  if (!restarted && kept_part_is_over()) {
    return_to_live("BUFFER_END");
    return;
  }
  if (!restarted) return;
  const word place_pts = stream_place_pts();
  play_stream_at(shift.position_ms, place_pts != 0, place_pts);
}

static int kept_part_is_over(void) {
  if (shift.paused || timeshift_ready()) {
    shift.still_ticks = 0;
    return 0;
  }
  return playback_stuck(shift.position_ms - shift.stream_from_ms);
}

static word stream_place_pts(void) {
  const word shown = video_pts();
  struct timeshift_picture picture;
  const int found = shown && !timeshift_find_picture(shown, &picture);
  const struct timeshift_stream_view view = {
    .shown_pts = shown,
    .pts_before_open = shift.pts_before_open,
    .kept_pts = shift.last_shown_pts,
    .shown_found = found,
    .shown_at_ms = found ? picture.at_ms + (int32_t)(shown - picture.pts) / PTS_PER_MS : 0,
    .position_ms = shift.position_ms,
  };
  return timeshift_place_pts(&view);
}

static int open_buffer(int64_t at_ms, int speed) {
  struct timeshift_spot spot;
  if (timeshift_find(at_ms, &spot)) {
    say("PLAYER SHIFT_NO_BUFFER");
    return 1;
  }
  return open_spot(&spot, speed);
}

static int open_spot(const struct timeshift_spot *spot, int speed) {
  tell_live_place(spot->started_ms + spot->offset_ms, speed);
  begin_switch();
  shift.last_shown_pts = 0;
  shift.pts_before_open = 0;
  close_buffer();
  char url[TIMESHIFT_PATH_TEXT + 16];
  snprintf(url, sizeof url, "file://%s", spot->path);
  ys_set_audio_all_change();
  const int rc = vendor_start(url);
  word total_ms = 0;
  const int total_rc = rc ? -1 : vendor_total(&total_ms);
  say("PLAYER SHIFT_OPEN SEGMENT=%u OFFSET_MS=%lld AVAILABLE_MS=%lld CLOSED=%d TOTAL_MS=%u "
    "TOTAL_RC=%d SPEED=%d RC=%d", spot->segment, (long long)spot->offset_ms,
    (long long)spot->available_ms, spot->closed,
    total_ms, total_rc, speed, rc);
  if (rc) return 1;
  shift.file_open = 1;
  shift.streaming = 0;
  shift.spot = *spot;
  shift.opened_closed = spot->closed;
  shift.total_ms = total_rc ? 0 : total_ms;
  shift.last_offset_ms = spot->offset_ms;
  shift.still_ticks = 0;
  if (spot->offset_ms > SEEK_MIN_MS) seek_to(current.request, (unsigned)spot->offset_ms);
  if (speed != 1) set_trick(speed);
  start_outputs();
  mark_audio_pending();
  apply_audio_choice("BUFFER_OPEN");
  return 0;
}

static void close_buffer(void) {
  if (!shift.file_open) return;
  say("PLAYER SHIFT_CLOSE SEGMENT=%u STREAMING=%d RC=%d", shift.spot.segment, shift.streaming,
    vendor_stop());
  shift.file_open = 0;
  shift.streaming = 0;
}

static void read_shift_position(void) {
  word position_ms = 0;
  if (vendor_place(&position_ms)) return;
  shift.position_ms = shift.spot.started_ms + (int64_t)position_ms;
}

static void follow_buffer(void) {
  read_shift_position();
  shown_pts();
  if (shift.paused) return;
  word total_ms = 0;
  if (!vendor_total(&total_ms)) shift.total_ms = total_ms;
  const int known = !timeshift_refresh(shift.spot.segment, &shift.spot);
  const int64_t position_ms = shift.position_ms - shift.spot.started_ms;
  const int64_t behind_ms = timeshift_now_ms() - shift.position_ms;
  const int64_t margin_ms = SHIFT_MARGIN_MS * (abs(shift.speed) > 1 ? abs(shift.speed) : 1);
  say("PLAYER SHIFT_TICK SEGMENT=%u POSITION_MS=%lld TOTAL_MS=%u AVAILABLE_MS=%lld CLOSED=%d "
    "BEHIND_MS=%lld SPEED=%d", shift.spot.segment, (long long)position_ms, shift.total_ms,
    (long long)shift.spot.available_ms, shift.spot.closed, (long long)behind_ms, shift.speed);
  const int stuck = playback_stuck(position_ms);
  if (shift.speed == 1) {
    const word shown = shown_pts();
    play_stream_at(shift.position_ms, shown != 0, shown);
    return;
  }
  if (shift.speed < 0) {
    if (stuck || position_ms <= margin_ms) step_back(known);
    return;
  }
  const int64_t opened_ms = shift.total_ms ? (int64_t)shift.total_ms : shift.spot.available_ms;
  const int64_t limit_ms = opened_ms < shift.spot.available_ms
    ? opened_ms
    : shift.spot.available_ms;
  const int64_t end_margin_ms = shift.opened_closed ? SHIFT_TICK_MS * shift.speed : margin_ms;
  if (!stuck && position_ms + end_margin_ms < limit_ms) return;
  if (shift.opened_closed || !known) {
    step_forward(known, shift.position_ms);
    return;
  }
  if (behind_ms < LIVE_EDGE_MS + margin_ms) {
    return_to_live("CAUGHT_UP");
    return;
  }
  struct timeshift_spot again = shift.spot;
  again.offset_ms = position_ms;
  if (open_spot(&again, shift.speed)) return_to_live("REOPEN_FAILED");
}

static int playback_stuck(int64_t offset_ms) {
  const int still = llabs(offset_ms - shift.last_offset_ms) < STILL_TOLERANCE_MS;
  shift.last_offset_ms = offset_ms;
  shift.still_ticks = still ? shift.still_ticks + 1 : 0;
  return shift.still_ticks >= STILL_TICKS;
}

static void step_forward(int known, int64_t at_ms) {
  struct timeshift_spot next;
  const int missing = known ? timeshift_neighbour(shift.spot.segment, 1, &next)
    : timeshift_find(at_ms, &next);
  if (missing) {
    return_to_live("BUFFER_END");
    return;
  }
  if (open_spot(&next, shift.speed)) return_to_live("OPEN_FAILED");
}

static void step_back(int known) {
  struct timeshift_spot previous;
  if (known && !timeshift_neighbour(shift.spot.segment, -1, &previous)) {
    previous.offset_ms -= REWIND_EDGE_MS;
    if (open_spot(&previous, shift.speed)) return_to_live("OPEN_FAILED");
    return;
  }
  say("PLAYER SHIFT_OLDEST");
  play_stream(timeshift_oldest_ms());
}

static void return_to_live(const char *reason) {
  if (!shift.active) return;
  if (!shift.held) begin_switch();
  tell_live_again();
  close_buffer();
  const int held = shift.held;
  const int started = held ? 0 : start_decoder(&current, NULL);
  settle_picture(!held);
  if (shift.silenced) volume_silence(0);
  memset(&shift, 0, sizeof shift);
  say("PLAYER LIVE_RETURN REASON=%s HELD=%d RC=%d", reason, held, started);
  if (!held) mark_audio_pending();
  apply_audio_choice("LIVE_RETURN");
  if (!started) {
    show_live(UI_PLAYER_PLAYING);
    return;
  }
  const unsigned id = current.request;
  stop_playback();
  publish(id, UI_PLAYER_FAILED, "The decoder did not start");
}

static void show_live(enum ui_player_state state) {
  pthread_mutex_lock(&player_lock);
  published.state = state;
  pthread_mutex_unlock(&player_lock);
  publish_shift();
}

static void tell_live_place(int64_t at_ms, int speed) {
  shift.position_ms = at_ms;
  shift.paused_at_ms = at_ms;
  shift.paused = 0;
  shift.speed = speed;
  settle_wishes_without_a_key();
  show_live(UI_PLAYER_PLAYING);
}

static void tell_live_again(void) {
  shift.active = 0;
  shift.paused = 0;
  shift.speed = 1;
  settle_wishes_without_a_key();
  show_live(UI_PLAYER_PLAYING);
}

static void settle_wishes_without_a_key(void) {
  if (shift_moves_by_itself) settle_wishes();
}

static void publish_shift(void) {
  struct ui_timeshift view;
  describe_shift(&view);
  const int live = playing && current.media == PLAYER_LIVE && !shift.active;
  pthread_mutex_lock(&player_lock);
  published.timeshift = view;
  published.watching_live = live;
  pthread_mutex_unlock(&player_lock);
}

static void describe_shift(struct ui_timeshift *out) {
  memset(out, 0, sizeof *out);
  if (!playing || current.media != PLAYER_LIVE) return;
  out->ready = timeshift_ready();
  out->disk_full = timeshift_disk_full();
  out->shifted = shift.active;
  out->paused = shift.paused;
  out->speed = shift.paused || !shift.speed ? 1 : shift.speed;
  out->kept_since = timeshift_kept_since((int64_t)time(NULL));
  if (!shift.active) return;
  const int64_t now_ms = timeshift_now_ms();
  const int64_t since_ms = shift.file_open ? shift.position_ms : shift.paused_at_ms;
  const int64_t behind_ms = now_ms - since_ms;
  const int64_t oldest_ms = timeshift_oldest_ms();
  out->behind_seconds = behind_ms > 0 ? (int)((behind_ms + 500) / 1000) : 0;
  out->buffered_seconds = oldest_ms < 0 ? 0 : (int)((now_ms - oldest_ms + 500) / 1000);
}

static word shown_pts(void) {
  keep_shown_pts(video_pts());
  return shift.last_shown_pts;
}

static void keep_shown_pts(word pts) {
  if (pts && pts != shift.pts_before_open) shift.last_shown_pts = pts;
}

static word video_pts(void) {
  word status[DECODER_STATUS_WORDS] = {0};
  read_decoder_status(status);
  return status[VIDEO_STATUS_PTS];
}

static int start_recording(unsigned request_id, const char *path, unsigned start_ms, char *message,
  size_t size) {
  char url[TARGET_TEXT + 64];
  snprintf(url, sizeof url, "file://%s%s", RECORDINGS_ROOT, path);
  ys_set_audio_all_change();
  const int rc = vendor_start(url);
  say("PLAYER RECORDING URL=%s RC=%d", url, rc);
  if (rc) {
    snprintf(message, size, "This recording can't be played");
    return 1;
  }
  ys_gpio78_mute_control(0);
  yhw_vout_setOutputStatus(VOUT_AUDIO_A, 1);
  yhw_vout_setOutputStatus(VOUT_AUDIO_B, 1);
  struct ts_tracks tracks;
  const int tracks_rc = read_file_tracks(url + strlen("file://"), &tracks);
  pthread_mutex_lock(&player_lock);
  memset(&current, 0, sizeof current);
  current.media = PLAYER_RECORDING;
  current.started_ms = timeshift_now_ms();
  current.request = request_id;
  current.tracks = tracks;
  prefer_audio(&current);
  playing = 1;
  pthread_mutex_unlock(&player_lock);
  say("PLAYER RECORDING_TRACKS RC=%d AUDIO=%d TELETEXT=%u PAGE=%x", tracks_rc, tracks.audio_count,
    tracks.teletext_pid, tracks.subtitle_page);
  publish_choices();
  captions_watch_recording(url + strlen("file://"), tracks.teletext_pid, tracks.subtitle_page);
  note_seek(start_ms);
  const int trusted = !start_ms || seek_to(request_id, start_ms);
  pthread_mutex_lock(&player_lock);
  current.position_trusted = trusted;
  pthread_mutex_unlock(&player_lock);
  apply_audio_choice("RECORDING_START");
  return 0;
}

static int start_media(unsigned request_id, unsigned session, unsigned start_ms, char *message,
  size_t size) {
  struct media_session_view view;
  media = (struct media_play){.session = session};
  if (media_session_read(session, &view)) {
    snprintf(message, size, "This file can't play");
    return 1;
  }
  media.has_video = view.facts.kind == MEDIA_VIDEO;
  pthread_mutex_lock(&player_lock);
  memset(&current, 0, sizeof current);
  current.media = PLAYER_MEDIA;
  current.request = request_id;
  current.position_trusted = 1;
  show_media_tracks(&view.facts);
  published.ended_request = 0;
  playing = 1;
  pthread_mutex_unlock(&player_lock);
  if (open_media(start_ms, 0)) {
    snprintf(message, size, "This file can't play");
    stop_playback();
    return 1;
  }
  ys_gpio78_mute_control(0);
  yhw_vout_setOutputStatus(VOUT_AUDIO_A, 1);
  yhw_vout_setOutputStatus(VOUT_AUDIO_B, 1);
  publish_choices();
  return 0;
}

static void show_media_tracks(const struct media_facts *facts) {
  struct ts_tracks *tracks = &current.tracks;
  for (int i = 0; i < facts->audio_count && i < TS_AUDIO_LIMIT; i++) {
    struct ts_audio_track *track = &tracks->audio[tracks->audio_count++];
    track->pid = (uint16_t)(i + 1);
    snprintf(track->codec, sizeof track->codec, "%s", facts->audio[i].codec);
    snprintf(track->language, sizeof track->language, "%.3s", facts->audio[i].language);
    track->description = facts->audio[i].described;
  }
  tracks->teletext_pid = facts->subtitle_count || facts->subtitle_file;
  if (facts->first_audio >= 0 && facts->first_audio < tracks->audio_count) {
    current.audio_pid_wanted = tracks->audio[facts->first_audio].pid;
  }
}

static int open_media(unsigned from_ms, unsigned after_ms) {
  const unsigned run = media_session_next_run(media.session);
  captions_watch_media();
  char url[TARGET_TEXT];
  snprintf(url, sizeof url, MEDIA_URL, media.session, run, from_ms, after_ms);
  media.old_pts = media.has_video ? video_pts() : 0;
  media.picture_came = 0;
  media.start_told = 0;
  media.followed_ms = timeshift_now_ms();
  ys_set_audio_all_change();
  const int rc = run ? vendor_start(url) : -1;
  say("PLAYER MEDIA OPEN SESSION=%u RUN=%u FROM_MS=%u AFTER_MS=%u RC=%d", media.session, run,
    from_ms, after_ms, rc);
  media.from_ms = from_ms;
  media.position_ms = from_ms;
  media.still_ticks = 0;
  tell_film_picture();
  return rc;
}

static void apply_media_request(int seek_wanted, unsigned to_ms) {
  if (media_requests_done == media_requests && !seek_wanted) return;
  pthread_mutex_lock(&player_lock);
  if (handled != requested) {
    pthread_mutex_unlock(&player_lock);
    return;
  }
  media_requests_done = media_requests;
  const int subtitle_wanted = media_subtitle_wanted;
  const int subtitle = wanted_media_subtitle;
  media_subtitle_wanted = 0;
  pthread_mutex_unlock(&player_lock);
  if (!playing || current.media != PLAYER_MEDIA) return;
  const int subtitle_changed = subtitle_wanted && take_subtitles(subtitle);
  if (seek_wanted || subtitle_changed) seek_media(seek_wanted ? to_ms : media.position_ms);
}

static int take_subtitles(int id) {
  struct media_session_view view;
  if (media_session_read(media.session, &view) || view.subtitle == id) return 0;
  const int known = (id >= 0 && id < view.facts.subtitle_count) ||
    (id == MEDIA_SUBTITLE_FILE && view.facts.subtitle_file);
  if (!known) return 0;
  media_session_choose(media.session, view.audio, id);
  publish_choices();
  return 1;
}

static void seek_media(unsigned to_ms) {
  struct media_session_view view;
  if (media_session_read(media.session, &view)) return;
  const unsigned length_ms = view.facts.length_ms;
  if (length_ms && to_ms + SKIP_END_MARGIN_MS > length_ms) {
    to_ms = length_ms > SKIP_END_MARGIN_MS ? length_ms - SKIP_END_MARGIN_MS : 0;
  }
  const unsigned here_ms = media.position_ms;
  const int forward = to_ms > here_ms + MEDIA_SKIP_BACK_MS;
  if (to_ms < here_ms) media_session_forget_last_key(media.session);
  reopen_media(to_ms, forward ? here_ms : 0);
}

static int skip_has_no_room(long long target_ms) {
  struct media_session_view view;
  if (media_session_read(media.session, &view)) return 0;
  const int past_last_key = media.has_video && view.last_key_known &&
    media.position_ms >= view.last_key_ms;
  if (past_last_key) return 1;
  if (!view.facts.length_ms) return 0;
  const long long last_ms = (long long)view.facts.length_ms - SKIP_END_MARGIN_MS;
  return target_ms > last_ms && media.position_ms + SKIP_END_MARGIN_MS > last_ms;
}

static void resume_media(void) {
  struct media_session_view view;
  if (media_session_read(media.session, &view)) return;
  say("PLAYER MEDIA RESUME AT_MS=%u", media.position_ms);
  const unsigned here_ms = media.position_ms ? media.position_ms + PLACE_ROUNDING_MS : 0;
  reopen_media(here_ms > media.from_ms ? here_ms : media.from_ms, 0);
}

static void hold_opening_media(void) {
  media_session_cut(media.session);
  say("PLAYER MEDIA HELD AT_MS=%u RC=%d", media.position_ms, vendor_stop());
  publish_paused(1);
}

static void reopen_media(unsigned from_ms, unsigned after_ms) {
  publish_paused(0);
  if (media.has_video) begin_switch();
  media_session_cut(media.session);
  say("PLAYER MEDIA CLOSE RC=%d", vendor_stop());
  const int failed = open_media(from_ms, after_ms);
  struct media_session_view view;
  if (!failed && !media_session_read(media.session, &view)) publish_media_place(&view);
  if (media.has_video) start_outputs();
  media.followed_ms = timeshift_now_ms();
  if (failed) end_media(0, "This file can't play");
}

static void follow_media(void) {
  if (!playing || current.media != PLAYER_MEDIA) return;
  struct media_session_view view;
  if (media_session_read(media.session, &view)) return;
  media.followed_ms = timeshift_now_ms();
  const unsigned before_ms = media.position_ms;
  if (!current.paused) read_media_position(&view);
  tell_film_picture();
  const int still = media.position_ms == before_ms && !current.paused;
  media.still_ticks = still ? media.still_ticks + 1 : 0;
  publish_media_place(&view);
  if (++media.ticks % MEDIA_NOTE_TICKS == 0) {
    say("PLAYER MEDIA POSITION MS=%u TOTAL_MS=%u STARTED=%d SENT_ALL=%d FAILED=%d STILL=%d",
      media.position_ms, view.facts.length_ms, view.started, view.sent_all, view.failed,
      media.still_ticks);
    note_media_progress(0);
  }
  if (media.still_ticks < MEDIA_STILL_TICKS) return;
  if (view.sent_all) end_media(1, "");
  else if (view.failed) end_media(0, !view.place_gone ? "This file stopped early"
    : media_place_is_home(view.place) ? "The device is not on the network"
    : "The USB stick was removed");
}

static void publish_media_place(const struct media_session_view *view) {
  const int before_picture = media.has_video && !media.picture_came;
  const int at_start = before_picture && view->started;
  const int paused_with_no_place = current.paused && published.position_request != current.request;
  if (before_picture && !at_start && !paused_with_no_place) return;
  if (at_start && !media.start_told) {
    media.start_told = 1;
    media.start_told_ms = timeshift_now_ms();
  }
  pthread_mutex_lock(&player_lock);
  published.position_request = current.request;
  published.position_ms = at_start ? view->start_ms : media.position_ms;
  published.total_ms = view->facts.length_ms;
  published.position_samples++;
  pthread_mutex_unlock(&player_lock);
}

static int film_picture_waits(void) {
  const int too_long = media.start_told &&
    timeshift_now_ms() - media.start_told_ms >= FILM_PICTURE_LIMIT_MS;
  return playing && current.media == PLAYER_MEDIA && media.has_video && !media.picture_came &&
    !too_long && !current.paused;
}

static void look_for_the_film_picture(void) {
  const word pts = video_pts();
  if (!media.start_told || !pts || pts == media.old_pts) return;
  media.picture_came = 1;
  tell_film_picture();
}

static void tell_film_picture(void) {
  const int waits = film_picture_waits();
  pthread_mutex_lock(&player_lock);
  published.picture_waits = waits;
  pthread_mutex_unlock(&player_lock);
}

static void tell_film_start(void) {
  struct media_session_view view;
  const int due = playing && current.media == PLAYER_MEDIA && !media.start_told;
  if (due && !media_session_read(media.session, &view)) publish_media_place(&view);
}

static void note_media_place(void) {
  struct media_session_view view;
  if (!media_session_read(media.session, &view)) read_media_position(&view);
}

static void read_media_position(const struct media_session_view *view) {
  if (!view->started) return;
  const word pts = media.has_video ? video_pts() : 0;
  if (pts && pts != media.old_pts) media.picture_came = 1;
  if (pts && media.picture_came) {
    const unsigned at_ms = pts / PTS_PER_MS;
    const unsigned film_ms = at_ms > MEDIA_HELPER_LEAD_MS ? at_ms - MEDIA_HELPER_LEAD_MS : 0;
    const int before_key = film_ms < view->start_ms &&
      view->start_ms - film_ms < FIRST_PICTURES_MS;
    const unsigned place_ms = before_key ? view->start_ms : film_ms;
    if (media_position_known(place_ms, view->facts.length_ms)) media.position_ms = place_ms;
    return;
  }
  if (media.has_video && view->start_ms > media.position_ms) media.position_ms = view->start_ms;
  word playtime_ms = 0;
  if (media.has_video || vendor_place(&playtime_ms)) return;
  if (!media_position_known(playtime_ms, view->facts.length_ms)) return;
  const unsigned song_ms = view->start_ms + playtime_ms;
  if (media_position_known(song_ms, view->facts.length_ms)) media.position_ms = song_ms;
}

static void note_media_progress(int finished) {
  struct media_session_view view;
  if (media_session_read(media.session, &view) || view.facts.kind != MEDIA_VIDEO) return;
  const unsigned length_ms = view.facts.length_ms;
  if (finished) media_progress_note_finished(view.bytes, view.name, length_ms);
  else media_progress_note(view.bytes, view.name, media.position_ms, length_ms);
}

static void end_media(int finished, const char *message) {
  const unsigned ended = current.request;
  media.finished = finished;
  stop_playback();
  publish(ended, finished ? UI_PLAYER_IDLE : UI_PLAYER_FAILED, message);
  pthread_mutex_lock(&player_lock);
  published.ended_request = ended;
  pthread_mutex_unlock(&player_lock);
  say("PLAYER MEDIA ENDED FINISHED=%d MESSAGE=%s", finished, message);
}

static void stop_media(void) {
  media_session_cut(media.session);
  say("PLAYER STOP MEDIA RC=%d", vendor_stop());
  if (shift.frozen) ymm_decoder_setVideoFreeze(0);
  end_switch();
  if (shift.silenced) volume_silence(0);
  memset(&shift, 0, sizeof shift);
  note_media_progress(media.finished);
  media_session_close(media.session);
  media = (struct media_play){0};
  tell_film_picture();
}

static int start_own_stream(unsigned request_id, const char *id, char *message, size_t size) {
  static const struct own_stream_player hands = {open_own_stream, close_own_stream,
    timeshift_now_ms, wall_seconds, library_streams_changed};
  pthread_mutex_lock(&player_lock);
  memset(&current, 0, sizeof current);
  current.media = PLAYER_OWN_STREAM;
  current.request = request_id;
  playing = 1;
  pthread_mutex_unlock(&player_lock);
  if (own_stream_player_begin(&hands, id)) {
    snprintf(message, size, "This stream is no longer in the list");
    stop_playback();
    return 1;
  }
  follow_own_stream();
  ys_gpio78_mute_control(0);
  yhw_vout_setOutputStatus(VOUT_AUDIO_A, 1);
  yhw_vout_setOutputStatus(VOUT_AUDIO_B, 1);
  publish_choices();
  return 0;
}

static void follow_own_stream(void) {
  if (!playing || current.media != PLAYER_OWN_STREAM) return;
  struct ui_stream_now now;
  own_stream_player_follow(&now);
  pthread_mutex_lock(&player_lock);
  published.stream = now;
  if (now.state != UI_STREAM_CONNECTING) published.state = UI_PLAYER_PLAYING;
  pthread_mutex_unlock(&player_lock);
}

static int open_own_stream(const char *url) {
  ys_set_audio_all_change();
  const int rc = vendor_start(url);
  say("PLAYER OWN_STREAM OPEN URL=%s RC=%d", url, rc);
  return rc;
}

static void close_own_stream(void) {
  say("PLAYER OWN_STREAM CLOSE RC=%d", vendor_stop());
}

static int64_t wall_seconds(void) {
  return (int64_t)time(NULL);
}

static const char *media_name(enum player_media which) {
  if (which == PLAYER_OWN_STREAM) return "stream";
  return which == PLAYER_RECORDING ? "recording" : which == PLAYER_MEDIA ? "media" : "live";
}

static void stop_playback(void) {
  if (!playing) return;
  captions_stop();
  sample_position(1);
  if (current.media == PLAYER_OWN_STREAM) {
    own_stream_player_end();
    pthread_mutex_lock(&player_lock);
    memset(&published.stream, 0, sizeof published.stream);
    pthread_mutex_unlock(&player_lock);
  } else if (current.media == PLAYER_MEDIA) {
    stop_media();
  } else if (current.media == PLAYER_RECORDING) {
    normal_clock();
    forget_tempo();
    say("PLAYER STOP RECORDING RC=%d", vendor_stop());
  } else {
    if (pip.open) end_pip("", 0);
    else stop_live_decoding();
    timeshift_end();
    freetvboxd_live_release(current.tag);
  }
  pthread_mutex_lock(&player_lock);
  playing = 0;
  pthread_mutex_unlock(&player_lock);
  publish_shift();
  publish_choices();
}

static int newer_request_within(unsigned request_id, int wait_us) {
  for (int waited_us = 0; waited_us < wait_us; waited_us += PICTURE_POLL_MS * 1000) {
    if (superseded(request_id)) return 1;
    usleep(PICTURE_POLL_MS * 1000);
  }
  return superseded(request_id);
}

static int superseded(unsigned request_id) {
  pthread_mutex_lock(&player_lock);
  const int newer = requested != request_id;
  pthread_mutex_unlock(&player_lock);
  return newer;
}

static int look_up(unsigned request_id, const char *service_uuid, struct tvh_live_service *service) {
  const long starting_deadline = monotonic_seconds() + TVH_STARTING_WAIT_SECONDS;
  int other_failures = 0;
  int waited_for_start = 0;
  int rc = tvh_read_live_service(service_uuid, service);
  while (rc && !superseded(request_id)) {
    const int starting = rc == LOOKUP_NO_ANSWER && !tvh_answering();
    if (!starting && ++other_failures >= LOOKUP_ATTEMPTS) break;
    if (starting && monotonic_seconds() >= starting_deadline) break;
    if (starting && !waited_for_start) {
      waited_for_start = 1;
      publish(request_id, UI_PLAYER_STARTING, "");
      say("PLAYER WAITING_FOR_TVHEADEND SERVICE=%s", service_uuid);
    }
    if (newer_request_within(request_id, LOOKUP_RETRY_US)) break;
    rc = tvh_read_live_service(service_uuid, service);
  }
  if (waited_for_start && !rc) publish(request_id, UI_PLAYER_TUNING, "");
  return rc;
}

static int start_live(unsigned request_id, const char *service_uuid, char *message,
  size_t size) {
  struct playback next = {0};
  next.media = PLAYER_LIVE;
  next.request = request_id;
  const int lookup = look_up(request_id, service_uuid, &next.service);
  if (lookup) {
    snprintf(message, size, "Channel details are not available yet");
    say("PLAYER LOOKUP_FAILED SERVICE=%s RC=%d", service_uuid, lookup);
    return 1;
  }
  word *module = NULL;
  next.tag = claim_live_tuner(request_id, next.service.frequency_hz, &module);
  if (next.tag == FREETVBOXD_LIVE_BUSY) snprintf(message, size, "All tuners are busy");
  if (next.tag == FREETVBOXD_LIVE_NO_LOCK) snprintf(message, size, "No signal for this channel");
  if (next.tag < 0) {
    say("PLAYER CLAIM_FAILED FREQUENCY=%u RC=%d", next.service.frequency_hz, next.tag);
    return 1;
  }
  next.parser_band = tuner_layout_parser_band(module);
  if (start_decoder(&next, module)) {
    freetvboxd_live_release(next.tag);
    snprintf(message, size, "The decoder did not start");
    return 1;
  }
  next.tracks = next.service.tracks;
  prefer_audio(&next);
  pthread_mutex_lock(&player_lock);
  current = next;
  playing = 1;
  pthread_mutex_unlock(&player_lock);
  snprintf(current_uuid, sizeof current_uuid, "%s", service_uuid);
  publish_choices();
  const int shifting = !begin_timeshift(&next);
  captions_watch_live(next.tag, next.tracks.teletext_pid, next.tracks.subtitle_page, shifting);
  apply_audio_choice("LIVE_START");
  return 0;
}

static int claim_live_tuner(unsigned request_id, uint32_t frequency_hz, word **module) {
  __atomic_store_n(&claiming_for, request_id, __ATOMIC_RELEASE);
  int tag = freetvboxd_live_claim(frequency_hz, module);
  if (tag == FREETVBOXD_LIVE_BUSY && !superseded(request_id) && guide_grab_holds_tuners()) {
    say("PLAYER GUIDE_GRAB_HOLDS_TUNERS FREQUENCY=%u", frequency_hz);
    tag = freetvboxd_live_claim_from_guide_grab(frequency_hz, module);
  }
  if (tag == FREETVBOXD_LIVE_BUSY && !superseded(request_id)) {
    tag = freetvboxd_live_claim_from_outside_stream(frequency_hz, module);
  }
  __atomic_store_n(&claiming_for, 0, __ATOMIC_RELEASE);
  if (tag < 0 || !superseded(request_id)) return tag;
  say("PLAYER CLAIM_TOO_LATE TUNER=%d", tag);
  freetvboxd_live_release(tag);
  return FREETVBOXD_LIVE_GIVEN_UP;
}

static int live_given_up(void) {
  const unsigned request_id = __atomic_load_n(&claiming_for, __ATOMIC_ACQUIRE);
  return request_id && superseded(request_id);
}

static int guide_grab_holds_tuners(void) {
  cJSON *subscriptions = tvh_get_json("/api/status/subscriptions");
  const int holds = subscriptions && guide_grab_holds_every_tuner(subscriptions);
  cJSON_Delete(subscriptions);
  return holds;
}

static int start_decoder(struct playback *playback, word *module) {
  const int connect = module ? DTV_frontend_ConnectParserBand(module, playback->parser_band) : 0;
  ys_set_audio_all_change();
  const int avsync = ymm_decoder_setDvbAvsyncMode(AVSYNC_MODE);
  const int every_track = audio_tracks_allowed();
  fill_mpeg_info(&playback->service, every_track);
  int started = ys_dvb_play_start(playback->parser_band, mpeg_info);
  if (started && every_track && playback->service.tracks.audio_count > 1) {
    say("AUDIO TRACKS_REFUSED RC=%d COUNT=%d RETRY_SINGLE", started,
      playback->service.tracks.audio_count);
    fill_mpeg_info(&playback->service, 0);
    started = ys_dvb_play_start(playback->parser_band, mpeg_info);
  }
  say("PLAYER START TUNER=%d FREQUENCY=%u BAND=%u VIDEO=%u/%s AUDIO=%u/%s PCR=%u CONNECT=%d "
    "AVSYNC=%d RC=%d", playback->tag, playback->service.frequency_hz, playback->parser_band,
    playback->service.video_pid, playback->service.video_type, playback->service.audio_pid,
    playback->service.audio_type, playback->service.pcr_pid, connect, avsync, started);
  if (started) return started;
  const int unmute = ys_gpio78_mute_control(0);
  const int out_a = yhw_vout_setOutputStatus(VOUT_AUDIO_A, 1);
  const int out_b = yhw_vout_setOutputStatus(VOUT_AUDIO_B, 1);
  say("PLAYER OUTPUTS UNMUTE=%d A=%d B=%d", unmute, out_a, out_b);
  return 0;
}

static int begin_timeshift(const struct playback *playback) {
  if (!playback->service.video_pid) {
    say("PLAYER TIMESHIFT_OFF SOUND_ONLY");
    publish_shift();
    return 1;
  }
  const char *type = playback->service.video_type;
  const enum timeshift_codec codec = !strcmp(type, "H264") ? TIMESHIFT_H264
    : !strcmp(type, "HEVC") ? TIMESHIFT_HEVC : TIMESHIFT_MPEG2;
  const struct timeshift_pids pids = {playback->service.video_pid, playback->service.audio_pid,
    playback->service.pcr_pid, codec};
  const int rc = timeshift_begin(playback->tag, &pids);
  if (rc) say("PLAYER TIMESHIFT_OFF RC=%d", rc);
  publish_shift();
  return rc;
}

static unsigned queue_pip(enum pip_kind kind, int value, const char *target) {
  pthread_mutex_lock(&player_lock);
  if (pip_queued == PIP_QUEUE_LIMIT) {
    say("PIP COMMAND DROPPED KIND=%d ID=%u FULL", pip_queue[0].kind, pip_queue[0].id);
    memmove(pip_queue, pip_queue + 1, sizeof pip_queue[0] * (PIP_QUEUE_LIMIT - 1));
    pip_queued--;
  }
  struct pip_command *command = &pip_queue[pip_queued++];
  command->kind = kind;
  command->value = value;
  command->id = ++pip_sent;
  command->after_request = requested;
  snprintf(command->target, sizeof command->target, "%s", target);
  const unsigned id = command->id;
  pthread_cond_signal(&player_wake);
  pthread_mutex_unlock(&player_lock);
  return id;
}

static int take_pip_commands(struct pip_command *out, unsigned *last_id) {
  int count = 0;
  const int all = !key_waits_for_pip();
  while (count < pip_queued && (all || (int)(key_after_pip - pip_queue[count].id) >= 0)) count++;
  memcpy(out, pip_queue, sizeof pip_queue[0] * (size_t)count);
  pip_queued -= count;
  memmove(pip_queue, pip_queue + count, sizeof pip_queue[0] * (size_t)pip_queued);
  *last_id = count ? out[count - 1].id : 0;
  return count;
}

static void run_pip_commands(const struct pip_command *commands, int count, unsigned keep_after,
  unsigned last_id) {
  for (int i = 0; i < count; i++) {
    if (commands[i].after_request < keep_after) {
      say("PIP COMMAND DROPPED KIND=%d ID=%u", commands[i].kind, commands[i].id);
      continue;
    }
    run_pip_command(&commands[i]);
  }
  if (!count) return;
  publish_pip();
  pthread_mutex_lock(&player_lock);
  published.pip.settled = last_id;
  pthread_mutex_unlock(&player_lock);
}

static void run_pip_command(const struct pip_command *command) {
  say("PIP COMMAND KIND=%d ID=%u VALUE=%d TARGET=%s OPEN=%d", command->kind, command->id,
    command->value, command->target, pip.open);
  if (command->kind == PIP_SHOW) show_window(command->target, command->value);
  if (command->kind == PIP_TUNE && pip.open) tune_picture(pip.focus, command->target);
  if (command->kind == PIP_SWAP) swap_pictures();
  if (command->kind == PIP_CORNER) move_window(command->value);
  if (command->kind == PIP_FOCUS) focus_picture(command->value);
  if (command->kind == PIP_CLOSE) end_pip(command->target, 1);
}

static void show_window(const char *uuid, int corner) {
  if (pip.open) tune_picture(1 - pip.big, uuid);
  else open_pip(uuid, corner);
}

static void open_pip(const char *uuid, int corner) {
  if (pip.unavailable) {
    pip_notice(PIP_UNAVAILABLE_TEXT);
    return;
  }
  if (!playing || current.media != PLAYER_LIVE || !strcmp(uuid, current_uuid)) return;
  if (!current.service.video_pid || !pip_vendor_video_codec(current.service.video_type)) {
    pip_notice("Radio can't play in picture in picture");
    return;
  }
  struct pip_picture window = {0};
  if (read_pip_service(uuid, &window)) return;
  memset(pip.pictures, 0, sizeof pip.pictures);
  struct pip_picture *big = &pip.pictures[0];
  big->service = current.service;
  big->tag = current.tag;
  big->band = current.parser_band;
  snprintf(big->uuid, sizeof big->uuid, "%s", current_uuid);
  const struct pip_tuners tuners = pip_tuners_now();
  const struct pip_tuner_plan plan = pip_plan_tuner(&tuners, 1, window.service.frequency_hz);
  if (take_tuner(&plan, window.service.frequency_hz, &window, 1)) return;
  pip.pictures[1] = window;
  pip.big = 0;
  pip.focus = 0;
  pip.corner = pip_corner_or_default(corner);
  stop_live_decoding();
  struct mosaic_tile_spec specs[PIP_PICTURES];
  struct mosaic_place places[PIP_PICTURES];
  pip_specs(specs);
  pip_places(places);
  picture_shape_rest();
  if (mosaic_open(specs, places)) {
    say("PIP OPEN FAILED AT=%s", mosaic_failed_at());
    if (plan.claim) freetvboxd_live_release(window.tag);
    memset(pip.pictures, 0, sizeof pip.pictures);
    pip.unavailable = structural_failure(mosaic_failed_at());
    pip_notice(pip.unavailable ? PIP_UNAVAILABLE_TEXT : PIP_CHANNEL_REFUSED_TEXT);
    restart_big_alone();
    return;
  }
  pip.open = 1;
  show_live(UI_PLAYER_PLAYING);
  mosaic_sound(pip.focus);
  say("PIP OPEN BIG=%s WINDOW=%s SHARED=%d CORNER=%d", big->uuid, window.uuid, !plan.claim,
    pip.corner);
}

static void tune_picture(int index, const char *uuid) {
  if (!pip.open) return;
  struct pip_picture *picture = &pip.pictures[index];
  const struct pip_picture *other = &pip.pictures[1 - index];
  if (!strcmp(uuid, picture->uuid) || !strcmp(uuid, other->uuid)) return;
  struct pip_picture next = {0};
  if (read_pip_service(uuid, &next)) return;
  const struct pip_tuners tuners = pip_tuners_now();
  struct pip_tuner_plan plan = pip_plan_tuner(&tuners, index, next.service.frequency_hz);
  const int can_retry = plan.release && index != pip.big;
  if (take_tuner(&plan, next.service.frequency_hz, &next, !can_retry)) {
    if (!can_retry || take_tuner_after_release(index, &plan, &next)) return;
  }
  const struct pip_size wanted = pip_decode_size(next.service.video_type);
  const int fits = pip_size_holds(mosaic_tile_size(index), wanted);
  *picture = next;
  struct mosaic_tile_spec spec = pip_spec_of(picture);
  const int failed = fits ? mosaic_restart_tile(index, &spec) : reopen_mosaic();
  say("PIP TUNE PICTURE=%d SERVICE=%s TAG=%d CLAIMED=%d RELEASED=%d REOPENED=%d FAILED=%d", index,
    uuid, picture->tag, plan.claim, plan.release, !fits, failed);
  if (index == pip.big) adopt_big_picture();
  if (plan.release) freetvboxd_live_release(plan.release);
  if (failed) {
    say("PIP TUNE FAILED AT=%s", mosaic_failed_at());
    end_pip("Picture in picture closed", 1);
    return;
  }
  if (pip.focus == index || !fits) mosaic_sound(pip.focus);
}

static int reopen_mosaic(void) {
  mosaic_tear_down();
  if (mosaic_restore_main_decoder()) return 1;
  struct mosaic_tile_spec specs[PIP_PICTURES];
  struct mosaic_place places[PIP_PICTURES];
  pip_specs(specs);
  pip_places(places);
  return mosaic_open(specs, places);
}

static void swap_pictures(void) {
  if (!pip.open) return;
  pip.big = 1 - pip.big;
  struct mosaic_place places[PIP_PICTURES];
  pip_places(places);
  const int failed = mosaic_move(places);
  adopt_big_picture();
  say("PIP SWAP BIG=%d FOCUS=%d FAILED=%d", pip.big, pip.focus, failed);
  if (failed) end_pip("Picture in picture closed", 1);
}

static void move_window(int corner) {
  pip.corner = pip_corner_or_default(corner);
  if (!pip.open) return;
  struct mosaic_place places[PIP_PICTURES];
  pip_places(places);
  if (mosaic_move(places)) end_pip("Picture in picture closed", 1);
}

static void focus_picture(int window) {
  if (!pip.open) return;
  const int wanted = window ? 1 - pip.big : pip.big;
  if (wanted == pip.focus) return;
  pip.focus = wanted;
  const int64_t began_ms = timeshift_now_ms();
  const int rc = mosaic_sound(pip.focus);
  say("PIP FOCUS PICTURE=%d WINDOW=%d RC=%d MS=%lld", pip.focus, window, rc,
    (long long)(timeshift_now_ms() - began_ms));
}

static void end_pip(const char *message, int restart_big) {
  if (!pip.open) return;
  const int window = 1 - pip.big;
  const struct pip_tuners tuners = pip_tuners_now();
  const int window_tag = pip_tag_held_alone(&tuners, window);
  mosaic_tear_down();
  if (window_tag) freetvboxd_live_release(window_tag);
  pip.open = 0;
  pip.focus = 0;
  memset(pip.pictures, 0, sizeof pip.pictures);
  const int restored = !mosaic_restore_main_decoder();
  say("PIP CLOSE RELEASED=%d RESTORED=%d RESTART=%d MESSAGE=%s", window_tag, restored, restart_big,
    message);
  if (message[0]) pip_notice(message);
  publish_pip();
  if (!restart_big) return;
  if (!restored) {
    const unsigned id = current.request;
    stop_playback();
    publish(id, UI_PLAYER_FAILED, "The decoder did not start");
    return;
  }
  restart_big_alone();
}

static void restart_big_alone(void) {
  const word old_pts = video_pts();
  if (main_decoder() && !start_decoder(&current, NULL)) {
    live_return = (struct live_return){1, old_pts, timeshift_now_ms()};
    mark_audio_pending();
    apply_audio_choice("PIP_CLOSE");
    return;
  }
  const unsigned id = current.request;
  stop_playback();
  publish(id, UI_PLAYER_FAILED, "The decoder did not start");
}

static int read_pip_service(const char *uuid, struct pip_picture *picture) {
  memset(picture, 0, sizeof *picture);
  snprintf(picture->uuid, sizeof picture->uuid, "%s", uuid);
  const int rc = tvh_read_live_service(uuid, &picture->service);
  if (rc) {
    say("PIP LOOKUP_FAILED SERVICE=%s RC=%d", uuid, rc);
    pip_notice("Channel details are not available yet");
    return 1;
  }
  if (!picture->service.video_pid || !pip_vendor_video_codec(picture->service.video_type)) {
    pip_notice("Radio can't play in picture in picture");
    return 2;
  }
  return 0;
}

static int take_tuner_after_release(int index, struct pip_tuner_plan *plan,
  struct pip_picture *picture) {
  say("PIP CLAIM_RETRY RELEASE_FIRST TAG=%d", plan->release);
  freetvboxd_live_release(plan->release);
  pip.pictures[index].tag = 0;
  plan->release = 0;
  if (!take_tuner(plan, picture->service.frequency_hz, picture, 0)) return 0;
  end_pip(PIP_NO_TUNER_TEXT, 1);
  return 1;
}

static int structural_failure(const char *failed_at) {
  static const char *const stages[] = {"maker_library", "no_hd_window",
    "extra_windows_open", "main_decoder_still_open", "open_decoder", "open_window", "connector", "add_input"};
  for (size_t i = 0; i < sizeof stages / sizeof stages[0]; i++) {
    if (!strcmp(failed_at, stages[i])) return 1;
  }
  return 0;
}

static int take_tuner(const struct pip_tuner_plan *plan, uint32_t frequency_hz,
  struct pip_picture *picture, int notify) {
  if (!plan->claim) {
    const int holder = pip.pictures[0].tag == plan->tag ? 0 : 1;
    picture->tag = plan->tag;
    picture->band = pip.pictures[holder].band;
    return 0;
  }
  word *module = NULL;
  int tag = freetvboxd_live_claim(frequency_hz, &module);
  if (tag == FREETVBOXD_LIVE_BUSY && guide_grab_holds_tuners()) {
    say("PIP GUIDE_GRAB_HOLDS_TUNERS FREQUENCY=%u", frequency_hz);
    tag = freetvboxd_live_claim_from_guide_grab(frequency_hz, &module);
  }
  if (tag == FREETVBOXD_LIVE_BUSY) {
    tag = freetvboxd_live_claim_from_outside_stream(frequency_hz, &module);
  }
  if (tag < 0 || !module) {
    say("PIP CLAIM_FAILED FREQUENCY=%u RC=%d", frequency_hz, tag);
    if (notify) {
      pip_notice(tag == FREETVBOXD_LIVE_NO_LOCK ? "No signal for that channel" : PIP_NO_TUNER_TEXT);
    }
    return 1;
  }
  picture->tag = tag;
  picture->band = tuner_layout_parser_band(module);
  const int connect = DTV_frontend_ConnectParserBand(module, picture->band);
  say("PIP CLAIM TAG=%d FREQUENCY=%u BAND=%u CONNECT=%d", tag, frequency_hz, picture->band,
    connect);
  return 0;
}

static struct pip_tuners pip_tuners_now(void) {
  struct pip_tuners tuners;
  for (int i = 0; i < PIP_PICTURES; i++) {
    tuners.frequency_hz[i] = pip.pictures[i].service.frequency_hz;
    tuners.tag[i] = pip.pictures[i].tag;
  }
  return tuners;
}

static void pip_specs(struct mosaic_tile_spec specs[PIP_PICTURES]) {
  for (int i = 0; i < PIP_PICTURES; i++) specs[i] = pip_spec_of(&pip.pictures[i]);
}

static struct mosaic_tile_spec pip_spec_of(const struct pip_picture *picture) {
  const struct tvh_live_service *service = &picture->service;
  return (struct mosaic_tile_spec){
    picture->band, service->video_pid, service->audio_pid, service->pcr_pid,
    pip_vendor_video_codec(service->video_type), pip_vendor_audio_codec(service->audio_type),
    pip_decode_size(service->video_type),
  };
}

static void pip_places(struct mosaic_place places[PIP_PICTURES]) {
  int width = 0;
  int height = 0;
  if (mosaic_display_size(&width, &height)) {
    width = PIP_DESIGN_WIDTH;
    height = PIP_DESIGN_HEIGHT;
  }
  for (int i = 0; i < PIP_PICTURES; i++) {
    const struct pip_rect slot = i == pip.big ? pip_full_rect(width, height)
      : pip_window_rect(pip.corner, width, height);
    places[i].rect = picture_tile_rect(slot, settings_four_three(), pip.pictures[i].source);
    places[i].zorder = pip_window_zorder(i, pip.big);
  }
}

static void follow_picture_shape(void) {
  if (pip.open) {
    follow_tile_shapes();
    return;
  }
  struct picture_facts facts = playing
    ? mosaic_main_decoder_picture()
    : (struct picture_facts){0};
  const int broadcast = current.media == PLAYER_LIVE || current.media == PLAYER_RECORDING;
  if (!broadcast) picture_facts_of_file(&facts);
  picture_shape_follow(&facts);
}

static void follow_tile_shapes(void) {
  static enum ui_four_three placed_choice;
  const enum ui_four_three choice = settings_four_three();
  int changed = choice != placed_choice;
  placed_choice = choice;
  for (int i = 0; i < PIP_PICTURES; i++) {
    enum picture_source *source = &pip.pictures[i].source;
    const enum picture_source seen = picture_source_kept(*source, mosaic_tile_source(i));
    changed |= seen != *source;
    *source = seen;
  }
  if (!changed) return;
  struct mosaic_place places[PIP_PICTURES];
  pip_places(places);
  const int failed = mosaic_move(places);
  say("PIP SHAPES BIG=%s WINDOW=%s FAILED=%d",
    picture_source_name(pip.pictures[pip.big].source),
    picture_source_name(pip.pictures[1 - pip.big].source), failed);
  publish_pip();
}

static int window_has_bars(void) {
  return pip.open && pip.pictures[1 - pip.big].source == PICTURE_SOURCE_FOUR_THREE &&
    settings_four_three() != UI_FOUR_THREE_STRETCH;
}

static void adopt_big_picture(void) {
  const struct pip_picture *big = &pip.pictures[pip.big];
  if (!strcmp(big->uuid, current_uuid) && big->tag == current.tag) return;
  captions_stop();
  timeshift_end();
  pthread_mutex_lock(&player_lock);
  current.tag = big->tag;
  current.parser_band = big->band;
  current.service = big->service;
  current.tracks = big->service.tracks;
  prefer_audio(&current);
  pthread_mutex_unlock(&player_lock);
  snprintf(current_uuid, sizeof current_uuid, "%s", big->uuid);
  publish_choices();
  const int shifting = !begin_timeshift(&current);
  captions_watch_live(current.tag, current.tracks.teletext_pid, current.tracks.subtitle_page,
    shifting);
  say("PIP BIG SERVICE=%s TAG=%d SHIFTING=%d", current_uuid, current.tag, shifting);
}

static void restore_lost_sound(void) {
  static int64_t window_start_ms;
  static int restarts;
  const int64_t now_ms = timeshift_now_ms();
  if (now_ms - window_start_ms > PIP_SOUND_RESTART_WINDOW_MS) {
    window_start_ms = now_ms;
    restarts = 0;
  }
  if (restarts >= PIP_SOUND_RESTART_LIMIT) return;
  restarts++;
  say("PIP SOUND LOST FOCUS=%d RESTART=%d", pip.focus, restarts);
  mosaic_sound(pip.focus);
}

static void stop_live_decoding(void) {
  if (shift.file_open) say("PLAYER STOP SHIFTED RC=%d", vendor_stop());
  if (!shift.active || shift.held) {
    say("PLAYER STOP TUNER=%d RC=%d", current.tag, ys_dvb_play_stop());
  }
  if (shift.frozen) say("PLAYER STOP UNFREEZE=%d", ymm_decoder_setVideoFreeze(0));
  end_switch();
  if (shift.silenced) volume_silence(0);
  memset(&shift, 0, sizeof shift);
  publish_shift();
}

static void publish_pip(void) {
  const struct pip_tuners tuners = pip_tuners_now();
  const int window = 1 - pip.big;
  pthread_mutex_lock(&player_lock);
  struct player_pip_view *view = &published.pip;
  view->open = pip.open;
  view->window_focused = pip.open && pip.focus == window;
  view->corner = pip.corner;
  view->window_owns_tuner = pip.open && pip_tag_held_alone(&tuners, window) > 0;
  view->window_bars = window_has_bars();
  view->unavailable = pip.unavailable;
  snprintf(view->big_service, sizeof view->big_service, "%s",
    pip.open ? pip.pictures[pip.big].uuid : "");
  snprintf(view->window_service, sizeof view->window_service, "%s",
    pip.open ? pip.pictures[window].uuid : "");
  pthread_mutex_unlock(&player_lock);
}

static void pip_notice(const char *message) {
  pthread_mutex_lock(&player_lock);
  snprintf(published.pip.message, sizeof published.pip.message, "%s", message);
  published.pip.notices++;
  pthread_mutex_unlock(&player_lock);
}

static void *main_decoder(void) {
  return maker_handle(MAKER_VIDEO_DECODER);
}

static word codec_of(const struct codec_name *names, size_t count, const char *type) {
  for (size_t i = 0; i < count; i++) if (!strcmp(names[i].type, type)) return names[i].codec;
  return 0;
}

static void put16(int offset, uint16_t value) {
  memcpy(mpeg_info + offset, &value, sizeof value);
}

static void put32(int offset, word value) {
  memcpy(mpeg_info + offset, &value, sizeof value);
}

static void fill_mpeg_info(const struct tvh_live_service *service, int every_track) {
  const struct maker_mpeg_layout *places = &maker_library_read()->places.mpeg;
  memset(mpeg_info, 0, sizeof mpeg_info);
  if (service->video_pid) {
    put16(places->video_count, 1);
    put16(places->video_pid, service->video_pid);
    put32(places->video_codec, codec_of(video_codecs, sizeof video_codecs / sizeof video_codecs[0],
      service->video_type));
  }
  if (!service->audio_pid) {
    put16(places->pcr_pid, service->pcr_pid);
    return;
  }
  const struct ts_tracks *tracks = &service->tracks;
  const int count = every_track && tracks->audio_count > 1 ? tracks->audio_count : 1;
  put16(places->audio_count, (uint16_t)count);
  put16(places->audio_pid, service->audio_pid);
  put32(places->audio_codec, codec_of(audio_codecs, sizeof audio_codecs / sizeof audio_codecs[0],
    service->audio_type));
  for (int i = 1; i < count; i++) {
    const struct ts_audio_track *track = &tracks->audio[i];
    put16(places->audio_pid + 2 * i, track->pid);
    put32(places->audio_codec + 4 * i, codec_of(audio_codecs,
      sizeof audio_codecs / sizeof audio_codecs[0], track->codec));
  }
  const int names_fit = places->names_fit;
  for (int i = 0; names_fit && i < count && i < tracks->audio_count; i++) {
    memcpy(mpeg_info + MPEG_AUDIO_LANGUAGE + MPEG_AUDIO_LANGUAGE_BYTES * i,
      tracks->audio[i].language, 3);
  }
  put16(places->pcr_pid, service->pcr_pid);
}

static int audio_tracks_allowed(void) {
  return access(AUDIO_TRACKS_OFF_MARKER, F_OK) != 0;
}

static void prefer_audio(struct playback *playback) {
  const struct ts_tracks *tracks = &playback->tracks;
  playback->audio_pid_wanted = 0;
  playback->audio_pending = 0;
  playback->audio_attempts = 0;
  if (!tracks->audio_count) return;
  const int preferred = ts_tracks_preferred(tracks, settings_prefer_audio_description());
  playback->audio_pid_wanted = tracks->audio[preferred].pid;
  playback->audio_pending = preferred != 0;
}

static void choose_audio_track(int index) {
  if (!playing || index < 0 || index >= current.tracks.audio_count) return;
  if (current.media == PLAYER_MEDIA) {
    struct media_session_view view;
    if (media_session_read(media.session, &view) || view.audio == index) return;
    media_session_choose(media.session, index, view.subtitle);
    seek_media(media.position_ms);
    current.audio_pid_wanted = current.tracks.audio[index].pid;
    publish_choices();
    return;
  }
  pthread_mutex_lock(&player_lock);
  current.audio_pid_wanted = current.tracks.audio[index].pid;
  current.audio_pending = 1;
  current.audio_attempts = 0;
  pthread_mutex_unlock(&player_lock);
  publish_choices();
  apply_audio_choice("CHOICE");
  if (current.media == PLAYER_RECORDING && trick_speed == 1 && !current.paused) resume_tempo();
}

static void mark_audio_pending(void) {
  if (!current.tracks.audio_count) return;
  current.audio_pending = current.audio_pid_wanted != current.tracks.audio[0].pid;
  current.audio_attempts = 0;
}

static void apply_audio_choice(const char *reason) {
  if (!playing || pip.open || !current.audio_pending) return;
  const uint16_t wanted = current.audio_pid_wanted;
  int playing_pid = 0;
  ymm_decoder_getAudioPID(&playing_pid);
  if (playing_pid == wanted) {
    current.audio_pending = 0;
    say("AUDIO CONFIRMED REASON=%s PID=%u ATTEMPTS=%d", reason, wanted, current.audio_attempts);
    return;
  }
  int count = 0;
  const int count_rc = ymm_decoder_getNumOfAudio(&count);
  const int index = vendor_index_of(wanted, count);
  int before = -1;
  ymm_decoder_getAudioPIDIndex(&before);
  const int rc = index >= 0 ? ymm_decoder_setAudioPIDIndex(index) : -1;
  int after = -1;
  int pid_after = 0;
  ymm_decoder_getAudioPIDIndex(&after);
  ymm_decoder_getAudioPID(&pid_after);
  current.audio_attempts++;
  say("AUDIO SWITCH REASON=%s MEDIA=%s WANTED_PID=%u PLAYING_PID=%d COUNT=%d COUNT_RC=%d "
    "INDEX_BEFORE=%d INDEX=%d RC=%d INDEX_AFTER=%d PID_AFTER=%d ATTEMPT=%d", reason,
    current.media == PLAYER_RECORDING ? "recording" : shift.active ? "shifted" : "live", wanted,
    playing_pid, count, count_rc, before, index, rc, after, pid_after, current.audio_attempts);
  if (pid_after == wanted) current.audio_pending = 0;
  if (!current.audio_pending || current.audio_attempts < AUDIO_APPLY_ATTEMPTS) return;
  current.audio_pending = 0;
  say("AUDIO GAVE_UP WANTED_PID=%u", wanted);
}

static int vendor_index_of(uint16_t pid, int count) {
  for (int i = 0; i < count; i++) {
    int found = 0;
    if (!ymm_decoder_getAudioPIDFromIndex(i, &found) && found == pid) return i;
  }
  return -1;
}

static void publish_choices(void) {
  struct ui_audio_choices choices;
  describe_choices(&choices);
  struct ui_subtitle_tracks subtitles;
  describe_subtitles(&subtitles);
  pthread_mutex_lock(&player_lock);
  published.choices = choices;
  published.subtitles = subtitles;
  pthread_mutex_unlock(&player_lock);
}

static void describe_choices(struct ui_audio_choices *out) {
  memset(out, 0, sizeof *out);
  if (!playing) return;
  const struct ts_tracks *tracks = &current.tracks;
  out->stream_known = 1;
  out->subtitles_available = tracks->teletext_pid != 0;
  out->count = tracks->audio_count < UI_AUDIO_LIMIT ? tracks->audio_count : UI_AUDIO_LIMIT;
  const int wanted = ts_tracks_find(tracks, current.audio_pid_wanted);
  out->current = wanted < 0 ? 0 : wanted;
  for (int i = 0; i < out->count; i++) {
    ts_tracks_label(tracks, i, out->labels[i], sizeof out->labels[i]);
  }
}

static void describe_subtitles(struct ui_subtitle_tracks *out) {
  memset(out, 0, sizeof *out);
  if (!playing || current.media != PLAYER_MEDIA) return;
  struct media_session_view view;
  if (!media_session_read(media.session, &view)) media_subtitles_describe(&view, out);
}

static int read_file_tracks(const char *path, struct ts_tracks *tracks) {
  memset(tracks, 0, sizeof *tracks);
  const int fd = large_file_open(path);
  if (fd < 0) return 1;
  unsigned char *head = malloc(TRACKS_READ_BYTES);
  size_t used = 0;
  while (head && used < TRACKS_READ_BYTES) {
    const ssize_t got = read(fd, head + used, TRACKS_READ_BYTES - used);
    if (got <= 0) break;
    used += (size_t)got;
  }
  close(fd);
  const int rc = head ? ts_tracks_read_pmt(head, used, tracks) : 2;
  free(head);
  return rc;
}

static void apply_surround_sound(const char *reason) {
  const struct surround_sound_modes modes = surround_sound_modes(sound_choice());
  if (!maker_can(MAKER_SOUND_CHOICE)) return;
  maker_put_word(MAKER_HDMI_AUDIO_MODE, (word)modes.hdmi);
  maker_put_word(MAKER_SPDIF_MODE, (word)modes.spdif);
  const int reconnect = playing && !pip.open;
  if (reconnect) {
    ys_set_audio_all_change();
    ys_set_audio_output();
  }
  say("PLAYER SURROUND_SOUND REASON=%s CHOICE=%s HDMI_MODE=%u SPDIF_MODE=%u RECONNECTED=%d "
    "PCM_ACTIVE=%u PASSTHROUGH_ACTIVE=%u", reason, surround_sound_name(sound_choice()),
    (unsigned)modes.hdmi, (unsigned)modes.spdif, reconnect, maker_word(MAKER_PCM_ACTIVE),
    maker_word(MAKER_PASSTHROUGH_ACTIVE));
}

static void enable_dolby_decode(void) {
  if (!maker_can(MAKER_DOLBY_SOUND)) {
    say("PLAYER DOLBY OFF AC3_AND_EAC3_CHANNELS_CAN_BE_SILENT");
    return;
  }
  say("PLAYER DOLBY BEFORE AC3=%u DDP=%u", maker_word(MAKER_AC3_LICENCE),
    maker_word(MAKER_DDP_LICENCE));
  maker_put_word(MAKER_AC3_LICENCE, 1);
  maker_put_word(MAKER_DDP_LICENCE, 1);
}

static long monotonic_seconds(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (long)now.tv_sec;
}

static void say(const char *format, ...) {
  va_list args;
  va_start(args, format);
  fputs("FREETVBOXD ", stdout);
  vfprintf(stdout, format, args);
  fputc('\n', stdout);
  va_end(args);
}
