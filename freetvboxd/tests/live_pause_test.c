#include <sched.h>
#include <unistd.h>
#define usleep fake_sleep
static int fake_sleep(unsigned microseconds);
#include "player.c"
#include "vendor_player.c"

#define BEGAN_MS 1000000
#define KEY_GAP_MS 1000
#define SEGMENT 1
#define BUFFER_MS 10000
#define FIRST_PICTURE_MS 300
#define PICTURE_MS 40
#define STEP_MS 20
#define PTS_BASE 2900000000U
#define WATCH_MS 30000
#define ROUNDING_MS 100
#define PLAY_LIMIT_MS 1000
#define WAITED_LIMIT_MS 1500
#define TEN_MINUTES_MS 600000

char gSettopParams[4096];

static struct {
  int64_t now_ms;
  int64_t oldest_ms;
  int64_t buffer_ended_ms;
  int64_t address_ms;
  int64_t first_ms;
  int64_t place_ms;
  int64_t buffered_until_ms;
  int64_t picture_at_ms;
  int64_t lowest_ms;
  int64_t drift_in_a_pause_ms;
  word last_pts;
  word clock_change;
  int64_t clock_changed_ms;
  int no_picture;
  int live;
  int running;
  int paused;
  int went_back;
  int pause_stored;
  int64_t press_at_ms;
  int64_t picture_comes_ms;
  int opened;
  int press_is_stop;
  int starts;
  int stops;
  int claims;
  int tuner_held;
  int stop_in_claim;
  int lookup_fails;
} box;

static int hangs;

static int failures;

static void test_place_rule(void);
static void test_pauses(int64_t first_ms, int64_t second_ms);
static void test_many_pauses(void);
static void test_skip_then_pause(int64_t skip_ms);
static void test_skip_in_a_pause(void);
static void test_quick_presses(void);
static void test_buffer_end_passes(void);
static void test_buffer_stops(void);
static void test_stop_after_play(void);
static void test_player_opens_again(void);
static void test_pause_just_after_the_jump(void);
static void test_new_clock_of_the_channel(void);
static void test_time_moves_in_a_pause(void);
static void test_pause_before_the_new_picture(void);
static void test_pause_while_opening(void);
static void test_press_ends_the_wait(int is_stop, int64_t limit_ms, const char *what);
static void test_two_pauses_in_the_wait(void);
static void test_skip_just_after_the_jump(void);
static void test_order_of_presses(void);
static void press_pause(void);
static void test_a_claim_that_ends_too_late(void);
static void test_a_lookup_ends_for_a_newer_wish(void);
static void wait_for_player(void);
static void test_picture_in_picture(void);
static int opening(void);
static void open_at_target(void);
static void press_when_due(void);
static void watch_channel(void);
static void pause_for(int64_t milliseconds);
static void watch(int64_t milliseconds);
static void expect_playing_from(int64_t place_ms, const char *what);
static void step(void);
static int64_t key_picture_before(int64_t place_ms);
static word pts_of(int64_t place_ms);
static int64_t distance(int64_t left, int64_t right);
static void expect(int condition, const char *what);

int main(void) {
  test_place_rule();
  test_pauses(5000, 3000);
  test_pauses(5000, 10000);
  test_pauses(1000, 1000);
  test_pauses(TEN_MINUTES_MS, TEN_MINUTES_MS);
  test_many_pauses();
  test_skip_then_pause(-10000);
  test_skip_then_pause(10000);
  test_skip_in_a_pause();
  test_quick_presses();
  test_buffer_end_passes();
  test_buffer_stops();
  test_stop_after_play();
  test_player_opens_again();
  test_pause_just_after_the_jump();
  test_new_clock_of_the_channel();
  test_time_moves_in_a_pause();
  test_pause_before_the_new_picture();
  test_pause_while_opening();
  test_press_ends_the_wait(1, 300, "Stop ends the wait for a picture at once");
  test_press_ends_the_wait(0, 1300, "Pause ends the wait for a picture after a second");
  test_two_pauses_in_the_wait();
  test_skip_just_after_the_jump();
  test_picture_in_picture();
  test_a_claim_that_ends_too_late();
  test_a_lookup_ends_for_a_newer_wish();
  test_order_of_presses();
  expect(!hangs, "no order of the tests hangs the vendor player");
  if (failures) return 1;
  printf("live pause: all passed\n");
  return 0;
}

