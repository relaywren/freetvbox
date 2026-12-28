#include <sched.h>
#include <unistd.h>
#define usleep fake_sleep
static int fake_sleep(unsigned microseconds);
#include "maker_pretend.h"
#include "player.c"
#include "vendor_player.c"

#define START_MS 300000
#define LENGTH_MS 3600000
#define FIRST_PTS 90000
#define PICTURE_LATE_MS 1000
#define PICTURE_MS 40
#define OPENING_MS 500

char gSettopParams[4096];

static struct {
  int64_t now_ms;
  int64_t position_ms;
  int64_t picture_at_ms;
  word shown_pts;
  double clock;
  int paused;
  int fast;
  int frozen;
  int refuse_trick;
  int refuse_seek;
  int running;
  int starts;
  int seeks;
  int clock_resets;
  int stops;
  int64_t open_at_ms;
  int pause_stored;
  int ended;
  int keeps_old_place;
  int no_place;
  int64_t old_position_ms;
} box;

static int hangs;

static int failures;

static void advance(int64_t milliseconds);
static void begin(void);
static void tick(int seconds);
static void press(int percent);
static void expect(int condition, const char *what);
static int near(int64_t position_ms, int64_t wanted_ms);
static void test_quick_changes(void);
static void test_joined_presses(void);
static void test_resume_point(void);
static void test_skip_after_change(void);
static void test_play_after_fast_forward(void);
static void test_stop_leaves_normal_clock(void);
static void test_stop_while_resting(void);
static void test_restart_leaves_normal_clock(void);
static void test_slow_start(void);
static void test_real_freeze(void);
static void test_refused_keys(void);
static void test_normal_playback(void);
static void test_pause_while_opening(void);
static void test_skip_in_a_pause(void);
static void test_pause_at_the_end(void);
static void test_order_of_presses(void);
static void test_keys_wait_for_the_opening(void);
static void test_quick_skips_add_up(void);
static void test_a_pause_after_quick_skips(void);
static void test_a_rewind_after_a_skip(void);
static void test_a_rewind_to_the_start(void);
static void test_a_skip_in_the_first_moment(void);
static void begin_with_an_old_place(void);
static void wait_for_player(void);
static void test_status_of_a_stream(void);
static int stream_status_has(int radio, enum ui_stream_state state, const char *wanted);

static int stream_is_radio;

int media_position_known(unsigned position_ms, unsigned length_ms) {
  return position_ms < length_ms;
}

void media_progress_note(int64_t bytes, const char *name, unsigned position_ms,
  unsigned length_ms) {
  (void)bytes;
  (void)name;
  (void)position_ms;
  (void)length_ms;
}

void media_session_forget_last_key(unsigned id) {
  (void)id;
}

void media_session_choose(unsigned id, int audio, int subtitle) {
  (void)id;
  (void)audio;
  (void)subtitle;
}

unsigned media_session_next_run(unsigned id) {
  (void)id;
  return 0;
}

int media_session_read(unsigned id, struct media_session_view *view) {
  (void)id;
  (void)view;
  return -1;
}

int library_channel_radio(const char *uuid) {
  return !strcmp(uuid, "stream-1") && stream_is_radio;
}

static void put_licences(word value) {
  memcpy(gSettopParams + maker_place_usual(MAKER_AC3_LICENCE), &value, sizeof value);
  memcpy(gSettopParams + maker_place_usual(MAKER_DDP_LICENCE), &value, sizeof value);
}

static void test_dolby_on_another_library(void) {
  put_licences(0);
  maker_pretend_state(MAKER_AC3_LICENCE, MAKER_UNSURE);
  maker_pretend_state(MAKER_DDP_LICENCE, MAKER_UNSURE);
  enable_dolby_decode();
  expect(maker_word(MAKER_AC3_LICENCE) == 1 && maker_word(MAKER_DDP_LICENCE) == 1,
    "unsure licence places are written as before");
  put_licences(7);
  enable_dolby_decode();
  expect(maker_word(MAKER_AC3_LICENCE) == 1, "another value at the known place is written too");
  put_licences(0);
  maker_pretend_feature(MAKER_DOLBY_SOUND, 0);
  enable_dolby_decode();
  expect(maker_word(MAKER_AC3_LICENCE) == 0, "nothing is written with the feature off");
  maker_pretend_feature(MAKER_DOLBY_SOUND, 1);
  maker_pretend_state(MAKER_AC3_LICENCE, MAKER_CONFIRMED);
  maker_pretend_state(MAKER_DDP_LICENCE, MAKER_CONFIRMED);
}