static void test_place_rule(void) {
  const struct timeshift_stream_view playing_on = {.shown_pts = 900, .pts_before_open = 100,
    .kept_pts = 800, .shown_found = 1, .shown_at_ms = 84700, .position_ms = 84705};
  expect(timeshift_place_pts(&playing_on) == 900, "the shown picture is the place");
  struct timeshift_stream_view view = playing_on;
  view.shown_at_ms = 11665;
  expect(timeshift_place_pts(&view) == 800, "a picture from an old place is not the place");
  view = playing_on;
  view.shown_pts = 100;
  expect(timeshift_place_pts(&view) == 800, "a picture from before the opening is not the place");
  view.shown_pts = 0;
  expect(timeshift_place_pts(&view) == 800, "no picture is not the place");
  view = playing_on;
  view.shown_found = 0;
  expect(timeshift_place_pts(&view) == 900, "a picture without a known time is the place");
}

static void test_pauses(int64_t first_ms, int64_t second_ms) {
  char what[80];
  watch_channel();
  int64_t place_ms = box.place_ms;
  pause_for(first_ms);
  snprintf(what, sizeof what, "live TV goes on after a pause of %lld ms", (long long)first_ms);
  expect_playing_from(place_ms, what);
  place_ms = box.place_ms;
  pause_for(second_ms);
  snprintf(what, sizeof what, "and after a second pause of %lld ms", (long long)second_ms);
  expect_playing_from(place_ms, what);
}

static void test_many_pauses(void) {
  watch_channel();
  for (int press = 0; press < 12; press++) {
    const int64_t place_ms = box.place_ms;
    pause_for(3000);
    expect_playing_from(place_ms, "each of many pauses keeps its place");
  }
}

static void test_skip_then_pause(int64_t skip_ms) {
  watch_channel();
  pause_for(60000);
  watch(20000);
  const int64_t before_ms = box.place_ms;
  apply_skip((int)skip_ms);
  expect(distance(box.place_ms, before_ms + skip_ms) < PLAY_LIMIT_MS, "a skip goes to its place");
  watch(5000);
  const int64_t place_ms = box.place_ms;
  pause_for(3000);
  expect_playing_from(place_ms, "a pause after a skip keeps its place");
}

static void test_skip_in_a_pause(void) {
  watch_channel();
  pause_for(60000);
  watch(20000);
  const int64_t place_ms = box.place_ms;
  toggle_pause();
  watch(3000);
  apply_skip(-10000);
  expect(distance(box.place_ms, place_ms - 10000) < PLAY_LIMIT_MS, "a skip in a pause plays there");
  box.lowest_ms = box.place_ms;
  watch(WATCH_MS);
  expect(box.lowest_ms >= place_ms - 10000 - ROUNDING_MS, "and does not go back later");
}

static void test_quick_presses(void) {
  watch_channel();
  pause_for(5000);
  watch(20000);
  const int64_t place_ms = box.place_ms;
  for (int press = 0; press < 6; press++) toggle_pause();
  expect_playing_from(place_ms, "quick presses keep the place");
}

static void test_buffer_end_passes(void) {
  watch_channel();
  pause_for(5000);
  watch(20000);
  toggle_pause();
  watch(TEN_MINUTES_MS);
  box.oldest_ms = box.now_ms - 60000;
  const int64_t oldest_ms = box.oldest_ms;
  toggle_pause();
  expect(distance(box.place_ms, oldest_ms) <= KEY_GAP_MS + PLAY_LIMIT_MS,
    "Play goes on from the oldest part when the place is gone");
  box.lowest_ms = box.place_ms;
  watch(WATCH_MS);
  expect(box.lowest_ms >= oldest_ms && box.place_ms >= oldest_ms + WATCH_MS,
    "and plays on from there");
}

static void test_buffer_stops(void) {
  watch_channel();
  pause_for(60000);
  watch(10000);
  box.buffer_ended_ms = box.now_ms;
  watch(30000);
  expect(shift.active && !box.live, "a full disk leaves what was kept to watch");
  toggle_pause();
  watch(60000);
  expect(shift.active && shift.paused, "and a pause stays a pause");
  toggle_pause();
  watch(60000);
  expect(!shift.active && box.live, "live TV comes back at the end of what was kept");
  expect(published.state == UI_PLAYER_PLAYING && !published.timeshift.shifted, "and shows as live");
}