int main(void) {
  test_dolby_on_another_library();
  test_quick_changes();
  test_joined_presses();
  test_resume_point();
  test_skip_after_change();
  test_play_after_fast_forward();
  test_stop_leaves_normal_clock();
  test_stop_while_resting();
  test_restart_leaves_normal_clock();
  test_slow_start();
  test_real_freeze();
  test_refused_keys();
  test_normal_playback();
  test_pause_while_opening();
  test_skip_in_a_pause();
  test_pause_at_the_end();
  test_status_of_a_stream();
  test_keys_wait_for_the_opening();
  test_quick_skips_add_up();
  test_a_pause_after_quick_skips();
  test_a_rewind_after_a_skip();
  test_a_rewind_to_the_start();
  test_a_skip_in_the_first_moment();
  test_order_of_presses();
  expect(!hangs, "no order of the tests hangs the vendor player");
  if (failures) return 1;
  printf("player tempo: all passed\n");
  return 0;
}

static void test_status_of_a_stream(void) {
  static const char station[] =
    "\"message\":\"This station isn't playing right now. Checked again every minute.\"";
  static const char channel[] =
    "\"message\":\"This channel isn't playing right now. Checked again every minute.\"";
  static const char nothing[] = "\"message\":\"\"";
  expect(stream_status_has(1, UI_STREAM_SILENT, station), "a silent station says so in /status");
  expect(stream_status_has(0, UI_STREAM_SILENT, channel), "and a silent TV stream");
  expect(stream_status_has(1, UI_STREAM_PLAYING, nothing), "a station that plays says nothing");
  expect(stream_status_has(1, UI_STREAM_CONNECTING, nothing), "nor one that connects");
  current.media = PLAYER_LIVE;
  char status[1280];
  published.stream.state = UI_STREAM_SILENT;
  player_describe_json(status, sizeof status);
  expect(strstr(status, nothing) != NULL, "a stream that is over leaves no words on live TV");
  playing = 0;
  memset(&published.stream, 0, sizeof published.stream);
}

static int stream_status_has(int radio, enum ui_stream_state state, const char *wanted) {
  char status[1280];
  stream_is_radio = radio;
  playing = 1;
  current.media = PLAYER_OWN_STREAM;
  published.message[0] = 0;
  published.stream = (struct ui_stream_now){.id = "stream-1", .state = state};
  player_describe_json(status, sizeof status);
  return strstr(status, wanted) != NULL;
}

static void test_quick_changes(void) {
  begin();
  for (int i = 0; i < 10; i++) {
    press((const int[]){125, 150, 175, 100}[i % 4]);
    advance(250);
    tick(0);
  }
  tick(3);
  expect(near(box.position_ms, START_MS + 6000), "ten quick changes keep the place");
  expect(box.clock == 1.5, "and end at the last speed");
}

static void test_joined_presses(void) {
  begin();
  const int seeks = box.seeks;
  for (int i = 0; i < 3; i++) {
    join_tempo((const int[]){125, 150, 175}[i]);
    advance(250);
    apply_due_tempo();
  }
  expect(box.seeks == seeks, "presses 250 ms apart wait for each other");
  expect(tick_ms() <= 400, "and the player wakes in time for them");
  advance(200);
  apply_due_tempo();
  expect(box.seeks == seeks + 1 && box.clock == 1.75, "three presses make one change");
  join_tempo(125);
  stop_playback();
  advance(1000);
  apply_due_tempo();
  expect(box.clock == 1, "a press just before Stop changes nothing after it");
}

static void test_resume_point(void) {
  begin();
  press(125);
  advance(1);
  const int64_t place = box.position_ms;
  advance(50);
  stop_playback();
  expect(near(published.position_ms, place), "a stop just after a change keeps the resume point");
}

static void test_skip_after_change(void) {
  begin();
  press(150);
  advance(50);
  apply_skip(30000);
  expect(near(box.position_ms, START_MS + 30000), "a skip just after a change starts at the place");
  advance(100);
  apply_skip(30000);
  expect(near(box.position_ms, START_MS + 60000), "and a second one adds up");
}

static void test_play_after_fast_forward(void) {
  begin();
  press(150);
  tick(3);
  apply_speed(8);
  tick(5);
  const int64_t place = box.position_ms;
  apply_speed(1);
  expect(near(box.position_ms, place), "Play after fast-forward stays at the place");
  apply_skip(-4000);
  expect(near(box.position_ms, place - 4000), "and the jump back starts there");
  tick(3);
  expect(box.clock == 1.5, "with the speed set again");
}

static void test_stop_leaves_normal_clock(void) {
  begin();
  press(175);
  tick(4);
  expect(box.clock == 1.75, "the clock runs faster");
  stop_playback();
  expect(box.clock == 1, "Stop puts the clock back for the next programme");
  begin();
  press(175);
  tick(4);
  box.refuse_seek = 1;
  press(100);
  tick(1);
  stop_playback();
  expect(box.clock == 1, "also when the end of the recording refused the way back");
}

static void test_stop_while_resting(void) {
  begin();
  press(150);
  tick(4);
  toggle_pause();
  int resets = box.clock_resets;
  stop_playback();
  expect(box.clock_resets == resets, "Stop from a pause does not start the decoders");
  expect(box.clock == 1 && playback_tempo() == 100, "and the clock is normal already");
  static const int speeds[] = {2, 8, -8};
  for (size_t i = 0; i < sizeof speeds / sizeof speeds[0]; i++) {
    begin();
    press(150);
    tick(4);
    apply_speed(speeds[i]);
    resets = box.clock_resets;
    stop_playback();
    expect(box.clock_resets == resets, "nor does Stop from fast-forward or rewind");
    expect(box.clock == 1 && playback_tempo() == 100, "and the clock is normal there too");
  }
}

static void test_restart_leaves_normal_clock(void) {
  begin();
  press(175);
  tick(4);
  box.position_ms = 0;
  sample_position(0);
  restart_recording_here();
  expect(box.clock == 1, "a restart in place starts with a normal clock");
}

static void test_slow_start(void) {
  begin();
  press(125);
  box.picture_at_ms = box.now_ms + 4500;
  box.shown_pts = 0;
  tick(8);
  expect(box.starts == 0, "a picture that comes after 4 seconds is not a freeze");
  begin();
  press(125);
  tick(3);
  apply_skip(30000);
  box.picture_at_ms = box.now_ms + 3000;
  tick(6);
  expect(box.starts == 0, "nor is a slow skip");
}

static void test_real_freeze(void) {
  begin();
  press(125);
  tick(3);
  box.frozen = 1;
  const int64_t place = box.position_ms;
  for (int i = 0; i < 9 && !box.starts; i++) tick(1);
  expect(box.starts == 1, "a real freeze starts the recording again, once");
  expect(near(box.position_ms, place), "at the same place");
  tick(2);
  follow_tempo_limits();
  expect(published.tempo_allowed, "and the speed can be used again");
  press(150);
  tick(4);
  expect(box.clock == 1.5, "with the next press");
}

static void test_refused_keys(void) {
  begin();
  press(150);
  tick(4);
  box.refuse_trick = 1;
  toggle_pause();
  expect(!current.paused && playback_tempo() == 150, "a refused pause keeps the speed");
  apply_speed(2);
  expect(playback_tempo() == 150, "and so does a refused fast-forward");
}

static void test_normal_playback(void) {
  begin();
  apply_skip(30000);
  advance(100);
  sample_position(0);
  expect(near(published.position_ms, START_MS + 33000),
    "a skip tells its place before the first picture");
  tick(3);
  expect(near(published.position_ms, box.position_ms), "and it is right once a picture shows");
  const int seeks = box.seeks;
  apply_speed(8);
  tick(2);
  apply_speed(1);
  expect(box.seeks == seeks, "Play after fast-forward adds no seek");
  stop_playback();
  expect(box.stops == 1 && !stereo_held, "Stop works as before");
}