static void test_stop_after_play(void) {
  watch_channel();
  pause_for(5000);
  watch(20000);
  pause_for(3000);
  const int stops = box.stops;
  stop_playback();
  expect(box.stops == stops + 1 && !box.running, "Stop just after Play stops the player once");
  expect(!playing && !shift.active, "and live pause is over");
  watch_channel();
  pause_for(5000);
  watch(20000);
  toggle_pause();
  stop_playback();
  expect(!box.running && !playing, "Stop in a pause stops the player");
}

static void test_player_opens_again(void) {
  watch_channel();
  pause_for(5000);
  watch(60000);
  const int64_t place_ms = box.place_ms;
  box.place_ms = box.address_ms;
  watch(SHIFT_TICK_MS);
  box.lowest_ms = box.place_ms;
  expect(distance(box.place_ms, place_ms) <= PLAY_LIMIT_MS,
    "a player that opens the address again goes on from the place");
  watch(WATCH_MS);
  expect(box.lowest_ms >= place_ms - SHIFT_TICK_MS - ROUNDING_MS, "and stays there");
}

static void test_pause_just_after_the_jump(void) {
  watch_channel();
  pause_for(5000);
  watch(60000);
  const int64_t place_ms = box.place_ms;
  box.place_ms = box.address_ms;
  toggle_pause();
  toggle_pause();
  expect(distance(box.place_ms, place_ms) <= PLAY_LIMIT_MS,
    "Pause between the jump and the next look keeps the place");
}

static void test_new_clock_of_the_channel(void) {
  watch_channel();
  pause_for(5000);
  watch(20000);
  const int64_t place_ms = box.place_ms;
  box.clock_changed_ms = place_ms + 2000;
  box.clock_change = 0U - 2000000000U;
  watch(WATCH_MS);
  expect(box.place_ms > place_ms + WATCH_MS - 3000, "a new clock of the channel does not hold it");
  expect(box.starts <= 3, "and opens the stream once at most");
}

static void test_time_moves_in_a_pause(void) {
  watch_channel();
  pause_for(5000);
  watch(20000);
  const int64_t place_ms = box.place_ms;
  box.drift_in_a_pause_ms = -10000;
  toggle_pause();
  const int starts = box.starts;
  watch(3000);
  expect(box.starts == starts && shift.paused, "a pause stays a pause");
  expect(distance(shift.position_ms, place_ms) <= ROUNDING_MS, "and keeps its place");
}

static void test_pause_before_the_new_picture(void) {
  watch_channel();
  pause_for(60000);
  watch(20000);
  const int64_t place_ms = box.place_ms;
  box.no_picture = 1;
  apply_skip(-15000);
  toggle_pause();
  box.no_picture = 0;
  toggle_pause();
  expect(distance(box.place_ms, place_ms - 15000) <= KEY_GAP_MS + PLAY_LIMIT_MS,
    "a pause before the picture of a skip keeps the place of the skip");
}

static void test_pause_while_opening(void) {
  watch_channel();
  pause_for(60000);
  watch(20000);
  const int64_t place_ms = box.place_ms;
  box.no_picture = 1;
  for (int press = 0; press < 5; press++) toggle_pause();
  expect(!hangs, "Pause while the stream opens, then Play, does not hang the player");
  expect(shift.paused && published.state == UI_PLAYER_PAUSED, "and Pause holds live TV");
  watch(5000);
  expect(shift.paused && distance(shift.paused_at_ms, place_ms) <= KEY_GAP_MS + ROUNDING_MS,
    "the pause keeps its place");
  box.no_picture = 0;
  toggle_pause();
  expect_playing_from(place_ms, "and Play goes on from it");
}

static void test_press_ends_the_wait(int is_stop, int64_t limit_ms, const char *what) {
  watch_channel();
  pause_for(60000);
  watch(20000);
  toggle_pause();
  box.no_picture = 1;
  const int starts = box.starts;
  const int64_t pressed_ms = box.now_ms;
  box.press_is_stop = is_stop;
  box.press_at_ms = pressed_ms + 100;
  toggle_pause();
  expect(box.now_ms - pressed_ms <= limit_ms && box.starts == starts + 1, what);
  requested = current.request;
  player_wishes_reset(&wishes);
}