static void test_pause_while_opening(void) {
  static const int waits_ms[] = {0, 100, 300, 600};
  for (size_t i = 0; i < sizeof waits_ms / sizeof waits_ms[0]; i++) {
    begin();
    stop_playback();
    char message[96];
    expect(!start_recording(requested, "/recordings/test.ts", 0, message, sizeof message),
      "the recording starts");
    advance(waits_ms[i]);
    toggle_pause();
    expect(box.paused && current.paused, "a pause just after the start holds the recording");
    stop_playback();
    expect(!hangs, "and Stop after it does not hang the player");
  }
}

static void test_pause_at_the_end(void) {
  begin();
  box.ended = 1;
  const int64_t pressed_ms = box.now_ms;
  toggle_pause();
  expect(box.now_ms == pressed_ms, "a pause at the end of a recording does not wait");
  expect(!current.paused, "and the refused pause is not shown");
}

static void test_skip_in_a_pause(void) {
  begin();
  toggle_pause();
  advance(5000);
  const int64_t place = box.position_ms;
  apply_skip(30000);
  expect(!box.paused && !current.paused && published.state == UI_PLAYER_PLAYING,
    "a skip in a paused recording plays, and the box says so");
  expect(near(box.position_ms, place + 30000), "from the new place");
  toggle_pause();
  expect(box.paused && published.state == UI_PLAYER_PAUSED, "and the next press pauses");
  begin();
  press(150);
  tick(3);
  toggle_pause();
  apply_skip(30000);
  tick(3);
  expect(box.clock == 1.5, "a chosen speed comes back after the skip");
  begin();
  toggle_pause();
  box.refuse_seek = 1;
  apply_skip(30000);
  expect(box.paused && current.paused, "a refused skip leaves the pause");
}

static void test_keys_wait_for_the_opening(void) {
  begin();
  stop_playback();
  char message[96];
  expect(!start_recording(requested, "/recordings/test.ts", 0, message, sizeof message),
    "the recording starts");
  handled = requested;
  player_skip(30);
  player_set_paused(1);
  expect(!work_waiting(), "a skip and a Pause wait while the recording opens");
  follow_playback();
  expect(!work_waiting() && !box.seeks, "and nothing goes to the library");
  advance(OPENING_MS);
  follow_playback();
  expect(work_waiting(), "they go out when it plays");
  apply_wishes();
  advance(PICTURE_LATE_MS + PICTURE_MS);
  follow_playback();
  apply_wishes();
  expect(box.seeks == 1 && current.paused, "both, in their order");
}

static void test_quick_skips_add_up(void) {
  begin_with_an_old_place();
  player_skip(-10);
  apply_wishes();
  advance(100);
  player_skip(-10);
  expect(work_waiting(), "a second skip does not wait for the first");
  apply_wishes();
  expect(box.seeks == 2 && near(box.position_ms, START_MS - 20000),
    "Left, Left in 0.1 s goes back twice, though the library still tells the old place");
}

static void test_a_pause_after_quick_skips(void) {
  begin_with_an_old_place();
  player_skip(-10);
  apply_wishes();
  advance(50);
  player_skip(-10);
  player_set_paused(1);
  apply_wishes();
  expect(!box.paused && !work_waiting(), "the pause waits for the picture of the skip");
  advance(PICTURE_LATE_MS + PICTURE_MS);
  follow_playback();
  expect(work_waiting(), "and goes out with it");
  apply_wishes();
  sample_position(0);
  expect(box.paused && near(published.position_ms, START_MS - 20000),
    "Left, Left, Pause tells the new place");
  begin_with_an_old_place();
  player_skip(-10);
  apply_wishes();
  box.picture_at_ms = box.now_ms + 60000;
  player_set_paused(1);
  advance(SEEK_ARRIVES_MS);
  expect(work_waiting(), "a picture that never comes does not hold the pause");
  apply_wishes();
  advance(20000);
  sample_position(0);
  expect(box.paused && near(published.position_ms, START_MS - 10000),
    "and the place stays the new one");
}