static void test_two_pauses_in_the_wait(void) {
  watch_channel();
  pause_for(60000);
  watch(20000);
  while (box.place_ms % KEY_GAP_MS < KEY_GAP_MS / 2) watch(SHIFT_TICK_MS);
  const int64_t place_ms = box.place_ms;
  toggle_pause();
  box.no_picture = 1;
  box.picture_comes_ms = box.now_ms + 1500;
  press_pause();
  press_pause();
  toggle_pause();
  watch(SHIFT_TICK_MS);
  expect(box.place_ms >= place_ms && box.place_ms <= place_ms + WAITED_LIMIT_MS,
    "Pause twice in the wait for a picture keeps the place");
  player_wishes_reset(&wishes);
}

static void test_skip_just_after_the_jump(void) {
  watch_channel();
  pause_for(5000);
  watch(60000);
  const int64_t place_ms = box.place_ms;
  box.place_ms = box.address_ms;
  apply_skip(-10000);
  expect(distance(box.place_ms, place_ms - 10000) <= PLAY_LIMIT_MS,
    "a skip between the jump and the next look counts from the place");
}

static void test_picture_in_picture(void) {
  watch_channel();
  pip.open = 1;
  toggle_pause();
  expect(!shift.active && box.live, "Pause does nothing in picture in picture");
  pip.open = 0;
}

static void watch_channel(void) {
  if (playing) stop_playback();
  const int64_t now_ms = box.now_ms > BEGAN_MS ? box.now_ms : BEGAN_MS;
  memset(&box, 0, sizeof box);
  memset(&current, 0, sizeof current);
  box.now_ms = now_ms;
  box.oldest_ms = now_ms;
  box.place_ms = now_ms;
  box.lowest_ms = now_ms;
  box.live = 1;
  current.media = PLAYER_LIVE;
  playing = 1;
  watch(12000);
}

static void pause_for(int64_t milliseconds) {
  toggle_pause();
  expect(shift.paused && published.state == UI_PLAYER_PAUSED, "Pause holds live TV");
  watch(milliseconds);
  const int64_t pressed_ms = box.now_ms;
  toggle_pause();
  expect(!shift.paused && published.state == UI_PLAYER_PLAYING, "Play lets it go on");
  expect(box.now_ms - pressed_ms <= PLAY_LIMIT_MS, "within a second");
}

static void watch(int64_t milliseconds) {
  const int64_t until_ms = box.now_ms + milliseconds;
  while (box.now_ms < until_ms) {
    for (int gone = 0; gone < SHIFT_TICK_MS; gone += STEP_MS) step();
    watch_live();
  }
}

static void expect_playing_from(int64_t place_ms, const char *what) {
  box.lowest_ms = box.place_ms;
  watch(WATCH_MS);
  const int kept = box.lowest_ms >= place_ms - ROUNDING_MS - HOLD_BACKOFF_MS;
  const int went_on = distance(box.place_ms, place_ms + WATCH_MS) <= PLAY_LIMIT_MS;
  const int says_so = distance(shift.position_ms, box.place_ms) <= SHIFT_TICK_MS;
  expect(kept && went_on && says_so, what);
}

static void test_a_claim_that_ends_too_late(void) {
  const unsigned id = ++requested;
  char message[96] = "";
  box.claims = 0;
  box.tuner_held = 0;
  box.stop_in_claim = 1;
  expect(start_live(id, "channel", message, sizeof message),
    "a claim for an old wish starts nothing");
  expect(box.claims == 1 && !box.tuner_held, "and gives its tuner back");
  expect(!live_given_up(), "and the next claim is wanted");
  box.stop_in_claim = 0;
}

static void test_a_lookup_ends_for_a_newer_wish(void) {
  const unsigned id = ++requested;
  char message[96] = "";
  const int64_t began_ms = box.now_ms;
  box.lookup_fails = 1;
  box.press_is_stop = 1;
  box.press_at_ms = began_ms + 100;
  expect(start_live(id, "channel", message, sizeof message), "a lookup for an old wish ends");
  expect(box.now_ms - began_ms <= 200, "at once");
  box.lookup_fails = 0;
}