static void test_a_rewind_after_a_skip(void) {
  begin_with_an_old_place();
  player_skip(-10);
  apply_wishes();
  advance(150);
  player_set_speed(-2);
  expect(!work_waiting(), "a rewind waits for the picture of the skip");
  advance(PICTURE_LATE_MS + PICTURE_MS);
  follow_playback();
  apply_wishes();
  expect(box.fast == -2 && near(box.position_ms, START_MS - 10000), "and starts at the new place");
}

static void test_a_rewind_to_the_start(void) {
  begin();
  handled = requested;
  player_wishes_reset(&wishes);
  player_set_speed(-2);
  apply_wishes();
  follow_playback();
  settle_wishes();
  expect(wishes.speed == -2, "the screen shows the rewind");
  box.fast = 0;
  follow_playback();
  settle_wishes();
  expect(wishes.speed == 1, "and normal speed when the library reaches the start");
}

static void test_a_skip_in_the_first_moment(void) {
  begin();
  stop_playback();
  forget_tempo();
  char message[96];
  expect(!start_recording(requested, "/recordings/test.ts", 0, message, sizeof message),
    "a recording starts at its start");
  handled = requested;
  player_wishes_reset(&wishes);
  advance(OPENING_MS);
  follow_playback();
  box.no_place = 1;
  player_skip(30);
  apply_wishes();
  box.no_place = 0;
  expect(box.seeks == 1 && near(box.position_ms, 30000),
    "a skip counts from the start before the library knows a place");
}

static void begin_with_an_old_place(void) {
  begin();
  handled = requested;
  player_wishes_reset(&wishes);
  box.keeps_old_place = 1;
}

static void test_order_of_presses(void) {
  begin();
  handled = requested;
  player_skip(30);
  player_set_speed(8);
  expect(!player_start(), "the player starts");
  wait_for_player();
  advance(SEEK_ARRIVES_MS);
  wait_for_player();
  expect(box.fast == 8 && trick_speed == 8, "Right, then Fast-forward, ends in fast-forward");
  expect(near(box.position_ms, START_MS + 30000), "from the new place");
}

static void wait_for_player(void) {
  for (int round = 0; round < 3; round++) {
    player_apply_four_three();
    int done = 0;
    while (!done) {
      pthread_mutex_lock(&player_lock);
      done = shape_requests_done == shape_requests;
      pthread_mutex_unlock(&player_lock);
      sched_yield();
    }
  }
}

static void begin(void) {
  if (playing) stop_playback();
  forget_tempo();
  memset(&published, 0, sizeof published);
  memset(&current, 0, sizeof current);
  memset(&shift, 0, sizeof shift);
  const int64_t now_ms = box.now_ms + 60000;
  memset(&box, 0, sizeof box);
  box.now_ms = now_ms;
  box.position_ms = START_MS;
  box.clock = 1;
  box.running = 1;
  const uint32_t decoder = 1;
  memcpy(gSettopParams + maker_place_usual(MAKER_AUDIO_DECODER), &decoder, sizeof decoder);
  current.media = PLAYER_RECORDING;
  current.position_trusted = 1;
  current.request = requested;
  snprintf(wanted_target, sizeof wanted_target, "/recordings/test.ts");
  playing = 1;
  look_for_an_open_recording();
  tick(3);
  box.position_ms = START_MS;
}

static void press(int percent) {
  apply_tempo(percent);
}

static void tick(int seconds) {
  for (int i = 0; i < seconds; i++) {
    advance(1000);
    sample_position(0);
    follow_tempo_limits();
    watch_tempo();
  }
}

static void advance(int64_t milliseconds) {
  box.now_ms += milliseconds;
  if (!box.running || box.paused || box.frozen) return;
  if (box.now_ms < box.picture_at_ms) return;
  box.position_ms += (int64_t)((double)milliseconds * (box.fast ? box.fast : box.clock));
  box.shown_pts = (word)(FIRST_PTS + box.position_ms * PTS_PER_MS);
}

static int near(int64_t position_ms, int64_t wanted_ms) {
  return llabs(position_ms - wanted_ms) <= 3000;
}

static void expect(int condition, const char *what) {
  if (condition) return;
  failures++;
  printf("FAIL %s\n", what);
}

static int fake_sleep(unsigned microseconds) {
  advance(microseconds / 1000);
  return 0;
}

int64_t timeshift_now_ms(void) {
  return box.now_ms;
}