int freetvboxd_live_claim(uint32_t frequency_hz, uint32_t **module) {
  static word settings[32];
  (void)frequency_hz;
  *module = settings;
  box.claims++;
  box.tuner_held = 1;
  if (box.stop_in_claim) requested++;
  return 1;
}

void freetvboxd_live_release(int tag) {
  (void)tag;
  box.tuner_held = 0;
}

int tvh_read_live_service(const char *uuid, struct tvh_live_service *service) {
  (void)uuid;
  memset(service, 0, sizeof *service);
  return box.lookup_fails ? 5 : 0;
}

static void press_pause(void) {
  player_set_paused(!wishes.paused);
}

static void test_order_of_presses(void) {
  watch_channel();
  pause_for(60000);
  watch(20000);
  const int64_t place_ms = box.place_ms;
  handled = requested;
  current.request = requested;
  player_skip(-10);
  player_skip(-10);
  press_pause();
  expect(!player_start(), "the player starts");
  wait_for_player();
  expect(shift.paused, "Left, Left, Pause that wait together end paused");
  expect(distance(shift.position_ms, place_ms - 20000) <= PLAY_LIMIT_MS, "at the new place");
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

static int opening(void) {
  return box.no_picture || box.now_ms < box.picture_at_ms;
}

static void press_when_due(void) {
  if (!box.press_at_ms || box.now_ms < box.press_at_ms) return;
  box.press_at_ms = 0;
  if (box.press_is_stop) requested++;
  else press_pause();
}

static void open_at_target(void) {
  box.opened = 1;
  if (!start_pts_armed) return;
  box.place_ms += (int32_t)(start_pts_target - pts_of(box.address_ms)) / PTS_PER_MS;
}

static void step(void) {
  box.now_ms += STEP_MS;
  press_when_due();
  if (box.picture_comes_ms && box.now_ms >= box.picture_comes_ms) {
    box.picture_comes_ms = 0;
    box.no_picture = 0;
  }
  if (box.running && !box.opened && !opening()) open_at_target();
  if (box.live) {
    box.place_ms = box.now_ms;
    return;
  }
  if (!box.running || box.paused || box.no_picture || box.now_ms < box.picture_at_ms) return;
  if (box.went_back && box.place_ms >= box.buffered_until_ms) {
    box.went_back = 0;
    box.place_ms = box.address_ms;
  }
  const int64_t end_ms = box.buffer_ended_ms ? box.buffer_ended_ms : box.now_ms;
  if (box.place_ms + STEP_MS < end_ms) box.place_ms += STEP_MS;
  if (box.place_ms < box.lowest_ms) box.lowest_ms = box.place_ms;
}

static int fake_sleep(unsigned microseconds) {
  for (unsigned gone = 0; gone < microseconds; gone += STEP_MS * 1000) step();
  return 0;
}

static int64_t key_picture_before(int64_t place_ms) {
  return place_ms / KEY_GAP_MS * KEY_GAP_MS;
}

static word pts_of(int64_t place_ms) {
  const int changed = box.clock_changed_ms && place_ms >= box.clock_changed_ms;
  return PTS_BASE + (word)(place_ms * PTS_PER_MS) + (changed ? box.clock_change : 0);
}

static int64_t distance(int64_t left, int64_t right) {
  return left > right ? left - right : right - left;
}

static void expect(int condition, const char *what) {
  if (condition) return;
  failures++;
  printf("FAIL %s (place %lld, position %lld, state %d)\n", what, (long long)box.place_ms,
    (long long)shift.position_ms, published.state);
}

int64_t timeshift_now_ms(void) {
  return box.now_ms;
}

int timeshift_ready(void) {
  return !box.buffer_ended_ms;
}

int64_t timeshift_oldest_ms(void) {
  return box.oldest_ms;
}

int timeshift_find(int64_t at_ms, struct timeshift_spot *spot) {
  const int64_t wanted_ms = at_ms < box.oldest_ms ? box.oldest_ms
    : at_ms > box.now_ms ? box.now_ms : at_ms;
  *spot = (struct timeshift_spot){.segment = SEGMENT, .started_ms = box.oldest_ms,
    .available_ms = box.now_ms - box.oldest_ms, .offset_ms = wanted_ms - box.oldest_ms};
  return 0;
}

int timeshift_find_picture(uint32_t pts, struct timeshift_picture *picture) {
  int found = 0;
  for (int64_t at_ms = key_picture_before(box.now_ms); at_ms >= box.oldest_ms; at_ms -= KEY_GAP_MS) {
    const int32_t gap = (int32_t)(pts - pts_of(at_ms));
    if (gap < 0 || gap > 10000 * PTS_PER_MS) continue;
    if (found && gap >= (int32_t)(pts - picture->pts)) continue;
    found = 1;
    *picture = (struct timeshift_picture){.segment = SEGMENT, .offset = (unsigned long long)at_ms,
      .pts = pts_of(at_ms), .at_ms = at_ms};
  }
  return !found;
}

int ys_dvb_play_stop(void) {
  box.live = 0;
  return 0;
}

int ys_dvb_play_start(word band, void *info) {
  (void)band;
  (void)info;
  box.live = 1;
  return 0;
}

int ymm_stream_playerStart(int slot, const char *url, int mode) {
  (void)slot;
  (void)mode;
  const char *offset = strstr(url, "offset=");
  const char *from = strstr(url, "from_ms=");
  if (!offset && !from) return -1;
  box.address_ms = offset ? atoll(offset + 7) : key_picture_before(atoll(from + 8) + KEY_GAP_MS - 1);
  box.first_ms = box.address_ms;
  box.place_ms = box.address_ms;
  box.opened = 0;
  box.running = 1;
  box.paused = 0;
  box.went_back = 0;
  box.starts++;
  box.picture_at_ms = box.now_ms + FIRST_PICTURE_MS;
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

int ymm_stream_playerSetTrickMode(int slot, int mode, int argument) {
  (void)slot;
  (void)argument;
  if (mode == TRICK_PAUSE) box.paused = 1;
  if (mode == TRICK_PAUSE && opening()) box.pause_stored = 1;
  if (mode != TRICK_RESUME) return 0;
  box.paused = 0;
  box.went_back = 1;
  box.buffered_until_ms = box.place_ms + BUFFER_MS;
  return 0;
}

int ymm_stream_playerGetStatus(int slot, int *mode, int *argument) {
  (void)slot;
  (void)argument;
  if (!box.running) return -99;
  *mode = opening() ? VENDOR_MODE_OPENING : box.paused ? TRICK_PAUSE : TRICK_RESUME;
  return 0;
}

int ymm_stream_playerGetPlaytime(int slot, word *milliseconds) {
  (void)slot;
  const int64_t drift_ms = box.paused ? box.drift_in_a_pause_ms : 0;
  const int32_t gone = (int32_t)(pts_of(box.place_ms) - pts_of(box.first_ms)) / PTS_PER_MS;
  *milliseconds = gone + drift_ms > 0 ? (word)(gone + drift_ms) : 0;
  return 0;
}

int ymm_stream_playerGetTotalTime(int slot, word *milliseconds) {
  (void)slot;
  (void)milliseconds;
  return -1;
}

int mosaic_main_decoder_status(void *status) {
  word *words = status;
  const int shown = box.live || (box.running && !box.no_picture && box.now_ms >= box.picture_at_ms);
  if (shown) box.last_pts = pts_of(box.place_ms);
  words[STATUS_STARTED] = box.live || box.running;
  words[VIDEO_STATUS_PTS] = box.last_pts;
  words[STATUS_DISPLAYED] = !shown ? 0 : box.live
    ? 100000
    : (word)((box.now_ms - box.picture_at_ms) / PICTURE_MS + 1);
  return 0;
}

int ymm_decoder_setVideoFreeze(int freeze) {
  (void)freeze;
  return 0;
}

int ymm_decoder_setSTCTrickModeDisable(int slot) {
  (void)slot;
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
}

int library_channel_radio(const char *uuid) {
  (void)uuid;
  return 0;
}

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
  return id;
}

int media_session_read(unsigned id, struct media_session_view *view) {
  (void)id;
  memset(view, 0, sizeof *view);
  return -1;
}