static void flush(void) {
  box.picture_at_ms = box.now_ms + PICTURE_LATE_MS;
  box.shown_pts = 0;
}

int ymm_stream_playerGetStatus(int slot, int *mode, int *argument) {
  (void)slot;
  (void)argument;
  if (!box.running) return -99;
  const int opening = box.ended || box.now_ms < box.open_at_ms;
  *mode = opening ? VENDOR_MODE_OPENING : box.paused ? TRICK_PAUSE
    : box.fast > 1 ? TRICK_FORWARD : box.fast < 0 ? TRICK_BACKWARD : TRICK_RESUME;
  return 0;
}

int ymm_stream_playerGetPlaytime(int slot, word *milliseconds) {
  (void)slot;
  if (box.no_place) return -100;
  if (box.keeps_old_place && box.now_ms < box.picture_at_ms) {
    *milliseconds = (word)box.old_position_ms;
    return 0;
  }
  *milliseconds = box.shown_pts ? (word)box.position_ms : 0;
  return 0;
}

int ymm_stream_playerGetTotalTime(int slot, word *milliseconds) {
  (void)slot;
  *milliseconds = LENGTH_MS;
  return 0;
}

int ymm_decoder_setVideoFreeze(int freeze) {
  (void)freeze;
  return 0;
}

int ymm_decoder_setSTCTrickModeDisable(int slot) {
  (void)slot;
  box.clock_resets++;
  const struct playback_clock clock =
    playback_tempo_clock(playback_tempo(), (struct playback_clock){1, 0});
  box.clock = (double)clock.increment / (clock.prescale + 1);
  return 0;
}

int ymm_stream_playerSetTrickMode(int slot, int mode, int argument) {
  if (mode == TRICK_SEEK_MS) {
    if (box.refuse_seek) return -1;
    box.seeks++;
    box.old_position_ms = box.now_ms < box.picture_at_ms ? box.old_position_ms : box.position_ms;
    box.position_ms = argument;
    box.fast = 0;
    box.paused = 0;
    flush();
    return ymm_decoder_setSTCTrickModeDisable(slot);
  }
  if (box.refuse_trick || box.ended) return -1;
  if (mode == TRICK_PAUSE && box.now_ms < box.open_at_ms) box.pause_stored = 1;
  const int flushes = mode == TRICK_RESUME && abs(box.fast) > 2;
  box.paused = mode == TRICK_PAUSE;
  box.fast = mode == TRICK_FORWARD ? argument : mode == TRICK_BACKWARD ? -argument : 0;
  if (flushes) flush();
  return ymm_decoder_setSTCTrickModeDisable(slot);
}

int ymm_stream_playerStart(int slot, const char *url, int mode) {
  (void)slot;
  (void)url;
  (void)mode;
  box.running = 1;
  box.frozen = 0;
  box.starts++;
  box.paused = 0;
  box.open_at_ms = box.now_ms + OPENING_MS;
  box.position_ms = 0;
  flush();
  return 0;
}

int ymm_stream_playerStop(int slot) {
  (void)slot;
  hangs += box.pause_stored;
  box.pause_stored = 0;
  box.running = 0;
  box.stops++;
  return 0;
}

int ys_set_audio_output(void) {
  return 0;
}

int NEXUS_AudioDecoder_GetStatus(void *decoder, void *status) {
  (void)decoder;
  (void)status;
  return 0;
}

void NEXUS_AudioDecoder_GetTrickState(void *decoder, struct playback_sound *state) {
  (void)decoder;
  memset(state, 0, sizeof *state);
  state->rate = (uint32_t)playback_tempo() * 10;
}

int mosaic_main_decoder_status(void *status) {
  word *words = status;
  words[STATUS_STARTED] = 1;
  words[VIDEO_STATUS_WIDTH] = 1920;
  words[VIDEO_STATUS_HEIGHT] = 1080;
  words[VIDEO_STATUS_FRAME_RATE] = 3;
  words[VIDEO_STATUS_PTS] = box.shown_pts;
  words[STATUS_DISPLAYED] = box.shown_pts
    ? (word)((box.now_ms - box.picture_at_ms) / PICTURE_MS + 1)
    : 0;
  return 0;
}
