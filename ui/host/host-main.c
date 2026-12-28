#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <mach/mach.h>
#include <malloc/malloc.h>
#include <unistd.h>
#include "lvgl.h"
#include "ui_disk_space.h"
#include "ui_layer_rows.h"
#include "ui_agent.h"
#include "ui_kids.h"
#include "src/core/lv_obj_draw_private.h"
#include "src/display/lv_display_private.h"
#include "src/misc/lv_area_private.h"
#include "ui.h"
#include "ui_internal.h"
#include "ui_guide_internal.h"
#include "guide-samples.h"
#include "lodepng/lodepng.h"
#include "ui_disk_screen.h"
#include "ui_reset.h"
#include "ui_racer_rules.h"
#include "ui_runner_rules.h"
#include "ui_snake_rules.h"
#include "ui_snake_fence.h"
#include "ui_tennis_rules.h"
#include "ui_up_next_rules.h"
#include "disk_notice.h"
#include "picture.h"
#include "present_timing.h"
#include "game_art.h"
#include "game_art_pack_files.h"
#include "live_clash_notice.h"
#include "recording_rules.h"
#include "watch_words.h"
#include "install_hold.h"
#include "tests/golf_shots.h"
#include "ui_golf_rules.h"
#include "board_art.h"
#include "board_autopilot.h"
#include "board_game.h"
#include "golf_board.h"
#include "game_shared.h"
#include "racer_board.h"
#include "runner_board.h"
#include "tennis_board.h"

#define WIDTH ui_px(UI_DESIGN_WIDTH)
#define HEIGHT ui_px(UI_DESIGN_HEIGHT)
#define FRAME_PIXELS (UI_DESIGN_WIDTH * UI_DESIGN_HEIGHT)
#define MOCK_SETTLE_MS 1000
#define ALL_GAME_TIPS_SEEN 0x3f
#define PAUSE_RESTART_ROW 2
#define PAUSE_QUIT_ROW 3
#define TIP_KEY_GUARD_MS 600
#define RECORD_PRESS_SETTLE_MS 1000
#define COVER_OK_GUARD_MS 320
#define COVER_WAIT_MS 2000
#define MAX_PIXELS UI_SHARP_PIXELS(UI_DESIGN_WIDTH, UI_DESIGN_HEIGHT)
#define SAMPLE_NOW 1796805120
#define PROGRAMME_RESULT UI_VOICE_RESULT_PROGRAMME, UI_PLACE_NONE, ""
#define AIRING_TIMES(minutes_in, minutes_long) \
  SAMPLE_NOW - (minutes_in) * 60, SAMPLE_NOW + ((minutes_long) - (minutes_in)) * 60, 0, ""
#define AIRING(minutes_in, minutes_long) AIRING_TIMES(minutes_in, minutes_long), 0, 0, 0, 0, 0, 0
#define RECORDING_AIRING(minutes_in, minutes_long) \
  AIRING_TIMES(minutes_in, minutes_long), 1, 0, 0, 0, 0, 0
#define NOT_AIRING 0, 0, 0, "", 0, 0, 0, 0, 0, 0
#define SAMPLE_EVENTS (sizeof sample_events / sizeof sample_events[0])
#define SAMPLE_CHANNELS (sizeof sample_channels / sizeof sample_channels[0])
#define SAMPLE_TEXT 65536

#define SORT_ORDERS UI_RECORDINGS_SORT_COUNT
#define SAMPLE_RECORDINGS 32
#define BOX_STRIP_LINES 80
#define HOUR 3600
#define DAY 86400

static uint32_t pixels[MAX_PIXELS];
static uint32_t box_strip[MAX_PIXELS];
static uint32_t box_layer[MAX_PIXELS];
static struct ui_recording sample_recordings[SAMPLE_RECORDINGS];
static int sample_recording_count;
static int recordings_changed;
static struct ui_recording sample_deleted[SAMPLE_RECORDINGS];
static int sample_deleted_count;
static int started_recording = -1;
static enum ui_recording_action started_action;
static int next_airing_searches;
static int next_airing_recorded = -1;
static struct ui_scheduled sample_scheduled[UI_SCHEDULE_LIMIT];
static int sample_scheduled_count;
static struct ui_series_rule sample_series[UI_SERIES_LIMIT];
static int sample_series_count;
static int schedule_changed;
static uint32_t fake_ms;
static int failures;
static int subtitle_toggles;
static int chosen_audio_track = -1;
static int chosen_subtitle_track = -1;
static int saved_subtitle_background = -1;
static int saved_game_fill = -1;
static int saved_game_backdrop = -1;

static uint32_t tick(void) {
  return fake_ms;
}

static uint32_t tick_start(void) {
  const char *start = getenv("FREETVBOX_HOST_TICK_START_MS");
  return start ? (uint32_t)strtoull(start, NULL, 10) : 0;
}

static void copy_to_box_layer(const lv_area_t *area, const uint8_t *map, size_t row_bytes) {
  const struct ui_layer layer = {(uint8_t *)box_layer, (uint32_t)WIDTH * 4};
  ui_layer_copy_rows(&layer, area, map, row_bytes, NULL);
}

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *map) {
  const size_t row_bytes = (size_t)WIDTH * 4;
  copy_to_box_layer(area, map + (size_t)area->y1 * row_bytes + (size_t)area->x1 * 4, row_bytes);
  lv_display_flush_ready(display);
}

static void flush_strip(lv_display_t *display, const lv_area_t *area, uint8_t *map) {
  const int width = lv_area_get_width(area);
  const uint32_t *source = (const uint32_t *)map;
  copy_to_box_layer(area, map, (size_t)width * 4);
  for (int y = area->y1; y <= area->y2; y++) {
    uint32_t *target = &pixels[(size_t)y * WIDTH + (size_t)area->x1];
    for (int x = 0; x < width; x++) target[x] = source[x] | 0xff000000U;
    source += width;
  }
  lv_display_flush_ready(display);
}

static void use_display_buffers(lv_display_t *display) {
  if (!getenv("FREETVBOX_HOST_BOX_STRIPS")) {
    lv_display_set_buffers(display, pixels, NULL, sizeof pixels, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush);
    return;
  }
  lv_display_set_buffers(display, box_strip, NULL, (uint32_t)(WIDTH * BOX_STRIP_LINES * 4),
    LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, flush_strip);
}

static void put_le(uint8_t *at, uint32_t value, int bytes) {
  for (int i = 0; i < bytes; i++) at[i] = (uint8_t)(value >> (8 * i));
}

static uint8_t *preview_frame;

static int host_sharp(void) {
  const char *scale = getenv("FREETVBOX_HOST_SCALE");
  return scale && !strcmp(scale, "1.5");
}

#define LIVE_MENU_DIM 94

struct live_menu_style {
  int dim_percent;
  const char *key;
  const char *text;
  const char *name;
};

static void load_preview_frame(void) {
  const char *path = getenv("PREVIEW_FRAME");
  FILE *file = path ? fopen(path, "rb") : NULL;
  if (!file) return;
  preview_frame = malloc(FRAME_PIXELS * 3);
  if (preview_frame && fread(preview_frame, 3, FRAME_PIXELS, file) != FRAME_PIXELS) {
    free(preview_frame);
    preview_frame = NULL;
  }
  fclose(file);
}

static lv_area_t pip_video;
static int pip_video_shown;
static uint8_t *pip_window_frame;

static uint32_t window_pixel(int x, int y) {
  if (!pip_window_frame) return 0x202830U;
  const size_t at = ((size_t)y * (size_t)ui_px(UI_PIP_WIDTH) + (size_t)x) * 3;
  const uint8_t *pixel = pip_window_frame + at;
  return (uint32_t)pixel[0] << 16 | (uint32_t)pixel[1] << 8 | pixel[2];
}

static uint32_t video_placeholder(int x, int y) {
  const int in_window = pip_video_shown && x >= pip_video.x1 && x <= pip_video.x2 &&
    y >= pip_video.y1 && y <= pip_video.y2;
  if (in_window) return window_pixel(x - pip_video.x1, y - pip_video.y1);
  if (preview_frame) {
    const size_t frame_x = (size_t)x * UI_DESIGN_WIDTH / WIDTH;
    const size_t frame_y = (size_t)y * UI_DESIGN_HEIGHT / HEIGHT;
    const uint8_t *pixel = preview_frame + (frame_y * UI_DESIGN_WIDTH + frame_x) * 3;
    return (uint32_t)pixel[0] << 16 | (uint32_t)pixel[1] << 8 | pixel[2];
  }
  const int stripe = ((x + y) / ui_px(40)) % 2;
  return stripe ? 0x3a5a78U : 0x2c4660U;
}

static uint32_t blend_channel(uint32_t top, uint32_t bottom, uint32_t alpha, int shift) {
  const uint32_t a = (top >> shift) & 0xff;
  const uint32_t b = (bottom >> shift) & 0xff;
  return ((a * alpha + b * (255 - alpha)) / 255) << shift;
}

static uint32_t over_video(uint32_t pixel, int x, int y) {
  const uint32_t alpha = pixel >> 24;
  const uint32_t video = video_placeholder(x, y);
  return 0xff000000U | blend_channel(pixel, video, alpha, 16) | blend_channel(pixel, video, alpha, 8) |
    blend_channel(pixel, video, alpha, 0);
}

static const uint32_t *composed_frame(void) {
  static uint32_t composed[MAX_PIXELS];
  pip_video_shown = ui_pip_video_area(&pip_video);
  for (int i = 0; i < WIDTH * HEIGHT; i++) composed[i] = over_video(box_layer[i], i % WIDTH, i / WIDTH);
  return composed;
}

static int write_bmp(const char *path) {
  FILE *file = fopen(getenv("FREETVBOX_HOST_DISCARD_CAPTURES") ? "/dev/null" : path, "wb");
  if (!file) return 1;
  uint8_t header[54] = {'B', 'M'};
  const uint32_t pixel_bytes = (uint32_t)(WIDTH * HEIGHT * 4);
  put_le(header + 2, 54 + pixel_bytes, 4);
  put_le(header + 10, 54, 4);
  put_le(header + 14, 40, 4);
  put_le(header + 18, WIDTH, 4);
  put_le(header + 22, (uint32_t)-HEIGHT, 4);
  put_le(header + 26, 1, 2);
  put_le(header + 28, 32, 2);
  put_le(header + 34, pixel_bytes, 4);
  fwrite(header, 1, sizeof header, file);
  fwrite(composed_frame(), 1, pixel_bytes, file);
  return fclose(file);
}

#include "ring-checks.h"

static void settle(lv_display_t *display) {
  for (int i = 0; i < 40; i++) {
    fake_ms += 50;
    lv_timer_handler();
  }
  lv_refr_now(display);
}

static void capture_after(lv_display_t *display, const char *directory, const char *name,
  int advance_ms) {
  for (int elapsed = 0; elapsed < advance_ms; elapsed += 10) {
    fake_ms += 10;
    lv_timer_handler();
  }
  lv_refr_now(display);
  char path[512];
  snprintf(path, sizeof path, "%s/%s.bmp", directory, name);
  write_bmp(path);
  printf("%s\n", path);
}

static void capture(lv_display_t *display, const char *directory, const char *name);
static void class_capture(const char *name);

static void expect_inside_old_tv_picture(const char *name) {
  const int width_4_3 = HEIGHT * 4 / 3;
  const int left = (WIDTH - width_4_3) / 2 + width_4_3 / 20;
  const int top = HEIGHT / 20;
  const uint32_t background = pixels[0];
  int outside = 0;
  for (int y = 0; y < HEIGHT; y++) {
    for (int x = 0; x < WIDTH; x++) {
      const int inside = x >= left && x < WIDTH - left && y >= top && y < HEIGHT - top;
      outside += !inside && pixels[(size_t)y * WIDTH + (size_t)x] != background;
    }
  }
  if (!outside) return;
  fprintf(stderr, "FAIL: %s has %d pixels outside the safe part of a 4:3 picture\n", name, outside);
  failures++;
}

static int capture_disk_screen(lv_display_t *display, const char *directory) {
  lv_obj_t *screen = lv_obj_create(NULL);
  ui_disk_screen_create(screen, lv_display_get_vertical_resolution(display));
  lv_screen_load(screen);
  capture(display, directory, "disk-screen");
  expect_inside_old_tv_picture("disk-screen");
  return failures != 0;
}

static void capture(lv_display_t *display, const char *directory, const char *name) {
  settle(display);
  expect_marks_whole(name, RING_SIDES_ALL);
  class_capture(name);
  char path[512];
  snprintf(path, sizeof path, "%s/%s.bmp", directory, name);
  write_bmp(path);
  printf("%s\n", path);
}

static void show_uninstall(enum ui_uninstall_stage stage, const char *message) {
  struct ui_uninstall facts = {0};
  facts.stage = stage;
  facts.fetch_recordings = 32;
  facts.freetvbox_recordings = 5;
  facts.kept_recordings = 2;
  facts.freetvbox_bytes = 473725032;
  snprintf(facts.message, sizeof facts.message, "%s", message);
  ui_set_uninstall(&facts);
}

static void expect_uninstall(int showing, const char *what) {
  if (ui_uninstall_showing() == showing) return;
  fprintf(stderr, "Uninstall pages: %s\n", what);
  failures++;
}

static void expect_text_box(lv_obj_t *root, const char *text);

static void capture_uninstall(lv_display_t *display, const char *directory) {
  show_uninstall(UI_UNINSTALL_NEEDS_COMPUTER, "");
  capture(display, directory, "u01-uninstall-needs-computer");
  expect_text_box(lv_layer_top(), "furey.github.io/freetvbox/uninstall");
  ui_handle_key(UI_KEY_OK);
  expect_uninstall(0, "OK must close the computer page");
  show_uninstall(UI_UNINSTALL_BLOCKED, "A recording is in progress. Try again when it finishes.");
  capture(display, directory, "u02-uninstall-blocked");
  ui_handle_key(UI_KEY_BACK);
  show_uninstall(UI_UNINSTALL_READY, "");
  capture(display, directory, "u03-uninstall-question");
  ui_handle_key(UI_KEY_BACK);
  expect_uninstall(0, "Back on the question must cancel");
  show_uninstall(UI_UNINSTALL_READY, "");
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "u04-uninstall-kept");
  ui_handle_key(UI_KEY_OK);
  expect_uninstall(0, "OK on the focused Cancel must close the kept page");
  show_uninstall(UI_UNINSTALL_READY, "");
  ui_handle_key(UI_KEY_OK);
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_OK);
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "u05-uninstall-reinstall");
  ui_handle_key(UI_KEY_BACK);
  show_uninstall(UI_UNINSTALL_READY, "");
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "u06-uninstall-deleted");
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "u07-uninstall-stays");
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "u08-uninstall-delete-confirm");
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "u09-uninstall-code");
  ui_handle_key(UI_KEY_DIGIT_0);
  ui_handle_key(UI_KEY_DIGIT_0);
  ui_handle_key(UI_KEY_DIGIT_0);
  ui_handle_key(UI_KEY_DIGIT_0);
  ui_handle_key(UI_KEY_DIGIT_9);
  ui_handle_key(UI_KEY_DIGIT_9);
  capture(display, directory, "u10-uninstall-code-again");
  ui_handle_key(UI_KEY_BACK);
  expect_uninstall(0, "Back on the code page must cancel");
  show_uninstall(UI_UNINSTALL_REFUSED, "The box clock isn't set yet. Try again in a few minutes.");
  capture(display, directory, "u11-uninstall-refused");
  ui_handle_key(UI_KEY_BACK);
  show_uninstall(UI_UNINSTALL_RESTARTING, "");
  capture(display, directory, "u12-uninstall-restarting");
  ui_handle_key(UI_KEY_BACK);
  expect_uninstall(1, "keys must not close the restarting page");
  show_uninstall(UI_UNINSTALL_CLOSED, "");
  expect_uninstall(0, "a closed stage must hide the pages");
  lv_obj_t *screen = lv_obj_create(NULL);
  lv_obj_t *before = lv_screen_active();
  ui_disk_screen_create(screen, lv_display_get_vertical_resolution(display));
  ui_disk_screen_set_text("Uninstalling Freetvbox", "Stage 2 of 9: putting Fetch recordings back. "
    "Don't unplug the box. The Fetch software starts when this is done.");
  lv_screen_load(screen);
  capture(display, directory, "u13-uninstall-boot-screen");
  capture_disk_screen(display, directory);
  lv_screen_load(before);
}

static void capture_help(lv_display_t *display, const char *directory, const char *name) {
  ui_handle_key(UI_KEY_BLUE);
  capture_after(display, directory, name, 0);
  ui_handle_key(UI_KEY_OK);
}

static void capture_pair(lv_display_t *display, const char *directory, const char *name) {
  ui_pair_request("482915");
  ui_pair_apply();
  capture(display, directory, name);
}

static void expect_pair_closed(const char *what) {
  if (ui_pair_showing() || !ui_watching() || ui_live_behind_menu()) {
    fprintf(stderr, "Pairing page: %s\n", what);
    failures++;
  }
}

static struct ui_status sample_status(void);
static void show_network(enum ui_network_kind kind, const char *address);
static void capture_status_detail(lv_display_t *display, const char *directory, int moves_down,
  const char *name);

static void fill_sample_temperatures(struct ui_temperature_history *history) {
  const int day[UI_TEMPERATURE_HOURS] = {
    53, 54, 54, 53, 52, 51, 50, 49, 49, 48, 48, 48, 49, 50, 50, 51, 51, 51, 52, 52, 52, 52, 53, 52,
  };
  memset(history, 0, sizeof *history);
  for (int i = 0; i < UI_TEMPERATURE_HOURS; i++) history->disk_hourly[i] = day[i];
  history->hours_with_data = UI_TEMPERATURE_HOURS;
  history->disk_today = (struct ui_temperature_range){48, 53};
}

static void fill_sample_sensors(struct ui_sensors *sensors) {
  const int strengths[UI_TUNERS] = {94, 94, 96, 94};
  sensors->signal_read = 1;
  for (int i = 0; i < UI_TUNERS; i++) {
    sensors->signal_percent[i] = strengths[i];
    sensors->quality_percent[i] = 100;
  }
  sensors->recording_gb_per_hour = 1.97;
  sensors->recording_count = 33;
  sensors->disk_checked = 1;
  sensors->disk_passed = 1;
  sensors->disk_hours = 74431;
  sensors->disk_starts = 1406;
  sensors->disk_celsius = 52;
  snprintf(sensors->disk_model, sizeof sensors->disk_model, "Western Digital AV-GP · 1.00TB");
  sensors->guide_programmes = 10607;
  sensors->guide_days = 7.8;
  sensors->tv_connected = 1;
  sensors->tv_lines = 720;
  sensors->tv_hertz = 50;
  snprintf(sensors->tv_name, sizeof sensors->tv_name, "Panasonic");
  snprintf(sensors->tv_model, sizeof sensors->tv_model, "Panasonic");
  sensors->uptime_seconds = 550;
  sensors->cec_reply = UI_CEC_TV_ON;
  fill_sample_temperatures(&sensors->temperatures);
}

static void fill_sample_signal(struct ui_signal *signal) {
  const struct ui_signal_group groups[] = {
    {177500000, "7, 7two, 7mate, 7flix, 7Bravo", "7", 5, 1, 4, 1, 94, 0, 0},
    {191500000, "9, 9Gem, 9Go!, 9Life, 9Rush", "9", 5, 1, 4, 1, 92, 0, 0},
    {219500000, "10, 10 Bold, 10 Peach, Nickelodeon", "10", 4, 0, 0, 0, 0, 0, 0},
    {226500000, "ABC TV, ABC Kids, ABC Entertains, ABC News", "ABC TV", 4, 1, 4, 1, 96, 0, 0},
  };
  signal->tuner_free = 1;
  signal->count = 4;
  memcpy(signal->groups, groups, sizeof groups);
}

static void fill_weak_signal(struct ui_signal *signal) {
  const struct ui_signal_group sbs = {536500000, "SBS, SBS Viceland, SBS Food, NITV", "SBS", 4, 1,
    22 * 60, 1, 38, 212, 9};
  const struct ui_signal_group c44 = {557500000, "C44", "C44", 1, 1, 22 * 60, 1, 22, 0, 0};
  signal->groups[signal->count++] = sbs;
  signal->groups[signal->count++] = c44;
}

static void expect(int passed, const char *check);

static int status_checks;

static int count_status_check(void) {
  status_checks++;
  return 1;
}

static int speed_tests;

static int count_speed_test(void) {
  speed_tests++;
  return 1;
}

static void capture_internet_speed(lv_display_t *display, const char *directory) {
  struct ui_status status = sample_status();
  const struct ui_speed tests[] = {
    {UI_SPEED_TESTING, 6, 0, 0}, {UI_SPEED_DONE, 0, 48, SAMPLE_NOW - 60},
    {UI_SPEED_NO_INTERNET, 0, 0, 0},
  };
  const char *names[] = {"11ja-network-speed-testing", "11jb-network-speed-result",
    "11jc-network-no-internet"};
  ui_handle_key(UI_KEY_OK);
  for (int i = 0; i < 3; i++) {
    status.speed = tests[i];
    ui_update(&status);
    capture(display, directory, names[i]);
  }
  const int asked = speed_tests;
  ui_handle_key(UI_KEY_GREEN);
  ui_handle_key(UI_KEY_GREEN);
  expect(speed_tests == asked + 1, "Network: Green starts one speed test");
  ui_handle_key(UI_KEY_BACK);
}

static void capture_signal(lv_display_t *display, const char *directory) {
  for (int i = ui_status_row(); i > 0; i--) ui_handle_key(UI_KEY_UP);
  struct ui_status weak = sample_status();
  weak.sensors.uptime_seconds = 550;
  fill_weak_signal(&weak.signal);
  weak.signal.count--;
  ui_update(&weak);
  capture(display, directory, "11r-status-weak-signal");
  weak.checking = 1;
  weak.signal.checking = 1;
  ui_update(&weak);
  capture(display, directory, "11ra-status-checking");
  weak.checking = 0;
  weak.signal.checking = 0;
  weak.signal.count++;
  ui_update(&weak);
  capture_status_detail(display, directory, 0, "11rb-signal-weak");
  weak.signal.tuner_free = 0;
  ui_update(&weak);
  capture_status_detail(display, directory, 0, "11rc-signal-all-recording");
  weak.signal.tuner_free = 1;
  struct ui_signal *signal = &weak.signal;
  while (signal->count < 9) {
    signal->groups[signal->count] = signal->groups[signal->count - 6];
    signal->groups[signal->count].frequency_hz += 100000000;
    signal->count++;
  }
  signal->groups[8].locked = 0;
  ui_update(&weak);
  ui_handle_key(UI_KEY_OK);
  for (int i = 0; i < 9; i++) ui_handle_key(UI_KEY_DOWN);
  capture(display, directory, "11rd-signal-nine-groups-end");
  ui_handle_key(UI_KEY_BACK);
  const int asked = status_checks;
  ui_handle_key(UI_KEY_GREEN);
  ui_handle_key(UI_KEY_GREEN);
  expect(status_checks == asked + 1, "Status: Green checks again once");
}

static void fill_sample_box_temperatures(struct ui_sensors *sensors) {
  const int day[UI_TEMPERATURE_HOURS] = {
    76, 77, 77, 76, 75, 74, 73, 72, 72, 71, 71, 71, 72, 73, 73, 74, 74, 75, 75, 76, 76, 75, 76, 75,
  };
  for (int i = 0; i < UI_TEMPERATURE_HOURS; i++) sensors->temperatures.box_hourly[i] = day[i] + 4;
  sensors->temperatures.box_today = (struct ui_temperature_range){75, 81};
  sensors->box_celsius = 79;
}

static void capture_disk_verdicts(lv_display_t *display, const char *directory) {
  struct ui_status disk = sample_status();
  disk.network.kind = UI_NETWORK_ETHERNET;
  snprintf(disk.address, sizeof disk.address, "192.168.1.50");
  disk.sensors.disk_worn_sectors = 8;
  ui_update(&disk);
  ui_handle_key(UI_KEY_UP);
  capture_status_detail(display, directory, 0, "11da-status-disk-watch");
  disk.sensors.disk_passed = 0;
  ui_update(&disk);
  capture_status_detail(display, directory, 0, "11db-status-disk-failing");
  ui_handle_key(UI_KEY_DOWN);
}

static void fill_warning_sensors(struct ui_status *status) {
  fill_weak_signal(&status->signal);
  status->signal.count--;
  status->disk_free_gb = 30;
  status->sensors.disk_worn_sectors = 8;
  status->sensors.disk_celsius = 61;
  status->sensors.guide_days = 0.5;
}

static void open_status_row(int moves_down) {
  for (int i = 0; i < moves_down; i++) ui_handle_key(UI_KEY_DOWN);
  ui_handle_key(UI_KEY_OK);
}

static void capture_status_detail(lv_display_t *display, const char *directory, int moves_down,
  const char *name) {
  open_status_row(moves_down);
  capture(display, directory, name);
  ui_handle_key(UI_KEY_BACK);
}

static int guide_update_presses;
static int restart_presses;

static void count_guide_update(void) {
  guide_update_presses++;
}

static void count_restart(void) {
  restart_presses++;
}

static void capture_guide_updating(lv_display_t *display, const char *directory) {
  struct ui_status updating = sample_status();
  updating.network.kind = UI_NETWORK_ETHERNET;
  snprintf(updating.address, sizeof updating.address, "192.168.1.50");
  updating.guide.updating = 1;
  ui_update(&updating);
  capture_status_detail(display, directory, 0, "11ma-status-guide-updating");
  struct ui_status done = sample_status();
  done.network.kind = UI_NETWORK_ETHERNET;
  snprintf(done.address, sizeof done.address, "192.168.1.50");
  done.guide.updated_at = SAMPLE_NOW;
  ui_update(&done);
  capture_status_detail(display, directory, 0, "11mc-status-guide-updated");
}

enum status_row { STATUS_ROW_TV = 6, STATUS_ROW_BOX = 7 };

static void go_to_status_list(void);
static void expect_page_title(const char *title);
static void check_voice_built_in_over_unlocked_page(void);
static void pass_game_intro(void);
static void show_golf_mock_hole(struct golf_game *game, int hole, const struct golf_hole *course);
static void wait_for_art(void);
static unsigned char *read_whole_file(const char *path, size_t *size);
static void expect(int passed, const char *check);
static void check_search_web_address(lv_display_t *display, const char *directory);

static void focus_status_row(enum status_row row) {
  go_to_status_list();
  for (int i = ui_status_row(); i > 0; i--) ui_handle_key(UI_KEY_UP);
  for (int i = 0; i < (int)row; i++) ui_handle_key(UI_KEY_DOWN);
}

static void capture_settings_restart(lv_display_t *display, const char *directory);
static void capture_settings_reset(lv_display_t *display, const char *directory);
static void capture_settings_guide_update(lv_display_t *display, const char *directory);

static void capture_status_health(lv_display_t *display, const char *directory) {
  const struct ui_settings_actions handlers = {count_guide_update, count_restart,
    count_status_check, count_speed_test};
  ui_set_settings_actions(&handlers);
  show_network(UI_NETWORK_ETHERNET, "192.168.1.50");
  ui_handle_key(UI_KEY_RIGHT);
  capture(display, directory, "11a-status-health");
  capture_help(display, directory, "11h-help-status");
  capture_status_detail(display, directory, 0, "11b-status-signal");
  capture_signal(display, directory);
  struct ui_status watched_elsewhere = sample_status();
  snprintf(watched_elsewhere.outside_stream, sizeof watched_elsewhere.outside_stream,
    "9HD Sydney");
  snprintf(watched_elsewhere.tuners[1].state, sizeof watched_elsewhere.tuners[1].state,
    "streaming");
  watched_elsewhere.tuners[1].frequency_hz = 191625000;
  ui_update(&watched_elsewhere);
  capture_status_detail(display, directory, 0, "11ba-status-signal-another-screen");
  snprintf(watched_elsewhere.outside_app_stream, sizeof watched_elsewhere.outside_app_stream,
    "ABC TV, SBS ONE, 7HD Sydney");
  ui_update(&watched_elsewhere);
  capture_status_detail(display, directory, 0, "11bb-status-signal-plex-or-jellyfin");
  show_network(UI_NETWORK_ETHERNET, "192.168.1.50");
  capture_status_detail(display, directory, 1, "11c-status-space");
  capture_status_detail(display, directory, 1, "11d-status-disk");
  capture_status_detail(display, directory, 1, "11l-status-temperature");
  struct ui_status few = sample_status();
  few.network.kind = UI_NETWORK_ETHERNET;
  snprintf(few.address, sizeof few.address, "192.168.1.50");
  memset(&few.sensors.temperatures, 0, sizeof few.sensors.temperatures);
  few.sensors.temperatures.disk_hourly[UI_TEMPERATURE_HOURS - 1] = 52;
  few.sensors.temperatures.hours_with_data = 1;
  few.sensors.temperatures.disk_today = (struct ui_temperature_range){52, 52};
  ui_update(&few);
  capture_status_detail(display, directory, 0, "11o-status-temperature-few");
  struct ui_status warmer = sample_status();
  warmer.network.kind = UI_NETWORK_ETHERNET;
  snprintf(warmer.address, sizeof warmer.address, "192.168.1.50");
  warmer.sensors.temperatures.disk_week_change = 3;
  ui_update(&warmer);
  capture_status_detail(display, directory, 0, "11p-status-temperature-warmer");
  struct ui_status with_box = warmer;
  fill_sample_box_temperatures(&with_box.sensors);
  ui_update(&with_box);
  capture_status_detail(display, directory, 0, "11q-status-temperature-box");
  struct ui_status hot_box = with_box;
  for (int i = UI_TEMPERATURE_HOURS - 4; i < UI_TEMPERATURE_HOURS; i++) {
    hot_box.sensors.temperatures.box_hourly[i] = 84 + 2 * (i - (UI_TEMPERATURE_HOURS - 4));
  }
  hot_box.sensors.temperatures.box_today.high = 90;
  hot_box.sensors.box_celsius = 90;
  ui_update(&hot_box);
  capture_status_detail(display, directory, 0, "11qa-status-temperature-box-90");
  for (int i = ui_status_row(); i > 0; i--) ui_handle_key(UI_KEY_UP);
  capture(display, directory, "11qb-status-box-90-row");
  for (int i = 0; i < 3; i++) ui_handle_key(UI_KEY_DOWN);
  struct ui_status hot_disk = with_box;
  for (int i = UI_TEMPERATURE_HOURS - 4; i < UI_TEMPERATURE_HOURS; i++) {
    hot_disk.sensors.temperatures.disk_hourly[i] = 59 + 2 * (i - (UI_TEMPERATURE_HOURS - 4));
  }
  hot_disk.sensors.temperatures.disk_today.high = 65;
  hot_disk.sensors.disk_celsius = 65;
  ui_update(&hot_disk);
  capture_status_detail(display, directory, 0, "11qc-status-temperature-disk-65");
  capture_disk_verdicts(display, directory);
  show_network(UI_NETWORK_ETHERNET, "192.168.1.50");
  capture_status_detail(display, directory, 1, "11m-status-guide");
  capture_guide_updating(display, directory);
  show_network(UI_NETWORK_WIFI, "192.168.1.51");
  capture_status_detail(display, directory, 1, "11j-status-network");
  capture_internet_speed(display, directory);
  show_network(UI_NETWORK_ETHERNET, "192.168.1.50");
  capture_status_detail(display, directory, 1, "11n-status-tv");
  capture_status_detail(display, directory, 1, "11e-status-box");
  capture_settings_restart(display, directory);
  capture_settings_reset(display, directory);
  capture_settings_guide_update(display, directory);
  struct ui_status warning = sample_status();
  warning.network.kind = UI_NETWORK_ETHERNET;
  snprintf(warning.address, sizeof warning.address, "192.168.1.50");
  fill_warning_sensors(&warning);
  ui_update(&warning);
  for (int i = ui_status_row(); i > 0; i--) ui_handle_key(UI_KEY_UP);
  capture(display, directory, "11f-status-warnings");
  capture_status_detail(display, directory, 1, "11g-status-space-warning");
  ui_handle_key(UI_KEY_BACK);
  ui_open_place(UI_PLACE_SETTINGS);
  capture(display, directory, "11fb-settings-top-status-warning");
  ui_handle_key(UI_KEY_DOWN);
  capture(display, directory, "11fc-settings-top-status-warning-rest");
  ui_handle_key(UI_KEY_UP);
  show_network(UI_NETWORK_NONE, "No network connection yet");
}

static struct ui_status sample_status(void) {
  struct ui_status status = {0};
  const char *states[UI_TUNERS] = {"streaming", "idle", "streaming", "tuning"};
  const uint32_t frequencies[UI_TUNERS] = {177500000, 0, 226500000, 191500000};
  const double rates[UI_TUNERS] = {22.6, 0, 18.4, 0};
  for (int i = 0; i < UI_TUNERS; i++) {
    snprintf(status.tuners[i].state, sizeof status.tuners[i].state, "%s", states[i]);
    status.tuners[i].frequency_hz = frequencies[i];
    status.tuners[i].megabits_per_second = rates[i];
  }
  snprintf(status.version, sizeof status.version, "0.29.1");
  snprintf(status.address, sizeof status.address, "192.168.1.50");
  snprintf(status.clock, sizeof status.clock, "7:32pm");
  snprintf(status.date, sizeof status.date, "Wednesday 9 December");
  status.disk_free_gb = 907;
  status.disk_total_gb = 1000;
  status.network.kind = UI_NETWORK_WIFI;
  snprintf(status.network.ssid, sizeof status.network.ssid, "Zaphod Beeblebrox");
  status.network.rssi_dbm = -61;
  status.network.bars = 3;
  snprintf(status.network.address, sizeof status.network.address, "192.168.1.51");
  snprintf(status.network.wifi_ssid, sizeof status.network.wifi_ssid, "Zaphod Beeblebrox");
  snprintf(status.address, sizeof status.address, "192.168.1.51");
  status.now = SAMPLE_NOW;
  status.guide.updated_at = SAMPLE_NOW - 4 * 60;
  status.guide.channels = 40;
  status.guide.channels_with_programmes = 37;
  fill_sample_sensors(&status.sensors);
  fill_sample_signal(&status.signal);
  return status;
}

static void show_network(enum ui_network_kind kind, const char *address) {
  struct ui_status status = sample_status();
  status.network.kind = kind;
  snprintf(status.network.address, sizeof status.network.address, "%s", address);
  snprintf(status.address, sizeof status.address, "%s", address);
  ui_update(&status);
}

static void add_recording(const char *title, const char *subtitle, const char *channel,
  int age_seconds, int duration_seconds, int position_seconds, int watched) {
  struct ui_recording *out = &sample_recordings[sample_recording_count++];
  memset(out, 0, sizeof *out);
  snprintf(out->title, sizeof out->title, "%s", title);
  snprintf(out->subtitle, sizeof out->subtitle, "%s", subtitle);
  snprintf(out->channel, sizeof out->channel, "%s", channel);
  snprintf(out->detail, sizeof out->detail, "%s", subtitle[0] ? subtitle : channel);
  snprintf(out->uuid, sizeof out->uuid, "sample%02d", sample_recording_count);
  snprintf(out->path, sizeof out->path, "/recordings/%s.ts", title);
  out->start_time = SAMPLE_NOW - age_seconds;
  out->stop_time = out->start_time + duration_seconds;
  out->duration_seconds = age_seconds < duration_seconds ? age_seconds : duration_seconds;
  out->size_bytes = (int64_t)duration_seconds * 650000;
  out->position_seconds = position_seconds;
  out->watched = watched;
  out->recording_now = age_seconds < duration_seconds;
  ui_episode_numbers(subtitle, &out->season, &out->episode);
}

static void load_sample_recordings(void) {
  sample_recording_count = 0;
  sample_deleted_count = 0;
  ui_set_deleted_recordings(sample_deleted, 0);
  add_recording("ABC News", "", "ABC TV", 20 * 60, 30 * 60, 0, 0);
  add_recording("Gogglebox Australia", "Episode 8 of Season 23", "10 HD", DAY + HOUR, 4575, 0, 0);
  add_recording("Gogglebox Australia", "Episode 7 of Season 23", "10 HD", 8 * DAY, 4560, 1421, 0);
  add_recording("Gogglebox Australia", "Episode 6 of Season 23", "10 HD", 15 * DAY, 4575, 0, 1);
  add_recording("Gogglebox Australia", "Episode 5 of Season 23", "10 HD", 22 * DAY, 4575, 0, 1);
  add_recording("Gogglebox Australia", "Episode 4 of Season 23", "10 HD", 29 * DAY, 4500, 0, 1);
  add_recording("Gogglebox Australia", "Episode 3 of Season 23", "10 HD", 36 * DAY, 4575, 0, 0);
  add_recording("Gogglebox Australia", "Episode 2 of Season 23", "10 HD", 43 * DAY, 4575, 0, 1);
  add_recording("Gogglebox Australia", "Episode 1 of Season 23", "10 HD", 50 * DAY, 4575, 0, 1);
  add_recording("Muriel's Wedding", "", "SBS HD", 2 * DAY, 6900, 2621, 0);
  add_recording("The Traitors", "Episode 4 of Season 3", "10 HD", 3 * DAY, 4200, 0, 0);
  add_recording("The Traitors", "Episode 3 of Season 3", "10 HD", 4 * DAY, 4200, 0, 0);
  add_recording("The Traitors", "Episode 2 of Season 3", "10 HD", 5 * DAY, 4200, 0, 1);
  add_recording("The Traitors", "Episode 1 of Season 3", "10 HD", 6 * DAY, 4200, 0, 1);
  add_recording("Australian Story", "", "ABC TV", 4 * DAY + HOUR, 1800, 0, 0);
  add_recording("The Dish", "", "7two", 6 * DAY + HOUR, 6240, 0, 0);
  add_recording("Paddington 2", "", "9Gem", 9 * DAY, 6900, 0, 1);
  add_recording("Hard Quiz", "Big Brains special", "ABC TV", 12 * DAY, 1800, 0, 0);
  add_recording("Hard Quiz", "Episode 11", "ABC TV", 13 * DAY, 1800, 0, 1);
  add_recording("Hard Quiz", "Episode 10", "ABC TV", 14 * DAY, 1800, 0, 1);
  ui_set_recordings(sample_recordings, sample_recording_count);
}

static void apply_recording_action(enum ui_recording_action action, int index) {
  struct ui_recording *recording = &sample_recordings[index];
  const int plays = action == UI_RECORDING_PLAY || action == UI_RECORDING_CONTINUE ||
    action == UI_RECORDING_START_OVER;
  if (plays) {
    started_recording = index;
    started_action = action;
  }
  if (action == UI_RECORDING_MARK_WATCHED || action == UI_RECORDING_MARK_UNWATCHED) {
    recording->watched = action == UI_RECORDING_MARK_WATCHED;
    recording->position_seconds = 0;
  }
  if (action == UI_RECORDING_FIND_NEXT_AIRING) {
    next_airing_searches++;
    return;
  }
  if (action == UI_RECORDING_RECORD_NEXT_AIRING) {
    next_airing_recorded = index;
    return;
  }
  if (action == UI_RECORDING_STOP) recording->recording_now = 0;
  if (action == UI_RECORDING_PIN || action == UI_RECORDING_UNPIN) {
    recording->pinned = action == UI_RECORDING_PIN;
  }
  if (action == UI_RECORDING_PIN_SERIES || action == UI_RECORDING_UNPIN_SERIES) {
    for (int i = 0; i < sample_recording_count; i++) {
      if (strcmp(sample_recordings[i].title, recording->title)) continue;
      sample_recordings[i].series_pinned = action == UI_RECORDING_PIN_SERIES;
    }
  }
  if (action == UI_RECORDING_DELETE) {
    sample_deleted[sample_deleted_count] = *recording;
    sample_deleted[sample_deleted_count++].deleted_at = SAMPLE_NOW;
  }
  if (action == UI_RECORDING_DELETE || action == UI_RECORDING_DELETE_NOW) recording->title[0] = 0;
  recordings_changed = !plays;
}

static void apply_deleted_action(enum ui_recording_action action, int index) {
  struct ui_recording *recording = &sample_deleted[index];
  if (action == UI_RECORDING_RESTORE) {
    sample_recordings[sample_recording_count] = *recording;
    sample_recordings[sample_recording_count++].deleted_at = 0;
  }
  recording->title[0] = 0;
  recordings_changed = 1;
}

static void publish_deleted(void) {
  int kept = 0;
  for (int i = 0; i < sample_deleted_count; i++) {
    if (sample_deleted[i].title[0]) sample_deleted[kept++] = sample_deleted[i];
  }
  sample_deleted_count = kept;
  ui_set_deleted_recordings(sample_deleted, sample_deleted_count);
}

static void publish_recordings(void) {
  if (!recordings_changed) return;
  recordings_changed = 0;
  publish_deleted();
  int kept = 0;
  for (int i = 0; i < sample_recording_count; i++) {
    if (sample_recordings[i].title[0]) sample_recordings[kept++] = sample_recordings[i];
  }
  sample_recording_count = kept;
  ui_set_recordings(sample_recordings, sample_recording_count);
}

static void add_series(const char *uuid, const char *title, const char *channel) {
  struct ui_series_rule *out = &sample_series[sample_series_count++];
  memset(out, 0, sizeof *out);
  snprintf(out->uuid, sizeof out->uuid, "%s", uuid);
  snprintf(out->title, sizeof out->title, "%s", title);
  snprintf(out->channel, sizeof out->channel, "%s", channel);
  out->start_early = 2;
  out->finish_late = 10;
  out->keep = UI_KEEP_DEFAULT;
}

static void add_scheduled(const char *series, const char *title, const char *subtitle,
  const char *channel, int64_t start_from_now, int duration_seconds) {
  struct ui_scheduled *out = &sample_scheduled[sample_scheduled_count];
  memset(out, 0, sizeof *out);
  snprintf(out->uuid, sizeof out->uuid, "5c4ed0%02d", sample_scheduled_count);
  snprintf(out->series, sizeof out->series, "%s", series);
  snprintf(out->title, sizeof out->title, "%s", title);
  snprintf(out->subtitle, sizeof out->subtitle, "%s", subtitle);
  snprintf(out->channel, sizeof out->channel, "%s", channel);
  out->start = SAMPLE_NOW + start_from_now;
  out->stop = out->start + duration_seconds;
  out->recording_now = start_from_now <= 0;
  out->start_early = out->recording_now ? 0 : 2;
  out->finish_late = 10;
  sample_scheduled_count++;
}

static void count_sample_episodes(void) {
  for (int i = 0; i < sample_series_count; i++) {
    struct ui_series_rule *rule = &sample_series[i];
    rule->upcoming = 0;
    for (int at = 0; at < sample_scheduled_count; at++) {
      if (strcmp(sample_scheduled[at].series, rule->uuid)) continue;
      if (!rule->upcoming++) rule->next_start = sample_scheduled[at].start;
    }
  }
}

static void publish_schedule(void) {
  count_sample_episodes();
  ui_set_schedule(sample_scheduled, sample_scheduled_count, sample_series, sample_series_count);
}

static void load_sample_schedule(void) {
  sample_scheduled_count = 0;
  sample_series_count = 0;
  add_series("a0", "Hard Quiz", "ABC TV");
  add_series("b0", "Gogglebox Australia", "10 HD");
  add_series("c0", "Back Roads", "");
  add_scheduled("", "ABC News", "", "ABC TV", -20 * 60, 30 * 60);
  add_scheduled("", "The Great Australian Bake Off: Christmas at the Bakery Special", "", "9Gem",
    -2 * 60, HOUR);
  add_scheduled("", "Muster Dogs", "", "ABC TV", 58 * 60, HOUR);
  add_scheduled("a0", "Hard Quiz", "Episode 12", "ABC TV", DAY + 28 * 60, 30 * 60);
  add_scheduled("b0", "Gogglebox Australia", "Episode 9 of Season 23", "10 HD", DAY - 2 * 60,
    4500);
  add_scheduled("", "The Dish", "", "7two", 3 * DAY + 58 * 60, 7200);
  sample_scheduled[sample_scheduled_count - 1].start_early = 0;
  sample_scheduled[sample_scheduled_count - 1].finish_late = 0;
  add_scheduled("a0", "Hard Quiz", "", "ABC TV", 8 * DAY + 28 * 60, 30 * 60);
  add_scheduled("b0", "Gogglebox Australia", "Episode 10 of Season 23", "10 HD", 8 * DAY - 2 * 60,
    4500);
  add_scheduled("a0", "Hard Quiz", "Episode 14", "ABC TV", 15 * DAY + 28 * 60, 30 * 60);
  publish_schedule();
}

static void apply_pause_action(enum ui_schedule_action action, const char *uuid);

static void apply_schedule_action(enum ui_schedule_action action, const char *uuid) {
  fprintf(stderr, "schedule action %d uuid %s\n", (int)action, uuid);
  if (action == UI_SCHEDULE_PAUSE_SERIES || action == UI_SCHEDULE_RESUME_SERIES) {
    apply_pause_action(action, uuid);
    return;
  }
  int kept = 0;
  for (int i = 0; i < sample_scheduled_count; i++) {
    const struct ui_scheduled *entry = &sample_scheduled[i];
    const int series_gone = action == UI_SCHEDULE_CANCEL_SERIES && !entry->recording_now &&
      !strcmp(entry->series, uuid);
    if (series_gone || !strcmp(entry->uuid, uuid)) continue;
    sample_scheduled[kept++] = *entry;
  }
  sample_scheduled_count = kept;
  kept = 0;
  for (int i = 0; i < sample_series_count; i++) {
    if (strcmp(sample_series[i].uuid, uuid)) sample_series[kept++] = sample_series[i];
  }
  sample_series_count = kept;
  schedule_changed = 1;
}

enum rail_section {
  RAIL_LIVE,
  RAIL_GUIDE,
  RAIL_RECORDINGS,
  RAIL_SETTINGS,
};
#define RAIL_STEPS_TO_RADIO (RAIL_RECORDINGS + 1)

static void press(enum ui_key key, int times);
static int up_next_index(const char *title, const char *subtitle);
static int text_shown(lv_obj_t *object, const char *text);
static int capture_radio(lv_display_t *display, const char *directory);
static int capture_radio_entry(lv_display_t *display, const char *directory);
static int capture_own_streams(lv_display_t *display, const char *directory);
static int check_picture_shows(lv_display_t *display);
static int capture_favourites_radio(lv_display_t *display, const char *directory);
static void capture_radio_tabs(lv_display_t *display, const char *directory);
static void capture_favourite_switches(lv_display_t *display, const char *directory);
static void check_rail_hint_gap(lv_display_t *display, const char *directory);
static void check_fullest_menu(lv_display_t *display, const char *directory);
static void check_kids(lv_display_t *display, const char *directory);
static void check_agents(lv_display_t *display, const char *directory);
static void check_player_stopped(lv_display_t *display, const char *directory);
static void check_key_guard(void);
static void check_pages_over_games(lv_display_t *display, const char *directory);
static void check_updating_over_game(void);
static void check_still_there(lv_display_t *display, const char *directory);
static void check_still_there_in_kids(void);
static void check_update_over_question(void);
static void check_tv_over_games(void);
static void check_phone_under_pip(void);
static void check_interrupted(void);
static void check_library_size(lv_display_t *display, const char *directory);
static void raise_sample_notice(enum ui_notice_kind kind, const char *title, const char *detail,
  const char *accept, const char *dismiss);
static void pass_key_guard(void);
static int check_sheet_wrap(lv_display_t *display, const char *directory);
static void check_right_and_info(lv_display_t *display);
static void settings_to_first_row(void);
static void games_to_first_row(void);
static void stage_racer_jump(int slot, unsigned ramps, int gap, float ahead);
static lv_obj_t *rail_item_named(lv_obj_t *object, const char *name);
static void run_for(int advance_ms);
static void finish_pin_check(void);
static void capture_now(lv_display_t *display, const char *directory, const char *name);
static FILE *open_film(const char *directory, const char *name);
static void record_pin_wait(lv_display_t *display, const char *directory);
static void quit_built_in(void);
static void capture_settled_game_over(lv_display_t *display, const char *directory,
  const char *name);
static void run_until_game_over_shows(void);
static void capture_tennis_smash_counter(lv_display_t *display, const char *directory);
static void open_tennis_for_rally(void);
static int steer_tennis_rally(int last_rally);
static void dodge_tennis_ball(void);
static void check_search_everywhere_typed(lv_display_t *display, const char *directory);
static void check_your_games_search(lv_display_t *display, const char *directory);
static void check_search_everywhere_typed(lv_display_t *display, const char *directory);
static void check_your_games_search(lv_display_t *display, const char *directory);
static void check_search_everywhere_typed(lv_display_t *display, const char *directory);
static void check_your_games_search(lv_display_t *display, const char *directory);
static void check_your_games_sort(lv_display_t *display, const char *directory);
static void show_many_voice_results(void);
static int check_voice_sheet_left(const struct ui_voice_result *results);
static int check_search_sheet_left(const struct ui_voice_result *results);
static int check_page_aliases(lv_display_t *display, const char *screen);

static void go_to_rail(enum rail_section section) {
  ui_handle_key(UI_KEY_MENU);
  const int radio_row = section > RAIL_RECORDINGS && text_shown(lv_screen_active(), "Radio");
  lv_obj_t *kids = rail_item_named(lv_screen_active(), "Kids");
  const int kids_row = section == RAIL_SETTINGS && kids && !lv_obj_has_flag(kids, LV_OBJ_FLAG_HIDDEN);
  press(UI_KEY_DOWN, (int)section + radio_row + kids_row);
}

enum settings_group {
  SETTINGS_SYSTEM,
  SETTINGS_CHANNELS,
  SETTINGS_RECORDINGS,
  SETTINGS_PICTURE_AND_SOUND,
  SETTINGS_POWER_AND_REMOTE,
  SETTINGS_NETWORK,
  SETTINGS_GAMES,
  SETTINGS_KIDS,
};

enum system_row {
  ROW_ABOUT, ROW_UPDATES, ROW_STATUS, ROW_CLOCK, ROW_PARENTAL,
  ROW_DEVELOPER, ROW_RESTART_AND_RESET,
};
enum developer_row { ROW_SSH_ACCESS, ROW_MCP_SERVER, ROW_HTTP_API };
enum restart_row { ROW_RESTART, ROW_RESET };
enum radio_row { ROW_RADIO_MENU, ROW_FAVOURITE_STATIONS, ROW_SHOWN_STATIONS, ROW_RADIO_SCREEN };
enum picture_row { ROW_RESOLUTION, ROW_FOUR_THREE, ROW_PICTURE_RATE };
enum sound_row { ROW_SURROUND_SOUND };
enum disk_space_row { ROW_MAKE_ROOM, ROW_AUTO_DELETE, ROW_KEEP_DELETED };
enum parental_row { ROW_RATING_LIMIT, ROW_BLOCKED_CHANNELS, ROW_UNRATED, ROW_PIN_WHEN,
  ROW_UNLOCK_DURATION, ROW_PARENTAL_LOCK };
enum menu_title_page_row { ROW_TITLE_FREETVBOX, ROW_TITLE_GREETING, ROW_TITLE_CUSTOM,
  ROW_FADE_TO_GREY };
enum channels_row {
  ROW_FAVOURITES, ROW_SHOWN_CHANNELS, ROW_HD_AND_SD, ROW_HIDE_CHANNELS, ROW_RADIO,
  ROW_LOGOS_AND_PICTURES, ROW_ADD_CHANNELS, ROW_UPDATE_GUIDE,
};
enum picture_and_sound_row {
  ROW_SUBTITLES_AND_AUDIO, ROW_PICTURE, ROW_SOUND, ROW_SCREENSAVER, ROW_MENU_TITLE,
  ROW_MENU_SOUNDS, ROW_SCROLL_BARS,
};
enum scroll_bars_row { ROW_ALWAYS_SHOW_SCROLL_BARS, ROW_SHOW_WHILE_SCROLLING, ROW_SCROLL_BAR_ENDS };
enum recordings_row {
  ROW_EXTRA_TIME, ROW_KEEP_EPISODES, ROW_WATCH_CHANNELS, ROW_PLAYBACK,
  ROW_SHARE_RECORDINGS, ROW_DISK_SPACE,
};
enum playback_row { ROW_SKIP_LENGTH, ROW_AD_BREAKS, ROW_PLAY_NEXT, ROW_LIVE_PAUSE };
enum share_recordings_row { ROW_SHARE_WITH_DEVICES, ROW_APP_LOGIN, ROW_TUNER_SHARING };
enum power_and_remote_row {
  ROW_POWER, ROW_BLUETOOTH, ROW_VOICE_SEARCH, ROW_REMOTE_BUTTONS, ROW_TV_REMOTE,
  ROW_SET_UP_REMOTE,
};
enum power_row { ROW_TV_POWER, ROW_STANDBY_WITH_TV, ROW_STANDBY_AFTER_NO_USE, ROW_SLEEP_TIMER };
enum network_row {
  ROW_WIFI, ROW_IP_ADDRESS, ROW_WEB_APP, ROW_AWAY, ROW_COMPUTERS, ROW_NETWORK_SYMBOL
};
enum screensaver_row {
  ROW_SCREENSAVER_ON, ROW_SCREENSAVER_START, ROW_SCREENSAVER_GOALS, ROW_SCREENSAVER_PREVIEW
};
enum games_settings_row {
  ROW_GAMES_MENU, ROW_GAMES_PLAY, ROW_GAMES_FREE_PLAY, ROW_GAMES_YOURS, ROW_GAMES_ADD,
  ROW_GAMES_PAD,
  ROW_GAMES_PICTURE_SIZE,
  ROW_GAMES_BACKDROP,
};

#define SETTINGS_ROW_COUNT_LIMIT 10

static const char *const settings_group_titles[] = {
  "System", "Channels", "Recordings", "Picture and sound", "Power and remote", "Network", "Games",
  "Kids",
};

static void pair_voice_remote(void) {
  struct ui_bluetooth paired = {.running = 1, .available = 1, .paired = 1, .connected = 1,
    .battery = 80, .voice = 1};
  snprintf(paired.name, sizeof paired.name, "FTV");
  ui_set_bluetooth(&paired);
}

static int heading_shown(lv_obj_t *object, const char *title) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return 0;
  if (lv_obj_check_type(object, &lv_label_class) &&
    lv_obj_get_style_text_font(object, LV_PART_MAIN) == ui_fonts.title &&
    !strcmp(lv_label_get_text(object), title)) return 1;
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    if (heading_shown(lv_obj_get_child(object, i), title)) return 1;
  }
  return 0;
}

static void expect_page_title(const char *title) {
  settle(lv_display_get_default());
  if (heading_shown(lv_screen_active(), title)) return;
  fprintf(stderr, "Walk drifted: expected the page titled \"%s\"\n", title);
  exit(1);
}

static int is_hint(lv_obj_t *hint, const char *key, const char *text) {
  if (lv_obj_get_child_count(hint) != 2) return 0;
  lv_obj_t *chip = lv_obj_get_child(hint, 0);
  lv_obj_t *words = lv_obj_get_child(hint, 1);
  if (lv_obj_get_child_count(chip) != 1 || !lv_obj_check_type(words, &lv_label_class)) return 0;
  lv_obj_t *chip_label = lv_obj_get_child(chip, 0);
  if (!lv_obj_check_type(chip_label, &lv_label_class)) return 0;
  if (strcmp(lv_label_get_text(chip_label), key)) return 0;
  return !text || !strcmp(lv_label_get_text(words), text);
}

static int hint_shown(lv_obj_t *object, const char *key, const char *text) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return 0;
  if (is_hint(object, key, text)) return 1;
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    if (hint_shown(lv_obj_get_child(object, i), key, text)) return 1;
  }
  return 0;
}

static int hint_words_are_page(lv_obj_t *hint, uint32_t last) {
  lv_obj_t *words = lv_obj_get_child(hint, last);
  return lv_obj_check_type(words, &lv_label_class) && !strcmp(lv_label_get_text(words), "Page");
}

static int first_chip_text_is(lv_obj_t *hint, const char *text) {
  lv_obj_t *chip = lv_obj_get_child(hint, 0);
  if (lv_obj_get_child_count(chip) != 1) return 0;
  lv_obj_t *label = lv_obj_get_child(chip, 0);
  return lv_obj_check_type(label, &lv_label_class) && !strcmp(lv_label_get_text(label), text);
}

static int hint_found(lv_obj_t *object, int channel_keys) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return 0;
  const uint32_t count = lv_obj_get_child_count(object);
  if (channel_keys && count == 3 && hint_words_are_page(object, 2) &&
    first_chip_text_is(object, "Ch +")) return 1;
  if (!channel_keys && count == 2 && hint_words_are_page(object, 1) &&
    lv_obj_get_child_count(lv_obj_get_child(object, 0)) == 2) return 1;
  for (uint32_t i = 0; i < count; i++) {
    if (hint_found(lv_obj_get_child(object, i), channel_keys)) return 1;
  }
  return 0;
}

static int page_hint_shown(lv_obj_t *object) {
  return hint_found(object, 0);
}

static int channel_page_hint_shown(lv_obj_t *object) {
  return hint_found(object, 1);
}

static int expect_page_hint(int shown, const char *screen) {
  settle(lv_display_get_default());
  if (page_hint_shown(lv_screen_active()) == shown) return 0;
  fprintf(stderr, "paging: %s should %s the paging hint\n", screen, shown ? "show" : "hide");
  return 1;
}

static void expect_hint(const char *key, const char *text) {
  settle(lv_display_get_default());
  if (hint_shown(lv_screen_active(), key, text)) return;
  fprintf(stderr, "Wayfinding: expected the hint \"%s \xc2\xb7 %s\"\n", key, text);
  exit(1);
}

static void expect_no_hint(const char *key) {
  settle(lv_display_get_default());
  if (!hint_shown(lv_screen_active(), key, NULL)) return;
  fprintf(stderr, "Wayfinding: expected no \"%s\" hint\n", key);
  exit(1);
}

static int text_shown(lv_obj_t *object, const char *text) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return 0;
  if (lv_obj_check_type(object, &lv_label_class) && !strcmp(lv_label_get_text(object), text)) {
    return 1;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    if (text_shown(lv_obj_get_child(object, i), text)) return 1;
  }
  return 0;
}

static int text_starts_shown(lv_obj_t *object, const char *start) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return 0;
  if (lv_obj_check_type(object, &lv_label_class) &&
    !strncmp(lv_label_get_text(object), start, strlen(start))) {
    return 1;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    if (text_starts_shown(lv_obj_get_child(object, i), start)) return 1;
  }
  return 0;
}

static void focus_settings_group(enum settings_group group) {
  go_to_rail(RAIL_SETTINGS);
  press(UI_KEY_RIGHT, 1);
  settings_to_first_row();
  press(UI_KEY_DOWN, (int)group);
}

static void open_settings_group(enum settings_group group) {
  focus_settings_group(group);
  press(UI_KEY_OK, 1);
  expect_page_title(settings_group_titles[group]);
}

static void focus_settings_row(int row) {
  settings_to_first_row();
  press(UI_KEY_DOWN, row);
}

static void open_settings_row(int row, const char *title) {
  focus_settings_row(row);
  press(UI_KEY_OK, 1);
  expect_page_title(title);
}

static void open_playback_page(void) {
  open_settings_group(SETTINGS_RECORDINGS);
  open_settings_row(ROW_PLAYBACK, "Playback");
}

static void go_to_status_list(void) {
  open_settings_group(SETTINGS_SYSTEM);
  open_settings_row(ROW_STATUS, "Status");
}

static void check_blocked_restart(lv_display_t *display, const char *directory,
  const struct ui_status *status, const char *title, const char *name);

static void capture_settings_restart(lv_display_t *display, const char *directory) {
  const int before = restart_presses;
  open_settings_group(SETTINGS_SYSTEM);
  focus_settings_row(ROW_RESTART_AND_RESET);
  capture(display, directory, "11ea-settings-system-restart-focused");
  press(UI_KEY_OK, 1);
  expect_page_title("Restart and reset");
  capture(display, directory, "11ed-settings-restart-and-reset");
  press(UI_KEY_OK, 1);
  expect_page_title("Restart Freetvbox?");
  capture(display, directory, "11eb-settings-restart-confirm");
  press(UI_KEY_OK, 1);
  expect_page_title("Restart and reset");
  expect(restart_presses == before, "Cancel does not restart");
  open_settings_row(ROW_RESTART, "Restart Freetvbox?");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Restart and reset");
  expect(restart_presses == before + 1, "Restart runs the restart once");
  ui_show_restarting();
  capture(display, directory, "11ee-settings-restarting");
  expect(ui_updating_showing() && text_starts_shown(lv_screen_active(), "Restarting"),
    "a restart covers the whole screen");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(ui_updating_showing() && restart_presses == before + 1,
    "no button does anything during a restart");
  ui_restart_failed();
  expect(!ui_updating_showing(), "a restart that fails gives the menu back");
  expect_page_title("Restart and reset");
  struct ui_status recording = sample_status();
  recording.network.kind = UI_NETWORK_ETHERNET;
  snprintf(recording.address, sizeof recording.address, "192.168.1.50");
  recording.recordings_in_progress = 1;
  ui_update(&recording);
  open_settings_row(ROW_RESTART, "A recording is in progress");
  capture(display, directory, "11ec-settings-restart-recording");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Restart and reset");
  expect(restart_presses == before + 1, "a recording blocks the restart");
  recording.recordings_in_progress = 0;
  recording.recording_due = 1;
  check_blocked_restart(display, directory, &recording, "A recording starts soon",
    "11eca-settings-restart-due");
  recording.recording_due = 0;
  recording.channel_scan.stage = UI_CHANNEL_SCAN_SCANNING;
  check_blocked_restart(display, directory, &recording, "A channel scan is in progress",
    "11ecb-settings-restart-scan");
  recording.channel_scan.stage = UI_CHANNEL_SCAN_DONE;
  ui_update(&recording);
  show_network(UI_NETWORK_ETHERNET, "192.168.1.50");
}

static void check_blocked_restart(lv_display_t *display, const char *directory,
  const struct ui_status *status, const char *title, const char *name) {
  const int before = restart_presses;
  ui_update(status);
  press(UI_KEY_OK, 1);
  capture(display, directory, name);
  expect(heading_shown(lv_screen_active(), title), title);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Restart and reset");
  expect(restart_presses == before, "the restart is refused");
}

static void capture_settings_reset(lv_display_t *display, const char *directory) {
  open_settings_group(SETTINGS_SYSTEM);
  open_settings_row(ROW_RESTART_AND_RESET, "Restart and reset");
  focus_settings_row(ROW_RESET);
  capture(display, directory, "11ee-settings-reset-row");
  press(UI_KEY_OK, 1);
  capture(display, directory, "11ef-settings-reset-first");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "11eg-settings-reset-second");
  press(UI_KEY_BACK, 1);
  expect_page_title("Restart and reset");
}

static void capture_settings_guide_update(lv_display_t *display, const char *directory) {
  const int before = guide_update_presses;
  open_settings_group(SETTINGS_CHANNELS);
  focus_settings_row(ROW_UPDATE_GUIDE);
  capture(display, directory, "11sa-settings-channels-update-guide");
  press(UI_KEY_OK, 1);
  expect_page_title("Update guide");
  capture(display, directory, "11sb-settings-guide-page");
  press(UI_KEY_OK, 1);
  expect(guide_update_presses == before + 1, "Update now runs the guide update once");
  expect(text_shown(lv_screen_active(), "Updating guide"), "the guide page shows the working state");
  capture(display, directory, "11sc-settings-guide-updating");
  press(UI_KEY_OK, 1);
  expect(guide_update_presses == before + 1, "Update now is ignored while updating");
  show_network(UI_NETWORK_ETHERNET, "192.168.1.50");
  go_to_status_list();
}

static void open_power_page(void) {
  open_settings_group(SETTINGS_POWER_AND_REMOTE);
  open_settings_row(ROW_POWER, "Power");
}

static void open_games_settings_with_games_in_rail(void) {
  go_to_rail(RAIL_SETTINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  settings_to_first_row();
  press(UI_KEY_DOWN, SETTINGS_GAMES);
  press(UI_KEY_OK, 1);
  expect_page_title("Games");
}

static void note_game_fill(int enabled) {
  saved_game_fill = enabled;
}

static void note_game_backdrop(int enabled) {
  saved_game_backdrop = enabled;
}

static void check_games_settings_rows(lv_display_t *display, const char *directory) {
  focus_settings_row(ROW_GAMES_BACKDROP);
  const int global_rows_only = !text_shown(lv_screen_active(), "Difficulty") &&
    !text_shown(lv_screen_active(), "Game display mode") &&
    !text_shown(lv_screen_active(), "Play music in games") &&
    !text_shown(lv_screen_active(), "Voiceover") &&
    !text_shown(lv_screen_active(), "Game tips");
  expect(global_rows_only, "games settings: each game's own choices are not in Settings");
  capture(display, directory, "50ge-games-settings-rows");
}

static void capture_game_picture_settings(lv_display_t *display, const char *directory) {
  const struct ui_settings_handlers handlers = {
    .set_game_fill = note_game_fill, .set_game_backdrop = note_game_backdrop,
  };
  ui_set_settings_handlers(&handlers);
  ui_set_game_picture(&(struct ui_game_picture){0, 0, "Does not apply to PlayStation games.",
    "Does not apply to PlayStation games."});
  open_settings_group(SETTINGS_GAMES);
  focus_settings_row(ROW_GAMES_BACKDROP);
  capture(display, directory, "50ga-games-settings-picture-rows");
  open_settings_row(ROW_GAMES_PICTURE_SIZE, "Picture size");
  capture(display, directory, "50gb-picture-size-sharp");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(saved_game_fill == 1, "picture size: Fill the screen saves fill");
  expect_page_title("Games");
  open_settings_row(ROW_GAMES_BACKDROP, "Show background effects");
  capture(display, directory, "50gc-background-effects-off");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect(saved_game_backdrop == 1, "background effects: Show saves on");
  expect_page_title("Games");
  capture(display, directory, "50gd-games-settings-fill-and-effects");
  check_games_settings_rows(display, directory);
  ui_set_game_picture(&(struct ui_game_picture){0});
  ui_set_settings_handlers(&(struct ui_settings_handlers){0});
}

static void capture_games_menu_setting(lv_display_t *display, const char *directory) {
  open_settings_group(SETTINGS_GAMES);
  capture(display, directory, "50b-games-settings");
  open_settings_row(ROW_GAMES_PLAY, "Play a game");
  capture(display, directory, "50c-settings-play-a-game-menu-off");
  expect_hint("Back", "Games");
  press(UI_KEY_BACK, 1);
  open_settings_row(ROW_GAMES_YOURS, "Your games");
  capture(display, directory, "50d-settings-your-games-empty");
  press(UI_KEY_BACK, 1);
  open_settings_row(ROW_GAMES_ADD, "Add your own games");
  capture(display, directory, "50e-settings-add-your-own-games");
  press(UI_KEY_BACK, 1);
  open_settings_row(ROW_GAMES_MENU, "Show games in the menu");
  capture(display, directory, "50f-games-setting-off");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Games");
  capture(display, directory, "50g-games-setting-on");
}

static int capture_game_from_settings(lv_display_t *display, const char *directory) {
  open_games_settings_with_games_in_rail();
  open_settings_row(ROW_GAMES_PLAY, "Play a game");
  press(UI_KEY_OK, 1);
  pass_game_intro();
  capture_after(display, directory, "50h-settings-snake", 1200);
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
  expect_page_title("Play a game");
  capture(display, directory, "50i-settings-after-quit");
  if (ui_game_playing()) {
    fprintf(stderr, "Games: a game started from Settings is still running after Quit\n");
    return 1;
  }
  return 0;
}

static char deleted_game_path[UI_GAME_PATH_TEXT];
static char cleared_game_path[UI_GAME_PATH_TEXT];

static int check_game_delete(lv_display_t *display, const char *directory);
static int check_game_start_over(lv_display_t *display, const char *directory);
static int check_game_exit(lv_display_t *display, const char *directory);
static void check_remote_pages(lv_display_t *display, const char *directory);
static void expect(int passed, const char *check);
static int colour_hint_shown(const char *text);

static int capture_settings_with_files(lv_display_t *display, const char *directory) {
  open_games_settings_with_games_in_rail();
  focus_settings_row(ROW_GAMES_YOURS);
  capture(display, directory, "58a-settings-games-with-files");
  open_settings_row(ROW_GAMES_YOURS, "Your games");
  games_to_first_row();
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "58b-settings-your-games");
  const int failures = check_game_start_over(display, directory) +
    check_game_delete(display, directory);
  press(UI_KEY_BACK, 1);
  open_settings_row(ROW_GAMES_PLAY, "Play a game");
  capture(display, directory, "58c-settings-play-a-game-tabs");
  press(UI_KEY_BACK, 1);
  return failures;
}

static int check_game_exit(lv_display_t *display, const char *directory) {
  int failures = !ui_game_playing();
  press(UI_KEY_MENU, 1);
  failures += !colour_hint_shown("Resume");
  press(UI_KEY_BACK, 1);
  failures += colour_hint_shown("Resume") || !ui_game_playing();
  press(UI_KEY_BACK, 1);
  failures += !colour_hint_shown("Resume");
  press(UI_KEY_EXIT, 1);
  failures += ui_game_playing();
  settle(display);
  capture(display, directory, "56c-after-exit");
  press(UI_KEY_OK, 1);
  failures += !ui_game_playing();
  press(UI_KEY_EXIT, 1);
  failures += ui_game_playing() || colour_hint_shown("Resume");
  press(UI_KEY_OK, 1);
  failures += !ui_game_playing();
  if (failures) fprintf(stderr, "Games: Exit did not quit the game straight out\n");
  return failures;
}

static int check_game_start_over(lv_display_t *display, const char *directory) {
  int failures = !colour_hint_shown("Start over");
  capture(display, directory, "58f-your-games-start-over-key");
  press(UI_KEY_YELLOW, 1);
  expect_page_title("Start over Libbet and the Magic Floor?");
  capture(display, directory, "58g-start-over-confirm");
  press(UI_KEY_OK, 1);
  expect_page_title("Your games");
  failures += cleared_game_path[0] != 0;
  press(UI_KEY_YELLOW, 1);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "58h-start-over-confirm-focused");
  press(UI_KEY_OK, 1);
  expect_page_title("Your games");
  failures += strcmp(cleared_game_path, "/tmp/sda1/freetvbox/games/files/libbet.gb") != 0;
  cleared_game_path[0] = 0;
  press(UI_KEY_UP, 1);
  failures += colour_hint_shown("Start over");
  press(UI_KEY_YELLOW, 1);
  expect_page_title("Your games");
  failures += cleared_game_path[0] != 0;
  press(UI_KEY_DOWN, 1);
  if (failures) fprintf(stderr, "Games: Start over in Your games did not follow the rules\n");
  return failures;
}

static int check_game_delete(lv_display_t *display, const char *directory) {
  int failures = !colour_hint_shown("Delete");
  press(UI_KEY_RED, 1);
  expect_page_title("Delete Libbet and the Magic Floor?");
  capture(display, directory, "58d-settings-delete-game");
  press(UI_KEY_OK, 1);
  expect_page_title("Your games");
  failures += deleted_game_path[0] != 0;
  press(UI_KEY_RED, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Your games");
  failures += strcmp(deleted_game_path, "/tmp/sda1/freetvbox/games/files/libbet.gb") != 0;
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "58e-settings-your-games-usb");
  failures += colour_hint_shown("Delete");
  press(UI_KEY_RED, 1);
  expect_page_title("Your games");
  if (failures) fprintf(stderr, "Games: Delete in Your games did not follow the rules\n");
  return failures;
}

static int colour_hint_shown(const char *text) {
  settle(lv_display_get_default());
  return text_shown(lv_screen_active(), text);
}

static int count_games_failures(void) {
  if (ui_game_playing()) {
    fprintf(stderr, "Games: a game is still running after Quit\n");
    return 1;
  }
  return 0;
}

static void ignore_game_file(const struct ui_game_file *file) {
  fprintf(stderr, "GAME FILE %s\n", file->path);
}

static void ignore_game_pause(int paused) {
  (void)paused;
}

static void ignore_game_action(void) {
}

static void ignore_game_key(enum ui_key key) {
  (void)key;
}

static void ignore_game_best(const char *game, int best) {
  (void)game;
  (void)best;
}

static void ignore_game_sound(const char *event) {
  (void)event;
}

static char played_game_path[UI_GAME_PATH_TEXT];
static int noted_games_sort = -1;

static void note_sorts(int recordings_sort, int games_sort) {
  (void)recordings_sort;
  noted_games_sort = games_sort;
}

static void note_played_game(const struct ui_game_file *file) {
  snprintf(played_game_path, sizeof played_game_path, "%s", file->path);
}

static void note_deleted_game(const struct ui_game_file *file) {
  snprintf(deleted_game_path, sizeof deleted_game_path, "%s", file->path);
}

static void note_cleared_game(const struct ui_game_file *file) {
  snprintf(cleared_game_path, sizeof cleared_game_path, "%s", file->path);
}

struct harder_stage {
  int row;
  int stage;
  int at_card;
  int advance_ms;
  const char *name;
};

static void play_built_in(lv_display_t *display, const char *directory, int row, int advance_ms,
  const char *name) {
  games_to_first_row();
  press(UI_KEY_DOWN, row);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  capture_after(display, directory, name, advance_ms);
}

static uint32_t count_display_objects(lv_display_t *display);

static void play_harder_stage(lv_display_t *display, const char *directory,
  struct harder_stage stage) {
  games_to_first_row();
  press(UI_KEY_DOWN, stage.row);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  ui_games_jump_to_stage(stage.stage, stage.at_card);
  capture_after(display, directory, stage.name, stage.advance_ms);
}

static char music_song[16];
static int music_paused;
static struct ui_game_choices saved_choices[UI_BUILT_IN_GAMES];
static int saved_choices_game = -1;

static void note_music(const char *song) {
  snprintf(music_song, sizeof music_song, "%s", song ? song : "off");
}

static void note_music_pause(int paused) {
  music_paused = paused;
}

static void note_game_choices(int game, const struct ui_game_choices *choices) {
  saved_choices[game] = *choices;
  saved_choices_game = game;
}

static char sounds_game[16];

static void set_music(int game, int music) {
  struct ui_game_choices choices = ui_settings_game_choices(game);
  choices.music = music;
  ui_set_game_choices(game, &choices);
}

static void note_game_sounds(const char *game) {
  snprintf(sounds_game, sizeof sounds_game, "%s", game ? game : "none");
}

static int capture_game_cues(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, note_music, note_music_pause, NULL, NULL, NULL,
    NULL, note_game_sounds};
  ui_set_games_handlers(&handlers);
  const int failures_before = failures;
  (void)display;
  (void)directory;
  ui_set_games_menu(1);
  ui_open_place(UI_PLACE_GOLF);
  expect(!strcmp(sounds_game, "golf"), "cues: Mini golf loads its sounds at the intro");
  pass_game_intro();
  press(UI_KEY_EXIT, 1);
  expect(!strcmp(sounds_game, "none"), "cues: leaving a game drops its sounds");
  ui_set_games_menu(0);
  ui_set_settings_handlers(&(struct ui_settings_handlers){0});
  return failures - failures_before;
}

static int capture_game_music(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, note_music, note_music_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  const int failures_before = failures;
  ui_set_settings_handlers(&(struct ui_settings_handlers){.set_game_choices = note_game_choices});
  set_music(0, 1);
  set_music(4, 1);
  ui_set_games_menu(1);
  ui_open_place(UI_PLACE_SNAKE);
  pass_game_intro();
  expect(!strcmp(music_song, "snake"), "music: Snake starts its tune");
  capture(display, directory, "50j-game-music-hint");
  expect(hint_shown(lv_screen_active(), "Text", "Music"), "music: the hint row shows Text for music");
  press(UI_KEY_TEXT, 1);
  capture(display, directory, "50k-game-music-off");
  expect(!strcmp(music_song, "off"), "music: Text stops the tune");
  expect(saved_choices_game == 0 && !saved_choices[0].music, "music: Text saves Snake's music off");
  expect(text_shown(lv_screen_active(), "Music off"), "music: Text shows Music off");
  press(UI_KEY_BACK, 1);
  capture(display, directory, "50l-game-music-sheet");
  expect(!text_shown(lv_screen_active(), "Turn music on") &&
    text_shown(lv_screen_active(), "Options"), "music: the sheet has Options and no music row");
  press(UI_KEY_TEXT, 1);
  expect(!strcmp(music_song, "snake") && music_paused, "music: Text on the sheet starts a paused tune");
  press(UI_KEY_OK, 1);
  expect(!music_paused, "music: Resume continues the tune");
  quit_built_in();
  expect(!ui_game_playing() && !strcmp(music_song, "off"), "music: Quit stops the tune");
  set_music(0, 0);
  ui_open_place(UI_PLACE_SNAKE);
  pass_game_intro();
  expect(!strcmp(music_song, "off"), "music: Snake stays quiet with its music off");
  press(UI_KEY_EXIT, 1);
  ui_open_place(UI_PLACE_GOLF);
  pass_game_intro();
  expect(!strcmp(music_song, "golf"), "music: Mini golf keeps its own music on");
  capture(display, directory, "50o-game-music-golf-hint");
  expect(hint_shown(lv_screen_active(), "Text", "Music"), "music: Mini golf shows Text for music");
  press(UI_KEY_EXIT, 1);
  set_music(0, 1);
  ui_set_games_menu(0);
  ui_set_settings_handlers(&(struct ui_settings_handlers){0});
  return failures - failures_before;
}

static void aim_tennis_ball(float x, float y, float speed_x) {
  struct tennis_game *tennis = ui_games_tennis();
  tennis->balls[0].serve_wait_ms = 0;
  tennis->balls[0].x = x;
  tennis->balls[0].y = y;
  tennis->balls[0].speed_x = speed_x;
  tennis->balls[0].speed_y = 0;
  tennis->balls[0].flat_speed = fabsf(speed_x);
  tennis->balls[0].power = 0;
  tennis->balls[0].curve_direction = 0;
}

static void capture_tennis_shots(lv_display_t *display, const char *directory) {
  games_to_first_row();
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  run_for(400);
  struct tennis_game *tennis = ui_games_tennis();
  const float paddle_middle = tennis->player_y + TENNIS_PADDLE_HEIGHT / 2;
  aim_tennis_ball(140, paddle_middle + 20, -420);
  press(UI_KEY_DOWN, 1);
  capture_after(display, directory, "53g-tennis-slice", 420);
  expect(tennis->balls[0].curve_direction != 0, "games: a moving paddle slices the Tennis ball");
  expect(hint_shown(lv_screen_active(), "OK", "Swing"), "games: Tennis shows OK for Swing");
  expect(hint_shown(lv_screen_active(), "Back", "Pause"), "games: Tennis shows Back for Pause");
  aim_tennis_ball(130, tennis->player_y + TENNIS_PADDLE_HEIGHT / 2 - 30, -420);
  run_for(600);
  aim_tennis_ball(110, tennis->player_y + TENNIS_PADDLE_HEIGHT / 2 - 30, -420);
  press(UI_KEY_OK, 1);
  capture_after(display, directory, "53h-tennis-power", 360);
  expect(tennis->balls[0].power, "games: a swing before the hit sends a power ball");
  run_for(700);
  aim_tennis_ball(800, 100, 300);
  press(UI_KEY_OK, 1);
  capture_after(display, directory, "53i-tennis-swing", 60);
  expect(ui_game_scene() && tennis->swing_ms < TENNIS_SWING_REST_MS,
    "games: OK swings in Tennis and does not pause");
  capture_tennis_smash_counter(display, directory);
  quit_built_in();
}

static void smash_tennis_ball(void) {
  struct tennis_game *tennis = ui_games_tennis();
  run_for(TENNIS_SWING_REST_MS);
  aim_tennis_ball(110, tennis->player_y + TENNIS_PADDLE_HEIGHT / 2 - 30, -420);
  press(UI_KEY_OK, 1);
}

static void capture_tennis_smash_counter(lv_display_t *display, const char *directory) {
  struct tennis_game *tennis = ui_games_tennis();
  expect(tennis_smashes_left(tennis) == TENNIS_SMASHES_PER_POINT - 1,
    "games: a smash uses one of the point's smashes");
  capture_after(display, directory, "53j-tennis-smashes-2", TENNIS_SWING_REST_MS);
  smash_tennis_ball();
  capture_after(display, directory, "53k-tennis-smash-glow", 180);
  expect(tennis->balls[0].power, "games: the second smash sends a power ball");
  smash_tennis_ball();
  capture_after(display, directory, "53l-tennis-smashes-0", 500);
  expect(!tennis_smashes_left(tennis), "games: three smashes use all of a point's smashes");
  press(UI_KEY_OK, 1);
  expect(tennis->swing_ms >= TENNIS_SWING_REST_MS, "games: with no smashes left OK does not swing");
}

static void quit_built_in(void) {
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
}

#define SNAKE_CRASH_LIMIT_MS 20000
#define SNAKE_BLINK_SHOWN_MS 300
#define SNAKE_POP_SHOWN_MS 200

static void fence_every_side(struct snake_game *game) {
  game->fence = (struct snake_fence){.sides = SNAKE_SIDES_ALL, .gems = SNAKE_CELLS,
    .gems_left = SNAKE_CELLS};
}

static void run_snake_until_lives(int lives) {
  fence_every_side(ui_games_snake());
  const struct snake_game *game = ui_games_snake();
  for (int spent = 0; spent < SNAKE_CRASH_LIMIT_MS && game->lives > lives; spent += 20) run_for(20);
  if (game->lives > lives) fprintf(stderr, "Snake: a crash was not reached\n");
}

static void feed_snake_ahead(void) {
  struct snake_game *game = ui_games_snake();
  struct snake_cell ahead = game->body[0];
  if (game->heading == SNAKE_UP) ahead.y--;
  if (game->heading == SNAKE_DOWN) ahead.y++;
  if (game->heading == SNAKE_LEFT) ahead.x--;
  if (game->heading == SNAKE_RIGHT) ahead.x++;
  game->food = ahead;
  game->food_kind = SNAKE_FOOD_YELLOW;
}

static void run_snake_until_bonus(int lives) {
  const struct snake_game *game = ui_games_snake();
  for (int spent = 0; spent < SNAKE_CRASH_LIMIT_MS && game->lives == lives; spent += 10) {
    run_for(10);
  }
}

#define SNAKE_BURST_LIMIT_MS 3000
#define SNAKE_BURST_FRAME_MS 40
#define SNAKE_PLAN_FRAME_MS 20
#define SNAKE_GIF_GROWTH 14
#define SNAKE_GIF_FRAMES 32
#define SNAKE_BURST_SKIP_AFTER_MS 100

struct redraw_cost {
  uint64_t total;
  uint64_t most;
  int frames;
};

static void note_redraw(lv_event_t *event);
static void print_redraw(const char *name, struct redraw_cost cost);

static void check_snake_burst(lv_display_t *display, const char *directory) {
  struct redraw_cost cost = {0, 0, 0};
  lv_display_add_event_cb(display, note_redraw, LV_EVENT_RENDER_START, &cost);
  int spent = 0;
  int most = 0;
  int frame = 0;
  const int length = ui_games_snake()->length;
  while (ui_game_scene() && spent < SNAKE_BURST_LIMIT_MS) {
    if (spent % SNAKE_BURST_FRAME_MS == 0) {
      char name[64];
      snprintf(name, sizeof name, "52q-snake-burst-%02d", frame++);
      capture_after(display, directory, name, 0);
    }
    run_for(10);
    spent += 10;
    const int shown = ui_games_snake_pieces_shown();
    if (shown > most) most = shown;
  }
  lv_display_remove_event_cb_with_user_data(display, note_redraw, &cost);
  fprintf(stderr, "snake burst, %d segments: %d ms, at most %d pieces\n", length, spent, most);
  print_redraw("over the snake burst", cost);
  expect(spent >= 480 && spent <= SNAKE_KILL_MS + SNAKE_BURST_HOLD_MS + 20,
    "snake: a fence kill ends the run within the kill time and the hold");
  expect(most > 0 && most <= 40, "snake: the burst shows at most 40 pieces");
}

static int most_snake_pieces_live(const struct snake_burst_plan *plan, int length) {
  int most = 0;
  for (int now = 0; now <= plan->span_ms + SNAKE_PIECE_LIFE_MS; now += SNAKE_PLAN_FRAME_MS) {
    int live = 0;
    for (int segment = 0; segment < length; segment++) {
      const int popped_at = segment * plan->pop_ms;
      const int popped_frame = (popped_at + SNAKE_PLAN_FRAME_MS - 1) / SNAKE_PLAN_FRAME_MS *
        SNAKE_PLAN_FRAME_MS;
      const int alive = now >= popped_frame && now - popped_frame < SNAKE_PIECE_LIFE_MS +
        SNAKE_PLAN_FRAME_MS;
      if (alive && snake_burst_bursts(plan, segment)) live += plan->pieces;
    }
    if (live > most) most = live;
  }
  return most;
}

static void check_snake_burst_plans(void) {
  int failed_length = 0;
  for (int length = 1; length <= SNAKE_CELLS && !failed_length; length++) {
    const struct snake_burst_plan plan = snake_burst_plan(length);
    const int ending = plan.span_ms + SNAKE_BURST_HOLD_MS;
    const int fits = ending >= 480 && ending <= 960 && plan.span_ms <= SNAKE_RESPAWN_MS &&
      most_snake_pieces_live(&plan, length) <= SNAKE_BURST_POOL;
    if (!fits) failed_length = length;
  }
  if (failed_length) fprintf(stderr, "snake burst plan fails at %d segments\n", failed_length);
  expect(!failed_length, "snake: every length bursts in 0.48 to 0.96 s with at most 40 live chips");
}

static void check_snake_burst_skip(void) {
  run_for(400);
  press(UI_KEY_OK, 1);
  run_for(SNAKE_START_WAIT_MS);
  ui_games_snake()->lives = 1;
  run_snake_until_lives(0);
  press(UI_KEY_OK, 1);
  expect(ui_game_scene() != NULL, "snake: OK in the first 300 ms of the burst does nothing");
  run_for(320);
  press(UI_KEY_OK, 1);
  expect(!ui_game_scene() && text_shown(lv_screen_active(), "GAME OVER") &&
    !ui_games_snake_pieces_shown(), "snake: OK after 300 ms skips the burst");
  press(UI_KEY_BACK, 1);
}

static void capture_snake_lives(lv_display_t *display, const char *directory) {
  play_built_in(display, directory, 0, 1200, "52l-snake-three-lives");
  const struct snake_game *game = ui_games_snake();
  expect(game->lives == SNAKE_START_LIVES, "snake: a game starts with three lives");
  run_snake_until_lives(SNAKE_START_LIVES - 1);
  capture_after(display, directory, "52m-snake-life-lost", SNAKE_BLINK_SHOWN_MS);
  capture_after(display, directory, "52n-snake-two-lives", SNAKE_RESPAWN_MS + SNAKE_START_WAIT_MS);
  expect(!game->over, "snake: a crash with lives left keeps the game going");
  run_snake_until_lives(SNAKE_START_LIVES - 2);
  capture_after(display, directory, "52o-snake-one-life", SNAKE_RESPAWN_MS + SNAKE_START_WAIT_MS);
  ui_games_jump_to_stage(SNAKE_BONUS_LIFE_LEVEL - 1, 0);
  feed_snake_ahead();
  run_snake_until_bonus(game->lives);
  capture_after(display, directory, "52p-snake-bonus-life", SNAKE_POP_SHOWN_MS);
  expect(game->lives == SNAKE_START_LIVES - 1, "snake: Level 50 gives a bonus life");
  run_snake_until_lives(0);
  check_snake_burst(display, directory);
  check_snake_burst_plans();
  capture_settled_game_over(display, directory, "52q-snake-game-over");
  expect(text_shown(lv_screen_active(), "NEW BEST"),
    "snake: the last life ends the game on a new best");
  check_snake_burst_skip();
}

#define CARD_HINT_SHOWN_MS 1000

static void lose_tennis_point(int player, int computer) {
  struct tennis_game *tennis = ui_games_tennis();
  tennis->scores[TENNIS_PLAYER] = player;
  tennis->scores[TENNIS_COMPUTER] = computer;
  struct tennis_ball *ball = &tennis->balls[0];
  ball->away_ms = 0;
  ball->serve_wait_ms = 0;
  ball->x = -TENNIS_BALL_SIZE / 2;
  ball->speed_x = -400.0f;
}

static void lose_last_bricks_ball(void) {
  struct bricks_game *bricks = (struct bricks_game *)ui_games_bricks();
  bricks->lives = 1;
  bricks->away_ms = bricks->wall_ms = 0;
  for (int i = 0; i < BRICKS_BALLS_MAX; i++) bricks->balls[i].live = 0;
  bricks->balls[0] = (struct bricks_ball){.y = BRICKS_HEIGHT - 1, .speed_y = 400.0f, .live = 1};
}

static void capture_harder_classics(lv_display_t *display, const char *directory) {
  settle(display);
  const uint32_t objects_before = count_display_objects(display);
  play_harder_stage(display, directory, (struct harder_stage){0, 12, 0, 3000, "52d-snake-rival"});
  expect(text_shown(lv_screen_active(), "Rival snakes"), "games: Level 12 shows the rival pill");
  quit_built_in();
  play_harder_stage(display, directory,
    (struct harder_stage){0, 27, 0, 3000, "52e-snake-two-rivals"});
  quit_built_in();
  capture_snake_lives(display, directory);
  play_harder_stage(display, directory,
    (struct harder_stage){1, 2, 0, 2400, "53c-tennis-match-2"});
  expect(text_shown(lv_screen_active(), "Match: 2"), "games: Match 2 shows its pill");
  quit_built_in();
  play_harder_stage(display, directory,
    (struct harder_stage){1, 5, 0, 5200, "53d-tennis-match-5"});
  quit_built_in();
  play_harder_stage(display, directory,
    (struct harder_stage){1, 2, 1, 1200, "53e-tennis-match-card"});
  expect(text_shown(lv_screen_active(), "Next match"), "games: a won match offers the next match");
  expect(ui_games_card_hint_opa() == LV_OPA_TRANSP,
    "games: the OK hint on the match card waits before it shows");
  capture_after(display, directory, "53e2-tennis-match-card-hint", CARD_HINT_SHOWN_MS);
  expect(ui_games_card_hint_opa() == LV_OPA_COVER, "games: the OK hint shows on the match card");
  press(UI_KEY_OK, 1);
  capture_after(display, directory, "53f-tennis-next-match", 1000);
  expect(text_shown(lv_screen_active(), "Match: 2"), "games: OK starts the next match");
  lose_tennis_point(0, TENNIS_WINNING_SCORE - 1);
  run_for(500);
  expect(tennis_match_lost(ui_games_tennis()), "games: the computer wins the match");
  capture_after(display, directory, "53f2-tennis-lost-match-2", 4000);
  expect(text_shown(lv_screen_active(), "Match 2") &&
    !text_shown(lv_screen_active(), "Match 3"),
    "games: the end card names the match that was lost");
  press(UI_KEY_BACK, 1);
  play_harder_stage(display, directory,
    (struct harder_stage){2, 2, 0, 3000, "54j-bricks-round-2"});
  expect(text_shown(lv_screen_active(), "Round: 2"), "games: Round 2 shows its pill");
  lose_last_bricks_ball();
  run_for(500);
  expect(ui_games_bricks()->over && !ui_games_bricks()->won, "games: the last ball ends Bricks");
  capture_after(display, directory, "54j2-bricks-lost-round-2", 4000);
  expect(text_shown(lv_screen_active(), "Round 2") &&
    !text_shown(lv_screen_active(), "Round 3"),
    "games: the end card names the round that was lost");
  press(UI_KEY_BACK, 1);
  expect(!ui_game_playing(), "games: Back leaves the end card of Bricks");
  play_harder_stage(display, directory,
    (struct harder_stage){2, 3, 1, 1200, "54k-bricks-round-3-card"});
  expect(text_shown(lv_screen_active(), "Next round"), "games: a cleared round offers the next");
  expect(ui_games_card_hint_opa() == LV_OPA_TRANSP,
    "games: the OK hint on the round card waits before it shows");
  capture_after(display, directory, "54k2-bricks-round-card-hint", CARD_HINT_SHOWN_MS);
  expect(ui_games_card_hint_opa() == LV_OPA_COVER, "games: the OK hint shows on the round card");
  press(UI_KEY_OK, 1);
  capture_after(display, directory, "54l-bricks-round-3", 2400);
  quit_built_in();
  settle(display);
  expect(count_display_objects(display) == objects_before,
    "games: harder stages leave no LVGL objects behind");
}

#define LIFE_POP_SETTLE_MS 1500
#define RUNNER_COUNT_FRAMES 50
#define RUNNER_BEAM_FALLING_MS 300
#define RUNNER_BEAM_LANDED_MS 660

static int runner_jumping(const struct runner_game *game) {
  return !game->grounded && game->rise > 0 && game->rise < 500 && game->hazard_count;
}

static int runner_air_jumping(const struct runner_game *game) {
  return game->air_jumped && game->height > 180;
}

static int runner_bonus_shown(const struct runner_game *game) {
  return game->lives > RUNNER_START_LIVES;
}

static int runner_hurt(const struct runner_game *game) {
  return game->respawn_ms > 0;
}

static int runner_beaming_back(const struct runner_game *game) {
  return game->respawn_ms > 0 && runner_beam(game).hero_shown;
}

static int runner_back_on_ground(const struct runner_game *game) {
  return game->respawn_ms == 0 && game->grounded;
}

static int runner_ended(const struct runner_game *game) {
  return game->over;
}

static void drive_runner(int (*reached)(const struct runner_game *), int steering, int limit_ms) {
  const struct runner_game *game = ui_games_runner();
  for (int spent = 0; spent < limit_ms && !reached(game); spent += 20) {
    if (steering && runner_press_due(game)) press(UI_KEY_OK, 1);
    run_for(20);
  }
  if (!reached(game)) fprintf(stderr, "Runner: a capture state was not reached\n");
}

static void steer_runner_for(int duration_ms) {
  const struct runner_game *game = ui_games_runner();
  for (int spent = 0; spent < duration_ms; spent += 20) {
    if (runner_press_due(game)) press(UI_KEY_OK, 1);
    run_for(20);
  }
}

static int runner_score_shown(void) {
  char score[16];
  snprintf(score, sizeof score, "%d", ui_games_runner()->score);
  return text_shown(lv_screen_active(), score);
}

static void check_runner_beam_in(lv_display_t *display, const char *directory) {
  play_built_in(display, directory, 3, RUNNER_BEAM_FALLING_MS, "54c-runner-beam-in");
  const struct runner_game *game = ui_games_runner();
  expect(!game->running && ui_games_runner_beam_shown() && ui_games_runner_shown(),
    "runner: the runner beams in after the cover");
  capture_after(display, directory, "54c2-runner-beam-landed",
    RUNNER_BEAM_LANDED_MS - RUNNER_BEAM_FALLING_MS);
  expect(!game->running && game->metres == 0, "runner: the course holds still during the beam");
  run_for(RUNNER_START_MS - RUNNER_BEAM_LANDED_MS + 20);
  expect(game->running && !ui_games_runner_beam_shown(),
    "runner: the run starts by itself after the beam");
}

static void open_runner(void) {
  games_to_first_row();
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  pass_game_intro();
}

static void check_runner_beam_keys(lv_display_t *display) {
  const struct runner_game *game = ui_games_runner();
  open_runner();
  run_for(100);
  press(UI_KEY_OK, 1);
  expect(!game->running, "runner: OK in the first 300 ms of the beam does nothing");
  run_for(300);
  press(UI_KEY_OK, 1);
  run_for(20);
  expect(game->running && game->grounded && !ui_games_runner_beam_shown() &&
    ui_games_runner_shown(), "runner: OK during the beam skips to the run with no jump");
  press(UI_KEY_UP, 1);
  run_for(20);
  expect(!game->grounded && game->rise > 0, "runner: Up jumps the same as OK");
  quit_built_in();
  settle(display);
  const uint32_t objects_before = count_display_objects(display);
  open_runner();
  run_for(400);
  press(UI_KEY_BACK, 1);
  const int beam_left = game->beam_ms;
  run_for(2000);
  expect(!game->running && game->beam_ms == beam_left,
    "runner: Back during the beam holds the beam still");
  press(UI_KEY_OK, 1);
  run_for(RUNNER_START_MS);
  expect(game->running && !ui_games_runner_beam_shown(),
    "runner: Resume finishes the beam and starts the run");
  quit_built_in();
  open_runner();
  run_for(400);
  press(UI_KEY_EXIT, 1);
  settle(display);
  expect(ui_game_scene() == NULL && !ui_game_playing() &&
    count_display_objects(display) == objects_before,
    "runner: Exit during the beam leaves no objects behind");
}

static void capture_runner(lv_display_t *display, const char *directory) {
  check_runner_beam_keys(display);
  check_runner_beam_in(display, directory);
  drive_runner(runner_jumping, 1, 8000);
  capture_after(display, directory, "54d-runner-jumping", 0);
  int behind_frames = 0;
  int longest_behind = 0;
  for (int spent = 0; spent < 1000; spent += 20) {
    steer_runner_for(20);
    behind_frames = runner_score_shown() ? 0 : behind_frames + 1;
    if (behind_frames > longest_behind) longest_behind = behind_frames;
  }
  fprintf(stderr, "runner score count-up: longest lag %d frames\n", longest_behind);
  expect(longest_behind <= RUNNER_COUNT_FRAMES,
    "runner: the score counts up to the metres and chips within 1 s");
  drive_runner(runner_air_jumping, 1, 120000);
  capture_after(display, directory, "54e-runner-air-jump", 0);
  drive_runner(runner_bonus_shown, 1, 120000);
  capture_after(display, directory, "54f-runner-bonus-life", 200);
  steer_runner_for(LIFE_POP_SETTLE_MS);
  drive_runner(runner_hurt, 0, 20000);
  capture_after(display, directory, "54g-runner-life-lost", 100);
  drive_runner(runner_beaming_back, 0, 2000);
  capture_after(display, directory, "54g2-runner-beam-back", 60);
  expect(ui_games_runner_shown() && ui_games_runner_beam_shown(),
    "runner: the runner beams back in after a lost life");
  drive_runner(runner_back_on_ground, 0, 2000);
  press(UI_KEY_BACK, 1);
  capture(display, directory, "54h-runner-paused");
  press(UI_KEY_OK, 1);
  drive_runner(runner_ended, 0, 60000);
  run_until_game_over_shows();
  press(UI_KEY_OK, 1);
  expect(ui_game_scene() == NULL, "runner: OK right after Game over does not start again");
  expect(!ui_game_over_animating(), "runner: OK during the Game over motion skips to the end");
  capture_after(display, directory, "54i-runner-game-over", 0);
  press(UI_KEY_BACK, 1);
}

#define GOLF_TICK_MS 10
#define GOLF_TICKS_LIMIT 20000
#define GOLF_POWER_EDGE_GAP 24
#define GOLF_COURSE_INK_GAP 6

struct golf_margins {
  int left;
  int right;
  int top;
  int bottom;
};
#define GOLF_POWER_BOTTOM_ROWS 12
#define GOLF_SAVED_BEST 58
#define GOLF_HOLED_SHOWN_MS 440
#define GOLF_MARKS_GONE_MS 1300
#define GOLF_PROGRESS_SHOWN_MS 400
#define GOLF_RICOCHET_SPEED 12.0f
#define GOLF_POWER_HOLE 4
#define GOLF_HOLED_HOLE 2
static int golf_hole_cards_checked;

static int golf_card_extra(int hole) {
  if (hole == GOLF_HOLES - 2) return 4;
  return hole == GOLF_HOLES - 1 ? 1 : 0;
}
static void expect_card_without_scroll_bar(const char *card);
#define GOLF_RICOCHET_HOLE 1

static uint32_t count_display_objects(lv_display_t *display);

static void tick_golf(void) {
  fake_ms += GOLF_TICK_MS;
  lv_timer_handler();
}

static void aim_golf(const struct golf_game *game, int aim) {
  const int turn = ((aim - game->aim_degrees) % 360 + 540) % 360 - 180;
  const int coarse = turn / GOLF_AIM_STEP;
  const int fine = turn - coarse * GOLF_AIM_STEP;
  press(coarse > 0 ? UI_KEY_RIGHT : UI_KEY_LEFT, abs(coarse));
  press(fine > 0 ? UI_KEY_DOWN : UI_KEY_UP, abs(fine));
}

static void wait_for_golf_notch(const struct golf_game *game, int notch) {
  for (int ticks = 0; ticks < GOLF_TICKS_LIMIT; ticks++) {
    if (game->phase == GOLF_AIMING && golf_power_notch(game) == notch) return;
    tick_golf();
  }
}

static void roll_golf(lv_display_t *display, const char *directory, int capture_ricochet) {
  const struct golf_game *game = ui_games_golf();
  for (int ticks = 0; ticks < GOLF_TICKS_LIMIT && game->phase == GOLF_ROLLING; ticks++) {
    tick_golf();
    const int slowing = game->phase == GOLF_ROLLING && golf_speed(game) < GOLF_RICOCHET_SPEED;
    if (!capture_ricochet || !slowing) continue;
    capture_ricochet = 0;
    capture_after(display, directory, "57c-golf-ricochet", 0);
    press(UI_KEY_BACK, 1);
    capture_after(display, directory, "57f-golf-pause", 0);
    char detail[64];
    snprintf(detail, sizeof detail, "Paused · hole %d · %d strokes", ui_games_golf()->hole + 1,
      golf_strokes_between(ui_games_golf(), 0, GOLF_HOLES));
    expect(text_shown(lv_screen_active(), detail), "golf: Back opens the pause sheet");
    press(UI_KEY_BACK, 1);
  }
}

static uint32_t screen_pixel(int x, int y);

#define GOLF_BADGE_OPA 41
#define GOLF_BADGE_TEXT 0x5ce1c6
#define GOLF_BADGE_INK_GREEN 0xb0
#define GOLF_BADGE_CLEARANCE ui_px(3)

static int golf_badge(lv_obj_t *object) {
  if (lv_obj_check_type(object, &lv_label_class)) return 0;
  return lv_obj_get_style_bg_opa(object, 0) == GOLF_BADGE_OPA &&
    lv_color_to_u32(lv_obj_get_style_bg_color(object, 0)) == (0xff000000U | GOLF_BADGE_TEXT);
}

static int golf_rule(lv_obj_t *object) {
  return !lv_obj_check_type(object, &lv_label_class) && lv_obj_get_height(object) == ui_px(1) &&
    lv_obj_get_width(object) > ui_px(200);
}

static int badge_clear_of_rules(lv_obj_t *card, const lv_area_t *badge) {
  for (uint32_t i = 0; i < lv_obj_get_child_count(card); i++) {
    lv_obj_t *child = lv_obj_get_child(card, i);
    if (!golf_rule(child)) continue;
    lv_area_t rule;
    lv_obj_get_coords(child, &rule);
    if (rule.y1 > badge->y2 && rule.y1 - badge->y2 <= GOLF_BADGE_CLEARANCE) return 0;
    if (rule.y1 < badge->y1 && badge->y1 - rule.y1 <= GOLF_BADGE_CLEARANCE) return 0;
    if (rule.y1 >= badge->y1 && rule.y1 <= badge->y2) return 0;
  }
  return 1;
}

static int badge_digit_centred(const lv_area_t *badge) {
  int x1 = badge->x2;
  int x2 = badge->x1;
  int y1 = badge->y2;
  int y2 = badge->y1;
  for (int y = badge->y1; y <= badge->y2; y++) {
    for (int x = badge->x1; x <= badge->x2; x++) {
      if (((screen_pixel(x, y) >> 8) & 0xff) < GOLF_BADGE_INK_GREEN) continue;
      x1 = LV_MIN(x1, x);
      x2 = LV_MAX(x2, x);
      y1 = LV_MIN(y1, y);
      y2 = LV_MAX(y2, y);
    }
  }
  if (x1 > x2) return 0;
  const int across = abs((x1 + x2) - (badge->x1 + badge->x2));
  const int down = abs((y1 + y2) - (badge->y1 + badge->y2));
  return across <= 2 && down <= 2;
}

static int count_golf_badges(lv_obj_t *object, int *misplaced) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return 0;
  int found = 0;
  if (golf_badge(object)) {
    lv_area_t badge;
    lv_obj_get_coords(object, &badge);
    found = 1;
    if (!badge_clear_of_rules(lv_obj_get_parent(object), &badge) ||
      !badge_digit_centred(&badge)) {
      (*misplaced)++;
    }
  }
  for (uint32_t i = 0; i < lv_obj_get_child_count(object); i++) {
    found += count_golf_badges(lv_obj_get_child(object, i), misplaced);
  }
  return found;
}

static void expect_golf_badges_fit(const char *card) {
  lv_refr_now(lv_display_get_default());
  int misplaced = 0;
  const int badges = count_golf_badges(lv_screen_active(), &misplaced);
  char check[128];
  snprintf(check, sizeof check, "golf: the %s shows stroke badges", card);
  expect(badges > 0, check);
  snprintf(check, sizeof check,
    "golf: every badge on the %s centres its number and clears the dividers", card);
  expect(!misplaced, check);
}

static void show_golf_progress_card(lv_display_t *display, const char *directory, int hole) {
  const struct golf_game *game = ui_games_golf();
  for (int ticks = 0; ticks < GOLF_TICKS_LIMIT && game->phase != GOLF_PROGRESS; ticks++) {
    tick_golf();
  }
  capture_after(display, directory, "57g-golf-progress", GOLF_PROGRESS_SHOWN_MS);
  if (golf_hole_cards_checked) expect_card_without_scroll_bar("Mini golf progress card");
  if (golf_hole_cards_checked) expect_golf_badges_fit("progress card");
  capture_after(display, directory, "57g2-golf-progress-hint", CARD_HINT_SHOWN_MS);
  char heading[64];
  snprintf(heading, sizeof heading, "After hole %d", hole + 1);
  expect(text_starts_shown(lv_screen_active(), heading), "golf: the progress card follows a hole");
  press(UI_KEY_OK, 1);
  expect(game->hole == hole + 1 && game->phase == GOLF_AIMING,
    "golf: OK on the progress card starts the next hole");
}

static void play_golf_hole(lv_display_t *display, const char *directory, int hole) {
  const struct golf_game *game = ui_games_golf();
  if (golf_hole_cards_checked) ((struct golf_game *)game)->strokes[hole] += golf_card_extra(hole);
  for (int shot = 0; shot < GOLF_STROKE_CAP && game->phase == GOLF_AIMING; shot++) {
    const struct golf_shot planned = golf_course_shots[hole][shot];
    const int notch = planned.notch ? planned.notch : 1;
    aim_golf(game, planned.notch ? planned.aim : game->aim_degrees);
    wait_for_golf_notch(game, notch);
    if (hole == GOLF_POWER_HOLE && shot == 0) {
      capture_after(display, directory, "57b-golf-power", 0);
    }
    press(UI_KEY_OK, 1);
    if (hole == 0 && shot == 0) expect(game->phase == GOLF_ROLLING, "golf: OK hits the ball");
    roll_golf(display, directory, hole == GOLF_RICOCHET_HOLE && shot == 0);
  }
  const int within = game->dropped && game->strokes[hole] <= golf_hole_at(hole)->par + 2;
  if (!within) fprintf(stderr, "golf: hole %d ends after %d strokes\n", hole + 1, game->strokes[hole]);
  expect(within, "golf: the scripted shots hole out within par + 2");
  if (golf_hole_cards_checked && hole != GOLF_HOLED_HOLE) {
    char name[64];
    snprintf(name, sizeof name, "end-golf-hole-%02d-%d-star", hole + 1, golf_hole_stars(game, hole));
    capture_after(display, directory, name, GOLF_HOLED_SHOWN_MS);
    expect_card_without_scroll_bar("Mini golf hole card");
  }
  if (hole == GOLF_HOLED_HOLE) {
    capture_after(display, directory, "57d-golf-holed", GOLF_HOLED_SHOWN_MS);
    if (golf_hole_cards_checked) expect_card_without_scroll_bar("Mini golf hole card");
    run_for(GOLF_MARKS_GONE_MS - GOLF_HOLED_SHOWN_MS);
    expect(!ui_games_golf_marks_shown(), "golf: the trail and confetti fade before the next hole");
    show_golf_progress_card(display, directory, hole);
  }
  for (int ticks = 0; ticks < GOLF_TICKS_LIMIT && game->hole == hole && game->phase != GOLF_OVER;
    ticks++) {
    tick_golf();
  }
}

static int colour_gap(uint32_t a, uint32_t b) {
  int most = 0;
  for (int shift = 0; shift < 24; shift += 8) {
    const int gap = abs((int)((a >> shift) & 0xff) - (int)((b >> shift) & 0xff));
    if (gap > most) most = gap;
  }
  return most;
}

static uint32_t screen_pixel(int x, int y) {
  return pixels[(size_t)y * WIDTH + (size_t)x];
}

static int power_row_square(int y, const lv_area_t *fill) {
  const uint32_t middle = screen_pixel((fill->x1 + fill->x2) / 2, y);
  return colour_gap(screen_pixel(fill->x1, y), middle) <= GOLF_POWER_EDGE_GAP &&
    colour_gap(screen_pixel(fill->x2, y), middle) <= GOLF_POWER_EDGE_GAP;
}

static int golf_power_notch_drawn(const struct golf_game *game, int notch) {
  wait_for_golf_notch(game, notch);
  lv_refr_now(lv_display_get_default());
  lv_area_t fill;
  lv_area_t mark;
  lv_obj_get_coords(ui_games_golf_power_fill(), &fill);
  lv_obj_get_coords(ui_games_golf_power_mark(), &mark);
  const uint32_t mark_top = screen_pixel((mark.x1 + mark.x2) / 2, mark.y1);
  const int below_mark = LV_MIN(mark.y2 + 1, fill.y2 - GOLF_POWER_BOTTOM_ROWS);
  const int flat = below_mark < fill.y1 || power_row_square(below_mark, &fill);
  const int drawn = golf_power_notch(game) == notch && flat && !power_row_square(fill.y2, &fill) &&
    colour_gap(mark_top, 0xffffff) <= GOLF_POWER_EDGE_GAP;
  if (!drawn) {
    fprintf(stderr, "golf power notch %d: fill %d..%d, mark %d..%d, flat %d, mark top %06x\n",
      notch, (int)fill.y1, (int)fill.y2, (int)mark.y1, (int)mark.y2, flat, mark_top & 0xffffff);
  }
  return drawn;
}

static void check_golf_power_corners(lv_display_t *display, const char *directory) {
  const struct golf_game *game = ui_games_golf();
  for (int notch = 1; notch <= GOLF_POWER_NOTCHES; notch++) {
    char check[96];
    snprintf(check, sizeof check,
      "golf: the power fill at notch %d has a flat top, a round bottom and a whole mark", notch);
    expect(golf_power_notch_drawn(game, notch), check);
  }
  capture_after(display, directory, "57h-golf-power-full", 0);
  wait_for_golf_notch(game, 1);
  capture_after(display, directory, "57h-golf-power-low", 0);
}

static struct golf_margins golf_course_margins(const lv_area_t *board) {
  const uint32_t panel = lv_color_to_u32(lv_obj_get_style_bg_color(ui_games_board(), 0)) & 0xffffff;
  lv_area_t drawn = {board->x2 + 1, board->y2 + 1, board->x1 - 1, board->y1 - 1};
  for (int y = board->y1; y <= board->y2; y++) {
    for (int x = board->x1; x <= board->x2; x++) {
      if (colour_gap(screen_pixel(x, y) & 0xffffff, panel) <= GOLF_COURSE_INK_GAP) continue;
      drawn.x1 = LV_MIN(drawn.x1, x);
      drawn.y1 = LV_MIN(drawn.y1, y);
      drawn.x2 = LV_MAX(drawn.x2, x);
      drawn.y2 = LV_MAX(drawn.y2, y);
    }
  }
  return (struct golf_margins){drawn.x1 - board->x1, board->x2 - drawn.x2, drawn.y1 - board->y1,
    board->y2 - drawn.y2};
}

static int golf_course_centred(int hole) {
  struct golf_game *game = (struct golf_game *)ui_games_golf();
  show_golf_mock_hole(game, hole, golf_hole_at(hole));
  lv_refr_now(lv_display_get_default());
  lv_area_t board;
  lv_obj_get_coords(ui_games_board(), &board);
  const struct golf_margins margins = golf_course_margins(&board);
  const int inside = margins.left > 0 && margins.right > 0 && margins.top > 0 &&
    margins.bottom > 0;
  const int centred = abs(margins.left - margins.right) <= 1 &&
    abs(margins.top - margins.bottom) <= 1;
  fprintf(stderr, "golf hole %d margins: left %d, right %d, top %d, bottom %d\n", hole + 1,
    margins.left, margins.right, margins.top, margins.bottom);
  return inside && centred;
}

static int golf_board_clear_of_hud(void) {
  lv_area_t board;
  lv_area_t power;
  lv_area_t meta;
  lv_area_t overlap;
  lv_obj_get_coords(ui_games_board(), &board);
  lv_obj_get_coords(lv_obj_get_parent(ui_games_golf_power_fill()), &power);
  lv_obj_get_coords(ui_games_golf_meta(), &meta);
  return !lv_area_intersect(&overlap, &board, &power) &&
    !lv_area_intersect(&overlap, &board, &meta);
}

static void check_golf_courses_centred(void) {
  for (int hole = 0; hole < GOLF_HOLES; hole++) {
    char check[96];
    snprintf(check, sizeof check, "golf: hole %d sits centred inside the board", hole + 1);
    expect(golf_course_centred(hole), check);
  }
  expect(golf_board_clear_of_hud(), "golf: the board stays clear of the power bar and the HUD");
  struct golf_game *game = (struct golf_game *)ui_games_golf();
  show_golf_mock_hole(game, 0, golf_hole_at(0));
}

static void capture_golf(lv_display_t *display, const char *directory) {
  ui_set_game_best("Mini golf v2", GOLF_SAVED_BEST);
  games_to_first_row();
  press(UI_KEY_DOWN, 4);
  expect(text_shown(lv_screen_active(), "18 holes, fewest strokes wins"),
    "golf: the list row shows only the description");
  const uint32_t objects_before = count_display_objects(display);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  const int start_aim = ui_games_golf()->aim_degrees;
  press(UI_KEY_LEFT, 3);
  capture_after(display, directory, "57a-golf-aiming", 1440);
  expect(ui_games_golf()->aim_degrees == (start_aim + 345) % 360,
    "golf: Left turns the aim 5 degrees");
  check_golf_power_corners(display, directory);
  check_golf_courses_centred();
  for (int hole = 0; hole < GOLF_HOLES; hole++) play_golf_hole(display, directory, hole);
  const struct golf_game *game = ui_games_golf();
  expect(game->phase == GOLF_OVER, "golf: the round ends after hole 18");
  capture_settled_game_over(display, directory, "57e-golf-scorecard");
  char best[64];
  snprintf(best, sizeof best, "Normal · Old best round: %d", GOLF_SAVED_BEST);
  expect(text_shown(lv_screen_active(), "NEW BEST") && text_shown(lv_screen_active(), best),
    "golf: the scorecard names the beaten best");
  press(UI_KEY_BACK, 1);
  expect(count_display_objects(display) == objects_before, "golf: a round leaves no objects behind");
  expect(!ui_games_golf_line_overflow(), "golf: every hole fits the line point slots");
}

#define RACER_ROW 5
#define RACER_CRASH_SHOWN_MS 160
#define RACER_CAPTURE_SEED 7

static int racer_bending(const struct racer_game *game) {
  return fabsf(game->curve) > 0.8f * racer_sharpest_curve(1) && game->stage_shown_ms == 0;
}

static int racer_dodging(const struct racer_game *game) {
  if (!game->sliding || game->blink_ms) return 0;
  int near = 0;
  int far = 0;
  for (int i = 0; i < RACER_ITEMS; i++) {
    const struct racer_item *item = &game->items[i];
    if (!racer_is_car(item)) continue;
    near += item->ahead > 6 && item->ahead < 24;
    far += item->ahead >= 24 && item->ahead < 90;
  }
  return near && far;
}

static int racer_straight(const struct racer_game *game) {
  return game->curve == 0 && game->blink_ms == 0;
}

static int racer_on_grass(const struct racer_game *game) {
  return game->offroad && fabsf(game->x) > RACER_ROAD_EDGE + 0.15f;
}

static int racer_crashed(const struct racer_game *game) {
  return game->crash_ms > 0;
}

static int racer_back(const struct racer_game *game) {
  return game->crash_ms == 0 && game->blink_ms == 0;
}

static int racer_ended_or_back(const struct racer_game *game) {
  return game->over || (game->crash_ms == 0 && game->blink_ms == 0);
}

static int racer_distance_shown(void) {
  char metres[24];
  char text[32];
  ui_racer_metres(ui_games_racer()->distance, metres, sizeof metres);
  snprintf(text, sizeof text, "%s m", metres);
  return text_shown(lv_screen_active(), text);
}

static void drive_racer(int (*reached)(const struct racer_game *), int steering, int limit_ms,
  const char *state) {
  const struct racer_game *game = ui_games_racer();
  for (int spent = 0; spent < limit_ms && !reached(game); spent += 20) {
    const int due = steering ? racer_steer_due(game) : 0;
    if (due) press(due < 0 ? UI_KEY_LEFT : UI_KEY_RIGHT, 1);
    run_for(20);
  }
  char check[96];
  snprintf(check, sizeof check, "racer: the capture reaches %s", state);
  expect(reached(game), check);
}

static struct racer_game *staged_racer(void) {
  return (struct racer_game *)ui_games_racer();
}

static void clear_racer_road(void) {
  struct racer_game *game = staged_racer();
  memset(game->items, 0, sizeof game->items);
  memset(game->jumps, 0, sizeof game->jumps);
  memset(game->hazards, 0, sizeof game->hazards);
  game->traffic_due = 1e6f;
  game->chip_due = 1e6f;
  game->hazard_due = 1e6f;
  game->next_jump_at = 1e9f;
}

static void stage_racer_car(int lane, float ahead) {
  struct racer_game *game = staged_racer();
  for (int i = 0; i < RACER_ITEMS; i++) {
    struct racer_item *item = &game->items[i];
    if (item->kind != RACER_EMPTY) continue;
    memset(item, 0, sizeof *item);
    item->ahead = ahead;
    item->x = racer_lane_x(lane);
    item->kind = RACER_BLUE_CAR;
    item->lane = (uint8_t)lane;
    item->to_lane = (uint8_t)lane;
    return;
  }
}

static void stage_racer_bend(void) {
  struct racer_game *game = staged_racer();
  game->bend_length = 400;
  game->bend_start = game->travelled - game->bend_length / 3;
  game->bend_peak = racer_sharpest_curve(1);
}

static int racer_lane(void) {
  return (int)lroundf(ui_games_racer()->x / RACER_LANE_WIDTH) + 1;
}

static int racer_flying(const struct racer_game *game) {
  return game->air != 0;
}

static int racer_landed(const struct racer_game *game) {
  return !game->air;
}

static void capture_racer_air_steer(lv_display_t *display, const char *directory) {
  clear_racer_road();
  stage_racer_jump(0, 1u << racer_lane(), 0, 20);
  drive_racer(racer_flying, 0, 2000, "a take-off");
  const int lane = racer_lane();
  press(lane > 0 ? UI_KEY_LEFT : UI_KEY_RIGHT, 1);
  const float from = ui_games_racer()->x;
  capture_after(display, directory, "59i-racer-air-steer-start", 100);
  capture_after(display, directory, "59j-racer-air-steer-middle", 120);
  capture_after(display, directory, "59k-racer-air-steer-end", 160);
  const struct racer_game *game = ui_games_racer();
  expect(game->air && fabsf(game->x - from) >= RACER_LANE_WIDTH - 0.01f,
    "racer: a press in the air moves the car a lane before touchdown");
  drive_racer(racer_landed, 0, 2000, "the touchdown");
}

static void steer_racer_for(int limit_ms) {
  for (int spent = 0; spent < limit_ms; spent += 20) {
    const int due = racer_steer_due(ui_games_racer());
    if (due) press(due < 0 ? UI_KEY_LEFT : UI_KEY_RIGHT, 1);
    run_for(20);
  }
}

static void hold_racer_key(enum ui_key key) {
  ui_games_note_press_source(1);
  press(key, 1);
}

static void release_racer_key(enum ui_key key) {
  ui_games_handle_play_release(key);
  ui_games_note_press_source(0);
}

static void capture_racer_gears(lv_display_t *display, const char *directory) {
  clear_racer_road();
  steer_racer_for(400);
  const struct racer_game *game = ui_games_racer();
  expect(game->gear == 1 && text_shown(lv_screen_active(), "Faster"),
    "racer: the run starts in gear 1 with the OK Faster hint");
  hold_racer_key(UI_KEY_UP);
  steer_racer_for(2400);
  expect(game->gear == RACER_GEARS && !racer_shifting(game),
    "racer: holding Up runs through the gears to gear 5");
  expect(!text_shown(lv_screen_active(), "Faster"), "racer: the hint goes after the first shift");
  expect(text_shown(lv_screen_active(), "\xc3\x97" "2"), "racer: gear 5 shows the double rate");
  capture_after(display, directory, "59l-racer-gear-5", 0);
  release_racer_key(UI_KEY_UP);
  steer_racer_for(1000);
  expect(game->gear == RACER_GEARS, "racer: releasing Up keeps the gear");
  press(UI_KEY_DOWN, 2);
  steer_racer_for(600);
  expect(game->gear == 3 && !racer_shifting(game), "racer: two taps of Down shift to gear 3");
  capture_after(display, directory, "59m-racer-gear-3", 0);
  press(UI_KEY_OK, 1);
  steer_racer_for(800);
  expect(game->gear == 4 && !text_shown(lv_screen_active(), "Paused"),
    "racer: OK shifts up and does not pause");
  press(UI_KEY_DOWN, 3);
  steer_racer_for(800);
  expect(game->gear == 2, "racer: three quick taps of Down keep one waiting tap, so two gears");
  press(UI_KEY_DOWN, 1);
  steer_racer_for(400);
  expect(game->gear == 1, "racer: one more tap of Down shifts to gear 1");
}

static void capture_racer(lv_display_t *display, const char *directory) {
  games_to_first_row();
  press(UI_KEY_DOWN, RACER_ROW);
  const uint32_t objects_before = count_display_objects(display);
  ui_games_set_racer_seed(RACER_CAPTURE_SEED);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  capture_after(display, directory, "59a-racer-straight", 600);
  expect(text_shown(lv_screen_active(), "Stage 1 · Coast"),
    "racer: the run opens with the Stage 1 pill and the land name");
  int distance_lagged = 0;
  for (int spent = 0; spent < 1000; spent += 20) {
    run_for(20);
    distance_lagged += !racer_distance_shown();
  }
  expect(!distance_lagged, "racer: the header shows the distance every frame");
  clear_racer_road();
  stage_racer_bend();
  drive_racer(racer_bending, 1, 2000, "a bend");
  capture_after(display, directory, "59b-racer-bend", 0);
  clear_racer_road();
  run_for(600);
  stage_racer_car(racer_lane(), 20);
  stage_racer_car(racer_lane() == 1 ? 2 : 1, 60);
  drive_racer(racer_dodging, 1, 2000, "a dodge");
  capture_after(display, directory, "59c-racer-dodge", 0);
  capture_racer_gears(display, directory);
  capture_racer_air_steer(display, directory);
  clear_racer_road();
  stage_racer_bend();
  drive_racer(racer_bending, 1, 2000, "a second bend");
  press(ui_games_racer()->curve > 0 ? UI_KEY_LEFT : UI_KEY_RIGHT, 2);
  drive_racer(racer_on_grass, 0, 6000, "the grass");
  capture_after(display, directory, "59d-racer-grass", 0);
  press(ui_games_racer()->x > 0 ? UI_KEY_LEFT : UI_KEY_RIGHT, 1);
  drive_racer(racer_straight, 1, 60000, "a straight");
  clear_racer_road();
  stage_racer_car(racer_lane(), 12);
  drive_racer(racer_crashed, 0, 2000, "a crash");
  capture_after(display, directory, "59e-racer-crash", RACER_CRASH_SHOWN_MS);
  drive_racer(racer_back, 1, 4000, "the return to the road");
  press(UI_KEY_OK, 1);
  capture(display, directory, "59f-racer-paused");
  press(UI_KEY_OK, 1);
  for (int life = 0; life < RACER_START_LIVES && !ui_games_racer()->over; life++) {
    clear_racer_road();
    stage_racer_car(racer_lane(), 12);
    drive_racer(racer_crashed, 0, 2000, "a crash before the end");
    drive_racer(racer_ended_or_back, 0, 4000, "the end or the return to the road");
  }
  capture_settled_game_over(display, directory, "59g-racer-game-over");
  char best[64];
  char metres[24];
  ui_racer_metres(ui_games_racer()->distance, metres, sizeof metres);
  snprintf(best, sizeof best, "%s m", metres);
  expect(text_shown(lv_screen_active(), best), "racer: the end counts up to the distance");
  expect(text_shown(lv_screen_active(), "NEW BEST"),
    "racer: the first run is a new best");
  press(UI_KEY_BACK, 1);
  capture(display, directory, "59h-racer-list");
  expect(text_shown(lv_screen_active(), "Dodge the cars, stay on the road"),
    "racer: the list row shows only the description");
  expect(count_display_objects(display) == objects_before,
    "racer: a run leaves no objects behind");
}

static int capture_games(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  ui_set_game_files(NULL, 0);
  capture_game_picture_settings(display, directory);
  capture_games_menu_setting(display, directory);
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "51a-games-rail");
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "51b-games-list");
  capture_help(display, directory, "51h-help-games");
  press(UI_KEY_YELLOW, 1);
  expect_page_title("Add your own games");
  capture(display, directory, "51d-add-your-own-games");
  expect(text_shown(lv_screen_active(), ui_web_app_address()),
    "web address: Add your own games shows the address chip");
  expect_text_box(lv_screen_active(), "Games");
  expect_text_box(lv_screen_active(), ui_web_app_address());
  press(UI_KEY_BACK, 1);
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_YELLOW, 1);
  expect_page_title("Add your own games");
  press(UI_KEY_BACK, 1);
  play_built_in(display, directory, 0, 2400, "52a-snake");
  press(UI_KEY_DOWN, 1);
  capture_after(display, directory, "52b-snake-turned", 1200);
  press(UI_KEY_BACK, 1);
  capture(display, directory, "52c-pause-sheet");
  capture_help(display, directory, "52h-help-playing");
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
  ui_set_game_best("Snake fence level", 31);
  play_built_in(display, directory, 1, 1800, "53a-tennis");
  press(UI_KEY_DOWN, 2);
  capture_after(display, directory, "53b-tennis-moved", 600);
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
  capture_tennis_shots(display, directory);
  play_built_in(display, directory, 2, 1500, "54a-bricks");
  capture_after(display, directory, "54b-bricks-later", 6000);
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
  capture_harder_classics(display, directory);
  capture_runner(display, directory);
  capture_golf(display, directory);
  capture_racer(display, directory);
  static struct ui_game_file files[3] = {
    {.name = "Thwaite", .path = "/tmp/sda1/freetvbox/games/files/thwaite.nes",
      .system = UI_GAME_NES},
    {.name = "Libbet and the Magic Floor", .path = "/tmp/sda1/freetvbox/games/files/libbet.gb",
      .system = UI_GAME_GAME_BOY, .saved = 1, .progress = 1},
    {.name = "uCity", .path = "/tmp/sdb1/Games/ucity.gbc", .system = UI_GAME_GAME_BOY_COLOR,
      .on_usb = 1},
  };
  ui_set_game_files(files, 3);
  games_to_first_row();
  press(UI_KEY_UP, 1);
  capture(display, directory, "55a-games-tabs");
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "55b-your-games-tab");
  expect(text_shown(lv_screen_active(), ui_web_app_address()),
    "web address: Your games note shows the address chip");
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "55c-your-games-list");
  expect(!expect_page_hint(0, "Your games with three rows"), "games: no paging hint when rows fit");
  expect(!check_page_aliases(display, "Your games"), "games: Ch+ and Ch- page like Rewind and FF");
  press(UI_KEY_FAST_FORWARD, 1);
  press(UI_KEY_REWIND, 1);
  press(UI_KEY_REWIND, 1);
  press(UI_KEY_LEFT, 1);
  expect(text_shown(lv_screen_active(), "Snake"), "games: Rewind at the top reaches the tab row");
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  ui_show_volume(45, 0);
  capture(display, directory, "56a-file-playing");
  const int volume_over_game = text_shown(lv_screen_active(), "Volume");
  const int exit_failures = check_game_exit(display, directory);
  press(UI_KEY_BACK, 1);
  capture(display, directory, "56b-file-paused");
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_OK, 1);
  ui_show_volume(45, 0);
  const int volume_in_menu = text_shown(lv_screen_active(), "Volume");
  for (int i = 0; i < 4; i++) settle(display);
  if (volume_over_game || !volume_in_menu) {
    fprintf(stderr, "Games: the volume display must hide over an emulated game only\n");
  }
  const int delete_failures = capture_settings_with_files(display, directory);
  const int failures = count_games_failures() + (volume_over_game || !volume_in_menu) +
    delete_failures + exit_failures + capture_game_from_settings(display, directory) +
    capture_game_music(display, directory) + capture_game_cues(display, directory);
  ui_set_game_files(NULL, 0);
  ui_set_games_menu(0);
  return failures;
}

static void pass_game_intro(void) {
  if (ui_games_intro_open() && !ui_game_intro_showing()) wait_for_art();
  if (!ui_games_intro_open()) return;
  if (!ui_game_intro_takes_ok()) run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
}

static void settings_to_first_row(void) {
  press(UI_KEY_UP, ui_settings_on_status() ? ui_status_row() : ui_settings_row());
}

static void games_to_first_row(void) {
  press(UI_KEY_UP, ui_games_row());
}

static void press(enum ui_key key, int times) {
  for (int i = 0; i < times; i++) {
    ui_handle_key(key);
    publish_recordings();
    if (schedule_changed) publish_schedule();
    schedule_changed = 0;
  }
}

static struct ui_guide sample_guide;
static struct ui_guide_event sample_guide_events[SAMPLE_EVENTS];
static char sample_text[SAMPLE_TEXT];
static uint32_t sample_text_used = 1;

static uint32_t pool_text(const char *text) {
  const size_t length = strlen(text);
  if (!length || sample_text_used + length + 1 > SAMPLE_TEXT) return 0;
  const uint32_t offset = sample_text_used;
  memcpy(sample_text + offset, text, length + 1);
  sample_text_used += (uint32_t)length + 1;
  return offset;
}

struct sample_rating {
  const char *title;
  enum ui_rating rating;
  unsigned advice;
};

static const struct sample_rating sample_ratings[] = {
  {"The Falconio Witness", UI_RATING_M, UI_ADVICE_ADULT_THEMES | UI_ADVICE_VIOLENCE},
  {"Separated At Birth", UI_RATING_PG, 0},
  {"Hard Quiz", UI_RATING_G, 0},
  {"Austin", UI_RATING_M, UI_ADVICE_LANGUAGE},
  {"Taronga: Who's Who In The Zoo", UI_RATING_G, 0},
};

static void sample_rating(const char *title, struct ui_guide_event *event) {
  event->rating = UI_RATING_NONE;
  event->advice = 0;
  for (size_t i = 0; i < sizeof sample_ratings / sizeof sample_ratings[0]; i++) {
    if (strcmp(sample_ratings[i].title, title)) continue;
    event->rating = (uint8_t)sample_ratings[i].rating;
    event->advice = (uint8_t)sample_ratings[i].advice;
  }
}

static void build_sample_guide(void) {
  sample_text_used = 1;
  sample_guide.live = 1;
  sample_guide.channel_count = (int)SAMPLE_CHANNELS;
  for (size_t i = 0; i < SAMPLE_CHANNELS; i++) {
    struct ui_guide_channel *channel = &sample_guide.channels[i];
    channel->number = sample_channels[i].number;
    snprintf(channel->name, sizeof channel->name, "%s", sample_channels[i].name);
    channel->first_event = -1;
    channel->event_count = 0;
  }
  for (size_t i = 0; i < SAMPLE_EVENTS; i++) {
    const struct sample_event *sample = &sample_events[i];
    struct ui_guide_event *event = &sample_guide_events[i];
    struct ui_guide_channel *channel = &sample_guide.channels[sample->channel];
    if (channel->first_event < 0) channel->first_event = (int)i;
    channel->event_count++;
    event->start = sample->start;
    event->stop = sample->stop;
    event->id = sample->id;
    event->channel = (uint16_t)sample->channel;
    event->flags = sample->series ? UI_GUIDE_HAS_SERIES : 0;
    event->title = pool_text(sample->title);
    sample_rating(sample->title, event);
    event->subtitle = pool_text(sample->subtitle);
    event->description = pool_text(sample->description);
  }
  sample_guide.event_count = (int)SAMPLE_EVENTS;
  sample_guide.events = sample_guide_events;
  sample_guide.text = sample_text;
  sample_guide.text_size = sample_text_used;
}

static uint32_t sample_event_id(int channel_number, const char *title) {
  for (size_t i = 0; i < SAMPLE_EVENTS; i++) {
    const struct sample_event *sample = &sample_events[i];
    const int number = sample_channels[sample->channel].number;
    if (number == channel_number && !strcmp(sample->title, title)) return sample->id;
  }
  return 0;
}

static int begin_docs_picture(void);
static void finish_docs_picture(int active);

static void load_guide_samples(void) {
  build_sample_guide();
  ui_set_guide(&sample_guide);
  const struct ui_guide_mark marks[] = {
    {sample_event_id(2, "Austin"), UI_GUIDE_SCHEDULED, 1},
    {sample_event_id(9, "Budget Battlers"), UI_GUIDE_SCHEDULED, 0},
  };
  ui_set_guide_marks(marks, (int)(sizeof marks / sizeof marks[0]));
}

static void lengthen_sample_event(uint32_t id) {
  for (int i = 0; i < sample_guide.event_count; i++) {
    struct ui_guide_event *event = &sample_guide_events[i];
    if (event->id != id) continue;
    event->title = pool_text("Songs old and new from small local bands, and the stories of how "
      "each one was made.");
    event->subtitle = pool_text("Two hosts play the pick of the week from pubs, halls and garage "
      "studios in country towns and big cities alike. We’ll move from slow ballads to loud "
      "guitar rock, from fiddle tunes to surf instrumentals, with a few listener requests too.");
    event->description = pool_text("A portable two-ring cooktop with three heat settings goes "
      "from a camp table to a caravan bench to a small flat kitchen. The host cooks a full "
      "breakfast on it, then a stir-fry and a pot of soup, and times each one on screen. Call "
      "today and the offer includes a frying pan, a steamer basket and a carry bag.");
  }
  sample_guide.text_size = sample_text_used;
  ui_set_guide(&sample_guide);
}

static int guide_actions;
static enum ui_guide_action last_guide_action;
static uint32_t last_guide_action_event;

static void print_guide_action(enum ui_guide_action action, uint32_t event_id) {
  fprintf(stderr, "guide action %d event %u\n", (int)action, event_id);
  guide_actions++;
  last_guide_action = action;
  last_guide_action_event = event_id;
}

static void show_clock(int64_t now, int clock_24_hour) {
  struct ui_status status = sample_status();
  status.now = now;
  status.clock_24_hour = clock_24_hour;
  ui_update(&status);
}

static void focus_guide_channel(int row);
static void capture_guide_recording(lv_display_t *display, const char *directory);
static void capture_guide_messages(lv_display_t *display, const char *directory);
static void capture_guide_pending(lv_display_t *display, const char *directory);
static void capture_guide_past(lv_display_t *display, const char *directory);
static void capture_guide_jumps(lv_display_t *display, const char *directory);
static void capture_guide_channel(lv_display_t *display, const char *directory);

static int text_contains_shown(lv_obj_t *object, const char *part);

static void capture_guide(lv_display_t *display, const char *directory) {
  ui_handle_key(UI_KEY_MENU);
  press(UI_KEY_DOWN, 1);
  show_clock(0, 0);
  capture(display, directory, "12-guide-setting-clock");
  ui_set_guide(NULL);
  show_clock(SAMPLE_NOW, 0);
  capture(display, directory, "13-guide-loading");
  load_guide_samples();
  ui_handle_key(UI_KEY_RIGHT);
  capture(display, directory, "14-guide-grid");
  capture_help(display, directory, "14h-help-guide");
  press(UI_KEY_DOWN, 3);
  capture(display, directory, "14n-guide-airing-focused");
  press(UI_KEY_UP, 1);
  capture(display, directory, "14s-guide-sliver-drawn");
  press(UI_KEY_UP, 2);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 2);
  capture(display, directory, "15-guide-moved");
  const int docs_picture = begin_docs_picture();
  ui_handle_key(UI_KEY_OK);
  finish_docs_picture(docs_picture);
  capture(display, directory, "16-guide-detail");
  capture_help(display, directory, "16h-help-guide-details");
  if (docs_picture) ui_set_online_info(1, 0);
  press(UI_KEY_RIGHT, 1);
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "17-guide-detail-scheduled");
  ui_show_message("Series recording set up");
  capture_after(display, directory, "17a-guide-series-message", 100);
  ui_handle_key(UI_KEY_BACK);
  press(UI_KEY_DOWN, 4);
  ui_handle_key(UI_KEY_RECORD);
  capture(display, directory, "18-guide-quick-record");
  ui_show_message("Recording scheduled");
  capture_after(display, directory, "18a-guide-record-message", 100);
  ui_handle_key(UI_KEY_CHANNEL_DOWN);
  capture(display, directory, "19-guide-next-page");
  press(UI_KEY_RIGHT, 6);
  capture(display, directory, "20-guide-later");
  show_clock(SAMPLE_NOW, 1);
  capture(display, directory, "21-guide-24-hour");
  ui_handle_key(UI_KEY_GUIDE);
  show_clock(SAMPLE_NOW, 0);
  ui_handle_key(UI_KEY_UP);
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "22-guide-detail-now");
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "22a-guide-detail-left-to-rail");
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_BACK);
  ui_handle_key(UI_KEY_BACK);
  capture(display, directory, "23-guide-back-to-rail");
  lengthen_sample_event(sample_event_id(31, "NITV News: Summer Yarns"));
  ui_handle_key(UI_KEY_RIGHT);
  capture(display, directory, "24-guide-long-title");
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "25-guide-detail-long");
  capture_guide_recording(display, directory);
  capture_guide_messages(display, directory);
  capture_guide_pending(display, directory);
  capture_guide_past(display, directory);
  capture_guide_jumps(display, directory);
  capture_guide_channel(display, directory);
}

static struct ui_guide two_day_guide;
static struct ui_guide_event two_day_events[SAMPLE_EVENTS];

static const struct ui_guide *sample_guide_with_tomorrow(int row, int moved) {
  two_day_guide = sample_guide;
  two_day_guide.events = two_day_events;
  memcpy(two_day_events, sample_guide_events, sizeof two_day_events);
  const struct ui_guide_channel *channel = &two_day_guide.channels[row];
  const int end = channel->first_event + channel->event_count;
  for (int i = end - moved; i < end; i++) {
    two_day_events[i].start += 9 * 3600;
    two_day_events[i].stop += 9 * 3600;
  }
  return &two_day_guide;
}

static void capture_guide_channel(lv_display_t *display, const char *directory) {
  load_guide_samples();
  ui_set_guide(sample_guide_with_tomorrow(1, 6));
  focus_guide_channel(1);
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "14g-guide-channel-focused");
  expect(text_shown(lv_screen_active(), "Channel guide"), "channel guide: OK opens it from the name");
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "14ga-guide-channel-list");
  expect(ui_guide_channel_open(), "channel guide: OK on a channel name opens its programmes");
  capture_help(display, directory, "14gh-help-guide-channel");
  press(UI_KEY_DOWN, 2);
  ui_handle_key(UI_KEY_OK);
  expect(ui_guide_details_open(), "channel guide: OK opens the programme details");
  ui_handle_key(UI_KEY_BACK);
  expect(ui_guide_channel_open() && !ui_guide_details_open(),
    "channel guide: Back from the details returns to the list");
  ui_handle_key(UI_KEY_FAST_FORWARD);
  capture(display, directory, "14gb-guide-channel-list-next-day");
  expect(text_shown(lv_screen_active(), "Tomorrow"), "channel guide: fast-forward jumps a day");
  ui_handle_key(UI_KEY_REWIND);
  expect(text_shown(lv_screen_active(), "Today"), "channel guide: rewind returns to today");
  ui_handle_key(UI_KEY_CHANNEL_DOWN);
  capture(display, directory, "14gc-guide-channel-list-next-channel");
  expect(text_shown(lv_screen_active(), "3  SBS ONE"), "channel guide: Ch - opens the next channel");
  ui_handle_key(UI_KEY_CHANNEL_UP);
  expect(text_shown(lv_screen_active(), "2  ABC TV"), "channel guide: Ch + opens the previous one");
  ui_handle_key(UI_KEY_BACK);
  expect(!ui_guide_channel_open() && text_shown(lv_screen_active(), "Channel guide"),
    "channel guide: Back returns to the channel name in the grid");
  ui_handle_key(UI_KEY_RIGHT);
  expect(!text_shown(lv_screen_active(), "Channel guide"),
    "channel guide: Right from the channel name returns to the programmes");
  press(UI_KEY_LEFT, 2);
  ui_handle_key(UI_KEY_RIGHT);
  expect(!text_shown(lv_screen_active(), "Channel guide"),
    "channel guide: the menu is one more Left, and Right returns to a programme");
  ui_handle_key(UI_KEY_LEFT);
  ui_handle_key(UI_KEY_OK);
  ui_handle_key(UI_KEY_GUIDE);
  expect(!ui_guide_channel_open(), "channel guide: Guide returns to the grid");
  ui_set_guide(&sample_guide);
  focus_guide_channel(4);
}

static void capture_guide_jumps(lv_display_t *display, const char *directory) {
  focus_guide_channel(1);
  ui_handle_key(UI_KEY_FAST_FORWARD);
  capture(display, directory, "29g-guide-forward-day");
  ui_handle_key(UI_KEY_FAST_FORWARD);
  capture(display, directory, "29h-guide-forward-day-data-end");
  ui_handle_key(UI_KEY_GUIDE);
  capture(display, directory, "29i-guide-key-now");
  ui_handle_key(UI_KEY_GREEN);
  capture(display, directory, "29j-guide-tonight-after-7pm");
  struct ui_status afternoon = sample_status();
  afternoon.now = SAMPLE_NOW - 3 * 3600;
  snprintf(afternoon.clock, sizeof afternoon.clock, "4:32pm");
  ui_update(&afternoon);
  ui_handle_key(UI_KEY_GREEN);
  capture(display, directory, "29k-guide-tonight");
  show_clock(SAMPLE_NOW, 0);
  focus_guide_channel(4);
}

static void capture_guide_pending(lv_display_t *display, const char *directory) {
  sample_guide.live = 0;
  ui_set_guide(&sample_guide);
  focus_guide_channel(4);
  press(UI_KEY_RIGHT, 1);
  ui_handle_key(UI_KEY_RECORD);
  capture_after(display, directory, "28a-guide-record-while-updating", 100);
  const struct ui_guide_mark recording[] = {
    {sample_event_id(7, "Test Cricket"), UI_GUIDE_RECORDING, 0},
  };
  ui_set_guide_marks(recording, 1);
  focus_guide_channel(3);
  ui_handle_key(UI_KEY_RECORD);
  ui_handle_key(UI_KEY_DOWN);
  ui_handle_key(UI_KEY_OK);
  capture_after(display, directory, "28c-guide-stop-while-updating", 100);
  sample_guide.live = 1;
  ui_set_guide(&sample_guide);
  capture(display, directory, "28b-guide-updated");
}

static struct ui_guide unaired_guide;
static struct ui_guide_event unaired_events[SAMPLE_EVENTS];

static const struct ui_guide *sample_guide_without_aired(void) {
  unaired_guide = sample_guide;
  unaired_guide.events = unaired_events;
  int kept = 0;
  for (int i = 0; i < unaired_guide.channel_count; i++) {
    struct ui_guide_channel *channel = &unaired_guide.channels[i];
    const int first = channel->first_event;
    const int count = channel->event_count;
    channel->first_event = kept;
    channel->event_count = 0;
    for (int j = first; j < first + count; j++) {
      if (sample_guide_events[j].stop <= SAMPLE_NOW) continue;
      unaired_events[kept++] = sample_guide_events[j];
      channel->event_count++;
    }
  }
  unaired_guide.event_count = kept;
  return &unaired_guide;
}

static void capture_guide_past(lv_display_t *display, const char *directory) {
  build_sample_guide();
  ui_set_guide(&sample_guide);
  focus_guide_channel(1);
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_LEFT);
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "29l-guide-left-to-channel");
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_RED);
  capture(display, directory, "29m-guide-red-past");
  press(UI_KEY_LEFT, 1);
  capture(display, directory, "29a-guide-past");
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "29b-guide-past-detail");
  expect(text_shown(lv_screen_active(), "Find on ABC iview"),
    "catch-up: a past programme names its catch-up site");
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "29t-guide-catch-up");
  expect(ui_guide_catch_up_showing() &&
    text_contains_shown(lv_screen_active(), "Scan the code with a phone camera."),
    "catch-up: OK shows the code");
  ui_handle_key(UI_KEY_BACK);
  expect(!ui_guide_catch_up_showing() && ui_guide_details_open(),
    "catch-up: Back returns to the programme details");
  ui_guide_catch_up_show(lv_screen_active(), "SBS World Movies",
    "The Extraordinary Voyages Of The Little Boat That Sailed Around The Whole Wide World Twice");
  capture(display, directory, "29ta-guide-catch-up-long");
  expect(text_contains_shown(lv_screen_active(), "Demand"),
    "catch-up: a long title keeps the site's name");
  ui_guide_catch_up_show(lv_screen_active(), "SBS ONE",
    "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9"
    "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9"
    "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9");
  capture(display, directory, "29tb-guide-catch-up-largest-code");
  ui_handle_key(UI_KEY_MENU);
  expect(!ui_guide_catch_up_showing(), "catch-up: Menu closes the code");
  ui_handle_key(UI_KEY_DOWN);
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_RED);
  press(UI_KEY_LEFT, 1);
  ui_handle_key(UI_KEY_OK);
  ui_handle_key(UI_KEY_BACK);
  ui_handle_key(UI_KEY_GUIDE);
  capture(display, directory, "29c-guide-past-back-to-now");
  ui_handle_key(UI_KEY_DOWN);
  ui_handle_key(UI_KEY_RED);
  press(UI_KEY_LEFT, 2);
  capture(display, directory, "29f-guide-past-before-first-programme");
  ui_handle_key(UI_KEY_GUIDE);
  ui_handle_key(UI_KEY_UP);
  press(UI_KEY_RED, 2);
  capture(display, directory, "29n-guide-red-exit-past");
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "29na-guide-red-exit-past-left-to-channel");
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_RED);
  press(UI_KEY_LEFT, 3);
  ui_handle_key(UI_KEY_EXIT);
  capture(display, directory, "29o-guide-exit-key-now");
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "29oa-guide-exit-key-left-to-channel");
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_RED);
  ui_handle_key(UI_KEY_GUIDE);
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "29ob-guide-key-now-left-to-channel");
  ui_handle_key(UI_KEY_RIGHT);
  press(UI_KEY_DOWN, 2);
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "29oc-guide-left-onto-started-programme");
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "29od-guide-started-programme-left-to-channel");
  ui_handle_key(UI_KEY_RIGHT);
  press(UI_KEY_RIGHT, 4);
  capture(display, directory, "29oe-guide-later-window");
  press(UI_KEY_LEFT, 3);
  capture(display, directory, "29of-guide-later-back-to-started-programme");
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "29og-guide-later-left-to-channel");
  ui_handle_key(UI_KEY_RIGHT);
  press(UI_KEY_UP, 2);
  press(UI_KEY_RIGHT, 4);
  press(UI_KEY_LEFT, 3);
  capture(display, directory, "29oh-guide-later-window-above-sliver");
  ui_handle_key(UI_KEY_DOWN);
  capture(display, directory, "29oi-guide-later-window-sliver-row");
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "29oj-guide-left-past-sliver");
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "29ok-guide-left-past-sliver-to-channel");
  ui_handle_key(UI_KEY_RIGHT);
  press(UI_KEY_UP, 1);
  ui_set_guide(sample_guide_without_aired());
  ui_handle_key(UI_KEY_RED);
  capture_after(display, directory, "29d-guide-red-no-history", 100);
  press(UI_KEY_LEFT, 2);
  capture(display, directory, "29e-guide-no-history-rail");
  ui_set_guide(&sample_guide);
  focus_guide_channel(4);
}

static void focus_guide_channel(int row) {
  ui_handle_key(UI_KEY_BACK);
  ui_handle_key(UI_KEY_GUIDE);
  press(UI_KEY_CHANNEL_UP, 4);
  press(UI_KEY_DOWN, row);
}

static void capture_guide_recording(lv_display_t *display, const char *directory) {
  const struct ui_guide_mark long_title[] = {
    {sample_event_id(31, "NITV News: Summer Yarns"), UI_GUIDE_RECORDING, 0},
  };
  ui_set_guide_marks(long_title, 1);
  ui_handle_key(UI_KEY_RECORD);
  capture(display, directory, "25a-guide-long-title-confirm");
  ui_handle_key(UI_KEY_BACK);
  const struct ui_guide_mark marks[] = {
    {sample_event_id(7, "Test Cricket"), UI_GUIDE_RECORDING, 0},
  };
  ui_set_guide_marks(marks, (int)(sizeof marks / sizeof marks[0]));
  focus_guide_channel(3);
  capture(display, directory, "26a-guide-recording-now");
  const struct ui_guide_mark mixed[] = {
    {sample_event_id(7, "Test Cricket"), UI_GUIDE_RECORDING, 0},
    {sample_event_id(2, "Austin"), UI_GUIDE_SCHEDULED, 1},
    {sample_event_id(9, "Budget Battlers"), UI_GUIDE_SCHEDULED, 0},
  };
  ui_set_guide_marks(mixed, (int)(sizeof mixed / sizeof mixed[0]));
  press(UI_KEY_UP, 1);
  capture(display, directory, "26aa-guide-recording-now-not-focused");
  press(UI_KEY_DOWN, 1);
  ui_set_guide_marks(marks, (int)(sizeof marks / sizeof marks[0]));
  ui_handle_key(UI_KEY_RECORD);
  capture(display, directory, "26b-guide-record-key-confirm");
  ui_handle_key(UI_KEY_BACK);
  capture(display, directory, "26c-guide-kept-recording");
  ui_set_guide_marks(marks, (int)(sizeof marks / sizeof marks[0]));
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "26d-guide-detail-recording");
  press(UI_KEY_RIGHT, 1);
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "26e-guide-stop-pill-confirm");
  ui_handle_key(UI_KEY_DOWN);
  capture(display, directory, "26f-guide-stop-focused");
  ui_handle_key(UI_KEY_OK);
  ui_show_message("Recording stopped");
  capture_after(display, directory, "26g-guide-stopped", 100);
}

static void capture_guide_messages(lv_display_t *display, const char *directory) {
  static const char *const messages[] = {
    "Recording scheduled",
    "Series recording set up",
    "This series is already set up",
    "Recording stopped",
    "Recording cancelled",
    "Series recording cancelled",
    "The recorder is not ready yet",
    "The recording could not be scheduled",
    "The series could not be set up",
    "The recording could not be changed",
    "That recording is no longer scheduled",
    "That series is no longer scheduled",
    "That programme is no longer in the guide",
    "That programme has finished",
    "This will be set up once the guide has updated",
    "This will change once the guide has updated",
    "Remote setup cancelled. Your old buttons still work, and you can set them up again later",
  };
  focus_guide_channel(1);
  ui_handle_key(UI_KEY_OK);
  for (size_t i = 0; i < sizeof messages / sizeof messages[0]; i++) {
    char name[64];
    snprintf(name, sizeof name, "27%c-guide-message", (char)('a' + i));
    ui_show_message(messages[i]);
    capture_after(display, directory, name, 100);
  }
  ui_show_volume(45, 0);
  ui_show_message("That series is no longer scheduled");
  capture_after(display, directory, "27z-guide-message-with-volume", 100);
}

static struct ui_channel filter_channels[] = {
  {1, "10", "Now: 10 News", "", "", UI_DEFINITION_SD, AIRING(42, 60)},
  {2, "ABC TV", "Now: ABC News at Seven", "", "", UI_DEFINITION_SD, AIRING(12, 30)},
  {3, "SBS ONE", "Now: SBS World News", "", "", UI_DEFINITION_SD, AIRING(42, 60)},
  {7, "7 Sydney", "Now: Home and Away", "", "", UI_DEFINITION_SD, AIRING(12, 30)},
  {9, "9HD Sydney", "Now: A Current Affair", "", "", UI_DEFINITION_HD, AIRING(12, 30)},
  {10, "10 HD", "Now: The Project", "", "", UI_DEFINITION_HD, AIRING(42, 60)},
  {11, "10 comedy", "Now: The Big Bang Theory", "", "", UI_DEFINITION_SD, AIRING(5, 30)},
  {20, "ABCTV HD", "Now: ABC News at Seven", "", "", UI_DEFINITION_HD, AIRING(12, 30)},
  {22, "ABC Kids/ABC Family", "Now: Bluey", "", "", UI_DEFINITION_SD, AIRING(2, 7)},
  {30, "SBS ONE HD", "Now: SBS World News", "", "", UI_DEFINITION_HD, AIRING(42, 60)},
  {31, "SBS2", "Now: NITV News", "", "", UI_DEFINITION_SD, AIRING(12, 30)},
  {72, "7two Sydney", "Now: Escape to the Country", "", "", UI_DEFINITION_SD, NOT_AIRING},
  {74, "7mate Sydney", "Now: Pawn Stars", "", "", UI_DEFINITION_SD, AIRING(27, 30)},
  {92, "9GemHD Sydney", "Now: Midsomer Murders", "", "", UI_DEFINITION_HD, AIRING(72, 120)},
};
#define FILTER_CHANNELS ((int)(sizeof filter_channels / sizeof filter_channels[0]))

static void capture_channel_filter(lv_display_t *display, const char *directory) {
  press(UI_KEY_BACK, 1);
  press(UI_KEY_MENU, 1);
  ui_set_channels(filter_channels, FILTER_CHANNELS);
  ui_set_channel_filter(UI_CHANNEL_FILTER_HD);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "26-live-hd-only");
  ui_set_channel_filter(UI_CHANNEL_FILTER_SD);
  capture(display, directory, "26a-live-sd-only-refocused");
  ui_set_channel_filter(UI_CHANNEL_FILTER_HD);
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  press(UI_KEY_CHANNEL_UP, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  capture(display, directory, "26b-zap-hd-only");
  press(UI_KEY_DIGIT_7, 1);
  press(UI_KEY_DIGIT_2, 1);
  capture_after(display, directory, "26c-number-typed", 100);
  capture_after(display, directory, "26d-number-tuning", 1500);
  ui_player_update(UI_PLAYER_PLAYING, "");
  capture(display, directory, "26e-number-hidden-channel");
  press(UI_KEY_GUIDE, 1);
  capture(display, directory, "27-guide-hd-only");
  ui_set_channel_filter(UI_CHANNEL_FILTER_SD);
  capture(display, directory, "27a-guide-sd-only-refocused");
  for (int i = 0; i < FILTER_CHANNELS; i++) filter_channels[i].definition = UI_DEFINITION_HD;
  ui_set_channels(filter_channels, FILTER_CHANNELS);
  capture(display, directory, "27b-guide-no-sd");
  press(UI_KEY_MENU, 1);
  capture(display, directory, "26f-live-no-sd");
  ui_set_channel_filter(UI_CHANNEL_FILTER_ALL);
}

static void check_search_web_address(lv_display_t *display, const char *directory);static void fill_from_phone(const char *text, int submit);
static int saved_favourites_only = -1;

static int last_host_rank(void) {
  int last = 0;
  for (int i = 0; i < FILTER_CHANNELS; i++) {
    if (filter_channels[i].favourite > last) last = filter_channels[i].favourite;
  }
  return last;
}

static void set_host_favourite(int number, int favourite) {
  const int rank = favourite ? last_host_rank() + 1 : 0;
  for (int i = 0; i < FILTER_CHANNELS; i++) {
    if (filter_channels[i].number != number) continue;
    if (!favourite || !filter_channels[i].favourite) filter_channels[i].favourite = rank;
  }
  ui_set_channels(filter_channels, FILTER_CHANNELS);
}

static void set_host_favourite_order(const int *numbers, int count) {
  for (int i = 0; i < FILTER_CHANNELS; i++) {
    for (int at = 0; at < count; at++) {
      if (filter_channels[i].number == numbers[at]) filter_channels[i].favourite = at + 1;
    }
  }
  ui_set_channels(filter_channels, FILTER_CHANNELS);
}

static int host_rank(int number) {
  for (int i = 0; i < FILTER_CHANNELS; i++) {
    if (filter_channels[i].number == number) return filter_channels[i].favourite;
  }
  return 0;
}

static int host_order_is(const int *numbers, int count) {
  int same = last_host_rank() == count;
  for (int at = 0; at < count; at++) same &= host_rank(numbers[at]) == at + 1;
  return same;
}

static void clear_host_favourites(void) {
  for (int i = 0; i < FILTER_CHANNELS; i++) filter_channels[i].favourite = 0;
  ui_set_channels(filter_channels, FILTER_CHANNELS);
}

static lv_obj_t *find_label(lv_obj_t *object, const char *text) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return NULL;
  if (lv_obj_check_type(object, &lv_label_class) && !strcmp(lv_label_get_text(object), text)) {
    return object;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    lv_obj_t *found = find_label(lv_obj_get_child(object, i), text);
    if (found) return found;
  }
  return NULL;
}

static int label_top(const char *text) {
  lv_obj_t *label = find_label(lv_screen_active(), text);
  if (!label) return -1;
  lv_area_t area;
  lv_obj_get_coords(label, &area);
  return area.y1;
}

static void expect_rail_stack(const char *page) {
  settle(lv_display_get_default());
  const int stop = label_top("Stop TV");
  const int favourites = label_top("All channels");
  const int help = label_top("Help");
  char check[96];
  snprintf(check, sizeof check, "%s rail: Stop TV, then All channels, then Help", page);
  expect(stop >= 0 && favourites > stop && help > favourites, check);
}

static void set_host_favourites(const int *numbers, int count, int favourite) {
  for (int i = 0; i < count; i++) set_host_favourite(numbers[i], favourite);
}

static void capture_favourites(lv_display_t *display, const char *directory) {
  static const int favourites[] = {2, 7, 9, 10, 30};
  const int favourite_count = (int)(sizeof favourites / sizeof favourites[0]);
  ui_set_favourite_handler(set_host_favourite);
  ui_set_channel_filter(UI_CHANNEL_FILTER_ALL);
  if (ui_live_behind_menu()) press(UI_KEY_STOP, 1);
  set_host_favourites(favourites, favourite_count, 1);
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 5);
  expect(text_shown(lv_screen_active(), "Favourites"), "favourites: Yellow hint on Live TV");
  capture(display, directory, "fav-01-live-all");
  ui_handle_key(UI_KEY_BLUE);
  expect(text_shown(lv_screen_active(), "Show favourites only, or all"),
    "favourites: Help shows the Yellow line");
  ui_handle_key(UI_KEY_OK);
  press(UI_KEY_INFO, 1);
  expect(!text_shown(lv_screen_active(), "Favourites"), "favourites: no hint over Live TV details");
  capture(display, directory, "fav-01b-live-details-no-hint");
  press(UI_KEY_YELLOW, 1);
  expect(!ui_extra_time_showing(), "favourites: Yellow over details opens nothing");
  press(UI_KEY_BACK, 1);
  expect(text_shown(lv_screen_active(), "SBS ONE"), "favourites: Yellow ignored over details");
  press(UI_KEY_YELLOW, 1);
  expect(!text_shown(lv_screen_active(), "SBS ONE"), "favourites: Yellow hides SBS ONE");
  expect(saved_favourites_only == 1, "favourites: Yellow saves the filter");
  capture(display, directory, "fav-02-live-favourites");
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  press(UI_KEY_CHANNEL_UP, 1);
  expect(ui_watched_channel_number() == 30, "favourites: channel up skips to the next favourite");
  press(UI_KEY_MENU, 1);
  expect_rail_stack("Live TV");
  capture(display, directory, "fav-03-live-favourites-stop-tv");
  press(UI_KEY_GUIDE, 1);
  expect_rail_stack("Guide");
  capture(display, directory, "fav-04-guide-favourites-stop-tv");
  press(UI_KEY_STOP, 1);
  expect(!ui_channel_number_shown(99), "favourites: the filtered Guide hides unknown channels");
  press(UI_KEY_OK, 1);
  expect(!text_shown(lv_screen_active(), "All channels"), "favourites: no hint over Guide details");
  press(UI_KEY_YELLOW, 1);
  ui_guide_close_details();
  expect(!ui_channel_number_shown(3), "favourites: Yellow ignored over Guide details");
  press(UI_KEY_YELLOW, 1);
  expect(ui_channel_number_shown(3), "favourites: Yellow in the Guide shows all");
  expect(!ui_search_showing(), "search: Yellow in the Guide leaves Search shut");
  capture(display, directory, "fav-05-guide-all");
  press(UI_KEY_YELLOW, 1);
  capture(display, directory, "fav-06-guide-favourites");
  ui_handle_key(UI_KEY_BLUE);
  capture_after(display, directory, "fav-06h-help-guide", 0);
  ui_handle_key(UI_KEY_OK);
  open_settings_group(SETTINGS_CHANNELS);
  capture(display, directory, "fav-07-settings-channels");
  open_settings_row(ROW_FAVOURITES, "Favourite channels");
  press(UI_KEY_DOWN, 3);
  expect(text_shown(lv_screen_active(), "5 selected"), "favourites: tally reads 5 selected");
  capture(display, directory, "fav-08-settings-favourites");
  press(UI_KEY_DOWN, FILTER_CHANNELS);
  capture(display, directory, "fav-08b-settings-favourites-last");
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_YELLOW, 1);
  expect(text_shown(lv_screen_active(), "SBS ONE"), "favourites: Yellow back to all channels");
  set_host_favourites(favourites, favourite_count, 0);
  expect(text_shown(lv_screen_active(), "Choose favourites"),
    "favourites: the Yellow hint offers Choose favourites with none");
  capture(display, directory, "fav-09-live-no-favourites");
  ui_handle_key(UI_KEY_BLUE);
  expect(!text_shown(lv_screen_active(), "Show favourites only, or all") &&
    text_shown(lv_screen_active(), "Choose favourites"),
    "favourites: Help offers Choose favourites with none");
  capture_after(display, directory, "fav-10-help-no-favourites", 0);
  ui_handle_key(UI_KEY_OK);
  press(UI_KEY_YELLOW, 1);
  expect_page_title("Favourite channels");
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  set_host_favourite(7, 1);
  expect(text_shown(lv_screen_active(), "SBS ONE"), "favourites: Yellow with none opens the page");
  press(UI_KEY_YELLOW, 1);
  expect(!text_shown(lv_screen_active(), "SBS ONE"), "favourites: filtered to the one favourite");
  ui_toggle_favourite(7);
  expect(text_shown(lv_screen_active(), "SBS ONE"), "favourites: removing the last one shows all");
  expect(saved_favourites_only == 0, "favourites: removing the last one saves the filter off");
  open_settings_group(SETTINGS_CHANNELS);
  focus_settings_row(ROW_SHOWN_CHANNELS);
  press(UI_KEY_OK, 1);
  expect_page_title("Channels");
  capture(display, directory, "fav-11-settings-show-dimmed");
  ui_set_favourite_handler(NULL);
}

static void check_lift_cancels(const int *dropped);
static void capture_long_names(lv_display_t *display, const char *directory);

static void capture_order_columns(lv_display_t *display, const char *directory) {
  static const int dropped[] = {9, 2, 3, 30, 7, 10};
  open_settings_group(SETTINGS_CHANNELS);
  open_settings_row(ROW_FAVOURITES, "Favourite channels");
  settings_to_first_row();
  press(UI_KEY_DOWN, 2);
  expect(!text_shown(lv_screen_active(), "Move"), "order: no Move hint in All channels");
  capture(display, directory, "ord-c1-rest");
  press(UI_KEY_OK, 1);
  expect(host_rank(3) == 6, "order: OK adds SBS ONE to the end");
  press(UI_KEY_OK, 1);
  expect(!host_rank(3), "order: focus stays on SBS ONE after OK");
  press(UI_KEY_OK, 1);
  capture(display, directory, "ord-c2-added");
  press(UI_KEY_RIGHT, 1);
  expect(text_shown(lv_screen_active(), "Remove"), "order: Remove hint in Your favourites");
  capture(display, directory, "ord-c3-favourites-column");
  press(UI_KEY_DOWN, 5);
  press(UI_KEY_YELLOW, 1);
  expect(ui_favourite_lifted() == 3, "order: the move key lifts SBS ONE");
  expect(text_shown(lv_screen_active(), "Drop"), "order: a lifted row shows Drop");
  capture(display, directory, "ord-c4-lifted");
  press(UI_KEY_UP, 1);
  capture(display, directory, "ord-c5-moving");
  press(UI_KEY_UP, 2);
  press(UI_KEY_OK, 1);
  expect(host_order_is(dropped, 6), "order: OK drops SBS ONE third");
  capture(display, directory, "ord-c6-dropped");
  check_lift_cancels(dropped);
  press(UI_KEY_RED, 1);
  expect(!host_rank(3), "order: Red removes SBS ONE");
  capture_long_names(display, directory);
  press(UI_KEY_BACK, 1);
}

static void check_lift_cancels(const int *dropped) {
  press(UI_KEY_OK, 1);
  expect(ui_favourite_lifted() == 3, "order: OK lifts with no colour keys");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_BACK, 1);
  expect(ui_favourite_lifted() < 0 && host_order_is(dropped, 6), "order: Back cancels the move");
  expect_page_title("Favourite channels");
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 1);
  ui_set_channels(filter_channels, FILTER_CHANNELS);
  expect(ui_favourite_lifted() == 3, "order: a channel refresh keeps the lift");
  press(UI_KEY_MENU, 1);
  expect(ui_favourite_lifted() < 0, "order: Menu cancels the lift");
  expect(host_order_is(dropped, 6), "order: Menu leaves the order as it was");
  open_settings_group(SETTINGS_CHANNELS);
  open_settings_row(ROW_FAVOURITES, "Favourite channels");
  press(UI_KEY_RIGHT, 1);
}

static void capture_long_names(lv_display_t *display, const char *directory) {
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_DOWN, 6);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 5);
  press(UI_KEY_OK, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 6);
  capture(display, directory, "ord-c7-long-names");
  ui_toggle_favourite(22);
  ui_toggle_favourite(92);
}

static void capture_order_live(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_YELLOW, 1);
  press(UI_KEY_REWIND, 1);
  capture(display, directory, "ord-d1-live-favourites");
  press(UI_KEY_DOWN, 4);
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  expect(ui_watched_channel_number() == 10, "order: the last favourite plays");
  press(UI_KEY_CHANNEL_UP, 1);
  expect(ui_watched_channel_number() == 9, "order: channel up wraps to the first favourite");
  press(UI_KEY_CHANNEL_DOWN, 1);
  expect(ui_watched_channel_number() == 10, "order: channel down wraps to the last favourite");
  press(UI_KEY_STOP, 1);
  press(UI_KEY_GUIDE, 1);
  capture(display, directory, "ord-d2-guide-favourites");
  press(UI_KEY_YELLOW, 1);
}

static void capture_order_one_favourite(lv_display_t *display, const char *directory) {
  clear_host_favourites();
  set_host_favourite(7, 1);
  open_settings_group(SETTINGS_CHANNELS);
  open_settings_row(ROW_FAVOURITES, "Favourite channels");
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_YELLOW, 1);
  expect(!text_shown(lv_screen_active(), "Move"), "order: no Move hint with one favourite");
  expect(ui_favourite_lifted() < 0, "order: the move key does nothing with one");
  capture(display, directory, "ord-c8-one-favourite");
  press(UI_KEY_BACK, 1);
}

static void capture_favourite_order(lv_display_t *display, const char *directory) {
  static const int seeded[] = {9, 2, 30, 7, 10};
  ui_set_favourite_handler(set_host_favourite);
  ui_set_favourite_order_handler(set_host_favourite_order);
  clear_host_favourites();
  for (int i = 0; i < 5; i++) set_host_favourite(seeded[i], 1);
  capture_order_columns(display, directory);
  capture_order_live(display, directory);
  capture_order_one_favourite(display, directory);
  clear_host_favourites();
  ui_choose_favourites_only(0, 0);
  ui_set_favourite_handler(NULL);
  ui_set_favourite_order_handler(NULL);
}


#define SAMPLE_TEN_NOW "Now: The Project with the full panel, a special guest and the week in review"
#define SAMPLE_TEN_NEXT "Next: Gogglebox Australia, the best of the couch from the whole season"

static void expect(int passed, const char *check) {
  if (passed) return;
  fprintf(stderr, "FAIL: %s\n", check);
  failures++;
}

static void count_subtitle_toggle(int enabled) {
  (void)enabled;
  subtitle_toggles++;
}

static void note_audio_track(int index) {
  chosen_audio_track = index;
}

static void note_subtitle_track(int id) {
  chosen_subtitle_track = id;
}

static void note_subtitle_style(const struct ui_subtitle_style *style) {
  saved_subtitle_background = style->background;
}

static void capture_caption_styles(lv_display_t *display, const char *directory) {
  static const char *const names[UI_SUBTITLE_BACKGROUND_COUNT] = {
    [UI_SUBTITLE_BOX] = "1-box",
    [UI_SUBTITLE_ROUNDED_BOX] = "2-rounded-box",
    [UI_SUBTITLE_SEE_THROUGH] = "3-see-through",
    [UI_SUBTITLE_ROUNDED_SEE_THROUGH] = "4-rounded-see-through",
    [UI_SUBTITLE_OUTLINE] = "5-outline",
  };
  ui_show_caption("every time you get up there\nin front of a crowd");
  for (int background = 0; background < UI_SUBTITLE_BACKGROUND_COUNT; background++) {
    for (int size = 0; size < UI_SUBTITLE_SIZE_COUNT; size++) {
      const struct ui_subtitle_style style = {size, UI_SUBTITLE_WHITE, background};
      char name[64];
      snprintf(name, sizeof name, "30b-caption-%s%s", names[background],
        size == UI_SUBTITLE_LARGE ? "-large" : "");
      ui_set_subtitle_style(&style);
      capture(display, directory, name);
    }
  }
  const struct ui_subtitle_style yellow_outline = {
    UI_SUBTITLE_STANDARD, UI_SUBTITLE_YELLOW, UI_SUBTITLE_OUTLINE,
  };
  ui_set_subtitle_style(&yellow_outline);
  capture(display, directory, "30b-caption-outline-yellow");
  const struct ui_subtitle_style standard_box = {0, 0, 0};
  ui_set_subtitle_style(&standard_box);
}

static void set_subtitle_handlers(void) {
  const struct ui_subtitle_handlers subtitle_handlers = {
    note_audio_track, count_subtitle_toggle, NULL, note_subtitle_style, note_subtitle_track,
  };
  ui_set_subtitle_handlers(&subtitle_handlers);
}

static void capture_subtitles(lv_display_t *display, const char *directory) {
  static const struct ui_channel channels[] = {
    {2, "ABC TV", "Now: Take 5 with Zan Rowe", "Next: Gardening Australia", "",
      UI_DEFINITION_SD, AIRING(12, 30)},
  };
  const struct ui_audio_choices choices = {2, 0, 1, {"English", "English, audio description"}, 1};
  ui_set_channel_filter(UI_CHANNEL_FILTER_ALL);
  ui_set_channels(channels, 1);
  ui_set_subtitle_settings(1, 0);
  press(UI_KEY_DIGIT_2, 1);
  capture_after(display, directory, "30-tuning-abc", 1600);
  ui_player_set_audio_choices(&choices);
  ui_player_update(UI_PLAYER_PLAYING, "");
  ui_show_caption("every time you get up there\nin front of a crowd");
  capture_after(display, directory, "30a-caption", 6000);
  ui_show_caption("to try and make them\nlaugh?");
  capture(display, directory, "30b-caption-no-runt");
  capture_caption_styles(display, directory);
  ui_show_caption("You need to really\ngee yourself up into that state,");
  press(UI_KEY_OK, 1);
  capture(display, directory, "30c-caption-above-banner");
  const int toggles_before_sheet = subtitle_toggles;
  press(UI_KEY_YELLOW, 1);
  capture(display, directory, "30d-audio-subtitles-sheet");
  expect(subtitle_toggles == toggles_before_sheet, "Yellow with two audio tracks opens the sheet");
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_OK, 1);
  capture(display, directory, "30e-sheet-description-chosen");
  expect(chosen_audio_track == 1, "the sheet chooses the audio description track");
  press(UI_KEY_BACK, 1);
  subtitle_toggles = 0;
  press(UI_KEY_TEXT, 1);
  capture(display, directory, "30f-subtitles-off-message");
  press(UI_KEY_TEXT, 1);
  capture(display, directory, "30g-subtitles-on-message");
  subtitle_toggles = 0;
  capture_help(display, directory, "30h-help-live-text");
  const struct ui_audio_choices subtitles_only = {1, 0, 1, {"English"}, 1};
  ui_player_set_audio_choices(&subtitles_only);
  press(UI_KEY_OK, 1);
  capture(display, directory, "30j-banner-subtitles-only");
  press(UI_KEY_YELLOW, 1);
  capture(display, directory, "30k-yellow-subtitles-off");
  expect(subtitle_toggles == 1 && !ui_captions_wanted(), "Yellow with one track turns subtitles off");
  press(UI_KEY_YELLOW, 1);
  capture(display, directory, "30l-yellow-subtitles-on");
  expect(subtitle_toggles == 2 && ui_captions_wanted(), "Yellow with one track turns subtitles on");
  const struct ui_audio_choices none = {1, 0, 0, {"English"}, 1};
  ui_player_set_audio_choices(&none);
  press(UI_KEY_TEXT, 1);
  capture(display, directory, "30i-no-subtitles-message");
  press(UI_KEY_BACK, 1);
}

static void capture_live_recording(lv_display_t *display, const char *directory) {
  static const struct ui_channel channels[] = {
    {2, "ABC TV", "Now: ABC News at Seven", "Next: Gardening Australia", "",
      UI_DEFINITION_SD, AIRING(12, 30)},
    {3, "SBS", "Now: SBS World News", "Next: Mastermind Australia", "",
      UI_DEFINITION_SD, AIRING(42, 60)},
    {9, "9HD Sydney", "Now: A Current Affair", "Next: The Block", "",
      UI_DEFINITION_HD, AIRING(12, 30)},
    {10, "10 HD", "Now: Gogglebox Australia", "Next: The Project with the full panel", "",
      UI_DEFINITION_HD, RECORDING_AIRING(24, 60)},
    {22, "ABC Kids/ABC TV Plus", "Now: Bluey", "Next: Peppa Pig", "",
      UI_DEFINITION_SD, AIRING(2, 7)},
  };
  const struct ui_audio_choices subtitles = {1, 0, 1, {"English"}, 1};
  const struct ui_audio_choices no_subtitles = {1, 0, 0, {"English"}, 1};
  ui_set_channel_filter(UI_CHANNEL_FILTER_ALL);
  ui_set_channels(channels, (int)(sizeof channels / sizeof channels[0]));
  ui_show_home();
  if (ui_watching() || ui_live_behind_menu()) press(UI_KEY_STOP, 1);
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_REWIND, 10);
  capture(display, directory, "61a-live-recording-not-focused");
  press(UI_KEY_DOWN, 3);
  capture(display, directory, "61b-live-recording-focused");
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  ui_player_set_audio_choices(&no_subtitles);
  press(UI_KEY_OK, 1);
  capture(display, directory, "61c-banner-recording");
  ui_player_set_audio_choices(&subtitles);
  press(UI_KEY_OK, 1);
  capture(display, directory, "61d-banner-recording-subtitles");
  const struct ui_timeshift behind = {1, 1, 0, 1, 125, 600, 0, 0};
  ui_player_set_timeshift(&behind);
  capture(display, directory, "61e-banner-recording-behind");
  const struct ui_timeshift live = {1, 0, 0, 1, 0, 0, 0, 0};
  ui_player_set_timeshift(&live);
  ui_player_set_audio_choices(&no_subtitles);
  press(UI_KEY_STOP, 1);
}

static void apply_docs_logos(void);

static void load_samples(void) {
  static const struct ui_channel channels[] = {
    {2, "ABC TV", "Now: ABC News at Seven", "Next: Gardening Australia", "",
      UI_DEFINITION_SD, AIRING(12, 30)},
    {3, "SBS", "Now: SBS World News", "Next: Mastermind Australia", "",
      UI_DEFINITION_SD, AIRING(42, 60)},
    {7, "7 Sydney", "Now: Home and Away", "Next: The Chase Australia", "",
      UI_DEFINITION_SD, AIRING(12, 30)},
    {9, "9HD Sydney", "Now: A Current Affair", "Next: The Block", "",
      UI_DEFINITION_HD, AIRING(12, 30)},
    {10, "10 HD", SAMPLE_TEN_NOW, SAMPLE_TEN_NEXT, "", UI_DEFINITION_HD, AIRING(42, 60)},
    {20, "ABC HD", "Now: ABC News at Seven", "Next: Gardening Australia", "",
      UI_DEFINITION_HD, AIRING(12, 30)},
    {22, "ABC Kids/ABC TV Plus", "Now: Bluey", "Next: Peppa Pig", "",
      UI_DEFINITION_SD, AIRING(2, 7)},
    {30, "SBS HD", "Now: SBS World News", "Next: Mastermind Australia", "",
      UI_DEFINITION_HD, AIRING(42, 60)},
    {72, "7two", "Now: Escape to the Country", "", "", UI_DEFINITION_SD, NOT_AIRING},
  };
  ui_set_channels(channels, (int)(sizeof channels / sizeof channels[0]));
  load_sample_recordings();
  load_sample_schedule();
  const struct ui_status status = sample_status();
  ui_update(&status);
  load_guide_samples();
  apply_docs_logos();
}

static void set_wifi_samples(int scanning) {
  static const struct ui_wifi_network networks[] = {
    {"Magrathea", "5GHz", 4, 1, 0},
    {"Heart of Gold", "2.4GHz", 4, 1, 1},
    {"Zaphod Beeblebrox", "5GHz", 3, 1, 1},
    {"Vogon Constructor Fleet Guest Network", "2.4GHz", 2, 1, 0},
    {"Milliways", "2.4GHz", 2, 0, 0},
    {"Betelgeuse Five", "5GHz", 1, 1, 0},
    {"Ford's iPhone", "2.4GHz", 3, 1, 0},
  };
  ui_set_wifi_networks(networks, (int)(sizeof networks / sizeof networks[0]), scanning);
}

static void ignore_scan(void) {
}

static void ignore_join(const char *ssid, const char *password) {
  (void)ssid;
  (void)password;
}

static void ignore_clock(int enabled) {
  (void)enabled;
}

static void ignore_remote(void) {
}

static void note_favourites_only(int radio, int enabled) {
  if (!radio) saved_favourites_only = enabled;
}

static void ignore_tv_control(int enabled) {
  (void)enabled;
}

static void ignore_channel_filter(enum ui_channel_filter filter) {
  (void)filter;
}

static void ignore_online_info(int enabled) {
  (void)enabled;
}

static void capture_long_entry(lv_display_t *display, const char *directory) {
  focus_settings_group(SETTINGS_NETWORK);
  press(UI_KEY_OK, 2);
  set_wifi_samples(0);
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 1);
  capture(display, directory, "08t-keyboard-shift");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 1);
  capture(display, directory, "08u-keyboard-caps");
  for (int i = 0; i < 70; i++) press((enum ui_key)(UI_KEY_DIGIT_0 + i % 10), 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 4);
  press(UI_KEY_OK, 1);
  capture(display, directory, "08v-keyboard-full-shown");
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "08w-joining-long-name");
  press(UI_KEY_BACK, 4);
  press(UI_KEY_LEFT, 1);
}

static enum ui_resolution tried_resolution = UI_RESOLUTION_COUNT;
static int resolution_answer = -1;

static void try_resolution(enum ui_resolution resolution) {
  tried_resolution = resolution;
  ui_resolution_confirm_show("720p", 15);
}

static void answer_resolution(int keep) {
  resolution_answer = keep;
  if (keep) ui_set_resolution(tried_resolution, "");
}

#include "picture-checks.h"
#include "web-text-checks.h"

static void capture_resolution(lv_display_t *display, const char *directory) {
  ui_set_resolution(UI_RESOLUTION_AUTOMATIC, "1080p");
  ui_handle_key(UI_KEY_BACK);
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  open_settings_row(ROW_PICTURE, "Picture");
  focus_settings_row(ROW_RESOLUTION);
  capture(display, directory, "08rb-settings-resolution-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Resolution");
  capture(display, directory, "08rc-resolution-page");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(tried_resolution == UI_RESOLUTION_1080P, "OK on 1080p tries 1080p");
  capture(display, directory, "08rd-resolution-confirm");
  ui_resolution_confirm_show("720p", 1);
  capture(display, directory, "08re-resolution-confirm-last-second");
  press(UI_KEY_OK, 1);
  expect(resolution_answer == 0, "OK on the first focus reverts");
  expect(!ui_resolution_confirm_showing(), "Answering hides the confirm");
  press(UI_KEY_OK, 1);
  press(UI_KEY_LEFT, 1);
  capture(display, directory, "08rf-resolution-keep-focused");
  press(UI_KEY_OK, 1);
  expect(resolution_answer == 1, "Keep keeps the resolution");
  capture(display, directory, "08rg-resolution-kept");
  press(UI_KEY_BACK, 1);
  check_picture_pages(display, directory);
  press(UI_KEY_BACK, 1);
}

static int away_choice = -1;
static int away_sign_outs;

static void note_away(int enabled) {
  away_choice = enabled;
}

static void note_sign_out(void) {
  away_sign_outs++;
}

static char removed_computer[17];

static void note_computer_removed(const char *id) {
  snprintf(removed_computer, sizeof removed_computer, "%s", id);
}

static void capture_computers(lv_display_t *display, const char *directory) {
  const struct ui_computer listed[] = {
    {"a1b2c3d4e5f6a7b8", "freetvbox-00-11-22-33-44-55", "Paired when Freetvbox was installed"},
    {"0f1e2d3c4b5a6978", "James's MacBook Air", "192.168.1.31 \xc2\xb7 Paired 17 Dec 2026"},
  };
  ui_set_computers(listed, 2);
  focus_settings_row(ROW_COMPUTERS);
  press(UI_KEY_OK, 1);
  expect_page_title("Paired computers");
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "08caz-paired-computers");
  press(UI_KEY_RED, 1);
  expect_page_title("Remove this computer?");
  capture(display, directory, "08caza-remove-computer");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(!strcmp(removed_computer, "0f1e2d3c4b5a6978"),
    "computers: Remove removes the focused one");
  expect_page_title("Paired computers");
  ui_set_computers(listed, 0);
  capture(display, directory, "08cazb-no-paired-computers");
  press(UI_KEY_BACK, 1);
  focus_settings_row(ROW_WIFI);
}

static int app_login_choice = -1;
static int tuner_sharing_choice = -1;
static int shared_channels_choice = -1;
static int app_login_resets;

static void note_app_login(int enabled) {
  app_login_choice = enabled;
}

static void note_app_login_reset(void) {
  app_login_resets++;
}

static void show_app_login(enum ui_app_login_state state) {
  struct ui_app_login login = {state, "http://192.168.1.23:9981", "apps", "k7m2pq9xvz4hc8ta"};
  ui_set_app_login(&login);
}

static void capture_app_login(lv_display_t *display, const char *directory) {
  show_app_login(UI_APP_LOGIN_OFF);
  focus_settings_row(ROW_APP_LOGIN);
  capture(display, directory, "08cas-settings-app-login-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Let other apps use recordings");
  expect_hint("Back", "Share recordings and live TV");
  capture(display, directory, "08cat-app-login-off");
  expect_text_box(lv_screen_active(), "furey.github.io/freetvbox/freetvarr");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(app_login_choice == 1, "app login: On makes the login");
  capture(display, directory, "08cau-app-login-setting-up");
  show_app_login(UI_APP_LOGIN_ON);
  capture(display, directory, "08cav-app-login-on");
  press(UI_KEY_YELLOW, 1);
  expect(app_login_resets == 1, "app login: yellow makes a new password");
  show_app_login(UI_APP_LOGIN_CHANGED);
  capture(display, directory, "08caw-app-login-changed");
  show_app_login(UI_APP_LOGIN_FAILED);
  capture(display, directory, "08cax-app-login-failed");
  show_app_login(UI_APP_LOGIN_ON);
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect(app_login_choice == 0, "app login: Off removes the login");
  show_app_login(UI_APP_LOGIN_OFF);
  press(UI_KEY_BACK, 1);
  expect_page_title("Share recordings and live TV");
  capture(display, directory, "08cfd-share-recordings-app-login");
}

static void note_tuner_sharing(int enabled) {
  tuner_sharing_choice = enabled;
}

static void note_shared_channels(int count) {
  shared_channels_choice = count;
}

static void show_app_channel(const char *address, const char *channel) {
  struct ui_status status = sample_status();
  status.network.kind = address[0] ? UI_NETWORK_ETHERNET : UI_NETWORK_NONE;
  snprintf(status.network.address, sizeof status.network.address, "%s", address);
  snprintf(status.address, sizeof status.address, "%s", address);
  snprintf(status.outside_app_stream, sizeof status.outside_app_stream, "%s", channel);
  ui_update(&status);
}

static void choose_shared_channels(int from, int count) {
  press(UI_KEY_OK, 1);
  expect_page_title("Channels at the same time");
  expect(ui_settings_row() == from - 1, "shared channels: the page opens on the saved number");
  press(count > from ? UI_KEY_DOWN : UI_KEY_UP, count > from ? count - from : from - count);
  press(UI_KEY_OK, 1);
  expect_page_title("Let Plex and Jellyfin use the tuners");
  expect(shared_channels_choice == count, "shared channels: the chosen number is saved");
  expect(ui_settings_row() == 2, "shared channels: a choice returns to its row");
}

static void capture_shared_channels(lv_display_t *display, const char *directory) {
  ui_set_shared_channels_handler(note_shared_channels);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(ui_settings_row() == 0, "shared channels: the page opens on 1 channel");
  expect_hint("Back", "Let Plex and Jellyfin use the tuners");
  capture(display, directory, "08ctba-shared-channels");
  press(UI_KEY_BACK, 1);
  expect(shared_channels_choice == -1, "shared channels: Back changes nothing");
  choose_shared_channels(1, 4);
  choose_shared_channels(4, 4);
  choose_shared_channels(4, 1);
  choose_shared_channels(1, 1);
  choose_shared_channels(1, 3);
  capture(display, directory, "08ctbb-tuner-sharing-three-channels");
  press(UI_KEY_OK, 1);
  ui_set_tuner_sharing(0);
  expect_page_title("Let Plex and Jellyfin use the tuners");
  tuner_sharing_choice = -1;
  expect(ui_settings_row() == 1, "shared channels: the last row is On after sharing stops");
  press(UI_KEY_DOWN, 2);
  expect(ui_settings_row() == 1, "shared channels: with sharing off, the list has two rows");
  press(UI_KEY_OK, 1);
  expect(tuner_sharing_choice == 1, "shared channels: with sharing off, the last row is On");
  press(UI_KEY_DOWN, 1);
  choose_shared_channels(3, 2);
  press(UI_KEY_UP, 1);
  ui_set_shared_channels_handler(NULL);
}

static void capture_tuner_sharing(lv_display_t *display, const char *directory) {
  ui_set_tuner_sharing_handler(note_tuner_sharing);
  ui_set_tuner_sharing(0);
  show_app_channel("192.168.1.51", "");
  focus_settings_row(ROW_TUNER_SHARING);
  capture(display, directory, "08cta-settings-tuner-sharing-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Let Plex and Jellyfin use the tuners");
  expect_hint("Back", "Share recordings and live TV");
  capture(display, directory, "08ctb-tuner-sharing-off");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(tuner_sharing_choice == 1, "tuner sharing: On lets the apps use the tuners");
  capture(display, directory, "08ctc-tuner-sharing-on");
  capture_shared_channels(display, directory);
  show_app_channel("192.168.1.51", "9HD Sydney, ABC TV");
  capture(display, directory, "08ctd-tuner-sharing-in-use");
  ui_set_shared_channels(4);
  show_app_channel("192.168.1.51", "ABC Entertains HD, SBS World Movies, 10 Peach Comedy, "
    "9HD Sydney");
  capture(display, directory, "08ctda-tuner-sharing-four-in-use");
  ui_set_shared_channels(2);
  show_app_channel("", "");
  capture(display, directory, "08cte-tuner-sharing-no-network");
  show_app_channel("192.168.1.51", "");
  press(UI_KEY_BACK, 1);
  expect_page_title("Share recordings and live TV");
  capture(display, directory, "08ctf-share-recordings-tuner-sharing-on");
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect(tuner_sharing_choice == 0, "tuner sharing: Off stops the apps");
  press(UI_KEY_BACK, 1);
  ui_set_tuner_sharing_handler(NULL);
}

static void show_away(enum ui_away_state state, int percent) {
  struct ui_away away = {state, percent, "https://login.tailscale.com/a/1a2b3c4d5e6f7a",
    "you@example.com", "freetvbox-1a2b"};
  ui_set_away(&away);
}

static void capture_away(lv_display_t *display, const char *directory) {
  show_away(UI_AWAY_OFF, 0);
  focus_settings_row(ROW_AWAY);
  capture(display, directory, "08cah-settings-away-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Away from home");
  expect_hint("Back", "Network");
  capture(display, directory, "08cai-away-off");
  capture_help(display, directory, "08caih-help-away");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(away_choice == 1, "away: On turns it on");
  expect_page_title("Away from home");
  show_away(UI_AWAY_SETTING_UP, 45);
  capture(display, directory, "08caj-away-setting-up");
  show_away(UI_AWAY_SETUP_FAILED, 0);
  capture(display, directory, "08cak-away-setup-failed");
  show_away(UI_AWAY_STARTING, 0);
  capture(display, directory, "08cal-away-starting");
  show_away(UI_AWAY_SIGN_IN, 0);
  expect_page_title("Sign in to Tailscale");
  expect_hint("Back", "Away from home");
  capture(display, directory, "08cam-away-sign-in");
  press(UI_KEY_BACK, 1);
  expect_page_title("Away from home");
  capture(display, directory, "08can-away-waiting-for-sign-in");
  press(UI_KEY_OK, 1);
  expect_page_title("Sign in to Tailscale");
  show_away(UI_AWAY_ON, 0);
  expect_page_title("Away from home");
  expect_hint("Back", "Network");
  capture(display, directory, "08cao-away-on");
  press(UI_KEY_YELLOW, 1);
  expect_page_title("Sign out of Tailscale?");
  capture(display, directory, "08cap-away-sign-out");
  press(UI_KEY_OK, 1);
  expect(away_sign_outs == 0, "away: Cancel keeps the sign-in");
  expect_page_title("Away from home");
  press(UI_KEY_YELLOW, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(away_sign_outs == 1, "away: Sign out signs out");
  expect_page_title("Away from home");
  show_away(UI_AWAY_OFF, 0);
  capture(display, directory, "08caq-away-signed-out");
  press(UI_KEY_BACK, 1);
  expect_page_title("Network");
  capture(display, directory, "08car-settings-network-away");
  focus_settings_row(ROW_WIFI);
}

#include "mcp-checks.h"

static void capture_developer(lv_display_t *display, const char *directory) {
  const struct ui_developer ready_with_keys = {1, 1, 1, 2};
  const struct ui_developer no_maintenance_key = {1, 0, 0, 0};
  const struct ui_developer update_failed = {0, 1, 0, 2};
  const struct ui_developer off = {0, 1, 1, 0};
  focus_settings_row(ROW_DEVELOPER);
  capture(display, directory, "08sa-settings-developer-row");
  open_settings_row(ROW_DEVELOPER, "Developer");
  open_settings_row(ROW_SSH_ACCESS, "SSH access");
  capture(display, directory, "08sb-developer-off");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  ui_set_developer(&ready_with_keys);
  capture(display, directory, "08sc-developer-on");
  expect_text_box(lv_screen_active(), ui_web_app_address());
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "08sd-developer-remove-focused");
  press(UI_KEY_OK, 1);
  capture(display, directory, "08se-developer-confirm");
  expect_page_title("Remove all developer keys?");
  expect_hint("Back", "SSH access");
  press(UI_KEY_BACK, 1);
  ui_set_developer(&no_maintenance_key);
  capture(display, directory, "08sf-developer-no-maintenance-key");
  ui_set_developer(&update_failed);
  capture(display, directory, "08sg-developer-update-failed");
  ui_set_developer(&off);
  press(UI_KEY_BACK, 1);
  expect_page_title("Developer");
  capture_mcp_pages(display, directory);
  press(UI_KEY_BACK, 1);
}

static void capture_network_states(lv_display_t *display, const char *directory) {
  struct ui_status status = sample_status();
  status.network.kind = UI_NETWORK_ETHERNET;
  ui_update(&status);
  capture(display, directory, "08caa-network-cable");
  status.network.wifi_ssid[0] = 0;
  ui_update(&status);
  capture(display, directory, "08cab-network-cable-only");
  status.network.kind = UI_NETWORK_NONE;
  ui_update(&status);
  capture(display, directory, "08cac-network-offline");
  status = sample_status();
  ui_update(&status);
}

static void capture_web_app(lv_display_t *display, const char *directory) {
  focus_settings_row(ROW_WEB_APP);
  capture(display, directory, "08cad-settings-web-app-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Web app");
  expect_hint("Back", "Network");
  capture(display, directory, "08cae-web-app");
  show_network(UI_NETWORK_WIFI, "192.168.100.200");
  capture(display, directory, "08caf-web-app-long-address");
  show_network(UI_NETWORK_NONE, "");
  capture(display, directory, "08cag-web-app-offline");
  struct ui_status status = sample_status();
  ui_update(&status);
  press(UI_KEY_BACK, 1);
  expect_page_title("Network");
  focus_settings_row(ROW_WIFI);
}

static void capture_system(lv_display_t *display, const char *directory) {
  focus_settings_row(ROW_ABOUT);
  capture(display, directory, "09a-settings-about-row");
  press(UI_KEY_OK, 1);
  expect_page_title("About");
  capture(display, directory, "09b-about");
  capture_help(display, directory, "09bh-help-about");
  press(UI_KEY_BACK, 1);
}

static void capture_updates(lv_display_t *display, const char *directory) {
  const int64_t checked = (int64_t)time(NULL) - 3600;
  struct ui_updates updates = {.automatic = 1, .state = UI_UPDATE_IDLE,
    .note = UI_UPDATE_NOTE_CURRENT, .current = "0.31.0", .previous = "0.30.1",
    .last_check = checked};
  ui_set_updates(&updates);
  open_settings_row(ROW_UPDATES, "Updates");
  capture(display, directory, "08ta-updates-current");
  updates.state = UI_UPDATE_READY;
  snprintf(updates.available, sizeof updates.available, "0.32.0");
  ui_set_updates(&updates);
  press(UI_KEY_DOWN, 2);
  capture(display, directory, "08tb-updates-ready");
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "08tba-updates-restore-row");
  press(UI_KEY_OK, 1);
  capture(display, directory, "08tbb-updates-restore-confirm");
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 1);
  press(UI_KEY_BACK, 1);
  expect_page_title("System");
  capture(display, directory, "08tc-settings-system-update-ready");
  press(UI_KEY_BACK, 1);
  capture(display, directory, "08td-settings-groups-update-ready");
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "08tda-settings-groups-update-ready-rest");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("System");
  open_settings_row(ROW_UPDATES, "Updates");
  updates.state = UI_UPDATE_IDLE;
  updates.note = UI_UPDATE_NOTE_NONE;
  updates.rolled_back = 1;
  updates.available[0] = 0;
  updates.previous[0] = 0;
  snprintf(updates.failed, sizeof updates.failed, "0.32.0");
  ui_set_updates(&updates);
  capture(display, directory, "08te-updates-rolled-back");
  updates.rolled_back = 0;
  updates.note = UI_UPDATE_NOTE_UNREACHABLE;
  updates.automatic = 0;
  ui_set_updates(&updates);
  capture(display, directory, "08tf-updates-unreachable");
  updates.automatic = 1;
  updates.note = UI_UPDATE_NOTE_CURRENT;
  ui_set_updates(&updates);
  press(UI_KEY_BACK, 1);
}

static void capture_update_notices(lv_display_t *display, const char *directory) {
  ui_show_home();
  ui_show_message("Freetvbox updated to 0.31.0");
  capture(display, directory, "40a-update-installed-note");
  ui_show_message("Update failed. Freetvbox restored to version 0.30.1.");
  capture(display, directory, "40aa-update-rolled-back-note");
  ui_offer_update();
  pass_key_guard();
  capture(display, directory, "40b-update-prompt");
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "40c-update-prompt-tomorrow");
  press(UI_KEY_OK, 1);
  ui_show_updating();
  capture(display, directory, "40d-updating");
}

static int pairing_cancels;

static void count_pairing_cancel(void) {
  pairing_cancels++;
}

static lv_obj_t *find_shown_spinner(lv_obj_t *object) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return NULL;
  if (lv_obj_check_type(object, &lv_spinner_class)) return object;
  for (uint32_t i = 0; i < lv_obj_get_child_count(object); i++) {
    lv_obj_t *found = find_shown_spinner(lv_obj_get_child(object, (int32_t)i));
    if (found) return found;
  }
  return NULL;
}

static void check_pairing_spinner_turns(void) {
  lv_obj_t *spinner = find_shown_spinner(lv_screen_active());
  expect(spinner != NULL, "bluetooth pairing: the spinner shows");
  if (!spinner) return;
  const int32_t start = lv_arc_get_angle_start(spinner);
  run_for(300);
  expect(lv_arc_get_angle_start(spinner) != start, "bluetooth pairing: the spinner turns");
}

static void capture_bluetooth(lv_display_t *display, const char *directory) {
  struct ui_bluetooth bluetooth = {.running = 1, .available = 1, .battery = -1};
  ui_set_bluetooth(&bluetooth);
  focus_settings_row(ROW_BLUETOOTH);
  capture(display, directory, "08bt-settings-bluetooth-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Fetch Bluetooth remote");
  capture(display, directory, "08bu-bluetooth-not-paired");
  press(UI_KEY_OK, 1);
  check_pairing_spinner_turns();
  capture(display, directory, "08bv-bluetooth-pairing");
  press(UI_KEY_LEFT, 1);
  if (!ui_settings_on_bluetooth() || pairing_cancels) {
    fprintf(stderr, "Left on the pairing page must not cancel pairing\n");
    exit(1);
  }
  capture_help(display, directory, "08bvh-help-bluetooth");
  bluetooth.result = UI_BLUETOOTH_RESULT_NOT_FOUND;
  ui_set_bluetooth(&bluetooth);
  capture(display, directory, "08bw-bluetooth-not-found");
  bluetooth.result = UI_BLUETOOTH_RESULT_PAIRED;
  bluetooth.paired = 1;
  bluetooth.connected = 1;
  bluetooth.battery = 80;
  bluetooth.voice = 1;
  snprintf(bluetooth.name, sizeof bluetooth.name, "FTV");
  ui_set_bluetooth(&bluetooth);
  capture(display, directory, "08bx-bluetooth-paired");
  expect(text_shown(lv_screen_active(), "Paired"), "bluetooth pairing: the paired page shows");
  press(UI_KEY_OK, 1);
  capture(display, directory, "08by-bluetooth-remote");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "08bz-bluetooth-forget");
  expect_page_title("Forget the Fetch Bluetooth remote?");
  expect_hint("Back", "Fetch Bluetooth remote");
  press(UI_KEY_BACK, 1);
  bluetooth.available = 0;
  bluetooth.paired = 0;
  ui_set_bluetooth(&bluetooth);
  capture(display, directory, "08b0-bluetooth-unavailable");
  press(UI_KEY_BACK, 1);
  capture(display, directory, "08b1-settings-power-and-remote-bluetooth");
  press(UI_KEY_UP, 1);
}

static int game_pad_searches;
static int game_pad_cancels;
static int game_pad_forgets;
static char game_pad_paired_address[UI_ADDRESS_TEXT];

static void note_game_pad_search(void) {
  game_pad_searches++;
}

static void note_game_pad_pair(const char *address) {
  snprintf(game_pad_paired_address, sizeof game_pad_paired_address, "%s", address);
}

static void note_game_pad_cancel(void) {
  game_pad_cancels++;
}

static void note_game_pad_forget(void) {
  game_pad_forgets++;
}

static void add_found_pad(struct ui_game_pad *pad, const char *address, const char *name) {
  struct ui_game_pad_found *found = &pad->found[pad->found_count++];
  snprintf(found->address, sizeof found->address, "%s", address);
  snprintf(found->name, sizeof found->name, "%s", name);
}

static int text_contains_shown(lv_obj_t *object, const char *part) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return 0;
  if (lv_obj_check_type(object, &lv_label_class) && strstr(lv_label_get_text(object), part)) {
    return 1;
  }
  for (uint32_t i = 0; i < lv_obj_get_child_count(object); i++) {
    if (text_contains_shown(lv_obj_get_child(object, i), part)) return 1;
  }
  return 0;
}

static void capture_game_pad_results(lv_display_t *display, const char *directory,
  struct ui_game_pad *pad) {
  pad->searching = 0;
  ui_set_game_pad(pad);
  capture(display, directory, "08gpe-game-pad-not-found");
  expect(text_starts_shown(lv_screen_active(), "No game pads"), "game pad: none found");
  struct ui_bluetooth remote_pairing = {.running = 1, .available = 1, .pairing = 1, .battery = -1};
  ui_set_bluetooth(&remote_pairing);
  capture(display, directory, "08gpf-game-pad-remote-pairing");
  expect(text_starts_shown(lv_screen_active(), "A remote is"), "game pad: remote pairing");
  struct ui_bluetooth remote_idle = {.running = 1, .available = 1, .battery = -1};
  ui_set_bluetooth(&remote_idle);
  pad->result = UI_GAME_PAD_RESULT_REMOTE_BUSY;
  ui_set_game_pad(pad);
  capture(display, directory, "08gpfb-game-pad-scan-stopped");
  expect(text_starts_shown(lv_screen_active(), "Scan"), "game pad: scan stopped by the remote");
  pad->result = UI_GAME_PAD_RESULT_NONE;
  press(UI_KEY_OK, 1);
  expect(game_pad_searches == 2, "game pad: Scan again starts a new scan");
  pad->searching = 0;
  add_found_pad(pad, "e4:17:d8:00:00:f1", "Pro Controller");
  add_found_pad(pad, "a0:5a:5d:12:34:56", "Wireless Controller");
  ui_set_game_pad(pad);
  capture(display, directory, "08gpg-game-pad-found");
  press(UI_KEY_OK, 1);
  expect(!strcmp(game_pad_paired_address, "e4:17:d8:00:00:f1"),
    "game pad: OK pairs the focused pad");
  pad->pairing = 1;
  ui_set_game_pad(pad);
  capture(display, directory, "08gph-game-pad-pairing");
  capture_help(display, directory, "08gpo-help-game-pad");
  press(UI_KEY_BACK, 1);
  expect_page_title("Pair a game pad");
  expect(game_pad_cancels == 1, "game pad: Back while pairing cancels the pairing");
  expect(text_shown(lv_screen_active(), "Wireless Controller"),
    "game pad: Back while pairing returns to the found list");
  pad->pairing = 0;
  ui_set_game_pad(pad);
  capture(display, directory, "08gphb-game-pad-pairing-cancelled");
  press(UI_KEY_OK, 1);
  pad->pairing = 1;
  ui_set_game_pad(pad);
  pad->pairing = 0;
  pad->result = UI_GAME_PAD_RESULT_FAILED;
  ui_set_game_pad(pad);
  capture(display, directory, "08gpi-game-pad-failed");
  expect(text_starts_shown(lv_screen_active(), "Can't pair Pro"), "game pad: failed");
}

static void capture_game_pad(lv_display_t *display, const char *directory) {
  struct ui_game_pad pad = {0};
  const struct ui_bluetooth available = {.running = 1, .available = 1, .battery = -1};
  ui_set_bluetooth(&available);
  ui_set_game_pad(&pad);
  open_settings_group(SETTINGS_GAMES);
  focus_settings_row(ROW_GAMES_PAD);
  capture(display, directory, "08gp0-settings-games-game-pad-row");
  open_settings_row(ROW_GAMES_PAD, "Game pad");
  capture(display, directory, "08gpa-game-pad-not-paired");
  press(UI_KEY_OK, 1);
  expect_page_title("Pair a game pad");
  expect(game_pad_searches == 1, "game pad: the pairing page starts a scan");
  capture(display, directory, "08gpb-game-pad-scanning");
  expect_hint("Back", "Game pad");
  expect(text_shown(lv_screen_active(), "Xbox"), "game pad: the steps list shows common pads");
  capture_game_pad_results(display, directory, &pad);
  pad.result = UI_GAME_PAD_RESULT_PAIRED;
  pad.saved = 1;
  pad.connected = 1;
  snprintf(pad.name, sizeof pad.name, "Pro Controller");
  ui_set_game_pad(&pad);
  capture(display, directory, "08gpj-game-pad-paired");
  expect(text_starts_shown(lv_screen_active(), "Paired."), "game pad: paired page");
  press(UI_KEY_OK, 1);
  expect_page_title("Game pad");
  capture(display, directory, "08gpk-game-pad-connected");
  pad.connected = 0;
  ui_set_game_pad(&pad);
  capture(display, directory, "08gpl-game-pad-not-connected");
  expect(text_contains_shown(lv_screen_active(), "disconnected"), "game pad: disconnect notice");
  pad.connected = 1;
  ui_set_game_pad(&pad);
  capture(display, directory, "08gplb-game-pad-connected-notice");
  expect(text_contains_shown(lv_screen_active(), "pad\xc2\xa0" "connected") ||
    text_contains_shown(lv_screen_active(), "pad connected"), "game pad: connect notice");
  pad.connected = 0;
  ui_set_game_pad(&pad);
  press(UI_KEY_RED, 1);
  expect_page_title("Forget Pro Controller?");
  capture(display, directory, "08gpm-game-pad-forget");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(game_pad_forgets == 1, "game pad: Forget forgets the pad");
  expect_page_title("Game pad");
  pad = (struct ui_game_pad){0};
  ui_set_game_pad(&pad);
  press(UI_KEY_OK, 1);
  press(UI_KEY_BACK, 1);
  expect(game_pad_cancels == 2, "game pad: Back stops the scan");
  struct ui_bluetooth unavailable = {.running = 1, .available = 0, .battery = -1};
  ui_set_bluetooth(&unavailable);
  capture(display, directory, "08gpn-game-pad-unavailable");
  ui_set_bluetooth(&available);
  press(UI_KEY_BACK, 1);
  expect_page_title("Games");
}

static void capture_tv_remote(lv_display_t *display, const char *directory) {
  focus_settings_row(ROW_TV_REMOTE);
  capture(display, directory, "08ct-settings-use-tv-remote-row");
  open_settings_row(ROW_TV_REMOTE, "Use the TV remote");
  capture(display, directory, "08cu-tv-remote");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Power and remote");
  capture(display, directory, "08cv-settings-tv-remote-off");
  open_settings_row(ROW_TV_REMOTE, "Use the TV remote");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Power and remote");
}

static int corner_goals_saved = -1;

static void note_corner_goals(int choice) {
  corner_goals_saved = choice;
}

static int menu_title_saved = -1;
static char menu_title_name_saved[UI_TEXT];
static int menu_title_fade_saved = -1;

static void note_menu_title(int choice, const char *name) {
  menu_title_saved = choice;
  snprintf(menu_title_name_saved, sizeof menu_title_name_saved, "%s", name);
}

static void note_menu_title_fade(int enabled) {
  menu_title_fade_saved = enabled;
}

static struct ui_parental host_parental;
static int host_parental_channels_shown;
static void show_parental_channels(void);
static char host_blocked[8][UI_CHANNEL_UUID_SIZE];
static int host_blocked_count;

static void host_set_rating_limit(enum ui_rating_limit limit) {
  host_parental.limit = limit;
  ui_set_parental(&host_parental);
}

static void host_set_unrated_needs_pin(int needs_pin) {
  host_parental.unrated_needs_pin = needs_pin;
  ui_set_parental(&host_parental);
}

static void host_set_pin_hours(const struct ui_pin_hours *hours) {
  host_parental.hours = *hours;
  ui_set_parental(&host_parental);
}

static void host_set_unlock_minutes(int minutes) {
  host_parental.unlock_minutes = minutes;
  ui_set_parental(&host_parental);
}

static int host_blocked_index(const char *uuid) {
  for (int i = 0; i < host_blocked_count; i++) if (!strcmp(host_blocked[i], uuid)) return i;
  return -1;
}

static void host_set_channel_blocked(const char *uuid, int blocked) {
  const int at = host_blocked_index(uuid);
  if (blocked && at < 0 && host_blocked_count < 8) {
    snprintf(host_blocked[host_blocked_count++], sizeof host_blocked[0], "%s", uuid);
  }
  if (!blocked && at >= 0) {
    memmove(host_blocked[at], host_blocked[at + 1],
      sizeof host_blocked[0] * (size_t)(host_blocked_count - at - 1));
    host_blocked_count--;
  }
  host_parental.blocked_count = host_blocked_count;
  ui_set_parental(&host_parental);
  if (host_parental_channels_shown) show_parental_channels();
}

static void capture_settings(lv_display_t *display, const char *directory) {
  struct ui_settings_handlers handlers = {
    ignore_scan, ignore_join, ignore_clock, ignore_remote, ignore_tv_control, ignore_channel_filter,
    ignore_clock, ignore_remote, ignore_online_info, ignore_online_info, ignore_clock,
    ignore_remote, ignore_remote, ignore_remote, ignore_remote, count_pairing_cancel, ignore_remote,
    try_resolution, answer_resolution, ignore_tv_control, ignore_tv_control, ignore_tv_control,
    ignore_tv_control, note_favourites_only, ignore_tv_control, ignore_tv_control,
    ignore_tv_control, ignore_tv_control, ignore_tv_control, ignore_tv_control, ignore_tv_control,
    ignore_tv_control, ignore_tv_control, ignore_tv_control, ignore_tv_control, ignore_tv_control,
    ignore_tv_control, note_corner_goals, note_menu_title, note_menu_title_fade, note_away,
    note_sign_out, note_app_login, note_app_login_reset, note_computer_removed, ignore_tv_control,
    ignore_tv_control, ignore_tv_control, NULL, NULL, host_set_rating_limit,
    host_set_unrated_needs_pin, host_set_channel_blocked, NULL, ignore_tv_control, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    host_set_pin_hours, host_set_unlock_minutes, NULL, NULL, NULL, NULL,
    NULL};
  handlers.search_game_pads = note_game_pad_search;
  handlers.pair_game_pad = note_game_pad_pair;
  handlers.cancel_game_pad_search = note_game_pad_cancel;
  handlers.forget_game_pad = note_game_pad_forget;
  ui_set_settings_handlers(&handlers);
  ui_set_online_info(1, 1);
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "08c-settings-top");
  capture_help(display, directory, "08ch-help-settings");
  open_settings_group(SETTINGS_NETWORK);
  capture(display, directory, "08ca-settings-network");
  expect_hint("Back", "Settings");
  capture_network_states(display, directory);
  capture_web_app(display, directory);
  capture_away(display, directory);
  capture_computers(display, directory);
  press(UI_KEY_OK, 1);
  expect_page_title("Wi-Fi");
  capture(display, directory, "08d-wifi-scanning");
  set_wifi_samples(0);
  capture(display, directory, "08e-wifi-list");
  expect(!expect_page_hint(1, "Settings Wi-Fi with many networks"), "wifi: paging hint shown");
  press(UI_KEY_UP, 1);
  capture(display, directory, "08f-wifi-list-end");
  const int last_network_row = ui_settings_row();
  press(UI_KEY_CHANNEL_UP, 1);
  expect(ui_settings_row() == last_network_row - 1, "wifi: Ch+ moves the list, not the focus");
  press(UI_KEY_CHANNEL_DOWN, 1);
  expect(ui_settings_row() == last_network_row, "wifi: Ch- returns to the last row");
  press(UI_KEY_REWIND, 1);
  expect(ui_settings_row() == last_network_row - 1, "wifi: Rewind moves the list, not the focus");
  press(UI_KEY_REWIND, 1);
  expect(ui_settings_row() == 0, "wifi: Rewind on the first page goes to the first row");
  press(UI_KEY_FAST_FORWARD, 1);
  expect(ui_settings_row() == 1, "wifi: Fast-forward moves the list, not the focus");
  press(UI_KEY_FAST_FORWARD, 1);
  expect(ui_settings_row() == last_network_row, "wifi: Fast-forward stops at the last row");
  capture(display, directory, "08fb-wifi-list-paged");
  press(UI_KEY_BACK, 1);
  expect(!expect_page_hint(1, "Settings Network group"),
    "settings: paging hint shown when the note is below the rows");
  open_settings_group(SETTINGS_POWER_AND_REMOTE);
  expect(!expect_page_hint(0, "Settings Power and remote group"),
    "settings: paging hint hidden when rows fit");
  open_settings_group(SETTINGS_NETWORK);
  focus_settings_row(ROW_WIFI);
  press(UI_KEY_OK, 1);
  press(UI_KEY_GREEN, 1);
  capture(display, directory, "08fa-wifi-rescanning");
  set_wifi_samples(0);
  settings_to_first_row();
  press(UI_KEY_OK, 1);
  capture(display, directory, "08g-keyboard-letters");
  capture_help(display, directory, "08gh-help-keyboard");
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 3);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DIGIT_4, 1);
  press(UI_KEY_DIGIT_2, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  capture_after(display, directory, "08h-keyboard-last-visible", 100);
  capture(display, directory, "08i-keyboard-hidden");
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_RIGHT, 3);
  press(UI_KEY_OK, 1);
  capture(display, directory, "08j-keyboard-shown");
  press(UI_KEY_LEFT, 2);
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 2);
  capture(display, directory, "08k-keyboard-symbols");
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_LEFT, 2);
  press(UI_KEY_OK, 1);
  capture(display, directory, "08l-keyboard-too-short");
  press(UI_KEY_DIGIT_7, 3);
  press(UI_KEY_OK, 1);
  capture(display, directory, "08m-joining");
  ui_set_wifi_join(UI_WIFI_JOIN_FAILED);
  capture(display, directory, "08n-join-failed");
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_OK, 1);
  ui_set_wifi_join(UI_WIFI_JOIN_CONNECTED);
  capture(display, directory, "08o-join-connected");
  press(UI_KEY_OK, 2);
  set_wifi_samples(0);
  press(UI_KEY_DOWN, 4);
  press(UI_KEY_OK, 1);
  capture(display, directory, "08p-open-network");
  focus_settings_group(SETTINGS_CHANNELS);
  capture(display, directory, "08cc-settings-channels-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Channels");
  press(UI_KEY_DOWN, ROW_HD_AND_SD);
  press(UI_KEY_OK, 1);
  expect_page_title("HD and SD");
  capture(display, directory, "08pa-channels");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "08pb-settings-hd-only");
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  open_settings_group(SETTINGS_CHANNELS);
  capture(display, directory, "08cca-settings-channels");
  open_settings_row(ROW_LOGOS_AND_PICTURES, "Logos and pictures");
  capture(display, directory, "08pc-online-info");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "08pd-online-info-pictures-off");
  press(UI_KEY_OK, 1);
  press(UI_KEY_BACK, 1);
  expect_page_title("Channels");
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  capture(display, directory, "08ce-settings-picture-and-sound");
  open_settings_row(ROW_MENU_SOUNDS, "Play menu sounds");
  capture(display, directory, "08cf-menu-sounds");
  press(UI_KEY_BACK, 1);
  expect_page_title("Picture and sound");
  focus_settings_row(ROW_SUBTITLES_AND_AUDIO);
  capture(display, directory, "08sx-settings-subtitles-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Subtitles and audio");
  capture(display, directory, "08sy-subtitles-page");
  press(UI_KEY_DOWN, 2);
  capture(display, directory, "08syn-audio-description-row-focused");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Subtitle style");
  capture(display, directory, "08sya-subtitle-style-page");
  press(UI_KEY_DOWN, 2);
  static const char *const style_pages[UI_SUBTITLE_BACKGROUND_COUNT] = {
    "08syb-style-rounded-box", "08syc-style-see-through", "08syd-style-rounded-see-through",
    "08sye-style-outline", "08syf-style-box",
  };
  static const int expected_backgrounds[UI_SUBTITLE_BACKGROUND_COUNT] = {
    UI_SUBTITLE_ROUNDED_BOX, UI_SUBTITLE_SEE_THROUGH, UI_SUBTITLE_ROUNDED_SEE_THROUGH,
    UI_SUBTITLE_OUTLINE, UI_SUBTITLE_BOX,
  };
  for (int i = 0; i < UI_SUBTITLE_BACKGROUND_COUNT; i++) {
    press(UI_KEY_OK, 1);
    capture(display, directory, style_pages[i]);
    expect(saved_subtitle_background == expected_backgrounds[i],
      "OK on Background steps through the five backgrounds in order");
  }
  press(UI_KEY_UP, 2);
  press(UI_KEY_OK, 1);
  capture(display, directory, "08syg-style-large");
  press(UI_KEY_OK, 1);
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "08sz-prefer-description-on");
  press(UI_KEY_OK, 1);
  open_settings_group(SETTINGS_RECORDINGS);
  capture(display, directory, "08cf-settings-recordings");
  focus_settings_row(ROW_SHARE_RECORDINGS);
  capture(display, directory, "08cfa-settings-recordings-share-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Share recordings and live TV");
  capture(display, directory, "08cfb-share-recordings");
  expect_hint("Back", "Recordings");
  open_settings_row(ROW_SHARE_WITH_DEVICES, "Share with other devices");
  capture(display, directory, "08cfc-share-with-other-devices");
  expect_hint("Back", "Share recordings and live TV");
  press(UI_KEY_BACK, 1);
  expect_page_title("Share recordings and live TV");
  expect(ui_settings_row() == ROW_SHARE_WITH_DEVICES,
    "share recordings: Back focuses Share with other devices");
  capture_app_login(display, directory);
  check_web_text();
  capture_tuner_sharing(display, directory);
  press(UI_KEY_BACK, 1);
  expect_page_title("Recordings");
  pair_voice_remote();
  open_settings_group(SETTINGS_POWER_AND_REMOTE);
  capture(display, directory, "08cb-settings-power-and-remote");
  open_settings_row(ROW_POWER, "Power");
  capture(display, directory, "08cba-settings-power");
  expect_hint("Back", "Power and remote");
  open_settings_row(ROW_TV_POWER, "TV power");
  capture(display, directory, "08ra-tv-power");
  expect_hint("Back", "Power");
  press(UI_KEY_BACK, 1);
  expect_page_title("Power");
  press(UI_KEY_BACK, 1);
  expect_page_title("Power and remote");
  open_settings_row(ROW_SET_UP_REMOTE, "Use another remote");
  capture(display, directory, "08s-remote");
  press(UI_KEY_BACK, 1);
  capture_tv_remote(display, directory);
  capture_bluetooth(display, directory);
  capture_game_pad(display, directory);
  open_settings_group(SETTINGS_SYSTEM);
  capture(display, directory, "08cd-settings-system");
  capture_system(display, directory);
  capture_updates(display, directory);
  open_settings_row(ROW_CLOCK, "Clock");
  capture(display, directory, "08q-clock");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("System");
  capture(display, directory, "08r-settings-24-hour");
  capture_developer(display, directory);
  press(UI_KEY_BACK, 1);
  capture(display, directory, "09c-settings-back-to-groups");
  press(UI_KEY_LEFT, 1);
  capture_long_entry(display, directory);
  ui_set_online_info(0, 0);
}

static int played_index = -1;

static void ignore_play(enum ui_media media, int index) {
  (void)media;
  played_index = index;
}

static int stop_count;

static void ignore_stop(void) {
  stop_count++;
}

static void ignore_pause(int paused) {
  (void)paused;
}

static void ignore_speed(int speed) {
  (void)speed;
}

static int skipped_seconds;

static void note_skip(int seconds) {
  skipped_seconds = seconds;
}

static void capture_scheduled_by_time(lv_display_t *display, const char *directory) {
  struct ui_scheduled *carols = &sample_scheduled[2];
  snprintf(carols->title, sizeof carols->title, "Carols by Candlelight");
  snprintf(carols->channel, sizeof carols->channel, "9HD Sydney");
  carols->start = SAMPLE_NOW + DAY + 58 * 60;
  carols->stop = carols->start + 150 * 60;
  carols->start_early = 0;
  carols->finish_late = 0;
  carols->by_time = 1;
  publish_schedule();
  capture(display, directory, "07ra-scheduled-by-time");
  carols->finish_late = 10;
  publish_schedule();
  capture(display, directory, "07rb-scheduled-by-time-extra");
  load_sample_schedule();
}

static void capture_scheduled(lv_display_t *display, const char *directory) {
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_UP, 1);
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "07q-scheduled-tab");
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "07r-scheduled-list");
  capture_scheduled_by_time(display, directory);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "07s-stop-recording-confirm");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "07sa-stop-long-title");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "07t-cancel-recording-confirm");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_OK, 1);
  capture(display, directory, "07u-series-episodes");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "07v-skip-episode");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_BACK, 1);
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "07w-series-options");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "07x-cancel-series-confirm");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "07y-after-cancel-series");
  show_clock(SAMPLE_NOW, 1);
  capture(display, directory, "07z-scheduled-24-hour");
  show_clock(SAMPLE_NOW, 0);
  ui_set_schedule(sample_scheduled, 0, sample_series, 0);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "07za-scheduled-empty");
  load_sample_schedule();
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RED, 1);
  capture(display, directory, "07zc-recordings-stop-confirm");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_LEFT, 1);
}

static void capture_recordings(lv_display_t *display, const char *directory) {
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "07a-recordings-focused");
  capture_help(display, directory, "07ah-help-recordings");
  press(UI_KEY_DOWN, 2);
  capture(display, directory, "07b-progress-row");
  press(UI_KEY_OK, 1);
  capture(display, directory, "07c-continue-menu");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "07d-inside-folder");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_INFO, 1);
  capture(display, directory, "07e-options");
  capture_help(display, directory, "07eh-help-choices");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "07f-delete-confirm");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "07g-after-delete");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, 7);
  capture(display, directory, "07h-scrolled");
  press(UI_KEY_REWIND, 2);
  press(UI_KEY_UP, 1);
  capture(display, directory, "07i-tab-bar-focused");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_DOWN, 4);
  press(UI_KEY_INFO, 1);
  capture(display, directory, "07ia-finished-recording-info");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_GREEN, 1);
  capture(display, directory, "07j-oldest-first");
  press(UI_KEY_GREEN, SORT_ORDERS - 1);
  press(UI_KEY_YELLOW, 1);
  capture(display, directory, "07k-unwatched-only");
  press(UI_KEY_YELLOW, 1);
  press(UI_KEY_GREEN, 2);
  capture(display, directory, "07l-a-to-z");
  press(UI_KEY_GREEN, SORT_ORDERS - 2);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_INFO, 1);
  capture(display, directory, "07m-folder-options");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "07o-folder-delete-confirm");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_LEFT, 1);
  ui_set_recordings(sample_recordings, 0);
  capture(display, directory, "07n-empty");
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "07na-empty-focused");
  press(UI_KEY_LEFT, 1);
  load_sample_recordings();
  capture_scheduled(display, directory);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_OK, 1);
  press(UI_KEY_OK, 1);
}

static int live_request_channel = -1;
static int64_t live_request_start;
static int64_t live_request_stop;

static void note_live_request(uint32_t event_id, int channel_number, int64_t start, int64_t stop,
  const char *title) {
  (void)event_id;
  (void)title;
  live_request_channel = channel_number;
  live_request_start = start;
  live_request_stop = stop;
}

static int expect_live(int passed, const char *what) {
  if (!passed) fprintf(stderr, "FAIL live details: %s\n", what);
  return passed ? 0 : 1;
}

static int tuned_after_ok(void) {
  played_index = -1;
  press(UI_KEY_OK, 1);
  const int tuned = played_index;
  press(UI_KEY_STOP, 1);
  return tuned;
}

static int check_live_close(enum ui_key key, int row_channel, const char *what) {
  int failures = 0;
  press(UI_KEY_INFO, 1);
  press(UI_KEY_DOWN, 1);
  press(key, 1);
  failures += expect_live(!ui_guide_details_open(), what);
  failures += expect_live(tuned_after_ok() == row_channel, "focus returns to the same row");
  return failures;
}

static int check_live_details(lv_display_t *display, const char *directory) {
  int failures = 0;
  load_samples();
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_REWIND, 2);
  press(UI_KEY_DOWN, 2);
  capture(display, directory, "03i-live-details-focus");
  const int row_channel = tuned_after_ok();
  ui_set_programme_handler(note_live_request);
  press(UI_KEY_INFO, 1);
  capture(display, directory, "03j-live-details");
  capture_help(display, directory, "03k-help-live-details");
  failures += expect_live(ui_guide_details_open(), "Info opens the details");
  failures += expect_live(live_request_channel == 7, "Info requests details for the row's channel");
  failures += expect_live(live_request_start <= SAMPLE_NOW && SAMPLE_NOW < live_request_stop,
    "Info opens the programme on now");
  press(UI_KEY_BACK, 1);
  failures += check_live_close(UI_KEY_BACK, row_channel, "Back closes the details");
  failures += check_live_close(UI_KEY_INFO, row_channel, "Info closes the details");
  press(UI_KEY_INFO, 1);
  played_index = -1;
  press(UI_KEY_OK, 1);
  failures += expect_live(played_index == row_channel, "Watch tunes the row's channel");
  failures += expect_live(!ui_guide_details_open(), "Watch closes the details");
  press(UI_KEY_BACK, 1);
  failures += expect_live(ui_live_behind_menu(), "Back keeps the channel behind the menu");
  played_index = -1;
  press(UI_KEY_OK, 1);
  failures += expect_live(played_index == -1 && ui_watching(), "OK on the same row resumes");
  press(UI_KEY_STOP, 1);
  failures += expect_live(tuned_after_ok() == row_channel, "focus stays on the row after watching");
  ui_set_programme_handler(NULL);
  return failures;
}

static void capture_live_pause(lv_display_t *display, const char *directory) {
  ui_handle_key(UI_KEY_PLAY_PAUSE);
  capture(display, directory, "05d-live-pause-not-ready");
  struct ui_timeshift timeshift = {1, 1, 1, 1, 42, 600, 0, 0};
  ui_player_update(UI_PLAYER_PAUSED, "");
  ui_player_set_timeshift(&timeshift);
  capture(display, directory, "05e-live-paused");
  timeshift.behind_seconds = 3725;
  timeshift.buffered_seconds = 3600;
  ui_player_set_timeshift(&timeshift);
  capture(display, directory, "05f-live-paused-long");
  timeshift.paused = 0;
  timeshift.speed = -4;
  timeshift.behind_seconds = 30;
  ui_player_update(UI_PLAYER_PLAYING, "");
  ui_player_set_timeshift(&timeshift);
  capture(display, directory, "05g-live-rewind");
  timeshift.speed = 8;
  ui_player_set_timeshift(&timeshift);
  capture(display, directory, "05h-live-fast-forward");
  timeshift.speed = 1;
  timeshift.behind_seconds = 125;
  ui_player_set_timeshift(&timeshift);
  capture(display, directory, "05i-live-behind");
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "05k-live-skip-back");
  ui_handle_key(UI_KEY_RIGHT);
  capture(display, directory, "05l-live-skip-forward");
  const struct ui_timeshift live = {1, 0, 0, 1, 0, 0, 0, 0};
  ui_player_set_timeshift(&live);
  capture(display, directory, "05j-live-again");
}

#define IMAGERY_EVENT_ID 2720
#define IMAGERY_LOGO_PIXELS (UI_SHARP_PIXELS(UI_LOGO_GUIDE_WIDTH, UI_LOGO_GUIDE_HEIGHT) + \
  UI_SHARP_PIXELS(UI_LOGO_ROW_WIDTH, UI_LOGO_ROW_HEIGHT) + \
  UI_SHARP_PIXELS(UI_LOGO_SHEET_WIDTH, UI_LOGO_SHEET_HEIGHT))
#define IMAGERY_FILE_LIMIT (16 * 1024 * 1024)

static const int imagery_logo_numbers[] = {1, 2, 3, 7, 9, 10, 11, 20, 22, 30, 31, 72, 74, 92};
#define IMAGERY_LOGOS ((int)(sizeof imagery_logo_numbers / sizeof imagery_logo_numbers[0]))

static uint32_t imagery_logo_pixels[IMAGERY_LOGOS][IMAGERY_LOGO_PIXELS];
static struct ui_channel_logo imagery_logos[IMAGERY_LOGOS];
static uint32_t imagery_picture[UI_SHARP_PIXELS(UI_PICTURE_WIDTH, UI_PICTURE_HEIGHT)];
static uint32_t imagery_fallback[UI_SHARP_PIXELS(UI_LOGO_LARGE_WIDTH, UI_LOGO_LARGE_HEIGHT)];
#define IMAGERY_FALLBACK_CHANNEL 2
static uint32_t imagery_requested_event;
static int programme_request_count;

static unsigned char *read_sample_file(const char *path, size_t *size) {
  FILE *file = fopen(path, "rb");
  if (!file) return NULL;
  unsigned char *data = malloc(IMAGERY_FILE_LIMIT);
  *size = data ? fread(data, 1, IMAGERY_FILE_LIMIT, file) : 0;
  fclose(file);
  return data;
}

static int load_sample_logo(const char *samples, int index) {
  char path[512];
  snprintf(path, sizeof path, "%s/logos/%d.png", samples, imagery_logo_numbers[index]);
  size_t size = 0;
  unsigned char *png = read_sample_file(path, &size);
  unsigned char *rgba = NULL;
  unsigned width = 0;
  unsigned height = 0;
  const unsigned failed = png ? lodepng_decode32(&rgba, &width, &height, png, size) : 1;
  free(png);
  struct picture source;
  const int converted = !failed && !picture_from_rgba(rgba, (int)width, (int)height, &source);
  free(rgba);
  if (!converted) {
    fprintf(stderr, "cannot read %s\n", path);
    return 1;
  }
  uint32_t *guide = imagery_logo_pixels[index];
  uint32_t *row = guide + ui_px(UI_LOGO_GUIDE_WIDTH) * ui_px(UI_LOGO_GUIDE_HEIGHT);
  uint32_t *sheet = row + ui_px(UI_LOGO_ROW_WIDTH) * ui_px(UI_LOGO_ROW_HEIGHT);
  picture_contain(&source, guide, ui_px(UI_LOGO_GUIDE_WIDTH), ui_px(UI_LOGO_GUIDE_HEIGHT));
  picture_contain(&source, row, ui_px(UI_LOGO_ROW_WIDTH), ui_px(UI_LOGO_ROW_HEIGHT));
  picture_contain(&source, sheet, ui_px(UI_LOGO_SHEET_WIDTH), ui_px(UI_LOGO_SHEET_HEIGHT));
  if (imagery_logo_numbers[index] == IMAGERY_FALLBACK_CHANNEL) {
    picture_contain(&source, imagery_fallback, ui_px(UI_LOGO_LARGE_WIDTH),
      ui_px(UI_LOGO_LARGE_HEIGHT));
  }
  picture_free(&source);
  imagery_logos[index].number = imagery_logo_numbers[index];
  imagery_logos[index].guide = guide;
  imagery_logos[index].row = row;
  imagery_logos[index].sheet = sheet;
  return 0;
}

static void apply_docs_logos(void) {
  static int applied;
  const char *samples = getenv("FREETVBOX_DOCS_LOGOS");
  if (!samples || applied) return;
  for (int i = 0; i < IMAGERY_LOGOS; i++) {
    if (load_sample_logo(samples, i)) exit(1);
  }
  ui_set_channel_logos(imagery_logos, IMAGERY_LOGOS);
  applied = 1;
}

static void note_programme_request(uint32_t event_id, int channel_number, int64_t start,
  int64_t stop, const char *title);
static int load_sample_picture(const char *samples);

#define DOCS_PICTURE_EVENT_ID 2721

static int begin_docs_picture(void) {
  if (!getenv("FREETVBOX_DOCS_LOGOS")) return 0;
  ui_set_programme_handler(note_programme_request);
  ui_set_online_info(1, 1);
  return 1;
}

static void finish_docs_picture(int active) {
  if (!active) return;
  if (load_sample_picture(getenv("FREETVBOX_DOCS_LOGOS"))) exit(1);
  const struct ui_programme_details details = {
    DOCS_PICTURE_EVENT_ID, "", imagery_picture, NULL, 1,
  };
  ui_set_programme_details(&details);
}

static int load_sample_picture(const char *samples) {
  char path[512];
  snprintf(path, sizeof path, "%s/picture.ppm", samples);
  size_t size = 0;
  unsigned char *ppm = read_sample_file(path, &size);
  struct picture source;
  const int parsed = ppm && !picture_parse_ppm(ppm, size, &source);
  free(ppm);
  if (!parsed) {
    fprintf(stderr, "cannot read %s\n", path);
    return 1;
  }
  picture_cover(&source, imagery_picture, ui_px(UI_PICTURE_WIDTH), ui_px(UI_PICTURE_HEIGHT));
  picture_free(&source);
  return 0;
}

static void note_programme_request(uint32_t event_id, int channel_number, int64_t start,
  int64_t stop, const char *title) {
  (void)channel_number;
  (void)start;
  (void)stop;
  (void)title;
  imagery_requested_event = event_id;
  programme_request_count++;
}

static void use_imagery_programme(void) {
  for (int i = 0; i < sample_guide.event_count; i++) {
    struct ui_guide_event *event = &sample_guide_events[i];
    if (event->id != IMAGERY_EVENT_ID) continue;
    event->subtitle = 0;
    event->description = pool_text("The quizmaster keeps up the pressure until one player lifts "
      "the trophy mug. Tonight the experts take on ocean tides, old steam trains, garden "
      "birds of the east coast, and the space probes that left the solar system.");
  }
  sample_guide.text_size = sample_text_used;
  ui_set_guide(&sample_guide);
}

static void capture_imagery_settings(lv_display_t *display, const char *directory) {
  const struct ui_settings_handlers handlers = {
    ignore_scan, ignore_join, ignore_clock, ignore_remote, ignore_tv_control, ignore_channel_filter,
    ignore_clock, ignore_remote, ignore_online_info, ignore_online_info, ignore_clock,
    ignore_remote, ignore_remote, ignore_remote, ignore_remote, count_pairing_cancel, ignore_remote,
    NULL, NULL, ignore_tv_control, ignore_tv_control, ignore_tv_control, ignore_tv_control,
    note_favourites_only, ignore_tv_control, ignore_tv_control, ignore_tv_control,
    ignore_tv_control, ignore_tv_control, ignore_tv_control, ignore_tv_control, ignore_tv_control,
    ignore_tv_control, ignore_tv_control, ignore_tv_control, ignore_tv_control, ignore_tv_control,
    ignore_tv_control, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL};
  ui_set_settings_handlers(&handlers);
  press(UI_KEY_BACK, 2);
  go_to_rail(RAIL_SETTINGS);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  capture(display, directory, "imagery-settings-top");
  press(UI_KEY_OK, 1);
  capture(display, directory, "imagery-settings-online-info");
}

static int capture_imagery(lv_display_t *display, const char *directory, const char *samples) {
  int missing = load_sample_picture(samples);
  for (int i = 0; i < IMAGERY_LOGOS; i++) missing |= load_sample_logo(samples, i);
  if (missing) return 1;
  ui_set_programme_handler(note_programme_request);
  ui_set_online_info(1, 1);
  ui_start_intro(0);
  capture_after(display, directory, "imagery-intro-done", 6500);
  load_samples();
  ui_set_channel_logos(imagery_logos, IMAGERY_LOGOS);
  ui_show_home();
  ui_handle_key(UI_KEY_RIGHT);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "imagery-live");
  press(UI_KEY_INFO, 1);
  const struct ui_programme_details live_details = {
    imagery_requested_event, "Episode 12 of Season 3", imagery_picture, NULL, 1,
  };
  ui_set_programme_details(&live_details);
  capture(display, directory, "imagery-live-details");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_DOWN, 1);
  show_clock(SAMPLE_NOW, 0);
  build_sample_guide();
  use_imagery_programme();
  ui_handle_key(UI_KEY_RIGHT);
  capture(display, directory, "imagery-guide");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "imagery-details-waiting");
  capture_after(display, directory, "imagery-details-waiting-later", 400);
  const struct ui_programme_details loaded = {
    imagery_requested_event, "Episode 40 of Season 5", imagery_picture, NULL, 1,
  };
  ui_set_programme_details(&loaded);
  capture_after(display, directory, "imagery-details-fading", 100);
  capture_after(display, directory, "imagery-details", 300);
  const struct ui_programme_details without_picture = {
    imagery_requested_event, "Episode 40 of Season 5", NULL, imagery_fallback, 1,
  };
  ui_set_programme_details(&without_picture);
  capture(display, directory, "imagery-details-fallback");
  const struct ui_programme_details without_logo = {
    imagery_requested_event, "Episode 40 of Season 5", NULL, NULL, 1,
  };
  ui_set_programme_details(&without_logo);
  capture(display, directory, "imagery-details-fallback-name");
  ui_set_online_info(1, 0);
  capture(display, directory, "imagery-details-pictures-off");
  ui_set_online_info(1, 1);
  capture_imagery_settings(display, directory);
  return imagery_requested_event == IMAGERY_EVENT_ID ? 0 : 1;
}

static void use_long_descriptions(void) {
  const uint32_t long_text = pool_text("Join the hosts for a night of carols in the park with "
    "a stellar line-up of singers, a full orchestra, a choir of four hundred voices, and a "
    "fireworks finale over the harbour, plus a few surprise guests who drop in to sing the "
    "songs everyone knows by heart, live from the city's biggest outdoor stage.");
  for (int i = 0; i < sample_guide.event_count; i++) {
    sample_guide_events[i].subtitle = sample_guide_events[i].title;
    sample_guide_events[i].description = long_text;
  }
  sample_guide.text_size = sample_text_used;
  ui_set_guide(&sample_guide);
}

#define MANY_CHANNELS 44

static void load_many_channels(const char *now) {
  static struct ui_channel channels[MANY_CHANNELS];
  for (int i = 0; i < MANY_CHANNELS; i++) {
    channels[i] = (struct ui_channel){.number = i + 1, .definition = UI_DEFINITION_HD};
    snprintf(channels[i].name, sizeof channels[i].name, "Channel %d", i + 1);
    snprintf(channels[i].now, sizeof channels[i].now, "%s %d", now, i + 1);
  }
  ui_set_channels(channels, MANY_CHANNELS);
}

static void open_sheet_with_picture(lv_display_t *display, const char *directory,
  const char *name) {
  press(UI_KEY_INFO, 1);
  const struct ui_programme_details loaded = {
    imagery_requested_event, "", imagery_picture, NULL, 1,
  };
  ui_set_programme_details(&loaded);
  capture_after(display, directory, name, 400);
}

static int capture_sheet_over_live(lv_display_t *display, const char *directory,
  const char *samples) {
  int missing = load_sample_picture(samples);
  for (int i = 0; i < IMAGERY_LOGOS; i++) missing |= load_sample_logo(samples, i);
  if (missing) return 1;
  ui_set_programme_handler(note_programme_request);
  ui_set_online_info(1, 1);
  ui_start_intro(0);
  capture_after(display, directory, "sheet-live-intro-done", 6500);
  load_samples();
  ui_set_channel_logos(imagery_logos, IMAGERY_LOGOS);
  show_clock(SAMPLE_NOW, 0);
  build_sample_guide();
  use_long_descriptions();
  ui_show_home();
  load_many_channels("Now: Morning news");
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 8);
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  press(UI_KEY_MENU, 1);
  press(UI_KEY_RIGHT, 1);
  open_sheet_with_picture(display, directory, "sheet-live-tv-details");
  expect(ui_guide_details_open(), "sheet over Live TV: Info opens the programme sheet");
  expect(!ui_scroll_thumb_shown(), "sheet over Live TV: no scroll bar from the list behind");
  load_many_channels("Now: Evening news");
  capture_after(display, directory, "sheet-live-tv-details-refreshed", 400);
  expect(!ui_scroll_thumb_shown(), "sheet over Live TV: no scroll bar after the list refreshes");
  ui_guide_confirm_show("Millionaire Hot Seat");
  capture(display, directory, "sheet-live-tv-confirm");
  ui_guide_confirm_hide();
  press(UI_KEY_BACK, 1);
  capture(display, directory, "sheet-live-tv-closed");
  expect(ui_scroll_thumb_shown(), "sheet over Live TV: the list scroll bar returns on close");
  ui_set_hide_scroll_bars(1);
  press(UI_KEY_DOWN, 1);
  expect(ui_scroll_thumb_shown(), "sheet over Live TV: the bar shows on a move when bars hide");
  open_sheet_with_picture(display, directory, "sheet-live-tv-details-bars-hide");
  expect(!ui_scroll_thumb_shown(), "sheet over Live TV: the sheet hides the bar at once when bars hide");
  press(UI_KEY_BACK, 1);
  ui_set_hide_scroll_bars(0);
  press(UI_KEY_GUIDE, 1);
  open_sheet_with_picture(display, directory, "sheet-live-guide-details");
  expect(ui_guide_details_open(), "sheet over the Guide: Info opens the programme sheet");
  expect(!ui_scroll_thumb_shown(), "sheet over the Guide: no scroll bar");
  return failures;
}

static void capture_live_menu_style(lv_display_t *display, const char *directory,
  const struct live_menu_style *style) {
  ui_set_live_menu_style(style->dim_percent, style->key, style->text);
  capture(display, directory, style->name);
}

static int expect_menu(int passed, const char *what) {
  if (!passed) fprintf(stderr, "FAIL menu over live: %s\n", what);
  return passed ? 0 : 1;
}

static int watch_from_live_list(int moves_down) {
  ui_show_home();
  if (ui_watching() || ui_live_behind_menu()) press(UI_KEY_STOP, 1);
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_REWIND, 10);
  press(UI_KEY_DOWN, moves_down);
  played_index = -1;
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  return played_index;
}

static int expect_behind_menu(enum ui_key key, const char *what) {
  stop_count = 0;
  press(key, 1);
  return expect_menu(ui_live_behind_menu() && !ui_watching() && stop_count == 0, what);
}

static int expect_resumed(enum ui_key key, const char *what) {
  played_index = -1;
  press(key, 1);
  const int resumed = ui_watching() && !ui_live_behind_menu();
  return expect_menu(resumed && played_index == -1 && stop_count == 0, what);
}

static int check_menu_resumes(void) {
  int failures = 0;
  failures += expect_behind_menu(UI_KEY_MENU, "Menu keeps the channel playing");
  failures += expect_resumed(UI_KEY_BACK, "Back from the rail resumes without a retune");
  failures += expect_behind_menu(UI_KEY_BACK, "Back keeps the channel playing");
  failures += expect_resumed(UI_KEY_EXIT, "Exit resumes without a retune");
  failures += expect_behind_menu(UI_KEY_GUIDE, "Guide keeps the channel playing");
  press(UI_KEY_BACK, 1);
  failures += expect_menu(ui_live_behind_menu(), "Back from the guide grid only moves to the rail");
  failures += expect_resumed(UI_KEY_BACK, "Back from the rail after the guide resumes");
  failures += expect_behind_menu(UI_KEY_MENU, "Menu again keeps the channel playing");
  press(UI_KEY_RIGHT, 1);
  failures += expect_resumed(UI_KEY_OK, "OK on the playing channel resumes without a retune");
  return failures;
}

static int check_stop_live_closes_overlays(void) {
  int failures = 0;
  watch_from_live_list(0);
  ui_handle_key(UI_KEY_DIGIT_2);
  played_index = -1;
  ui_stop_live();
  run_for(4000);
  failures += expect_menu(played_index == -1 && !ui_watching(),
    "A typed channel number does not tune after live TV stops");
  watch_from_live_list(0);
  struct ui_live_record_clash clash = {.channel_number = 10, .tuners = 4, .count = 1};
  snprintf(clash.title, sizeof clash.title, "Gogglebox Australia");
  snprintf(clash.other_titles[0], sizeof clash.other_titles[0], "ABC News at Seven");
  ui_show_live_record_clash(&clash);
  pass_key_guard();
  ui_stop_live();
  failures += expect_menu(!ui_live_record_open(), "The No tuner free sheet closes");
  return failures;
}

static int check_stop_live_for_recording(void) {
  int failures = 0;
  watch_from_live_list(0);
  stop_count = 0;
  failures += expect_menu(ui_stop_live() && stop_count == 1 && !ui_watching(),
    "A recording stops live TV");
  watch_from_live_list(0);
  press(UI_KEY_MENU, 1);
  stop_count = 0;
  failures += expect_menu(ui_stop_live() && stop_count == 1 && !ui_live_behind_menu(),
    "A recording stops live TV behind the menu");
  stop_count = 0;
  failures += expect_menu(!ui_stop_live() && stop_count == 0, "Nothing to stop the second time");
  ui_watch_recording(0, UI_RECORDING_PLAY);
  stop_count = 0;
  failures += expect_menu(!ui_stop_live() && stop_count == 0 && ui_watching(),
    "A recording being watched keeps playing");
  press(UI_KEY_BACK, 1);
  failures += check_stop_live_closes_overlays();
  return failures;
}

static int check_web_recording_back(void) {
  int failures = 0;
  watch_from_live_list(0);
  ui_watch_recording_from_web(0);
  failures += expect_menu(ui_watching() && !ui_live_behind_menu(),
    "A web-started recording stops the channel and plays");
  press(UI_KEY_BACK, 1);
  failures += expect_menu(!ui_watching() && ui_recordings_page_showing(),
    "Back from a web-started recording lands on Recordings");
  ui_show_home();
  watch_from_live_list(0);
  press(UI_KEY_MENU, 1);
  ui_watch_recording_from_web(0);
  press(UI_KEY_BACK, 1);
  failures += expect_menu(ui_recordings_page_showing(),
    "Back from a web-started recording behind the menu lands on Recordings");
  ui_show_home();
  watch_from_live_list(0);
  press(UI_KEY_MENU, 1);
  ui_watch_recording(0, UI_RECORDING_PLAY);
  press(UI_KEY_BACK, 1);
  failures += expect_menu(!ui_watching() && !ui_recordings_page_showing(),
    "Back from a TV-started recording keeps its old landing");
  return failures;
}

static int check_menu_stops(int first_channel) {
  int failures = 0;
  press(UI_KEY_MENU, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 1);
  played_index = -1;
  press(UI_KEY_OK, 1);
  failures += expect_menu(ui_watching() && played_index >= 0 && played_index != first_channel,
    "OK on another channel tunes it");
  failures += expect_behind_menu(UI_KEY_MENU, "Menu after a zap keeps playing");
  press(UI_KEY_STOP, 1);
  failures += expect_menu(stop_count == 1 && !ui_live_behind_menu() && !ui_watching(),
    "Stop ends the channel behind the menu");
  watch_from_live_list(0);
  press(UI_KEY_MENU, 1);
  ui_player_update(UI_PLAYER_FAILED, "All tuners are busy");
  failures += expect_menu(!ui_live_behind_menu(), "A failure behind the menu clears it");
  watch_from_live_list(0);
  press(UI_KEY_MENU, 1);
  stop_count = 0;
  ui_watch_recording(0, UI_RECORDING_PLAY);
  failures += expect_menu(stop_count == 1 && ui_watching() && !ui_live_behind_menu(),
    "A recording stops the channel first");
  stop_count = 0;
  press(UI_KEY_BACK, 1);
  failures += expect_menu(stop_count == 1 && !ui_live_behind_menu(),
    "Back from a recording still stops it");
  failures += check_stop_live_for_recording();
  failures += check_web_recording_back();
  return failures;
}

static int expect_guide_rail(int passed, const char *what) {
  if (!passed) fprintf(stderr, "FAIL guide rail: %s\n", what);
  return passed ? 0 : 1;
}

static int check_guide_rail_focus(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_GUIDE);
  capture(display, directory, "23a-guide-rail-nothing-focused");
  int failures = expect_guide_rail(!ui_guide_summary_shown(), "no detail while the rail has focus");
  press(UI_KEY_RIGHT, 1);
  failures += expect_guide_rail(ui_guide_summary_shown(), "detail shows once the grid has focus");
  press(UI_KEY_LEFT, 2);
  failures += expect_guide_rail(!ui_guide_summary_shown(), "detail clears on return to the rail");
  failures += expect_guide_rail(text_shown(lv_screen_active(), "Tonight"),
    "the key hints show while the rail has focus");
  press(UI_KEY_RED, 1);
  failures += expect_guide_rail(ui_focus_in_content() && ui_guide_away_from_now(),
    "Red on the rail opens the past in the grid");
  capture(display, directory, "23b-guide-rail-red-past");
  press(UI_KEY_EXIT, 1);
  press(UI_KEY_BACK, 1);
  press(UI_KEY_FAST_FORWARD, 1);
  failures += expect_guide_rail(ui_focus_in_content() && ui_guide_away_from_now(),
    "Fast-forward on the rail moves the grid a day on");
  press(UI_KEY_EXIT, 1);
  press(UI_KEY_BACK, 1);
  press(UI_KEY_TEXT, 1);
  failures += expect_guide_rail(ui_search_showing(), "Text on the rail opens Search");
  press(UI_KEY_BACK, 1);
  failures += expect_guide_rail(!ui_search_showing(), "Back closes Search");
  return failures;
}

static int expect_guide_future(int passed, const char *what) {
  if (!passed) fprintf(stderr, "FAIL guide future: %s\n", what);
  return passed ? 0 : 1;
}

static void open_future_programme_in_grid(void) {
  ui_open_programme(sample_event_id(2, "Celebrity Escape"));
  ui_handle_key(UI_KEY_BACK);
}

static int left_presses_to_rail(void) {
  for (int presses = 1; presses <= 40; presses++) {
    ui_handle_key(UI_KEY_LEFT);
    if (!ui_focus_in_content()) return presses;
  }
  return 0;
}

static int check_guide_visit(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_GUIDE);
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_FAST_FORWARD);
  ui_handle_key(UI_KEY_BACK);
  ui_handle_key(UI_KEY_RIGHT);
  capture(display, directory, "29t-guide-moved-this-visit");
  int failures = expect_guide_future(ui_guide_away_from_now(),
    "a window the user moved to stays while the Guide stays selected");
  ui_handle_key(UI_KEY_BACK);
  ui_handle_key(UI_KEY_DOWN);
  ui_handle_key(UI_KEY_UP);
  ui_handle_key(UI_KEY_RIGHT);
  failures += expect_guide_future(!ui_guide_away_from_now(), "another section ends the visit");
  open_future_programme_in_grid();
  go_to_rail(RAIL_LIVE);
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_INFO);
  ui_handle_key(UI_KEY_BACK);
  go_to_rail(RAIL_GUIDE);
  ui_handle_key(UI_KEY_RIGHT);
  failures += expect_guide_future(!ui_guide_away_from_now(),
    "the guide opens at now after Live TV Info");
  return failures;
}

static int check_guide_future_window(lv_display_t *display, const char *directory) {
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  const struct ui_voice_result results[] = {
    {"Celebrity Escape", "Today 9:30pm \xc2\xb7 ABC TV", sample_event_id(2, "Celebrity Escape"),
      -1, 0, PROGRAMME_RESULT},
  };
  ui_voice_show_results("celebrity escape", results, 1);
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "29p-guide-voice-future-programme");
  int failures = expect_guide_future(ui_guide_details_open() && ui_guide_away_from_now(),
    "a future voice result opens the guide at its programme");
  ui_handle_key(UI_KEY_EXIT);
  capture(display, directory, "29q-guide-voice-future-exit");
  failures += expect_guide_future(!ui_guide_away_from_now() && ui_focus_in_content(),
    "Exit on a future programme returns the guide to now");
  open_future_programme_in_grid();
  ui_handle_key(UI_KEY_EXIT);
  failures += expect_guide_future(!ui_guide_away_from_now() && ui_focus_in_content(),
    "Exit in a future window returns to now");
  open_future_programme_in_grid();
  ui_handle_key(UI_KEY_GUIDE);
  failures += expect_guide_future(!ui_guide_away_from_now(),
    "Guide in a future window returns to now");
  open_future_programme_in_grid();
  ui_handle_key(UI_KEY_BACK);
  ui_handle_key(UI_KEY_RIGHT);
  capture(display, directory, "29r-guide-future-reentry");
  failures += expect_guide_future(!ui_guide_away_from_now(),
    "re-entering from the rail opens at now");
  open_future_programme_in_grid();
  ui_handle_key(UI_KEY_MENU);
  go_to_rail(RAIL_GUIDE);
  ui_handle_key(UI_KEY_RIGHT);
  failures += expect_guide_future(!ui_guide_away_from_now(),
    "the guide opens at now after the menu");
  open_future_programme_in_grid();
  const int presses = left_presses_to_rail();
  capture(display, directory, "29s-guide-future-left-to-rail");
  failures += expect_guide_future(presses > 0 && !ui_guide_away_from_now(),
    "Left from a future window reaches now and then the rail");
  failures += check_guide_visit(display, directory);
  watch_from_live_list(0);
  ui_voice_show_results("celebrity escape", results, 1);
  ui_handle_key(UI_KEY_OK);
  ui_handle_key(UI_KEY_EXIT);
  failures += expect_guide_future(!ui_guide_away_from_now(),
    "Exit on a future programme over live TV returns the guide to now");
  ui_handle_key(UI_KEY_EXIT);
  failures += expect_guide_future(ui_watching(), "a second Exit returns to live TV");
  ui_handle_key(UI_KEY_STOP);
  ui_show_home();
  return failures;
}

static void open_test_cricket_details(void) {
  go_to_rail(RAIL_GUIDE);
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_GUIDE);
  press(UI_KEY_CHANNEL_UP, 4);
  press(UI_KEY_DOWN, 3);
  ui_handle_key(UI_KEY_OK);
}

static void check_start_over(lv_display_t *display, const char *directory) {
  ui_show_home();
  load_guide_samples();
  const struct ui_guide_mark no_marks[1] = {0};
  ui_set_guide_marks(no_marks, 0);
  ui_watch_channel(2);
  ui_player_update(UI_PLAYER_PLAYING, "");
  ui_handle_key(UI_KEY_BACK);
  open_test_cricket_details();
  capture(display, directory, "22b-guide-start-over-other-channel");
  expect(text_contains_shown(lv_screen_active(), "Start over works only on the channel") &&
    !text_shown(lv_screen_active(), "Start over"), "start over: not on another channel");
  ui_handle_key(UI_KEY_BACK);
  ui_watch_channel(7);
  ui_player_update(UI_PLAYER_PLAYING, "");
  struct ui_timeshift timeshift = {.ready = 1, .speed = 1, .kept_since = SAMPLE_NOW - 20 * 60};
  ui_player_set_timeshift(&timeshift);
  ui_handle_key(UI_KEY_BACK);
  open_test_cricket_details();
  capture(display, directory, "22c-guide-start-over-not-kept");
  expect(text_contains_shown(lv_screen_active(), "Start over is not available. Rewind goes") &&
    text_contains_shown(lv_screen_active(), "7:12pm."),
    "start over: the details show how far back Rewind goes");
  ui_handle_key(UI_KEY_BACK);
  timeshift.kept_since = SAMPLE_NOW - 40 * 60;
  ui_player_set_timeshift(&timeshift);
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "22d-guide-start-over");
  expect(text_shown(lv_screen_active(), "Start over"), "start over: offered when the start is kept");
  skipped_seconds = 0;
  ui_handle_key(UI_KEY_OK);
  expect(ui_watching() && skipped_seconds == -32 * 60, "start over: plays from the start time");
  timeshift.shifted = 1;
  timeshift.behind_seconds = 32 * 60;
  timeshift.buffered_seconds = 40 * 60;
  ui_player_set_timeshift(&timeshift);
  capture(display, directory, "05n-live-started-over");
  expect(text_shown(lv_screen_active(), "Test Cricket \xc2\xb7 32:00 behind live"),
    "start over: the banner names the programme");
  ui_handle_key(UI_KEY_STOP);
  load_sample_recordings();
  add_recording("Test Cricket", "", "7 Sydney", 32 * 60, 7170, 0, 0);
  sample_recordings[sample_recording_count - 1].began_at = SAMPLE_NOW - 34 * 60;
  ui_set_recordings(sample_recordings, sample_recording_count);
  open_test_cricket_details();
  expect(text_shown(lv_screen_active(), "Start over"),
    "start over: offered from a recording in progress");
  ui_handle_key(UI_KEY_OK);
  expect(started_action == UI_RECORDING_START_OVER &&
    started_recording == sample_recording_count - 1, "start over: plays the recording in progress");
  ui_handle_key(UI_KEY_STOP);
  load_sample_recordings();
  ui_show_home();
}

static int check_menu_over_live(lv_display_t *display, const char *directory) {
  const int first_channel = watch_from_live_list(0);
  int failures = check_menu_resumes();
  press(UI_KEY_MENU, 1);
  capture_help(display, directory, "05p-help-menu-over-live");
  press(UI_KEY_STOP, 1);
  watch_from_live_list(0);
  capture_help(display, directory, "05q-help-watching-menu-keys");
  failures += check_menu_stops(first_channel);
  ui_show_home();
  return failures;
}

static int capture_live_menu_variants(lv_display_t *display, const char *directory) {
  ui_start_intro(0);
  capture_after(display, directory, "lm-00-intro-done", 8000);
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  capture(display, directory, "lm-0-watching");
  press(UI_KEY_MENU, 1);
  const struct live_menu_style styles[] = {
    {85, "Stop", "Stop TV", "lm-1-dim-85"},
    {92, "Stop", "Stop TV", "lm-2-dim-92"},
    {LIVE_MENU_DIM, "Stop", "Stop watching", "lm-3-stop-watching"},
    {LIVE_MENU_DIM, "Stop", "Stop TV", "lm-4-stop-tv"},
    {LIVE_MENU_DIM, "Back", "Return to TV", "lm-5-return-to-tv"},
  };
  for (size_t i = 0; i < sizeof styles / sizeof styles[0]; i++) {
    capture_live_menu_style(display, directory, &styles[i]);
  }
  ui_set_live_menu_style(LIVE_MENU_DIM, "Stop", "Stop TV");
  press(UI_KEY_GUIDE, 1);
  capture(display, directory, "lm-6-guide");
  go_to_rail(RAIL_SETTINGS);
  capture(display, directory, "lm-7-settings");
  press(UI_KEY_STOP, 1);
  capture(display, directory, "lm-8-after-stop");
  return ui_live_behind_menu() ? 1 : 0;
}

struct live_record_event {
  int channel;
  int minutes_in;
  int minutes_long;
  const char *title;
  int series;
};

static struct ui_guide live_record_guide;
static struct ui_guide_event live_record_events[16];
static char live_record_text[2048];

static uint32_t live_record_text_at(const char *text) {
  const uint32_t at = live_record_guide.text_size;
  snprintf(live_record_text + at, sizeof live_record_text - at, "%s", text);
  live_record_guide.text_size += (uint32_t)strlen(text) + 1;
  return at;
}

static void build_live_record_guide(void) {
  static const struct sample_channel channels[] = {
    {2, "ABC TV"}, {3, "SBS"}, {9, "9HD Sydney"}, {10, "10 HD"}, {22, "ABC Kids/ABC TV Plus"},
  };
  static const struct live_record_event events[] = {
    {0, 12, 30, "ABC News at Seven", 1}, {0, -18, 30, "Gardening Australia", 1},
    {1, 72, 30, "SBS World News", 1}, {1, 42, 60, "Mastermind Australia", 1},
    {1, -18, 60, "Insight", 1},
    {2, 12, 30, "A Current Affair", 1}, {2, -18, 90, "The Block", 1},
    {3, 24, 60, "Gogglebox Australia", 1}, {3, -36, 60, "The Project", 1},
    {4, 2, 7, "Bluey", 1}, {4, -5, 10, "Peppa Pig", 1},
  };
  memset(&live_record_guide, 0, sizeof live_record_guide);
  live_record_guide.live = 1;
  live_record_guide.text = live_record_text;
  live_record_guide.text_size = 1;
  live_record_guide.events = live_record_events;
  live_record_guide.channel_count = (int)(sizeof channels / sizeof channels[0]);
  for (int c = 0; c < live_record_guide.channel_count; c++) {
    struct ui_guide_channel *channel = &live_record_guide.channels[c];
    channel->number = channels[c].number;
    snprintf(channel->name, sizeof channel->name, "%s", channels[c].name);
    channel->first_event = live_record_guide.event_count;
    for (size_t e = 0; e < sizeof events / sizeof events[0]; e++) {
      if (events[e].channel != c) continue;
      struct ui_guide_event *event = &live_record_events[live_record_guide.event_count++];
      event->start = SAMPLE_NOW - events[e].minutes_in * 60;
      event->stop = event->start + events[e].minutes_long * 60;
      event->id = 9000 + (uint32_t)e;
      event->title = live_record_text_at(events[e].title);
      event->channel = (uint16_t)c;
      event->flags = events[e].series ? UI_GUIDE_HAS_SERIES : 0;
      channel->event_count++;
    }
  }
}

static void live_record_marks(int state, int series) {
  const struct ui_guide_mark gogglebox = {9007, (uint8_t)state, (uint8_t)series};
  ui_set_guide_marks(&gogglebox, state ? 1 : 0);
}

static void live_record_banner(lv_display_t *display, const char *directory, const char *name) {
  run_for(RECORD_PRESS_SETTLE_MS);
  ui_handle_key(UI_KEY_INFO);
  capture(display, directory, name);
}

static void live_record_press(lv_display_t *display, const char *directory, const char *name) {
  run_for(RECORD_PRESS_SETTLE_MS);
  ui_handle_key(UI_KEY_RECORD);
  capture(display, directory, name);
}

static int capture_live_record_mockup(lv_display_t *display, const char *directory) {
  static const struct ui_channel channels[] = {
    {2, "ABC TV", "Now: ABC News at Seven", "Next: Gardening Australia", "",
      UI_DEFINITION_SD, AIRING(12, 30)},
    {3, "SBS", "Now: Mastermind Australia", "Next: Insight", "",
      UI_DEFINITION_SD, AIRING(42, 60)},
    {9, "9HD Sydney", "Now: A Current Affair", "Next: The Block", "",
      UI_DEFINITION_HD, AIRING(12, 30)},
    {10, "10 HD", "Now: Gogglebox Australia", "Next: The Project", "",
      UI_DEFINITION_HD, AIRING(24, 60)},
    {22, "ABC Kids/ABC TV Plus", "Now: Bluey", "Next: Peppa Pig", "",
      UI_DEFINITION_SD, AIRING(2, 7)},
    {44, "Racing.com", "", "", "", UI_DEFINITION_SD, NOT_AIRING},
  };
  const struct ui_audio_choices subtitles = {1, 0, 1, {"English"}, 1};
  build_live_record_guide();
  show_clock(SAMPLE_NOW, 0);
  ui_set_channel_filter(UI_CHANNEL_FILTER_ALL);
  ui_set_channels(channels, (int)(sizeof channels / sizeof channels[0]));
  ui_set_guide(&live_record_guide);
  live_record_marks(0, 0);
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  ui_player_set_audio_choices(&subtitles);
  live_record_banner(display, directory, "lr-01-banner-record-hint");
  live_record_press(display, directory, "lr-02a-first-press-banner");
  live_record_marks(0, 0);
  ui_set_live_record_style(0, 1);
  run_for(6000);
  live_record_press(display, directory, "lr-02b-first-press-corner");
  ui_set_live_record_style(0, 0);
  run_for(6000);
  live_record_marks(UI_GUIDE_RECORDING, 0);
  live_record_press(display, directory, "lr-03a-second-press-series");
  ui_set_live_record_style(1, 0);
  live_record_banner(display, directory, "lr-03b-hint-names-state");
  ui_set_live_record_style(0, 0);
  live_record_press(display, directory, "lr-04-third-press-stop");
  ui_handle_key(UI_KEY_BACK);
  live_record_marks(UI_GUIDE_RECORDING, 0);
  press(UI_KEY_UP, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  press(UI_KEY_DOWN, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  live_record_banner(display, directory, "lr-05-tuned-in-recording");
  run_for(RECORD_PRESS_SETTLE_MS);
  ui_handle_key(UI_KEY_STOP);
  capture(display, directory, "lr-11-stop-key-stops-recording");
  live_record_marks(0, 0);
  struct ui_live_record_clash clash = {.channel_number = 10, .tuners = 4, .count = 2};
  snprintf(clash.title, sizeof clash.title, "Gogglebox Australia");
  snprintf(clash.channel, sizeof clash.channel, "10 HD");
  snprintf(clash.other_titles[0], sizeof clash.other_titles[0], "ABC News at Seven");
  snprintf(clash.other_channels[0], sizeof clash.other_channels[0], "ABC TV");
  snprintf(clash.other_titles[1], sizeof clash.other_titles[1], "Mastermind Australia");
  snprintf(clash.other_channels[1], sizeof clash.other_channels[1], "SBS");
  run_for(6000);
  ui_show_live_record_clash(&clash);
  pass_key_guard();
  capture(display, directory, "lr-06-no-tuner-free");
  ui_handle_key(UI_KEY_BACK);
  press(UI_KEY_UP, 2);
  ui_player_update(UI_PLAYER_PLAYING, "");
  live_record_press(display, directory, "lr-07-no-guide-data");
  ui_handle_key(UI_KEY_BACK);
  press(UI_KEY_UP, 2);
  ui_player_update(UI_PLAYER_PLAYING, "");
  const struct ui_timeshift rewound = {1, 1, 1, 1, 50 * 60, 55 * 60, 0, 0};
  ui_player_set_timeshift(&rewound);
  live_record_press(display, directory, "lr-08-rewound-show-finished");
  ui_handle_key(UI_KEY_BACK);
  const struct ui_timeshift live = {1, 0, 0, 1, 0, 0, 0, 0};
  ui_player_set_timeshift(&live);
  press(UI_KEY_DOWN, 3);
  ui_player_update(UI_PLAYER_PLAYING, "");
  const struct ui_guide_mark bluey = {9009, UI_GUIDE_RECORDING, 1};
  ui_set_guide_marks(&bluey, 1);
  live_record_banner(display, directory, "lr-10-long-name-series");
  live_record_marks(0, 0);
  ui_set_channels(channels, (int)(sizeof channels / sizeof channels[0]));
  ui_handle_key(UI_KEY_MENU);
  run_for(500);
  ui_handle_key(UI_KEY_RIGHT);
  press(UI_KEY_UP, 2);
  live_record_press(display, directory, "lr-09-channel-list-record");
  return 0;
}

static int live_info_build_guide(void) {
  static const struct sample_channel channels[] = {
    {2, "ABC TV"}, {9, "9HD Sydney"}, {10, "10 HD"},
  };
  struct live_info_event {
    int channel;
    int minutes_in;
    int minutes_long;
    const char *title;
    const char *subtitle;
    const char *description;
    uint8_t rating;
    uint8_t advice;
  };
  static const struct live_info_event events[] = {
    {0, 12, 30, "ABC News at Seven", "", "", UI_RATING_NONE, 0},
    {1, 12, 30, "A Current Affair", "", "", UI_RATING_PG, 0},
    {2, 32, 60, "Big Wave Season", "The Dawn Patrol",
      "Local champions and one fearless rookie chase the biggest swell of the winter, with the "
      "best rides from dawn to dusk. A storm front out at sea brings a set of waves taller than "
      "a house to the north reef.",
      UI_RATING_PG, UI_ADVICE_LANGUAGE},
    {2, -28, 60, "Gogglebox Australia", "", "", UI_RATING_M, 0},
  };
  memset(&live_record_guide, 0, sizeof live_record_guide);
  live_record_guide.live = 1;
  live_record_guide.text = live_record_text;
  live_record_guide.text_size = 1;
  live_record_guide.events = live_record_events;
  live_record_guide.channel_count = (int)(sizeof channels / sizeof channels[0]);
  for (int c = 0; c < live_record_guide.channel_count; c++) {
    struct ui_guide_channel *channel = &live_record_guide.channels[c];
    channel->number = channels[c].number;
    snprintf(channel->name, sizeof channel->name, "%s", channels[c].name);
    channel->first_event = live_record_guide.event_count;
    for (size_t e = 0; e < sizeof events / sizeof events[0]; e++) {
      if (events[e].channel != c) continue;
      struct ui_guide_event *event = &live_record_events[live_record_guide.event_count++];
      event->start = SAMPLE_NOW - events[e].minutes_in * 60;
      event->stop = event->start + events[e].minutes_long * 60;
      event->id = 9100 + (uint32_t)e;
      event->title = live_record_text_at(events[e].title);
      event->subtitle = events[e].subtitle[0] ? live_record_text_at(events[e].subtitle) : 0;
      event->description = events[e].description[0]
        ? live_record_text_at(events[e].description)
        : 0;
      event->rating = events[e].rating;
      event->advice = events[e].advice;
      event->channel = (uint16_t)c;
      event->flags = UI_GUIDE_HAS_SERIES;
      channel->event_count++;
    }
  }
  return 2;
}

#define LIVE_INFO_FRAME_MS 33
#define LIVE_INFO_FRAMES 10

static void live_info_deliver_episode(int with_picture, const char *episode) {
  struct ui_programme_details details = {
    imagery_requested_event, "", with_picture ? imagery_picture : NULL, NULL, 1,
  };
  snprintf(details.episode, sizeof details.episode, "%s", episode);
  ui_set_programme_details(&details);
}

static void live_info_deliver(int with_picture) {
  live_info_deliver_episode(with_picture, "Season 3, Episode 12");
}

static void live_info_strip(lv_display_t *display, const char *directory, const char *prefix) {
  char name[64];
  for (int frame = 0; frame <= LIVE_INFO_FRAMES; frame++) {
    snprintf(name, sizeof name, "%s-%02d", prefix, frame);
    capture_after(display, directory, name, frame ? LIVE_INFO_FRAME_MS : 0);
  }
}

static void live_info_open(int with_picture) {
  ui_handle_key(UI_KEY_INFO);
  run_for(300);
  ui_handle_key(UI_KEY_INFO);
  live_info_deliver(with_picture);
  run_for(400);
}

static void live_info_reset(void) {
  if (ui_live_details_showing()) ui_handle_key(UI_KEY_BACK);
  run_for(6400);
}

static void live_info_tune(int number) {
  ui_watch_channel(number);
  ui_player_update(UI_PLAYER_PLAYING, "");
  run_for(6000);
}

static void check_live_info_motion(lv_display_t *display, const char *directory) {
  ui_handle_key(UI_KEY_INFO);
  run_for(300);
  expect(text_shown(lv_screen_active(), "More"), "live info: the first Info press hints More");
  capture(display, directory, "li-01-banner");
  ui_handle_key(UI_KEY_INFO);
  live_info_deliver(1);
  live_info_strip(display, directory, "li-grow");
  expect(ui_live_details_showing(), "live info: the second Info press opens the details");
  expect(ui_live_info_picture_shown(), "live info: the programme picture shows");
  run_for(400);
  capture(display, directory, "li-02-details");
  ui_show_caption("Here comes the big set\nright on the reef");
  run_for(100);
  expect(ui_subtitles_bottom() <= ui_banner_top(), "live info: subtitles sit above the details");
  capture(display, directory, "li-03-details-subtitles");
  ui_show_caption("");
  ui_handle_key(UI_KEY_BACK);
  live_info_strip(display, directory, "li-shrink");
  run_for(100);
  expect(!ui_live_details_showing(), "live info: Back closes the details");
  expect(text_shown(lv_screen_active(), "More"), "live info: Back returns to the banner");
}

static void check_live_info_keys(lv_display_t *display, const char *directory) {
  live_info_reset();
  live_info_open(1);
  ui_handle_key(UI_KEY_INFO);
  run_for(400);
  expect(!ui_live_details_showing(), "live info: a third Info press closes the details");
  live_info_reset();
  live_info_open(1);
  run_for(30000);
  expect(!ui_live_details_showing(), "live info: the details close after 30 s");
  expect(text_shown(lv_screen_active(), "Now: Big Wave Season"),
    "live info: the banner stays after the 30 s close");
  run_for(5500);
  expect(!text_shown(lv_screen_active(), "Now: Big Wave Season"),
    "live info: the banner hides 5 s after the details close");
  live_info_open(1);
  run_for(RECORD_PRESS_SETTLE_MS);
  ui_handle_key(UI_KEY_RECORD);
  run_for(400);
  expect(ui_live_details_showing(), "live info: R records and keeps the details open");
  expect(text_shown(lv_screen_active(), "Record series"), "live info: R again offers the series");
  capture(display, directory, "li-04-recording");
  ui_set_guide_marks(NULL, 0);
  ui_handle_key(UI_KEY_UP);
  run_for(400);
  expect(!ui_live_details_showing(), "live info: changing channel drops back to the banner");
}

static void check_live_info_gaps(lv_display_t *display, const char *directory) {
  live_info_reset();
  live_info_tune(10);
  live_info_open(0);
  expect(ui_live_details_showing() && !ui_live_info_picture_shown(),
    "live info: without a picture the tile shows");
  capture(display, directory, "li-05-no-picture");
  live_info_reset();
  live_info_tune(9);
  live_info_open(0);
  expect(ui_live_details_showing(), "live info: a programme without a synopsis still opens");
  capture(display, directory, "li-06-no-synopsis");
  live_info_reset();
}

static void expect_hints_centred(const char *what, int *counts_seen) {
  const int count = ui_banner_hint_count();
  const int offset = ui_banner_hint_offset();
  char message[128];
  if (count < 1 || count > 4) return;
  *counts_seen |= 1 << count;
  snprintf(message, sizeof message, "live info: %d hints centred (%s), offset %d", count, what,
    offset);
  expect(offset >= -1 && offset <= 1, message);
  snprintf(message, sizeof message, "live info: text centred beside %d hints (%s), offset %d",
    count, what, ui_banner_text_offset());
  expect(ui_banner_text_offset() >= -1 && ui_banner_text_offset() <= 1, message);
  snprintf(message, sizeof message, "live info: spinner clear of %d hints (%s)", count, what);
  expect(ui_banner_spinner_clear(), message);
}

struct hint_variant {
  int number;
  int subtitles_on;
  uint32_t recording_event;
  int guide_present;
  int manual_recording;
};

static void check_hint_variant(lv_display_t *display, const char *directory, int index,
  const struct hint_variant *variant, int *counts_seen) {
  static const struct ui_audio_choices with_subtitles = {1, 0, 1, {"English"}, 1};
  static const struct ui_audio_choices without_subtitles = {1, 0, 0, {"English"}, 1};
  const struct ui_guide_mark mark = {variant->recording_event, UI_GUIDE_RECORDING, 0};
  char name[64];
  ui_player_set_audio_choices(variant->subtitles_on ? &with_subtitles : &without_subtitles);
  ui_set_guide(variant->guide_present ? &live_record_guide : NULL);
  ui_set_guide_marks(&mark, variant->recording_event ? 1 : 0);
  ui_set_live_manual_recording(variant->number, variant->manual_recording ? SAMPLE_NOW + 1800 : 0);
  ui_watch_channel(variant->number);
  run_for(5300);
  expect(ui_banner_spinner_shown(), "live info: the spinner shows while tuning is slow");
  expect_hints_centred("closed, tuning", counts_seen);
  snprintf(name, sizeof name, "hc-%02d-tuning", index);
  capture(display, directory, name);
  ui_handle_key(UI_KEY_INFO);
  run_for(1000);
  expect_hints_centred("open, tuning", counts_seen);
  snprintf(name, sizeof name, "hc-%02d-tuning-open", index);
  capture(display, directory, name);
  ui_handle_key(UI_KEY_BACK);
  ui_player_update(UI_PLAYER_PLAYING, "");
  run_for(6000);
  run_for(RECORD_PRESS_SETTLE_MS);
  ui_handle_key(UI_KEY_INFO);
  run_for(300);
  expect_hints_centred("closed", counts_seen);
  snprintf(name, sizeof name, "hc-%02d-closed", index);
  capture(display, directory, name);
  ui_handle_key(UI_KEY_INFO);
  run_for(1000);
  expect_hints_centred("open", counts_seen);
  snprintf(name, sizeof name, "hc-%02d-open", index);
  capture(display, directory, name);
  live_info_reset();
}

struct banner_snapshot {
  int top;
  int text_offset;
};

static struct banner_snapshot banner_snapshot(void) {
  return (struct banner_snapshot){ui_banner_top(), ui_banner_text_offset()};
}

static void expect_banner_still(const struct banner_snapshot *before, const char *what) {
  const struct banner_snapshot after = banner_snapshot();
  char message[160];
  snprintf(message, sizeof message, "live info: %s keeps the banner still (top %d to %d, text "
    "%d to %d)", what, before->top, after.top, before->text_offset, after.text_offset);
  expect(before->top == after.top && before->text_offset == after.text_offset, message);
}

static void check_late_arrivals(lv_display_t *display, const char *directory) {
  static const struct ui_audio_choices with_subtitles = {1, 0, 1, {"English"}, 1};
  static const struct ui_audio_choices without_subtitles = {1, 0, 0, {"English"}, 1};
  live_info_reset();
  ui_player_set_audio_choices(&without_subtitles);
  live_info_tune(10);
  ui_handle_key(UI_KEY_INFO);
  run_for(300);
  struct banner_snapshot resting = banner_snapshot();
  capture(display, directory, "late-01-resting-before-subtitles");
  ui_player_set_audio_choices(&with_subtitles);
  run_for(500);
  expect(text_shown(lv_screen_active(), "Subtitles"), "live info: late subtitles add the hint");
  expect_banner_still(&resting, "late subtitles at rest");
  capture(display, directory, "late-02-resting-after-subtitles");
  struct banner_snapshot rest_with_subtitles = banner_snapshot();
  ui_handle_key(UI_KEY_INFO);
  live_info_deliver(1);
  run_for(800);
  expect(ui_banner_text_offset() == rest_with_subtitles.text_offset,
    "live info: the header text keeps its height on open");
  ui_handle_key(UI_KEY_BACK);
  run_for(800);
  ui_player_set_audio_choices(&without_subtitles);
  ui_handle_key(UI_KEY_INFO);
  run_for(300);
  ui_handle_key(UI_KEY_INFO);
  live_info_deliver(1);
  run_for(800);
  struct banner_snapshot open = banner_snapshot();
  capture(display, directory, "late-03-open-before-subtitles");
  ui_player_set_audio_choices(&with_subtitles);
  run_for(100);
  expect_banner_still(&open, "late subtitles while open");
  capture(display, directory, "late-04-open-after-subtitles");
  live_info_reset();
  ui_handle_key(UI_KEY_INFO);
  run_for(300);
  ui_handle_key(UI_KEY_INFO);
  run_for(800);
  open = banner_snapshot();
  printf("live info: open before details, top %d\n", open.top);
  capture(display, directory, "late-05-open-before-details");
  live_info_deliver(1);
  run_for(100);
  printf("live info: open after details, top %d\n", ui_banner_top());
  capture(display, directory, "late-06-open-after-details");
  live_info_reset();
}

static void check_live_info_hint_centre(lv_display_t *display, const char *directory) {
  static const struct hint_variant variants[] = {
    {10, 0, 0, 0, 1}, {9, 1, 0, 0, 1}, {10, 1, 0, 1, 0}, {9, 0, 0, 1, 0},
    {10, 0, 9102, 1, 0}, {9, 1, 9101, 1, 0}, {10, 1, 9102, 1, 0}, {2, 0, 0, 1, 0},
  };
  int counts_seen = 0;
  for (size_t v = 0; v < sizeof variants / sizeof variants[0]; v++) {
    check_hint_variant(display, directory, (int)v, &variants[v], &counts_seen);
  }
  expect((counts_seen & 0x1e) == 0x1e, "live info: hint checks covered 1 to 4 hints");
  printf("live info: hint counts seen mask %d\n", counts_seen);
  ui_set_guide(&live_record_guide);
  ui_set_guide_marks(NULL, 0);
  ui_set_live_manual_recording(10, 0);
  ui_set_live_manual_recording(9, 0);
  live_info_tune(10);
}

static int label_text_has(lv_obj_t *object, const char *needle) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return 0;
  if (lv_obj_check_type(object, &lv_label_class) && strstr(lv_label_get_text(object), needle)) {
    return 1;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    if (label_text_has(lv_obj_get_child(object, i), needle)) return 1;
  }
  return 0;
}

static struct ui_guide_event *live_record_event_by_id(uint32_t id) {
  for (int i = 0; i < live_record_guide.event_count; i++) {
    if (live_record_events[i].id == id) return &live_record_events[i];
  }
  return NULL;
}

struct edge_case {
  const char *name;
  int number;
  const char *channel_name;
  const char *title;
  const char *subtitle;
  const char *synopsis;
  const char *next_title;
  int rating;
  int recording;
  int subtitles_on;
  unsigned advice;
  int numbered;
};

static const char EDGE_LONG_SYNOPSIS[] =
  "A very long synopsis that keeps going well past four lines so that the details card must cut "
  "it at a word boundary and finish with an ellipsis, because nobody wants a sentence about "
  "surfers, storms, reef passes, rescue boats, sponsors, rivals and a rookie who forgot her "
  "board to run off the bottom of the screen or leave one lonely word on the last line of the "
  "paragraph for the viewer to puzzle over while the broadcast carries on without them.";

static void check_edge_case(lv_display_t *display, const char *directory, int index,
  const struct edge_case *edge) {
  static const struct ui_audio_choices with_subtitles = {1, 0, 1, {"English"}, 1};
  static const struct ui_audio_choices without_subtitles = {1, 0, 0, {"English"}, 1};
  struct ui_channel channels[] = {
    {2, "ABC TV", "Now: ABC News at Seven", "Next: Gardening Australia", "",
      UI_DEFINITION_SD, AIRING(12, 30)},
    {9, "9HD Sydney", "Now: A Current Affair", "Next: The Block", "",
      UI_DEFINITION_HD, AIRING_TIMES(12, 30), 0, UI_RATING_PG, 0, 0, 0, 0},
    {.number = edge->number, .now = "Now: x", .next = "Next: y",
      .definition = UI_DEFINITION_HD, AIRING_TIMES(32, 60), .now_rating = edge->rating},
  };
  snprintf(channels[2].name, sizeof channels[2].name, "%s", edge->channel_name);
  const struct ui_guide_mark mark = {9102, UI_GUIDE_RECORDING, 0};
  char name[64];
  live_info_build_guide();
  struct ui_guide_event *now = live_record_event_by_id(9102);
  struct ui_guide_event *next = live_record_event_by_id(9103);
  live_record_guide.channels[2].number = edge->number;
  now->title = live_record_text_at(edge->title);
  now->subtitle = edge->subtitle[0] ? live_record_text_at(edge->subtitle) : 0;
  now->description = edge->synopsis[0] ? live_record_text_at(edge->synopsis) : 0;
  now->rating = (uint8_t)edge->rating;
  now->advice = (uint8_t)edge->advice;
  if (edge->next_title[0]) next->title = live_record_text_at(edge->next_title);
  else live_record_guide.channels[2].event_count = 1;
  expect(live_record_guide.text_size < sizeof live_record_text, "live info: edge text fits");
  ui_set_channels(channels, (int)(sizeof channels / sizeof channels[0]));
  ui_set_guide(&live_record_guide);
  ui_set_guide_marks(edge->recording ? &mark : NULL, edge->recording ? 1 : 0);
  ui_player_set_audio_choices(edge->subtitles_on ? &with_subtitles : &without_subtitles);
  ui_watch_channel(edge->number == 10 ? 9 : 2);
  run_for(300);
  ui_watch_channel(edge->number);
  run_for(5300);
  expect(ui_banner_spinner_clear(), "live info: edge spinner clear");
  snprintf(name, sizeof name, "edge-%02d-%s-tuning", index, edge->name);
  capture(display, directory, name);
  ui_player_update(UI_PLAYER_PLAYING, "");
  run_for(6000);
  run_for(RECORD_PRESS_SETTLE_MS);
  ui_handle_key(UI_KEY_INFO);
  run_for(300);
  expect_hints_centred(edge->name, &(int){0});
  expect(!label_text_has(lv_screen_active(), " \xe2\x80\xa6"), "live info: no space before …");
  expect(!label_text_has(lv_screen_active(), "..."), "live info: no three-dot truncation");
  snprintf(name, sizeof name, "edge-%02d-%s-closed", index, edge->name);
  capture(display, directory, name);
  ui_handle_key(UI_KEY_INFO);
  live_info_deliver_episode(0, edge->numbered ? "Season 3, Episode 12" : "");
  run_for(500);
  expect_hints_centred(edge->name, &(int){0});
  expect(!label_text_has(lv_screen_active(), " \xe2\x80\xa6"), "live info: no space before …");
  expect(!label_text_has(lv_screen_active(), "..."), "live info: no three-dot truncation");
  if (edge->advice == 0xFF) {
    expect(label_text_has(lv_screen_active(), "\xe2\x80\xa6"), "live info: long advice is cut");
    expect(text_shown(lv_screen_active(), "M"),"live info: the chip stays in the header");
  }
  snprintf(name, sizeof name, "edge-%02d-%s-open", index, edge->name);
  capture(display, directory, name);
  live_info_reset();
}

static void check_live_info_edge_cases(lv_display_t *display, const char *directory) {
  static const struct edge_case cases[] = {
    {"long-all", 10, "The Very Long Channel Name Network HD Sydney Metro",
      "An Extraordinarily Long Programme Title That Cannot Possibly Fit On One Line Of The Banner",
      "Season 12 Episode 34 · An Equally Long Episode Title That Goes On And On For Quite A While",
      EDGE_LONG_SYNOPSIS,
      "A Remarkably Long Title For The Next Programme That Also Cannot Fit On A Single Line", 4, 1, 1,
      UI_ADVICE_LANGUAGE, 1},
    {"missing", 10, "10 HD", "Plain Show", "", "", "", 0, 0, 0, 0, 0},
    {"three-digit", 101, "Seven Gold Brisbane", "Big Wave Season", "The Dawn Patrol",
      "Short synopsis.", "Gogglebox Australia", 4, 0, 1, UI_ADVICE_LANGUAGE, 1},
    {"recording-long", 10, "10 HD", "A Recording Whose Title Is Far Too Long To Sit Beside Four Hints",
      "", "Short synopsis.", "Gogglebox Australia", 4, 1, 1, UI_ADVICE_LANGUAGE, 1},
    {"long-advice", 10, "10 HD", "Late Night Movie", "", "Short synopsis.", "News", 4, 0, 0,
      0xFF, 0},
  };
  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    check_edge_case(display, directory, (int)i, &cases[i]);
  }
  live_info_build_guide();
  live_info_tune(10);
}

#define HOLD_FRAMES 90
#define HOLD_FRAME_MS 10
#define OTHER_EVENT_ID 1

struct grow_trace {
  int rest_top;
  int start_ms;
  int moved_back;
  int final_top;
};

static void paint_test_picture(void) {
  const int width = ui_px(UI_PICTURE_WIDTH);
  const int height = ui_px(UI_PICTURE_HEIGHT);
  for (int y = 0; y < height; y++) {
    for (int x = 0; x < width; x++) {
      const uint32_t red = (uint32_t)(40 + 180 * x / width);
      const uint32_t green = (uint32_t)(60 + 120 * y / height);
      imagery_picture[y * width + x] = 0xFF000000u | red << 16 | green << 8 | 0xC0u;
    }
  }
}

static void forget_live_details(void) {
  const struct ui_programme_details other = {OTHER_EVENT_ID, "", NULL, NULL, 1};
  ui_set_programme_details(&other);
  ui_set_programme_handler(note_programme_request);
}

static void deliver_live_details(const char *episode, int with_picture, int finished) {
  struct ui_programme_details details = {
    imagery_requested_event, "", with_picture ? imagery_picture : NULL, NULL, finished,
  };
  snprintf(details.episode, sizeof details.episode, "%s", episode);
  ui_set_programme_details(&details);
}

static void press_info_twice(void) {
  ui_handle_key(UI_KEY_INFO);
  run_for(300);
  ui_handle_key(UI_KEY_INFO);
}

static void capture_grow_frame(lv_display_t *display, const char *directory, const char *prefix,
  const char *moment) {
  char name[64];
  snprintf(name, sizeof name, "%s-%s", prefix, moment);
  capture_after(display, directory, name, 0);
}

static struct grow_trace trace_grow(lv_display_t *display, const char *directory,
  const char *prefix, int deliver_at_ms) {
  struct grow_trace trace = {ui_banner_top(), -1, 0, 0};
  int last_top = trace.rest_top;
  for (int frame = 0; frame <= HOLD_FRAMES; frame++) {
    const int ms = frame * HOLD_FRAME_MS;
    if (ms == deliver_at_ms) deliver_live_details("Episode 6 of Season 3", 0, 0);
    if (frame) run_for(HOLD_FRAME_MS);
    const int top = ui_banner_top();
    if (trace.start_ms < 0 && top != trace.rest_top) {
      trace.start_ms = ms;
      capture_grow_frame(display, directory, prefix, "grow-start");
    }
    if (trace.start_ms >= 0 && ms == trace.start_ms + 140) {
      capture_grow_frame(display, directory, prefix, "mid-grow");
    }
    if (top > last_top) trace.moved_back = 1;
    last_top = top;
  }
  run_for(1000);
  trace.final_top = ui_banner_top();
  if (trace.final_top != last_top) trace.moved_back = 1;
  capture_grow_frame(display, directory, prefix, "open");
  return trace;
}

static void expect_steady_grow(const struct grow_trace *trace, const char *what) {
  char message[160];
  snprintf(message, sizeof message, "details hold: %s grows in one move (start %d ms)", what,
    trace->start_ms);
  expect(trace->start_ms >= 0 && !trace->moved_back, message);
  printf("details hold: %s rest top %d, grow starts at %d ms, final top %d\n", what,
    trace->rest_top, trace->start_ms, trace->final_top);
}

static void check_prefetched_open(lv_display_t *display, const char *directory) {
  live_info_reset();
  forget_live_details();
  programme_request_count = 0;
  live_info_tune(9);
  expect(programme_request_count == 1, "details hold: watching for 2 s prefetches the details");
  deliver_live_details("Episode 6 of Season 3", 1, 1);
  ui_handle_key(UI_KEY_INFO);
  run_for(300);
  capture_after(display, directory, "hold-a-banner", 0);
  ui_handle_key(UI_KEY_INFO);
  expect(ui_live_info_picture_shown() && ui_live_info_picture_opa() == LV_OPA_COVER,
    "picture fade: a prefetched picture is solid on the first frame");
  const struct grow_trace trace = trace_grow(display, directory, "hold-a", -1);
  expect(trace.start_ms >= 0 && trace.start_ms <= 20,
    "details hold: prefetched details open at once");
  expect_steady_grow(&trace, "prefetched");
  expect(label_text_has(lv_screen_active(), "Episode 6 of Season 3"),
    "details hold: the prefetched episode line shows");
}

static void check_held_open(lv_display_t *display, const char *directory) {
  live_info_reset();
  forget_live_details();
  live_info_tune(9);
  forget_live_details();
  press_info_twice();
  const int rest_top = ui_banner_top();
  capture_after(display, directory, "hold-b-banner", 0);
  run_for(200);
  expect(ui_banner_top() == rest_top, "details hold: the banner waits for the details");
  capture_after(display, directory, "hold-b-waiting-200ms", 0);
  run_for(90);
  const struct grow_trace trace = trace_grow(display, directory, "hold-b", 10);
  expect(trace.start_ms >= 10 && trace.start_ms <= 30,
    "details hold: the grow starts when the details arrive at 300 ms");
  expect_steady_grow(&trace, "details at 300 ms");
  expect(label_text_has(lv_screen_active(), "Episode 6 of Season 3"),
    "details hold: the held episode line shows");
}

static void check_hold_limit(lv_display_t *display, const char *directory) {
  live_info_reset();
  forget_live_details();
  live_info_tune(9);
  forget_live_details();
  press_info_twice();
  const struct grow_trace trace = trace_grow(display, directory, "hold-c", -1);
  char message[128];
  snprintf(message, sizeof message, "details hold: without details the grow starts at 500 ms "
    "(%d ms)", trace.start_ms);
  expect(trace.start_ms >= 480 && trace.start_ms <= 520, message);
  expect_steady_grow(&trace, "no details");
  deliver_live_details("Episode 6 of Season 3", 0, 1);
  run_for(100);
  printf("details hold: details after the hold move the top from %d to %d\n", trace.final_top,
    ui_banner_top());
  capture_after(display, directory, "hold-c-details-after-hold", 0);
}

static void check_surfing_prefetch(lv_display_t *display, const char *directory) {
  static const int surf[] = {2, 9, 10, 2, 9};
  live_info_reset();
  forget_live_details();
  programme_request_count = 0;
  for (size_t i = 0; i < sizeof surf / sizeof surf[0]; i++) {
    ui_watch_channel(surf[i]);
    ui_player_update(UI_PLAYER_PLAYING, "");
    run_for(1500);
  }
  char message[128];
  snprintf(message, sizeof message, "details hold: surfing sends no prefetch (%d sent)",
    programme_request_count);
  expect(programme_request_count == 0, message);
  run_for(1000);
  expect(programme_request_count == 1, "details hold: settling on a channel prefetches once");
  capture_after(display, directory, "hold-d-settled", 0);
  run_for(5000);
  expect(programme_request_count == 1, "details hold: the prefetch is not repeated");
}

static void check_details_hold(lv_display_t *display, const char *directory) {
  static const struct ui_audio_choices without_subtitles = {1, 0, 0, {"English"}, 1};
  ui_player_set_audio_choices(&without_subtitles);
  if (!imagery_picture[0]) paint_test_picture();
  live_record_event_by_id(9101)->description = live_record_text_at("The panel looks at the "
    "week in politics, then a family fights a council over a fence that blocks the beach.");
  ui_set_guide(&live_record_guide);
  check_prefetched_open(display, directory);
  check_held_open(display, directory);
  check_hold_limit(display, directory);
  check_surfing_prefetch(display, directory);
  live_info_reset();
  live_info_tune(10);
}

static void capture_fade(lv_display_t *display, const char *directory, const char *prefix,
  int (*opa)(void)) {
  static const int moments[] = {0, 125, 250};
  char name[64];
  int elapsed = 0;
  for (size_t i = 0; i < sizeof moments / sizeof moments[0]; i++) {
    snprintf(name, sizeof name, "%s-%03dms", prefix, moments[i]);
    capture_after(display, directory, name, moments[i] - elapsed);
    printf("%s opacity %d\n", name, opa());
    elapsed = moments[i];
  }
}

static void check_fade_during_grow(lv_display_t *display, const char *directory) {
  forget_live_details();
  press_info_twice();
  run_for(100);
  deliver_live_details("Episode 6 of Season 3", 0, 0);
  run_for(100);
  deliver_live_details("Episode 6 of Season 3", 1, 1);
  expect(ui_live_info_picture_shown() && ui_live_info_picture_opa() == LV_OPA_TRANSP,
    "picture fade: a picture arriving during the grow starts clear");
  capture_fade(display, directory, "fade-live-during-grow", ui_live_info_picture_opa);
  run_for(20);
  expect(ui_live_info_picture_opa() == LV_OPA_COVER,
    "picture fade: a picture arriving during the grow is solid after 250 ms");
  const int open_top = ui_banner_top();
  run_for(500);
  expect(ui_banner_top() == open_top, "picture fade: the grow ends at the same height");
  ui_handle_key(UI_KEY_BACK);
  run_for(800);
}

static void check_live_panel_fade(lv_display_t *display, const char *directory) {
  live_info_reset();
  forget_live_details();
  live_info_tune(10);
  forget_live_details();
  press_info_twice();
  run_for(100);
  deliver_live_details("Episode 6 of Season 3", 0, 0);
  run_for(600);
  const int open_top = ui_banner_top();
  deliver_live_details("Episode 6 of Season 3", 1, 1);
  expect(ui_live_info_picture_opa() == LV_OPA_TRANSP,
    "picture fade: a late picture starts clear in the live details");
  capture_fade(display, directory, "fade-live", ui_live_info_picture_opa);
  run_for(20);
  expect(ui_live_info_picture_opa() == LV_OPA_COVER,
    "picture fade: the live picture is solid after 250 ms");
  expect(ui_banner_top() == open_top, "picture fade: a late picture keeps the panel height");
  ui_handle_key(UI_KEY_BACK);
  run_for(800);
  press_info_twice();
  expect(ui_live_info_picture_shown() && ui_live_info_picture_opa() == LV_OPA_COVER,
    "picture fade: a cached live picture is solid on the first frame");
  run_for(HOLD_FRAME_MS);
  capture_after(display, directory, "fade-live-cached-first-frame", 0);
  run_for(60);
  ui_handle_key(UI_KEY_BACK);
  run_for(800);
  check_fade_during_grow(display, directory);
  forget_live_details();
  press_info_twice();
  run_for(600);
  deliver_live_details("", 1, 1);
  run_for(100);
  ui_watch_channel(9);
  ui_player_update(UI_PLAYER_PLAYING, "");
  run_for(300);
  expect(ui_live_info_picture_opa() == LV_OPA_COVER,
    "picture fade: a channel change mid-fade leaves no half-faded picture");
  live_info_reset();
  live_info_tune(10);
}

static void check_sheet_fade(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  forget_live_details();
  press(UI_KEY_INFO, 1);
  run_for(400);
  expect(ui_guide_details_open(), "picture fade: Info opens the programme sheet");
  const int waiting_top = ui_guide_sheet_description_top();
  deliver_live_details("", 1, 1);
  expect(ui_guide_sheet_description_top() == waiting_top,
    "programme sheet: the description keeps its place when no episode arrives");
  expect(ui_guide_sheet_picture_opa() == LV_OPA_TRANSP,
    "picture fade: a late picture starts clear in the programme sheet");
  capture_fade(display, directory, "fade-sheet", ui_guide_sheet_picture_opa);
  run_for(20);
  expect(ui_guide_sheet_picture_opa() == LV_OPA_COVER,
    "picture fade: the sheet picture is solid after 250 ms");
  press(UI_KEY_BACK, 1);
  run_for(300);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_INFO, 1);
  run_for(50);
  deliver_live_details("", 1, 1);
  expect(ui_guide_sheet_picture_opa() == LV_OPA_COVER,
    "picture fade: a sheet picture ready within 150 ms is solid on the first frame");
  capture_after(display, directory, "fade-sheet-cached-first-frame", 0);
  press(UI_KEY_BACK, 1);
}

static void check_picture_fades(lv_display_t *display, const char *directory) {
  check_live_panel_fade(display, directory);
  check_sheet_fade(display, directory);
}

struct hint_frame {
  int subtitles;
  int count;
  int hint_top;
  int banner_top;
};

static struct hint_frame hint_frame(void) {
  return (struct hint_frame){text_shown(lv_screen_active(), "Subtitles"), ui_banner_hint_count(),
    ui_banner_hint_top(), ui_banner_top()};
}

static void expect_same_hints(const struct hint_frame *before, const struct hint_frame *after,
  const char *what) {
  char message[200];
  snprintf(message, sizeof message, "early subtitles: %s (subtitles %d to %d, hints %d to %d, "
    "hint top %d to %d)", what, before->subtitles, after->subtitles, before->count, after->count,
    before->hint_top, after->hint_top);
  expect(before->subtitles == after->subtitles && before->count == after->count &&
    before->hint_top == after->hint_top, message);
}

static struct hint_frame tune_before_stream(int number) {
  static const struct ui_audio_choices stopped = {0};
  ui_player_set_audio_choices(&stopped);
  ui_watch_channel(number);
  return hint_frame();
}

static struct hint_frame stream_reports(int subtitles) {
  static const struct ui_audio_choices with_subtitles = {1, 0, 1, {"English"}, 1};
  static const struct ui_audio_choices without_subtitles = {1, 0, 0, {"English"}, 1};
  static const struct ui_audio_choices stopped = {0};
  run_for(300);
  ui_player_set_audio_choices(&stopped);
  run_for(1200);
  ui_player_set_audio_choices(subtitles ? &with_subtitles : &without_subtitles);
  ui_player_update(UI_PLAYER_PLAYING, "");
  run_for(500);
  return hint_frame();
}

static void check_flagged_channel(lv_display_t *display, const char *directory) {
  const struct hint_frame first = tune_before_stream(10);
  capture_after(display, directory, "subs-early-01-first-frame", 0);
  expect(first.subtitles, "early subtitles: a flagged channel hints Subtitles on the first frame");
  run_for(1400);
  const struct hint_frame waiting = hint_frame();
  expect_same_hints(&first, &waiting, "the hints hold while the stream starts");
  const struct hint_frame reported = stream_reports(1);
  expect_same_hints(&first, &reported, "the stream's own subtitles keep the first-frame hints");
  expect(waiting.banner_top == reported.banner_top,
    "early subtitles: the banner keeps its top when the stream reports");
  capture(display, directory, "subs-early-02-after-stream");
}

static void check_yellow_before_stream(lv_display_t *display, const char *directory) {
  tune_before_stream(10);
  run_for(300);
  const int toggles_before = subtitle_toggles;
  const int was_on = ui_subtitles_on();
  press(UI_KEY_YELLOW, 1);
  run_for(100);
  expect(subtitle_toggles == toggles_before + 1 && ui_subtitles_on() != was_on,
    "early subtitles: Yellow before the stream reports toggles subtitles");
  expect(!text_starts_shown(lv_screen_active(), "No subtitles") &&
    text_starts_shown(lv_screen_active(), "Subtitles o"),
    "early subtitles: Yellow before the stream reports says Subtitles on or off");
  capture(display, directory, "subs-early-03-yellow-before-stream");
  press(UI_KEY_YELLOW, 1);
  run_for(2000);
  stream_reports(1);
}

static void check_unflagged_and_wrong_flag(lv_display_t *display, const char *directory) {
  live_info_reset();
  const struct hint_frame unflagged = tune_before_stream(9);
  expect(!unflagged.subtitles, "early subtitles: an unflagged channel starts without Subtitles");
  const struct hint_frame gained = stream_reports(1);
  expect(gained.subtitles, "early subtitles: an unflagged channel gains Subtitles from the stream");
  capture(display, directory, "subs-early-04-unflagged-gains");
  live_info_reset();
  const struct hint_frame flagged = tune_before_stream(2);
  expect(flagged.subtitles, "early subtitles: a flagged channel hints Subtitles before its stream");
  const struct hint_frame lost = stream_reports(0);
  expect(!lost.subtitles, "early subtitles: a stream with no subtitles removes the hint");
  capture(display, directory, "subs-early-05-flag-wrong");
}

static void check_subtitles_known_early(lv_display_t *display, const char *directory,
  const struct ui_channel *channels, int count) {
  struct ui_channel flagged[8];
  memcpy(flagged, channels, sizeof flagged[0] * (size_t)count);
  for (int i = 0; i < count; i++) flagged[i].subtitles_offered = flagged[i].number != 9;
  live_info_reset();
  ui_set_channels(flagged, count);
  live_info_tune(9);
  check_flagged_channel(display, directory);
  check_yellow_before_stream(display, directory);
  check_unflagged_and_wrong_flag(display, directory);
  ui_set_channels(channels, count);
  live_info_tune(10);
}

#define PIP_BIG 7
#define PIP_SMALL 24
#define PIP_RADIO 200
#define PIP_SHOW_EVENT 9300
#define PIP_LABEL_CLEARANCE 10
#define PIP_WINDOW_CLEARANCE 24
#define PIP_NARROW_TOP 120
#define PIP_MINUTE_MS (60 * 1000)

struct pip_stills {
  uint8_t *big_bright;
  uint8_t *big_dark;
  uint8_t *big_black;
  uint8_t *window_bright;
  uint8_t *window_dark;
};

static struct pip_stills pip_stills;

static const struct ui_channel pip_channels[] = {
  {PIP_BIG, "7 Sydney", "Now: Site Crew", "Next: Home and Away", "",
    UI_DEFINITION_HD, AIRING_TIMES(18, 60), 0, UI_RATING_PG, 0, 0, 0, 0},
  {9, "9HD Sydney", "Now: A Current Affair", "Next: The Block", "",
    UI_DEFINITION_HD, AIRING(12, 30)},
  {PIP_SMALL, "ABC NEWS", "Now: ABC News Afternoons", "Next: ABC News at Five", "",
    UI_DEFINITION_HD, AIRING(35, 120)},
  {74, "7mate Sydney", "Now: Aussie Gold Hunters", "Next: Border Security", "",
    UI_DEFINITION_HD, AIRING(18, 60)},
  {78, "RACING.COM", "Now: Racing Replays", "Next: Thoroughbred Racing", "",
    UI_DEFINITION_SD, AIRING(5, 30)},
  {92, "9Gem Sydney", "Now: Midsomer Murders", "Next: Death in Paradise", "",
    UI_DEFINITION_HD, AIRING(40, 120)},
  {PIP_RADIO, "Double J", "Now: Weekend Arvos", "Next: The Sunday Night Set", "",
    UI_DEFINITION_SD, AIRING_TIMES(50, 180), 0, 0, 0, 0, 0, 1},
};

static uint8_t *pip_load_still(const char *directory, const char *name, size_t pixels) {
  char path[512];
  snprintf(path, sizeof path, "%s/%s", directory, name);
  FILE *file = fopen(path, "rb");
  if (!file) {
    fprintf(stderr, "cannot read %s\n", path);
    return NULL;
  }
  uint8_t *frame = malloc(pixels * 3);
  if (frame && fread(frame, 3, pixels, file) != pixels) {
    free(frame);
    frame = NULL;
    fprintf(stderr, "%s is not %zu pixels\n", path, pixels);
  }
  fclose(file);
  return frame;
}

static int pip_load_stills(const char *directory) {
  const size_t window = (size_t)ui_px(UI_PIP_WIDTH) * (size_t)ui_px(UI_PIP_HEIGHT);
  pip_stills.big_bright = pip_load_still(directory, "big-bright.rgb", FRAME_PIXELS);
  pip_stills.big_dark = pip_load_still(directory, "big-dark.rgb", FRAME_PIXELS);
  pip_stills.big_black = calloc(FRAME_PIXELS, 3);
  pip_stills.window_bright = pip_load_still(directory, "window-bright.rgb", window);
  pip_stills.window_dark = pip_load_still(directory, "window-dark.rgb", window);
  return pip_stills.big_bright && pip_stills.big_dark && pip_stills.big_black &&
    pip_stills.window_bright && pip_stills.window_dark;
}

static void pip_pictures(int dark) {
  preview_frame = dark ? pip_stills.big_dark : pip_stills.big_bright;
  pip_window_frame = dark ? pip_stills.window_dark : pip_stills.window_bright;
}

static void pip_build_guide(void) {
  struct pip_event {
    int channel;
    int minutes_in;
    int minutes_long;
    const char *title;
    const char *subtitle;
    const char *description;
    uint8_t rating;
    uint8_t advice;
  };
  static const struct pip_event events[] = {
    {0, 18, 60, "Site Crew", "The Long Wet Week",
      "A week of rain turns the Penrith site into a mud pit just as the slab is due to be "
      "poured. Dave has five days to get the frame up before the council inspector arrives, "
      "and the concrete truck can't get past the gate. In Newcastle, Mel's crew strip an old "
      "weatherboard cottage back to the studs and find termite damage through half the floor, "
      "so the owners must choose between the new kitchen they saved for and a sound house. "
      "Back in Penrith, a borrowed excavator gets bogged on the first morning.",
      UI_RATING_PG, UI_ADVICE_LANGUAGE},
    {2, 35, 120, "ABC News Afternoons", "", "", UI_RATING_NONE, 0},
    {6, 50, 180, "Weekend Arvos", "", "", UI_RATING_NONE, 0},
  };
  memset(&live_record_guide, 0, sizeof live_record_guide);
  live_record_guide.live = 1;
  live_record_guide.text = live_record_text;
  live_record_guide.text_size = 1;
  live_record_guide.events = live_record_events;
  live_record_guide.channel_count = 7;
  for (int c = 0; c < live_record_guide.channel_count; c++) {
    struct ui_guide_channel *channel = &live_record_guide.channels[c];
    channel->number = pip_channels[c].number;
    snprintf(channel->name, sizeof channel->name, "%s", pip_channels[c].name);
    channel->first_event = live_record_guide.event_count;
    for (size_t e = 0; e < sizeof events / sizeof events[0]; e++) {
      if (events[e].channel != c) continue;
      struct ui_guide_event *event = &live_record_events[live_record_guide.event_count++];
      event->start = SAMPLE_NOW - events[e].minutes_in * 60;
      event->stop = event->start + events[e].minutes_long * 60;
      event->id = PIP_SHOW_EVENT + (uint32_t)e;
      event->title = live_record_text_at(events[e].title);
      event->subtitle = events[e].subtitle[0] ? live_record_text_at(events[e].subtitle) : 0;
      event->description = events[e].description[0]
        ? live_record_text_at(events[e].description)
        : 0;
      event->rating = events[e].rating;
      event->advice = events[e].advice;
      event->channel = (uint16_t)c;
      event->flags = UI_GUIDE_HAS_SERIES;
      channel->event_count++;
    }
  }
}

static struct ui_pip_view pip_window_at(enum ui_pip_corner corner, int focused) {
  return (struct ui_pip_view){.open = 1, .corner = corner, .focused = focused,
    .channel_number = PIP_SMALL};
}

static void pip_place(enum ui_pip_corner corner, int focused) {
  const struct ui_pip_view view = pip_window_at(corner, focused);
  ui_pip_show(&view);
}

static void pip_close(void) {
  const struct ui_pip_view closed = {0};
  ui_pip_show(&closed);
}

static void pip_rest(void) {
  if (ui_live_details_showing()) ui_handle_key(UI_KEY_BACK);
  run_for(6500);
}

static void pip_banner(void) {
  ui_handle_key(UI_KEY_INFO);
  run_for(400);
}

static void pip_details(void) {
  pip_banner();
  ui_handle_key(UI_KEY_INFO);
  live_info_deliver_episode(1, "Season 9, Episode 4");
  run_for(800);
}

static void pip_recording_once(int recording) {
  const struct ui_guide_mark once = {PIP_SHOW_EVENT, UI_GUIDE_RECORDING, 0};
  ui_set_guide_marks(&once, recording ? 1 : 0);
}

static int design_px(int device) {
  return device * 1000 / ui_px(1000);
}

static int axis_gap(int first_low, int first_high, int second_low, int second_high) {
  const int after = second_low - first_high - 1;
  const int before = first_low - second_high - 1;
  return after > before ? after : before;
}

static int area_gap(const lv_area_t *first, const lv_area_t *second) {
  const int across = axis_gap(first->x1, first->x2, second->x1, second->x2);
  const int down = axis_gap(first->y1, first->y2, second->y1, second->y2);
  return across > down ? across : down;
}

static int pip_window_edge(lv_area_t *area) {
  if (!ui_pip_video_area(area)) return 0;
  area->x1 -= ui_px(2);
  area->y1 -= ui_px(2);
  area->x2 += ui_px(2);
  area->y2 += ui_px(2);
  return 1;
}

static void report_pip_fit(const char *name, int (*first)(lv_area_t *),
  int (*second)(lv_area_t *), int minimum) {
  lv_area_t one;
  lv_area_t two;
  if (!first(&one) || !second(&two)) {
    printf("PIP FIT %s NOT SHOWN\n", name);
    failures++;
    return;
  }
  const int gap = design_px(area_gap(&one, &two));
  printf("PIP FIT %s GAP=%d MIN=%d%s\n", name, gap, minimum, gap < minimum ? " FAIL" : "");
  if (gap < minimum) failures++;
}

static void report_pip_top(const char *name, int (*first)(lv_area_t *), int highest) {
  lv_area_t area;
  if (!first(&area)) {
    printf("PIP FIT %s NOT SHOWN\n", name);
    failures++;
    return;
  }
  const int top = design_px(area.y1);
  printf("PIP FIT %s TOP=%d MIN=%d%s\n", name, top, highest, top < highest ? " FAIL" : "");
  if (top < highest) failures++;
}

static void report_pip_label_height(void) {
  lv_area_t label;
  if (!ui_pip_label_area(&label)) return;
  printf("PIP FIT label TOP=%d HEIGHT=%d\n", design_px(label.y1),
    design_px(lv_area_get_height(&label)));
}

static void report_pip_edges(struct ui_pip_edge big, struct ui_pip_edge window) {
  const int same = big.colour == window.colour && big.opacity == window.opacity &&
    big.width == window.width;
  printf("PIP EDGES BIG=%06x/%d/%d WINDOW=%06x/%d/%d%s\n", (unsigned)big.colour, big.opacity,
    big.width, (unsigned)window.colour, window.opacity, window.width, same ? "" : " FAIL");
  expect(same, "pip: the big picture edge and the window edge look the same");
}

static void pip_rest_frames(lv_display_t *display, const char *directory) {
  pip_place(UI_PIP_BOTTOM_RIGHT, 0);
  run_for(200);
  capture(display, directory, "pv2-01-bottom-right-big-focused");
  pip_place(UI_PIP_BOTTOM_LEFT, 1);
  run_for(200);
  capture(display, directory, "pv2-02-bottom-left-window-focused");
  ui_pip_set_window_bars(1);
  run_for(200);
  capture(display, directory, "pv2-02b-bottom-left-four-three");
  ui_pip_set_window_bars(0);
}

static void pip_mark_frames(lv_display_t *display, const char *directory) {
  static const char *const names[] = {"a", "b", "c"};
  static const enum ui_pip_mark marks[] = {UI_PIP_MARK_OUTLINE_SPEAKER, UI_PIP_MARK_OUTLINE,
    UI_PIP_MARK_SPEAKER_ALWAYS};
  char name[64];
  for (int option = 0; option < 3; option++) {
    for (int focused = 1; focused >= 0; focused--) {
      struct ui_pip_view view = pip_window_at(UI_PIP_BOTTOM_RIGHT, focused);
      view.mark = marks[option];
      ui_pip_show(&view);
      run_for(200);
      snprintf(name, sizeof name, "pv2-03-mark-%s-%s", names[option],
        focused ? "window" : "big");
      capture(display, directory, name);
    }
  }
}

static void pip_focus_frames(lv_display_t *display, const char *directory) {
  pip_place(UI_PIP_TOP_RIGHT, 0);
  pip_banner();
  capture(display, directory, "pf-01-big-focused");
  const struct ui_pip_edge big = ui_pip_big_edge();
  pip_rest();
  live_info_tune(PIP_SMALL);
  pip_place(UI_PIP_TOP_RIGHT, 1);
  pip_banner();
  capture(display, directory, "pf-02-window-focused");
  const struct ui_pip_edge window = ui_pip_window_edge();
  pip_rest();
  live_info_tune(PIP_BIG);
  pip_place(UI_PIP_BOTTOM_RIGHT, 0);
  pip_banner();
  capture(display, directory, "pf-04-bottom-right-big-focused");
  pip_rest();
  report_pip_edges(big, window);
}

static void pip_label_frames(lv_display_t *display, const char *directory) {
  static const char *const pairs[][3] = {
    {"a", "Swap sizes", "Focus other"}, {"b", "Make big", "Select"}, {"c", "Swap", "Listen"},
    {"d", "Bigger", "Use this"}, {"e", "Make big", "Focus other"},
  };
  char name[64];
  for (size_t i = 0; i < sizeof pairs / sizeof pairs[0]; i++) {
    ui_pip_set_hint_words(pairs[i][1], pairs[i][2]);
    pip_place(UI_PIP_TOP_RIGHT, 1);
    pip_banner();
    snprintf(name, sizeof name, "pl-%s", pairs[i][0]);
    capture(display, directory, name);
    pip_rest();
  }
  ui_pip_set_hint_words("Swap sizes", "Focus other");
}

static void pip_banner_frames(lv_display_t *display, const char *directory) {
  pip_place(UI_PIP_BOTTOM_LEFT, 0);
  pip_banner();
  capture(display, directory, "pv2-04-banner-bottom-left");
  report_pip_fit("banner-bottom-left-window", ui_banner_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  report_pip_fit("label-banner", ui_pip_label_area, ui_banner_area, PIP_LABEL_CLEARANCE);
  pip_rest();
  pip_recording_once(1);
  pip_place(UI_PIP_BOTTOM_RIGHT, 0);
  pip_banner();
  capture(display, directory, "pv2-05-banner-four-hints-bottom-right");
  printf("PIP FIT banner-hints COUNT=%d\n", ui_banner_hint_count());
  report_pip_fit("banner-four-hints-bottom-right-window", ui_banner_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  report_pip_fit("label-banner-four-hints", ui_pip_label_area, ui_banner_area,
    PIP_LABEL_CLEARANCE);
  pip_rest();
}

static void pip_details_frames(lv_display_t *display, const char *directory) {
  const char *corners[] = {"bottom-left", "bottom-right"};
  char name[96];
  for (int right = 0; right < 2; right++) {
    pip_place(right ? UI_PIP_BOTTOM_RIGHT : UI_PIP_BOTTOM_LEFT, 0);
    pip_details();
    if (!right) capture(display, directory, "pv2-06-details-narrow-bottom-left");
    snprintf(name, sizeof name, "narrow-details-%s-window", corners[right]);
    report_pip_fit(name, ui_banner_area, pip_window_edge, PIP_WINDOW_CLEARANCE);
    snprintf(name, sizeof name, "narrow-details-%s-four-hints", corners[right]);
    report_pip_top(name, ui_banner_area, PIP_NARROW_TOP);
    pip_rest();
  }
  pip_recording_once(0);
  pip_place(UI_PIP_TOP_LEFT, 0);
  pip_details();
  capture(display, directory, "pv2-07-details-full-top-left-three-hints");
  printf("PIP FIT details-hints COUNT=%d\n", ui_banner_hint_count());
  report_pip_fit("full-details-three-hints-top-left-window", ui_banner_area, pip_window_edge, 10);
  pip_rest();
  pip_recording_once(1);
  pip_place(UI_PIP_TOP_LEFT, 0);
  pip_details();
  capture(display, directory, "pv2-07b-details-full-top-left-four-hints");
  printf("PIP FIT details-hints COUNT=%d\n", ui_banner_hint_count());
  report_pip_fit("full-details-four-hints-top-left-window", ui_banner_area, pip_window_edge, 10);
  pip_rest();
  pip_place(UI_PIP_TOP_RIGHT, 0);
  pip_details();
  report_pip_fit("full-details-four-hints-top-right-window", ui_banner_area, pip_window_edge,
    10);
  pip_rest();
}

static void pip_top_frames(lv_display_t *display, const char *directory) {
  static const char message[] = "No tuner is free for that channel. Stop a recording, or close "
    "picture in picture first.";
  pip_place(UI_PIP_TOP_RIGHT, 0);
  ui_show_volume(40, 0);
  ui_show_message(message);
  run_for(200);
  capture(display, directory, "pv2-08-top-right-volume-and-message");
  report_pip_fit("volume-top-right-window", ui_volume_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  report_pip_fit("message-under-volume-top-right-window", ui_toast_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  run_for(3000);
  ui_show_message(message);
  run_for(200);
  capture(display, directory, "pv2-08b-top-right-message-alone");
  report_pip_fit("message-top-right-window", ui_toast_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  run_for(3000);
  pip_banner();
  ui_show_message(message);
  run_for(200);
  capture(display, directory, "pv2-08d-top-right-label-and-message");
  report_pip_fit("label-message-top-right-window", ui_pip_label_area, ui_toast_area,
    PIP_LABEL_CLEARANCE);
  report_pip_label_height();
  pip_rest();
  pip_place(UI_PIP_TOP_LEFT, 0);
  ui_show_message(message);
  run_for(200);
  report_pip_fit("message-top-left-window", ui_toast_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  run_for(3000);
  ui_show_volume(40, 0);
  ui_show_message(message);
  run_for(200);
  report_pip_fit("volume-top-left-window", ui_volume_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  report_pip_fit("message-under-volume-top-left-window", ui_toast_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  run_for(3000);
  ui_live_record_flash("Recording", "Site Crew", NULL);
  run_for(200);
  report_pip_fit("record-message-top-left-window", ui_live_record_flash_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  run_for(5500);
  pip_place(UI_PIP_TOP_RIGHT, 0);
  ui_live_record_flash("Recording", "Site Crew", NULL);
  run_for(200);
  capture(display, directory, "pv2-08c-top-right-record-message");
  report_pip_fit("record-message-top-right-window", ui_live_record_flash_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  run_for(5500);
}

static void report_mic_message_fit(enum ui_voice_state state, const char *name) {
  static const enum ui_pip_corner corners[] = {UI_PIP_BOTTOM_LEFT, UI_PIP_BOTTOM_RIGHT};
  for (int i = 0; i < 2; i++) {
    pip_place(corners[i], 0);
    ui_voice_show(&(struct ui_voice_view){.state = state});
    run_for(300);
    report_pip_fit(name, ui_voice_pill_area, pip_window_edge, PIP_WINDOW_CLEARANCE);
  }
}

static void pip_bottom_frames(lv_display_t *display, const char *directory) {
  pip_place(UI_PIP_BOTTOM_RIGHT, 0);
  ui_show_caption("If this rain doesn't stop by Friday,\nwe'll never get the slab poured.");
  run_for(200);
  capture(display, directory, "pv2-09-subtitles-bottom-right");
  report_pip_fit("subtitles-bottom-right-window", ui_subtitles_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  const struct ui_subtitle_style large = {.size = UI_SUBTITLE_LARGE};
  ui_set_subtitle_style(&large);
  ui_show_caption("The inspector comes Monday,\nso the frame goes up\n"
    "and the site gets cleaned\nbefore anyone goes home.");
  run_for(200);
  capture(display, directory, "pv2-09b-subtitles-four-rows-large-bottom-right");
  report_pip_fit("subtitles-four-rows-large-bottom-right-window", ui_subtitles_area,
    pip_window_edge, PIP_WINDOW_CLEARANCE);
  pip_place(UI_PIP_BOTTOM_LEFT, 0);
  run_for(200);
  report_pip_fit("subtitles-four-rows-large-bottom-left-window", ui_subtitles_area,
    pip_window_edge, PIP_WINDOW_CLEARANCE);
  ui_show_caption("");
  const struct ui_subtitle_style standard = {0};
  ui_set_subtitle_style(&standard);
  const struct ui_voice_view done = {UI_VOICE_DONE, 0, 0, "Watch ABC News", "24 ABC NEWS"};
  ui_voice_show(&done);
  run_for(300);
  capture(display, directory, "pv2-10-voice-bottom-left");
  report_pip_fit("voice-card-bottom-left-window", ui_voice_pill_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  pip_place(UI_PIP_BOTTOM_RIGHT, 0);
  ui_voice_show(&done);
  run_for(300);
  report_pip_fit("voice-card-bottom-right-window", ui_voice_pill_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  report_mic_message_fit(UI_VOICE_NOT_PAIRED, "mic-offer");
  report_mic_message_fit(UI_VOICE_NO_BLUETOOTH, "mic-no-bluetooth");
  ui_voice_hide();
  run_for(300);
}

static void pip_list_frame(lv_display_t *display, const char *directory) {
  pip_place(UI_PIP_TOP_RIGHT, 0);
  ui_set_pip_list_offer("Picture in picture");
  ui_handle_key(UI_KEY_MENU);
  run_for(500);
  ui_handle_key(UI_KEY_RIGHT);
  press(UI_KEY_DOWN, 1);
  run_for(600);
  capture(display, directory, "pv2-11-live-list-window-row");
  press(UI_KEY_DOWN, 1);
  run_for(600);
  capture(display, directory, "pv2-11b-live-list-on-window-row");
  ui_set_pip_list_offer(NULL);
  press(UI_KEY_BACK, 2);
  ui_watch_channel(PIP_BIG);
  ui_player_update(UI_PLAYER_PLAYING, "");
  run_for(6500);
}

static void pip_radio_frame(lv_display_t *display, const char *directory) {
  preview_frame = pip_stills.big_black;
  ui_set_radio_dim(UI_RADIO_DIM_NEVER);
  ui_set_radio_black(UI_RADIO_BLACK_NEVER);
  pip_place(UI_PIP_TOP_RIGHT, 0);
  ui_watch_channel(PIP_RADIO);
  ui_player_update(UI_PLAYER_PLAYING, "");
  run_for(PIP_MINUTE_MS + 2000);
  capture(display, directory, "pv2-12-radio-top-right");
  printf("PIP FIT radio-place WANTED=%d\n", (int)ui_radio_place_now());
  report_pip_fit("radio-block-top-right-window", ui_radio_block_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  pip_place(UI_PIP_BOTTOM_RIGHT, 0);
  run_for(PIP_MINUTE_MS);
  printf("PIP FIT radio-place WANTED=%d\n", (int)ui_radio_place_now());
  capture(display, directory, "pv2-12b-radio-bottom-right");
  report_pip_fit("radio-block-bottom-right-window", ui_radio_block_area, pip_window_edge,
    PIP_WINDOW_CLEARANCE);
  ui_watch_channel(PIP_BIG);
  ui_player_update(UI_PLAYER_PLAYING, "");
  run_for(6500);
}

static void pip_frame_strip(lv_display_t *display, const char *directory) {
  static const char *const names[] = {"bare", "shadow", "light", "dark"};
  static const enum ui_pip_frame frames[] = {UI_PIP_FRAME_BARE, UI_PIP_FRAME_SHADOW,
    UI_PIP_FRAME_LIGHT, UI_PIP_FRAME_DARK};
  char name[64];
  for (int dark = 0; dark < 2; dark++) {
    pip_pictures(dark);
    for (int frame = 0; frame < 4; frame++) {
      for (int focused = 0; focused < 2; focused++) {
        struct ui_pip_view view = pip_window_at(UI_PIP_BOTTOM_RIGHT, focused);
        view.frame = frames[frame];
        ui_pip_show(&view);
        run_for(200);
        snprintf(name, sizeof name, "pv2-13-%s-%s-%s", names[frame], dark ? "dark" : "bright",
          focused ? "window" : "big");
        capture(display, directory, name);
      }
    }
  }
  pip_pictures(0);
}

static int capture_pip_v2(lv_display_t *display, const char *directory) {
  const char *stills = getenv("FREETVBOX_PIP_V2");
  const struct ui_audio_choices subtitles = {1, 0, 1, {"English"}, 1};
  if (!pip_load_stills(stills) || load_sample_picture(stills)) return 1;
  pip_pictures(0);
  pip_build_guide();
  show_clock(SAMPLE_NOW, 0);
  ui_set_online_info(1, 1);
  ui_set_channel_filter(UI_CHANNEL_FILTER_ALL);
  ui_set_channels(pip_channels, (int)(sizeof pip_channels / sizeof pip_channels[0]));
  ui_set_guide(&live_record_guide);
  ui_set_guide_marks(NULL, 0);
  ui_set_programme_handler(note_programme_request);
  ui_set_subtitle_settings(1, 0);
  live_info_tune(PIP_BIG);
  ui_player_set_audio_choices(&subtitles);
  run_for(6500);
  if (getenv("FREETVBOX_PIP_BIG_ONLY")) {
    pip_label_frames(display, directory);
    pip_focus_frames(display, directory);
    pip_close();
    return failures ? 1 : 0;
  }
  pip_rest_frames(display, directory);
  pip_focus_frames(display, directory);
  pip_mark_frames(display, directory);
  pip_banner_frames(display, directory);
  pip_details_frames(display, directory);
  pip_top_frames(display, directory);
  pip_bottom_frames(display, directory);
  pip_list_frame(display, directory);
  pip_radio_frame(display, directory);
  pip_frame_strip(display, directory);
  pip_close();
  return failures ? 1 : 0;
}

static int check_live_info(lv_display_t *display, const char *directory) {
  static const struct ui_channel channels[] = {
    {2, "ABC TV", "Now: ABC News at Seven", "Next: Gardening Australia", "",
      UI_DEFINITION_SD, AIRING(12, 30)},
    {9, "9HD Sydney", "Now: A Current Affair", "Next: The Block", "",
      UI_DEFINITION_HD, AIRING_TIMES(12, 30), 0, UI_RATING_PG, 0, 0, 0, 0},
    {10, "10 HD", "Now: Big Wave Season", "Next: Gogglebox Australia", "",
      UI_DEFINITION_HD, AIRING_TIMES(32, 60), 0, UI_RATING_PG, 0, 0, 0, 0},
  };
  const struct ui_audio_choices subtitles = {1, 0, 1, {"English"}, 1};
  const char *samples = getenv("FREETVBOX_LIVE_INFO_SAMPLES");
  if (samples && load_sample_picture(samples)) return 1;
  const int before = failures;
  live_info_build_guide();
  show_clock(SAMPLE_NOW, 0);
  ui_set_online_info(1, 1);
  ui_set_channel_filter(UI_CHANNEL_FILTER_ALL);
  ui_set_channels(channels, (int)(sizeof channels / sizeof channels[0]));
  ui_set_guide(&live_record_guide);
  ui_set_guide_marks(NULL, 0);
  ui_set_programme_handler(note_programme_request);
  live_info_tune(10);
  ui_player_set_audio_choices(&subtitles);
  check_live_info_motion(display, directory);
  check_live_info_keys(display, directory);
  check_live_info_gaps(display, directory);
  check_live_info_hint_centre(display, directory);
  check_live_info_edge_cases(display, directory);
  check_late_arrivals(display, directory);
  ui_set_channels(channels, (int)(sizeof channels / sizeof channels[0]));
  check_details_hold(display, directory);
  check_picture_fades(display, directory);
  check_subtitles_known_early(display, directory, channels,
    (int)(sizeof channels / sizeof channels[0]));
  return failures > before;
}

static void stop_hint_marks(int state, int series) {
  const struct ui_guide_mark marks[] = {
    {9007, (uint8_t)state, (uint8_t)series}, {9009, (uint8_t)state, (uint8_t)series},
  };
  ui_set_guide_marks(marks, state ? 2 : 0);
}

static void stop_hint_frame(lv_display_t *display, const char *directory, const char *name,
  int subtitles_on) {
  const struct ui_audio_choices with_subtitles = {1, 0, 1, {"English"}, 1};
  const struct ui_audio_choices without_subtitles = {1, 0, 0, {"English"}, 1};
  ui_player_set_audio_choices(subtitles_on ? &with_subtitles : &without_subtitles);
  live_record_banner(display, directory, name);
}

static int capture_stop_hint_banners(lv_display_t *display, const char *directory) {
  static const struct ui_channel channels[] = {
    {9, "9HD Sydney", "Now: A Current Affair", "Next: The Block", "",
      UI_DEFINITION_HD, AIRING(12, 30)},
    {10, "10 HD", "Now: Gogglebox Australia", "Next: The Project", "",
      UI_DEFINITION_HD, AIRING(24, 60)},
    {22, "ABC Kids/ABC TV Plus", "Now: Bluey", "Next: Peppa Pig", "",
      UI_DEFINITION_SD, AIRING(2, 7)},
  };
  build_live_record_guide();
  show_clock(SAMPLE_NOW, 0);
  ui_set_channel_filter(UI_CHANNEL_FILTER_ALL);
  ui_set_channels(channels, (int)(sizeof channels / sizeof channels[0]));
  ui_set_guide(&live_record_guide);
  stop_hint_marks(0, 0);
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  stop_hint_frame(display, directory, "sh-01-nothing", 0);
  stop_hint_frame(display, directory, "sh-02-nothing-subtitles", 1);
  stop_hint_marks(UI_GUIDE_RECORDING, 0);
  stop_hint_frame(display, directory, "sh-03-one-off", 0);
  stop_hint_frame(display, directory, "sh-04-one-off-subtitles", 1);
  stop_hint_marks(UI_GUIDE_RECORDING, 1);
  stop_hint_frame(display, directory, "sh-05-series", 0);
  stop_hint_frame(display, directory, "sh-06-series-subtitles", 1);
  press(UI_KEY_UP, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  stop_hint_marks(0, 0);
  stop_hint_frame(display, directory, "sh-07-long-name-nothing-subtitles", 1);
  stop_hint_marks(UI_GUIDE_RECORDING, 0);
  stop_hint_frame(display, directory, "sh-08-long-name-one-off-subtitles", 1);
  stop_hint_marks(UI_GUIDE_RECORDING, 1);
  stop_hint_frame(display, directory, "sh-09-long-name-series", 0);
  stop_hint_marks(0, 0);
  press(UI_KEY_UP, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  ui_set_live_manual_recording(9, SAMPLE_NOW + 1800);
  stop_hint_frame(display, directory, "sh-10-manual", 0);
  stop_hint_frame(display, directory, "sh-11-manual-subtitles", 1);
  return 0;
}

static int exit_leaves_content(enum rail_section section) {
  ui_show_home();
  go_to_rail(section);
  ui_handle_key(UI_KEY_RIGHT);
  if (!ui_focus_in_content()) return 0;
  ui_handle_key(UI_KEY_EXIT);
  return !ui_focus_in_content() && !ui_watching();
}

static int exit_cancels_keyboard(void) {
  ui_keyboard_open("Done", 1, 8, 0);
  return ui_keyboard_handle_key(UI_KEY_EXIT) == UI_KEYBOARD_CANCELLED;
}

static int check_hints_without_channel(void) {
  open_settings_group(SETTINGS_SYSTEM);
  expect_hint("Back", "Settings");
  expect_no_hint("Exit");
  ui_handle_key(UI_KEY_BLUE);
  const int help_names_exit = text_shown(lv_screen_active(), "Watch the last channel") ||
    text_shown(lv_screen_active(), "Back to the TV");
  ui_handle_key(UI_KEY_OK);
  focus_settings_group(SETTINGS_NETWORK);
  ui_handle_key(UI_KEY_MENU);
  if (!help_names_exit) return 0;
  fprintf(stderr, "Help shows an Exit line while Exit acts as Back\n");
  return 1;
}

static int check_exit_without_channel(void) {
  if (check_hints_without_channel()) return 1;
  const int live = exit_leaves_content(RAIL_LIVE);
  const int guide = exit_leaves_content(RAIL_GUIDE);
  const int settings = exit_leaves_content(RAIL_SETTINGS);
  const int keyboard = exit_cancels_keyboard();
  ui_handle_key(UI_KEY_MENU);
  if (live && guide && settings && keyboard) return 0;
  fprintf(stderr, "exit without channel: live %d guide %d settings %d keyboard %d\n",
    live, guide, settings, keyboard);
  return 1;
}

static void capture_voice_state(lv_display_t *display, const char *directory, const char *name,
  const struct ui_voice_view *view) {
  ui_voice_show(view);
  capture(display, directory, name);
}

static void capture_voice_mockups(lv_display_t *display, const char *directory) {
  ui_show_home();
  pair_voice_remote();
  struct ui_voice_search voice = {1, UI_VOICE_KIT_READY, 0};
  ui_set_voice_search(&voice);
  open_settings_group(SETTINGS_POWER_AND_REMOTE);
  focus_settings_row(ROW_VOICE_SEARCH);
  capture(display, directory, "v13-settings-voice-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Voice search");
  capture(display, directory, "v14-settings-voice-ready");
  voice.kit = UI_VOICE_KIT_DOWNLOADING;
  voice.percent = 45;
  ui_set_voice_search(&voice);
  capture(display, directory, "v15-settings-voice-setting-up");
  press(UI_KEY_BACK, 1);
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  capture_help(display, directory, "v12-help-menu-mic");
  ui_voice_show_help();
  capture(display, directory, "v11-help-voice");
  ui_handle_key(UI_KEY_OK);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  capture_after(display, directory, "v00-watching", 6000);
  capture_voice_state(display, directory, "v01-listening",
    &(struct ui_voice_view){UI_VOICE_LISTENING, 62, 0, "", ""});
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_LISTENING, 40, 0, "", ""});
  capture_after(display, directory, "v01b-listening-let-go", 2600);
  ui_voice_set_level(55);
  capture(display, directory, "v01c-listening-let-go-level");
  ui_voice_hide();
  capture_voice_state(display, directory, "v02-working",
    &(struct ui_voice_view){UI_VOICE_WORKING, 0, 0, "", ""});
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_LISTENING, 62, 0, "", ""});
  capture(display, directory, "v02a-cap-listening");
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_WORKING, 0, 0, "", ""});
  capture_after(display, directory, "v02b-cap-shrinking", 100);
  capture_after(display, directory, "v02c-cap-working", 400);
  capture_voice_state(display, directory, "v03-heard",
    &(struct ui_voice_view){UI_VOICE_HEARD, 0, 0, "ABC", ""});
  capture_voice_state(display, directory, "v05-no-speech",
    &(struct ui_voice_view){UI_VOICE_NO_SPEECH, 0, 0, "", ""});
  capture_voice_state(display, directory, "v06-no-match",
    &(struct ui_voice_view){UI_VOICE_NO_MATCH, 0, 0, "grewn", ""});
  capture_voice_state(display, directory, "v06a-no-match-long",
    &(struct ui_voice_view){UI_VOICE_NO_MATCH, 0, 0,
      "the quick brown fox jumps over the lazy dog and the band plays", ""});
  capture_voice_state(display, directory, "v07-downloading",
    &(struct ui_voice_view){UI_VOICE_DOWNLOADING, 45, 0, "", ""});
  capture_voice_state(display, directory, "v08-not-connected",
    &(struct ui_voice_view){UI_VOICE_NOT_CONNECTED, 0, 0, "", ""});
  ui_voice_confirm_record("MasterChef", "Today 7:30–8:40pm · 10 HD", 2721);
  capture(display, directory, "v09-record-confirm");
  const struct ui_voice_result results[] = {
    {"MasterChef Australia", "Today 7:30pm · 10 HD", 2721, -1, 0, PROGRAMME_RESULT},
    {"MasterChef Australia", "Tomorrow 7:30pm · 10 HD", 2722, -1, 0, PROGRAMME_RESULT},
    {"Junior MasterChef Australia", "Sunday 6:30pm · 10 Peach", 2723, -1, 0, PROGRAMME_RESULT},
    {"MasterChef Australia", "Recorded Tuesday 9 December", 0, 0, 0, PROGRAMME_RESULT},
  };
  ui_voice_show_results("masterchef", results, 4);
  capture(display, directory, "v10-search-results");
  ui_voice_show_results("show me the quick brown fox jumping over the lazy dog and the band "
    "plays", results, 4);
  capture(display, directory, "v10c-search-results-long");
  const struct ui_voice_result with_live[] = {
    {"MasterChef Australia", "On now until 8:40pm \xc2\xb7 10 HD", 2721, -1, 10, PROGRAMME_RESULT},
    {"MasterChef Australia", "Tomorrow 7:30pm \xc2\xb7 10 HD", 2722, -1, 0, PROGRAMME_RESULT},
    {"Junior MasterChef Australia", "Sunday 6:30pm \xc2\xb7 10 Peach", 2723, -1, 0,
      PROGRAMME_RESULT},
    {"MasterChef Australia", "Recorded Tuesday 9 December", 0, 0, 0, PROGRAMME_RESULT},
  };
  ui_voice_show_results("masterchef", with_live, 4);
  capture(display, directory, "v10d-search-results-live");
  press(UI_KEY_OK, 1);
  if (ui_watched_channel_number() != 10) {
    fprintf(stderr, "voice: OK on a Live TV result did not tune channel 10 (%d)\n",
      ui_watched_channel_number());
    exit(1);
  }
  ui_show_home();
  show_many_voice_results();
  capture(display, directory, "v10e-search-results-many-top");
  press(UI_KEY_DOWN, 4);
  capture(display, directory, "v10f1-search-results-many-last-row");
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "v10f2-search-results-many-shifted");
  press(UI_KEY_UP, 1);
  capture(display, directory, "v10f3-search-results-many-up-at-top");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "v10f-search-results-many-scrolled");
  press(UI_KEY_FAST_FORWARD, 1);
  capture(display, directory, "v10g-search-results-many-page-down");
  press(UI_KEY_FAST_FORWARD, 2);
  capture(display, directory, "v10h-search-results-many-end");
  press(UI_KEY_REWIND, 1);
  capture(display, directory, "v10i-search-results-many-page-up");
  press(UI_KEY_REWIND, 3);
  capture(display, directory, "v10j-search-results-many-back-top");
  ui_voice_hide();
  ui_voice_show_results("selling", NULL, 0);
  capture(display, directory, "v16-no-results");
  ui_voice_hide();
}

static uint32_t frame_hash(lv_display_t *display) {
  settle(display);
  uint32_t hash = 2166136261u;
  for (int i = 0; i < WIDTH * HEIGHT; i++) hash = (hash ^ pixels[i]) * 16777619u;
  return hash;
}

static int expect_voice(int condition, const char *what) {
  if (condition) return 0;
  fprintf(stderr, "voice: %s\n", what);
  return 1;
}

static void show_many_voice_results(void) {
  struct ui_voice_result many[UI_VOICE_RESULT_LIMIT] = {0};
  for (int i = 0; i < UI_VOICE_RESULT_LIMIT; i++) {
    const int recording = i >= 8;
    snprintf(many[i].title, sizeof many[i].title, "%s %d", recording ? "Bluey recording" :
      "Bluey", i + 1);
    snprintf(many[i].detail, sizeof many[i].detail, "%s", i == 0 ? "On now until 8:00pm" :
      recording ? "Recorded Tuesday" : "Saturday 9:00am");
    many[i].event_id = recording ? 0 : 3000 + i;
    many[i].recording = recording ? i - 8 : -1;
    many[i].live_channel = i == 0 ? 2 : 0;
  }
  ui_voice_show_results("bluey", many, UI_VOICE_RESULT_LIMIT);
}

static void open_live_list_at_top(void) {
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_REWIND, 10);
}

static void open_guide_at_top(void) {
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_CHANNEL_UP, 10);
}

static int expect_wrap(int passed, const char *what) {
  if (!passed) fprintf(stderr, "FAIL list wrap: %s\n", what);
  return passed ? 0 : 1;
}

static int check_live_wrap(lv_display_t *display, const char *directory) {
  int failures = 0;
  open_live_list_at_top();
  const int first = tuned_after_ok();
  press(UI_KEY_FAST_FORWARD, 10);
  capture_after(display, directory, "03q-live-wrap-last", 600);
  const int last = tuned_after_ok();
  failures += expect_wrap(last != first, "Live TV: paging reaches the last channel");
  press(UI_KEY_FAST_FORWARD, 1);
  failures += expect_wrap(tuned_after_ok() == last, "Live TV: paging stops at the last channel");
  press(UI_KEY_DOWN, 1);
  capture_after(display, directory, "03r-live-wrap-scrolling", 120);
  capture_after(display, directory, "03s-live-wrap-first", 480);
  failures += expect_wrap(tuned_after_ok() == first, "Live TV: Down on the last goes to the first");
  press(UI_KEY_REWIND, 1);
  failures += expect_wrap(tuned_after_ok() == first, "Live TV: paging stops at the first channel");
  press(UI_KEY_UP, 1);
  capture_after(display, directory, "03t-live-wrap-up-to-last", 600);
  failures += expect_wrap(tuned_after_ok() == last, "Live TV: Up on the first goes to the last");
  return failures;
}

static int check_live_wrap_short_list(lv_display_t *display, const char *directory) {
  static const int favourites[] = {2, 9, 30};
  const int count = (int)(sizeof favourites / sizeof favourites[0]);
  int failures = 0;
  ui_set_favourite_handler(set_host_favourite);
  set_host_favourites(favourites, count, 1);
  ui_set_favourites_only(1);
  open_live_list_at_top();
  const int first = tuned_after_ok();
  press(UI_KEY_UP, 1);
  capture_after(display, directory, "03u-live-wrap-short-list", 1600);
  const int last = tuned_after_ok();
  failures += expect_wrap(last != first, "short list: Up on the first goes to the last");
  press(UI_KEY_DOWN, 1);
  failures += expect_wrap(tuned_after_ok() == first,
    "short list: Down on the last goes to the first");
  open_guide_at_top();
  const int guide_first = ui_guide_focused_number();
  press(UI_KEY_UP, 1);
  capture_after(display, directory, "14v-guide-wrap-short-list", 1600);
  const int guide_last = ui_guide_focused_number();
  failures += expect_wrap(guide_last != guide_first && guide_last == favourites[count - 1],
    "short Guide: Up on the first goes to the last favourite");
  press(UI_KEY_DOWN, 1);
  failures += expect_wrap(ui_guide_focused_number() == guide_first,
    "short Guide: Down on the last goes to the first");
  ui_set_favourites_only(0);
  set_host_favourites(favourites, count, 0);
  return failures;
}

static int check_guide_wrap(lv_display_t *display, const char *directory) {
  int failures = 0;
  open_guide_at_top();
  const int first = ui_guide_focused_number();
  press(UI_KEY_CHANNEL_DOWN, 10);
  capture_after(display, directory, "14w-guide-wrap-last", 600);
  const int last = ui_guide_focused_number();
  failures += expect_wrap(last != first, "Guide: paging reaches the last channel");
  press(UI_KEY_CHANNEL_DOWN, 1);
  failures += expect_wrap(ui_guide_focused_number() == last, "Guide: paging stops at the end");
  press(UI_KEY_DOWN, 1);
  capture_after(display, directory, "14x-guide-wrap-scrolling", 60);
  capture_after(display, directory, "14y-guide-wrap-first", 540);
  failures += expect_wrap(ui_guide_focused_number() == first,
    "Guide: Down on the last goes to the first");
  press(UI_KEY_CHANNEL_UP, 1);
  failures += expect_wrap(ui_guide_focused_number() == first, "Guide: paging stops at the start");
  press(UI_KEY_UP, 1);
  capture_after(display, directory, "14z-guide-wrap-up-to-last", 600);
  failures += expect_wrap(ui_guide_focused_number() == last,
    "Guide: Up on the first goes to the last");
  return failures;
}

static int check_settings_wrap(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_SETTINGS);
  press(UI_KEY_RIGHT, 1);
  settings_to_first_row();
  press(UI_KEY_UP, 1);
  capture_after(display, directory, "08w-settings-wrap-last", 300);
  const int last = ui_settings_row();
  int failures = expect_wrap(last > 0, "Settings: Up on the first group goes to the last");
  press(UI_KEY_DOWN, 1);
  failures += expect_wrap(ui_settings_row() == 0, "Settings: Down on the last group goes to the first");
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  open_settings_row(ROW_MENU_SOUNDS, "Play menu sounds");
  const int chosen = ui_settings_row();
  press(UI_KEY_UP, 1);
  failures += expect_wrap(ui_settings_row() == 1 - chosen, "Settings: a two-row page wraps on Up");
  press(UI_KEY_DOWN, 1);
  failures += expect_wrap(ui_settings_row() == chosen, "Settings: a two-row page wraps on Down");
  press(UI_KEY_BACK, 2);
  return failures;
}

static int check_status_wrap(lv_display_t *display, const char *directory) {
  go_to_status_list();
  press(UI_KEY_UP, ui_status_row());
  press(UI_KEY_UP, 1);
  capture_after(display, directory, "09w-status-wrap-last", 300);
  int failures = expect_wrap(ui_status_row() > 0, "Status: Up on the first row goes to the last");
  press(UI_KEY_DOWN, 1);
  failures += expect_wrap(ui_status_row() == 0, "Status: Down on the last row goes to the first");
  return failures;
}

static int check_list_wrap(lv_display_t *display, const char *directory) {
  const int failures = check_live_wrap(display, directory) +
    check_live_wrap_short_list(display, directory) + check_guide_wrap(display, directory) +
    check_settings_wrap(display, directory) + check_status_wrap(display, directory) +
    check_sheet_wrap(display, directory);
  ui_show_home();
  return failures;
}

static void open_recordings_tab_bar(void) {
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_REWIND, 10);
  while (ui_recordings_on_media() || ui_recordings_on_deleted()) press(UI_KEY_LEFT, 1);
  if (!ui_recordings_on_scheduled()) press(UI_KEY_RIGHT, 1);
}

static void open_recordings_at_top(void) {
  open_recordings_tab_bar();
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_REWIND, 10);
  press(UI_KEY_DOWN, 1);
}

static void open_scheduled_at_top(void) {
  open_recordings_tab_bar();
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_REWIND, 10);
  press(UI_KEY_DOWN, 1);
}

static void open_voice_results_at_top(void) {
  show_many_voice_results();
}

struct scroll_walk {
  const char *list;
  void (*open_at_top)(void);
};

static uint32_t rest_frame[MAX_PIXELS];

static void walk_keys(const enum ui_key *keys, int count, int gap_ms) {
  for (int i = 0; i < count; i++) {
    press(keys[i], 1);
    for (int elapsed = 0; elapsed < gap_ms; elapsed += 10) {
      fake_ms += 10;
      lv_timer_handler();
    }
  }
}

static void reopen_without_animation(lv_display_t *display, const struct scroll_walk *walk) {
  ui_scroll_set_animated(0);
  ui_voice_hide();
  ui_show_home();
  walk->open_at_top();
  settle(display);
}

static int check_page_aliases(lv_display_t *display, const char *screen) {
  ui_scroll_set_animated(0);
  const uint32_t top = frame_hash(display);
  press(UI_KEY_CHANNEL_DOWN, 1);
  const uint32_t by_channel_down = frame_hash(display);
  press(UI_KEY_CHANNEL_UP, 1);
  const uint32_t by_channel_up = frame_hash(display);
  press(UI_KEY_FAST_FORWARD, 1);
  const uint32_t by_forward = frame_hash(display);
  press(UI_KEY_REWIND, 1);
  const uint32_t by_rewind = frame_hash(display);
  ui_scroll_set_animated(1);
  const int channel_keys_page = by_channel_down != top && by_channel_up == top;
  const int forward_matches = by_forward == by_channel_down;
  const int rewind_matches = by_rewind == top;
  if (channel_keys_page && forward_matches && rewind_matches) return 0;
  fprintf(stderr, "paging: %s Ch+ and Ch- do not page like Rewind and Fast-forward\n", screen);
  return 1;
}

static int expect_no_channel_page_hint(const char *screen) {
  if (!channel_page_hint_shown(lv_screen_active())) return 0;
  fprintf(stderr, "paging: %s hint shows Ch+ and Ch-\n", screen);
  return 1;
}

static int check_guide_keeps_day_jump(lv_display_t *display) {
  ui_scroll_set_animated(0);
  open_guide_at_top();
  settle(display);
  expect(channel_page_hint_shown(lv_screen_active()), "paging: the Guide hint shows Ch+ Ch- Page");
  expect(!page_hint_shown(lv_screen_active()), "paging: the Guide hint has no Rewind Page chip");
  const uint32_t top = frame_hash(display);
  press(UI_KEY_CHANNEL_DOWN, 1);
  const uint32_t paged = frame_hash(display);
  open_guide_at_top();
  press(UI_KEY_FAST_FORWARD, 1);
  const uint32_t jumped = frame_hash(display);
  ui_scroll_set_animated(1);
  press(UI_KEY_GUIDE, 1);
  if (jumped != top && jumped != paged) return 0;
  fprintf(stderr, "paging: the Guide Fast-forward no longer jumps a day\n");
  return 1;
}

static int check_scroll_rest(lv_display_t *display, const struct scroll_walk *walk) {
  static const enum ui_key keys[] = {
    UI_KEY_DOWN, UI_KEY_DOWN, UI_KEY_DOWN, UI_KEY_DOWN, UI_KEY_DOWN, UI_KEY_DOWN, UI_KEY_DOWN,
    UI_KEY_DOWN, UI_KEY_UP, UI_KEY_UP, UI_KEY_DOWN, UI_KEY_FAST_FORWARD, UI_KEY_UP,
    UI_KEY_REWIND, UI_KEY_DOWN, UI_KEY_DOWN, UI_KEY_UP,
  };
  const int count = (int)(sizeof keys / sizeof *keys);
  const size_t frame_bytes = sizeof(uint32_t) * (size_t)(WIDTH * HEIGHT);
  reopen_without_animation(display, walk);
  walk_keys(keys, count, 0);
  settle(display);
  memcpy(rest_frame, pixels, frame_bytes);
  reopen_without_animation(display, walk);
  ui_scroll_set_animated(1);
  walk_keys(keys, count, 60);
  settle(display);
  if (!memcmp(rest_frame, pixels, frame_bytes)) return 0;
  fprintf(stderr, "scroll: %s rests on a different row with animation on\n", walk->list);
  return 1;
}

static int check_list_page_aliases(lv_display_t *display) {
  static const struct scroll_walk lists[] = {
    {"Live TV", open_live_list_at_top},
    {"Recordings", open_recordings_at_top},
    {"Scheduled", open_scheduled_at_top},
  };
  int failed = 0;
  for (size_t i = 0; i < sizeof lists / sizeof *lists; i++) {
    reopen_without_animation(display, &lists[i]);
    failed += check_page_aliases(display, lists[i].list);
    failed += expect_page_hint(i != 0, lists[i].list);
    failed += expect_no_channel_page_hint(lists[i].list);
  }
  failed += check_guide_keeps_day_jump(display);
  return failed;
}

static int check_scroll_rests(lv_display_t *display) {
  static const struct scroll_walk walks[] = {
    {"Live TV", open_live_list_at_top},
    {"Guide", open_guide_at_top},
    {"Recordings", open_recordings_at_top},
    {"Scheduled", open_scheduled_at_top},
    {"Voice results", open_voice_results_at_top},
  };
  int failed = 0;
  for (size_t i = 0; i < sizeof walks / sizeof *walks; i++) {
    failed += check_scroll_rest(display, &walks[i]);
  }
  failed += check_list_page_aliases(display);
  ui_voice_hide();
  ui_show_home();
  return failed;
}

static struct ui_game_file everywhere_files[] = {
  {.name = "Rex Runner GB", .path = "/tmp/sda1/freetvbox/games/files/Rex Runner GB.gb",
    .system = UI_GAME_GAME_BOY},
  {.name = "Thwaite", .path = "/tmp/sda1/freetvbox/games/files/Thwaite (World) (V1.1) [!].nes",
    .system = UI_GAME_NES},
};

static const struct ui_voice_result tennis_results[] = {
  {"Tennis", "Built-in game", 0, -1, 0, UI_VOICE_RESULT_GAME, UI_PLACE_TENNIS, ""},
  {"Tennis: Australian Open", "Tomorrow 7:30 pm \xc2\xb7 9Gem", 9301, -1, 0, PROGRAMME_RESULT},
  {"Tennis: Australian Open", "Series \xc2\xb7 4 episodes coming up", 0, -1, 0,
    UI_VOICE_RESULT_SCHEDULED, UI_PLACE_NONE, "series-tennis"},
};

static const struct ui_voice_result wifi_results[] = {
  {"Wi-Fi", "Settings \xe2\x80\xba Network", 0, -1, 0, UI_VOICE_RESULT_SETTING, UI_PLACE_WIFI,
    ""},
  {"Wild Kratts", "Today 4:30 pm \xc2\xb7 ABC Kids", 9302, -1, 0, PROGRAMME_RESULT},
  {"Wildlife Rescue", "3 recordings", 0, -1, 0, UI_VOICE_RESULT_RECORDING_FOLDER, UI_PLACE_NONE,
    "Wildlife Rescue"},
};

static const struct ui_voice_result thwaite_results[] = {
  {"Thwaite", "Your games \xc2\xb7 NES", 0, -1, 0, UI_VOICE_RESULT_GAME, UI_PLACE_NONE,
    "/tmp/sda1/freetvbox/games/files/Thwaite (World) (V1.1) [!].nes"},
};

static int check_voice_everywhere(lv_display_t *display, const char *directory) {
  ui_show_home();
  ui_set_game_files(everywhere_files, 2);
  ui_set_games_menu(1);
  ui_voice_show_results("tennis", tennis_results, 3);
  capture(display, directory, "v10k-search-everywhere-games");
  int failed = expect_voice(text_shown(lv_layer_top(), "Games"), "results show a Games heading");
  failed += expect_voice(text_shown(lv_layer_top(), "Scheduled"),
    "results show a Scheduled heading");
  failed += expect_voice(text_shown(lv_layer_top(), "Play"), "a game result offers Play");
  ui_voice_show_results("wifi", wifi_results, 3);
  capture(display, directory, "v10l-search-everywhere-settings");
  failed += expect_voice(text_shown(lv_layer_top(), "Settings"),
    "results show a Settings heading");
  ui_voice_show_results("thwaite", thwaite_results, 1);
  ui_handle_key(UI_KEY_OK);
  failed += expect_voice(!ui_voice_showing_results(), "OK on a game closes the results");
  failed += expect_voice(ui_game_file_showing(), "OK on a Your games result plays the game");
  press(UI_KEY_EXIT, 1);
  failed += expect_voice(!ui_game_playing(), "Exit quits the game from the results");
  ui_voice_show_results("wifi", wifi_results, 3);
  ui_handle_key(UI_KEY_OK);
  expect_page_title("Wi-Fi");
  failed += expect_voice(!ui_voice_showing_results(), "OK on a setting opens its page");
  ui_voice_show_results("tennis", tennis_results, 3);
  ui_handle_key(UI_KEY_OK);
  pass_game_intro();
  failed += expect_voice(ui_game_playing() && !ui_game_file_showing(),
    "OK on a built-in game result starts it");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
  ui_set_game_files(NULL, 0);
  ui_set_games_menu(0);
  ui_show_home();
  return failed;
}

static int check_voice_results(lv_display_t *display, const char *directory) {
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  const uint32_t bluey = sample_event_id(2, "Austin");
  const struct ui_voice_result results[] = {
    {"Bluey", "Today 6:00pm \xc2\xb7 ABC Kids", bluey, -1, 0, PROGRAMME_RESULT},
    {"Bluey's Big Play", "Saturday 9:00am \xc2\xb7 ABC Kids", bluey, -1, 0, PROGRAMME_RESULT},
    {"Bluey", "Recorded Tuesday 9 December", 0, 0, 0, PROGRAMME_RESULT},
  };
  ui_voice_show_results("bluey", results, 3);
  const uint32_t first = frame_hash(display);
  ui_handle_key(UI_KEY_DOWN);
  ui_handle_key(UI_KEY_DOWN);
  capture(display, directory, "v10b-search-results-focus");
  int failed = expect_voice(frame_hash(display) != first, "Down moves the focus");
  ui_handle_key(UI_KEY_UP);
  ui_handle_key(UI_KEY_UP);
  failed += expect_voice(frame_hash(display) == first, "Up moves the focus back");
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "v10c-search-result-opened");
  failed += expect_voice(!ui_voice_showing_results(), "OK closes the results");
  failed += expect_voice(ui_guide_details_open(), "OK on a guide match opens the programme sheet");
  ui_show_home();
  ui_voice_show_results("bluey", results, 3);
  ui_handle_key(UI_KEY_EXIT);
  failed += expect_voice(!ui_voice_showing_results(), "Exit closes the results");
  ui_voice_show_results("selling", NULL, 0);
  ui_handle_key(UI_KEY_BACK);
  failed += expect_voice(!ui_voice_showing_results(), "Back closes the empty results");
  return failed;
}

static int same_by_hand_and_by_voice(lv_display_t *display, void (*by_hand)(void),
  enum ui_place place, const char *name) {
  ui_show_home();
  by_hand();
  const uint32_t hand = frame_hash(display);
  ui_handle_key(UI_KEY_BACK);
  const uint32_t hand_back = frame_hash(display);
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  ui_open_place(place);
  const uint32_t voice = frame_hash(display);
  ui_handle_key(UI_KEY_BACK);
  const uint32_t voice_back = frame_hash(display);
  if (hand == voice && hand_back == voice_back) return 0;
  fprintf(stderr, "voice: %s differs from the key path (page %d, after Back %d)\n", name,
    hand == voice, hand_back == voice_back);
  return 1;
}

static void open_about_by_hand(void) {
  open_settings_group(SETTINGS_SYSTEM);
  open_settings_row(ROW_ABOUT, "About");
}

static void open_subtitle_style_by_hand(void) {
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  open_settings_row(ROW_SUBTITLES_AND_AUDIO, "Subtitles and audio");
  open_settings_row(1, "Subtitle style");
}

static void open_disk_space_by_hand(void) {
  go_to_status_list();
  press(UI_KEY_UP, ui_status_row());
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
}

static void open_games_menu_setting_by_hand(void) {
  open_settings_group(SETTINGS_GAMES);
  open_settings_row(ROW_GAMES_MENU, "Show games in the menu");
}

static void open_clock_by_hand(void) {
  open_settings_group(SETTINGS_SYSTEM);
  open_settings_row(ROW_CLOCK, "Clock");
}

#define HAND_PATH_DEPTH 3
#define HAND_PATH_END -1

struct hand_path {
  int rows[HAND_PATH_DEPTH];
  enum ui_place place;
};

static const struct hand_path *walked_path;

static void walk_hand_path(void) {
  const struct hand_path *path = walked_path;
  focus_settings_group((enum settings_group)path->rows[0]);
  press(UI_KEY_OK, 1);
  for (int depth = 1; depth < HAND_PATH_DEPTH && path->rows[depth] != HAND_PATH_END; depth++) {
    focus_settings_row(path->rows[depth]);
    press(UI_KEY_OK, 1);
  }
}

static int check_every_place_by_hand(lv_display_t *display) {
  static const struct hand_path paths[] = {
    {{SETTINGS_SYSTEM, HAND_PATH_END}, UI_PLACE_SYSTEM},
    {{SETTINGS_SYSTEM, ROW_STATUS, HAND_PATH_END}, UI_PLACE_STATUS},
    {{SETTINGS_SYSTEM, ROW_UPDATES, HAND_PATH_END}, UI_PLACE_UPDATES},
    {{SETTINGS_SYSTEM, ROW_DEVELOPER, HAND_PATH_END}, UI_PLACE_DEVELOPER},
    {{SETTINGS_SYSTEM, ROW_DEVELOPER, ROW_SSH_ACCESS}, UI_PLACE_SSH_ACCESS},
    {{SETTINGS_SYSTEM, ROW_DEVELOPER, ROW_MCP_SERVER}, UI_PLACE_MCP_SERVER},
    {{SETTINGS_SYSTEM, ROW_DEVELOPER, ROW_HTTP_API}, UI_PLACE_HTTP_API},
    {{SETTINGS_CHANNELS, HAND_PATH_END}, UI_PLACE_CHANNELS},
    {{SETTINGS_CHANNELS, ROW_FAVOURITES, HAND_PATH_END}, UI_PLACE_FAVOURITES},
    {{SETTINGS_CHANNELS, ROW_HD_AND_SD, HAND_PATH_END}, UI_PLACE_HD_AND_SD},
    {{SETTINGS_CHANNELS, ROW_LOGOS_AND_PICTURES, HAND_PATH_END}, UI_PLACE_LOGOS},
    {{SETTINGS_PICTURE_AND_SOUND, HAND_PATH_END}, UI_PLACE_PICTURE_AND_SOUND},
    {{SETTINGS_PICTURE_AND_SOUND, ROW_SUBTITLES_AND_AUDIO, HAND_PATH_END}, UI_PLACE_SUBTITLES},
    {{SETTINGS_PICTURE_AND_SOUND, ROW_PICTURE, ROW_RESOLUTION}, UI_PLACE_RESOLUTION},
    {{SETTINGS_PICTURE_AND_SOUND, ROW_PICTURE, HAND_PATH_END}, UI_PLACE_PICTURE},
    {{SETTINGS_PICTURE_AND_SOUND, ROW_SOUND, HAND_PATH_END}, UI_PLACE_SOUND},
    {{SETTINGS_PICTURE_AND_SOUND, ROW_SOUND, ROW_SURROUND_SOUND}, UI_PLACE_SURROUND_SOUND},
    {{SETTINGS_CHANNELS, ROW_RADIO, HAND_PATH_END}, UI_PLACE_RADIO_SETTINGS},
    {{SETTINGS_CHANNELS, ROW_RADIO, ROW_RADIO_SCREEN}, UI_PLACE_RADIO_SCREEN},
    {{SETTINGS_RECORDINGS, ROW_DISK_SPACE, HAND_PATH_END}, UI_PLACE_RECORDING_SPACE},
    {{SETTINGS_PICTURE_AND_SOUND, ROW_SCREENSAVER, HAND_PATH_END}, UI_PLACE_SCREENSAVER},
    {{SETTINGS_RECORDINGS, HAND_PATH_END}, UI_PLACE_RECORDING_SETTINGS},
    {{SETTINGS_RECORDINGS, ROW_EXTRA_TIME, HAND_PATH_END}, UI_PLACE_EXTRA_TIME},
    {{SETTINGS_RECORDINGS, ROW_KEEP_EPISODES, HAND_PATH_END}, UI_PLACE_KEEP_EPISODES},
    {{SETTINGS_RECORDINGS, ROW_PLAYBACK, HAND_PATH_END}, UI_PLACE_PLAYBACK},
    {{SETTINGS_RECORDINGS, ROW_PLAYBACK, ROW_AD_BREAKS}, UI_PLACE_AD_BREAKS},
    {{SETTINGS_RECORDINGS, ROW_PLAYBACK, ROW_SKIP_LENGTH}, UI_PLACE_SKIP_LENGTH},
    {{SETTINGS_RECORDINGS, ROW_PLAYBACK, ROW_LIVE_PAUSE}, UI_PLACE_LIVE_PAUSE},
    {{SETTINGS_RECORDINGS, ROW_SHARE_RECORDINGS, ROW_SHARE_WITH_DEVICES}, UI_PLACE_SHARING},
    {{SETTINGS_POWER_AND_REMOTE, HAND_PATH_END}, UI_PLACE_POWER_AND_REMOTE},
    {{SETTINGS_POWER_AND_REMOTE, ROW_POWER, HAND_PATH_END}, UI_PLACE_POWER},
    {{SETTINGS_POWER_AND_REMOTE, ROW_POWER, ROW_TV_POWER}, UI_PLACE_TV_POWER},
    {{SETTINGS_POWER_AND_REMOTE, ROW_POWER, ROW_STANDBY_WITH_TV}, UI_PLACE_STANDBY_WITH_TV},
    {{SETTINGS_POWER_AND_REMOTE, ROW_POWER, ROW_STANDBY_AFTER_NO_USE}, UI_PLACE_STANDBY_AFTER},
    {{SETTINGS_POWER_AND_REMOTE, ROW_POWER, ROW_SLEEP_TIMER}, UI_PLACE_SLEEP_TIMER},
    {{SETTINGS_POWER_AND_REMOTE, ROW_SET_UP_REMOTE, HAND_PATH_END}, UI_PLACE_REMOTE_SETUP},
    {{SETTINGS_POWER_AND_REMOTE, ROW_TV_REMOTE, HAND_PATH_END}, UI_PLACE_TV_REMOTE},
    {{SETTINGS_POWER_AND_REMOTE, ROW_BLUETOOTH, HAND_PATH_END}, UI_PLACE_BLUETOOTH},
    {{SETTINGS_POWER_AND_REMOTE, ROW_REMOTE_BUTTONS, HAND_PATH_END}, UI_PLACE_REMOTE_BUTTONS},
    {{SETTINGS_POWER_AND_REMOTE, ROW_VOICE_SEARCH, HAND_PATH_END}, UI_PLACE_VOICE_SEARCH},
    {{SETTINGS_NETWORK, HAND_PATH_END}, UI_PLACE_NETWORK},
    {{SETTINGS_NETWORK, ROW_WEB_APP, HAND_PATH_END}, UI_PLACE_WEB_APP},
    {{SETTINGS_NETWORK, ROW_NETWORK_SYMBOL, HAND_PATH_END}, UI_PLACE_NETWORK_SYMBOL},
    {{SETTINGS_NETWORK, ROW_IP_ADDRESS, HAND_PATH_END}, UI_PLACE_IP_ADDRESS},
    {{SETTINGS_GAMES, HAND_PATH_END}, UI_PLACE_GAMES_SETTINGS},
    {{SETTINGS_KIDS, HAND_PATH_END}, UI_PLACE_KIDS_SETTINGS},
    {{SETTINGS_SYSTEM, ROW_STATUS, 0}, UI_PLACE_SIGNAL},
    {{SETTINGS_SYSTEM, ROW_STATUS, 1}, UI_PLACE_DISK_SPACE},
    {{SETTINGS_SYSTEM, ROW_STATUS, 2}, UI_PLACE_DISK_HEALTH},
    {{SETTINGS_SYSTEM, ROW_STATUS, 3}, UI_PLACE_TEMPERATURE},
    {{SETTINGS_SYSTEM, ROW_STATUS, 4}, UI_PLACE_GUIDE_STATUS},
    {{SETTINGS_SYSTEM, ROW_STATUS, 5}, UI_PLACE_NETWORK_STATUS},
    {{SETTINGS_SYSTEM, ROW_STATUS, STATUS_ROW_TV}, UI_PLACE_TV_STATUS},
    {{SETTINGS_SYSTEM, ROW_STATUS, STATUS_ROW_BOX}, UI_PLACE_BOX},
    {{SETTINGS_SYSTEM, ROW_RESTART_AND_RESET, HAND_PATH_END}, UI_PLACE_RESTART},
    {{SETTINGS_CHANNELS, ROW_UPDATE_GUIDE, HAND_PATH_END}, UI_PLACE_UPDATE_GUIDE},
  };
  int failed = 0;
  for (size_t i = 0; i < sizeof paths / sizeof *paths; i++) {
    walked_path = &paths[i];
    char name[32];
    snprintf(name, sizeof name, "place %d", paths[i].place);
    failed += same_by_hand_and_by_voice(display, walk_hand_path, paths[i].place, name);
  }
  return failed;
}

static int check_voice_blocked(lv_display_t *display) {
  ui_show_home();
  ui_open_place(UI_PLACE_WIFI);
  set_wifi_samples(0);
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  settle(display);
  int failed = expect_voice(ui_voice_blocked() == UI_VOICE_BLOCK_NONE,
    "the keyboard allows voice");
  struct ui_text_field field;
  ui_text_field_current(&field);
  failed += expect_voice(field.active && field.kind == UI_TEXT_PASSWORD,
    "the password field is active");
  ui_text_field_add_words("open sesame");
  failed += expect_voice(!strcmp(ui_keyboard_text(), "open sesame"), "voice fills the field");
  struct ui_text_fill fill = {field.session + 1, 0, "stale"};
  failed += expect_voice(!ui_text_field_fill(&fill), "a stale session changes nothing");
  fill.session = field.session;
  snprintf(fill.text, sizeof fill.text, "from the phone");
  failed += expect_voice(ui_text_field_fill(&fill) &&
    !strcmp(ui_keyboard_text(), "from the phone"), "the phone fills the field");
  ui_keyboard_wipe();
  press(UI_KEY_BACK, 1);
  ui_text_field_current(&field);
  failed += expect_voice(!field.active, "leaving the keyboard closes the field");
  ui_show_home();
  ui_resolution_confirm_show("720p", 15);
  failed += expect_voice(ui_voice_blocked() == UI_VOICE_BLOCK_QUESTION,
    "the resolution check blocks voice");
  ui_resolution_confirm_hide();
  ui_offer_update();
  pass_key_guard();
  failed += expect_voice(ui_voice_blocked() == UI_VOICE_BLOCK_QUESTION,
    "the update question blocks voice");
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  failed += expect_voice(ui_voice_blocked() == UI_VOICE_BLOCK_NONE, "the menu allows voice");
  ui_handle_key(UI_KEY_BLUE);
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_LISTENING, 40, 0, "", ""});
  failed += expect_voice(!ui_help_showing(), "speaking closes Help");
  ui_voice_hide();
  ui_watch_recording(0, UI_RECORDING_PLAY);
  ui_player_update(UI_PLAYER_PLAYING, "");
  failed += expect_voice(ui_playback(UI_PLAYBACK_PAUSE), "pause acts on a recording");
  ui_open_place(UI_PLACE_SETTINGS);
  failed += expect_voice(!ui_watching() && !ui_live_behind_menu(),
    "a place stops a recording as Menu does");
  ui_show_home();
  return failed;
}

static int check_voice_places(lv_display_t *display, const char *directory) {
  int failed = check_every_place_by_hand(display) + check_voice_blocked(display);
  failed += same_by_hand_and_by_voice(display, open_about_by_hand, UI_PLACE_ABOUT, "About");
  failed += same_by_hand_and_by_voice(display, open_subtitle_style_by_hand,
    UI_PLACE_SUBTITLE_STYLE, "Subtitle style");
  failed += same_by_hand_and_by_voice(display, open_disk_space_by_hand, UI_PLACE_DISK_SPACE,
    "Disk space");
  failed += same_by_hand_and_by_voice(display, open_clock_by_hand, UI_PLACE_CLOCK, "Clock");
  failed += same_by_hand_and_by_voice(display, open_games_menu_setting_by_hand,
    UI_PLACE_GAMES_MENU, "Show games in the menu");
  const struct { enum ui_place place; const char *name; } shots[] = {
    {UI_PLACE_SETTINGS, "v20-voice-settings"}, {UI_PLACE_STATUS, "v21-voice-status"},
    {UI_PLACE_WIFI, "v22-voice-wifi"}, {UI_PLACE_DISK_SPACE, "v23-voice-disk-space"},
    {UI_PLACE_SUBTITLE_STYLE, "v24-voice-subtitle-style"},
    {UI_PLACE_SCHEDULED, "v25-voice-scheduled"}, {UI_PLACE_UPDATES, "v26-voice-updates"},
    {UI_PLACE_TEMPERATURE, "v27-voice-temperature"}, {UI_PLACE_HELP, "v28-voice-help"},
  };
  if (ui_live_behind_menu()) ui_handle_key(UI_KEY_STOP);
  for (size_t i = 0; i < sizeof shots / sizeof *shots; i++) {
    ui_show_home();
    go_to_rail(RAIL_LIVE);
    ui_open_place(shots[i].place);
    capture(display, directory, shots[i].name);
  }
  ui_show_home();
  return failed;
}

static int check_voice_suggestions(lv_display_t *display, const char *directory) {
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  ui_voice_confirm_place(UI_PLACE_FAVOURITES, "");
  capture(display, directory, "v30-voice-did-you-mean");
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "v30b-voice-did-you-mean-cancel");
  press(UI_KEY_OK, 1);
  ui_voice_confirm_place(UI_PLACE_STANDBY_AFTER, "");
  capture(display, directory, "v30c-voice-did-you-mean-deepest-path");
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  int failed = expect_voice(!ui_voice_busy(), "Cancel closes the question");
  ui_voice_confirm_place(UI_PLACE_FAVOURITES, "");
  press(UI_KEY_OK, 1);
  expect_page_title("Favourite channels");
  capture(display, directory, "v31-voice-did-you-mean-opened");
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  ui_voice_confirm_place(UI_PLACE_FAVOURITES, "No channel 500");
  capture(display, directory, "v32-voice-no-channel-did-you-mean");
  ui_voice_confirm_place(UI_PLACE_SHOWN_CHANNELS, "");
  capture(display, directory, "v33-voice-did-you-mean-long");
  ui_voice_confirm_place(UI_PLACE_SNAKE, "");
  capture(display, directory, "v34-voice-did-you-mean-game");
  press(UI_KEY_BACK, 1);
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_PROBLEM, 0, 0, "No channel 500",
    "Say a channel, like \xe2\x80\x9c" "ABC\xe2\x80\x9d"});
  capture(display, directory, "v35-voice-no-channel");
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_DONE, 0, 0, "Show favourites",
    "Favourites only"});
  capture(display, directory, "v36-voice-favourites-only");
  ui_voice_hide();
  failed += expect_voice(!ui_show_favourites_only(1) || ui_favourites_count(),
    "the favourites filter needs favourites");
  ui_open_place(UI_PLACE_SHOWN_CHANNELS);
  if (!ui_favourites_count()) expect_page_title("Favourite channels");
  ui_set_games_menu(0);
  ui_open_place(UI_PLACE_SYSTEM);
  expect_page_title("System");
  ui_open_place(UI_PLACE_SNAKE);
  failed += expect_voice(ui_game_playing(), "\"play snake\" starts Snake while Games is hidden");
  capture(display, directory, "v37-voice-game-while-hidden");
  press(UI_KEY_EXIT, 1);
  failed += expect_voice(!ui_game_playing(), "Exit closes a game started while Games is hidden");
  expect_page_title("System");
  capture(display, directory, "v37b-voice-game-while-hidden-exit");
  ui_set_games_menu(1);
  ui_open_place(UI_PLACE_SNAKE);
  pass_game_intro();
  failed += expect_voice(ui_game_playing(), "\"play snake\" starts Snake");
  capture(display, directory, "v38-voice-play-snake");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
  failed += expect_voice(!ui_game_playing(), "Quit closes the game");
  ui_set_games_menu(0);
  ui_open_place(UI_PLACE_SCREENSAVER_PREVIEW);
  failed += expect_voice(ui_screensaver_showing(), "\"preview screensaver\" starts it");
  press(UI_KEY_UP, 1);
  expect_page_title("Screensaver");
  capture(display, directory, "v39-voice-screensaver-preview-closed");
  ui_show_home();
  return failed;
}

static int check_voice_while_watching(lv_display_t *display, const char *directory) {
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  capture_after(display, directory, "v29-watching-before-voice", 6000);
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_WORKING, 0, 0, "", ""});
  int failed = expect_voice(ui_watch_channel(2), "a spoken channel tunes");
  ui_voice_hide();
  ui_player_update(UI_PLAYER_PLAYING, "");
  capture(display, directory, "v17-tuned-no-toast");
  failed += expect_voice(ui_watched_channel_number() == 2, "the tuned channel is on screen");
  ui_open_place(UI_PLACE_SETTINGS);
  failed += expect_voice(ui_live_behind_menu(), "a spoken place keeps live TV behind the menu");
  capture(display, directory, "v18-settings-over-live");
  ui_open_place(UI_PLACE_SUBTITLE_STYLE);
  capture(display, directory, "w01-voice-subtitle-style-over-live");
  ui_open_place(UI_PLACE_DISK_SPACE);
  capture(display, directory, "w02-voice-disk-space-over-live");
  failed += expect_voice(ui_playback(UI_PLAYBACK_PLAY), "play returns to live TV");
  failed += expect_voice(ui_watching(), "live TV shows again");
  failed += expect_voice(ui_zap_channel(1), "next channel tunes");
  ui_handle_key(UI_KEY_STOP);
  ui_show_home();
  failed += expect_voice(!ui_playback(UI_PLAYBACK_PAUSE), "pause with nothing playing reports it");
  return failed;
}

static int check_dots_without_space(void) {
  lv_obj_t *label = lv_label_create(lv_screen_active());
  lv_obj_set_style_text_font(label, ui_fonts.title, 0);
  lv_obj_set_height(label, lv_font_get_line_height(ui_fonts.title));
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
  lv_label_set_text(label, "Record Master Chef Australia Series Final");
  int failed = 0;
  for (int width = 60; width < 400 && !failed; width++) {
    lv_obj_set_width(label, width);
    lv_obj_update_layout(label);
    failed = strstr(lv_label_get_text(label), " ...") != NULL;
    if (failed) fprintf(stderr, "dots: a space before the dots at width %d: %s\n", width,
      lv_label_get_text(label));
  }
  lv_obj_delete(label);
  return failed;
}

static int expect_wayfinding(int passed, const char *what) {
  if (passed) return 0;
  fprintf(stderr, "Wayfinding: %s\n", what);
  return 1;
}

static int check_settings_hints(lv_display_t *display, const char *directory) {
  ui_show_home();
  open_settings_group(SETTINGS_POWER_AND_REMOTE);
  expect_hint("Back", "Settings");
  expect_hint("Exit", "Watch TV");
  capture(display, directory, "w03-settings-group-hint");
  ui_handle_key(UI_KEY_BLUE);
  int failed = expect_wayfinding(text_shown(lv_screen_active(), "Watch the last channel"),
    "Help names Exit as watching the last channel");
  ui_handle_key(UI_KEY_OK);
  open_settings_row(ROW_VOICE_SEARCH, "Voice search");
  expect_hint("Back", "Power and remote");
  expect_hint("Exit", "Watch TV");
  capture(display, directory, "w04-settings-page-hint");
  ui_open_place(UI_PLACE_SUBTITLE_STYLE);
  expect_page_title("Subtitle style");
  expect_hint("Back", "Subtitles and audio");
  ui_open_place(UI_PLACE_DISK_SPACE);
  expect_hint("Back", "Status");
  expect_hint("Exit", "Watch TV");
  ui_show_home();
  return failed;
}

static int check_status_no_actions(lv_display_t *display, const char *directory) {
  int failed = 0;
  const int presses_before = guide_update_presses + restart_presses;
  for (int row = 0; row < UI_HEALTH_ROWS; row++) {
    focus_status_row((enum status_row)row);
    ui_handle_key(UI_KEY_OK);
    ui_handle_key(UI_KEY_OK);
    ui_handle_key(UI_KEY_DOWN);
    ui_handle_key(UI_KEY_OK);
    failed += expect_wayfinding(!text_shown(lv_screen_active(), "Update now") &&
      !text_shown(lv_screen_active(), "Restart") &&
      !text_shown(lv_screen_active(), "Power settings") &&
      !text_shown(lv_screen_active(), "About Freetvbox"), "Status detail has no action buttons");
    failed += expect_wayfinding(hint_shown(lv_screen_active(), "Back", "Status"),
      "OK on a Status detail stays on the detail");
    if (row == STATUS_ROW_BOX) capture(display, directory, "w05-status-box-no-actions");
  }
  failed += expect_wayfinding(guide_update_presses + restart_presses == presses_before,
    "Status never runs the guide update or the restart");
  ui_show_home();
  return failed;
}

static int check_settings_restart_back(void) {
  int failed = 0;
  const int before = restart_presses;
  open_settings_group(SETTINGS_SYSTEM);
  open_settings_row(ROW_RESTART_AND_RESET, "Restart and reset");
  open_settings_row(ROW_RESTART, "Restart Freetvbox?");
  expect_hint("Back", "Restart and reset");
  press(UI_KEY_BACK, 1);
  expect_page_title("Restart and reset");
  failed += expect_wayfinding(restart_presses == before,
    "Back from the restart question does not restart");
  ui_show_home();
  return failed;
}

static int check_voice_sheet_back(lv_display_t *display, const char *directory) {
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  const uint32_t bluey = sample_event_id(2, "Austin");
  const struct ui_voice_result results[] = {
    {"Bluey", "Today 6:00pm \xc2\xb7 ABC Kids", bluey, -1, 0, PROGRAMME_RESULT},
    {"Bluey's Big Play", "Saturday 9:00am \xc2\xb7 ABC Kids", bluey, -1, 0, PROGRAMME_RESULT},
    {"Bluey", "Recorded Tuesday 9 December", 0, 0, 0, PROGRAMME_RESULT},
  };
  ui_voice_show_results("bluey", results, 3);
  ui_handle_key(UI_KEY_DOWN);
  const uint32_t focused_second = frame_hash(display);
  ui_handle_key(UI_KEY_OK);
  int failed = expect_wayfinding(ui_guide_details_open(), "OK opens the programme sheet");
  expect_hint("Back", "Results");
  capture(display, directory, "w08-voice-sheet-results-hint");
  ui_handle_key(UI_KEY_BACK);
  failed += expect_wayfinding(ui_voice_showing_results(),
    "Back on a sheet from voice reopens the results");
  failed += expect_wayfinding(!ui_guide_details_open(), "Back closes the programme sheet");
  failed += expect_wayfinding(frame_hash(display) == focused_second,
    "the reopened results keep the focused row");
  capture(display, directory, "w07-voice-sheet-back-to-results");
  ui_handle_key(UI_KEY_BACK);
  failed += expect_wayfinding(!ui_voice_showing_results(), "Back then closes the results");
  ui_show_home();
  ui_open_programme(bluey);
  expect_no_hint("Back");
  ui_handle_key(UI_KEY_BACK);
  failed += expect_wayfinding(!ui_voice_showing_results(),
    "a sheet not opened from voice closes to the grid");
  failed += expect_wayfinding(!ui_guide_details_open(), "Back closes that sheet");
  ui_show_home();
  return failed + check_voice_sheet_left(results) + check_search_sheet_left(results);
}

static int expect_left_to_guide_menu(const char *opened_from) {
  char what[UI_TEXT];
  ui_handle_key(UI_KEY_LEFT);
  snprintf(what, sizeof what, "Left on a sheet from %s closes the sheet", opened_from);
  int failed = expect_wayfinding(!ui_guide_details_open(), what);
  snprintf(what, sizeof what, "Left on a sheet from %s leaves the results shut", opened_from);
  failed += expect_wayfinding(!ui_voice_showing_results() && !ui_search_showing(), what);
  snprintf(what, sizeof what, "Left on a sheet from %s moves focus to the menu", opened_from);
  failed += expect_wayfinding(!ui_focus_in_content(), what);
  ui_handle_key(UI_KEY_RIGHT);
  snprintf(what, sizeof what, "Left on a sheet from %s lands on the Guide row", opened_from);
  failed += expect_wayfinding(ui_focus_in_content() && ui_guide_takes_page_keys(), what);
  ui_show_home();
  return failed;
}

static int check_voice_sheet_left(const struct ui_voice_result *results) {
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  ui_voice_show_results("bluey", results, 3);
  ui_handle_key(UI_KEY_OK);
  return expect_left_to_guide_menu("voice");
}

static int check_search_sheet_left(const struct ui_voice_result *results) {
  ui_show_home();
  go_to_rail(RAIL_LIVE);
  ui_open_search();
  ui_search_show_results("bluey", results, 3);
  ui_search_submit();
  ui_handle_key(UI_KEY_OK);
  int failed = expect_wayfinding(ui_guide_details_open(), "OK on a search result opens the sheet");
  expect_hint("Back", "Results");
  ui_handle_key(UI_KEY_BACK);
  failed += expect_wayfinding(ui_search_showing(), "Back on a sheet from search reopens Search");
  ui_handle_key(UI_KEY_OK);
  return failed + expect_left_to_guide_menu("search");
}

static int check_wayfinding(lv_display_t *display, const char *directory) {
  return check_settings_hints(display, directory) + check_status_no_actions(display, directory) + check_settings_restart_back() +
    check_voice_sheet_back(display, directory);
}

#define SCREENSAVER_SEED 7
#define SCREENSAVER_FRAME_MS 40
#define SCREENSAVER_CLIP_FRAMES 150
#define SCREENSAVER_LEAD_FRAMES 10
#define SCREENSAVER_CORNER_LIMIT_MS (30 * 60 * 1000)
#define SCREENSAVER_DIRTY_FRAMES 100
#define SCREENSAVER_DIRTY_LIMIT 60000
#define WORDMARK_HOLD_MS 3000
#define WORDMARK_MUTE_TRANSITION_MS 1000
#define SCREENSAVER_IDLE_MS (10 * 60 * 1000)
#define SCREENSAVER_PAST_IDLE_MS (SCREENSAVER_IDLE_MS + 60 * 1000)

static uint64_t rendered_pixels;

static void count_rendered(lv_event_t *event) {
  const lv_display_t *display = lv_event_get_target(event);
  for (uint32_t i = 0; i < display->inv_p; i++) {
    if (!display->inv_area_joined[i]) rendered_pixels += lv_area_get_size(&display->inv_areas[i]);
  }
}

static void open_screensaver_page(void) {
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  open_settings_row(ROW_SCREENSAVER, "Screensaver");
}

static void run_for(int advance_ms) {
  for (int elapsed = 0; elapsed < advance_ms; elapsed += 10) {
    fake_ms += 10;
    lv_timer_handler();
  }
}

static int expect_screensaver(int passed, const char *what) {
  if (passed) return 0;
  fprintf(stderr, "Screensaver: expected %s\n", what);
  return 1;
}

static int check_screensaver_dirty_area(lv_display_t *display) {
  lv_display_add_event_cb(display, count_rendered, LV_EVENT_RENDER_START, NULL);
  rendered_pixels = 0;
  run_for(SCREENSAVER_DIRTY_FRAMES * SCREENSAVER_FRAME_MS);
  lv_display_remove_event_cb_with_user_data(display, count_rendered, NULL);
  const uint64_t per_frame = rendered_pixels / SCREENSAVER_DIRTY_FRAMES;
  fprintf(stderr, "screensaver dirty pixels per frame: %llu\n", (unsigned long long)per_frame);
  return expect_screensaver(per_frame < SCREENSAVER_DIRTY_LIMIT,
    "small redraw areas while the chips drift");
}

static int capture_screensaver_corner(lv_display_t *display, const char *directory) {
  int waited = 0;
  while (!ui_screensaver_corner_bounces() && waited < SCREENSAVER_CORNER_LIMIT_MS) {
    run_for(SCREENSAVER_FRAME_MS);
    waited += SCREENSAVER_FRAME_MS;
  }
  fprintf(stderr, "screensaver corner bounce after %d ms of drift search\n", waited);
  capture_after(display, directory, "s19-screensaver-corner-bounce", 0);
  capture_after(display, directory, "s19b-screensaver-corner-after", 400);
  return expect_screensaver(ui_screensaver_corner_bounces() > 0, "a corner bounce");
}

static int expect_no_screensaver_after_idle(const char *what) {
  run_for(SCREENSAVER_PAST_IDLE_MS);
  return expect_screensaver(!ui_screensaver_showing(), what);
}

static int check_screensaver_never(void) {
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  int failed = expect_no_screensaver_after_idle("no screensaver while live TV plays");
  press(UI_KEY_BACK, 1);
  failed += expect_no_screensaver_after_idle("no screensaver over the menu with live TV behind");
  press(UI_KEY_STOP, 1);
  ui_offer_update();
  pass_key_guard();
  failed += expect_no_screensaver_after_idle("no screensaver over the update question");
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  ui_resolution_confirm_show("1080p", 15);
  failed += expect_no_screensaver_after_idle("no screensaver over the resolution question");
  ui_resolution_confirm_hide();
  ui_screensaver_start();
  ui_offer_update();
  pass_key_guard();
  failed += expect_screensaver(!ui_screensaver_showing() && ui_update_offered(),
    "the update question to replace the screensaver");
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  return failed;
}

static lv_obj_t *shown_label_with_text(lv_obj_t *object, const char *text);

#include "seek-checks.h"
#include "tempo-checks.h"

static int ad_pill_shown(void) {
  return text_shown(lv_screen_active(), "Ad break · OK to skip");
}

static void capture_ad_break_playback(lv_display_t *display, const char *directory) {
  ui_player_update(UI_PLAYER_PLAYING, "");
  ui_player_set_progress(1000, 3480);
  ui_player_set_ad_break(1140, 0);
  capture(display, directory, "08zb-recording-ad-break");
  ui_handle_key(UI_KEY_OK);
  expect(!ad_pill_shown(), "ad break: OK hides the skip prompt");
  capture(display, directory, "08zc-recording-ad-break-skipped");
  ui_player_set_progress(1700, 3480);
  ui_player_set_ad_break(1850, 1);
  expect(!ad_pill_shown(), "ad break: automatic skip leaves no prompt");
  capture(display, directory, "08zd-recording-ad-break-skipped-automatically");
  ui_player_set_progress(2000, 3480);
  ui_player_set_ad_break(-1, 0);
  ui_player_set_ad_break(2150, 0);
  ui_handle_key(UI_KEY_INFO);
  capture(display, directory, "08ze-recording-ad-break-with-banner");
  ui_player_set_ad_break(-1, 0);
}

static void capture_ad_break_settings(lv_display_t *display, const char *directory) {
  ui_set_ad_break_settings(0, 0);
  open_playback_page();
  focus_settings_row(ROW_AD_BREAKS);
  capture(display, directory, "s30-playback-ad-breaks");
  press(UI_KEY_OK, 1);
  expect_page_title("Ad break detection");
  capture(display, directory, "s31-ad-break-detection-off");
  press(UI_KEY_OK, 1);
  capture(display, directory, "s32-ad-break-detection-on");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "s33-ad-break-skip-automatically-on");
  press(UI_KEY_BACK, 1);
  capture(display, directory, "s34-playback-ad-breaks-on");
}

static int screen_text_shown(const char *text);

static int saved_skip_back;
static int saved_skip_forward;
static int saved_live_pause_hours;

static void note_skip_back(int seconds) {
  saved_skip_back = seconds;
}

static void note_skip_forward(int seconds) {
  saved_skip_forward = seconds;
}

static void note_live_pause_hours(int hours) {
  saved_live_pause_hours = hours;
}

static void show_disk_room(double free_gb, double gb_per_hour) {
  struct ui_status status = *ui_status_latest();
  status.disk_free_gb = free_gb;
  status.sensors.recording_gb_per_hour = gb_per_hour;
  ui_update(&status);
}

static void check_skip_length_page(lv_display_t *display, const char *directory) {
  open_settings_row(ROW_SKIP_LENGTH, "Skip length");
  press(UI_KEY_OK, 1);
  expect(saved_skip_back == 30, "skip length: OK steps Skip back from 10 to 30 seconds");
  press(UI_KEY_OK, 3);
  expect(saved_skip_back == 10, "skip length: Skip back wraps from 5 minutes to 10 seconds");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(saved_skip_forward == 120, "skip length: OK steps Skip forward from 30 s to 2 minutes");
  capture(display, directory, "pb-03-skip-length");
  press(UI_KEY_BACK, 1);
  expect_page_title("Playback");
  expect(screen_text_shown("10 s back, 2 min forward"), "skip length: the row shows both lengths");
  ui_set_skip_lengths(10, 30);
}

static void check_live_pause_page(lv_display_t *display, const char *directory) {
  open_settings_row(ROW_LIVE_PAUSE, "Pause and rewind live TV");
  expect(ui_settings_row() == 1, "live pause: the page opens on 2 hours, the first setting");
  capture(display, directory, "pb-04-live-pause-lengths");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(saved_live_pause_hours == 4, "live pause: OK saves 4 hours");
  expect_page_title("Playback");
  expect(screen_text_shown("Up to 4 hours"), "live pause: the row shows the choice");
  show_disk_room(31, 1.57);
  ui_set_live_pause_hours_kept(1);
  open_settings_row(ROW_LIVE_PAUSE, "Pause and rewind live TV");
  expect(ui_settings_row() == 2, "live pause: a nearly full disk keeps the choice");
  expect(text_contains_shown(lv_screen_active(), "Up to 1 hour for now, because the disk"),
    "live pause: the page shows why 1 hour is kept");
  capture(display, directory, "pb-05-live-pause-low-disk");
  ui_set_live_pause_hours_kept(4);
  expect(!text_contains_shown(lv_screen_active(), "Up to 1 hour for now, because the disk"),
    "live pause: the reason goes when there is space again");
  press(UI_KEY_BACK, 1);
}

static void check_playback_settings(lv_display_t *display, const char *directory) {
  const struct ui_playback_handlers playback_handlers = {
    note_skip_back, note_skip_forward, note_live_pause_hours,
  };
  const struct ui_status status = *ui_status_latest();
  ui_set_playback_handlers(&playback_handlers);
  ui_set_skip_lengths(10, 30);
  ui_set_live_pause_hours(2);
  show_disk_room(841, 1.57);
  ui_show_home();
  open_settings_group(SETTINGS_RECORDINGS);
  focus_settings_row(ROW_PLAYBACK);
  capture(display, directory, "pb-01-settings-recordings");
  open_settings_row(ROW_PLAYBACK, "Playback");
  focus_settings_row(ROW_LIVE_PAUSE);
  capture(display, directory, "pb-02-playback");
  check_skip_length_page(display, directory);
  check_live_pause_page(display, directory);
  ui_set_live_pause_hours(2);
  ui_update(&status);
  ui_set_playback_handlers(&(struct ui_playback_handlers){0});
  ui_show_home();
}

static void expect_skip(enum ui_key key, int seconds, const char *label) {
  skipped_seconds = 0;
  press(key, 1);
  expect(skipped_seconds == seconds, label);
  expect(screen_text_shown(label), label);
}

static void check_recording_skips(lv_display_t *display, const char *directory) {
  ui_player_update(UI_PLAYER_PLAYING, "");
  ui_player_set_progress(1180, 3480);
  ui_set_skip_lengths(30, 120);
  expect_skip(UI_KEY_LEFT, -30, "Back 30s");
  capture(display, directory, "pb-06-back-30s");
  ui_player_set_progress(1330, 3480);
  expect_skip(UI_KEY_RIGHT, 120, "Forward 2 min");
  capture(display, directory, "pb-07-forward-2-min");
  ui_player_set_progress(2000, 3480);
  ui_player_set_ad_break(2150, 0);
  expect_skip(UI_KEY_RIGHT, 120, "Forward 2 min");
  expect(ad_pill_shown(), "skip length: Right in an ad break keeps the skip prompt");
  capture(display, directory, "pb-08-ad-break-forward-2-min");
  skipped_seconds = 0;
  press(UI_KEY_OK, 1);
  expect(skipped_seconds == 150, "skip length: OK skips the whole ad break");
  ui_player_set_ad_break(-1, 0);
  ui_set_skip_lengths(10, 120);
  capture_help(display, directory, "pb-09-help-recording");
  ui_set_skip_lengths(300, 300);
  ui_handle_key(UI_KEY_BLUE);
  expect(ui_help_fits(), "skip length: the longest Help line fits");
  ui_handle_key(UI_KEY_OK);
  ui_set_skip_lengths(10, 30);
}

static void check_live_skips(lv_display_t *display, const char *directory) {
  ui_player_update(UI_PLAYER_PLAYING, "");
  const struct ui_timeshift behind = {1, 1, 0, 1, 900, 5400, 0, 0};
  ui_player_set_timeshift(&behind);
  ui_set_skip_lengths(300, 120);
  expect_skip(UI_KEY_LEFT, -300, "Back 5 min");
  capture(display, directory, "pb-10-live-back-5-min");
  expect_skip(UI_KEY_RIGHT, 120, "Forward 2 min");
  capture(display, directory, "pb-11-live-forward-2-min");
  ui_set_skip_lengths(10, 30);
  const struct ui_timeshift paused = {1, 1, 1, 1, 5050, 7200, 0, 0};
  ui_player_update(UI_PLAYER_PAUSED, "");
  ui_player_set_timeshift(&paused);
  expect(screen_text_shown("Paused · 1:24:10 behind live"), "live pause: over an hour behind");
  capture(display, directory, "pb-12-live-paused-over-an-hour");
  ui_player_update(UI_PLAYER_PLAYING, "");
  const struct ui_timeshift full = {0, 0, 0, 1, 0, 0, 0, 1};
  ui_player_set_timeshift(&full);
  press(UI_KEY_PLAY_PAUSE, 1);
  expect(screen_text_shown("Live TV can't be paused. The disk is full."),
    "live pause: a full disk shows the reason");
  capture(display, directory, "pb-13-live-disk-full");
  press(UI_KEY_OK, 1);
  press(UI_KEY_REWIND, 1);
  expect(screen_text_shown("Live TV can't be paused. The disk is full."),
    "live pause: Rewind shows the same reason");
  const struct ui_timeshift live = {1, 0, 0, 1, 0, 0, 0, 0};
  ui_player_set_timeshift(&live);
  press(UI_KEY_OK, 1);
}

static int check_logo_after_screensaver(lv_display_t *display, const char *directory);
static int check_screensaver_score(lv_display_t *display, const char *directory);
static int frames_to_first_goal(void);

static int check_corner_goal_rates(void);

static int check_corner_goals_page(lv_display_t *display, const char *directory) {
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "s04b-corner-goals-focused");
  press(UI_KEY_OK, 1);
  expect_page_title("Corner goals");
  capture(display, directory, "s04c-corner-goals-choices");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Screensaver");
  int failed = expect_screensaver(corner_goals_saved == UI_CORNER_GOALS_OFTEN &&
    ui_screensaver_corner_goals() == UI_CORNER_GOALS_OFTEN, "Often to be chosen and saved");
  capture(display, directory, "s04d-corner-goals-often");
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  failed += expect_screensaver(corner_goals_saved == UI_CORNER_GOALS_SOMETIMES,
    "Sometimes to be chosen again");
  return failed + check_corner_goal_rates();
}

#define GOAL_RATE_SEEDS 32
#define GOAL_RATE_SECONDS (30 * 60)
#define GOAL_RATE_SEPARATION 1.5

struct goal_rate_band {
  enum ui_corner_goals choice;
  const char *name;
  double fewest_minutes;
  double most_minutes;
};

static const struct goal_rate_band goal_rate_bands[] = {
  {UI_CORNER_GOALS_RARELY, "Rarely", 6.5, 14},
  {UI_CORNER_GOALS_SOMETIMES, "Sometimes", 3.2, 5.4},
  {UI_CORNER_GOALS_OFTEN, "Often", 1.15, 1.9},
};

#define GOAL_RATE_BAND_COUNT ((int)(sizeof goal_rate_bands / sizeof *goal_rate_bands))

static double minutes_between_goals(enum ui_corner_goals choice) {
  ui_set_corner_goals(choice);
  int goals = 0;
  for (int seed = 1; seed <= GOAL_RATE_SEEDS; seed++) {
    goals += ui_screensaver_count_goals((uint32_t)seed * 7919u, GOAL_RATE_SECONDS);
  }
  const double minutes = GOAL_RATE_SEEDS * GOAL_RATE_SECONDS / 60.0;
  return goals ? minutes / goals : minutes * 2;
}

static int check_corner_goal_rates(void) {
  double minutes[GOAL_RATE_BAND_COUNT];
  int failed = 0;
  for (int i = 0; i < GOAL_RATE_BAND_COUNT; i++) {
    const struct goal_rate_band *band = &goal_rate_bands[i];
    minutes[i] = minutes_between_goals(band->choice);
    fprintf(stderr, "corner goals %s: one goal every %.2f min\n", band->name, minutes[i]);
    failed += expect_screensaver(minutes[i] >= band->fewest_minutes &&
      minutes[i] <= band->most_minutes, "each corner goals choice in its rate band");
  }
  for (int i = 1; i < GOAL_RATE_BAND_COUNT; i++) {
    failed += expect_screensaver(minutes[i - 1] >= minutes[i] * GOAL_RATE_SEPARATION,
      "each corner goals choice clearly more often than the one before");
  }
  ui_set_corner_goals(UI_CORNER_GOALS_OFF);
  const int off_goals = ui_screensaver_count_goals(7919u, GOAL_RATE_SECONDS);
  failed += expect_screensaver(!off_goals && ui_screensaver_corner_bounces() > 0,
    "Off to keep corner bounces with no goals");
  ui_set_corner_goals(UI_CORNER_GOALS_SOMETIMES);
  return failed;
}

static int capture_screensaver(lv_display_t *display, const char *directory) {
  ui_set_screensaver_held(0);
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  focus_settings_row(ROW_SCREENSAVER);
  capture(display, directory, "s01-picture-and-sound-screensaver");
  press(UI_KEY_OK, 1);
  expect_page_title("Screensaver");
  capture(display, directory, "s02-screensaver-on");
  press(UI_KEY_OK, 1);
  capture(display, directory, "s03-screensaver-off");
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Start after");
  capture(display, directory, "s04-start-after");
  press(UI_KEY_BACK, 1);
  int failed = check_corner_goals_page(display, directory);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "s05-preview-focused");
  const uint32_t preview_focused = frame_hash(display);
  ui_screensaver_seed(SCREENSAVER_SEED);
  ui_screensaver_set_tv_off(1);
  press(UI_KEY_OK, 1);
  failed += expect_screensaver(ui_screensaver_showing(), "Preview to start it");
  capture_after(display, directory, "s10-screensaver-fade", 150);
  capture_after(display, directory, "s11-screensaver-chips-pop", 330);
  failed += expect_screensaver(!ui_screensaver_resting(),
    "Preview to keep drawing after a TV-off report from before it started");
  capture_after(display, directory, "s12-screensaver-chips-row", 340);
  capture_after(display, directory, "s13-screensaver-wind-up", 420);
  capture_after(display, directory, "s14-screensaver-knock", 120);
  capture_after(display, directory, "s15-screensaver-fly-off", 240);
  capture_after(display, directory, "s16-screensaver-flying", 600);
  capture_after(display, directory, "s17-screensaver-drift", 4000);
  failed += check_screensaver_dirty_area(display);
  capture_after(display, directory, "s18-screensaver-drift-later", 0);
  failed += capture_screensaver_corner(display, directory);
  press(UI_KEY_OK, 1);
  failed += expect_screensaver(!ui_screensaver_showing(), "any key to dismiss it");
  expect_page_title("Screensaver");
  capture(display, directory, "s20-screensaver-dismissed");
  failed += check_logo_after_screensaver(display, directory);
  failed += check_screensaver_score(display, directory);
  run_for(SCREENSAVER_IDLE_MS + 2000);
  failed += expect_screensaver(ui_screensaver_showing(), "it to start after 10 idle minutes");
  run_for(2000);
  ui_screensaver_set_tv_off(1);
  run_for(200);
  failed += expect_screensaver(ui_screensaver_resting(), "it to stop drawing when the TV is off");
  ui_screensaver_set_tv_off(0);
  press(UI_KEY_UP, 1);
  failed += expect_screensaver(!ui_screensaver_showing(), "Up to dismiss it");
  run_for(WORDMARK_HOLD_MS + WORDMARK_MUTE_TRANSITION_MS + 100);
  failed += expect_screensaver(frame_hash(display) == preview_focused,
    "the dismissing key to leave the menu as it was");
  failed += check_screensaver_never();
  ui_set_screensaver_held(1);
  return failed;
}

#define SCORE_FADE_MS 1500
#define SCORE_HOLD_MS 1000
#define SCORE_SETTLE_MS 3000
#define SCORE_GOAL_LEAD_FRAMES 8

static void start_seeded_screensaver(void) {
  ui_screensaver_clear_scores();
  ui_screensaver_seed(SCREENSAVER_SEED);
  ui_screensaver_start();
  run_for(SCORE_SETTLE_MS);
}

static int check_score_peek_and_fade(lv_display_t *display, const char *directory) {
  start_seeded_screensaver();
  capture_after(display, directory, "s40-score-before", 0);
  press(UI_KEY_INFO, 1);
  int failed = expect_screensaver(ui_screensaver_showing() && ui_screensaver_score_showing(),
    "Info to show the score and keep the screensaver");
  capture_after(display, directory, "s41-score-fade-in-start", 300);
  capture_after(display, directory, "s42-score-fade-in-half", 450);
  capture_after(display, directory, "s43-score-fade-in-end", 750);
  capture_after(display, directory, "s44-score-hold", SCORE_HOLD_MS / 2);
  capture_after(display, directory, "s45-score-fade-out-start", SCORE_HOLD_MS / 2 + 300);
  capture_after(display, directory, "s46-score-fade-out-half", 450);
  run_for(SCORE_FADE_MS);
  failed += expect_screensaver(ui_screensaver_showing() && !ui_screensaver_score_showing(),
    "the score to fade out after the hold and leave the screensaver");
  capture_after(display, directory, "s47-score-gone", 0);
  ui_screensaver_stop();
  return failed;
}

static int check_score_hold_restart(void) {
  start_seeded_screensaver();
  press(UI_KEY_INFO, 1);
  run_for(SCORE_FADE_MS + 600);
  press(UI_KEY_INFO, 1);
  run_for(SCORE_FADE_MS + 700);
  int failed = expect_screensaver(ui_screensaver_score_showing(),
    "a second Info to restart the hold");
  run_for(SCORE_FADE_MS);
  failed += expect_screensaver(!ui_screensaver_score_showing(), "the restarted hold to end");
  ui_screensaver_stop();
  return failed;
}

static int check_score_other_key_dismisses(void) {
  start_seeded_screensaver();
  press(UI_KEY_INFO, 1);
  run_for(500);
  press(UI_KEY_UP, 1);
  const int failed = expect_screensaver(!ui_screensaver_showing() && !ui_screensaver_score_showing(),
    "another key to dismiss the screensaver and the score");
  return failed;
}

static int check_score_goal_interrupt(lv_display_t *display, const char *directory) {
  const int goal_frames = frames_to_first_goal() - SCORE_SETTLE_MS / SCREENSAVER_FRAME_MS;
  start_seeded_screensaver();
  int frame = 0;
  while (frame < goal_frames - SCORE_GOAL_LEAD_FRAMES) {
    run_for(SCREENSAVER_FRAME_MS);
    frame++;
  }
  press(UI_KEY_INFO, 1);
  capture_after(display, directory, "s50-score-before-goal", SCREENSAVER_FRAME_MS * 4);
  int failed = expect_screensaver(ui_screensaver_score_showing(), "the score before the goal");
  while (!ui_screensaver_goals() && frame < goal_frames + SCORE_GOAL_LEAD_FRAMES) {
    run_for(SCREENSAVER_FRAME_MS);
    frame++;
  }
  failed += expect_screensaver(ui_screensaver_celebrating() && !ui_screensaver_score_showing(),
    "a goal to hide the score at once");
  capture_after(display, directory, "s51-score-goal-takes-over", 400);
  ui_screensaver_stop();
  return failed;
}

static int check_screensaver_score(lv_display_t *display, const char *directory) {
  int failed = check_score_peek_and_fade(display, directory);
  failed += check_score_hold_restart();
  failed += check_score_other_key_dismisses();
  failed += check_score_goal_interrupt(display, directory);
  return failed;
}

static int check_logo_after_screensaver(lv_display_t *display, const char *directory) {
  ui_screensaver_start();
  run_for(2000);
  int failed = expect_screensaver(ui_screensaver_showing(), "the screensaver to start");
  capture(display, directory, "s30-logo-screensaver");
  ui_screensaver_stop();
  failed += expect_screensaver(ui_wordmark_first_colour() == COLOUR_BRAND_BLUE,
    "the logo in colour when the screensaver closes");
  capture_after(display, directory, "s31-logo-just-after", 0);
  run_for(WORDMARK_HOLD_MS - 200);
  failed += expect_screensaver(ui_wordmark_first_colour() == COLOUR_BRAND_BLUE,
    "the logo in colour during the wait");
  run_for(200 + WORDMARK_MUTE_TRANSITION_MS + 100);
  failed += expect_screensaver(ui_wordmark_first_colour() == COLOUR_TEXT_1,
    "the logo muted after the wait");
  capture(display, directory, "s32-logo-muted");
  ui_screensaver_start();
  run_for(2000);
  ui_screensaver_stop();
  run_for(1500);
  ui_screensaver_start();
  run_for(WORDMARK_HOLD_MS + WORDMARK_MUTE_TRANSITION_MS + 1000);
  failed += expect_screensaver(ui_wordmark_first_colour() == COLOUR_BRAND_BLUE,
    "the muting to cancel when the screensaver returns");
  ui_screensaver_stop();
  run_for(WORDMARK_HOLD_MS + WORDMARK_MUTE_TRANSITION_MS + 100);
  failed += expect_screensaver(ui_wordmark_first_colour() == COLOUR_TEXT_1,
    "the logo muted after the second close");
  return failed;
}

static int capture_screensaver_clip(lv_display_t *display, const char *directory) {
  ui_show_home();
  ui_set_screensaver_held(0);
  open_screensaver_page();
  focus_settings_row(ROW_SCREENSAVER_PREVIEW);
  settle(display);
  char name[64];
  for (int frame = 0; frame < SCREENSAVER_CLIP_FRAMES; frame++) {
    if (frame == SCREENSAVER_LEAD_FRAMES) {
      ui_screensaver_seed(SCREENSAVER_SEED);
      press(UI_KEY_OK, 1);
    }
    snprintf(name, sizeof name, "frame-%03d", frame);
    capture_after(display, directory, name, SCREENSAVER_FRAME_MS);
  }
  return 0;
}

static int capture_screensaver_collision_clip(lv_display_t *display, const char *directory) {
  ui_show_home();
  ui_set_screensaver_held(0);
  ui_screensaver_seed(SCREENSAVER_SEED);
  ui_screensaver_start();
  int frames = 0;
  const int frame_limit = SCREENSAVER_CORNER_LIMIT_MS / SCREENSAVER_FRAME_MS;
  while (!ui_screensaver_drift_collisions() && frames < frame_limit) {
    run_for(SCREENSAVER_FRAME_MS);
    frames++;
  }
  fprintf(stderr, "screensaver drift collision after %d frames\n", frames);
  ui_screensaver_stop();
  ui_screensaver_seed(SCREENSAVER_SEED);
  ui_screensaver_start();
  const int lead = frames > SCREENSAVER_CLIP_FRAMES / 2 ? frames - SCREENSAVER_CLIP_FRAMES / 2 : 0;
  run_for(lead * SCREENSAVER_FRAME_MS);
  char name[64];
  for (int frame = 0; frame < SCREENSAVER_CLIP_FRAMES; frame++) {
    snprintf(name, sizeof name, "frame-%03d", frame);
    capture_after(display, directory, name, SCREENSAVER_FRAME_MS);
  }
  return !ui_screensaver_drift_collisions();
}

#define GOAL_CLIP_MARGIN_FRAMES 25

static uint64_t largest_render;

static void note_largest_render(lv_event_t *event) {
  const lv_display_t *display = lv_event_get_target(event);
  uint64_t frame_pixels = 0;
  for (uint32_t i = 0; i < display->inv_p; i++) {
    if (!display->inv_area_joined[i]) frame_pixels += lv_area_get_size(&display->inv_areas[i]);
  }
  rendered_pixels += frame_pixels;
  if (frame_pixels > largest_render) largest_render = frame_pixels;
}

static int frames_to_first_goal(void) {
  ui_screensaver_clear_scores();
  ui_screensaver_seed(SCREENSAVER_SEED);
  ui_screensaver_start();
  int frames = 0;
  const int frame_limit = SCREENSAVER_CORNER_LIMIT_MS / SCREENSAVER_FRAME_MS;
  while (!ui_screensaver_goals() && frames < frame_limit) {
    run_for(SCREENSAVER_FRAME_MS);
    frames++;
  }
  ui_screensaver_stop();
  return frames;
}

static int capture_screensaver_goal_clip(lv_display_t *display, const char *directory) {
  ui_show_home();
  ui_set_screensaver_held(0);
  const int frames = frames_to_first_goal();
  fprintf(stderr, "screensaver goal after %d ms of drift search\n", frames * SCREENSAVER_FRAME_MS);
  ui_screensaver_clear_scores();
  ui_screensaver_seed(SCREENSAVER_SEED);
  ui_screensaver_start();
  const int lead = frames > GOAL_CLIP_MARGIN_FRAMES ? frames - GOAL_CLIP_MARGIN_FRAMES : 0;
  run_for(lead * SCREENSAVER_FRAME_MS);
  const int clip_frames =
    2 * GOAL_CLIP_MARGIN_FRAMES + ui_goal_duration_ms() / SCREENSAVER_FRAME_MS + 2;
  char name[64];
  int goal_frame = -1;
  int celebration_frames = 0;
  rendered_pixels = 0;
  largest_render = 0;
  for (int frame = 0; frame < clip_frames; frame++) {
    const int counting = ui_screensaver_celebrating();
    if (counting) lv_display_add_event_cb(display, note_largest_render, LV_EVENT_RENDER_START, NULL);
    snprintf(name, sizeof name, "frame-%03d", frame);
    capture_after(display, directory, name, SCREENSAVER_FRAME_MS);
    if (counting) {
      lv_display_remove_event_cb_with_user_data(display, note_largest_render, NULL);
      celebration_frames++;
    }
    if (goal_frame < 0 && ui_screensaver_goals()) goal_frame = frame;
  }
  fprintf(stderr, "screensaver goal at clip frame %d, %d celebration frames, "
    "%llu rendered pixels per frame, largest %llu\n", goal_frame, celebration_frames,
    (unsigned long long)(celebration_frames ? rendered_pixels / celebration_frames : 0),
    (unsigned long long)largest_render);
  const int resumed = ui_screensaver_showing() && !ui_screensaver_celebrating();
  ui_screensaver_stop();
  return goal_frame < 0 || !resumed;
}


static int chosen_sleep_minutes = -1;
static enum ui_notice_kind answered_notice;
static enum ui_notice_answer notice_answer;
static int reminder_requests;
static struct ui_reminder requested_reminder;

static void note_sleep_minutes(int minutes) {
  chosen_sleep_minutes = minutes;
  ui_set_sleep_timer(minutes, minutes);
}

static void note_notice_answer(enum ui_notice_kind kind, enum ui_notice_answer answer) {
  answered_notice = kind;
  notice_answer = answer;
}

static void note_reminder(enum ui_reminder_action action, const struct ui_reminder *reminder) {
  reminder_requests++;
  requested_reminder = *reminder;
  if (action == UI_REMINDER_ADD) ui_set_reminders(reminder, 1);
  else ui_set_reminders(reminder, 0);
}

static void pass_key_guard(void) {
  fake_ms += 600;
}

static void show_sample_notice(enum ui_notice_kind kind, const char *title, const char *detail,
  const char *accept, const char *dismiss) {
  raise_sample_notice(kind, title, detail, accept, dismiss);
  pass_key_guard();
}

static void raise_sample_notice(enum ui_notice_kind kind, const char *title, const char *detail,
  const char *accept, const char *dismiss) {
  struct ui_notice notice = {.kind = kind};
  snprintf(notice.title, sizeof notice.title, "%s", title);
  snprintf(notice.detail, sizeof notice.detail, "%s", detail);
  snprintf(notice.accept, sizeof notice.accept, "%s", accept);
  snprintf(notice.dismiss, sizeof notice.dismiss, "%s", dismiss);
  ui_show_notice(&notice);
}

static void capture_disk_notices(lv_display_t *display, const char *directory) {
  struct ui_sensors sensors = sample_status().sensors;
  sensors.disk_checked = 1;
  sensors.disk_passed = 1;
  sensors.disk_hours = 74484;
  sensors.disk_worn_sectors = 0;
  struct ui_notice notice;
  ui_show_home();
  expect(disk_notice_due(&sensors) == UI_DISK_CONCERN_NONE, "an old disk alone shows no message");
  sensors.disk_worn_sectors = 8;
  disk_notice_describe(&sensors, &notice);
  ui_show_notice(&notice);
  pass_key_guard();
  capture(display, directory, "45a-disk-notice-worn");
  expect(ui_voice_blocked() == UI_VOICE_BLOCK_QUESTION, "a notice blocks voice search");
  expect(!ui_on_menu_screen(), "a notice is not the plain menu");
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  expect(answered_notice == UI_NOTICE_DISK && notice_answer == UI_NOTICE_DISMISS,
    "Close dismisses the disk notice");
  expect(ui_notice_shown() == UI_NOTICE_NONE, "the disk notice closes");
  sensors.disk_passed = 0;
  disk_notice_describe(&sensors, &notice);
  ui_show_notice(&notice);
  pass_key_guard();
  capture(display, directory, "45b-disk-notice-failing");
  press(UI_KEY_OK, 1);
  expect(notice_answer == UI_NOTICE_ACCEPT, "OK chooses Disk health");
  ui_show_home();
}

static void capture_sleep_timer(lv_display_t *display, const char *directory) {
  watch_from_live_list(1);
  press(UI_KEY_RED, 1);
  expect(ui_sleep_sheet_open(), "Red opens the sleep timer while watching live TV");
  capture(display, directory, "45c-sleep-sheet-over-live");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(chosen_sleep_minutes == 30, "the sheet chooses 30 minutes");
  expect(!ui_sleep_sheet_open(), "the sheet closes after a choice");
  capture_after(display, directory, "45d-sleep-chosen-message", 100);
  press(UI_KEY_MENU, 1);
  capture(display, directory, "45e-menu-over-live-sleep-hint");
  show_sample_notice(UI_NOTICE_SLEEP, "Going to standby in 60 seconds",
    "Press any button to keep watching.", "", "");
  capture(display, directory, "45f-sleep-countdown");
  press(UI_KEY_DOWN, 1);
  expect(answered_notice == UI_NOTICE_SLEEP && ui_notice_shown() == UI_NOTICE_NONE,
    "any button closes the countdown");
  press(UI_KEY_STOP, 1);
  ui_show_home();
  ui_set_sleep_timer(60, 42);
  open_power_page();
  capture(display, directory, "45g-settings-power-sleep");
  focus_settings_row(ROW_SLEEP_TIMER);
  press(UI_KEY_OK, 1);
  expect_page_title("Sleep timer");
  capture(display, directory, "45h-settings-sleep-timer");
  settings_to_first_row();
  press(UI_KEY_OK, 1);
  expect(chosen_sleep_minutes == 0, "Off turns the sleep timer off");
  ui_show_home();
}

static void capture_standby_settings(lv_display_t *display, const char *directory) {
  ui_show_home();
  ui_set_follow_tv(1);
  ui_set_standby_after(240);
  open_power_page();
  capture(display, directory, "45ma-settings-power-standby");
  open_settings_row(ROW_STANDBY_WITH_TV, "Standby with the TV");
  expect(text_shown(lv_screen_active(), "Go to standby when the TV turns off"),
    "Standby with the TV lists the On choice");
  capture(display, directory, "45mb-standby-with-the-tv");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Power");
  open_settings_row(ROW_STANDBY_WITH_TV, "Standby with the TV");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Power");
  open_settings_row(ROW_STANDBY_AFTER_NO_USE, "Standby after no use");
  expect(text_shown(lv_screen_active(), "4 hours"), "Standby after no use lists 4 hours");
  capture(display, directory, "45md-standby-after-no-use");
  press(UI_KEY_BACK, 1);
  expect_page_title("Power");
  ui_show_home();
  watch_from_live_list(1);
  show_sample_notice(UI_NOTICE_SLEEP, "Going to standby in 60 seconds",
    "Press any button to stay on.", "", "");
  capture(display, directory, "45me-no-use-countdown");
  ui_hide_notice(UI_NOTICE_SLEEP);
  press(UI_KEY_STOP, 1);
  ui_show_home();
}

static void select_reminder_row(void) {
  ui_show_home();
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_RIGHT, 1);
  ui_recordings_show_tab(1);
  press(UI_KEY_DOWN, 3);
}

static void check_reminder_cancels(lv_display_t *display, const char *directory) {
  const struct ui_reminder kept = requested_reminder;
  select_reminder_row();
  press(UI_KEY_OK, 1);
  expect(text_shown(lv_screen_active(), "Cancel this reminder?"), "the reminder sheet opens");
  capture(display, directory, "45ka-scheduled-cancel-reminder");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(ui_reminder_count() == 0, "Cancel reminder in Scheduled removes it");
  ui_set_reminders(&kept, 1);
  select_reminder_row();
  ui_set_reminders(&kept, 0);
  expect(ui_reminder_count() == 0, "a reminder can vanish while its row is selected");
  ui_set_reminders(&kept, 1);
}

static void capture_reminders(lv_display_t *display, const char *directory) {
  ui_show_home();
  focus_guide_channel(1);
  press(UI_KEY_RIGHT, 2);
  press(UI_KEY_OK, 1);
  press(UI_KEY_RIGHT, 3);
  capture(display, directory, "45i-guide-remind-me");
  const int before = reminder_requests;
  press(UI_KEY_OK, 1);
  expect(reminder_requests == before + 1 && requested_reminder.channel_number == 2,
    "Remind me asks for a reminder on the focused channel");
  capture(display, directory, "45j-guide-reminder-set");
  press(UI_KEY_OK, 1);
  expect(ui_reminder_count() == 0, "Cancel reminder on the Guide sheet removes it");
  press(UI_KEY_OK, 1);
  expect(ui_reminder_count() == 1, "Remind me sets it again");
  ui_handle_key(UI_KEY_BACK);
  ui_show_home();
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_RIGHT, 1);
  ui_recordings_show_tab(1);
  capture(display, directory, "45k-scheduled-with-reminder");
  check_reminder_cancels(display, directory);
  ui_show_home();
  watch_from_live_list(0);
  char title[UI_LONG_TEXT];
  snprintf(title, sizeof title, "%s is starting", requested_reminder.title);
  char detail[UI_LONG_TEXT];
  snprintf(detail, sizeof detail, "Now on %s", requested_reminder.channel);
  show_sample_notice(UI_NOTICE_REMINDER, title, detail, "Watch", "Not now");
  capture(display, directory, "45l-reminder-over-live");
  press(UI_KEY_OK, 1);
  expect(answered_notice == UI_NOTICE_REMINDER && notice_answer == UI_NOTICE_ACCEPT,
    "OK on a reminder chooses Watch");
  press(UI_KEY_STOP, 1);
  ui_show_home();
}

#define GAME_MOTION_MS 4000
#define GAME_MOTION_LIMIT_PERCENT 3
#define BOX_STATUS_MS 1000
#define SNAKE_HEAD_COLOUR 0xa8f0e1

struct game_motion {
  const char *name;
  int row;
  uint32_t ball_colour;
  uint32_t mover_colour;
  enum ui_key move_key;
  FILE *log;
  int frames;
  uint32_t last_frame_ms;
  uint32_t longest_gap_ms;
  uint32_t shortest_gap_ms;
  uint64_t dirty_total;
  uint64_t dirty_most;
  lv_point_t last_ball;
  lv_point_t last_mover;
  int ball_steps;
  int ball_step_least;
  int ball_step_most;
  uint32_t last_move_ms;
  uint32_t move_gap_least;
  uint32_t move_gap_most;
};

static const int box_loop_late_ms[] = {0, 1, 0, 3, 0, 1, 6, 0, 2, 0, 0, 4};

static uint32_t bg_colour_of(lv_obj_t *object) {
  return lv_color_to_u32(lv_obj_get_style_bg_color(object, 0)) & 0xffffff;
}

static lv_obj_t *find_game_object(lv_obj_t *parent, uint32_t colour) {
  const int on_board = lv_obj_get_width(parent) >= ui_px(800) &&
    bg_colour_of(parent) == COLOUR_SURFACE_1;
  for (uint32_t i = 0; i < lv_obj_get_child_count(parent); i++) {
    lv_obj_t *child = lv_obj_get_child(parent, (int32_t)i);
    if (lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN)) continue;
    if (on_board && bg_colour_of(child) == colour) return child;
    lv_obj_t *found = find_game_object(child, colour);
    if (found) return found;
  }
  return NULL;
}

static lv_point_t game_object_at(uint32_t colour) {
  lv_obj_t *object = colour ? find_game_object(lv_screen_active(), colour) : NULL;
  if (!object) return (lv_point_t){-1, -1};
  return (lv_point_t){lv_obj_get_x(object), lv_obj_get_y(object)};
}

static uint64_t dirty_pixels(const lv_display_t *display) {
  uint64_t total = 0;
  for (uint32_t i = 0; i < display->inv_p; i++) {
    if (!display->inv_area_joined[i]) total += lv_area_get_size(&display->inv_areas[i]);
  }
  return total;
}

static void note_ball_step(struct game_motion *motion, lv_point_t ball) {
  const int moved = motion->last_ball.x >= 0 && ball.x >= 0;
  const int step = moved ? abs(ball.x - motion->last_ball.x) : 0;
  motion->last_ball = ball;
  if (!step || step > ui_px(60)) return;
  if (!motion->ball_steps || step < motion->ball_step_least) motion->ball_step_least = step;
  if (step > motion->ball_step_most) motion->ball_step_most = step;
  motion->ball_steps++;
}

static void note_mover_step(struct game_motion *motion, lv_point_t mover) {
  const lv_point_t before = motion->last_mover;
  motion->last_mover = mover;
  if (before.x < 0 || (before.x == mover.x && before.y == mover.y)) return;
  const uint32_t gap = fake_ms - motion->last_move_ms;
  if (motion->last_move_ms) {
    if (!motion->move_gap_least || gap < motion->move_gap_least) motion->move_gap_least = gap;
    if (gap > motion->move_gap_most) motion->move_gap_most = gap;
  }
  motion->last_move_ms = fake_ms;
}

static void log_game_frame(lv_event_t *event) {
  struct game_motion *motion = lv_event_get_user_data(event);
  const uint64_t dirty = dirty_pixels(lv_event_get_target(event));
  const uint32_t gap = motion->frames ? fake_ms - motion->last_frame_ms : 0;
  const lv_point_t ball = game_object_at(motion->ball_colour);
  const lv_point_t mover = game_object_at(motion->mover_colour);
  note_ball_step(motion, ball);
  note_mover_step(motion, mover);
  if (motion->frames && gap > motion->longest_gap_ms) motion->longest_gap_ms = gap;
  if (motion->frames && (!motion->shortest_gap_ms || gap < motion->shortest_gap_ms)) {
    motion->shortest_gap_ms = gap;
  }
  if (motion->frames) motion->dirty_total += dirty;
  if (motion->frames && dirty > motion->dirty_most) motion->dirty_most = dirty;
  fprintf(motion->log, "GAME=%s FRAME=%d MS=%u GAP_MS=%u DIRTY_PX=%llu BALL=%d,%d MOVER=%d,%d\n",
    motion->name, motion->frames, fake_ms, gap, (unsigned long long)dirty, (int)ball.x,
    (int)ball.y, (int)mover.x, (int)mover.y);
  motion->last_frame_ms = fake_ms;
  motion->frames++;
}

static void run_like_box(int duration_ms, enum ui_key move_key) {
  const uint32_t until = fake_ms + (uint32_t)duration_ms;
  const int late_count = (int)(sizeof box_loop_late_ms / sizeof box_loop_late_ms[0]);
  uint32_t next_press = fake_ms + 700;
  uint32_t next_status = fake_ms + BOX_STATUS_MS;
  int presses = 0;
  for (int pass = 0; (int32_t)(fake_ms - until) < 0; pass++) {
    if ((int32_t)(fake_ms - next_status) >= 0) {
      const struct ui_status status = sample_status();
      ui_update(&status);
      next_status = fake_ms + BOX_STATUS_MS;
    }
    const uint32_t idle_ms = lv_timer_handler();
    const uint32_t late = (uint32_t)box_loop_late_ms[pass % late_count];
    const uint32_t slept = (idle_ms < 30 ? idle_ms : 30) + late;
    fake_ms += slept ? slept : 1;
    if (!move_key || (int32_t)(fake_ms - next_press) < 0) continue;
    const enum ui_key back = move_key == UI_KEY_UP ? UI_KEY_DOWN : UI_KEY_LEFT;
    ui_handle_key((presses / 3) % 2 ? back : move_key);
    presses++;
    next_press = fake_ms + 450;
  }
}

static int measure_game_motion(lv_display_t *display, struct game_motion *motion) {
  games_to_first_row();
  press(UI_KEY_DOWN, motion->row);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  motion->last_ball = (lv_point_t){-1, -1};
  motion->last_mover = (lv_point_t){-1, -1};
  lv_display_add_event_cb(display, log_game_frame, LV_EVENT_RENDER_START, motion);
  run_like_box(GAME_MOTION_MS, motion->move_key);
  lv_display_remove_event_cb_with_user_data(display, log_game_frame, motion);
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
  const uint64_t measured = (uint64_t)(motion->frames > 1 ? motion->frames - 1 : 1);
  const uint64_t mean = motion->dirty_total / measured;
  const double screen_percent = 100.0 * (double)mean / (double)(WIDTH * HEIGHT);
  fprintf(stderr, "game motion %s: FPS=%d GAP_MS=%u..%u DIRTY_PX_MEAN=%llu DIRTY_PX_MOST=%llu "
    "SCREEN_PERCENT_MEAN=%.2f BALL_STEP_PX=%d..%d MOVE_GAP_MS=%u..%u\n", motion->name,
    motion->frames * 1000 / GAME_MOTION_MS, motion->shortest_gap_ms, motion->longest_gap_ms,
    (unsigned long long)mean, (unsigned long long)motion->dirty_most,
    screen_percent, motion->ball_step_least,
    motion->ball_step_most, motion->move_gap_least, motion->move_gap_most);
  return screen_percent > GAME_MOTION_LIMIT_PERCENT;
}

static int runner_frames_differ(lv_display_t *display, int frames) {
  static uint32_t incremental[MAX_PIXELS];
  const size_t bytes = (size_t)WIDTH * (size_t)HEIGHT * sizeof pixels[0];
  int differed = 0;
  for (int i = 0; i < frames; i++) {
    steer_runner_for(20);
    lv_refr_now(display);
    memcpy(incremental, pixels, bytes);
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(display);
    differed += memcmp(incremental, pixels, bytes) != 0;
  }
  return differed;
}

static void clear_runner_course(struct runner_game *game) {
  game->hazard_count = 0;
  game->platform_count = 0;
  game->cue_count = 0;
  memset(game->pickups, 0, sizeof game->pickups);
  memset(&game->rope, 0, sizeof game->rope);
  memset(game->flyers, 0, sizeof game->flyers);
  memset(&game->portal, 0, sizeof game->portal);
  game->forced_count = 0;
  game->course_end = 1e9f;
  game->clear_from = 1e9f;
}

static void stage_runner(struct runner_game *game, int metres) {
  clear_runner_course(game);
  run_for(MOCK_SETTLE_MS);
  clear_runner_course(game);
  game->running = 1;
  game->over = 0;
  game->metres = metres;
  game->metre_part = 0;
  game->next_milestone = (metres / RUNNER_MILESTONE_METRES + 1) * RUNNER_MILESTONE_METRES;
  game->next_bonus = (metres / RUNNER_BONUS_LIFE_METRES + 1) * RUNNER_BONUS_LIFE_METRES;
  game->height = 0;
  game->rise = 0;
  game->carry = 0;
  game->grounded = 1;
  game->air_jumped = 0;
  game->sprung = 0;
  game->coyote_ms = 0;
  game->buffer_ms = 0;
  game->respawn_ms = 0;
  game->blinking_ms = 0;
  game->shields = 0;
  game->streak = 0;
  game->best_metres = 0;
  game->best_passed = 0;
}

static void add_staged_hazard(struct runner_game *game, struct runner_hazard hazard) {
  game->hazards[game->hazard_count++] = hazard;
}

static void add_staged_chip(struct runner_game *game, float centre, float bottom, int kind) {
  const float size = kind == RUNNER_SHIELD_CHIP ? RUNNER_SHIELD_SIZE : RUNNER_PICKUP_SIZE;
  for (int i = 0; i < RUNNER_PICKUPS; i++) {
    if (game->pickups[i].shown) continue;
    game->pickups[i] = (struct runner_pickup){centre - size / 2,
      bottom + (RUNNER_SIZE - size) / 2, 1, (uint8_t)kind, 0};
    return;
  }
}

static void add_staged_arc(struct runner_game *game, float from, float rise, int shield_middle) {
  const float speed = runner_speed(game);
  const float apex = rise / RUNNER_GRAVITY;
  for (int step = -2; step <= 2; step++) {
    const float seconds = apex + (float)step * 60.0f / speed;
    const float up = rise * seconds - RUNNER_GRAVITY * seconds * seconds / 2;
    if (seconds <= 0 || up < 40.0f) continue;
    const int kind = step == 0 && shield_middle ? RUNNER_SHIELD_CHIP : RUNNER_YELLOW_CHIP;
    add_staged_chip(game, from + speed * seconds, up, kind);
  }
}

static void print_redraw(const char *name, struct redraw_cost cost);
static struct redraw_cost measure_redraw_for(lv_display_t *display, int duration_ms);
static int runner_hurt_or_blinking(const struct runner_game *game);
static void open_runner_for_mockup(lv_display_t *display);
static void report_play_cost(lv_display_t *display);

static int runner_sprung(const struct runner_game *game) {
  return game->sprung;
}

static int runner_at_top(const struct runner_game *game) {
  return game->sprung && game->rise <= 0;
}

static int runner_on_ledge(const struct runner_game *game) {
  return game->grounded && game->height > 0;
}

static int runner_streak_three(const struct runner_game *game) {
  return game->streak >= 3;
}

static int runner_streak_top(const struct runner_game *game) {
  return game->streak >= RUNNER_STREAK_TOP;
}

static int runner_passed_best(const struct runner_game *game) {
  return game->best_passed;
}

static int runner_holding(const struct runner_game *game) {
  return game->rope.held;
}

static int runner_let_go(const struct runner_game *game) {
  return game->rope.spent && !game->rope.held;
}

static int runner_rope_ahead(const struct runner_game *game) {
  return game->rope.shown && !game->rope.spent && runner_press_due(game) &&
    game->rope.back - RUNNER_X < 600.0f;
}

static int runner_spring_lesson(const struct runner_game *game) {
  for (int i = 0; i < game->hazard_count; i++) {
    const struct runner_hazard *hazard = &game->hazards[i];
    if (hazard->kind == RUNNER_SPRING && hazard->x < RUNNER_X + 560.0f) return 1;
  }
  return 0;
}

static int runner_sprung_landed(const struct runner_game *game) {
  return game->grounded && game->fell > 200.0f;
}

static void wait_for_runner(int (*reached)(const struct runner_game *), int limit_ms) {
  const struct runner_game *game = ui_games_runner();
  for (int spent = 0; spent < limit_ms && !reached(game); spent += 4) run_for(4);
  if (!reached(game)) fprintf(stderr, "Runner mock-up: a capture state was not reached\n");
}

static void capture_mock_spring(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  stage_runner(game, 120);
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 300.0f, RUNNER_SPRING_WIDTH,
    RUNNER_SPRING, 0, 0});
  add_staged_arc(game, RUNNER_X + 300.0f - RUNNER_HIT_SIZE / 2, RUNNER_SPRING_SPEED, 0);
  capture_after(display, directory, "runner-mock-a1-spring", 20);
  wait_for_runner(runner_sprung, 3000);
  capture_after(display, directory, "runner-mock-a2-spring", 12);
  wait_for_runner(runner_at_top, 3000);
  capture_after(display, directory, "runner-mock-a3-spring", 0);
}

static void capture_mock_trail(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  stage_runner(game, 800);
  const float speed = runner_speed(game);
  const float from = RUNNER_X + RUNNER_SIZE / 2 + 0.3f * speed;
  add_staged_hazard(game, (struct runner_hazard){from + 0.355f * speed - RUNNER_CHIP / 2,
    RUNNER_CHIP, RUNNER_STACK, 1, 0});
  add_staged_arc(game, from, RUNNER_JUMP_SPEED, 0);
  capture_after(display, directory, "runner-mock-b1-trail", 20);
  run_for(280);
  press(UI_KEY_OK, 1);
  wait_for_runner(runner_streak_three, 2000);
  capture_after(display, directory, "runner-mock-b2-trail", 40);
  wait_for_runner(runner_streak_top, 2000);
  capture_after(display, directory, "runner-mock-b3-trail", 60);
}

static void capture_mock_shield(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  stage_runner(game, 300);
  const float speed = runner_speed(game);
  const float from = RUNNER_X + RUNNER_SIZE / 2 + 0.3f * speed;
  add_staged_hazard(game, (struct runner_hazard){from + 0.355f * speed - RUNNER_CHIP / 2,
    RUNNER_CHIP, RUNNER_STACK, 1, 0});
  add_staged_arc(game, from, RUNNER_JUMP_SPEED, 1);
  capture_after(display, directory, "runner-mock-c1-shield", 20);
  stage_runner(game, 300);
  game->shields = 1;
  capture_after(display, directory, "runner-mock-c2-shield", 20);
  capture_after(display, directory, "runner-mock-c3-shield", 580);
  stage_runner(game, 300);
  game->shields = RUNNER_MOST_SHIELDS;
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 360.0f, RUNNER_CHIP, RUNNER_STACK, 2,
    0});
  capture_after(display, directory, "runner-mock-c4-shield", 600);
  wait_for_runner(runner_hurt_or_blinking, 3000);
  capture_after(display, directory, "runner-mock-c5-shield", 160);
  stage_runner(game, 300);
  game->shields = RUNNER_MOST_SHIELDS;
  const struct redraw_cost shielded = measure_redraw_for(display, 1200);
  game->shields = 0;
  const struct redraw_cost plain = measure_redraw_for(display, 1200);
  fprintf(stderr, "runner shield pulse: DIRTY_PX_MEAN=%llu, without a shield %llu\n",
    (unsigned long long)(shielded.total / (uint64_t)(shielded.frames ? shielded.frames : 1)),
    (unsigned long long)(plain.total / (uint64_t)(plain.frames ? plain.frames : 1)));
}

static void capture_mock_flag(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  stage_runner(game, 400);
  game->best_metres = 412;
  capture_after(display, directory, "runner-mock-d1-best-flag", 20);
  wait_for_runner(runner_passed_best, 4000);
  capture_after(display, directory, "runner-mock-d2-best-flag", 180);
}

static void note_redraw(lv_event_t *event) {
  struct redraw_cost *cost = lv_event_get_user_data(event);
  const uint64_t dirty = dirty_pixels(lv_event_get_target(event));
  cost->total += dirty;
  if (dirty > cost->most) cost->most = dirty;
  cost->frames++;
}

static struct redraw_cost measure_redraw(lv_display_t *display,
  int (*going)(const struct runner_game *)) {
  struct redraw_cost cost = {0, 0, 0};
  lv_display_add_event_cb(display, note_redraw, LV_EVENT_RENDER_START, &cost);
  for (int spent = 0; spent < 3000 && going(ui_games_runner()); spent += 20) run_for(20);
  lv_display_remove_event_cb_with_user_data(display, note_redraw, &cost);
  return cost;
}

static struct redraw_cost measure_redraw_for(lv_display_t *display, int duration_ms) {
  struct redraw_cost cost = {0, 0, 0};
  lv_display_add_event_cb(display, note_redraw, LV_EVENT_RENDER_START, &cost);
  run_for(duration_ms);
  lv_display_remove_event_cb_with_user_data(display, note_redraw, &cost);
  return cost;
}

static void note_full_frame(lv_event_t *event) {
  int *full = lv_event_get_user_data(event);
  *full += dirty_pixels(lv_event_get_target(event)) >= (uint64_t)WIDTH * (uint64_t)HEIGHT;
}

static void report_play_cost(lv_display_t *display) {
  struct redraw_cost cost = {0, 0, 0};
  int full = 0;
  lv_display_add_event_cb(display, note_redraw, LV_EVENT_RENDER_START, &cost);
  lv_display_add_event_cb(display, note_full_frame, LV_EVENT_RENDER_START, &full);
  steer_runner_for(60000);
  lv_display_remove_event_cb_with_user_data(display, note_redraw, &cost);
  lv_display_remove_event_cb_with_user_data(display, note_full_frame, &full);
  print_redraw("over 60 s of steered play", cost);
  fprintf(stderr, "runner full-screen frames over 60 s of steered play: %d of %d, %d m\n", full,
    cost.frames, ui_games_runner()->metres);
}

static void print_redraw(const char *name, struct redraw_cost cost) {
  const uint64_t mean = cost.frames ? cost.total / (uint64_t)cost.frames : 0;
  fprintf(stderr, "runner redraw %s: FRAMES=%d DIRTY_PX_MEAN=%llu DIRTY_PX_MOST=%llu "
    "SCREEN_PERCENT_MEAN=%.2f\n", name, cost.frames, (unsigned long long)mean,
    (unsigned long long)cost.most, 100.0 * (double)mean / (double)(WIDTH * HEIGHT));
}

static void report_rope_cost(lv_display_t *display, struct runner_game *game) {
  const struct runner_game held = *game;
  print_redraw("holding the rope", measure_redraw(display, runner_holding));
  *game = held;
  game->rope.shown = 0;
  print_redraw("on the same swing with the rope hidden", measure_redraw(display, runner_holding));
  const float angle = RUNNER_ROPE_SWING;
  const float across = RUNNER_ROPE_LENGTH * sinf(angle) + 6.0f;
  const float down = RUNNER_ROPE_LENGTH + 6.0f;
  const float scale = (float)ui_px(1000) / 1000.0f * 0.9f;
  fprintf(stderr, "runner rope box at the end of its swing: %.0f x %.0f px\n", across * scale,
    (RUNNER_ROPE_LENGTH * cosf(angle) + 6.0f) * scale);
  fprintf(stderr, "runner rope box at the lowest point: %.0f x %.0f px\n", 6.0f * scale,
    down * scale);
}

static void capture_mock_rope(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  struct runner_game saved;
  clear_runner_course(game);
  run_for(MOCK_SETTLE_MS);
  for (uint32_t seed = 1; seed < 200; seed++) {
    runner_start(game, seed);
    game->running = 1;
    game->metres = 600;
    game->next_milestone = 700;
    game->next_bonus = 1000;
    const struct runner_game *view = game;
    for (int spent = 0; spent < 60000 && !runner_rope_ahead(view) && !view->over; spent += 20) {
      if (runner_press_due(view) && !view->rope.shown) press(UI_KEY_OK, 1);
      run_for(20);
    }
    if (runner_rope_ahead(view)) break;
  }
  saved = *game;
  run_for(80);
  press(UI_KEY_OK, 1);
  capture_after(display, directory, "runner-mock-e1-rope", 140);
  wait_for_runner(runner_holding, 2000);
  capture_after(display, directory, "runner-mock-e2-rope", 0);
  struct runner_game held = *game;
  report_rope_cost(display, game);
  *game = held;
  while (game->rope.held && game->rope.phase < 0.62f) run_for(4);
  press(UI_KEY_OK, 1);
  capture_after(display, directory, "runner-mock-e3-rope", 160);
  *game = saved;
  run_for(80);
  press(UI_KEY_OK, 1);
  wait_for_runner(runner_let_go, 4000);
  capture_after(display, directory, "runner-mock-e4-rope", 60);
}

static void capture_mock_ledges(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  stage_runner(game, 300);
  const float speed = runner_speed(game);
  const float centre = RUNNER_X + RUNNER_SIZE / 2 + 0.8f * speed;
  add_staged_hazard(game, (struct runner_hazard){centre - RUNNER_CHIP / 2, RUNNER_CHIP,
    RUNNER_STACK, 1, 0});
  const float ledge = centre - 0.1f * speed;
  game->platforms[game->platform_count++] = (struct runner_platform){ledge, 1.0f * speed,
    RUNNER_LEDGE_LOW};
  for (int i = 0; i < 4; i++) {
    add_staged_chip(game, centre + 0.35f * speed + 60.0f * (float)i, RUNNER_LEDGE_LOW,
      RUNNER_YELLOW_CHIP);
  }
  run_for(440);
  press(UI_KEY_OK, 1);
  wait_for_runner(runner_on_ledge, 2000);
  capture_after(display, directory, "runner-mock-f1-ledges", 100);
  stage_runner(game, 450);
  const float spring = RUNNER_X + 240.0f;
  const float fast = runner_speed(game);
  const float contact = spring - RUNNER_HIT_SIZE / 2;
  add_staged_hazard(game, (struct runner_hazard){spring, RUNNER_SPRING_WIDTH, RUNNER_SPRING, 0,
    0});
  game->platforms[game->platform_count++] = (struct runner_platform){contact + 0.5f * fast,
    0.63f * fast, RUNNER_LEDGE_HIGH};
  for (int i = 0; i < 3; i++) {
    add_staged_chip(game, contact + 0.68f * fast + 60.0f * (float)i, RUNNER_LEDGE_HIGH,
      RUNNER_YELLOW_CHIP);
  }
  capture_after(display, directory, "runner-mock-f2-ledges", 20);
  wait_for_runner(runner_on_ledge, 3000);
  capture_after(display, directory, "runner-mock-f3-ledges", 60);
}

static void capture_mock_lesson(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  clear_runner_course(game);
  run_for(MOCK_SETTLE_MS);
  runner_start(game, 5);
  game->running = 1;
  const struct runner_game *view = game;
  for (int spent = 0; spent < 60000 && !(view->metres > 90 && runner_spring_lesson(view));
    spent += 20) {
    if (runner_press_due(view)) press(UI_KEY_OK, 1);
    run_for(20);
  }
  capture_after(display, directory, "runner-mock-g1-lesson", 0);
}

static int runner_hurt_or_blinking(const struct runner_game *game) {
  return game->respawn_ms > 0 || game->blinking_ms > 0;
}

static void capture_mock_crash(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  stage_runner(game, 300);
  game->lives = 3;
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 300.0f, RUNNER_CHIP, RUNNER_STACK, 2,
    0});
  wait_for_runner(runner_hurt, 3000);
  capture_after(display, directory, "runner-mock-h1-crash", 30);
  capture_after(display, directory, "runner-mock-h2-crash", 170);
  run_for(1600);
  stage_runner(game, 300);
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 120.0f, RUNNER_SPRING_WIDTH,
    RUNNER_SPRING, 0, 0});
  wait_for_runner(runner_sprung, 2000);
  wait_for_runner(runner_sprung_landed, 3000);
  capture_after(display, directory, "runner-mock-h3-crash", 40);
}

static void open_runner_for_mockup(lv_display_t *display) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  ui_set_games_menu(1);
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  settle(display);
  games_to_first_row();
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  run_for(600);
  press(UI_KEY_OK, 1);
}

#define RACER_MOCK_FRAMES 50
#define RACER_MOCK_WARM_MS 12000
#define RACER_COST_TOP 4
#define RACER_TOAST_GONE_MS 800

struct racer_draw_count {
  const lv_obj_t *target;
  int tasks;
};

static struct racer_draw_count racer_draw_counts[RACER_COST_TOP * 8];
static int racer_draw_targets;

static void open_racer_for_mockup(lv_display_t *display) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  ui_set_games_menu(1);
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  settle(display);
  games_to_first_row();
  press(UI_KEY_DOWN, RACER_ROW);
  ui_games_set_racer_seed(RACER_CAPTURE_SEED);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  run_for(600);
}

static void stage_racer_scene(int stage, int land, int light, float into) {
  struct racer_game *game = staged_racer();
  clear_racer_road();
  run_for(RACER_TOAST_GONE_MS);
  clear_racer_road();
  game->stage = stage;
  game->land = land;
  game->light = light;
  game->last_light = light;
  game->travelled = (float)(stage - 1) * RACER_STAGE_METRES + into;
  game->distance = (int)game->travelled;
  game->stage_shown_ms = 0;
  game->blink_ms = 0;
  game->crash_ms = 0;
  game->landing_ms = 0;
  game->air = 0;
  game->lives = RACER_START_LIVES;
  game->x = racer_lane_x(1);
  game->target = game->x;
  game->sliding = 0;
  game->curve = 0;
  game->bend_start = 1e9f;
  game->bend_length = 1000;
}

static void stage_racer_kind(enum racer_kind kind, int lane, float ahead) {
  stage_racer_car(lane, ahead);
  struct racer_game *game = staged_racer();
  for (int i = 0; i < RACER_ITEMS; i++) {
    if (game->items[i].kind == RACER_BLUE_CAR && game->items[i].ahead == ahead &&
      game->items[i].lane == lane) {
      game->items[i].kind = (uint8_t)kind;
    }
  }
}

static void stage_racer_line(int lane, int to_lane, int count, int turn, float ahead) {
  stage_racer_kind(RACER_CHIP, lane, ahead);
  struct racer_game *game = staged_racer();
  for (int i = 0; i < RACER_ITEMS; i++) {
    struct racer_item *item = &game->items[i];
    if (item->kind != RACER_CHIP || item->ahead != ahead) continue;
    item->to_lane = (uint8_t)to_lane;
    item->count = (uint8_t)count;
    item->turn = (uint8_t)turn;
    item->spacing = 0.25f * racer_cruise_speed(game);
  }
}

static void stage_racer_jump(int slot, unsigned ramps, int gap, float ahead) {
  struct racer_game *game = staged_racer();
  struct racer_jump *jump = &game->jumps[slot];
  memset(jump, 0, sizeof *jump);
  jump->ahead = ahead;
  jump->flight = RACER_AIR_SECONDS * racer_cruise_speed(game);
  jump->ramps = (uint8_t)ramps;
  jump->gap = (uint8_t)gap;
}

static void stage_racer_hazard(int slot, enum racer_hazard_kind kind, int lane, float ahead,
  float seconds) {
  struct racer_game *game = staged_racer();
  struct racer_hazard *hazard = &game->hazards[slot];
  memset(hazard, 0, sizeof *hazard);
  hazard->ahead = ahead;
  hazard->length = kind == RACER_LOG ? 2.0f : seconds * racer_cruise_speed(game);
  hazard->kind = (uint8_t)kind;
  hazard->lane = (uint8_t)lane;
}

static void capture_racer_scene(lv_display_t *display, const char *directory, const char *name) {
  run_for(20);
  capture_after(display, directory, name, 0);
}

static void capture_racer_lands(lv_display_t *display, const char *directory) {
  stage_racer_scene(1, RACER_COAST, RACER_DAY, 400);
  stage_racer_line(1, 1, 5, 5, 10);
  stage_racer_kind(RACER_ORANGE_CAR, 2, 28);
  stage_racer_kind(RACER_BLUE_CAR, 0, 60);
  capture_racer_scene(display, directory, "racer-mock-e-coast-day");
  stage_racer_scene(14, RACER_DESERT, RACER_DUSK, 400);
  staged_racer()->stage_shown_ms = 100000;
  stage_racer_hazard(0, RACER_SAND, 0, 10, 0.4f);
  stage_racer_kind(RACER_BLUE_CAR, 2, 26);
  stage_racer_kind(RACER_ORANGE_CAR, 1, 70);
  capture_racer_scene(display, directory, "racer-mock-d-desert-dusk");
  stage_racer_scene(15, RACER_FOREST, RACER_NIGHT, 400);
  stage_racer_hazard(0, RACER_LOG, 1, 16, 0);
  stage_racer_kind(RACER_ORANGE_CAR, 0, 34);
  stage_racer_kind(RACER_BLUE_CAR, 2, 115);
  stage_racer_kind(RACER_ORANGE_CAR, 1, 150);
  capture_racer_scene(display, directory, "racer-mock-f-forest-night");
  stage_racer_scene(7, RACER_CITY, RACER_NIGHT, 400);
  stage_racer_hazard(0, RACER_ROAD_WORKS, 2, 12, 1.5f);
  stage_racer_kind(RACER_BLUE_CAR, 0, 30);
  stage_racer_kind(RACER_ORANGE_CAR, 1, 130);
  capture_racer_scene(display, directory, "racer-mock-h-city-night");
  stage_racer_scene(20, RACER_SNOW, RACER_DAWN, 400);
  stage_racer_hazard(0, RACER_ICE, 1, 9, 0.4f);
  stage_racer_kind(RACER_ORANGE_CAR, 0, 36);
  stage_racer_kind(RACER_BLUE_CAR, 2, 80);
  capture_racer_scene(display, directory, "racer-mock-g-snow-dawn");
  stage_racer_scene(2, RACER_COAST, RACER_DUSK, 925);
  stage_racer_kind(RACER_ORANGE_CAR, 0, 40);
  capture_racer_scene(display, directory, "racer-mock-j-coast-to-desert");
}

static void capture_racer_jumps(lv_display_t *display, const char *directory) {
  stage_racer_scene(2, RACER_COAST, RACER_DUSK, 400);
  stage_racer_jump(0, 1u << 1, 0, 30);
  stage_racer_kind(RACER_BLUE_CAR, 0, 45);
  capture_racer_scene(display, directory, "racer-mock-a-ramp-jump");
  stage_racer_scene(5, RACER_FOREST, RACER_DAY, 400);
  stage_racer_jump(0, 1u << 1 | 1u << 2, 1, 0);
  struct racer_game *game = staged_racer();
  game->jumps[0].ahead = -game->jumps[0].flight * 0.3f;
  game->air = 1;
  capture_racer_scene(display, directory, "racer-mock-b-over-the-gap");
  stage_racer_scene(4, RACER_DESERT, RACER_DAWN, 400);
  stage_racer_jump(0, 1u << 0 | 1u << 2, 1, 22);
  stage_racer_kind(RACER_ORANGE_CAR, 1, 12);
  capture_racer_scene(display, directory, "racer-mock-c-gap-two-ramps");
  stage_racer_scene(15, RACER_FOREST, RACER_NIGHT, 400);
  stage_racer_jump(0, 1u << 0, 1, 20);
  capture_racer_scene(display, directory, "racer-mock-i-gap-one-ramp-night");
  stage_racer_scene(3, RACER_DESERT, RACER_NIGHT, 400);
  stage_racer_hazard(0, RACER_SAND, 2, 12, 0.4f);
  stage_racer_line(0, 1, 5, 2, 6);
  stage_racer_kind(RACER_BLUE_CAR, 2, 120);
  capture_racer_scene(display, directory, "racer-mock-l-desert-night");
}

static void count_racer_draw_task(lv_event_t *event) {
  const lv_obj_t *target = lv_event_get_target(event);
  for (int i = 0; i < racer_draw_targets; i++) {
    if (racer_draw_counts[i].target != target) continue;
    racer_draw_counts[i].tasks++;
    return;
  }
  if (racer_draw_targets >= (int)(sizeof racer_draw_counts / sizeof racer_draw_counts[0])) return;
  racer_draw_counts[racer_draw_targets++] = (struct racer_draw_count){target, 1};
}

static void watch_draw_tasks(lv_obj_t *object, int watch) {
  if (watch) {
    lv_obj_add_flag(object, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
    lv_obj_add_event_cb(object, count_racer_draw_task, LV_EVENT_DRAW_TASK_ADDED, NULL);
  } else {
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
    lv_obj_remove_event_cb(object, count_racer_draw_task);
  }
  for (uint32_t i = 0; i < lv_obj_get_child_count(object); i++) {
    watch_draw_tasks(lv_obj_get_child(object, (int32_t)i), watch);
  }
}

struct racer_peaks {
  int cars;
  int lines;
  int hazards;
  int jumps;
  int slots_full_ms;
};

static struct racer_peaks drive_racer_for(int duration_ms) {
  const struct racer_game *game = ui_games_racer();
  struct racer_peaks peaks = {0, 0, 0, 0, 0};
  for (int spent = 0; spent < duration_ms; spent += 20) {
    const int due = racer_steer_due(game);
    if (due) press(due < 0 ? UI_KEY_LEFT : UI_KEY_RIGHT, 1);
    run_for(20);
    struct racer_peaks now = {0, 0, 0, 0, 0};
    for (int i = 0; i < RACER_ITEMS; i++) {
      now.cars += racer_is_car(&game->items[i]);
      now.lines += game->items[i].kind == RACER_CHIP;
    }
    for (int i = 0; i < RACER_HAZARDS; i++) now.hazards += game->hazards[i].kind != 0;
    for (int i = 0; i < RACER_JUMPS; i++) now.jumps += game->jumps[i].ramps != 0;
    peaks.cars = now.cars > peaks.cars ? now.cars : peaks.cars;
    peaks.lines = now.lines > peaks.lines ? now.lines : peaks.lines;
    peaks.hazards = now.hazards > peaks.hazards ? now.hazards : peaks.hazards;
    peaks.jumps = now.jumps > peaks.jumps ? now.jumps : peaks.jumps;
    peaks.slots_full_ms += now.cars + now.lines == RACER_ITEMS ? 20 : 0;
  }
  return peaks;
}

static void report_racer_cost(lv_display_t *display, const char *name,
  struct racer_peaks peaks) {
  const struct racer_game *game = ui_games_racer();
  const struct redraw_cost dirty = measure_redraw_for(display, RACER_MOCK_FRAMES * 20);
  const uint64_t dirty_mean = dirty.frames ? dirty.total / (uint64_t)dirty.frames : 0;
  int cars = 0;
  int chips = 0;
  for (int i = 0; i < RACER_ITEMS; i++) {
    cars += racer_is_car(&game->items[i]);
    chips += game->items[i].kind == RACER_CHIP ? game->items[i].count : 0;
  }
  int hazards = 0;
  int jumps = 0;
  for (int i = 0; i < RACER_HAZARDS; i++) hazards += game->hazards[i].kind != 0;
  for (int i = 0; i < RACER_JUMPS; i++) jumps += game->jumps[i].ramps != 0;
  racer_draw_targets = 0;
  watch_draw_tasks(lv_screen_active(), 1);
  double most_ms = 0;
  double total_ms = 0;
  for (int frame = 0; frame < RACER_MOCK_FRAMES; frame++) {
    run_for(20);
    lv_obj_invalidate(lv_screen_active());
    struct timespec start;
    struct timespec end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    lv_refr_now(display);
    clock_gettime(CLOCK_MONOTONIC, &end);
    const double ms = (double)(end.tv_sec - start.tv_sec) * 1000.0 +
      (double)(end.tv_nsec - start.tv_nsec) / 1e6;
    total_ms += ms;
    most_ms = ms > most_ms ? ms : most_ms;
  }
  watch_draw_tasks(lv_screen_active(), 0);
  int all_tasks = 0;
  int top[RACER_COST_TOP] = {0};
  for (int i = 0; i < racer_draw_targets; i++) {
    const int tasks = racer_draw_counts[i].tasks;
    all_tasks += tasks;
    for (int t = 0; t < RACER_COST_TOP; t++) {
      if (tasks <= top[t]) continue;
      memmove(&top[t + 1], &top[t], sizeof top[0] * (size_t)(RACER_COST_TOP - 1 - t));
      top[t] = tasks;
      break;
    }
  }
  fprintf(stderr, "racer cost %s: STAGE=%d LAND=%d LIGHT=%d SPEED=%.0f CARS=%d CHIPS=%d "
    "HAZARDS=%d JUMPS=%d LVGL_OBJECTS=%u FILLS_PER_FRAME=%d BUSIEST_OBJECT_FILLS=%d,%d "
    "FULL_REDRAW_MS_MEAN=%.2f FULL_REDRAW_MS_MOST=%.2f DIRTY_PX_MEAN=%llu DIRTY_PX_MOST=%llu "
    "SCREEN_PERCENT_MEAN=%.1f PEAK_CARS=%d PEAK_LINES=%d PEAK_HAZARDS=%d PEAK_JUMPS=%d "
    "SLOTS_FULL_MS=%d of %d\n", name, game->stage, game->land,
    game->light, racer_cruise_speed(game), cars, chips, hazards, jumps,
    count_display_objects(display), all_tasks / RACER_MOCK_FRAMES, top[0] / RACER_MOCK_FRAMES,
    top[1] / RACER_MOCK_FRAMES, total_ms / RACER_MOCK_FRAMES, most_ms,
    (unsigned long long)dirty_mean, (unsigned long long)dirty.most,
    100.0 * (double)dirty_mean / (double)(WIDTH * HEIGHT), peaks.cars, peaks.lines,
    peaks.hazards, peaks.jumps, peaks.slots_full_ms, RACER_MOCK_WARM_MS);
}

static void measure_racer_stage(lv_display_t *display, const char *directory, int stage, int land,
  int light, const char *name) {
  stage_racer_scene(stage, land, light, 50);
  struct racer_game *game = staged_racer();
  game->traffic_due = 0;
  game->chip_due = 0;
  game->hazard_due = 0;
  game->next_jump_at = game->travelled + 1e6f;
  const struct racer_peaks peaks = drive_racer_for(RACER_MOCK_WARM_MS);
  game->land = land;
  game->light = light;
  game->last_light = light;
  stage_racer_jump(1, 1u << 1, 1, 120);
  game->stage_shown_ms = 0;
  report_racer_cost(display, name, peaks);
  if (directory) capture_after(display, directory, "racer-mock-k-stage-20-city-night", 0);
}

#define RACER_CLIP_FRAME_MS 40

struct racer_clip_step {
  int until_ms;
  enum ui_key held;
};

static int capture_racer_throttle_frames(lv_display_t *display, const char *directory) {
  static const struct racer_clip_step steps[] = {
    {1200, UI_KEY_NONE}, {4400, UI_KEY_UP}, {5400, UI_KEY_NONE}, {7000, UI_KEY_DOWN},
    {7800, UI_KEY_NONE},
  };
  open_racer_for_mockup(display);
  expect(text_shown(lv_screen_active(), "Faster"), "racer: the first run shows the OK Faster hint");
  const struct racer_game *game = ui_games_racer();
  enum ui_key held = UI_KEY_NONE;
  int step = 0;
  char name[64];
  for (int at = 0, frame = 0; step < (int)(sizeof steps / sizeof steps[0]); frame++) {
    if (steps[step].held != held) {
      if (held != UI_KEY_NONE) release_racer_key(held);
      held = steps[step].held;
      if (held != UI_KEY_NONE) hold_racer_key(held);
    }
    const int due = racer_steer_due(game);
    if (due) press(due < 0 ? UI_KEY_LEFT : UI_KEY_RIGHT, 1);
    snprintf(name, sizeof name, "racer-throttle-%03d", frame);
    capture_after(display, directory, name, frame ? RACER_CLIP_FRAME_MS : 0);
    at += frame ? RACER_CLIP_FRAME_MS : 0;
    if (at >= steps[step].until_ms) step++;
  }
  expect(game->lives == RACER_START_LIVES, "racer: the throttle clip has no crash");
  return failures ? 1 : 0;
}

static int capture_racer_mockup(lv_display_t *display, const char *directory) {
  open_racer_for_mockup(display);
  capture_racer_lands(display, directory);
  capture_racer_jumps(display, directory);
  measure_racer_stage(display, NULL, 6, RACER_FOREST, RACER_DUSK, "stage 6, Forest, dusk");
  measure_racer_stage(display, directory, 20, RACER_CITY, RACER_NIGHT,
    "stage 20, City, night, gap on screen");
  return 0;
}

static int capture_runner_mockup(lv_display_t *display, const char *directory) {
  open_runner_for_mockup(display);
  struct runner_game *game = (struct runner_game *)ui_games_runner();
  steer_runner_for(6000);
  const int differed = runner_frames_differ(display, 200);
  fprintf(stderr, "runner frames that differ from a full redraw: %d of 200\n", differed);
  report_play_cost(display);
  capture_mock_spring(display, directory, game);
  capture_mock_trail(display, directory, game);
  capture_mock_shield(display, directory, game);
  capture_mock_flag(display, directory, game);
  capture_mock_rope(display, directory, game);
  capture_mock_ledges(display, directory, game);
  capture_mock_lesson(display, directory, game);
  capture_mock_crash(display, directory, game);
  return differed != 0;
}

#define V3_CLIP_FRAME_MS 40
#define V3_PATH_FRAMES 6
#define V3_PATH_FIRST 740.0f
#define V3_PATH_STEP 100.0f
#define V3_BUSY_WAIT_MS 400

static int v3_has_rope_pad(const struct runner_game *game) {
  for (int i = 0; i < game->cue_count; i++) {
    if (game->cues[i].extra == RUNNER_AIR_CUE) return 1;
  }
  return 0;
}

static int v3_has_low_flyer(const struct runner_game *game) {
  return game->flyers[0].shown && game->flyers[0].kind == RUNNER_LOW_FLYER &&
    !game->hazard_count;
}

static int v3_has_high_flyer(const struct runner_game *game) {
  return game->flyers[0].shown && game->flyers[0].kind == RUNNER_HIGH_FLYER &&
    !game->hazard_count;
}

static int v3_has_up_portal(const struct runner_game *game) {
  return game->portal.shown && game->portal.exit > game->portal.entry && !game->hazard_count;
}

static int v3_has_down_portal(const struct runner_game *game) {
  return game->portal.shown && game->portal.exit < game->portal.entry;
}

static int v3_find_phrase(int (*has)(const struct runner_game *), int metres) {
  for (int i = 0; i < runner_phrase_count(); i++) {
    struct runner_game probe;
    runner_start_phrases(&probe, 3, metres, i, i);
    if (has(&probe)) return i;
  }
  fprintf(stderr, "Runner v3 mock-up: a phrase was not found\n");
  return 0;
}

static void v3_start(struct runner_game *game, int metres, int first, int second) {
  const int best = game->best_metres;
  runner_start_phrases(game, 5, metres, first, second);
  game->best_metres = best;
  game->metre_points = metres;
  game->score = metres;
  game->lives = RUNNER_START_LIVES;
  ui_games_runner_settle_score();
}

static int v3_steer_ms = -1;

static void v3_climb(const struct runner_game *game) {
  const int airborne = !game->grounded && game->coyote_ms == 0;
  if (runner_press_due(game)) {
    press(UI_KEY_OK, 1);
    return;
  }
  if (!runner_extra_due(game)) return;
  if (!airborne) {
    press(UI_KEY_OK, 1);
    return;
  }
  if (v3_steer_ms < 0) v3_steer_ms = 0;
  if ((v3_steer_ms += 20) < 100) return;
  v3_steer_ms = -1;
  press(UI_KEY_OK, 1);
}

static void v3_climb_until(int (*reached)(const struct runner_game *), int limit_ms) {
  const struct runner_game *game = ui_games_runner();
  for (int spent = 0; spent < limit_ms && !reached(game); spent += 20) {
    v3_climb(game);
    run_for(20);
  }
  if (!reached(game)) fprintf(stderr, "Runner v3 mock-up: a capture state was not reached\n");
}

static int v3_let_go(const struct runner_game *game) {
  return game->rope.spent && !game->rope.held && !game->grounded && game->carry > 0;
}

static int v3_air_jumped(const struct runner_game *game) {
  return game->air_jumped && game->carry > 0 && game->rise < 300;
}

static int v3_on_pad(const struct runner_game *game) {
  return game->grounded && game->height == RUNNER_LEDGE_HIGH;
}

static int v3_rising_to_deck(const struct runner_game *game) {
  return !game->grounded && game->height > RUNNER_LEDGE_HIGH + 60 && game->rise > 0;
}

static int v3_deck_bonus(const struct runner_game *game) {
  return game->last_bonus > 0;
}

static int v3_flyer_at(const struct runner_game *game, float ahead) {
  return game->flyers[0].shown &&
    game->flyers[0].x + RUNNER_FLYER_SIZE / 2 < RUNNER_X + RUNNER_SIZE / 2 + ahead;
}

static int v3_flyer_edge(const struct runner_game *game) {
  return v3_flyer_at(game, 700);
}

static int v3_flyer_over(const struct runner_game *game) {
  return v3_flyer_at(game, 10);
}

static int v3_bounced(const struct runner_game *game) {
  return game->flyers[0].shown == 0 && game->rise > 0;
}

static int v3_ring_close(const struct runner_game *game) {
  return game->portal.shown && game->portal.x < RUNNER_X + 330;
}

static int v3_passed(const struct runner_game *game) {
  return game->portal.used;
}

static int v3_ring_near_deck(const struct runner_game *game) {
  return game->portal.shown && game->height == RUNNER_DECK_HIGH && game->grounded &&
    game->portal.x < RUNNER_X + 420;
}

static int v3_landed_deck(const struct runner_game *game) {
  return game->grounded && game->height == RUNNER_DECK_HIGH;
}

static int v3_past_post(const struct runner_game *game) {
  return game->zone_post < RUNNER_X + 40;
}

static int v3_post_ahead(const struct runner_game *game) {
  return game->zone_post < RUNNER_X + 460;
}

static void v3_clip(lv_display_t *display, const char *directory, const char *name, int frames) {
  char frame_name[96];
  for (int i = 0; i < frames; i++) {
    snprintf(frame_name, sizeof frame_name, "%s-%03d", name, i);
    v3_climb(ui_games_runner());
    capture_after(display, directory, frame_name, V3_CLIP_FRAME_MS);
  }
}

static void v3_mock_rope_pad(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  const int pad = v3_find_phrase(v3_has_rope_pad, 2400);
  v3_start(game, 2400, pad, 0);
  v3_climb_until(v3_let_go, 8000);
  capture_after(display, directory, "runner-v3-a1-let-go", 40);
  v3_climb_until(v3_air_jumped, 2000);
  capture_after(display, directory, "runner-v3-a2-air-jump", 60);
  v3_climb_until(v3_on_pad, 2000);
  v3_climb_until(v3_rising_to_deck, 2000);
  capture_after(display, directory, "runner-v3-a3-to-deck", 0);
  v3_climb_until(v3_deck_bonus, 6000);
  capture_after(display, directory, "runner-v3-a4-bonus", 120);
}

static void v3_mock_flyers(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  const int low = v3_find_phrase(v3_has_low_flyer, 3000);
  const int high = v3_find_phrase(v3_has_high_flyer, 3000);
  v3_start(game, 3000, low, high);
  for (int i = 0; i < V3_PATH_FRAMES; i++) {
    const struct runner_game *view = game;
    const float ahead = V3_PATH_FIRST - V3_PATH_STEP * (float)i;
    while (view->flyers[0].shown && !v3_flyer_at(view, ahead)) run_for(10);
    char name[64];
    snprintf(name, sizeof name, "runner-v3-b1-path-%d", i + 1);
    capture_after(display, directory, name, 0);
  }
  v3_start(game, 3000, low, high);
  wait_for_runner(v3_flyer_edge, 3000);
  capture_after(display, directory, "runner-v3-b2-edge", 0);
  v3_start(game, 3000, high, low);
  wait_for_runner(v3_flyer_over, 3000);
  capture_after(display, directory, "runner-v3-b3-high", 0);
  v3_start(game, 3000, low, low);
  const float speed = runner_speed(game);
  while (game->flyers[0].x + RUNNER_FLYER_SIZE / 2 > RUNNER_X + RUNNER_SIZE / 2 + 0.64f * speed) {
    run_for(10);
  }
  press(UI_KEY_OK, 1);
  wait_for_runner(v3_bounced, 2000);
  capture_after(display, directory, "runner-v3-b4-bounce", 60);
  v3_start(game, 3000, low, high);
  v3_clip(display, directory, "runner-v3-clip-flyers", 100);
}

static void v3_mock_portals(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  const int up = v3_find_phrase(v3_has_up_portal, 3200);
  const int down = v3_find_phrase(v3_has_down_portal, 3200);
  v3_start(game, 3200, up, 0);
  wait_for_runner(v3_ring_close, 4000);
  capture_after(display, directory, "runner-v3-c1-up", 0);
  v3_climb_until(v3_passed, 3000);
  capture_after(display, directory, "runner-v3-c2-pass", 60);
  v3_start(game, 3200, down, 0);
  v3_climb_until(v3_landed_deck, 8000);
  wait_for_runner(v3_ring_near_deck, 6000);
  capture_after(display, directory, "runner-v3-c3-down", 0);
  static const uint32_t colours[] = {COLOUR_KEY_GREEN, 0x9d7bff, COLOUR_TEXT_1};
  static const char *const names[] = {"green", "violet", "white"};
  for (int i = 0; i < 3; i++) {
    v3_start(game, 3200, up, 0);
    ui_games_runner_portal_colour(colours[i]);
    wait_for_runner(v3_ring_close, 4000);
    char name[64];
    snprintf(name, sizeof name, "runner-v3-c4-%s", names[i]);
    capture_after(display, directory, name, 0);
  }
  ui_games_runner_portal_colour(0x9d7bff);
  v3_start(game, 3200, up, down);
  v3_clip(display, directory, "runner-v3-clip-portals", 110);
}

static void v3_mock_zones(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  stage_runner(game, 2960);
  game->zone = 2;
  game->course_zone = 3;
  game->course_theme = RUNNER_NO_THEME;
  game->zone_post = RUNNER_X + 900;
  ui_games_runner_settle_score();
  wait_for_runner(v3_post_ahead, 4000);
  capture_after(display, directory, "runner-v3-d1-post", 0);
  wait_for_runner(v3_past_post, 4000);
  capture_after(display, directory, "runner-v3-d2-pill", 100);
  game->course_theme = RUNNER_HIGH_ROAD;
  game->course_zone = 4;
  game->zone_post = RUNNER_X;
  capture_after(display, directory, "runner-v3-d3-high-road", 1200);
  game->course_theme = RUNNER_ISLANDS;
  game->course_zone = 5;
  game->zone_post = RUNNER_X;
  capture_after(display, directory, "runner-v3-d4-islands", 1200);
}

static void v3_header(struct runner_game *game, int score) {
  game->score = score;
  game->metre_points = score;
  game->chip_points = 0;
  game->lives = RUNNER_MOST_LIVES;
  game->shields = RUNNER_MOST_SHIELDS;
  game->zone = 6;
  ui_games_runner_settle_score();
}

static void v3_mock_header(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  static const int scores[] = {45210, 124320, 1670900};
  static const int digits[] = {5, 6, 7};
  for (int i = 0; i < 3; i++) {
    stage_runner(game, 5000);
    v3_header(game, scores[i]);
    char name[64];
    snprintf(name, sizeof name, "runner-v3-e-comma-%d", digits[i]);
    capture_after(display, directory, name, 20);
    int title_right = 0;
    int score_left = 0;
    ui_games_runner_header_room(&title_right, &score_left);
    fprintf(stderr, "runner header %d digits: title ends at %d px, Score: starts at %d px, "
      "gap %d px\n", digits[i], title_right, score_left, score_left - title_right);
  }
}

static int v3_card_shown(const struct runner_game *game) {
  return game->over;
}

static void v3_mock_card(lv_display_t *display, const char *directory,
  struct runner_game *game, const char *name, int best, int score) {
  ui_set_game_best("Runner zones", best);
  press(UI_KEY_OK, 1);
  run_for(300);
  stage_runner(game, 5460);
  game->score = score;
  game->metre_points = score;
  game->chips = 312;
  game->zone = 6;
  game->lives = 1;
  ui_games_runner_settle_score();
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 200.0f, RUNNER_CHIP, RUNNER_STACK, 2,
    0});
  wait_for_runner(v3_card_shown, 3000);
  capture_after(display, directory, name, 2200);
}

static void v3_mock_cards(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  game->lives = 1;
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 200.0f, RUNNER_CHIP, RUNNER_STACK, 2,
    0});
  wait_for_runner(v3_card_shown, 3000);
  run_for(2400);
  v3_mock_card(display, directory, game, "runner-v3-f1-plain", 124320, 98400);
  v3_mock_card(display, directory, game, "runner-v3-f2-new-best", 30000, 98400);
  v3_mock_card(display, directory, game, "runner-v3-f3-million", 1670900, 2045310);
  press(UI_KEY_OK, 1);
  run_for(300);
}

static void v3_mock_roll(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  stage_runner(game, 5000);
  v3_header(game, 9940);
  game->lives = RUNNER_START_LIVES;
  game->shields = 0;
  game->chip_points = 200;
  game->score += 200;
  for (int i = 0; i < 4; i++) {
    char name[64];
    snprintf(name, sizeof name, "runner-v3-g%d-roll", i + 1);
    capture_after(display, directory, name, i ? 60 : 40);
  }
  stage_runner(game, 5000);
  v3_header(game, 999880);
  game->chip_points = 300;
  game->score += 300;
  capture_after(display, directory, "runner-v3-g5-million", 200);
  stage_runner(game, 5000);
  v3_header(game, 9700);
  game->lives = RUNNER_START_LIVES;
  char frame_name[96];
  for (int i = 0; i < 75; i++) {
    if (i % 12 == 0) {
      game->chip_points += 250;
      game->score += 250;
    }
    if (i == 50) {
      game->chip_points += 990000 - game->score + 140;
      game->score = 990000 + 140;
      ui_games_runner_settle_score();
      game->chip_points += 10000;
      game->score += 10000;
    }
    snprintf(frame_name, sizeof frame_name, "runner-v3-clip-roll-%03d", i);
    capture_after(display, directory, frame_name, V3_CLIP_FRAME_MS);
  }
}

static void v3_mock_busy(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  stage_runner(game, 9010);
  game->zone = 9;
  game->course_zone = 10;
  game->course_theme = RUNNER_SWARM;
  game->zone_post = RUNNER_X;
  const float speed = runner_speed(game);
  const float shift = V3_BUSY_WAIT_MS / 1000.0f * speed;
  game->platforms[game->platform_count++] = (struct runner_platform){RUNNER_X + 380 + shift,
    1.3f * speed, RUNNER_DECK_HIGH};
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 260 + shift, RUNNER_CHIP,
    RUNNER_STACK, 1, 0});
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 560 + shift, RUNNER_CHIP,
    RUNNER_STACK, 2, 0});
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 820 + shift, 160, RUNNER_BAR, 0, 0});
  game->flyers[0] = (struct runner_flyer){RUNNER_X + 420 + shift, RUNNER_HIGH_FLYER, 1, 0};
  game->flyers[1] = (struct runner_flyer){RUNNER_X + 700 + shift, RUNNER_LOW_FLYER, 1, 0};
  game->portal = (struct runner_portal){RUNNER_X + 130 + shift, RUNNER_RING_LOW,
    RUNNER_RING_LOW + RUNNER_PORTAL_LIFT, 1, 0};
  const float meets = RUNNER_X + 300 + shift;
  game->rope = (struct runner_rope){meets + RUNNER_ROPE_LENGTH * sinf(RUNNER_ROPE_SWING),
    -RUNNER_ROPE_SWING, meets, 0, 1, 0, 0};
  for (int i = 0; i < 8; i++) {
    add_staged_chip(game, RUNNER_X + 460 + shift + 60.0f * (float)i, RUNNER_DECK_HIGH,
      RUNNER_YELLOW_CHIP);
  }
  ui_games_runner_settle_score();
  capture_after(display, directory, "runner-v3-h1-busy", V3_BUSY_WAIT_MS);
  fprintf(stderr, "runner board objects: %d\n", ui_games_board_objects());
}

static void v3_report_cost(lv_display_t *display, struct runner_game *game) {
  for (int zone = 8; zone <= 10; zone += 2) {
    runner_start(game, 17);
    game->running = 1;
    game->metres = (zone - 1) * 1000 + 10;
    game->zone = zone;
    game->course_zone = zone;
    game->lessons = -1;
    game->next_bonus = game->metres * 2;
    game->next_milestone = game->metres + RUNNER_MILESTONE_METRES;
    struct redraw_cost cost = {0, 0, 0};
    lv_display_add_event_cb(display, note_redraw, LV_EVENT_RENDER_START, &cost);
    for (int spent = 0; spent < 60000; spent += 20) {
      v3_climb(game);
      game->lives = RUNNER_START_LIVES;
      run_for(20);
    }
    lv_display_remove_event_cb_with_user_data(display, note_redraw, &cost);
    char name[64];
    snprintf(name, sizeof name, "over 60 s of climbing in zone %d", zone);
    print_redraw(name, cost);
  }
  fprintf(stderr, "runner board objects in play: %d\n", ui_games_board_objects());
}

static int flyer_case_kind(const struct runner_game *game, int kind, int over) {
  const struct runner_flyer *flyer = &game->flyers[0];
  return flyer->shown && flyer->kind == kind && runner_flyer_passes_over(flyer) == over &&
    !game->hazard_count;
}

static int has_swooper(const struct runner_game *game) {
  return flyer_case_kind(game, RUNNER_SWOOPER, 0);
}

static int has_low_arc(const struct runner_game *game) {
  return flyer_case_kind(game, RUNNER_ARC_FLYER, 0);
}

static int has_high_arc(const struct runner_game *game) {
  return flyer_case_kind(game, RUNNER_ARC_FLYER, 1);
}

static void jump_when_due_until_flyer_at(float ahead) {
  const struct runner_game *game = ui_games_runner();
  for (int spent = 0; spent < 3000 && !v3_flyer_at(game, ahead); spent += 10) {
    if (runner_press_due(game)) press(UI_KEY_OK, 1);
    run_for(10);
  }
}

static void capture_flyer_kind(lv_display_t *display, const char *directory,
  struct runner_game *game, const char *name, int (*has)(const struct runner_game *)) {
  const int metres = 5000;
  const int phrase = v3_find_phrase(has, metres);
  v3_start(game, metres, phrase, phrase);
  char frame_name[96];
  for (int i = 0; i < V3_PATH_FRAMES; i++) {
    const float ahead = V3_PATH_FIRST - V3_PATH_STEP * (float)i;
    jump_when_due_until_flyer_at(ahead);
    snprintf(frame_name, sizeof frame_name, "runner-flyer-%s-%d", name, i + 1);
    capture_after(display, directory, frame_name, 0);
  }
  jump_when_due_until_flyer_at(10);
  snprintf(frame_name, sizeof frame_name, "runner-flyer-%s-over", name);
  capture_after(display, directory, frame_name, 0);
  v3_start(game, metres, phrase, phrase);
  for (int i = 0; i < 70; i++) {
    if (runner_press_due(game)) press(UI_KEY_OK, 1);
    snprintf(frame_name, sizeof frame_name, "runner-flyer-clip-%s-%03d", name, i);
    capture_after(display, directory, frame_name, V3_CLIP_FRAME_MS);
  }
}

static int capture_runner_flyers_mockup(lv_display_t *display, const char *directory) {
  open_runner_for_mockup(display);
  struct runner_game *game = (struct runner_game *)ui_games_runner();
  game->best_metres = 0;
  capture_flyer_kind(display, directory, game, "swooper", has_swooper);
  capture_flyer_kind(display, directory, game, "low-arc", has_low_arc);
  capture_flyer_kind(display, directory, game, "high-arc", has_high_arc);
  return 0;
}

static int capture_runner_v3_mockup(lv_display_t *display, const char *directory) {
  open_runner_for_mockup(display);
  struct runner_game *game = (struct runner_game *)ui_games_runner();
  game->best_metres = 0;
  v3_mock_rope_pad(display, directory, game);
  v3_mock_flyers(display, directory, game);
  v3_mock_portals(display, directory, game);
  v3_mock_zones(display, directory, game);
  v3_mock_header(display, directory, game);
  v3_mock_roll(display, directory, game);
  v3_mock_busy(display, directory, game);
  v3_report_cost(display, game);
  v3_mock_cards(display, directory, game);
  return 0;
}

#define PARALLAX_CLIP_FRAMES 50
#define PARALLAX_CLIP_MS 40
#define PARALLAX_THEME_METRES 6010

static const char *const parallax_theme_names[RUNNER_THEMES] = {
  [RUNNER_NO_THEME] = "plain", [RUNNER_HIGH_ROAD] = "high-road", [RUNNER_SWARM] = "swarm",
  [RUNNER_ISLANDS] = "islands", [RUNNER_DOORS] = "doors", [RUNNER_CLASSIC] = "classic",
};

static void parallax_start(struct runner_game *game, uint32_t seed, int metres) {
  runner_start(game, seed);
  game->running = 1;
  if (!metres) return;
  game->metres = metres;
  game->zone = runner_zone_at(metres);
  game->course_zone = game->zone;
  game->lessons = -1;
  game->next_bonus = metres * 2;
  game->next_milestone = metres + RUNNER_MILESTONE_METRES;
}

static int parallax_held_shields;

static void parallax_steer_for(struct runner_game *game, int duration_ms) {
  for (int spent = 0; spent < duration_ms; spent += 20) {
    if (runner_press_due(game)) press(UI_KEY_OK, 1);
    game->lives = RUNNER_START_LIVES;
    if (parallax_held_shields) game->shields = parallax_held_shields;
    run_for(20);
  }
}

static void parallax_themes(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  for (int theme = 0; theme < RUNNER_THEMES; theme++) {
    parallax_start(game, 11, PARALLAX_THEME_METRES);
    game->zone = runner_zone_at(PARALLAX_THEME_METRES) - 1;
    game->course_theme = theme;
    game->zone_post = RUNNER_X + 60.0f;
    parallax_steer_for(game, 5000);
    char name[64];
    snprintf(name, sizeof name, "runner-px-theme-%s", parallax_theme_names[theme]);
    capture_after(display, directory, name, 10);
  }
}

static void parallax_clip(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  parallax_start(game, 5, 0);
  parallax_steer_for(game, 3000);
  for (int i = 0; i < PARALLAX_CLIP_FRAMES; i++) {
    if (runner_press_due(game)) press(UI_KEY_OK, 1);
    game->lives = RUNNER_START_LIVES;
    char frame[128];
    snprintf(frame, sizeof frame, "runner-px-clip-%03d", i);
    capture_after(display, directory, frame, PARALLAX_CLIP_MS);
  }
}

static void note_areas(lv_event_t *event) {
  uint32_t *most = lv_event_get_user_data(event);
  const lv_display_t *display = lv_event_get_target(event);
  if (display->inv_p > *most) *most = display->inv_p;
}

static int parallax_cost(lv_display_t *display, struct runner_game *game, int metres) {
  parallax_start(game, 17, metres);
  run_for(200);
  struct redraw_cost cost = {0, 0, 0};
  int full = 0;
  uint32_t areas = 0;
  lv_display_add_event_cb(display, note_redraw, LV_EVENT_RENDER_START, &cost);
  lv_display_add_event_cb(display, note_full_frame, LV_EVENT_RENDER_START, &full);
  lv_display_add_event_cb(display, note_areas, LV_EVENT_RENDER_START, &areas);
  parallax_steer_for(game, 60000);
  lv_display_remove_event_cb_with_user_data(display, note_redraw, &cost);
  lv_display_remove_event_cb_with_user_data(display, note_full_frame, &full);
  lv_display_remove_event_cb_with_user_data(display, note_areas, &areas);
  char name[128];
  snprintf(name, sizeof name, "over 60 s from %d m, %d full frames, most areas %u", metres,
    full, areas);
  print_redraw(name, cost);
  return full > 0;
}

static int capture_runner_parallax(lv_display_t *display, const char *directory) {
  open_runner_for_mockup(display);
  struct runner_game *game = (struct runner_game *)ui_games_runner();
  game->best_metres = 0;
  int differed = 0;
  if (!getenv("FREETVBOX_RUNNER_PARALLAX_COST_ONLY")) {
    parallax_themes(display, directory, game);
    parallax_clip(display, directory, game);
    parallax_start(game, 9, 0);
    run_for(3000);
    differed = runner_frames_differ(display, 200);
    fprintf(stderr, "runner parallax: frames that differ from a full redraw: %d of 200\n",
      differed);
  }
  const int full = parallax_cost(display, game, 0) + parallax_cost(display, game,
    PARALLAX_THEME_METRES);
  fprintf(stderr, "runner board objects: %d\n", ui_games_board_objects());
  return differed != 0 || full != 0;
}

static int capture_game_motion(lv_display_t *display, const char *directory) {
  char path[512];
  snprintf(path, sizeof path, "%s/game-motion.txt", directory);
  FILE *log = fopen(path, "w");
  if (!log) return 1;
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  ui_set_games_menu(1);
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  settle(display);
  struct game_motion games[] = {
    {.name = "Snake", .row = 0, .mover_colour = SNAKE_HEAD_COLOUR, .log = log},
    {.name = "Tennis", .row = 1, .ball_colour = COLOUR_BRAND_YELLOW, .mover_colour = COLOUR_PRIMARY,
      .move_key = UI_KEY_UP, .log = log},
    {.name = "Bricks", .row = 2, .ball_colour = COLOUR_PRIMARY, .mover_colour = COLOUR_TEXT_1,
      .move_key = UI_KEY_RIGHT, .log = log},
  };
  int failed = 0;
  for (size_t i = 0; i < sizeof games / sizeof games[0]; i++) {
    failed += measure_game_motion(display, &games[i]);
  }
  fclose(log);
  return failed;
}

#define GOLF_MOCK_SETTLE_MS 600
#define GOLF_TEE_AND_CUP_OBJECTS 4
#define GOLF_SPIRAL_HOLE 12
#define GOLF_SPIRAL_RIDE ((struct golf_shot){270, 40})
#define GOLF_FINALE_HOLE 17
#define MOCK_STRIP(ax, ay, bx, by, width) \
  {GOLF_STRIP, ax, ay, bx, by, 0, 0, 0, (width) / 2.0f, 28.0f}
#define MOCK_DISC(x, y, radius) {GOLF_STRIP, x, y, x, y, 0, 0, 0, radius, radius}

static const struct golf_hole golf_element_hole = {
  .par = 3, .tee = {130, 100}, .cup = {260, 100},
  .pieces = {MOCK_STRIP(80, 100, 920, 100, 140), MOCK_STRIP(80, 300, 920, 300, 140),
    MOCK_STRIP(80, 500, 360, 500, 140), MOCK_DISC(400, 300, 110), MOCK_DISC(540, 500, 70),
    MOCK_DISC(810, 500, 70)},
  .walls = {{380, 50, 380, 150, 8, GOLF_BLOCK}, {470, 150, 530, 50, 5, GOLF_RAIL}},
  .bumpers = {{760, 100}},
  .posts = {{630, 100}},
  .blockers = {{{170, 240, 170, 300, 6, GOLF_GATE}, 0, 50, 2400}},
  .windmill = {{400, 300}, 75, 2400},
  .sand = {{830, 60, 80, 80}},
  .water = {{560, 255, 130, 90}},
  .slopes = {{GOLF_RAMP, {735, 250, 170, 100}, {0, 0}, 0, 0.15f, 0},
    {GOLF_MOUND, {0, 0, 0, 0}, {540, 500}, 70, 0.15f, 0}},
  .tunnels = {{{340, 500}, {780, 500}, 0, 6, 600}},
};

static const struct golf_hole golf_empty_hole = {.par = 3, .tee = {500, 300}, .cup = {600, 300}};

static struct golf_game *open_golf_for_mockup(lv_display_t *display) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  ui_set_games_menu(1);
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  settle(display);
  games_to_first_row();
  press(UI_KEY_DOWN, 4);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  run_for(GOLF_MOCK_SETTLE_MS);
  return (struct golf_game *)ui_games_golf();
}

static void show_golf_mock_hole(struct golf_game *game, int hole, const struct golf_hole *course) {
  game->hole = hole;
  ui_games_golf_show(course);
  run_for(GOLF_MOCK_SETTLE_MS);
}

static void put_golf_ball_in_tube(struct golf_game *game, int tunnel) {
  const struct golf_tunnel *tube = &game->course->tunnels[tunnel];
  game->phase = GOLF_ROLLING;
  game->tunnel = tunnel;
  game->tunnel_ms = tube->travel_ms / 2;
  game->ball_x = tube->mouth.x;
  game->ball_y = tube->mouth.y;
  game->speed_x = 0;
  game->speed_y = 0;
  run_for(20);
}

static void restyle_golf_without_panel(lv_obj_t *object) {
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) restyle_golf_without_panel(lv_obj_get_child(object, i));
  const lv_color_t surface_2 = lv_color_hex(COLOUR_SURFACE_2);
  const lv_color_t surface_1 = lv_color_hex(COLOUR_SURFACE_1);
  if (lv_color_eq(lv_obj_get_style_bg_color(object, 0), surface_2)) {
    lv_obj_set_style_bg_color(object, surface_1, 0);
    lv_obj_t *board = lv_obj_get_parent(lv_obj_get_parent(object));
    lv_obj_set_style_bg_opa(board, LV_OPA_TRANSP, 0);
  }
  if (lv_obj_check_type(object, &lv_line_class) &&
    lv_color_eq(lv_obj_get_style_line_color(object, 0), surface_2)) {
    lv_obj_set_style_line_color(object, surface_1, 0);
  }
  if (lv_obj_check_type(object, &lv_arc_class) &&
    lv_color_eq(lv_obj_get_style_arc_color(object, 0), surface_2)) {
    lv_obj_set_style_arc_color(object, surface_1, 0);
  }
}

static void capture_golf_mock_holes(lv_display_t *display, const char *directory,
  struct golf_game *game) {
  char name[64];
  for (int hole = 0; hole < GOLF_HOLES; hole++) {
    show_golf_mock_hole(game, hole, golf_hole_at(hole));
    snprintf(name, sizeof name, "golf-mock-hole-%02d", hole + 1);
    capture_after(display, directory, name, 0);
    if (golf_tunnel_count(game->course)) {
      put_golf_ball_in_tube(game, golf_tunnel_count(game->course) - 1);
      snprintf(name, sizeof name, "golf-mock-hole-%02d-tube", hole + 1);
      capture_after(display, directory, name, 0);
    }
    if (golf_has_windmill(game->course)) {
      game->clock_ms = game->course->windmill.period_ms / 8;
      run_for(20);
      snprintf(name, sizeof name, "golf-mock-hole-%02d-turned", hole + 1);
      capture_after(display, directory, name, 0);
    }
  }
}

static double golf_step_ms(void) {
  struct timespec start;
  struct timespec end;
  clock_gettime(CLOCK_MONOTONIC, &start);
  run_for(GOLF_FRAME_MS);
  clock_gettime(CLOCK_MONOTONIC, &end);
  return (double)(end.tv_sec - start.tv_sec) * 1000.0 + (double)(end.tv_nsec - start.tv_nsec) / 1e6;
}

static void report_golf_hole_cost(lv_display_t *display, struct golf_game *game, int hole,
  struct golf_shot shot) {
  show_golf_mock_hole(game, hole, golf_hole_at(hole));
  struct redraw_cost cost = {0, 0, 0};
  double total_ms = 0;
  double most_ms = 0;
  int steps = 0;
  lv_display_add_event_cb(display, note_redraw, LV_EVENT_RENDER_START, &cost);
  while (golf_power_notch(game) != shot.notch) run_for(GOLF_FRAME_MS);
  game->aim_degrees = shot.aim;
  press(UI_KEY_OK, 1);
  for (int frames = 0; game->phase == GOLF_ROLLING && frames < 1000; frames++) {
    const double spent = golf_step_ms();
    total_ms += spent;
    most_ms = spent > most_ms ? spent : most_ms;
    steps++;
  }
  lv_display_remove_event_cb_with_user_data(display, note_redraw, &cost);
  const uint64_t mean = cost.frames ? cost.total / (uint64_t)cost.frames : 0;
  fprintf(stderr, "golf hole %d redraw while rolling: FRAMES=%d DIRTY_PX_MEAN=%llu "
    "DIRTY_PX_MOST=%llu SCREEN_PERCENT_MEAN=%.2f HOST_FRAME_MS_MEAN=%.3f HOST_FRAME_MS_MOST=%.3f\n",
    hole + 1, cost.frames, (unsigned long long)mean, (unsigned long long)cost.most,
    100.0 * (double)mean / (double)(WIDTH * HEIGHT), steps ? total_ms / steps : 0.0, most_ms);
}

static void report_golf_objects(lv_display_t *display, struct golf_game *game) {
  show_golf_mock_hole(game, 0, &golf_empty_hole);
  const uint32_t empty = count_display_objects(display);
  for (int hole = 0; hole < GOLF_HOLES; hole++) {
    show_golf_mock_hole(game, hole, golf_hole_at(hole));
    const uint32_t objects = count_display_objects(display) - empty + GOLF_TEE_AND_CUP_OBJECTS;
    fprintf(stderr, "golf hole %d course objects: %u\n", hole + 1, objects);
  }
}

static void capture_golf_mock_scorecard(lv_display_t *display, const char *directory,
  struct golf_game *game) {
  static const int strokes[GOLF_HOLES] = {1, 2, 1, 2, 3, 1, 3, 2, 4, 3, 4, 2, 5, 3, 4, 3, 4, 3};
  show_golf_mock_hole(game, GOLF_HOLES - 1, golf_hole_at(GOLF_HOLES - 1));
  for (int hole = 0; hole < GOLF_HOLES; hole++) {
    game->strokes[hole] = strokes[hole];
    game->holed[hole] = 1;
  }
  game->dropped = 1;
  game->done_ms = GOLF_FRAME_MS;
  game->phase = GOLF_HOLE_DONE;
  capture_after(display, directory, "golf-mock-scorecard", 1000);
}

static int capture_golf_mockup(lv_display_t *display, const char *directory) {
  struct golf_game *game = open_golf_for_mockup(display);
  show_golf_mock_hole(game, 0, &golf_element_hole);
  put_golf_ball_in_tube(game, 0);
  capture_after(display, directory, "golf-mock-elements", 0);
  capture_golf_mock_holes(display, directory, game);
  show_golf_mock_hole(game, 1, golf_hole_at(1));
  restyle_golf_without_panel(lv_screen_active());
  capture_after(display, directory, "golf-mock-hole-02-no-panel", 0);
  show_golf_mock_hole(game, 1, golf_hole_at(1));
  game->ball_x = 640;
  game->ball_y = 160;
  game->aim_degrees = 0;
  run_for(GOLF_FRAME_MS);
  capture_after(display, directory, "golf-mock-hole-02-preview", 0);
  report_golf_objects(display, game);
  report_golf_hole_cost(display, game, GOLF_SPIRAL_HOLE, GOLF_SPIRAL_RIDE);
  report_golf_hole_cost(display, game, GOLF_FINALE_HOLE, golf_course_shots[GOLF_FINALE_HOLE][0]);
  capture_golf_mock_scorecard(display, directory, game);
  if (ui_games_golf_line_overflow()) fprintf(stderr, "golf: the line points ran out\n");
  return ui_games_golf_line_overflow();
}

#define GOLF_SURROUND_OBJECTS 1024

struct golf_surround_object {
  lv_obj_t *object;
  lv_color_t colour;
};

static struct golf_surround_object golf_surround[GOLF_SURROUND_OBJECTS];
static int golf_surround_count;

static void find_golf_surround(lv_obj_t *object) {
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) find_golf_surround(lv_obj_get_child(object, i));
  const lv_color_t shown = lv_obj_get_style_bg_color(object, 0);
  const int backdrop = lv_color_eq(shown, lv_color_hex(COLOUR_SURFACE_1)) ||
    lv_color_eq(shown, lv_color_hex(COLOUR_BG));
  const int wide = lv_obj_get_width(object) > SCREEN_WIDTH / 3;
  if (!backdrop || !wide || !lv_obj_get_style_bg_opa(object, 0)) return;
  if (golf_surround_count == GOLF_SURROUND_OBJECTS) return;
  golf_surround[golf_surround_count++] = (struct golf_surround_object){object, shown};
}

static void paint_golf_surround(const lv_color_t *colour) {
  for (int i = 0; i < golf_surround_count; i++) {
    lv_obj_set_style_bg_color(golf_surround[i].object,
      colour ? *colour : golf_surround[i].colour, 0);
  }
}

static void label_golf_hole(lv_obj_t *object, int hole) {
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) label_golf_hole(lv_obj_get_child(object, i), hole);
  if (!lv_obj_check_type(object, &lv_label_class)) return;
  const char *text = lv_label_get_text(object);
  if (!strncmp(text, "Hole ", 5)) lv_label_set_text_fmt(object, "Hole %d", hole + 1);
  if (!strncmp(text, "Par ", 4)) {
    lv_label_set_text_fmt(object, "Par %d · Strokes 0", golf_hole_at(hole)->par);
  }
}

static void capture_golf_surround_pair(lv_display_t *display, const char *directory, int hole) {
  static const uint32_t keys[] = {0x000000, 0xffffff};
  static const char *const key_names[] = {"black", "white"};
  char name[64];
  show_golf_mock_hole((struct golf_game *)ui_games_golf(), hole, golf_hole_at(hole));
  label_golf_hole(lv_screen_active(), hole);
  golf_surround_count = 0;
  lv_obj_set_style_bg_opa(lv_screen_active(), LV_OPA_COVER, 0);
  find_golf_surround(lv_screen_active());
  for (int k = 0; k < 2; k++) {
    const lv_color_t key = lv_color_hex(keys[k]);
    paint_golf_surround(&key);
    snprintf(name, sizeof name, "golf-surround-%02d-%s", hole + 1, key_names[k]);
    capture_after(display, directory, name, 0);
  }
  paint_golf_surround(NULL);
  snprintf(name, sizeof name, "golf-surround-%02d-plain", hole + 1);
  capture_after(display, directory, name, 0);
}

static int capture_golf_surround(lv_display_t *display, const char *directory) {
  open_golf_for_mockup(display);
  const char *holes = getenv("FREETVBOX_GOLF_SURROUND");
  for (const char *at = holes; *at; at++) {
    const int hole = atoi(at) - 1;
    if (hole >= 0 && hole < GOLF_HOLES) capture_golf_surround_pair(display, directory, hole);
    while (*at && *at != ',') at++;
    if (!*at) break;
  }
  return 0;
}

#define GAME_CLIP_FRAME_MS 40
#define GAME_CLIP_MENU_STEP_MS 240
#define GAME_CLIP_LEAD_MS 800
#define GAME_CLIP_TAIL_MS 3200
#define GAME_CLIP_LIMIT_MS 30000
#define GAME_CLIP_LONG_LIMIT_MS 3000000
#define SNAKE_CLIP_LAST_COLUMN 23
#define SNAKE_CLIP_LAST_ROW 12
#define SNAKE_CLIP_MEALS 4
#define SNAKE_CLIP_STEERED_MEALS 8

struct game_clip {
  FILE *sounds;
  uint32_t start_ms;
  uint32_t ended_ms;
  int meals;
  int meals_wanted;
  int meals_before_frames;
  int to_end;
  int end_frames;
};

static struct game_clip game_clip;

static int clip_ending_event(const char *event) {
  static const char *const endings[] = {"lose", "point", "lose_ball", "game_over", "snake-die",
    "zap", "burn", "crunch"};
  for (size_t i = 0; i < sizeof endings / sizeof endings[0]; i++) {
    if (!strcmp(event, endings[i])) return 1;
  }
  return 0;
}

static void log_clip_sound(const char *event) {
  fprintf(game_clip.sounds, "%u %s\n", fake_ms - game_clip.start_ms, event);
  if (!strcmp(event, "eat")) game_clip.meals++;
  if (!game_clip.ended_ms && clip_ending_event(event)) game_clip.ended_ms = fake_ms;
}

static void log_clip_music(const char *song) {
  fprintf(game_clip.sounds, "%u music %s\n", fake_ms - game_clip.start_ms, song ? song : "off");
}

static void log_clip_music_pause(int paused) {
  fprintf(game_clip.sounds, "%u music %s\n", fake_ms - game_clip.start_ms,
    paused ? "paused" : "resumed");
}

static lv_point_t game_object_centre(uint32_t colour) {
  lv_obj_t *object = find_game_object(lv_screen_active(), colour);
  if (!object) return (lv_point_t){-1, -1};
  return (lv_point_t){lv_obj_get_x(object) + lv_obj_get_width(object) / 2,
    lv_obj_get_y(object) + lv_obj_get_height(object) / 2};
}

static void steer_snake_to_food(void) {
  if (game_clip.meals >= game_clip.meals_wanted) return;
  const lv_point_t head = game_object_centre(SNAKE_HEAD_COLOUR);
  lv_point_t food = game_object_centre(COLOUR_BRAND_YELLOW);
  if (food.x < 0) food = game_object_centre(COLOUR_BRAND_ORANGE);
  if (head.x < 0 || food.x < 0) return;
  if (abs(head.y - food.y) > ui_px(20)) ui_handle_key(head.y < food.y ? UI_KEY_DOWN : UI_KEY_UP);
  else ui_handle_key(head.x < food.x ? UI_KEY_RIGHT : UI_KEY_LEFT);
}

static enum ui_key snake_cycle_key(lv_point_t cell) {
  if (cell.y == 0) return cell.x > 0 ? UI_KEY_LEFT : UI_KEY_DOWN;
  if (cell.x % 2 == 0) return cell.y < SNAKE_CLIP_LAST_ROW ? UI_KEY_DOWN : UI_KEY_RIGHT;
  if (cell.y > 1) return UI_KEY_UP;
  return cell.x < SNAKE_CLIP_LAST_COLUMN ? UI_KEY_RIGHT : UI_KEY_UP;
}

static void steer_snake_round_board(void) {
  if (game_clip.meals >= game_clip.meals_wanted) return;
  const lv_point_t head = game_object_centre(SNAKE_HEAD_COLOUR);
  if (head.x < 0) return;
  ui_handle_key(snake_cycle_key((lv_point_t){head.x / ui_px(40), head.y / ui_px(40)}));
}

static void follow_ball_with_paddle(void) {
  const lv_point_t ball = game_object_centre(COLOUR_BRAND_YELLOW);
  const lv_point_t paddle = game_object_centre(COLOUR_PRIMARY);
  const char *aim_text = getenv("FREETVBOX_GAME_CLIP_AIM");
  const int aim = paddle.y + ui_px(aim_text ? atoi(aim_text) : 30);
  if (ball.x < 0 || paddle.x < 0 || abs(ball.y - aim) < ui_px(42)) return;
  ui_handle_key(ball.y < aim ? UI_KEY_UP : UI_KEY_DOWN);
}

static void park_paddle(int row) {
  if (game_clip.to_end && row == 1) return;
  if (row == 1) press(UI_KEY_UP, 3);
  if (row == 2) press(UI_KEY_LEFT, 5);
}

static void drive_game_clip(int row, uint32_t elapsed) {
  const int menu_press = elapsed && elapsed % GAME_CLIP_MENU_STEP_MS == 0 &&
    elapsed / GAME_CLIP_MENU_STEP_MS <= (uint32_t)row;
  if (menu_press) press(UI_KEY_DOWN, 1);
  if (elapsed == GAME_CLIP_LEAD_MS) {
    press(UI_KEY_OK, 1);
    pass_game_intro();
    park_paddle(row);
  }
  if (elapsed <= GAME_CLIP_LEAD_MS) return;
  if (game_clip.to_end && row == 1) follow_ball_with_paddle();
  if (row != 0) return;
  if (game_clip.meals_before_frames) steer_snake_round_board();
  else steer_snake_to_food();
}

static int capture_game_clip(lv_display_t *display, const char *directory, const char *game) {
  static const char *const games[] = {"snake", "tennis", "bricks"};
  int row = -1;
  for (int i = 0; i < 3; i++) {
    if (!strcmp(game, games[i])) row = i;
  }
  char path[512];
  snprintf(path, sizeof path, "%s/sounds.txt", directory);
  game_clip.sounds = fopen(path, "w");
  snprintf(path, sizeof path, "%s/frames.raw", directory);
  FILE *frames = fopen(path, "wb");
  if (row < 0 || !game_clip.sounds || !frames) return 1;
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, log_clip_sound,
    note_deleted_game, note_cleared_game, log_clip_music, log_clip_music_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  ui_set_games_menu(1);
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  games_to_first_row();
  settle(display);
  const char *meals = getenv("FREETVBOX_GAME_CLIP_MEALS");
  game_clip.meals_wanted = meals ? atoi(meals) : SNAKE_CLIP_MEALS;
  game_clip.meals_before_frames = game_clip.meals_wanted > SNAKE_CLIP_STEERED_MEALS
    ? game_clip.meals_wanted - 1 : 0;
  game_clip.to_end = getenv("FREETVBOX_GAME_CLIP_TO_END") != NULL;
  const uint32_t limit = game_clip.meals_before_frames || game_clip.to_end
    ? GAME_CLIP_LONG_LIMIT_MS : GAME_CLIP_LIMIT_MS;
  game_clip.start_ms = fake_ms;
  for (uint32_t elapsed = 0; elapsed < limit; elapsed += GAME_CLIP_FRAME_MS) {
    drive_game_clip(row, elapsed);
    run_for(GAME_CLIP_FRAME_MS);
    if (game_clip.to_end) {
      if (elapsed <= 2 * GAME_CLIP_LEAD_MS || ui_game_scene()) continue;
      lv_refr_now(display);
      fwrite(composed_frame(), 4, (size_t)(WIDTH * HEIGHT), frames);
      if (++game_clip.end_frames >= 3) break;
      continue;
    }
    if (game_clip.meals < game_clip.meals_before_frames) continue;
    lv_refr_now(display);
    fwrite(composed_frame(), 4, (size_t)(WIDTH * HEIGHT), frames);
    if (game_clip.ended_ms && fake_ms - game_clip.ended_ms >= GAME_CLIP_TAIL_MS) break;
  }
  fclose(frames);
  fclose(game_clip.sounds);
  return 0;
}

#define PRIORITY_SERIES 14
#define CLASH_START (SAMPLE_NOW + 4 * DAY - 2 * 60)

static const char *const priority_series[PRIORITY_SERIES][2] = {
  {"Australian Survivor", "10"}, {"Married at First Sight", "9HD"}, {"The Block", "9HD"},
  {"MasterChef Australia", "10"}, {"My Kitchen Rules", "7"}, {"The Voice", "7"},
  {"Australian Idol", "7"}, {"I'm a Celebrity... Get Me Out of Here!", "10"},
  {"Gogglebox Australia", "10"}, {"Farmer Wants a Wife", "7"},
  {"Have You Been Paying Attention?", "10"}, {"Dessert Masters", "10"},
  {"State of Origin", "9HD"}, {"The Traitors", "10"},
};

static int priority_saves;

static void note_priority(const char (*order)[UI_TEXT], int count) {
  priority_saves++;
  fprintf(stderr, "priority saved %d items, first %s\n", count, count ? order[0] : "");
}

static struct ui_clash sample_clash(void) {
  struct ui_clash clash = {.start = CLASH_START, .stop = CLASH_START + HOUR, .tuners = 4};
  static const char *const networks[][3] = {
    {"ABC", "Vera", "5c4ed002"}, {"SBS", "Grand Designs", "5c4ed003"},
    {"Ten", "Australian Survivor", "5c4ed004"}, {"Nine", "The Block", "5c4ed005"},
    {"Seven", "My Kitchen Rules, Farmer Wants a Wife", "5c4ed006"},
  };
  for (int i = 0; i < 5; i++) {
    struct ui_clash_network *network = &clash.networks[clash.network_count++];
    snprintf(network->name, sizeof network->name, "%s", networks[i][0]);
    snprintf(network->shows, sizeof network->shows, "%s", networks[i][1]);
    snprintf(network->uuid, sizeof network->uuid, "%s", networks[i][2]);
    network->skipped = i == 4;
  }
  return clash;
}

static void load_priority_schedule(void) {
  char order[PRIORITY_SERIES + 1][UI_TEXT];
  sample_scheduled_count = 0;
  sample_series_count = 0;
  snprintf(order[0], sizeof order[0], "%s", UI_PRIORITY_ONE_OFFS);
  for (int i = 0; i < PRIORITY_SERIES; i++) {
    snprintf(order[i + 1], sizeof order[0], "%02d", i);
    add_series(order[i + 1], priority_series[i][0], priority_series[i][1]);
  }
  add_scheduled("", "ABC News", "", "ABC TV", -20 * 60, 30 * 60);
  add_scheduled("08", "Gogglebox Australia", "Episode 9 of Season 23", "10", DAY - 2 * 60, 4500);
  add_scheduled("", "Vera", "", "ABC TV", 4 * DAY - 2 * 60, HOUR);
  add_scheduled("", "Grand Designs", "", "SBS", 4 * DAY - 2 * 60, HOUR);
  add_scheduled("00", "Australian Survivor", "", "10", 4 * DAY - 2 * 60, HOUR);
  add_scheduled("02", "The Block", "", "9HD", 4 * DAY - 2 * 60, HOUR);
  add_scheduled("04", "My Kitchen Rules", "Episode 31", "7", 4 * DAY - 2 * 60, HOUR);
  add_scheduled("09", "Farmer Wants a Wife", "", "7two", 4 * DAY - 2 * 60, HOUR);
  for (int i = 2; i < sample_scheduled_count; i++) {
    sample_scheduled[i].clash = 1;
    sample_scheduled[i].clash_skipped = i >= 6;
  }
  const struct ui_clash clash = sample_clash();
  ui_set_clashes(&clash, 1);
  ui_set_recording_priority((const char (*)[UI_TEXT])order, PRIORITY_SERIES + 1);
  publish_schedule();
}

static struct ui_clash_prompt sample_clash_prompt(void) {
  struct ui_clash_prompt prompt = {.clash = sample_clash()};
  snprintf(prompt.title, sizeof prompt.title, "Grand Designs");
  snprintf(prompt.channel, sizeof prompt.channel, "SBS");
  snprintf(prompt.uuid, sizeof prompt.uuid, "5c4ed003");
  snprintf(prompt.skip_name, sizeof prompt.skip_name, "Seven");
  snprintf(prompt.skip_uuid, sizeof prompt.skip_uuid, "5c4ed006");
  return prompt;
}

static void capture_live_clash_notice(lv_display_t *display, const char *directory) {
  struct schedule_live_clash clash = {.uuid_count = 1, .start = SAMPLE_NOW + 28 * 60};
  snprintf(clash.uuids[0], sizeof clash.uuids[0], "5c4ed006");
  snprintf(clash.title, sizeof clash.title, "My Kitchen Rules");
  snprintf(clash.channel, sizeof clash.channel, "7");
  struct ui_notice notice;
  live_clash_notice_describe(&clash, 0, &notice);
  ui_show_notice(&notice);
  pass_key_guard();
  capture(display, directory, "07zj-live-tv-clash-notice");
  press(UI_KEY_OK, 1);
  expect(answered_notice == UI_NOTICE_RECORDING && notice_answer == UI_NOTICE_ACCEPT,
    "OK on the live TV clash notice changes channel");
}

static struct ui_recording_rules recorded_padding;
static enum ui_guide_action recorded_action = UI_GUIDE_CANCEL;
static struct ui_recording_rules saved_series_rules;
static char saved_series_uuid[UI_TEXT];
static char watched_title[UI_TEXT];
static int saved_start_early = -1;
static int saved_keep = -2;

static void note_record(enum ui_guide_action action, uint32_t event_id,
  const struct ui_recording_rules *padding) {
  fprintf(stderr, "record action %d event %u before %d after %d\n", (int)action, event_id,
    padding->start_early, padding->finish_late);
  recorded_action = action;
  recorded_padding = *padding;
}

static void note_series_rules(const char *uuid, const struct ui_recording_rules *rules) {
  snprintf(saved_series_uuid, sizeof saved_series_uuid, "%s", uuid);
  saved_series_rules = *rules;
}

static char padded_uuid[UI_TEXT];
static struct ui_recording_rules saved_entry_padding;

static void note_entry_padding(const char *uuid, const struct ui_recording_rules *padding) {
  snprintf(padded_uuid, sizeof padded_uuid, "%s", uuid);
  saved_entry_padding = *padding;
}

static int watched_descriptions;

static void note_watch_words(const char *words, int descriptions) {
  char name[WATCH_WORDS_NAME_SIZE];
  snprintf(watched_title, sizeof watched_title, "%s", words);
  watched_descriptions = descriptions;
  watch_words_rule_name(words, descriptions, name, sizeof name);
  add_series(descriptions ? "w1" : "w0", name, "Any channel");
  sample_series[sample_series_count - 1].watch = 1;
  sample_series[sample_series_count - 1].words = 1;
  publish_schedule();
}

static void check_words_folder(lv_display_t *display, const char *directory) {
  note_watch_words("news", 1);
  add_scheduled("w1", "ABC Late News", "Wednesday", "ABC TV", 40 * 60, 30 * 60);
  add_scheduled("w1", "SBS World News", "", "SBS ONE", 90 * 60, 60 * 60);
  publish_schedule();
  ui_scheduled_select("w1");
  capture(display, directory, "r13b-scheduled-mentions");
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "r13c-scheduled-mentions-folder");
  expect(text_shown(lv_screen_active(), "ABC Late News"),
    "watchlist words: the folder names each programme");
  ui_handle_key(UI_KEY_BACK);
}

static void note_start_early(int minutes) {
  saved_start_early = minutes;
}

static void note_keep(int keep) {
  saved_keep = keep;
}

static void ignore_minutes(int minutes) {
  (void)minutes;
}

static void type_bluey(void) {
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 3);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_OK, 1);
  press(UI_KEY_RIGHT, 9);
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 1);
  press(UI_KEY_LEFT, 5);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_LEFT, 2);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 2);
}

static int saved_watch_channels = -1;

static int saved_follow_late = 1;

static void note_follow_late(int enabled) {
  saved_follow_late = enabled;
}

static void note_watch_channels(int channels) {
  saved_watch_channels = channels;
}

static void capture_recording_rule_settings(lv_display_t *display, const char *directory) {
  const struct ui_settings_handlers handlers = {
    .set_start_early = note_start_early, .set_finish_late = ignore_minutes,
    .set_keep_episodes = note_keep, .set_watch_channels = note_watch_channels,
    .set_follow_late_programmes = note_follow_late,
  };
  ui_set_settings_handlers(&handlers);
  ui_show_home();
  open_settings_group(SETTINGS_RECORDINGS);
  focus_settings_row(ROW_EXTRA_TIME);
  capture(display, directory, "r01-settings-recordings");
  open_settings_row(ROW_EXTRA_TIME, "Extra recording time");
  capture(display, directory, "r02-settings-extra-time");
  press(UI_KEY_DOWN, 2);
  capture(display, directory, "r02b-settings-follow-late");
  press(UI_KEY_OK, 1);
  expect(!saved_follow_late, "extra time: OK turns off Keep recording when a programme runs late");
  capture(display, directory, "r02c-settings-follow-late-off");
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 2);
  press(UI_KEY_OK, 1);
  expect(saved_start_early == 5, "extra time: OK steps Start early from 2 to 5 minutes");
  press(UI_KEY_OK, 5);
  expect(saved_start_early == 2, "extra time: Start early wraps back to 2 minutes");
  press(UI_KEY_BACK, 1);
  open_settings_row(ROW_KEEP_EPISODES, "Episodes to keep");
  capture(display, directory, "r03-settings-episodes-to-keep");
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_OK, 1);
  expect(saved_keep == 5, "episodes to keep: Newest 5 saves 5");
  expect_page_title("Recordings");
  capture(display, directory, "r04-settings-recordings-newest-5");
  open_settings_row(ROW_WATCH_CHANNELS, UI_WATCHLIST_NAME " channels");
  capture(display, directory, "r04w-settings-watchlist-channels");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(saved_watch_channels == RECORDING_CHANNELS_HD, "watchlist channels: HD only saves");
  expect(ui_recording_rules_defaults()->channels == RECORDING_CHANNELS_HD,
    "watchlist channels: new shows default to HD only");
  ui_recording_rules_defaults()->channels = RECORDING_CHANNELS_BOTH;
  ui_set_settings_handlers(&(struct ui_settings_handlers){0});
}

static void capture_record_sheet_padding(lv_display_t *display, const char *directory) {
  ui_set_record_handler(note_record);
  ui_show_home();
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 2);
  ui_handle_key(UI_KEY_OK);
  expect(!text_shown(lv_screen_active(), "Extra time"), "record sheet: no extra time hint");
  capture(display, directory, "r05-record-sheet");
  ui_handle_key(UI_KEY_OK);
  expect(ui_extra_time_showing() && text_shown(lv_screen_active(), "Start early"),
    "record sheet: Record opens the extra time");
  capture(display, directory, "r06-extra-time");
  press(UI_KEY_UP, 2);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 2);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "r07-extra-time-changed");
  recorded_action = UI_GUIDE_CANCEL;
  ui_handle_key(UI_KEY_OK);
  expect(!ui_extra_time_showing(), "extra time: OK closes it");
  expect(recorded_action == UI_GUIDE_RECORD && recorded_padding.start_early == 5 &&
    recorded_padding.finish_late == 30, "extra time: Record sends 5 minutes early, 30 late");
  capture(display, directory, "r08-record-sheet-recorded");
  ui_handle_key(UI_KEY_BACK);
  press(UI_KEY_RIGHT, 1);
  ui_handle_key(UI_KEY_OK);
  press(UI_KEY_RIGHT, 1);
  ui_handle_key(UI_KEY_OK);
  expect(text_shown(lv_screen_active(), "Record series"), "extra time: the button says Record series");
  capture(display, directory, "r08s-extra-time-series");
  recorded_action = UI_GUIDE_CANCEL;
  ui_handle_key(UI_KEY_BACK);
  expect(!ui_extra_time_showing() && recorded_action == UI_GUIDE_CANCEL,
    "extra time: Back records nothing");
  ui_handle_key(UI_KEY_BACK);
  ui_handle_key(UI_KEY_GUIDE);
  ui_show_home();
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_CHANNEL_UP, 10);
  press(UI_KEY_DOWN, 3);
  ui_handle_key(UI_KEY_OK);
  press(UI_KEY_RIGHT, 1);
  ui_handle_key(UI_KEY_OK);
  expect(ui_extra_time_showing() && !text_shown(lv_screen_active(), "Start early"),
    "extra time: a started programme shows only Finish late");
  capture(display, directory, "r09-extra-time-started");
  press(UI_KEY_UP, 3);
  press(UI_KEY_RIGHT, 1);
  ui_handle_key(UI_KEY_OK);
  expect(recorded_padding.finish_late == 15 && recorded_padding.start_early == 0,
    "extra time: a started programme keeps Finish late");
  ui_handle_key(UI_KEY_BACK);
  press(UI_KEY_DOWN, 1);
  ui_handle_key(UI_KEY_OK);
  recorded_action = UI_GUIDE_CANCEL;
  ui_handle_key(UI_KEY_RECORD);
  expect(!ui_extra_time_showing(), "record sheet: the Record key records at once");
  ui_handle_key(UI_KEY_BACK);
  ui_set_record_handler(NULL);
}

static void open_hard_quiz_options(void) {
  load_sample_schedule();
  ui_show_home();
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_RIGHT, 1);
  ui_recordings_show_tab(0);
  ui_recordings_show_tab(1);
  press(UI_KEY_DOWN, 5);
  press(UI_KEY_INFO, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
}

static void capture_skip_recorded(lv_display_t *display, const char *directory) {
  open_hard_quiz_options();
  expect(text_shown(lv_screen_active(), "Skip episodes already recorded") &&
    !text_shown(lv_screen_active(), "Channels"), "series options: a skip row and no Channels row");
  press(UI_KEY_DOWN, 3);
  capture(display, directory, "r16a-series-options-skip-recorded");
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "r16b-series-options-record-repeats");
  capture_help(display, directory, "r16h-help-series-options");
  press(UI_KEY_OK, 1);
  expect(saved_series_rules.record_repeats && !strcmp(saved_series_uuid, "a0"),
    "series options: Off saves for Hard Quiz");
}

#define WORD_EVENTS (WATCH_WORDS_MATCH_LIMIT + 1)

static struct ui_guide word_guide;
static struct ui_guide_event word_events[WORD_EVENTS];

static const struct ui_guide *guide_with_matches(int matches, const char *title,
  const char *description) {
  word_guide = sample_guide;
  word_guide.channel_count = 1;
  word_guide.channels[0] = sample_guide.channels[1];
  word_guide.channels[0].first_event = 0;
  word_guide.channels[0].event_count = matches;
  word_guide.event_count = matches;
  word_guide.events = word_events;
  const uint32_t title_at = pool_text(title);
  const uint32_t description_at = pool_text(description);
  word_guide.text_size = sample_text_used;
  for (int i = 0; i < matches; i++) {
    const int64_t start = SAMPLE_NOW + (int64_t)(i + 1) * HOUR;
    word_events[i] = (struct ui_guide_event){.start = start, .stop = start + HOUR,
      .id = (uint32_t)(90000 + i), .title = title_at, .description = description_at};
  }
  return &word_guide;
}

static void look_for_words(const char *words, int descriptions) {
  watched_title[0] = 0;
  ui_handle_key(UI_KEY_YELLOW);
  fill_from_phone(words, 1);
  press(UI_KEY_DOWN, descriptions);
  press(UI_KEY_OK, 2);
}

static void check_words_limit(lv_display_t *display, const char *directory) {
  ui_set_guide(guide_with_matches(WATCH_WORDS_MATCH_LIMIT, "Regatta", ""));
  look_for_words("regatta", 0);
  expect(!strcmp(watched_title, "regatta"), "watchlist limit: exactly 100 is added");
  ui_set_guide(guide_with_matches(WATCH_WORDS_MATCH_LIMIT + 1, "Regatta", ""));
  look_for_words("regatta", 0);
  capture_after(display, directory, "r12e-watchlist-too-many", 100);
  expect(!watched_title[0] && ui_watch_words_showing() &&
    text_shown(lv_screen_active(), "Titles \xc2\xb7 101 coming up"),
    "watchlist limit: 101 is refused and the count stays");
  expect(text_contains_shown(lv_screen_active(), "Too many programmes match."),
    "watchlist limit: the message shows");
  press(UI_KEY_BACK, 2);
  ui_set_guide(guide_with_matches(WATCH_WORDS_MATCH_LIMIT + 1, "Sailing", "A regatta."));
  look_for_words("regatta", 1);
  expect(!watched_title[0], "watchlist limit: 101 descriptions are refused");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_OK, 3);
  expect(!strcmp(watched_title, "regatta") && !watched_descriptions,
    "watchlist limit: titles are still added when descriptions are over");
  word_guide.live = 0;
  ui_set_guide(&word_guide);
  look_for_words("regatta", 0);
  capture_after(display, directory, "r12f-watchlist-guide-updating", 100);
  expect(!watched_title[0] && !ui_watch_words_showing() && ui_scheduled_typing(),
    "watchlist limit: a guide that is still loading refuses");
  press(UI_KEY_BACK, 1);
  load_guide_samples();
  load_sample_schedule();
}

static void capture_watchlist(lv_display_t *display, const char *directory) {
  load_guide_samples();
  ui_set_watch_words_handler(note_watch_words);
  ui_set_series_rules_handler(note_series_rules);
  load_sample_schedule();
  ui_show_home();
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_RIGHT, 1);
  ui_recordings_show_tab(0);
  ui_recordings_show_tab(1);
  capture(display, directory, "r10-scheduled-yellow-key");
  capture_help(display, directory, "r10h-help-scheduled");
  ui_handle_key(UI_KEY_YELLOW);
  expect_page_title(UI_WATCHLIST_NAME);
  expect(ui_scheduled_typing(), "watchlist: typing stays in Recordings");
  ui_handle_key(UI_KEY_BACK);
  expect(!ui_scheduled_typing() && ui_scheduled_at_root(),
    "watchlist: Back returns to Scheduled");
  ui_handle_key(UI_KEY_YELLOW);
  ui_handle_key(UI_KEY_DIGIT_7);
  ui_handle_key(UI_KEY_CLEAR);
  expect(ui_scheduled_typing(), "watchlist: digits type, not change channel");
  capture(display, directory, "r11-watchlist-keyboard");
  type_bluey();
  capture(display, directory, "r12-watchlist-typed");
  press(UI_KEY_OK, 1);
  capture(display, directory, "r12a-watchlist-words");
  expect(ui_watch_words_showing() && !watched_title[0], "watchlist: Add asks where to look");
  press(UI_KEY_BACK, 1);
  expect(!ui_watch_words_showing() && ui_scheduled_typing(),
    "watchlist: Back from the choice returns to the keyboard");
  press(UI_KEY_OK, 3);
  expect(!strcmp(watched_title, "Bluey") && !watched_descriptions,
    "watchlist: OK adds the words in titles");
  expect(ui_scheduled_at_root(), "watchlist: Add returns to Scheduled");
  ui_handle_key(UI_KEY_YELLOW);
  struct ui_text_field field;
  ui_text_field_current(&field);
  expect(field.active && field.kind == UI_TEXT_PLAIN && strstr(field.label, "word or name"),
    "watchlist: the word is a phone field");
  fill_from_phone("Gruen", 0);
  capture(display, directory, "r12p-watchlist-phone");
  ui_text_field_add_words("Hard Quiz");
  expect(!strcmp(ui_keyboard_text(), "Hard Quiz"), "watchlist: voice fills the name");
  fill_from_phone("news", 1);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "r12b-watchlist-words-counts");
  press(UI_KEY_OK, 1);
  capture(display, directory, "r12c-watchlist-matches");
  expect(text_shown(lv_screen_active(), "Coming up with \xe2\x80\x9cnews\xe2\x80\x9d"),
    "watchlist: the matches page names the word");
  ui_text_field_current(&field);
  expect(!field.active, "watchlist: no phone field on the matches page");
  press(UI_KEY_BACK, 1);
  expect(!ui_watch_words_showing() && ui_scheduled_typing(),
    "watchlist: Back from the matches returns to the keyboard");
  fill_from_phone("Matildas", 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "r12d-watchlist-no-matches");
  press(UI_KEY_BACK, 1);
  fill_from_phone("news", 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 2);
  expect(!strcmp(watched_title, "news") && watched_descriptions,
    "watchlist: OK adds the words in titles and descriptions");
  expect(ui_scheduled_at_root(), "watchlist: adding returns to Scheduled");
  press(UI_KEY_DOWN, 8);
  capture(display, directory, "r13-scheduled-with-watch-rule");
  press(UI_KEY_INFO, 1);
  capture(display, directory, "r14-series-sheet-options");
  press(UI_KEY_OK, 1);
  expect(text_shown(lv_screen_active(), "Episodes to keep"), "series options: the sheet opens");
  capture(display, directory, "r15-series-options");
  expect(text_shown(lv_screen_active(), "Channels"), "watchlist options: a Channels row");
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_RIGHT, 3);
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "r16-series-options-newest-5");
  press(UI_KEY_OK, 1);
  expect(saved_series_rules.keep == 5 && saved_series_uuid[0],
    "series options: OK saves Newest 5 for the series");
  expect(saved_series_rules.channels == RECORDING_CHANNELS_HD,
    "watchlist options: OK saves HD only");
  expect(!saved_series_rules.record_repeats, "series options: episodes already recorded stay skipped");
  capture_skip_recorded(display, directory);
  check_words_folder(display, directory);
  check_words_limit(display, directory);
  ui_set_watch_words_handler(NULL);
  ui_set_series_rules_handler(NULL);
  load_sample_schedule();
}

static void capture_scheduled_extra_time(lv_display_t *display, const char *directory) {
  ui_set_recording_padding_handler(note_entry_padding);
  load_sample_schedule();
  ui_show_home();
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_RIGHT, 1);
  ui_recordings_show_tab(0);
  ui_recordings_show_tab(1);
  press(UI_KEY_DOWN, 2);
  capture(display, directory, "r17-scheduled-extra-time-summary");
  press(UI_KEY_RIGHT, 1);
  expect(!text_shown(lv_screen_active(), "Extra time"), "Right: a one-off recording does nothing");
  press(UI_KEY_INFO, 1);
  expect(text_shown(lv_screen_active(), "Extra time"), "scheduled: a one-off offers Extra time");
  expect(text_shown(lv_screen_active(), "Muster Dogs") &&
    !text_shown(lv_screen_active(), "Cancel this recording?"),
    "scheduled: the one-off sheet is titled with the recording");
  capture(display, directory, "r18-scheduled-one-off-choices");
  press(UI_KEY_OK, 1);
  expect(ui_extra_time_showing() && text_shown(lv_screen_active(), "Save"),
    "scheduled: Extra time opens with Save");
  press(UI_KEY_UP, 1);
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "r19-scheduled-extra-time");
  press(UI_KEY_OK, 1);
  expect(!strcmp(padded_uuid, "5c4ed002") && saved_entry_padding.finish_late == 15 &&
    saved_entry_padding.start_early == 2, "scheduled: Save sends Finish late 15 for Muster Dogs");
  press(UI_KEY_UP, 2);
  press(UI_KEY_INFO, 1);
  capture(display, directory, "r19r-recording-now-choices");
  press(UI_KEY_OK, 1);
  expect(ui_extra_time_showing() && !text_shown(lv_screen_active(), "Start early"),
    "scheduled: a recording in progress shows only Finish late");
  capture(display, directory, "r20-recording-now-extra-time");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_INFO, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(text_shown(lv_screen_active(), "End recording?"),
    "scheduled: End recording asks to confirm");
  capture(display, directory, "r20s-stop-confirm");
  press(UI_KEY_BACK, 1);
  ui_set_recording_padding_handler(NULL);
}

static int saved_surround_sound = -1;

static void note_surround_sound(enum ui_surround_sound choice) {
  saved_surround_sound = choice;
}

static void capture_surround_sound(lv_display_t *display, const char *directory) {
  ui_set_settings_handlers(&(struct ui_settings_handlers){
    .set_surround_sound = note_surround_sound,
  });
  ui_set_surround_sound(UI_SURROUND_AUTOMATIC);
  ui_show_home();
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  open_settings_row(ROW_SOUND, "Sound");
  focus_settings_row(ROW_SURROUND_SOUND);
  expect(text_shown(lv_screen_active(), "Surround sound"), "surround sound: the row shows");
  capture(display, directory, "08ssa-settings-picture-and-sound-surround");
  press(UI_KEY_OK, 1);
  expect_page_title("Surround sound");
  expect(ui_settings_row() == UI_SURROUND_AUTOMATIC, "surround sound: Automatic is focused");
  capture(display, directory, "08ssb-surround-sound");
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "08ssc-surround-sound-stereo-only-focused");
  press(UI_KEY_OK, 1);
  expect(saved_surround_sound == UI_SURROUND_STEREO_ONLY, "surround sound: Stereo only saves");
  expect_page_title("Sound");
  expect(text_shown(lv_screen_active(), "Stereo only"),
    "surround sound: the row shows Stereo only");
  capture(display, directory, "08ssd-settings-picture-and-sound-stereo-only");
  open_settings_row(ROW_SURROUND_SOUND, "Surround sound");
  expect(ui_settings_row() == UI_SURROUND_STEREO_ONLY,
    "surround sound: the saved choice is focused");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect(saved_surround_sound == UI_SURROUND_AUTOMATIC, "surround sound: Automatic saves");
  ui_set_settings_handlers(&(struct ui_settings_handlers){0});
}

static void capture_recording_rules(lv_display_t *display, const char *directory) {
  show_clock(SAMPLE_NOW, 0);
  capture_surround_sound(display, directory);
  capture_recording_rule_settings(display, directory);
  capture_record_sheet_padding(display, directory);
  capture_watchlist(display, directory);
  capture_scheduled_extra_time(display, directory);
}

static void capture_recording_priority(lv_display_t *display, const char *directory) {
  ui_set_priority_handler(note_priority);
  show_clock(SAMPLE_NOW, 0);
  load_priority_schedule();
  ui_show_home();
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_RIGHT, 1);
  ui_recordings_show_tab(0);
  ui_recordings_show_tab(1);
  press(UI_KEY_DOWN, 7);
  capture(display, directory, "07zd-scheduled-clash");
  press(UI_KEY_OK, 1);
  capture(display, directory, "07zda-clash-skipped-episode");
  press(UI_KEY_OK, 1);
  capture(display, directory, "07ze-clash-skipped-options");
  press(UI_KEY_OK, 1);
  capture(display, directory, "07zf-clash-sheet");
  press(UI_KEY_BACK, 2);
  expect(ui_scheduled_at_root(), "Back from the clash sheet and the folder returns to Scheduled");
  press(UI_KEY_GREEN, 1);
  capture(display, directory, "07zg-priority-reorder");
  press(UI_KEY_DOWN, 5);
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 2);
  capture(display, directory, "07zh-priority-lifted");
  const int saves = priority_saves;
  press(UI_KEY_OK, 1);
  expect(priority_saves == saves + 1, "Dropping a lifted item saves the recording priority");
  press(UI_KEY_GREEN, 1);
  expect(ui_scheduled_at_root(), "The green key leaves recording priority");
  ui_show_home();
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  const struct ui_clash_prompt prompt = sample_clash_prompt();
  ui_show_clash_prompt(&prompt);
  pass_key_guard();
  capture(display, directory, "07zi-guide-clash-prompt");
  press(UI_KEY_BACK, 1);
  capture_live_clash_notice(display, directory);
  ui_set_clashes(NULL, 0);
  load_sample_schedule();
}

static void capture_tv_extras(lv_display_t *display, const char *directory) {
  ui_set_sleep_handler(note_sleep_minutes);
  ui_set_notice_handler(note_notice_answer);
  ui_set_reminder_handler(note_reminder);
  capture_disk_notices(display, directory);
  capture_sleep_timer(display, directory);
  capture_standby_settings(display, directory);
  capture_reminders(display, directory);
}

#define SOAK_WARM_UP_PRESSES 6000
#define SOAK_PLACE_EVERY 40
#define SOAK_INTRO_EVERY 1500
#define SOAK_REPORT_EVERY 100
#define SOAK_LONGEST_STEP_MS 300
#define SOAK_PRINTABLE 95
#define SOAK_PAIR_STRIDES 4
#define SOAK_OTHER_CHARACTERS "\u00a0\u00b0\u00b7\u2013\u2019\u201c\u201d\u2026"
#define SOAK_REOPENED_VISITS 50
#define SOAK_REOPENED_LV_MEM_SPREAD 2048

static const enum ui_key soak_keys[] = {
  UI_KEY_UP, UI_KEY_UP, UI_KEY_UP, UI_KEY_DOWN, UI_KEY_DOWN, UI_KEY_DOWN, UI_KEY_LEFT,
  UI_KEY_LEFT, UI_KEY_RIGHT, UI_KEY_RIGHT, UI_KEY_OK, UI_KEY_OK, UI_KEY_OK, UI_KEY_BACK,
  UI_KEY_BACK, UI_KEY_EXIT, UI_KEY_MENU, UI_KEY_GUIDE, UI_KEY_INFO, UI_KEY_CHANNEL_UP,
  UI_KEY_CHANNEL_DOWN, UI_KEY_PLAY_PAUSE, UI_KEY_STOP, UI_KEY_REWIND, UI_KEY_FAST_FORWARD,
  UI_KEY_RECORD, UI_KEY_RED, UI_KEY_GREEN, UI_KEY_YELLOW, UI_KEY_BLUE, UI_KEY_DIGIT_0,
  UI_KEY_DIGIT_1, UI_KEY_DIGIT_2, UI_KEY_DIGIT_7, UI_KEY_DIGIT_9, UI_KEY_CLEAR, UI_KEY_TEXT,
  UI_KEY_NUMBER_MODE, UI_KEY_VOLUME_UP, UI_KEY_VOLUME_DOWN, UI_KEY_MUTE,
};

struct soak_sample {
  uint64_t rss_kb;
  uint64_t outside_malloc_kb;
  uint64_t heap_kb;
  uint32_t objects;
  uint32_t lv_mem_used;
};

static uint32_t soak_seed;

static uint32_t soak_random(uint32_t below) {
  soak_seed = soak_seed * 1664525u + 1013904223u;
  return (soak_seed >> 8) % below;
}

static kern_return_t read_own_memory(task_t task, vm_address_t address, vm_size_t size,
  void **pointer) {
  (void)task;
  (void)size;
  *pointer = (void *)address;
  return KERN_SUCCESS;
}

static void add_live_ranges(task_t task, void *total, unsigned type, vm_range_t *ranges,
  unsigned count) {
  (void)task;
  (void)type;
  for (unsigned i = 0; i < count; i++) *(uint64_t *)total += ranges[i].size;
}

static uint64_t live_heap_kb(void) {
  vm_address_t *zones = NULL;
  unsigned zone_count = 0;
  if (malloc_get_all_zones(mach_task_self(), read_own_memory, &zones, &zone_count)) return 0;
  uint64_t total = 0;
  for (unsigned i = 0; i < zone_count; i++) {
    malloc_zone_t *zone = (malloc_zone_t *)zones[i];
    if (!zone->introspect || !zone->introspect->enumerator) continue;
    zone->introspect->enumerator(mach_task_self(), &total, MALLOC_PTR_IN_USE_RANGE_TYPE, zones[i],
      read_own_memory, add_live_ranges);
  }
  return total / 1024;
}

static uint64_t resident_kb(void) {
  struct mach_task_basic_info info;
  mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
  if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count)) return 0;
  return info.resident_size / 1024;
}

static uint64_t written_outside_malloc_kb(void) {
  uint64_t pages = 0;
  natural_t depth = 0;
  for (vm_address_t address = 0;;) {
    vm_region_submap_info_data_64_t region;
    mach_msg_type_number_t count = VM_REGION_SUBMAP_INFO_COUNT_64;
    vm_size_t size = 0;
    if (vm_region_recurse_64(mach_task_self(), &address, &size, &depth,
        (vm_region_recurse_info_t)&region, &count)) break;
    if (region.is_submap) {
      depth++;
      continue;
    }
    const int in_malloc = region.user_tag >= VM_MEMORY_MALLOC &&
      region.user_tag <= VM_MEMORY_MALLOC_PROB_GUARD;
    if (!in_malloc) pages += region.pages_dirtied + region.pages_swapped_out;
    address += size;
  }
  return pages * vm_kernel_page_size / 1024;
}

static uint32_t count_objects(lv_obj_t *object) {
  if (!object) return 0;
  uint32_t total = 1;
  const uint32_t children = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < children; i++) total += count_objects(lv_obj_get_child(object, (int32_t)i));
  return total;
}

static uint32_t count_display_objects(lv_display_t *display) {
  uint32_t total = 0;
  for (uint32_t i = 0; i < display->screen_cnt; i++) total += count_objects(display->screens[i]);
  return total;
}

static void soak_step(lv_display_t *display) {
  press(soak_keys[soak_random(sizeof soak_keys / sizeof soak_keys[0])], 1);
  if (ui_watching()) ui_player_update(UI_PLAYER_PLAYING, "");
  run_for(10 + (int)soak_random(SOAK_LONGEST_STEP_MS / 10) * 10);
  lv_refr_now(display);
}

static void soak_change_place(void) {
  const uint32_t choice = soak_random(UI_PLACE_COUNT + 1);
  if (choice == UI_PLACE_COUNT || choice == UI_PLACE_NONE) {
    ui_show_home();
    return;
  }
  ui_open_place((enum ui_place)choice);
}

static void soak_play_intro(lv_display_t *display) {
  ui_start_intro(0);
  run_for(3000);
  lv_refr_now(display);
}

static struct soak_sample soak_sample(lv_display_t *display) {
  for (int i = 0; i < 4; i++) press(UI_KEY_EXIT, 1);
  ui_show_home();
  for (int i = 0; i < 4; i++) settle(display);
  lv_mem_monitor_t memory;
  lv_mem_monitor(&memory);
  return (struct soak_sample){resident_kb(), written_outside_malloc_kb(), live_heap_kb(),
    count_display_objects(display), (uint32_t)(memory.total_size - memory.free_size)};
}

static void soak_walk(lv_display_t *display, int presses, int first) {
  for (int i = first; i < first + presses; i++) {
    if (i % SOAK_PLACE_EVERY == 0) soak_change_place();
    if (i % SOAK_INTRO_EVERY == SOAK_INTRO_EVERY - 1) soak_play_intro(display);
    soak_step(display);
    if ((i + 1) % SOAK_REPORT_EVERY == 0) {
      const struct soak_sample sample = soak_sample(display);
      printf("SOAK PRESSES=%d RSS_KB=%llu OUTSIDE_MALLOC_KB=%llu HEAP_KB=%llu OBJECTS=%u "
        "LV_MEM_USED=%u\n", i + 1, (unsigned long long)sample.rss_kb,
        (unsigned long long)sample.outside_malloc_kb, (unsigned long long)sample.heap_kb,
        sample.objects, sample.lv_mem_used);
    }
  }
}

static void soak_fill_caption_caches(lv_display_t *display) {
  for (int size = UI_SUBTITLE_SIZE_COUNT - 1; size >= 0; size--) {
    const struct ui_subtitle_style style = {size, UI_SUBTITLE_WHITE, UI_SUBTITLE_BOX};
    ui_set_subtitle_style(&style);
    ui_open_place(UI_PLACE_SUBTITLE_STYLE);
    settle(display);
  }
}

static void soak_build_hidden_channels_page(lv_display_t *display) {
  ui_open_place(UI_PLACE_CHANNELS);
  expect_page_title("Channels");
  open_settings_row(ROW_HIDE_CHANNELS, "Hide channels");
  settle(display);
  const uint32_t first_visit = count_display_objects(display);
  press(UI_KEY_BACK, 1);
  open_settings_row(ROW_HIDE_CHANNELS, "Hide channels");
  settle(display);
  const uint32_t second_visit = count_display_objects(display);
  printf("SOAK HIDE CHANNELS OBJECTS FIRST=%u SECOND=%u\n", first_visit, second_visit);
  expect(first_visit == second_visit, "soak: reopening Hide channels builds no new objects");
  ui_show_home();
}

static void soak_fill_font_caches(lv_display_t *display) {
  const lv_font_t *const fonts[] = {ui_fonts.display, ui_fonts.title, ui_fonts.section,
    ui_fonts.body, ui_fonts.meta};
  char pairs[SOAK_PAIR_STRIDES * SOAK_PRINTABLE + sizeof SOAK_OTHER_CHARACTERS];
  int length = 0;
  for (int stride = 1; stride <= SOAK_PAIR_STRIDES; stride++) {
    for (int i = 0; i < SOAK_PRINTABLE; i++) {
      pairs[length++] = (char)(' ' + i * stride % SOAK_PRINTABLE);
    }
  }
  memcpy(pairs + length, SOAK_OTHER_CHARACTERS, sizeof SOAK_OTHER_CHARACTERS);
  for (size_t i = 0; i < sizeof fonts / sizeof fonts[0]; i++) {
    lv_obj_t *label = ui_text(lv_layer_top(), fonts[i], COLOUR_TEXT_1, pairs);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(label, WIDTH);
    lv_refr_now(display);
    lv_obj_delete(label);
  }
}

static void soak_load_game_thumb(void) {
  struct ui_game_thumbs thumbs;
  game_art_thumbs(0, &thumbs);
}

static void soak_show_four_three_previews(lv_display_t *display) {
  ui_open_place(UI_PLACE_PICTURE);
  expect_page_title("Picture");
  open_settings_row(ROW_FOUR_THREE, "4:3 programmes");
  for (int i = 0; i < UI_FOUR_THREE_COUNT; i++) {
    settle(display);
    press(UI_KEY_DOWN, 1);
  }
  ui_show_home();
  settle(display);
}

static void soak_build_four_three_previews(lv_display_t *display) {
  soak_show_four_three_previews(display);
  soak_show_four_three_previews(display);
  const struct soak_sample second_visit = soak_sample(display);
  for (int i = 2; i < SOAK_REOPENED_VISITS; i++) soak_show_four_three_previews(display);
  const struct soak_sample last_visit = soak_sample(display);
  printf("SOAK 4:3 PROGRAMMES HEAP_KB SECOND=%llu LAST=%llu LV_MEM_USED SECOND=%u LAST=%u\n",
    (unsigned long long)second_visit.heap_kb, (unsigned long long)last_visit.heap_kb,
    second_visit.lv_mem_used, last_visit.lv_mem_used);
  expect(last_visit.heap_kb == second_visit.heap_kb,
    "soak: reopening 4:3 programmes keeps no more heap");
  expect(last_visit.lv_mem_used <= second_visit.lv_mem_used + SOAK_REOPENED_LV_MEM_SPREAD,
    "soak: reopening 4:3 programmes keeps no more LVGL memory");
}

static int run_soak(lv_display_t *display, int presses, uint32_t seed) {
  static struct ui_game_file files[2] = {
    {.name = "Thwaite", .path = "/tmp/freetvbox-soak/thwaite.nes", .system = UI_GAME_NES},
    {.name = "Libbet", .path = "/tmp/freetvbox-soak/libbet.gb", .system = UI_GAME_GAME_BOY},
  };
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  ui_set_game_files(files, 2);
  ui_set_games_menu(1);
  ui_set_screensaver_held(0);
  soak_seed = seed;
  soak_fill_caption_caches(display);
  soak_fill_font_caches(display);
  soak_load_game_thumb();
  soak_build_hidden_channels_page(display);
  soak_build_four_three_previews(display);
  const struct soak_sample start = soak_sample(display);
  soak_walk(display, SOAK_WARM_UP_PRESSES, 0);
  const struct soak_sample warm = soak_sample(display);
  soak_walk(display, presses, SOAK_WARM_UP_PRESSES);
  const struct soak_sample end = soak_sample(display);
  printf("SOAK RESULT SEED=%u WARM_UP=%d PRESSES=%d RSS_KB_START=%llu RSS_KB_WARM=%llu "
    "RSS_KB_END=%llu OBJECTS_WARM=%u OBJECTS_END=%u LV_MEM_USED_WARM=%u LV_MEM_USED_END=%u\n",
    seed, SOAK_WARM_UP_PRESSES, SOAK_WARM_UP_PRESSES + presses, (unsigned long long)start.rss_kb,
    (unsigned long long)warm.rss_kb, (unsigned long long)end.rss_kb, warm.objects, end.objects,
    warm.lv_mem_used, end.lv_mem_used);
  return failures;
}

static const struct ui_voice_result search_samples[] = {
  {"MasterChef Australia", "On now until 8:40 pm \xc2\xb7 10 Peach", 9101, -1, 10, PROGRAMME_RESULT},
  {"Mastermind Australia", "Tomorrow 6:00 pm \xc2\xb7 SBS", 9102, -1, 0, PROGRAMME_RESULT},
  {"Masters of Flip", "Thursday 9:30 pm \xc2\xb7 9Life", 9103, -1, 0,
      PROGRAMME_RESULT},
  {"The Masters: Golf Highlights", "Saturday 11:00 am \xc2\xb7 7mate", 9104, -1, 0, PROGRAMME_RESULT},
  {"MasterChef Australia", "Recorded Monday", 0, 0, 0, PROGRAMME_RESULT},
  {"MasterChef Australia", "Recorded last Tuesday", 0, 1, 0, PROGRAMME_RESULT},
};

static const struct ui_voice_result chase_samples[] = {
  {"The Chase Australia", "Today 5:00 pm \xc2\xb7 7 Sydney", 9201, -1, 0, PROGRAMME_RESULT},
  {"The Chase", "Tomorrow 2:00 pm \xc2\xb7 7two", 9202, -1, 0, PROGRAMME_RESULT},
  {"The Chase Australia", "Recorded yesterday", 0, 2, 0, PROGRAMME_RESULT},
};

static void fill_from_phone(const char *text, int submit) {
  struct ui_text_field field;
  ui_text_field_current(&field);
  struct ui_text_fill fill = {field.session, submit, ""};
  snprintf(fill.text, sizeof fill.text, "%s", text);
  expect(ui_text_field_fill(&fill), "text input: the phone fills the open field");
}

static void show_search_samples(const struct ui_voice_result *samples, int count) {
  char query[UI_TEXT];
  expect(ui_search_take_query(query), "text input: a changed field asks for a search");
  ui_search_show_results(query, samples, count);
}

static void check_guide_search_key(lv_display_t *display, const char *directory) {
  ui_show_home();
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  expect(text_shown(lv_screen_active(), "Text"), "search: the Guide shows the Text hint");
  capture(display, directory, "t00-guide-text-search-hint");
  press(UI_KEY_OK, 1);
  press(UI_KEY_TEXT, 1);
  expect(!ui_search_showing(), "search: Text over Guide details leaves Search shut");
  ui_guide_close_details();
  press(UI_KEY_TEXT, 1);
  expect(ui_search_showing(), "search: Text in the Guide opens Search");
  press(UI_KEY_BACK, 1);
  expect(!ui_search_showing(), "search: Back from the keys closes Search");
}

static void check_recordings_search_key(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_RECORDINGS);
  ui_recordings_show_tab(0);
  press(UI_KEY_RIGHT, 1);
  const int showing_all = text_shown(lv_screen_active(), "Unwatched");
  expect(showing_all || text_shown(lv_screen_active(), "Show all"),
    "search: Recordings shows the Yellow unwatched hint");
  press(UI_KEY_YELLOW, 1);
  expect(!ui_search_showing(), "search: Yellow in Recordings leaves Search shut");
  expect(showing_all == text_shown(lv_screen_active(), "Show all"),
    "search: Yellow in Recordings switches the unwatched filter");
  press(UI_KEY_YELLOW, 1);
  capture(display, directory, "t00b-recordings-text-search-hint");
  press(UI_KEY_TEXT, 1);
  expect(ui_search_showing(), "search: Text in Recordings opens Search");
}

static void speak_into_field(lv_display_t *display, const char *directory, const char *name) {
  char capture_name[64];
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_LISTENING, 20, 0, "", ""});
  ui_voice_set_level(62);
  expect(!ui_voice_busy(), "voice field: no voice overlay while a text box has focus");
  expect(text_shown(lv_layer_top(), "Speak now") || text_shown(lv_screen_active(), "Speak now"),
    "voice field: the box shows Speak now");
  snprintf(capture_name, sizeof capture_name, "%s-listening", name);
  capture(display, directory, capture_name);
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_WORKING, 0, 0, "", ""});
  expect(!text_shown(lv_layer_top(), "Speak now") && !text_shown(lv_screen_active(), "Speak now"),
    "voice field: the working state shows only the spinner");
  expect(!ui_voice_busy(), "voice field: no voice overlay while the speech turns into text");
  snprintf(capture_name, sizeof capture_name, "%s-working", name);
  capture(display, directory, capture_name);
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_HIDDEN, 0, 0, "", ""});
}

static void check_search_objects_released(lv_display_t *display);

static void capture_search_page(lv_display_t *display, const char *directory) {
  check_guide_search_key(display, directory);
  press(UI_KEY_TEXT, 1);
  expect(ui_search_showing(), "text input: Text in the Guide opens Search");
  struct ui_text_field field;
  ui_text_field_current(&field);
  expect(field.active && field.kind == UI_TEXT_SEARCH, "text input: Search is a search field");
  capture(display, directory, "t01-search-empty");
  check_search_web_address(display, directory);
  fill_from_phone("mas", 0);
  expect(!strcmp(ui_keyboard_text(), "mas"), "text input: the phone text shows on the TV");
  show_search_samples(search_samples, (int)(sizeof search_samples / sizeof *search_samples));
  capture(display, directory, "t02-search-phone-typing");
  expect(text_shown(lv_layer_top(), "Voice input"), "search: the keys show the voice hint");
  press(UI_KEY_GREEN, 1);
  expect(text_shown(lv_layer_top(), "Voice input"), "search: the results show the voice hint");
  capture(display, directory, "t03-search-results-focused");
  ui_handle_key(UI_KEY_BLUE);
  expect(text_shown(lv_layer_top(), "Move to the results"), "search: Help shows above Search");
  capture_after(display, directory, "t03h-help-search", 0);
  ui_handle_key(UI_KEY_OK);
  expect(ui_search_showing() && !ui_help_showing(), "search: closing Help returns to Search");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_BACK, 1);
  expect(!ui_search_showing(), "text input: Back from the keys closes Search");
  go_to_rail(RAIL_RECORDINGS);
  ui_recordings_show_tab(1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_YELLOW, 1);
  expect(!ui_search_showing() && ui_scheduled_typing(),
    "text input: Yellow on the Scheduled tab opens the Watchlist");
  capture(display, directory, "t03a-watchlist-voice");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_TEXT, 1);
  expect(!ui_search_showing(), "text input: Text on the Scheduled tab leaves Search shut");
  press(UI_KEY_LEFT, 1);
  check_recordings_search_key(display, directory);
  speak_into_field(display, directory, "t04-search-voice");
  ui_text_field_add_words("the chase");
  expect(!strcmp(ui_keyboard_text(), "the chase"), "text input: voice fills the search");
  show_search_samples(chase_samples, (int)(sizeof chase_samples / sizeof *chase_samples));
  capture(display, directory, "t05-search-voice-filled");
  press(UI_KEY_EXIT, 1);
  expect(!ui_search_showing(), "text input: Exit closes Search");
  check_search_everywhere_typed(display, directory);
  check_your_games_search(display, directory);
  check_your_games_sort(display, directory);
  check_search_objects_released(display);
}

static void search_and_close(lv_display_t *display) {
  if (ui_watching()) press(UI_KEY_STOP, 1);
  ui_show_home();
  ui_open_search();
  fill_from_phone("mas", 0);
  show_search_samples(search_samples, (int)(sizeof search_samples / sizeof *search_samples));
  press(UI_KEY_GREEN, 1);
  ui_handle_key(UI_KEY_BLUE);
  ui_handle_key(UI_KEY_OK);
  press(UI_KEY_EXIT, 1);
  ui_set_channel_filter(UI_CHANNEL_FILTER_HD);
  ui_set_channel_filter(UI_CHANNEL_FILTER_ALL);
  ui_show_home();
  settle(display);
}

static void check_search_objects_released(lv_display_t *display) {
  search_and_close(display);
  const uint32_t closed = count_display_objects(display);
  for (int i = 0; i < 10; i++) search_and_close(display);
  expect(count_display_objects(display) == closed,
    "objects: ten more searches with Help and a channel filter leave the object count unchanged");
  ui_open_search();
  press(UI_KEY_EXIT, 1);
  const uint32_t search_closed = count_objects(lv_layer_top());
  ui_open_search();
  fill_from_phone("mas", 0);
  show_search_samples(search_samples, (int)(sizeof search_samples / sizeof *search_samples));
  press(UI_KEY_EXIT, 1);
  expect(count_objects(lv_layer_top()) == search_closed,
    "objects: closing Search deletes its result rows and message words");
  ui_show_home();
}

static const char *const library_titles[] = {
  "AIRPLANZ", "Big2Small", "Bit Bang", "Breksta's Cat", "Carazu", "CrossConnect",
  "Domination", "Game (Boy) of Life", "GB Corp.", "GB-Wordyl", "JP",
  "Libbet and the Magic Floor", "Max Pirate", "Max Pirate Extra Boom", "Porklike GB",
  "PostBot", "Renegade Rush", "Rex Run", "Rex Runner GB", "Shock Lobster",
  "Squishy the Turtle", "Tobu Tobu Girl",
};

static void fill_library(struct ui_game_file *library, int count) {
  for (int i = 0; i < count; i++) {
    library[i] = (struct ui_game_file){.system = UI_GAME_GAME_BOY};
    snprintf(library[i].name, sizeof library[i].name, "%s", library_titles[i]);
    snprintf(library[i].path, sizeof library[i].path, "/tmp/sda1/freetvbox/games/files/%d.gb", i);
  }
}

static void open_your_games(void) {
  ui_show_home();
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  games_to_first_row();
  press(UI_KEY_UP, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 1);
}

static int games_search_offered_for(const struct ui_game_file *library, int count) {
  ui_set_game_files(library, count);
  open_your_games();
  const int hint = text_shown(lv_screen_active(), "Search");
  press(UI_KEY_TEXT, 1);
  const int opened = ui_search_showing();
  press(UI_KEY_BACK, 1);
  press(UI_KEY_BACK, 1);
  expect(hint == opened, "your games search: the Text hint matches the Text key");
  return opened;
}

static void check_your_games_search(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  static struct ui_game_file library[UI_GAME_FILE_LIMIT];
  fill_library(library, (int)(sizeof library_titles / sizeof *library_titles));
  ui_set_games_menu(1);
  ui_set_game_files(library, 3);
  open_your_games();
  const int two_pages = 2 * ui_games_page_rows();
  expect(!games_search_offered_for(library, two_pages), "your games search: two pages, no Search");
  expect(games_search_offered_for(library, two_pages + 1), "your games search: three pages, Search");
  ui_set_game_files(library, 3);
  open_your_games();
  capture(display, directory, "u01-your-games-two-pages-or-fewer");
  ui_set_game_files(library, two_pages + 1);
  open_your_games();
  capture(display, directory, "u02-your-games-search-offered");
  press(UI_KEY_TEXT, 1);
  expect(ui_search_showing(), "your games search: Text opens Search");
  expect(ui_search_games_only(), "your games search: Search is scoped to games");
  expect(text_shown(lv_layer_top(), "Search games"), "your games search: the page says Search games");
  fill_from_phone("max", 0);
  const struct ui_voice_result found[] = {
    {"Max Pirate", "Your games \xc2\xb7 Game Boy", 0, -1, 0, UI_VOICE_RESULT_GAME, UI_PLACE_NONE,
      "/tmp/sda1/freetvbox/games/files/12.gb"},
    {"Max Pirate Extra Boom", "Your games \xc2\xb7 Game Boy", 0, -1, 0, UI_VOICE_RESULT_GAME,
      UI_PLACE_NONE, "/tmp/sda1/freetvbox/games/files/13.gb"},
  };
  show_search_samples(found, 2);
  press(UI_KEY_GREEN, 1);
  capture(display, directory, "u03-your-games-search-results");
  expect(text_shown(lv_layer_top(), "Max Pirate"), "your games search: the title matches show");
  expect(!text_shown(lv_layer_top(), "Tobu Tobu Girl"), "your games search: other titles stay out");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_BACK, 1);
  expect(!ui_search_showing(), "your games search: Back closes Search");
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_TEXT, 1);
  expect(!ui_search_games_only(), "your games search: Search from the Guide covers everything");
  expect(!text_shown(lv_layer_top(), "Search games"), "your games search: the Guide says Search");
  fill_from_phone("ti", 0);
  show_search_samples(tennis_results, 3);
  capture(display, directory, "u05-guide-search-everything");
  press(UI_KEY_BACK, 1);
  open_your_games();
  expect(text_shown(lv_screen_active(), "Tobu Tobu Girl") || text_shown(lv_screen_active(), "AIRPLANZ"),
    "your games search: Back returns to the full list");
  press(UI_KEY_TEXT, 1);
  fill_from_phone("zzz", 0);
  show_search_samples(NULL, 0);
  capture(display, directory, "u04-your-games-search-no-results");
  press(UI_KEY_EXIT, 1);
  expect(!ui_search_showing(), "your games search: Exit closes Search");
  expect(ui_watching(), "your games search: Exit also returns to the last channel");
  press(UI_KEY_STOP, 1);
  ui_set_game_files(NULL, 0);
  ui_set_games_menu(0);
  ui_show_home();
}

static void set_sort_sample(struct ui_game_file *file, const char *title,
  enum ui_game_system system, int64_t added, int64_t last_played) {
  memset(file, 0, sizeof *file);
  snprintf(file->name, sizeof file->name, "%s", title);
  snprintf(file->path, sizeof file->path, "/tmp/sda1/freetvbox/games/files/%s", title);
  file->system = system;
  file->added = added;
  file->last_played = last_played;
  file->saved = last_played > 0;
}

static const char *first_game_played(void) {
  played_game_path[0] = '\0';
  press(UI_KEY_OK, 1);
  press(UI_KEY_EXIT, 1);
  const char *slash = strrchr(played_game_path, '/');
  return slash ? slash + 1 : "";
}

static void expect_sort(const char *summary, const char *first, const char *key) {
  char message[96];
  snprintf(message, sizeof message, "your games sort: %s summary shown", key);
  expect(text_shown(lv_screen_active(), summary), message);
  snprintf(message, sizeof message, "your games sort: %s puts %s first", key, first);
  expect(!strcmp(first_game_played(), first), message);
}

static void check_your_games_sort(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {note_played_game, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  struct ui_game_file library[4];
  set_sort_sample(&library[0], "Concentration Room", UI_GAME_NES, 30, 0);
  set_sort_sample(&library[1], "Thwaite", UI_GAME_NES, 10, 500);
  set_sort_sample(&library[2], "AIRPLANZ", UI_GAME_GAME_BOY, 20, 900);
  set_sort_sample(&library[3], "libbet", UI_GAME_GAME_BOY, 40, 0);
  ui_set_games_menu(1);
  ui_set_sort_handler(note_sorts);
  ui_set_game_files(library, 4);
  open_your_games();
  expect(text_shown(lv_screen_active(), "Sort"), "your games sort: the Green hint says Sort");
  expect(text_shown(lv_screen_active(), "Add games"), "your games sort: the Yellow hint says Add games");
  expect_sort("By console", "Concentration Room", "By console");
  capture(display, directory, "u06-your-games-by-console");
  press(UI_KEY_GREEN, 1);
  expect_sort("A\xe2\x80\x93Z", "AIRPLANZ", "A-Z");
  expect(noted_games_sort == 1, "your games sort: Green reports the new order to be saved");
  capture(display, directory, "u07-your-games-a-to-z");
  press(UI_KEY_GREEN, 1);
  expect_sort("Z\xe2\x80\x93" "A", "Thwaite", "Z-A");
  press(UI_KEY_GREEN, 1);
  expect_sort("Last played", "AIRPLANZ", "Last played");
  capture(display, directory, "u08-your-games-last-played");
  press(UI_KEY_GREEN, 1);
  expect_sort("Newest first", "libbet", "Newest first");
  capture(display, directory, "u09-your-games-newest-first");
  press(UI_KEY_GREEN, 1);
  expect_sort("Oldest first", "Thwaite", "Oldest first");
  press(UI_KEY_GREEN, 1);
  expect_sort("By console", "Concentration Room", "By console wraps round");
  press(UI_KEY_GREEN, 1);
  ui_set_game_files(library, 4);
  ui_show_home();
  open_your_games();
  expect_sort("A\xe2\x80\x93Z", "AIRPLANZ", "A-Z kept after leaving and returning");
  press(UI_KEY_GREEN, 5);
  expect_sort("By console", "Concentration Room", "By console after a full cycle");
  ui_set_sort_orders(2, 5);
  expect(ui_recordings_sort() == 2 && ui_games_sort() == 5, "sorts: saved orders load");
  expect_sort("Oldest first", "Thwaite", "Oldest first loaded from settings");
  ui_set_sort_orders(0, 0);
  ui_set_sort_handler(NULL);
  ui_set_game_files(library, 1);
  expect(!text_shown(lv_screen_active(), "Sort"), "your games sort: one game offers no Sort");
  press(UI_KEY_GREEN, 1);
  ui_set_game_files(NULL, 0);
  ui_set_games_menu(0);
  ui_show_home();
}

static void check_search_everywhere_typed(lv_display_t *display, const char *directory) {
  ui_show_home();
  ui_set_game_files(everywhere_files, 2);
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_TEXT, 1);
  expect(ui_search_showing(), "search everywhere: Text opens Search");
  fill_from_phone("wi", 0);
  show_search_samples(wifi_results, 3);
  capture(display, directory, "t06-search-everywhere-settings");
  expect(text_shown(lv_layer_top(), "Settings"), "search everywhere: a Settings heading");
  press(UI_KEY_GREEN, 1);
  press(UI_KEY_OK, 1);
  expect(!ui_search_showing(), "search everywhere: OK on a setting closes Search");
  expect_page_title("Wi-Fi");
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_TEXT, 1);
  fill_from_phone("thwaite", 0);
  show_search_samples(thwaite_results, 1);
  capture(display, directory, "t07-search-everywhere-games");
  expect(text_shown(lv_layer_top(), "Games"), "search everywhere: a Games heading");
  press(UI_KEY_GREEN, 1);
  expect(text_shown(lv_layer_top(), "Play"), "search everywhere: a game offers Play");
  press(UI_KEY_OK, 1);
  expect(!ui_search_showing() && ui_game_file_showing(),
    "search everywhere: OK on a game result plays it");
  press(UI_KEY_EXIT, 1);
  expect(!ui_game_playing(), "search everywhere: Exit quits the game");
  ui_set_game_files(NULL, 0);
  ui_show_home();
}

static void capture_password_from_phone(lv_display_t *display, const char *directory) {
  ui_show_home();
  ui_open_place(UI_PLACE_WIFI);
  set_wifi_samples(0);
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  struct ui_text_field field;
  ui_text_field_current(&field);
  expect(field.active && field.kind == UI_TEXT_PASSWORD, "text input: Wi-Fi is a password field");
  fill_from_phone("correct horse", 0);
  capture(display, directory, "t06-password-phone");
  speak_into_field(display, directory, "t06a-password-voice");
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_LISTENING, 10, 0, "", ""});
  ui_voice_show(&(struct ui_voice_view){UI_VOICE_NO_SPEECH, 0, 0, "", ""});
  expect(!ui_voice_busy() && text_shown(lv_screen_active(),
    "No words heard. Hold the mic and speak again"), "voice field: no speech shows in the box");
  ui_text_field_add_words("battery");
  expect(!strcmp(ui_keyboard_text(), "correct horse battery"),
    "text input: voice adds words to a password");
  capture(display, directory, "t07-password-voice");
  ui_keyboard_wipe();
  press(UI_KEY_BACK, 1);
  ui_show_home();
}

static void check_search_web_address(lv_display_t *display, const char *directory) {
  char saved[UI_TEXT];
  snprintf(saved, sizeof saved, "%s", ui_web_app_address());
  expect(text_shown(lv_layer_top(), saved), "web address: Search shows the address chip");
  ui_web_app_set_address("");
  settle(display);
  expect(!text_shown(lv_layer_top(), saved), "web address: no network shows no chip");
  capture(display, directory, "t01b-search-empty-no-network");
  ui_web_app_set_address("freetvbox-living-room-lounge.local");
  settle(display);
  expect(text_shown(lv_layer_top(), "freetvbox-living-room-lounge.local"),
    "web address: a changed address refreshes the chip");
  capture(display, directory, "t01c-search-empty-long-address");
  ui_web_app_set_address(saved);
  settle(display);
}

static int computer_answers;
static int computer_refusals;

static void note_computer_answer(int accepted) {
  if (accepted) computer_answers++;
  else computer_refusals++;
}

static void capture_pair_qr(lv_display_t *display, const char *directory) {
  ui_web_app_set_address("192.168.1.23");
  capture_pair(display, directory, "t08-pair-qr");
  ui_handle_key(UI_KEY_BACK);
  ui_web_app_set_address("");
  capture_pair(display, directory, "t09-pair-no-network");
  ui_handle_key(UI_KEY_BACK);
  ui_web_app_set_address("192.168.1.50");
  const int answers = computer_answers;
  const int refusals = computer_refusals;
  ui_pair_request_computer("731046", "192.168.1.31 (Sarah-MacBook-Air)");
  ui_pair_apply();
  capture(display, directory, "t09b-pair-computer");
  ui_handle_key(UI_KEY_BACK);
  ui_pair_set_confirm_handler(note_computer_answer);
  ui_pair_request_confirm("192.168.1.31 (Sarah-MacBook-Air)");
  ui_pair_apply();
  pass_key_guard();
  capture(display, directory, "t09ba-pair-computer-confirm");
  expect_text_box(lv_layer_top(), "192.168.1.31 (Sarah-MacBook-Air)");
  ui_handle_key(UI_KEY_OK);
  expect(computer_answers == answers + 1 && !ui_pair_showing(), "pair: OK adds the computer");
  ui_pair_request_confirm("192.168.1.31 (Sarah-MacBook-Air)");
  ui_pair_apply();
  pass_key_guard();
  ui_handle_key(UI_KEY_BACK);
  expect(computer_answers == answers + 1 && computer_refusals == refusals + 1,
    "pair: Back refuses the computer");
  capture_pair(display, directory, "t09c-pair-device-after-computer");
  ui_handle_key(UI_KEY_BACK);
}

static void capture_text_input(lv_display_t *display, const char *directory) {
  capture_search_page(display, directory);
  capture_password_from_phone(display, directory);
  capture_pair_qr(display, directory);
}

struct lit_row {
  int found;
  int y;
  char title[UI_LONG_TEXT];
};

struct paging_list {
  const char *name;
  void (*open_at_top)(void);
  void (*open_tab_row)(void);
  void (*open_rail)(void);
  int keyboard_above;
};

static int is_lit_row(lv_obj_t *object) {
  if (lv_obj_get_style_bg_opa(object, LV_PART_MAIN) < LV_OPA_COVER) return 0;
  const lv_color_t fill = lv_obj_get_style_bg_color(object, LV_PART_MAIN);
  if (lv_color_to_u32(fill) != lv_color_to_u32(lv_color_hex(COLOUR_PRIMARY))) return 0;
  return lv_obj_get_width(object) > ui_px(260) && lv_obj_get_height(object) < HEIGHT / 5;
}

static const char *first_label_text(lv_obj_t *object) {
  if (lv_obj_check_type(object, &lv_label_class)) return lv_label_get_text(object);
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    const char *text = first_label_text(lv_obj_get_child(object, i));
    if (text) return text;
  }
  return NULL;
}

static void find_lit_row(lv_obj_t *object, struct lit_row *row) {
  if (row->found || lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return;
  if (is_lit_row(object)) {
    lv_area_t area;
    lv_obj_get_coords(object, &area);
    const char *title = first_label_text(object);
    *row = (struct lit_row){.found = 1, .y = area.y1};
    snprintf(row->title, sizeof row->title, "%s", title ? title : "");
    return;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = count; i > 0; i--) find_lit_row(lv_obj_get_child(object, (int32_t)i - 1), row);
}

static struct lit_row lit_row_after(lv_display_t *display, enum ui_key key, int times) {
  press(key, times);
  settle(display);
  struct lit_row row = {0};
  find_lit_row(lv_layer_top(), &row);
  find_lit_row(lv_screen_active(), &row);
  return row;
}

static const char *paging_directory;

static void capture_paging(lv_display_t *display, const char *list, const char *step) {
  if (!paging_directory) return;
  char name[128];
  snprintf(name, sizeof name, "%s-%s", list, step);
  for (char *at = name; *at; at++) *at = *at == ' ' ? '-' : (char)tolower((unsigned char)*at);
  capture(display, paging_directory, name);
}

static int same_row(const struct lit_row *a, const struct lit_row *b) {
  return a->found && b->found && a->y == b->y && !strcmp(a->title, b->title);
}

static int paging_fails(int failed, const char *list, const char *what) {
  if (!failed) return 0;
  fprintf(stderr, "paging: %s: %s\n", list, what);
  return 1;
}

static void log_page(const char *list, const char *step, const struct lit_row *from,
  const struct lit_row *to) {
  printf("paging %s %s: \"%s\" y=%d -> \"%s\" y=%d\n", list, step, from->title, from->y,
    to->title, to->y);
}

static int check_page_keeps_slot(lv_display_t *display, const struct paging_list *list) {
  list->open_at_top();
  const struct lit_row first = lit_row_after(display, UI_KEY_NONE, 0);
  const struct lit_row third = lit_row_after(display, UI_KEY_DOWN, 2);
  capture_paging(display, list->name, "1-third-row");
  const struct lit_row paged = lit_row_after(display, UI_KEY_FAST_FORWARD, 1);
  capture_paging(display, list->name, "2-fast-forward");
  log_page(list->name, "Fast-forward", &third, &paged);
  const struct lit_row back = lit_row_after(display, UI_KEY_REWIND, 1);
  log_page(list->name, "Rewind", &paged, &back);
  const struct lit_row top = lit_row_after(display, UI_KEY_REWIND, 1);
  log_page(list->name, "Rewind on the first page", &back, &top);
  int failed = paging_fails(!first.found || !third.found, list->name, "no focused row");
  failed += paging_fails(paged.y != third.y || !strcmp(paged.title, third.title), list->name,
    "Fast-forward keeps the focus at the same place on the screen");
  failed += paging_fails(!same_row(&back, &third), list->name,
    "Rewind returns to the same row at the same place");
  failed += paging_fails(!same_row(&top, &first), list->name,
    "Rewind on the first page goes to the first row");
  return failed;
}

static int check_last_page(lv_display_t *display, const struct paging_list *list) {
  list->open_at_top();
  const struct lit_row last = lit_row_after(display, UI_KEY_FAST_FORWARD, 40);
  capture_paging(display, list->name, "3-last-page");
  const struct lit_row below = lit_row_after(display, UI_KEY_DOWN, 1);
  log_page(list->name, "Fast-forward to the end", &last, &below);
  int failed = paging_fails(same_row(&last, &below), list->name,
    "Down on the last row leaves the last row");
  list->open_at_top();
  lit_row_after(display, UI_KEY_FAST_FORWARD, 40);
  const struct lit_row stopped = lit_row_after(display, UI_KEY_FAST_FORWARD, 1);
  log_page(list->name, "Fast-forward past the end", &last, &stopped);
  failed += paging_fails(!same_row(&last, &stopped), list->name,
    "Fast-forward on the last page stays on the last row");
  return failed;
}

static int check_page_from(lv_display_t *display, const struct paging_list *list,
  void (*open_outside)(void), const char *where) {
  if (!open_outside) return 0;
  list->open_at_top();
  const struct lit_row first = lit_row_after(display, UI_KEY_NONE, 0);
  open_outside();
  const struct lit_row paged = lit_row_after(display, UI_KEY_FAST_FORWARD, 1);
  char step[64];
  snprintf(step, sizeof step, "4-fast-forward-from-%s", where);
  capture_paging(display, list->name, step);
  log_page(list->name, where, &first, &paged);
  char what[96];
  snprintf(what, sizeof what, "Fast-forward from the %s enters the list and pages", where);
  return paging_fails(!paged.found || paged.y != first.y || !strcmp(paged.title, first.title),
    list->name, what);
}

static struct lit_row lit_row_from(lv_display_t *display, const struct paging_list *list,
  void (*open_outside)(void), enum ui_key key, int times) {
  list->open_at_top();
  if (open_outside) open_outside();
  return lit_row_after(display, key, times);
}

static int channel_key_matches(lv_display_t *display, const struct paging_list *list,
  void (*open_outside)(void), int times, const char *what) {
  const struct lit_row by_forward = lit_row_from(display, list, open_outside,
    UI_KEY_FAST_FORWARD, times);
  const struct lit_row by_channel = lit_row_from(display, list, open_outside,
    UI_KEY_CHANNEL_DOWN, times);
  log_page(list->name, what, &by_forward, &by_channel);
  return paging_fails(!same_row(&by_forward, &by_channel), list->name, what);
}

static void open_third_row(void) {
  press(UI_KEY_DOWN, 2);
}

static int check_channel_up_matches_rewind(lv_display_t *display,
  const struct paging_list *list) {
  lit_row_from(display, list, open_third_row, UI_KEY_FAST_FORWARD, 1);
  const struct lit_row by_rewind = lit_row_after(display, UI_KEY_REWIND, 1);
  const struct lit_row top_by_rewind = lit_row_after(display, UI_KEY_REWIND, 1);
  lit_row_from(display, list, open_third_row, UI_KEY_CHANNEL_DOWN, 1);
  const struct lit_row by_channel = lit_row_after(display, UI_KEY_CHANNEL_UP, 1);
  const struct lit_row top_by_channel = lit_row_after(display, UI_KEY_CHANNEL_UP, 1);
  return paging_fails(!same_row(&by_rewind, &by_channel) ||
    !same_row(&top_by_rewind, &top_by_channel), list->name, "Ch+ pages up like Rewind");
}

static int check_channel_keys_page(lv_display_t *display, const struct paging_list *list) {
  lit_row_from(display, list, open_third_row, UI_KEY_FAST_FORWARD, 1);
  int failed = channel_key_matches(display, list, open_third_row, 1,
    "Ch- pages down like Fast-forward");
  failed += check_channel_up_matches_rewind(display, list);
  failed += channel_key_matches(display, list, NULL, 40,
    "Ch- on the last page goes to the last row like Fast-forward");
  if (list->open_tab_row) {
    failed += channel_key_matches(display, list, list->open_tab_row, 1,
      "Ch- from the tab row pages like Fast-forward");
  }
  if (list->open_rail) {
    failed += channel_key_matches(display, list, list->open_rail, 1,
      "Ch- from the menu pages like Fast-forward");
  }
  return failed;
}

static int check_page_animates(lv_display_t *display, const struct paging_list *list) {
  list->open_at_top();
  settle(display);
  press(UI_KEY_FAST_FORWARD, 1);
  for (int elapsed = 0; elapsed < 60; elapsed += 10) {
    fake_ms += 10;
    lv_timer_handler();
  }
  lv_refr_now(display);
  uint32_t moving = 2166136261u;
  for (int i = 0; i < WIDTH * HEIGHT; i++) moving = (moving ^ pixels[i]) * 16777619u;
  return paging_fails(moving == frame_hash(display), list->name, "a page scrolls like a step");
}

static void advance(int ms) {
  for (int elapsed = 0; elapsed < ms; elapsed += 10) {
    fake_ms += 10;
    lv_timer_handler();
  }
}

static int thumb_y(void) {
  lv_obj_t *track = ui_scroll_thumb_track();
  return track ? (int)lv_obj_get_style_y(lv_obj_get_child(track, 0), 0) : -1;
}

static void capture_thumb(lv_display_t *display, const struct paging_list *list,
  const char *step) {
  if (!paging_directory) return;
  char name[128];
  snprintf(name, sizeof name, "%s-thumb-%s", list->name, step);
  for (char *at = name; *at; at++) *at = *at == ' ' ? '-' : (char)tolower((unsigned char)*at);
  capture_after(display, paging_directory, name, 0);
}

static int check_thumb_on_page(lv_display_t *display, const struct paging_list *list) {
  list->open_at_top();
  settle(display);
  int failed = paging_fails(ui_scroll_thumb_shown(), list->name, "the thumb is hidden at rest");
  press(UI_KEY_FAST_FORWARD, 1);
  advance(40);
  const int early = thumb_y();
  capture_thumb(display, list, "1-fading-in");
  failed += paging_fails(!ui_scroll_thumb_shown(), list->name, "a page shows the thumb at once");
  advance(460);
  const int paged = thumb_y();
  capture_thumb(display, list, "2-after-page");
  failed += paging_fails(!ui_scroll_thumb_shown(), list->name, "the thumb stays after a page");
  failed += paging_fails(early <= 0 || early >= paged, list->name,
    "the thumb slides with the list from the first frame");
  for (int i = 0; i < 4; i++) {
    press(i % 2 ? UI_KEY_FAST_FORWARD : UI_KEY_REWIND, 1);
    advance(300);
    failed += paging_fails(!ui_scroll_thumb_shown(), list->name,
      "rapid pages keep the thumb visible");
  }
  advance(900);
  capture_thumb(display, list, "3-fading-out");
  advance(500);
  capture_thumb(display, list, "4-faded-out");
  failed += paging_fails(ui_scroll_thumb_shown(), list->name, "the thumb hides after an idle");
  return failed;
}

static int check_thumb_on_arrows(lv_display_t *display, const struct paging_list *list) {
  list->open_at_top();
  settle(display);
  press(UI_KEY_DOWN, 1);
  advance(40);
  int failed = paging_fails(ui_scroll_thumb_shown(), list->name,
    "an arrow inside the page leaves the thumb hidden");
  press(UI_KEY_DOWN, 12);
  advance(40);
  failed += paging_fails(!ui_scroll_thumb_shown(), list->name,
    "an arrow that scrolls the list shows the thumb");
  settle(display);
  return failed;
}

static int check_thumb_without_animation(lv_display_t *display, const struct paging_list *list) {
  ui_scroll_set_animated(0);
  list->open_at_top();
  settle(display);
  press(UI_KEY_FAST_FORWARD, 1);
  const int shown = ui_scroll_thumb_shown() &&
    lv_obj_get_style_opa(ui_scroll_thumb_track(), 0) == LV_OPA_COVER;
  advance(1100);
  const int hidden = !ui_scroll_thumb_shown();
  ui_scroll_set_animated(1);
  return paging_fails(!shown || !hidden, list->name,
    "with animation off the thumb shows and hides at once");
}

static int check_thumb(lv_display_t *display, const struct paging_list *list) {
  return check_thumb_on_page(display, list) + check_thumb_on_arrows(display, list) +
    check_thumb_without_animation(display, list);
}

static int check_sheet_wrap(lv_display_t *display, const char *directory) {
  open_recordings_at_top();
  press(UI_KEY_INFO, 1);
  const struct lit_row first = lit_row_after(display, UI_KEY_NONE, 0);
  const struct lit_row last = lit_row_after(display, UI_KEY_UP, 1);
  capture(display, directory, "07w-recording-options-wrap-last");
  const struct lit_row back = lit_row_after(display, UI_KEY_DOWN, 1);
  press(UI_KEY_BACK, 1);
  int failures = expect_wrap(first.found && last.found && strcmp(first.title, last.title),
    "Recording options: Up on the first choice goes to the last");
  failures += expect_wrap(same_row(&first, &back),
    "Recording options: Down on the last choice goes to the first");
  return failures;
}

static void check_right_in_settings(void) {
  go_to_rail(RAIL_SETTINGS);
  press(UI_KEY_RIGHT, 1);
  settings_to_first_row();
  press(UI_KEY_RIGHT, 1);
  expect(heading_shown(lv_screen_active(), "System"), "Right: a Settings group row opens the group");
  focus_settings_row(ROW_CLOCK);
  press(UI_KEY_RIGHT, 1);
  expect(heading_shown(lv_screen_active(), "Clock"), "Right: a Settings row opens its page");
  const int row = ui_settings_row();
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  expect(heading_shown(lv_screen_active(), "Clock") && ui_settings_row() != row,
    "Right: a Settings choice row does nothing");
  press(UI_KEY_BACK, 1);
  focus_settings_row(ROW_STATUS);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_UP, ui_status_row());
  press(UI_KEY_RIGHT, 1);
  expect(ui_status_detail_open(), "Right: a Status row opens its details");
  press(UI_KEY_BACK, 1);
  ui_show_home();
}

static void add_deleted(const char *title, const char *subtitle, const char *channel,
  int age_seconds, int duration_seconds, int deleted_days_ago, int64_t size_bytes) {
  add_recording(title, subtitle, channel, age_seconds, duration_seconds, 0, 0);
  struct ui_recording *added = &sample_recordings[--sample_recording_count];
  added->deleted_at = SAMPLE_NOW - deleted_days_ago * DAY - HOUR;
  added->size_bytes = size_bytes;
  snprintf(added->uuid, sizeof added->uuid, "deleted%02d", sample_deleted_count);
  sample_deleted[sample_deleted_count++] = *added;
}

static void load_sample_deleted(void) {
  load_sample_recordings();
  add_deleted("The Traitors", "Episode 1", "10 HD", 13 * DAY, 4800, 2, 1300000000);
  add_deleted("Gogglebox Australia", "Episode 7 of Season 23", "10 HD", 8 * DAY, 4560, 0,
    2100000000);
  add_deleted("Vera", "", "ABC TV", 10 * DAY, 5400, 6, 1900000000);
  add_deleted("Hard Quiz", "", "ABC TV", DAY, 1800, 0, 900000000);
  ui_set_deleted_recordings(sample_deleted, sample_deleted_count);
}

static void open_deleted_tab(void) {
  open_recordings_at_top();
  press(UI_KEY_UP, 1);
  press(UI_KEY_RIGHT, 2);
}

static void capture_deleted(lv_display_t *display, const char *directory) {
  load_sample_deleted();
  open_recordings_at_top();
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "80a-recordings-deleted-tab");
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_RED, 1);
  expect(text_shown(lv_screen_active(), "Move to Deleted?"), "deleted: Red asks first");
  capture(display, directory, "80b-move-to-deleted-confirm");
  press(UI_KEY_OK, 1);
  expect(sample_deleted_count == 4, "deleted: Red then OK moves nothing");
  press(UI_KEY_RED, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(sample_deleted_count == 5, "deleted: the confirm moves the recording");
  expect(text_shown(lv_screen_active(), "Deleted  5"), "deleted: the tab counts it");
  capture(display, directory, "80c-after-move-to-deleted");
  load_sample_deleted();
  open_deleted_tab();
  expect(ui_recordings_on_deleted(), "deleted: Right reaches the tab");
  capture(display, directory, "80d-deleted-tab-focused");
  capture_help(display, directory, "80dh-help-deleted");
  press(UI_KEY_RED, 1);
  expect(text_shown(lv_screen_active(), "Empty Deleted?"), "deleted: Red on the tab empties");
  capture(display, directory, "80e-empty-deleted-confirm");
  press(UI_KEY_OK, 1);
  expect(sample_deleted_count == 4, "deleted: Cancel has the focus on Empty Deleted");
  press(UI_KEY_INFO, 1);
  capture(display, directory, "80f-deleted-tab-info");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "80g-deleted-row-focused");
  press(UI_KEY_INFO, 1);
  capture(display, directory, "80h-deleted-recording-info");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_OK, 1);
  expect(ui_recordings_choices_open() && !ui_watching(), "deleted: OK on a row opens its choices");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_RED, 1);
  expect(text_shown(lv_screen_active(), "Delete now?"), "deleted: Red on a row deletes that row");
  capture(display, directory, "80i-delete-now-confirm");
  press(UI_KEY_OK, 1);
  expect(sample_deleted_count == 4, "deleted: Cancel has the focus on Delete now");
  press(UI_KEY_RED, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(sample_deleted_count == 3 && !strcmp(sample_deleted[1].title, "Vera"),
    "deleted: Delete now removes the focused row only");
  const int before = sample_recording_count;
  press(UI_KEY_GREEN, 1);
  expect(sample_deleted_count == 2 && sample_recording_count == before + 1,
    "deleted: Green on a row restores that row only");
  expect(!strcmp(sample_recordings[before].title, "Hard Quiz"), "deleted: and it is the right one");
  press(UI_KEY_YELLOW, 1);
  press(UI_KEY_TEXT, 1);
  expect(ui_recordings_on_deleted() && !ui_search_showing(), "deleted: Yellow and Text do nothing");
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_GREEN, 1);
  press(UI_KEY_RED, 1);
  expect(sample_deleted_count == 2 && !ui_recordings_choices_open(),
    "deleted: the colour keys do nothing from the menu");
  load_sample_deleted();
  open_recordings_at_top();
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_UP, 2);
  press(UI_KEY_RIGHT, 2);
  press(UI_KEY_GREEN, 1);
  expect(sample_deleted_count == 0 && !ui_recordings_on_deleted(),
    "deleted: Green on the tab restores all and the tab goes");
  expect(!text_shown(lv_screen_active(), "Deleted  0"), "deleted: an empty tab is hidden");
  capture(display, directory, "80j-after-restore-all");
  load_sample_deleted();
  open_deleted_tab();
  press(UI_KEY_RED, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(sample_deleted_count == 0 && !ui_recordings_on_deleted(), "deleted: Empty Deleted empties");
  load_sample_recordings();
  ui_recordings_set_keep_deleted(0);
  open_recordings_at_top();
  press(UI_KEY_DOWN, 4);
  press(UI_KEY_RED, 1);
  capture(display, directory, "80k-delete-confirm-keep-off");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_UP, 3);
  press(UI_KEY_INFO, 1);
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "80l-folder-delete-confirm-keep-off");
  press(UI_KEY_BACK, 1);
  ui_recordings_set_keep_deleted(1);
  load_sample_recordings();
  ui_show_home();
}

static void set_played(const char *title, const char *subtitle, int hours_ago) {
  for (int i = 0; i < sample_recording_count; i++) {
    struct ui_recording *recording = &sample_recordings[i];
    if (strcmp(recording->title, title) || strcmp(recording->subtitle, subtitle)) continue;
    recording->played_at = SAMPLE_NOW - hours_ago * HOUR;
  }
}

static struct ui_recording *damage(const char *title) {
  struct ui_recording *recording = &sample_recordings[up_next_index(title, "")];
  recording->damaged = 1;
  return recording;
}

static void check_no_overlap(lv_obj_t *object) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return;
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) check_no_overlap(lv_obj_get_child(object, i));
  lv_obj_t *word = NULL;
  for (uint32_t i = 0; i < count; i++) {
    lv_obj_t *child = lv_obj_get_child(object, i);
    const int label = lv_obj_check_type(child, &lv_label_class);
    if (label && !strcmp(lv_label_get_text(child), "Damaged")) word = child;
  }
  if (!word || lv_obj_has_flag(word, LV_OBJ_FLAG_HIDDEN)) return;
  lv_area_t mark;
  lv_obj_get_coords(word, &mark);
  mark.x1 -= ui_px(24);
  for (uint32_t i = 0; i < count; i++) {
    lv_obj_t *child = lv_obj_get_child(object, i);
    if (child == word || !lv_obj_check_type(child, &lv_label_class)) continue;
    if (lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN) || !lv_label_get_text(child)[0]) continue;
    lv_area_t text;
    lv_obj_get_coords(child, &text);
    const int middle = (text.y1 + text.y2) / 2;
    const int same_line = middle > mark.y1 && middle < mark.y2;
    if (!same_line || lv_obj_get_style_text_align(child, 0) == LV_TEXT_ALIGN_RIGHT) continue;
    expect(text.x2 < mark.x1 || text.x1 > mark.x2, "damaged: the mark is clear of the other text");
  }
}

static void load_longest_damaged(void) {
  static const char *const long_title =
    "Dr. Strangelove or: How I Learned to Stop Worrying and Love the Bomb";
  static const char *const long_episode =
    "The Adventure of the Christmas Pudding and Other Stories";
  sample_recording_count = 0;
  for (int i = 0; i < 5; i++) {
    const int length = 10 * HOUR + 45 * 60;
    char title[UI_LONG_TEXT];
    snprintf(title, sizeof title, "%s%.*s", long_title, i, "    ");
    add_recording(title, long_episode, "ABC TV", (11 + i) * DAY, length, i == 2 || i == 3 ? 60 : 0,
      i == 1);
    struct ui_recording *recording = &sample_recordings[i];
    recording->damaged = 1;
    recording->pinned = i == 2 || i == 3;
    recording->protected = i == 2 || i == 3;
  }
  sample_recordings[3].rating = UI_RATING_MA15;
  sample_recordings[4].recording_now = 1;
  ui_set_recordings(sample_recordings, sample_recording_count);
}

static void capture_damaged_rows(lv_display_t *display, const char *directory) {
  load_sample_recordings();
  damage("Australian Story");
  damage("Muriel's Wedding");
  damage("The Dish")->pinned = 1;
  ui_set_recordings(sample_recordings, sample_recording_count);
  open_recordings_at_top();
  capture(display, directory, "87a-damaged-rows");
  check_no_overlap(lv_screen_active());
  press(UI_KEY_DOWN, 4);
  capture(display, directory, "87b-damaged-row-focused");
  load_longest_damaged();
  open_recordings_at_top();
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "87c-damaged-longest");
  check_no_overlap(lv_screen_active());
}

static void capture_damaged_info(lv_display_t *display, const char *directory) {
  const int64_t later = SAMPLE_NOW + 3 * DAY + HOUR;
  load_sample_recordings();
  struct ui_recording *story = damage("Australian Story");
  struct ui_recording *wedding = damage("Muriel's Wedding");
  ui_set_recordings(sample_recordings, sample_recording_count);
  const int searches = next_airing_searches;
  open_recordings_at_top();
  press(UI_KEY_INFO, 1);
  expect(next_airing_searches == searches, "damaged: Info on another row searches nothing");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, 4);
  press(UI_KEY_INFO, 1);
  expect(next_airing_searches == searches + 1, "damaged: Info looks for the next airing");
  capture(display, directory, "87d-damaged-info-no-airing");
  press(UI_KEY_DOWN, 1);
  ui_set_next_airing("another", later);
  expect(!text_starts_shown(lv_screen_active(), "Record the next airing"),
    "damaged: another recording's airing adds no row");
  ui_set_next_airing(story->uuid, later);
  const struct lit_row kept = lit_row_after(display, UI_KEY_NONE, 0);
  expect(!strcmp(kept.title, "Mark as watched"), "damaged: the new row leaves the focus alone");
  press(UI_KEY_UP, 2);
  capture(display, directory, "87e-damaged-info");
  const struct lit_row next = lit_row_after(display, UI_KEY_DOWN, 1);
  expect(!strncmp(next.title, "Record the next airing, ", 24), "damaged: it is the second row");
  printf("damaged row text: %s\n", next.title);
  press(UI_KEY_OK, 1);
  expect(next_airing_recorded == up_next_index("Australian Story", ""), "damaged: OK records it");
  expect(!ui_recordings_choices_open(), "damaged: and closes the sheet");
  open_recordings_at_top();
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_INFO, 1);
  ui_set_next_airing(wedding->uuid, later);
  capture(display, directory, "87f-damaged-info-seven-rows");
  const struct lit_row third = lit_row_after(display, UI_KEY_DOWN, 2);
  expect(!strncmp(third.title, "Record the next airing, ", 24), "damaged: after both play rows");
  const struct lit_row last = lit_row_after(display, UI_KEY_DOWN, 4);
  expect(!strcmp(last.title, "Delete"), "damaged: the sheet scrolls to its seventh row");
  capture(display, directory, "87g-damaged-info-scrolled");
  const struct lit_row first = lit_row_after(display, UI_KEY_DOWN, 1);
  expect(!strncmp(first.title, "Continue from", 13), "damaged: Down goes round to the first row");
  press(UI_KEY_BACK, 1);
  load_sample_recordings();
  ui_show_home();
}

static void capture_damaged(lv_display_t *display, const char *directory) {
  capture_damaged_rows(display, directory);
  capture_damaged_info(display, directory);
}

static void capture_pins(lv_display_t *display, const char *directory) {
  load_sample_deleted();
  open_recordings_at_top();
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_INFO, 1);
  press(UI_KEY_DOWN, 3);
  capture(display, directory, "81b-recording-info-pin");
  press(UI_KEY_OK, 1);
  const struct lit_row pinned = lit_row_after(display, UI_KEY_NONE, 0);
  expect(!strcmp(pinned.title, "Muriel's Wedding"), "pin: the focus follows the pinned row");
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_INFO, 1);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "81c-folder-info-play-all");
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "81a-pinned-rows");
  press(UI_KEY_GREEN, 2);
  const struct lit_row still_first = lit_row_after(display, UI_KEY_DOWN, 1);
  expect(!strcmp(still_first.title, "Muriel's Wedding"), "pin: pinned rows lead every sort order");
  press(UI_KEY_INFO, 1);
  expect(text_shown(lv_screen_active(), "Unpin"), "pin: a pinned row offers Unpin");
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  expect(!sample_recordings[up_next_index("Muriel's Wedding", "")].pinned, "pin: Unpin unpins");
  load_sample_deleted();
  set_played("Muriel's Wedding", "", 1);
  set_played("The Traitors", "Episode 2 of Season 3", 20);
  set_played("Gogglebox Australia", "Episode 7 of Season 23", 30);
  set_played("Paddington 2", "", 50);
  ui_set_recordings(sample_recordings, sample_recording_count);
  open_recordings_at_top();
  press(UI_KEY_GREEN, 1);
  expect(ui_recordings_sort() == SORT_ORDERS - 1, "sort: Last watched is the fourth order");
  capture(display, directory, "81d-last-watched-sort");
  press(UI_KEY_GREEN, 1);
  expect(ui_recordings_sort() == 0, "sort: and Newest first follows it");
  load_sample_recordings();
  ui_show_home();
}

static void end_of_episode(void) {
  const int length = sample_recordings[started_recording].duration_seconds;
  ui_player_set_progress(length - 100, length);
  ui_player_set_progress(length - 1, length);
  pass_key_guard();
}

static void check_play_all(void) {
  load_sample_recordings();
  ui_set_play_next_episode(0);
  open_recordings_at_top();
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_INFO, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(started_recording == up_next_index("Gogglebox Australia", "Episode 3 of Season 23"),
    "play all: starts at the oldest unwatched episode");
  end_of_episode();
  expect(ui_up_next_counting(), "play all: goes on with the next episode setting off");
  press(UI_KEY_OK, 1);
  expect(started_recording == up_next_index("Gogglebox Australia", "Episode 7 of Season 23") &&
    started_action == UI_RECORDING_CONTINUE, "play all: resumes a part-watched episode");
  end_of_episode();
  expect(ui_up_next_counting(), "play all: still goes on after a key press");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_STOP, 1);
  ui_watch_recording(up_next_index("The Traitors", "Episode 3 of Season 3"), UI_RECORDING_PLAY);
  end_of_episode();
  expect(ui_up_next_showing() && !ui_up_next_counting(),
    "play all: ends when another recording is chosen");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_STOP, 1);
  ui_set_play_next_episode(1);
  load_sample_recordings();
  ui_show_home();
}

static void check_right_in_recordings(lv_display_t *display) {
  open_recordings_at_top();
  const struct lit_row recording = lit_row_after(display, UI_KEY_NONE, 0);
  const struct lit_row after_right = lit_row_after(display, UI_KEY_RIGHT, 1);
  expect(same_row(&recording, &after_right) && !ui_recordings_choices_open(),
    "Right: a recording row does nothing");
  press(UI_KEY_INFO, 1);
  expect(ui_recordings_choices_open(), "Info: a recording row opens its choices");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  expect(ui_recordings_in_folder(), "Right: a folder row opens the folder");
  press(UI_KEY_BACK, 1);
  ui_show_home();
}

static void check_right_in_games(void) {
  ui_set_games_menu(1);
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  games_to_first_row();
  press(UI_KEY_RIGHT, 1);
  expect(ui_game_playing(), "Right: a Freetvbox game row starts the game");
  press(UI_KEY_EXIT, 1);
  ui_set_games_menu(0);
  ui_show_home();
}

static const struct ui_voice_result channel_results[] = {
  {"ABC Kids", "On now", 0, -1, 2, PROGRAMME_RESULT},
  {"Bluey", "Saturday 9:00am", 0, 0, 0, PROGRAMME_RESULT},
};

static void check_right_in_voice_results(void) {
  ui_voice_show_results("bluey", channel_results, 2);
  press(UI_KEY_RIGHT, 1);
  expect(ui_voice_showing_results(), "Right: a channel result does nothing");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  expect(ui_voice_showing_results(), "Right: a recording result does nothing");
  ui_voice_hide();
  ui_voice_show_results("wifi", wifi_results, 3);
  press(UI_KEY_RIGHT, 1);
  expect(!ui_voice_showing_results() && heading_shown(lv_screen_active(), "Wi-Fi"),
    "Right: a result that opens a page opens it");
  ui_show_home();
}

static void check_right_and_info(lv_display_t *display) {
  check_right_in_settings();
  check_right_in_recordings(display);
  check_right_in_games();
  check_right_in_voice_results();
}

static int check_wrap_to_first(lv_display_t *display, const struct paging_list *list) {
  list->open_at_top();
  const struct lit_row first = lit_row_after(display, UI_KEY_NONE, 0);
  lit_row_after(display, UI_KEY_FAST_FORWARD, 40);
  const struct lit_row wrapped = lit_row_after(display, UI_KEY_DOWN, 1);
  capture_paging(display, list->name, "5-wrap-to-first");
  log_page(list->name, "Down on the last row", &first, &wrapped);
  return paging_fails(!same_row(&first, &wrapped), list->name,
    "Down on the last row goes to the first row");
}

static int check_wrap_to_last(lv_display_t *display, const struct paging_list *list) {
  if (list->keyboard_above) return 0;
  list->open_at_top();
  const struct lit_row last = lit_row_after(display, UI_KEY_FAST_FORWARD, 40);
  const int last_thumb = thumb_y();
  list->open_at_top();
  if (list->open_tab_row) list->open_tab_row();
  const struct lit_row wrapped = lit_row_after(display, UI_KEY_UP, 1);
  capture_paging(display, list->name, "6-wrap-to-last");
  log_page(list->name, list->open_tab_row ? "Up on the tabs" : "Up on the first row", &last,
    &wrapped);
  const char *what = list->open_tab_row ? "Up on the tabs goes to the last row"
    : "Up on the first row goes to the last row";
  int failed = paging_fails(!same_row(&last, &wrapped), list->name, what);
  failed += paging_fails(thumb_y() != last_thumb, list->name,
    "the scroll bar follows a wrap to the last row");
  return failed;
}

static int check_paging_list(lv_display_t *display, const struct paging_list *list) {
  ui_scroll_set_animated(1);
  return check_wrap_to_first(display, list) + check_wrap_to_last(display, list) +
    check_page_keeps_slot(display, list) + check_last_page(display, list) +
    check_page_from(display, list, list->open_tab_row, "tab row") +
    check_page_from(display, list, list->open_rail, "menu") + check_page_animates(display, list) +
    check_thumb(display, list) + check_channel_keys_page(display, list);
}

#define PAGING_ROWS 22

static void reset_paging_view(void) {
  if (ui_search_showing()) ui_search_hide();
  ui_voice_hide();
  ui_show_home();
}

static void load_paging_channels(void) {
  static struct ui_channel channels[PAGING_ROWS];
  for (int i = 0; i < PAGING_ROWS; i++) {
    channels[i] = (struct ui_channel){.number = 40 + i, .definition = UI_DEFINITION_SD};
    snprintf(channels[i].name, sizeof channels[i].name, "Channel %d", 40 + i);
    snprintf(channels[i].now, sizeof channels[i].now, "Now: Programme %d", i + 1);
  }
  ui_set_channels(channels, PAGING_ROWS);
}

static void load_paging_recordings(void) {
  for (int i = 0; sample_recording_count < SAMPLE_RECORDINGS; i++) {
    char title[UI_TEXT];
    snprintf(title, sizeof title, "Film %02d", i + 1);
    add_recording(title, "", "SBS HD", 60 * DAY + i * HOUR, 5400, 0, 0);
  }
  ui_set_recordings(sample_recordings, sample_recording_count);
  for (int i = 0; i < PAGING_ROWS; i++) {
    char title[UI_TEXT];
    snprintf(title, sizeof title, "Documentary %02d", i + 1);
    add_scheduled("", title, "", "SBS HD", 20 * DAY + i * HOUR, HOUR);
  }
  publish_schedule();
}

static void load_paging_games(void) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  static struct ui_game_file library[PAGING_ROWS];
  fill_library(library, PAGING_ROWS);
  ui_set_games_menu(1);
  ui_set_game_files(library, PAGING_ROWS);
}

static void load_paging_networks(void) {
  static struct ui_wifi_network networks[PAGING_ROWS];
  for (int i = 0; i < PAGING_ROWS; i++) {
    networks[i] = (struct ui_wifi_network){.band = "5GHz", .bars = 4 - i % 4, .secured = 1};
    snprintf(networks[i].ssid, sizeof networks[i].ssid, "Network %02d", i + 1);
  }
  ui_set_wifi_networks(networks, PAGING_ROWS, 0);
}

static void open_live_at_top(void) {
  reset_paging_view();
  open_live_list_at_top();
}

static void open_live_rail(void) {
  go_to_rail(RAIL_LIVE);
}

static void open_recordings_list(void) {
  reset_paging_view();
  open_recordings_at_top();
}

static void open_scheduled_list(void) {
  reset_paging_view();
  open_scheduled_at_top();
}

static void open_tab_row_above(void) {
  press(UI_KEY_UP, 1);
}

static void open_recordings_rail(void) {
  go_to_rail(RAIL_RECORDINGS);
}

static void open_games_rail(void) {
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
}

static void open_paging_games(void) {
  reset_paging_view();
  load_paging_games();
  open_games_rail();
  press(UI_KEY_RIGHT, 1);
  games_to_first_row();
  press(UI_KEY_UP, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 1);
}

static void open_paging_wifi(void) {
  reset_paging_view();
  open_settings_group(SETTINGS_NETWORK);
  open_settings_row(ROW_WIFI, "Wi-Fi");
  load_paging_networks();
}

static void open_paging_favourites(void) {
  reset_paging_view();
  open_settings_group(SETTINGS_CHANNELS);
  open_settings_row(ROW_FAVOURITES, "Favourite channels");
  settings_to_first_row();
}

static void open_paging_search(void) {
  reset_paging_view();
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_TEXT, 1);
  fill_from_phone("bluey", 0);
  struct ui_voice_result many[UI_VOICE_RESULT_LIMIT];
  for (int i = 0; i < UI_VOICE_RESULT_LIMIT; i++) {
    const int recording = i >= 8;
    many[i] = (struct ui_voice_result){.recording = recording ? i - 8 : -1,
      .event_id = recording ? 0 : 3000 + i};
    snprintf(many[i].title, sizeof many[i].title, "Bluey %d", i + 1);
    snprintf(many[i].detail, sizeof many[i].detail, "%s",
      recording ? "Recorded Tuesday" : "Saturday 9:00am");
  }
  show_search_samples(many, UI_VOICE_RESULT_LIMIT);
  press(UI_KEY_GREEN, 1);
}

static void open_paging_voice(void) {
  reset_paging_view();
  show_many_voice_results();
}

static int check_thumb_short_lists(lv_display_t *display) {
  static struct ui_channel few[3];
  for (int i = 0; i < 3; i++) {
    few[i] = (struct ui_channel){.number = 70 + i, .definition = UI_DEFINITION_SD};
    snprintf(few[i].name, sizeof few[i].name, "Channel %d", 70 + i);
  }
  ui_set_channels(few, 3);
  open_live_at_top();
  settle(display);
  press(UI_KEY_FAST_FORWARD, 1);
  press(UI_KEY_DOWN, 3);
  advance(40);
  int failed = paging_fails(ui_scroll_thumb_shown(), "Live TV", "a short list has no thumb");
  load_paging_channels();
  return failed;
}

static int guide_thumb_beside_rows(void) {
  lv_area_t area;
  lv_obj_get_coords(ui_scroll_thumb_track(), &area);
  return area.x1 >= CONTENT_X + CONTENT_WIDTH && area.x2 < SCREEN_WIDTH;
}

static int check_guide_thumb_on_time_keys(lv_display_t *display) {
  open_guide_at_top();
  settle(display);
  int failed = paging_fails(ui_scroll_thumb_shown(), "Guide", "the thumb is hidden at rest");
  press(UI_KEY_RIGHT, 3);
  advance(40);
  failed += paging_fails(ui_scroll_thumb_shown(), "Guide", "moving through time hides the thumb");
  press(UI_KEY_FAST_FORWARD, 1);
  advance(40);
  failed += paging_fails(ui_scroll_thumb_shown(), "Guide", "a day jump hides the thumb");
  press(UI_KEY_REWIND, 1);
  return failed;
}

static int check_guide_thumb_on_rows(lv_display_t *display) {
  open_guide_at_top();
  settle(display);
  press(UI_KEY_CHANNEL_DOWN, 1);
  advance(100);
  if (paging_directory) capture_after(display, paging_directory, "guide-thumb-mid-scroll", 0);
  int failed = paging_fails(!ui_scroll_thumb_shown(), "Guide", "Ch- shows the thumb");
  failed += paging_fails(!guide_thumb_beside_rows(), "Guide",
    "the thumb sits right of the rows, clear of the programmes");
  advance(1600);
  failed += paging_fails(ui_scroll_thumb_shown(), "Guide", "the thumb hides after an idle");
  open_guide_at_top();
  settle(display);
  press(UI_KEY_DOWN, 5);
  advance(40);
  failed += paging_fails(ui_scroll_thumb_shown(), "Guide",
    "an arrow inside the page leaves the thumb hidden");
  press(UI_KEY_DOWN, 1);
  advance(40);
  failed += paging_fails(!ui_scroll_thumb_shown(), "Guide",
    "an arrow that scrolls the rows shows the thumb");
  return failed;
}

static int check_guide_thumb(lv_display_t *display) {
  reset_paging_view();
  const int failed = check_guide_thumb_on_time_keys(display) +
    check_guide_thumb_on_rows(display);
  press(UI_KEY_GUIDE, 1);
  settle(display);
  return failed;
}

static lv_obj_t *find_label_ending(lv_obj_t *object, const char *ending) {
  if (lv_obj_check_type(object, &lv_label_class)) {
    const char *text = lv_label_get_text(object);
    const size_t length = strlen(text);
    const size_t tail = strlen(ending);
    if (length >= tail && !strcmp(text + length - tail, ending)) return object;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    lv_obj_t *found = find_label_ending(lv_obj_get_child(object, i), ending);
    if (found) return found;
  }
  return NULL;
}

static int text_middle(lv_obj_t *label) {
  lv_area_t area;
  lv_obj_get_coords(label, &area);
  return (area.y1 + area.y2) / 2;
}

static int check_disk_label_in_hint_row(lv_display_t *display) {
  open_recordings_list();
  settle(display);
  lv_obj_t *disk = find_label_ending(lv_screen_active(), "GB free");
  lv_obj_t *page = disk ? find_label(lv_obj_get_parent(disk), "Page") : NULL;
  if (!disk || !page) return paging_fails(1, "Recordings", "the GB free label and Page hint show");
  const int same_font = lv_obj_get_style_text_font(disk, 0) == lv_obj_get_style_text_font(page, 0);
  const int same_colour = lv_color_eq(lv_obj_get_style_text_color(disk, 0),
    lv_obj_get_style_text_color(page, 0));
  const int same_line = abs(text_middle(disk) - text_middle(page)) <= 1;
  return paging_fails(!same_font || !same_colour || !same_line, "Recordings",
    "the GB free label shares the hint font, colour and line");
}

static int key_is(const char *label) {
  return !strcmp(ui_keyboard_focused_label(), label);
}

static void check_plain_keyboard_moves(void) {
  reset_paging_view();
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_TEXT, 1);
  press(UI_KEY_DOWN, 3);
  expect(key_is("Shift"), "keyboard: Down from the bottom letters reaches Shift");
  press(UI_KEY_RIGHT, 3);
  expect(key_is("Delete"), "keyboard: three Rights from Shift reach Delete");
  press(UI_KEY_RIGHT, 1);
  const int done_after_delete = !key_is("Show") && !key_is("Delete") && !key_is("Shift");
  expect(done_after_delete, "keyboard: one Right from Delete reaches the Done key with no Show key");
  press(UI_KEY_RIGHT, 1);
  expect(key_is("Shift"), "keyboard: Right on the last key wraps to Shift");
  press(UI_KEY_LEFT, 1);
  expect(done_after_delete && !key_is("Shift") && !key_is("Delete"),
    "keyboard: Left on Shift wraps to the Done key");
  press(UI_KEY_DOWN, 1);
  expect(key_is("0"), "keyboard: Down on the Done key goes to the top row above it");
  press(UI_KEY_UP, 1);
  expect(!key_is("0") && !key_is("Delete") && !key_is("Shift"),
    "keyboard: Up on the top row goes back to the Done key");
  press(UI_KEY_LEFT, 3);
  press(UI_KEY_OK, 1);
  press(UI_KEY_RIGHT, 3);
  press(UI_KEY_UP, 1);
  expect(key_is("~"), "keyboard: Up from Done onto the short symbols row stays on its last key");
  press(UI_KEY_DOWN, 2);
  expect(key_is("0"), "keyboard: Down through the action row wraps to the top row");
  press(UI_KEY_LEFT, 9);
  press(UI_KEY_UP, 1);
  expect(key_is("Shift"), "keyboard: Up on the top-left key goes to Shift");
  press(UI_KEY_BACK, 1);
  reset_paging_view();
}

static void check_secret_keyboard_moves(void) {
  open_paging_wifi();
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_RIGHT, 4);
  expect(key_is("Show"), "keyboard: a password keyboard keeps the Show key after Delete");
  press(UI_KEY_BACK, 1);
  ui_show_home();
}

static void ignore_pin(int passed) {
  (void)passed;
}

static void check_pin_pad_wrap(void) {
  ui_pin_open(UI_PIN_CHOOSE, ignore_pin);
  press(UI_KEY_LEFT, 1);
  expect(ui_pin_focused_key() == 9, "PIN pad: Left on 1 wraps to 0");
  press(UI_KEY_RIGHT, 1);
  expect(ui_pin_focused_key() == 0, "PIN pad: Right on 0 wraps to 1");
  ui_pin_cancel();
}

static void check_keyboard_moves(void) {
  check_plain_keyboard_moves();
  check_secret_keyboard_moves();
  check_pin_pad_wrap();
  set_wifi_samples(0);
}

static int bar_fails(int failed, const char *what) {
  if (!failed) return 0;
  fprintf(stderr, "FAIL scroll bars always shown: %s\n", what);
  return 1;
}

static int bar_at_rest(lv_display_t *display) {
  settle(display);
  advance(1600);
  return ui_scroll_thumb_shown();
}

static int check_always_shown_lists(lv_display_t *display) {
  open_live_at_top();
  int failed = bar_fails(!bar_at_rest(display), "a long Live TV list shows the bar at rest");
  capture_paging(display, "always-shown", "1-live-tv-at-rest");
  open_recordings_list();
  failed += bar_fails(!bar_at_rest(display), "a long Recordings list shows the bar at rest");
  press(UI_KEY_INFO, 1);
  failed += bar_fails(bar_at_rest(display), "a sheet over the list hides the bar");
  capture_paging(display, "always-shown", "4-sheet-over-list");
  press(UI_KEY_BACK, 1);
  failed += bar_fails(!bar_at_rest(display), "closing the sheet shows the bar again");
  open_paging_wifi();
  failed += bar_fails(!bar_at_rest(display), "a long Wi-Fi list shows the bar at rest");
  focus_settings_group(SETTINGS_SYSTEM);
  press(UI_KEY_OK, 1);
  focus_settings_row(ROW_CLOCK);
  press(UI_KEY_OK, 1);
  failed += bar_fails(bar_at_rest(display), "a page that fits shows no bar");
  press(UI_KEY_BACK, 1);
  return failed;
}

static void load_three_channels(void) {
  static struct ui_channel few[3];
  for (int i = 0; i < 3; i++) {
    few[i] = (struct ui_channel){.number = 70 + i, .definition = UI_DEFINITION_SD};
    snprintf(few[i].name, sizeof few[i].name, "Channel %d", 70 + i);
  }
  ui_set_channels(few, 3);
}

static int check_always_shown_list_shrinks(lv_display_t *display) {
  open_live_at_top();
  bar_at_rest(display);
  load_three_channels();
  int failed = bar_fails(bar_at_rest(display), "a list that shrinks to fit drops the bar");
  open_live_at_top();
  failed += bar_fails(bar_at_rest(display), "a short list shows no bar");
  load_paging_channels();
  failed += bar_fails(!bar_at_rest(display), "a list that grows past the screen gets the bar");
  return failed;
}

static int check_always_shown_leaves_no_bar(lv_display_t *display) {
  load_three_channels();
  open_paging_voice();
  int failed = bar_fails(!bar_at_rest(display), "long voice results show the bar at rest");
  press(UI_KEY_BACK, 1);
  failed += bar_fails(bar_at_rest(display), "closing voice results leaves no bar behind");
  open_paging_games();
  failed += bar_fails(!bar_at_rest(display), "a long Your games list shows the bar at rest");
  press(UI_KEY_OK, 1);
  failed += bar_fails(bar_at_rest(display), "a game started from a long list shows no bar");
  capture_paging(display, "always-shown", "2-game-started");
  press(UI_KEY_EXIT, 1);
  ui_set_game_files(NULL, 0);
  ui_set_games_menu(0);
  load_paging_channels();
  return failed;
}

static int check_scroll_bar_setting_page(lv_display_t *display) {
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  focus_settings_row(ROW_SCROLL_BARS);
  int failed = bar_fails(!text_shown(lv_screen_active(), "Always"),
    "the Scroll bars row reads Always");
  press(UI_KEY_OK, 1);
  expect_page_title("Scroll bars");
  capture_paging(display, "always-shown", "3-setting-page");
  failed += bar_fails(ui_settings_row() != ROW_ALWAYS_SHOW_SCROLL_BARS,
    "the page opens on Always show scroll bars");
  failed += bar_fails(!text_shown(lv_screen_active(), "2 pixels shorter"),
    "the Ends row shows the saved ends");
  press(UI_KEY_DOWN, 2);
  capture_paging(display, "always-shown", "3a-setting-page-ends-focused");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Picture and sound");
  failed += bar_fails(!ui_scroll_thumb_hides(), "choosing Only while scrolling hides idle bars");
  failed += bar_fails(!text_shown(lv_screen_active(), "While scrolling"),
    "the Scroll bars row reads While scrolling");
  open_live_at_top();
  failed += bar_fails(bar_at_rest(display), "with Only while scrolling, the bar fades at rest");
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  open_settings_row(ROW_SCROLL_BARS, "Scroll bars");
  failed += bar_fails(ui_settings_row() != ROW_SHOW_WHILE_SCROLLING,
    "the page reopens on Only while scrolling");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  failed += bar_fails(ui_scroll_thumb_hides(), "choosing Always show keeps the bars");
  return failed;
}

static int bar_x_at_rest(lv_display_t *display, void (*open)(void), const char *name) {
  open();
  if (!bar_at_rest(display)) {
    printf("bar x: %s fits, no bar\n", name);
    return -1;
  }
  lv_area_t area;
  lv_obj_get_coords(ui_scroll_thumb_track(), &area);
  printf("bar x: %s %d\n", name, (int)area.x1);
  return area.x1;
}

static void open_status_at_rest(void) {
  reset_paging_view();
  go_to_status_list();
}

static void open_guide_list(void) {
  reset_paging_view();
  open_guide_at_top();
}

static int check_bar_x(lv_display_t *display) {
  static const struct {
    const char *name;
    void (*open)(void);
  } sections[] = {
    {"Live TV", open_live_at_top}, {"Guide", open_guide_list},
    {"Recordings", open_recordings_list}, {"Scheduled", open_scheduled_list},
    {"Settings Wi-Fi", open_paging_wifi}, {"Status", open_status_at_rest},
    {"Your games", open_paging_games},
  };
  const int live_x = bar_x_at_rest(display, sections[0].open, sections[0].name);
  int failed = 0;
  for (size_t i = 1; i < sizeof sections / sizeof *sections; i++) {
    const int x = bar_x_at_rest(display, sections[i].open, sections[i].name);
    char what[96];
    snprintf(what, sizeof what, "the %s bar sits at the Live TV bar x", sections[i].name);
    failed += bar_fails(x >= 0 && x != live_x, what);
  }
  ui_set_game_files(NULL, 0);
  ui_set_games_menu(0);
  return failed;
}

static int inset_fails(int failed, const char *what) {
  if (!failed) return 0;
  fprintf(stderr, "FAIL scroll bar ends: %s\n", what);
  return 1;
}

static lv_area_t track_coords(void) {
  lv_area_t area;
  lv_obj_get_coords(ui_scroll_thumb_track(), &area);
  return area;
}

static lv_area_t thumb_coords(void) {
  lv_area_t area;
  lv_obj_get_coords(lv_obj_get_child(ui_scroll_thumb_track(), 0), &area);
  return area;
}

static lv_area_t live_track_at_rest(lv_display_t *display, int design_px) {
  ui_set_scroll_bar_inset(design_px);
  open_live_at_top();
  bar_at_rest(display);
  return track_coords();
}

static int check_inset_level_with_rows(lv_display_t *display) {
  const lv_area_t level = live_track_at_rest(display, 0);
  struct lit_row first = {0};
  find_lit_row(lv_screen_active(), &first);
  return inset_fails(!first.found || level.y1 != first.y,
    "Level with the rows starts the bar at the top of the first row");
}

static int check_inset_shrinks_track(lv_display_t *display) {
  const lv_area_t level = live_track_at_rest(display, 0);
  const int choices[] = UI_SCROLL_BAR_INSET_CHOICES;
  int failed = 0;
  for (size_t i = 0; i < sizeof choices / sizeof *choices; i++) {
    const lv_area_t area = live_track_at_rest(display, choices[i]);
    const int inset = ui_px(choices[i]);
    char what[96];
    snprintf(what, sizeof what, "%d px takes %d real px off each end", choices[i], inset);
    failed += inset_fails(area.y1 != level.y1 + inset || area.y2 != level.y2 - inset, what);
  }
  return failed;
}

static int check_inset_thumb_reaches_ends(lv_display_t *display) {
  const lv_area_t track = live_track_at_rest(display, UI_SCROLL_BAR_INSET_DEFAULT);
  const lv_area_t top = thumb_coords();
  press(UI_KEY_DOWN, PAGING_ROWS - 1);
  bar_at_rest(display);
  const lv_area_t bottom = thumb_coords();
  return inset_fails(top.y1 != track.y1 || bottom.y2 != track.y2,
    "the thumb travels from the top end of the shorter bar to its bottom end");
}

static int chosen_scroll_bar_inset = -1;

static void note_scroll_bar_inset(int design_px) {
  chosen_scroll_bar_inset = design_px;
}

static void open_scroll_bar_ends(lv_display_t *display) {
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  open_settings_row(ROW_SCROLL_BARS, "Scroll bars");
  open_settings_row(ROW_SCROLL_BAR_ENDS, "Scroll bar ends");
  bar_at_rest(display);
}

static int check_inset_setting_page(lv_display_t *display) {
  ui_set_settings_handlers(&(struct ui_settings_handlers){
    .set_scroll_bar_inset = note_scroll_bar_inset});
  chosen_scroll_bar_inset = -1;
  ui_set_scroll_bar_inset(UI_SCROLL_BAR_INSET_DEFAULT);
  open_scroll_bar_ends(display);
  capture_paging(display, "scroll-bar-ends", "1-page");
  int failed = inset_fails(!ui_scroll_thumb_shown(), "the choice list shows the bar");
  failed += inset_fails(ui_settings_row() != 2, "the page opens on 2 pixels shorter");
  const lv_area_t saved = track_coords();
  press(UI_KEY_DOWN, 1);
  bar_at_rest(display);
  const lv_area_t previewed = track_coords();
  failed += inset_fails(previewed.y1 - saved.y1 != ui_px(3) - ui_px(2),
    "moving to a choice shows it on the bar at once");
  failed += inset_fails(chosen_scroll_bar_inset != -1, "moving to a choice does not save it");
  press(UI_KEY_BACK, 1);
  open_scroll_bar_ends(display);
  const lv_area_t reopened = track_coords();
  failed += inset_fails(ui_settings_row() != 2 || reopened.y1 != saved.y1,
    "Back keeps the saved choice");
  press(UI_KEY_DOWN, 6);
  capture_paging(display, "scroll-bar-ends", "2-twelve-focused");
  press(UI_KEY_OK, 1);
  failed += inset_fails(chosen_scroll_bar_inset != 12, "OK saves 12 pixels shorter");
  open_scroll_bar_ends(display);
  failed += inset_fails(ui_settings_row() != 8, "the page reopens on the saved choice");
  ui_set_settings_handlers(&(struct ui_settings_handlers){0});
  ui_set_scroll_bar_inset(UI_SCROLL_BAR_INSET_DEFAULT);
  return failed;
}

static int check_scroll_bar_inset(lv_display_t *display) {
  const int failed = check_inset_level_with_rows(display) + check_inset_shrinks_track(display) +
    check_inset_thumb_reaches_ends(display) + check_inset_setting_page(display);
  ui_set_scroll_bar_inset(UI_SCROLL_BAR_INSET_DEFAULT);
  return failed;
}

static int check_scroll_bars_always_shown(lv_display_t *display) {
  ui_set_hide_scroll_bars(0);
  ui_set_game_files(NULL, 0);
  ui_set_games_menu(0);
  const int failed = check_always_shown_lists(display) + check_always_shown_list_shrinks(display) +
    check_always_shown_leaves_no_bar(display) + check_scroll_bar_setting_page(display) +
    check_bar_x(display) + check_scroll_bar_inset(display);
  reset_paging_view();
  ui_show_home();
  return failed;
}

static void capture_inset_screen(lv_display_t *display, const char *directory,
  const char *screen) {
  bar_at_rest(display);
  char name[64];
  snprintf(name, sizeof name, "scroll-inset-%s", screen);
  capture_after(display, directory, name, 0);
}

static int capture_scroll_inset(lv_display_t *display, const char *directory) {
  ui_set_hide_scroll_bars(0);
  load_samples();
  load_paging_channels();
  open_live_at_top();
  capture_inset_screen(display, directory, "live-top");
  press(UI_KEY_DOWN, PAGING_ROWS - 1);
  capture_inset_screen(display, directory, "live-bottom");
  open_paging_wifi();
  capture_inset_screen(display, directory, "settings-wifi");
  return 0;
}

static int check_paging(lv_display_t *display) {
  static const struct paging_list lists[] = {
    {"Live TV", open_live_at_top, NULL, open_live_rail, 0},
    {"Recordings", open_recordings_list, open_tab_row_above, open_recordings_rail, 0},
    {"Scheduled", open_scheduled_list, open_tab_row_above, open_recordings_rail, 0},
    {"Wi-Fi", open_paging_wifi, NULL, NULL, 0},
    {"Favourites channels", open_paging_favourites, NULL, NULL, 0},
    {"Search results", open_paging_search, NULL, NULL, 1},
    {"Voice results", open_paging_voice, NULL, NULL, 0},
    {"Your games", open_paging_games, open_tab_row_above, open_games_rail, 0},
  };
  ui_set_hide_scroll_bars(1);
  reset_paging_view();
  ui_set_game_files(NULL, 0);
  ui_set_games_menu(0);
  load_samples();
  load_paging_channels();
  load_paging_recordings();
  int failed = 0;
  for (size_t i = 0; i < sizeof lists / sizeof *lists; i++) {
    failed += check_paging_list(display, &lists[i]);
  }
  failed += check_thumb_short_lists(display) + check_guide_thumb(display) +
    check_disk_label_in_hint_row(display);
  failed += check_scroll_bars_always_shown(display);
  reset_paging_view();
  ui_set_game_files(NULL, 0);
  ui_set_games_menu(0);
  load_samples();
  set_wifi_samples(0);
  ui_show_home();
  return failed;
}

static void show_time_of_day(int hour, int minute, const char *clock) {
  struct ui_status status = sample_status();
  const time_t sample = (time_t)SAMPLE_NOW;
  struct tm local;
  localtime_r(&sample, &local);
  local.tm_hour = hour;
  local.tm_min = minute;
  local.tm_sec = 0;
  status.now = (int64_t)mktime(&local);
  snprintf(status.clock, sizeof status.clock, "%s", clock);
  ui_update(&status);
}

static void report_title_width(const char *text) {
  lv_point_t size;
  lv_text_get_size(&size, text, ui_fonts.display, ui_px(-1), 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  fprintf(stderr, "menu title width %4d px: %s\n", (int)size.x, text);
}

static void report_title_widths(void) {
  static const char *const samples[] = {
    "Freetvbox", "Good morning", "Good afternoon", "Good evening", "Late night",
    "Family telly", "James's box", "Mum and Dad's big TV", "The Henderson family",
    "MUM AND DAD'S BIG TV", "WWWWWWWWWWWWWWWWWWWW", "iiiiiiiiiiiiiiiiiiii",
  };
  for (size_t i = 0; i < sizeof samples / sizeof samples[0]; i++) report_title_width(samples[i]);
}

static void replay_intro(void) {
  ui_start_intro(0);
  run_for(ui_intro_duration_ms() + 200);
}

static void capture_title_fade(lv_display_t *display, const char *directory, const char *name) {
  char path[128];
  ui_set_menu_title_fade(1);
  replay_intro();
  snprintf(path, sizeof path, "mt-%s-1-on-before", name);
  capture_after(display, directory, path, 0);
  run_for(4500);
  snprintf(path, sizeof path, "mt-%s-2-on-after", name);
  capture_after(display, directory, path, 0);
  ui_set_menu_title_fade(0);
  replay_intro();
  run_for(4500);
  snprintf(path, sizeof path, "mt-%s-3-off", name);
  capture_after(display, directory, path, 0);
}

static void capture_menu_title_settings(lv_display_t *display, const char *directory) {
  ui_set_menu_title_fade(1);
  go_to_rail(RAIL_SETTINGS);
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  focus_settings_row(ROW_MENU_TITLE);
  capture(display, directory, "mt-s1-group");
  press(UI_KEY_OK, 1);
  expect_page_title("Menu title");
  capture(display, directory, "mt-s2-choices");
  capture_help(display, directory, "mt-s3-help");
  open_settings_row(ROW_TITLE_CUSTOM, "Custom title");
  capture(display, directory, "mt-s4-keyboard");
  press(UI_KEY_BACK, 1);
  expect_page_title("Menu title");
  focus_settings_row(ROW_FADE_TO_GREY);
  capture(display, directory, "mt-s4b-fade-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Fade to grey");
  expect_hint("Back", "Menu title");
  capture(display, directory, "mt-s5-fade");
}

static int expect_menu_title(int passed, const char *what) {
  if (passed) return 0;
  fprintf(stderr, "Menu title: %s\n", what);
  return 1;
}

static int check_menu_title_text(void) {
  int failed = 0;
  ui_set_menu_title(UI_MENU_TITLE_GREETING, NULL);
  show_time_of_day(8, 15, "8:15am");
  failed += expect_menu_title(text_shown(lv_screen_active(), "Good morning"), "8:15am is morning");
  show_time_of_day(16, 59, "4:59pm");
  failed += expect_menu_title(text_shown(lv_screen_active(), "Good afternoon"),
    "4:59pm is afternoon");
  show_time_of_day(17, 0, "5:00pm");
  failed += expect_menu_title(text_shown(lv_screen_active(), "Good evening"), "5pm is evening");
  show_time_of_day(0, 50, "12:50am");
  failed += expect_menu_title(text_shown(lv_screen_active(), "Late night"),
    "12:50am is late night");
  show_time_of_day(19, 32, "--:--");
  failed += expect_menu_title(text_shown(lv_screen_active(), "Welcome"),
    "an unset clock shows Welcome");
  show_time_of_day(19, 32, "7:32pm");
  ui_set_menu_title(UI_MENU_TITLE_CUSTOM, "");
  failed += expect_menu_title(ui_menu_title() == UI_MENU_TITLE_FREETVBOX,
    "an empty custom title falls back to the wordmark");
  return failed;
}

static int check_menu_title_fade(void) {
  int failed = 0;
  ui_set_menu_title(UI_MENU_TITLE_FREETVBOX, NULL);
  ui_set_menu_title_fade(1);
  replay_intro();
  failed += expect_menu_title(ui_wordmark_first_colour() == COLOUR_BRAND_BLUE,
    "the wordmark starts in colour");
  run_for(4500);
  failed += expect_menu_title(ui_wordmark_first_colour() == COLOUR_TEXT_1,
    "the wordmark fades to grey");
  ui_set_menu_title(UI_MENU_TITLE_GREETING, NULL);
  replay_intro();
  failed += expect_menu_title(ui_menu_title_colour() == COLOUR_TEXT_1, "the greeting starts white");
  run_for(4500);
  failed += expect_menu_title(ui_menu_title_colour() == COLOUR_TEXT_4,
    "the greeting fades to the grey of box in the faded wordmark");
  ui_set_menu_title_fade(0);
  failed += expect_menu_title(ui_menu_title_colour() == COLOUR_TEXT_1,
    "turning the fade off makes the greeting white at once");
  replay_intro();
  run_for(4500);
  failed += expect_menu_title(ui_menu_title_colour() == COLOUR_TEXT_1,
    "with the fade off the greeting stays white");
  ui_set_menu_title(UI_MENU_TITLE_FREETVBOX, NULL);
  failed += expect_menu_title(ui_wordmark_first_colour() == COLOUR_BRAND_BLUE,
    "with the fade off the wordmark stays in colour");
  ui_set_menu_title_fade(1);
  return failed;
}

static void open_menu_title_by_hand(void) {
  open_settings_group(SETTINGS_PICTURE_AND_SOUND);
  open_settings_row(ROW_MENU_TITLE, "Menu title");
}

static void open_menu_title_fade_by_hand(void) {
  open_menu_title_by_hand();
  open_settings_row(ROW_FADE_TO_GREY, "Fade to grey");
}

static void type_on_keyboard(const char *text, int submit) {
  struct ui_text_fill fill = {.submit = submit};
  struct ui_text_field field;
  ui_text_field_current(&field);
  fill.session = field.session;
  snprintf(fill.text, sizeof fill.text, "%s", text);
  ui_text_field_fill(&fill);
}

static int check_menu_title_settings(lv_display_t *display) {
  int failed = 0;
  const struct ui_settings_handlers handlers = {
    .set_menu_title = note_menu_title, .set_menu_title_fade = note_menu_title_fade,
  };
  ui_set_settings_handlers(&handlers);
  ui_show_home();
  open_menu_title_by_hand();
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Picture and sound");
  failed += expect_menu_title(menu_title_saved == UI_MENU_TITLE_GREETING,
    "choosing Greeting saves it");
  open_settings_row(ROW_MENU_TITLE, "Menu title");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Custom title");
  type_on_keyboard("Draft", 0);
  struct ui_text_field field;
  ui_text_field_current(&field);
  failed += expect_menu_title(field.active && field.max_length == UI_MENU_TITLE_NAME_LIMIT,
    "the title field is open with a 20-character cap");
  press(UI_KEY_BACK, 1);
  expect_page_title("Menu title");
  failed += expect_menu_title(menu_title_saved == UI_MENU_TITLE_GREETING,
    "Back from the keyboard keeps Greeting");
  failed += expect_menu_title(ui_settings_row() == ROW_TITLE_CUSTOM,
    "Back from the keyboard keeps Custom title focused");
  press(UI_KEY_OK, 1);
  type_on_keyboard("  Family telly  ", 1);
  expect_page_title("Picture and sound");
  failed += expect_menu_title(menu_title_saved == UI_MENU_TITLE_CUSTOM &&
    !strcmp(menu_title_name_saved, "Family telly"), "Save trims and saves the custom title");
  failed += expect_menu_title(text_shown(lv_screen_active(), "Family telly"),
    "the header shows the custom title");
  failed += expect_menu_title(!text_shown(lv_screen_active(), "Fade the menu title to grey"),
    "Picture and sound has no fade row");
  open_settings_row(ROW_MENU_TITLE, "Menu title");
  open_settings_row(ROW_FADE_TO_GREY, "Fade to grey");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_page_title("Menu title");
  failed += expect_menu_title(menu_title_fade_saved == 0 && !ui_menu_title_fades(),
    "choosing Don't fade to grey saves Off");
  failed += expect_menu_title(ui_settings_row() == ROW_FADE_TO_GREY,
    "the Menu title page keeps Fade to grey focused after the choice");
  failed += expect_menu_title(text_shown(lv_screen_active(), "Off"), "the fade row reads Off");
  open_settings_row(ROW_FADE_TO_GREY, "Fade to grey");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  failed += expect_menu_title(menu_title_fade_saved == 1 && ui_menu_title_fades(),
    "choosing Fade to grey saves On");
  press(UI_KEY_BACK, 1);
  expect_page_title("Picture and sound");
  open_settings_row(ROW_MENU_TITLE, "Menu title");
  ui_handle_key(UI_KEY_BLUE);
  failed += expect_menu_title(
    text_shown(lv_screen_active(), "Choose what shows at the top left of the menu"),
    "Help on the Menu title page shows the Menu title lines");
  ui_handle_key(UI_KEY_OK);
  ui_set_menu_title(UI_MENU_TITLE_FREETVBOX, NULL);
  failed += same_by_hand_and_by_voice(display, open_menu_title_by_hand, UI_PLACE_MENU_TITLE,
    "Menu title");
  failed += same_by_hand_and_by_voice(display, open_menu_title_fade_by_hand,
    UI_PLACE_MENU_TITLE_FADE, "Fade to grey");
  ui_show_home();
  return failed;
}

static int check_menu_title(lv_display_t *display) {
  const int failed = check_menu_title_text() + check_menu_title_fade() +
    check_menu_title_settings(display);
  ui_set_menu_title(UI_MENU_TITLE_FREETVBOX, NULL);
  ui_set_menu_title_fade(1);
  return failed;
}

#include "network-symbol-checks.h"
#include "ip-address-checks.h"

static void protect_sample(const char *title) {
  for (int i = 0; i < sample_recording_count; i++) {
    if (!strcmp(sample_recordings[i].title, title)) sample_recordings[i].protected = 1;
  }
}

static void show_channel_scan(enum ui_channel_scan_stage stage, int checked, int added) {
  struct ui_status status = sample_status();
  status.channel_scan.stage = stage;
  status.channel_scan.frequencies_checked = checked;
  status.channel_scan.frequencies_total = 27;
  status.channel_scan.channels_before = 38;
  status.channel_scan.channels_after = 38 + added;
  ui_update(&status);
}

static uint32_t weak_asked_hz;
static int weak_asked_to_add;

static void note_weak_check(uint32_t frequency_hz) {
  weak_asked_hz = frequency_hz;
  weak_asked_to_add = 0;
}

static void note_weak_add(uint32_t frequency_hz) {
  weak_asked_hz = frequency_hz;
  weak_asked_to_add = 1;
}

static struct ui_status weak_scan_status(void) {
  struct ui_status status = sample_status();
  status.channel_scan.stage = UI_CHANNEL_SCAN_DONE;
  status.channel_scan.channels_before = 38;
  status.channel_scan.channels_after = 40;
  status.channel_scan.weak_count = 2;
  status.channel_scan.weak[0] = (struct ui_weak_group){536500000, "SBS",
    "SBS, SBS Viceland, SBS Food, NITV", 4, 38, 212, status.now, 0};
  status.channel_scan.weak[1] = (struct ui_weak_group){557500000, "C44", "C44", 1, 22, 0,
    status.now, 0};
  return status;
}

static void show_weak_result(struct ui_status *status, enum ui_weak_outcome outcome,
  const char *name, int added) {
  status->channel_scan.weak_checking_hz = 0;
  status->channel_scan.weak_result.number++;
  status->channel_scan.weak_result.outcome = outcome;
  status->channel_scan.weak_result.channels_added = added;
  snprintf(status->channel_scan.weak_result.name, sizeof status->channel_scan.weak_result.name,
    "%s", name);
  ui_update(status);
}

static void check_weak_channels(lv_display_t *display, const char *directory) {
  const struct ui_weak_channels_handlers handlers = {note_weak_check, note_weak_add};
  ui_set_weak_channels_handlers(&handlers);
  struct ui_status status = weak_scan_status();
  ui_update(&status);
  capture(display, directory, "weak-1-scan-result");
  expect(text_starts_shown(lv_screen_active(),
    "Scan finished. 2 new channels. 2 weak channel groups were"),
    "weak: the scan result counts the skipped groups");
  press(UI_KEY_YELLOW, 1);
  capture(display, directory, "weak-2-page");
  press(UI_KEY_GREEN, 1);
  expect(weak_asked_hz == 536500000 && !weak_asked_to_add, "weak: Green checks the focused group");
  status.channel_scan.weak_checking_hz = 536500000;
  ui_update(&status);
  capture(display, directory, "weak-3-checking");
  weak_asked_hz = 0;
  press(UI_KEY_YELLOW, 1);
  expect(!weak_asked_hz, "weak: no second request while a check runs");
  status.channel_scan.weak[0].strength_percent = 41;
  status.channel_scan.weak[0].checked_again = 1;
  show_weak_result(&status, UI_WEAK_STILL_WEAK, "SBS", 0);
  capture(display, directory, "weak-4-still-weak");
  struct ui_status fixed = status;
  fixed.channel_scan.weak[0] = status.channel_scan.weak[1];
  fixed.channel_scan.weak_count = 1;
  show_weak_result(&fixed, UI_WEAK_STRONG_NOW, "SBS", 4);
  capture_after(display, directory, "weak-5-fixed", 400);
  expect(text_starts_shown(lv_screen_active(), "SBS: strong signal \xc2\xb7 4"),
    "weak: a fixed group shows how many channels it added");
  run_for(6000);
  weak_asked_hz = 0;
  press(UI_KEY_YELLOW, 1);
  expect(weak_asked_hz == 557500000 && weak_asked_to_add, "weak: Yellow adds the focused group");
  struct ui_status added = weak_scan_status();
  added.channel_scan.weak_count = 1;
  added.channel_scan.weak_result = fixed.channel_scan.weak_result;
  show_weak_result(&added, UI_WEAK_ADDED_ANYWAY, "C44", 1);
  capture_after(display, directory, "weak-6-added-anyway", 400);
  run_for(6000);
  for (int i = 0; i < 6; i++) {
    added.channel_scan.weak[i] = (struct ui_weak_group){529500000 + 7000000u * (uint32_t)i, "ABC TV",
      "ABC TV, ABC Kids/ABC Family, ABC Entertains, ABC NEWS, ABC TV HD, ABC Radio National", 12, 44,
      1, added.now - (i == 1 ? 7200 : 0), 0};
  }
  added.channel_scan.weak[2].names[0] = 0;
  added.channel_scan.weak_count = 6;
  ui_update(&added);
  capture(display, directory, "weak-7-many");
  press(UI_KEY_DOWN, 5);
  run_for(1000);
  capture(display, directory, "weak-8-many-last");
  added.channel_scan.weak_count = 0;
  show_weak_result(&added, UI_WEAK_STRONG_NOW, "SBS", 4);
  run_for(6000);
  expect(text_starts_shown(lv_screen_active(), "Scan now"),
    "weak: an empty list returns to the scan page");
  expect(text_starts_shown(lv_screen_active(), "Scan finished. 2 new"),
    "weak: the skipped count goes when the list is empty");
}

static void open_channel_scan_page(void) {
  focus_settings_row(ROW_ADD_CHANNELS);
  open_settings_row(ROW_ADD_CHANNELS, "Add channels");
  press(UI_KEY_OK, 1);
  expect_page_title("Scan for channels");
}

static int capture_weak_channels(lv_display_t *display, const char *directory) {
  open_settings_group(SETTINGS_CHANNELS);
  open_channel_scan_page();
  check_weak_channels(display, directory);
  show_channel_scan(UI_CHANNEL_SCAN_IDLE, 0, 0);
  return failures ? 1 : 0;
}

static int capture_parity_screens(lv_display_t *display, const char *directory) {
  protect_sample("Muriel's Wedding");
  protect_sample("The Dish");
  ui_set_recordings(sample_recordings, sample_recording_count);
  open_recordings_at_top();
  press(UI_KEY_DOWN, 5);
  capture(display, directory, "parity-protect-list");
  press(UI_KEY_UP, 1);
  press(UI_KEY_INFO, 1);
  capture(display, directory, "parity-protect-sheet");
  press(UI_KEY_BACK, 1);
  ui_show_home();
  ui_show_message("Recording space is almost full: about 12 hours left");
  capture_after(display, directory, "parity-space-message", 400);
  run_for(6000);
  open_settings_group(SETTINGS_CHANNELS);
  focus_settings_row(ROW_ADD_CHANNELS);
  capture(display, directory, "parity-settings-channels");
  open_channel_scan_page();
  capture(display, directory, "parity-scan-idle");
  press(UI_KEY_OK, 1);
  capture(display, directory, "parity-scan-confirm");
  expect(ui_notice_shown() == UI_NOTICE_CHANNEL_SCAN, "Scan now asks first");
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  expect(ui_notice_shown() == UI_NOTICE_NONE, "Cancel closes the scan question");
  show_channel_scan(UI_CHANNEL_SCAN_CHECKING_FREQUENCIES, 12, 0);
  capture(display, directory, "parity-scan-running");
  show_channel_scan(UI_CHANNEL_SCAN_DONE, 27, 3);
  capture(display, directory, "parity-scan-done");
  show_channel_scan(UI_CHANNEL_SCAN_IDLE, 0, 0);
  ui_show_home();
  open_settings_group(SETTINGS_RECORDINGS);
  focus_settings_row(ROW_DISK_SPACE);
  capture(display, directory, "parity-settings-recordings");
  press(UI_KEY_OK, 1);
  open_settings_row(ROW_MAKE_ROOM, "Make room for new recordings");
  capture(display, directory, "parity-make-room");
  press(UI_KEY_BACK, 1);
  open_settings_row(ROW_AUTO_DELETE, "Auto-delete watched recordings");
  capture(display, directory, "parity-auto-delete");
  press(UI_KEY_BACK, 1);
  ui_show_home();
  open_recordings_at_top();
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_INFO, 1);
  capture(display, directory, "parity-protect-sheet-protected");
  press(UI_KEY_BACK, 1);
  ui_show_home();
  return failures ? 1 : 0;
}

static int capture_menu_title_mockup(lv_display_t *display, const char *directory) {
  report_title_widths();
  show_time_of_day(19, 32, "7:32pm");
  capture_title_fade(display, directory, "a-freetvbox");
  ui_set_menu_title(UI_MENU_TITLE_GREETING, NULL);
  capture_title_fade(display, directory, "b-greeting");
  ui_set_menu_title(UI_MENU_TITLE_CUSTOM, "Family telly");
  capture_title_fade(display, directory, "c-custom");
  ui_set_menu_title(UI_MENU_TITLE_CUSTOM, "Mum and Dad's big TV");
  ui_set_menu_title_fade(1);
  run_for(4500);
  capture(display, directory, "mt-c-custom-4-at-cap");
  ui_show_message("No button press arrived. Your old buttons still work");
  capture_after(display, directory, "mt-c-custom-5-message", 100);
  run_for(3000);
  ui_set_menu_title(UI_MENU_TITLE_GREETING, NULL);
  show_time_of_day(8, 15, "8:15am");
  capture(display, directory, "mt-g1-morning");
  show_time_of_day(14, 40, "2:40pm");
  capture(display, directory, "mt-g2-afternoon");
  show_time_of_day(0, 50, "12:50am");
  capture(display, directory, "mt-g4-late-night");
  show_time_of_day(19, 32, "--:--");
  capture(display, directory, "mt-g5-welcome");
  show_time_of_day(19, 32, "7:32pm");
  ui_set_menu_title(UI_MENU_TITLE_CUSTOM, "Family telly");
  capture_menu_title_settings(display, directory);
  return failures ? 1 : 0;
}

static char host_lock_pin[8];
static int host_lock_failures;
static uint32_t host_lock_wait_until;
static int host_lock_clears;

static int host_lock_wait(void) {
  const int32_t left = (int32_t)(host_lock_wait_until - fake_ms);
  return left > 0 ? (left + 999) / 1000 : 0;
}

static enum ui_pin_answer host_lock_check(const char *pin, int *wait_seconds) {
  *wait_seconds = host_lock_wait();
  if (*wait_seconds) return UI_PIN_WAIT;
  if (!strcmp(pin, host_lock_pin)) {
    host_lock_failures = 0;
    return UI_PIN_RIGHT;
  }
  host_lock_failures++;
  if (host_lock_failures >= 5) host_lock_wait_until = fake_ms + 60000;
  *wait_seconds = host_lock_wait();
  return UI_PIN_WRONG;
}

static int host_lock_set(const char *pin) {
  snprintf(host_lock_pin, sizeof host_lock_pin, "%s", pin);
  host_lock_failures = 0;
  host_lock_wait_until = fake_ms;
  return 0;
}

static int host_lock_clear_fails;

static int host_lock_clear(void) {
  host_lock_clears++;
  if (host_lock_clear_fails) return -1;
  host_lock_pin[0] = 0;
  return 0;
}

static int pin_text_shown(const char *text) {
  settle(lv_display_get_default());
  return text_shown(lv_layer_top(), text);
}

static int pin_text_starts(const char *text) {
  settle(lv_display_get_default());
  return text_starts_shown(lv_layer_top(), text);
}

static int pin_hint_shown(const char *key, const char *text) {
  settle(lv_display_get_default());
  return hint_shown(lv_layer_top(), key, text);
}

static void finish_pin_check(void) {
  if (ui_pin_checking()) run_for(UI_PIN_CHECK_MS + 20);
  publish_recordings();
}

static void type_pin_keys(const char *pin) {
  for (const char *digit = pin; *digit; digit++) {
    press((enum ui_key)(UI_KEY_DIGIT_0 + (*digit - '0')), 1);
  }
}

static void type_pin(const char *pin) {
  type_pin_keys(pin);
  finish_pin_check();
}

static void focus_locked_group(enum settings_group group) {
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_DOWN, RAIL_SETTINGS);
  press(UI_KEY_RIGHT, 1);
  settings_to_first_row();
  press(UI_KEY_DOWN, (int)group);
}

static void unlock_from_live_tv(void) {
  focus_locked_group(SETTINGS_SYSTEM);
  press(UI_KEY_OK, 1);
}

static void open_unlocked_group(enum settings_group group) {
  press(UI_KEY_LEFT, 1);
  settings_to_first_row();
  press(UI_KEY_DOWN, (int)group);
  press(UI_KEY_OK, 1);
  expect_page_title(settings_group_titles[group]);
}

static void open_lock_page(void) {
  open_settings_row(ROW_PARENTAL, "Parental controls");
  open_settings_row(ROW_PARENTAL_LOCK, "Lock Settings with a PIN");
}

static void check_choose_settings_pin(lv_display_t *display, const char *directory) {
  open_settings_group(SETTINGS_SYSTEM);
  focus_settings_row(ROW_PARENTAL);
  capture(display, directory, "60a-settings-system-lock-row");
  open_lock_page();
  capture(display, directory, "60b-settings-lock-off");
  expect_text_box(lv_screen_active(), "freetvbox reset-pin");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing(), "settings lock: On asks for a new PIN");
  capture(display, directory, "60c-pin-choose");
  type_pin("12");
  capture(display, directory, "60d-pin-choose-two-digits");
  type_pin("34");
  expect(pin_text_shown("Enter the PIN again"), "settings lock: asks again");
  capture(display, directory, "60e-pin-confirm");
  type_pin("9999");
  expect(pin_text_starts("The PINs did not match."),
    "settings lock: a mismatch starts again");
  capture(display, directory, "60f-pin-mismatch");
  press(UI_KEY_OK, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  expect(pin_text_shown("Enter the PIN again"),
    "settings lock: arrows and OK type the PIN");
  type_pin("1234");
  expect(!ui_pin_showing() && !strcmp(host_lock_pin, "1234"), "settings lock: the PIN is saved");
  expect_page_title("Parental controls");
  capture(display, directory, "60g-settings-system-lock-on");
}

static void check_idle_lock_on_group_list(void) {
  unlock_from_live_tv();
  type_pin("1234");
  press(UI_KEY_LEFT, 1);
  fake_ms += 10 * 60 * 1000 + 1000;
  press(UI_KEY_DOWN, 1);
  expect(!ui_pin_showing(), "settings lock: the group list stays after the lock expires");
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing(), "settings lock: OK on a group after the lock expires shows the PIN");
  press(UI_KEY_BACK, 1);
}

static void check_settings_pin_routes(void) {
  ui_open_place(UI_PLACE_SETTINGS);
  expect(!ui_pin_showing(), "settings lock: a link to the Settings group list shows no PIN");
  ui_open_place(UI_PLACE_BLUETOOTH);
  expect(ui_pin_showing(), "settings lock: a link to a Settings page shows the PIN screen");
  type_pin("1234");
  expect_page_title("Fetch Bluetooth remote");
  go_to_rail(RAIL_LIVE);
  const struct ui_voice_result spoken = {.kind = UI_VOICE_RESULT_SETTING, .place = UI_PLACE_CLOCK};
  ui_voice_open_result(&spoken, NULL);
  expect(ui_pin_showing(), "settings lock: a voice result for a Settings page shows the PIN");
  type_pin("1234");
  expect_page_title("Clock");
  go_to_rail(RAIL_LIVE);
  check_idle_lock_on_group_list();
}

static void check_kids_settings_pin(void) {
  go_to_rail(RAIL_LIVE);
  focus_locked_group(SETTINGS_KIDS);
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing(), "settings lock: OK on Kids shows the PIN");
  type_pin("1234");
  expect_page_title("Kids");
  go_to_rail(RAIL_LIVE);
  ui_open_place(UI_PLACE_KIDS_SETTINGS);
  expect(ui_pin_showing(), "settings lock: kids settings by voice shows the PIN");
  type_pin("1234");
  expect_page_title("Kids");
  expect_hint("Back", "Settings");
  go_to_rail(RAIL_LIVE);
}

static void check_settings_pin_gate(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_SETTINGS);
  expect(!ui_pin_showing(), "settings lock: Settings on the menu rail shows no PIN screen");
  focus_locked_group(SETTINGS_NETWORK);
  expect(!ui_pin_showing(), "settings lock: the Settings group list shows no PIN screen");
  capture(display, directory, "60ga-pin-group-list-locked");
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing(), "settings lock: OK on a group shows the PIN screen");
  expect(pin_hint_shown("OK", "Type the digit"), "settings lock: OK types the focused digit");
  capture(display, directory, "60h-pin-enter-settings");
  type_pin("0000");
  expect(pin_text_starts("Wrong PIN. Try"), "settings lock: wrong PIN");
  capture(display, directory, "60i-pin-wrong");
  for (int i = 0; i < 4; i++) type_pin("0000");
  expect(pin_text_starts("Too many wrong PINs.") && host_lock_wait() > 0,
    "settings lock: the fifth wrong PIN starts a wait");
  run_for(2000);
  capture(display, directory, "60j-pin-wait");
  type_pin("1234");
  expect(ui_pin_showing(), "settings lock: digits do nothing during the wait");
  fake_ms += 60000;
  run_for(1000);
  type_pin("1234");
  expect(!ui_pin_showing(), "settings lock: the right PIN after the wait opens Settings");
  expect_page_title("Network");
  open_unlocked_group(SETTINGS_SYSTEM);
  expect(!ui_pin_showing(), "settings lock: Settings stays open after the PIN");
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  expect(!ui_pin_showing(), "settings lock: the menu rail on Settings keeps it open");
  fake_ms += 10 * 60 * 1000 + 1000;
  press(UI_KEY_DOWN, 1);
  expect(ui_pin_showing(), "settings lock: 10 minutes with no button press locks again");
  press(UI_KEY_BACK, 1);
  expect(!ui_pin_showing(), "settings lock: Back with no digits cancels");
  ui_open_place(UI_PLACE_WIFI);
  expect(ui_pin_showing(), "settings lock: a shortcut into Settings asks for the PIN");
  type_pin("12");
  press(UI_KEY_BACK, 1);
  expect(ui_pin_showing(), "settings lock: Back deletes one digit");
  type_pin("234");
  expect(!ui_pin_showing(), "settings lock: the PIN opens the shortcut");
  expect_page_title("Wi-Fi");
  go_to_rail(RAIL_GUIDE);
  ui_open_place(UI_PLACE_GUIDE);
  expect(!ui_pin_showing(), "settings lock: the guide never asks");
  check_settings_pin_routes();
  check_kids_settings_pin();
}

static void check_pairing_pin(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_LIVE);
  ui_pair_request("482915");
  ui_pair_apply();
  expect(ui_pin_showing() && !ui_pair_showing(), "settings lock: pairing asks for the PIN first");
  capture(display, directory, "60k-pin-pairing");
  type_pin("1234");
  expect(ui_pair_showing(), "settings lock: the PIN shows the pairing code");
  ui_handle_key(UI_KEY_BACK);
  ui_pair_request("482916");
  ui_pair_apply();
  ui_pair_request(NULL);
  ui_pair_apply();
  expect(!ui_pin_showing(), "settings lock: a used code closes the PIN prompt");
}

static void check_pairing_prompt_expires(void) {
  go_to_rail(RAIL_LIVE);
  ui_pair_request("482915");
  ui_pair_apply();
  ui_pair_request("482917");
  ui_pair_apply();
  expect(ui_pin_showing(), "settings lock: a second pairing request asks for the PIN again");
  run_for(2 * 60 * 1000 + 1000);
  expect(!ui_pin_showing() && !ui_pair_showing(), "settings lock: the pairing PIN prompt expires");
}

static void check_pairing_waits_for_settings_pin(void) {
  unlock_from_live_tv();
  type_pin("12");
  ui_pair_request("482918");
  ui_pair_apply();
  expect(ui_pin_showing() && !ui_pair_showing(),
    "settings lock: a pairing request leaves the Settings PIN alone");
  type_pin("34");
  expect(!ui_pin_showing() && !ui_pair_showing(),
    "settings lock: digits typed before a pairing request still count");
}

static void check_computer_pairing_pin(lv_display_t *display, const char *directory) {
  const char *who = "192.168.1.31 (Sarah-MacBook-Air)";
  ui_pair_set_confirm_handler(note_computer_answer);
  const int answers = computer_answers;
  const int refusals = computer_refusals;
  go_to_rail(RAIL_LIVE);
  ui_pair_request_computer("731046", who);
  ui_pair_apply();
  expect(ui_pin_showing() && !ui_pair_showing(),
    "settings lock: computer pairing asks for the PIN first");
  expect(pin_text_shown("Pair a computer"), "settings lock: the PIN prompt names computer pairing");
  capture(display, directory, "60ka-pin-pair-computer");
  type_pin("1234");
  expect(ui_pair_showing(), "settings lock: the PIN shows the computer code");
  ui_pair_request_confirm(who);
  ui_pair_apply();
  pass_key_guard();
  expect(ui_pair_showing() && !ui_pin_showing(),
    "settings lock: a confirm after the code shows asks no second PIN");
  press(UI_KEY_OK, 1);
  expect(computer_answers == answers + 1 && !ui_pair_showing(),
    "settings lock: OK adds the computer after the PIN");
  ui_pair_request(NULL);
  ui_pair_apply();
  ui_pair_request_confirm(who);
  ui_pair_apply();
  pass_key_guard();
  expect(ui_pin_showing() && !ui_pair_showing(),
    "settings lock: a confirm with no code on screen asks for the PIN");
  press(UI_KEY_OK, 1);
  expect(computer_answers == answers + 1, "settings lock: OK on the PIN prompt adds no computer");
  press(UI_KEY_EXIT, 1);
  expect(computer_refusals == refusals + 1 && !ui_pin_showing() && !ui_pair_showing(),
    "settings lock: leaving the PIN prompt refuses the computer at once");
  ui_pair_request(NULL);
  ui_pair_apply();
  ui_pair_request_confirm(who);
  ui_pair_apply();
  pass_key_guard();
  ui_pair_request_confirm(who);
  ui_pair_apply();
  expect(computer_refusals == refusals + 1 && ui_pin_showing(),
    "settings lock: a new confirm request is not refused by the old prompt");
  type_pin("1234");
  expect(ui_pair_showing(), "settings lock: the PIN shows the confirm page");
  pass_key_guard();
  press(UI_KEY_OK, 1);
  expect(computer_answers == answers + 2,
    "settings lock: OK on the confirm page adds the computer");
  ui_pair_request(NULL);
  ui_pair_apply();
  unlock_from_live_tv();
  ui_pair_request_confirm(who);
  ui_pair_apply();
  pass_key_guard();
  expect(computer_refusals == refusals + 2 && !ui_pair_showing(),
    "settings lock: a confirm during the Settings PIN is refused");
  press(UI_KEY_OK, 1);
  expect(computer_answers == answers + 2, "settings lock: OK on the Settings PIN adds no computer");
  ui_pair_request(NULL);
  ui_pair_apply();
  press(UI_KEY_BACK, 1);
  type_pin("1234");
  expect(!ui_pin_showing(), "settings lock: the Settings PIN still opens Settings after a refusal");
}

static void check_uninstall_locks_again(void) {
  show_uninstall(UI_UNINSTALL_READY, "");
  fake_ms += 10 * 60 * 1000 + 1000;
  press(UI_KEY_RIGHT, 1);
  expect(ui_pin_showing() && !ui_uninstall_showing(),
    "settings lock: locking again closes the uninstall pages");
  press(UI_KEY_BACK, 1);
  expect(!ui_uninstall_showing(), "settings lock: the uninstall pages stay closed");
  show_uninstall(UI_UNINSTALL_READY, "");
  ui_settings_lock_again();
  expect(!ui_uninstall_showing(), "settings lock: standby closes the uninstall pages");
  show_uninstall(UI_UNINSTALL_REQUESTING, "");
  ui_settings_lock_again();
  expect(ui_uninstall_showing(), "settings lock: an uninstall under way stays on screen");
  show_uninstall(UI_UNINSTALL_CLOSED, "");
}

static void check_lock_turned_off_elsewhere(lv_display_t *display, const char *directory) {
  unlock_from_live_tv();
  expect(ui_pin_showing(), "settings lock: asks again after leaving Settings");
  ui_set_settings_lock(0);
  expect(!ui_pin_showing(), "settings lock: the web app turning the lock off opens Settings");
  ui_set_settings_lock(1);
  unlock_from_live_tv();
  expect(ui_pin_showing(), "settings lock: the web app turning the lock on asks for the PIN");
  type_pin("1234");
  open_unlocked_group(SETTINGS_SYSTEM);
  open_lock_page();
  expect(colour_hint_shown("Change the PIN"), "settings lock: Green changes the PIN");
  capture(display, directory, "60l-settings-lock-on");
  press(UI_KEY_DOWN, 1);
  host_lock_clear_fails = 1;
  press(UI_KEY_OK, 1);
  host_lock_clear_fails = 0;
  expect(ui_settings_lock_on(), "settings lock: a failed turn-off keeps the lock on");
  expect_page_title("Lock Settings with a PIN");
  const int clears = host_lock_clears;
  press(UI_KEY_OK, 1);
  expect(host_lock_clears == clears + 1 && !ui_settings_lock_on(),
    "settings lock: Don't lock Settings turns it off");
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_DOWN, RAIL_SETTINGS);
  press(UI_KEY_RIGHT, 1);
  expect(!ui_pin_showing(), "settings lock: no PIN once the lock is off");
}

static const int games_setting_rows[] = {
  ROW_GAMES_MENU, ROW_GAMES_FREE_PLAY, ROW_GAMES_YOURS, ROW_GAMES_ADD, ROW_GAMES_PAD,
  ROW_GAMES_PICTURE_SIZE, ROW_GAMES_BACKDROP,
};

static void open_locked_games_group(void) {
  focus_locked_group(SETTINGS_GAMES);
  press(UI_KEY_OK, 1);
  expect_page_title("Games");
}

static void start_first_game(void) {
  games_to_first_row();
  press(UI_KEY_OK, 1);
  pass_game_intro();
}

static void quit_game_from_sheet(void) {
  press(UI_KEY_BACK, 1);
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
}

static void check_game_exits_keep_lock(lv_display_t *display, const char *directory) {
  start_first_game();
  expect(ui_game_playing() && !ui_pin_showing(),
    "games lock: a game from Play a game starts with no PIN");
  capture(display, directory, "60n-pin-games-playing-locked");
  press(UI_KEY_DOWN, 1);
  expect(ui_game_playing() && !ui_pin_showing(), "games lock: game keys reach the game");
  press(UI_KEY_EXIT, 1);
  expect(!ui_game_playing() && !ui_pin_showing(), "games lock: Exit quits the game with no PIN");
  expect_page_title("Play a game");
  start_first_game();
  quit_game_from_sheet();
  expect(!ui_game_playing() && !ui_pin_showing(),
    "games lock: Quit on the pause sheet returns with no PIN");
  expect_page_title("Play a game");
  start_first_game();
  press(UI_KEY_BLUE, 1);
  press(UI_KEY_BACK, 1);
  expect(ui_game_playing() && !ui_pin_showing(), "games lock: Help during a game returns to it");
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
  expect(!ui_game_playing() && !ui_pin_showing(),
    "games lock: Quit after Help returns with no PIN");
  expect_page_title("Play a game");
  press(UI_KEY_BACK, 1);
  expect(!ui_pin_showing(), "games lock: Back from Play a game shows Games with no PIN");
  expect_page_title("Games");
}

static void check_games_settings_rows_locked(lv_display_t *display, const char *directory) {
  for (size_t i = 0; i < sizeof games_setting_rows / sizeof games_setting_rows[0]; i++) {
    focus_settings_row(games_setting_rows[i]);
    press(UI_KEY_OK, 1);
    expect(ui_pin_showing(), "games lock: a setting row in Games asks for the PIN");
    if (games_setting_rows[i] == ROW_GAMES_PICTURE_SIZE) {
      capture(display, directory, "60o-pin-games-setting-row");
    }
    press(UI_KEY_BACK, 1);
    expect(!ui_pin_showing(), "games lock: Back on the PIN screen cancels");
    expect_page_title("Games");
  }
  press(UI_KEY_BACK, 1);
  settings_to_first_row();
  press(UI_KEY_DOWN, SETTINGS_SYSTEM);
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing(), "games lock: after Games, another group still asks for the PIN");
  press(UI_KEY_BACK, 1);
}

static void check_games_unlock_and_relock(void) {
  open_locked_games_group();
  focus_settings_row(ROW_GAMES_PICTURE_SIZE);
  press(UI_KEY_OK, 1);
  type_pin("1234");
  expect_page_title("Picture size");
  press(UI_KEY_BACK, 1);
  expect_page_title("Games");
  open_settings_row(ROW_GAMES_BACKDROP, "Show background effects");
  expect(!ui_pin_showing(), "games lock: the PIN unlocks the other Games rows");
  press(UI_KEY_BACK, 1);
  open_settings_row(ROW_GAMES_PLAY, "Play a game");
  start_first_game();
  press(UI_KEY_DOWN, 1);
  expect(ui_game_playing() && !ui_pin_showing(), "games lock: a game after the PIN shows no PIN");
  press(UI_KEY_EXIT, 1);
  press(UI_KEY_BACK, 1);
  expect_page_title("Games");
  focus_settings_row(ROW_GAMES_BACKDROP);
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing(), "games lock: starting a game locks Settings again");
  press(UI_KEY_BACK, 1);
}

static void check_your_game_files_without_pin(void) {
  static const struct ui_game_file files[1] = {
    {.name = "Thwaite", .path = "/tmp/sda1/freetvbox/games/files/thwaite.nes",
      .system = UI_GAME_NES},
  };
  ui_set_game_files(files, 1);
  open_locked_games_group();
  open_settings_row(ROW_GAMES_PLAY, "Play a game");
  games_to_first_row();
  press(UI_KEY_UP, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(ui_game_file_showing() && !ui_pin_showing(),
    "games lock: your own game plays with no PIN");
  press(UI_KEY_EXIT, 1);
  expect(!ui_game_playing() && !ui_pin_showing(), "games lock: your own game quits with no PIN");
  expect_page_title("Play a game");
  press(UI_KEY_OK, 1);
  ui_game_file_failed("The game could not start");
  expect(!ui_game_playing() && !ui_pin_showing(), "games lock: a failed game returns with no PIN");
  expect_page_title("Play a game");
  press(UI_KEY_BACK, 1);
  focus_settings_row(ROW_GAMES_BACKDROP);
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing(), "games lock: after a failed game, a setting row asks for the PIN");
  press(UI_KEY_BACK, 1);
  focus_settings_row(ROW_GAMES_YOURS);
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing(), "games lock: Your games, with Delete and Start over, asks for the PIN");
  press(UI_KEY_BACK, 1);
  ui_set_game_files(NULL, 0);
}

static void check_game_routes_without_pin(void) {
  go_to_rail(RAIL_LIVE);
  ui_open_place(UI_PLACE_SNAKE);
  expect(!ui_pin_showing() && ui_game_playing(),
    "games lock: \"play snake\" with games hidden plays Snake with no PIN");
  press(UI_KEY_EXIT, 1);
  expect(!ui_game_playing() && !ui_pin_showing(), "games lock: Exit from a voice game shows no PIN");
  check_voice_built_in_over_unlocked_page();
  go_to_rail(RAIL_LIVE);
  const struct ui_voice_result play_a_game = {.kind = UI_VOICE_RESULT_SETTING,
    .place = UI_PLACE_PLAY_GAME};
  ui_voice_open_result(&play_a_game, NULL);
  expect(!ui_pin_showing(), "games lock: a voice result for Play a game shows no PIN");
  expect_page_title("Play a game");
  go_to_rail(RAIL_LIVE);
  ui_open_place(UI_PLACE_GAME_BACKDROP);
  expect(ui_pin_showing(), "games lock: a link to a Games setting asks for the PIN");
  press(UI_KEY_BACK, 1);
  ui_open_place(UI_PLACE_YOUR_GAMES);
  expect(ui_pin_showing(), "games lock: a link to Your games asks for the PIN");
  press(UI_KEY_BACK, 1);
  ui_set_games_menu(1);
  ui_open_place(UI_PLACE_SNAKE);
  expect(ui_game_playing() && !ui_pin_showing(), "games lock: \"play snake\" plays with no PIN");
  press(UI_KEY_EXIT, 1);
  ui_set_games_menu(0);
}

static void check_voice_built_in_over_unlocked_page(void) {
  unlock_from_live_tv();
  type_pin("1234");
  expect_page_title("System");
  ui_open_place(UI_PLACE_RACER);
  expect(ui_game_playing() && !ui_pin_showing(),
    "games lock: \"play racer\" over an unlocked page plays with no PIN");
  press(UI_KEY_EXIT, 1);
  expect_page_title("System");
  press(UI_KEY_DOWN, 1);
  expect(ui_pin_showing(), "games lock: \"play racer\" locks the page behind it again");
  press(UI_KEY_BACK, 1);
}

static void check_voice_game_over_unlocked_page(void) {
  static const struct ui_game_file files[1] = {
    {.name = "Thwaite", .path = "/tmp/sda1/freetvbox/games/files/thwaite.nes",
      .system = UI_GAME_NES},
  };
  ui_set_game_files(files, 1);
  unlock_from_live_tv();
  type_pin("1234");
  expect_page_title("System");
  struct ui_voice_result game = {.kind = UI_VOICE_RESULT_GAME, .place = UI_PLACE_NONE};
  snprintf(game.target, sizeof game.target, "%s", files[0].path);
  ui_voice_open_result(&game, NULL);
  expect(ui_game_file_showing(), "games lock: a voice result for your own game plays it");
  press(UI_KEY_DOWN, 1);
  expect(ui_game_playing() && !ui_pin_showing(),
    "games lock: a game over a Settings page takes its keys");
  press(UI_KEY_EXIT, 1);
  press(UI_KEY_DOWN, 1);
  expect(ui_pin_showing(), "games lock: the Settings page behind a game is locked again");
  press(UI_KEY_BACK, 1);
  ui_set_game_files(NULL, 0);
}

static void check_games_without_pin(lv_display_t *display, const char *directory) {
  ui_set_games_menu(0);
  open_locked_games_group();
  expect(!ui_pin_showing(), "games lock: the Games group opens with no PIN");
  capture(display, directory, "60m-pin-games-group-locked");
  open_settings_row(ROW_GAMES_PLAY, "Play a game");
  expect(!ui_pin_showing(), "games lock: Play a game opens with no PIN");
  check_game_exits_keep_lock(display, directory);
  check_games_settings_rows_locked(display, directory);
  check_games_unlock_and_relock();
  check_your_game_files_without_pin();
  check_game_routes_without_pin();
  check_voice_game_over_unlocked_page();
  go_to_rail(RAIL_LIVE);
}

static const char *const art_game_names[GAME_ART_GAMES] = {"snake", "tennis", "bricks", "runner",
  "golf", "racer"};
static const char *art_work_directory;
static int art_decoder_broken;
static int art_music_starts;
static int art_music_stops;

static int art_skips_runner;
static int art_decoder_held;
static int art_decodes;
static int art_decodes_to_fail;
static int cover_layer_reads;

static int host_decode_jpeg(const unsigned char *jpeg, size_t size, struct picture *out);
static unsigned char *host_read_art(const char *name, size_t *size);
static int host_art_ready(void);
static int host_art_present(void);
static void note_playing_game(int game);
static int env_is(const char *name, const char *value);
static const struct game_art_source host_art_source = {host_decode_jpeg, host_read_art,
  host_art_ready, host_art_present};

static int host_decode_jpeg(const unsigned char *jpeg, size_t size, struct picture *out) {
  const struct timespec pause = {0, 1000000};
  while (__atomic_load_n(&art_decoder_held, __ATOMIC_ACQUIRE)) nanosleep(&pause, NULL);
  __atomic_add_fetch(&art_decodes, 1, __ATOMIC_RELEASE);
  if (art_decoder_broken) return 1;
  if (__atomic_load_n(&art_decodes_to_fail, __ATOMIC_ACQUIRE) > 0) {
    __atomic_sub_fetch(&art_decodes_to_fail, 1, __ATOMIC_RELEASE);
    return 1;
  }
  char jpeg_path[512];
  char ppm_path[512];
  char command[1200];
  snprintf(jpeg_path, sizeof jpeg_path, "%s/game-art.jpg", art_work_directory);
  snprintf(ppm_path, sizeof ppm_path, "%s/game-art.ppm", art_work_directory);
  FILE *file = fopen(jpeg_path, "wb");
  if (!file) return 1;
  const int written = fwrite(jpeg, 1, size, file) == size;
  if (fclose(file) || !written) return 1;
  snprintf(command, sizeof command, "djpeg -pnm -outfile '%s' '%s'", ppm_path, jpeg_path);
  if (system(command)) return 1;
  size_t ppm_size = 0;
  unsigned char *ppm = read_whole_file(ppm_path, &ppm_size);
  remove(ppm_path);
  remove(jpeg_path);
  const int parsed = ppm && !picture_parse_ppm(ppm, ppm_size, out);
  free(ppm);
  return !parsed;
}

static unsigned char *host_read_art(const char *name, size_t *size) {
  const int runner_art = !strcmp(name, "fields-runner.jpg") || !strcmp(name, "sprites-runner.jpg");
  if (runner_art && __atomic_load_n(&art_skips_runner, __ATOMIC_ACQUIRE)) return NULL;
  if (strstr(name, "-layers.jpg")) __atomic_add_fetch(&cover_layer_reads, 1, __ATOMIC_RELEASE);
  return game_art_pack_read(GAME_ART_PACK_HOST_DIRECTORY, name, 1, size);
}

static int host_playing_game;

static void note_playing_game(int game) {
  host_playing_game = game;
}

static int host_art_present(void) {
  return !env_is("FREETVBOX_GAME_PACK", "off");
}

static int host_art_ready(void) {
  return host_art_present() && !ui_settings_game_choices(host_playing_game).simple;
}

static unsigned char *read_whole_file(const char *path, size_t *size) {
  FILE *file = fopen(path, "rb");
  if (!file) return NULL;
  fseek(file, 0, SEEK_END);
  const long length = ftell(file);
  fseek(file, 0, SEEK_SET);
  unsigned char *data = length > 0 ? malloc((size_t)length) : NULL;
  *size = data ? fread(data, 1, (size_t)length, file) : 0;
  fclose(file);
  return data;
}

static void note_art_music(const char *song) {
  if (song) art_music_starts++;
  else art_music_stops++;
}

static double seconds_now(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

static void wait_for_cover(void) {
  const struct timespec pause = {0, 1000000};
  while (game_art_busy() && !ui_game_intro_showing()) {
    nanosleep(&pause, NULL);
    game_art_apply();
  }
  game_art_apply();
}

static void wait_for_art(void) {
  const struct timespec pause = {0, 1000000};
  while (game_art_busy()) {
    nanosleep(&pause, NULL);
    game_art_apply();
  }
  game_art_apply();
}

static void open_intro_with_art(int game) {
  ui_games_play_built_in(game);
  wait_for_art();
  run_for(600);
}

static size_t heap_in_use(void) {
  malloc_statistics_t stats;
  malloc_zone_statistics(NULL, &stats);
  return stats.size_in_use;
}

static size_t lvgl_heap_in_use(void) {
  lv_mem_monitor_t monitor;
  lv_mem_monitor(&monitor);
  return monitor.total_size - monitor.free_size;
}

static const int entrance_frames_ms[] = {150, 450, 770, 880, 1400};

static void capture_intros(lv_display_t *display, const char *directory) {
  char name[64];
  for (int game = 0; game < GAME_ART_GAMES; game++) {
    art_music_starts = 0;
    art_music_stops = 0;
    const double asked_at = seconds_now();
    ui_games_play_built_in(game);
    expect(ui_games_intro_open() && !ui_game_intro_showing() && !art_music_starts,
      "game intro: the games list stays, with no music, until the cover is ready");
    snprintf(name, sizeof name, "ga-%d-%s-wait", game + 1, art_game_names[game]);
    capture_after(display, directory, name, 0);
    wait_for_cover();
    fprintf(stderr, "game art: %s cover decoded in %.0f ms on the host\n", art_game_names[game],
      1000.0 * (seconds_now() - asked_at));
    expect(ui_game_intro_art_opa() == LV_OPA_COVER && ui_game_intro_animating() &&
      art_music_starts == 1, "game intro: the cover shows with its entrance and its music");
    int elapsed = 0;
    for (size_t i = 0; i < sizeof entrance_frames_ms / sizeof *entrance_frames_ms; i++) {
      snprintf(name, sizeof name, "ga-%d-%s-entrance-%zu", game + 1, art_game_names[game], i + 1);
      capture_after(display, directory, name, entrance_frames_ms[i] - elapsed);
      elapsed = entrance_frames_ms[i];
    }
    fprintf(stderr, "game art: %s intro holds %zu bytes\n", art_game_names[game],
      game_art_bytes_held());
    snprintf(name, sizeof name, "ga-%d-%s-intro", game + 1, art_game_names[game]);
    capture_after(display, directory, name, 3000 - elapsed);
    snprintf(name, sizeof name, "ga-%d-%s-loop", game + 1, art_game_names[game]);
    capture_after(display, directory, name, 3950);
    press(UI_KEY_OK, 1);
    expect(!ui_games_intro_open() && ui_game_scene(), "game intro: OK starts the game");
    expect(!ui_game_intro_animating(), "game intro: the cover stops animating in play");
    expect(art_music_starts >= 1 && !art_music_stops,
      "game intro: the music carries on from the intro into play");
    wait_for_art();
    expect(ui_games_tile_shown(), "game tiles: the edge tile shows in play");
    expect(ui_games_golf_field_shown() == (game == 4), "game art: only Mini golf shows field art");
    fprintf(stderr, "game art: %s tile holds %zu bytes\n", art_game_names[game],
      game_art_bytes_held());
    snprintf(name, sizeof name, "ga-%d-%s-play", game + 1, art_game_names[game]);
    capture_after(display, directory, name, 1500);
    press(UI_KEY_EXIT, 1);
    expect(!ui_game_playing() && game_art_bytes_held() == 0,
      "game art: Exit frees the art");
  }
}

static int sprite_opas_differ(const int *before) {
  for (int i = 0; i < 8; i++) {
    if (ui_game_intro_sprite_opa(i) != before[i]) return 1;
  }
  return 0;
}

static void note_sprite_opas(int *out) {
  for (int i = 0; i < 8; i++) out[i] = ui_game_intro_sprite_opa(i);
}

static int sprites_change_within(int duration_ms) {
  int before[8];
  note_sprite_opas(before);
  for (int spent = 0; spent < duration_ms; spent += 100) {
    run_for(100);
    if (sprite_opas_differ(before)) return 1;
  }
  return 0;
}

static void check_cover_motion(void) {
  for (int game = 0; game < GAME_ART_GAMES; game++) {
    ui_games_play_built_in(game);
    wait_for_art();
    run_for(1500);
    char what[96];
    snprintf(what, sizeof what, "game intro: the %s cover sprites change over the loop",
      art_game_names[game]);
    expect(sprites_change_within(5000), what);
    press(UI_KEY_BACK, 1);
    expect(!ui_games_intro_open() && !ui_game_intro_animating() && !game_art_bytes_held(),
      "game intro: Back stops the cover animating and frees its art");
  }
}

static void capture_racer_road(lv_display_t *display, const char *directory, const char *name) {
  ui_games_play_built_in(5);
  wait_for_cover();
  pass_game_intro();
  run_for(3000);
  capture(display, directory, name);
  press(UI_KEY_EXIT, 1);
}

static int capture_mode_thumbs(lv_display_t *display, const char *directory);

static void set_game_choices(int game, enum game_difficulty difficulty, int simple, int music) {
  const struct ui_game_choices choices = {difficulty, simple, UI_GAME_VOICE_AUSTRALIAN, music};
  ui_set_game_choices(game, &choices);
}

static void reset_game_choices(void) {
  for (int game = 0; game < UI_BUILT_IN_GAMES; game++) {
    set_game_choices(game, GAME_DIFFICULTY_NORMAL, 0, 1);
  }
}

static void visit_option_screens(int game) {
  ui_set_game_tips_seen(0);
  ui_games_play_built_in(game);
  run_for(TIP_KEY_GUARD_MS);
  press(UI_KEY_OK, 1);
  wait_for_cover();
  press(UI_KEY_YELLOW, 1);
  press(UI_KEY_RIGHT, 2);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, GAME_DIFFICULTY_COUNT);
  press(UI_KEY_OK, 1);
  wait_for_cover();
  press(UI_KEY_BLUE, 1);
  run_for(TIP_KEY_GUARD_MS);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  run_for(300);
  press(UI_KEY_BACK, 1);
  run_for(300);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  press(UI_KEY_EXIT, 1);
  ui_show_home();
}

static uint32_t objects_at_home(lv_display_t *display) {
  ui_show_home();
  for (int i = 0; i < 4; i++) settle(display);
  return count_display_objects(display);
}

static void check_option_objects(lv_display_t *display) {
  for (int game = 0; game < GAME_ART_GAMES; game++) visit_option_screens(game);
  const uint32_t before = objects_at_home(display);
  for (int round = 0; round < 3; round++) {
    for (int game = 0; game < GAME_ART_GAMES; game++) visit_option_screens(game);
  }
  const uint32_t after = objects_at_home(display);
  printf("OPTION OBJECTS BEFORE=%u AFTER=%u\n", before, after);
  expect(after == before,
    "game options: the tip card, Options cards, intro screen and pause sheet leave no objects");
  ui_set_game_tips_seen(ALL_GAME_TIPS_SEEN);
  reset_game_choices();
}

static void hold_ok_on_tip(void) {
  for (int elapsed = 0; elapsed < 2000; elapsed += 100) {
    press(UI_KEY_OK, 1);
    run_for(100);
  }
}

static void check_tip_before_intro(lv_display_t *display, const char *directory) {
  ui_open_place(UI_PLACE_PLAY_GAME);
  ui_games_play_built_in(1);
  expect(ui_game_tip_showing() && !ui_game_intro_showing() && ui_settings_game_tip_seen(1) &&
    !ui_settings_game_tip_seen(0), "game tip: Tennis opens on the tip card, for Tennis only");
  hold_ok_on_tip();
  expect(ui_game_tip_showing() && !ui_game_intro_showing() && !game_art_busy(),
    "game tip: a held OK leaves the card up and the intro screen waits");
  run_for(TIP_KEY_GUARD_MS);
  expect(text_shown(lv_screen_active(), "Detailed") && text_shown(lv_screen_active(), "Simple") &&
    text_shown(lv_screen_active(), "In use"), "game tip: the card shows both pictures");
  capture(display, directory, "options-a-tip-before-intro");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_YELLOW, 1);
  expect(ui_game_tip_showing() && !ui_game_options_showing(),
    "game tip: other keys leave the card up");
  press(UI_KEY_OK, 1);
  wait_for_cover();
  expect(!ui_game_tip_showing() && ui_game_intro_showing() && !ui_game_scene(),
    "game tip: OK closes the card and the intro screen opens");
  expect(text_shown(lv_screen_active(), "Options") && !text_shown(lv_screen_active(), "Normal"),
    "intro screen: the Options key shows with no difficulty line");
  capture(display, directory, "options-b-intro");
}

static void check_options_card(lv_display_t *display, const char *directory) {
  press(UI_KEY_YELLOW, 1);
  expect(ui_game_options_showing() && ui_game_options_row() == 0 &&
    !strcmp(ui_game_options_graphics(), "Detailed"), "options: Yellow opens the card on Graphics");
  capture(display, directory, "options-c-graphics-detailed");
  press(UI_KEY_RIGHT, 1);
  expect(!strcmp(ui_game_options_graphics(), "Simple"), "options: Right changes Graphics");
  capture(display, directory, "options-d-graphics-simple");
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "options-e-difficulty-hard");
  press(UI_KEY_DOWN, 2);
  expect(ui_game_options_row() == 3, "options: Down reaches Music");
  art_music_starts = 0;
  art_music_stops = 0;
  press(UI_KEY_RIGHT, 1);
  expect(ui_game_options_showing() && art_music_stops == 1 && !art_music_starts,
    "options: Music Off stops the tune while the card stays open");
  press(UI_KEY_RIGHT, 1);
  expect(ui_game_options_showing() && art_music_starts == 1,
    "options: Music On starts the tune while the card stays open");
  press(UI_KEY_RIGHT, 1);
  expect(art_music_stops == 2 && art_music_starts == 1, "options: Music Off stops it again");
  press(UI_KEY_OK, 1);
  expect(art_music_stops == 2 && art_music_starts == 1, "options: OK leaves the music off");
  const struct ui_game_choices tennis = ui_settings_game_choices(1);
  expect(!ui_game_options_showing() && tennis.difficulty == GAME_DIFFICULTY_HARD &&
    !tennis.simple && !tennis.music && saved_choices_game == 1,
    "options: OK closes the card and saves Tennis's choices");
  expect(ui_settings_game_choices(0).difficulty == GAME_DIFFICULTY_NORMAL,
    "options: Snake keeps its own choices");
  press(UI_KEY_OK, 1);
  expect(ui_games_intro_open() && !ui_game_scene(), "options: a repeat of the closing OK waits");
}

static void check_restart_to_intro(lv_display_t *display, const char *directory) {
  pass_game_intro();
  run_for(500);
  expect(game_difficulty() == GAME_DIFFICULTY_HARD, "options: Tennis starts on Hard");
  press(UI_KEY_BACK, 1);
  run_for(300);
  expect(text_shown(lv_screen_active(), "Paused · Hard"), "pause sheet: the sheet names Hard");
  press(UI_KEY_DOWN, PAUSE_RESTART_ROW);
  press(UI_KEY_OK, 1);
  wait_for_cover();
  expect(ui_games_intro_open() && ui_game_intro_showing() && !ui_game_scene(),
    "restart: Restart opens the intro screen");
  capture(display, directory, "options-f-restart-intro");
  press(UI_KEY_BLUE, 1);
  expect(ui_game_tip_showing() && !ui_help_showing(), "intro screen: Blue shows the tip card");
  run_for(TIP_KEY_GUARD_MS);
  press(UI_KEY_BACK, 1);
  expect(!ui_game_tip_showing() && ui_game_intro_showing(),
    "intro screen: Back closes the tip card and the intro screen stays");
  press(UI_KEY_YELLOW, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  run_for(300);
  expect(ui_settings_game_choices(1).simple && ui_game_intro_plain(),
    "options: Simple graphics open the plain intro screen");
  capture(display, directory, "options-g-simple-intro");
  press(UI_KEY_EXIT, 1);
}

static int game_sounds_loads;

static void open_game_with_art(int game);

static void count_game_sounds(const char *game) {
  (void)game;
  game_sounds_loads++;
}

static void open_pause_sheet_in_snake(void) {
  set_game_choices(0, GAME_DIFFICULTY_NORMAL, 0, 1);
  open_game_with_art(0);
  ui_games_jump_to_stage(12, 0);
  run_for(300);
  press(UI_KEY_BACK, 1);
  run_for(300);
}

static void open_pause_options_card(int from_resume) {
  press(UI_KEY_DOWN, from_resume ? 1 : 0);
  press(UI_KEY_OK, 1);
  run_for(200);
}

static int pause_rows_in_order(void) {
  const char *const rows[] = {"Resume", "Options", "Restart", "Quit"};
  for (int i = 0; i < 4; i++) {
    if (!find_label(lv_screen_active(), rows[i])) return 0;
  }
  for (int i = 1; i < 4; i++) {
    if (label_top(rows[i]) <= label_top(rows[i - 1])) return 0;
  }
  return !text_shown(lv_screen_active(), "Turn music on") &&
    !text_shown(lv_screen_active(), "Turn music off");
}

static void check_pause_sheet_rows(lv_display_t *display, const char *directory) {
  open_pause_sheet_in_snake();
  expect(pause_rows_in_order(),
    "pause options: the sheet shows Resume, Options, Restart and Quit, with no music row");
  capture(display, directory, "pause-options-a-sheet");
  open_pause_options_card(1);
  expect(ui_game_options_showing() && hint_shown(lv_screen_active(), "OK", "Done") &&
    !text_shown(lv_screen_active(), "Restart game"),
    "pause options: Options opens the card with OK Done");
  capture(display, directory, "pause-options-b-card");
}

static void check_pause_options_cancel(lv_display_t *display, const char *directory) {
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  expect(hint_shown(lv_screen_active(), "OK", "Restart game") &&
    hint_shown(lv_screen_active(), "Back", "Cancel"),
    "pause options: a Difficulty change shows OK Restart game and Back Cancel");
  capture(display, directory, "pause-options-c-restart-pending");
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_RIGHT, 1);
  const int stops = art_music_stops;
  press(UI_KEY_BACK, 1);
  run_for(300);
  const struct ui_game_choices snake = ui_settings_game_choices(0);
  expect(!ui_game_options_showing() && pause_rows_in_order() && ui_game_playing() &&
    snake.difficulty == GAME_DIFFICULTY_NORMAL && snake.music && art_music_stops == stops &&
    game_difficulty() == GAME_DIFFICULTY_NORMAL,
    "pause options: Back drops every change and shows the pause sheet");
}

static void check_pause_options_music(void) {
  const int level = snake_level(ui_games_snake());
  const int stops = art_music_stops;
  open_pause_options_card(0);
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_RIGHT, 1);
  expect(hint_shown(lv_screen_active(), "OK", "Done") && art_music_stops == stops,
    "pause options: a Music change needs no restart and waits for the card to close");
  press(UI_KEY_OK, 1);
  run_for(300);
  expect(!ui_game_options_showing() && pause_rows_in_order() &&
    !ui_settings_game_choices(0).music && art_music_stops == stops + 1 &&
    snake_level(ui_games_snake()) == level && !ui_games_intro_open(),
    "pause options: a Music change saves, stops the music and keeps the game");
}

static void check_pause_options_voice(void) {
  const int loads = game_sounds_loads;
  const int level = snake_level(ui_games_snake());
  open_pause_options_card(0);
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_BACK, 1);
  run_for(300);
  expect(ui_settings_game_choices(0).voice == UI_GAME_VOICE_AMERICAN &&
    game_sounds_loads == loads + 1 && snake_level(ui_games_snake()) == level &&
    pause_rows_in_order(),
    "pause options: a Voiceover change reloads the voice clips and keeps the game");
}

static void check_pause_options_restart(lv_display_t *display, const char *directory) {
  const int level = snake_level(ui_games_snake());
  open_pause_options_card(0);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_OK, 1);
  expect(ui_game_playing() && !ui_games_intro_open() && !ui_game_intro_showing() &&
    !ui_game_options_showing() && !text_shown(lv_screen_active(), "Paused") &&
    game_difficulty() == GAME_DIFFICULTY_HARD &&
    ui_settings_game_choices(0).difficulty == GAME_DIFFICULTY_HARD &&
    snake_level(ui_games_snake()) < level,
    "pause options: OK starts a new Hard game at once, with no intro screen");
  expect(ui_game_load_showing(), "pause options: the load cover holds the new game for its art");
  capture_after(display, directory, "pause-options-d-restart-loading", 50);
  wait_for_art();
  for (int waited = 0; waited < 4000 && ui_game_load_showing(); waited += 50) run_for(50);
  expect(!ui_game_load_showing() && ui_game_mark(UI_MARK_UNLIMITED) != NULL,
    "pause options: the new game shows once its art is in");
  capture_after(display, directory, "pause-options-e-restarted", 100);
}

static void check_pause_options_exit(void) {
  press(UI_KEY_BACK, 1);
  run_for(300);
  open_pause_options_card(1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_EXIT, 1);
  wait_for_art();
  expect(!ui_game_playing() && !ui_game_options_showing() &&
    ui_settings_game_choices(0).difficulty == GAME_DIFFICULTY_HARD,
    "pause options: Exit quits the game and drops the changes on the card");
}

static int game_tips_seen_now(void) {
  int seen = 0;
  for (int game = 0; game < UI_BUILT_IN_GAMES; game++) {
    seen |= ui_settings_game_tip_seen(game) << game;
  }
  return seen;
}

static void check_pause_options(lv_display_t *display, const char *directory) {
  const int tips_seen = game_tips_seen_now();
  ui_set_game_tips_seen(ALL_GAME_TIPS_SEEN);
  check_pause_sheet_rows(display, directory);
  check_pause_options_cancel(display, directory);
  check_pause_options_music();
  check_pause_options_voice();
  check_pause_options_restart(display, directory);
  check_pause_options_exit();
  ui_show_home();
  reset_game_choices();
  ui_set_game_tips_seen(tips_seen);
}

static void check_game_options(lv_display_t *display, const char *directory) {
  ui_set_game_tips_seen(0);
  reset_game_choices();
  check_tip_before_intro(display, directory);
  check_options_card(display, directory);
  check_restart_to_intro(display, directory);
  check_pause_options(display, directory);
  set_game_choices(5, GAME_DIFFICULTY_EASY, 0, 1);
  ui_show_home();
  capture_racer_road(display, directory, "options-h-racer-easy");
  set_game_choices(5, GAME_DIFFICULTY_NORMAL, 0, 1);
  capture_racer_road(display, directory, "options-i-racer-normal");
  check_option_objects(display);
  reset_game_choices();
  ui_set_game_tips_seen(ALL_GAME_TIPS_SEEN);
}

static void check_cover_prompt(void) {
  ui_games_play_built_in(1);
  run_for(400);
  wait_for_art();
  run_for(500);
  expect(ui_game_intro_prompt_opa() == LV_OPA_TRANSP,
    "game intro: the prompt waits for the entrance");
  run_for(900);
  expect(ui_game_intro_prompt_opa() == LV_OPA_COVER, "game intro: the prompt shows after the entrance");
  press(UI_KEY_BACK, 1);
}

static size_t play_art_bytes(int game) {
  ui_games_play_built_in(game);
  pass_game_intro();
  wait_for_art();
  const size_t held = game_art_bytes_held();
  press(UI_KEY_EXIT, 1);
  return held;
}

static void check_cover_wait(void) {
  const size_t play_bytes = play_art_bytes(0);
  __atomic_store_n(&art_decoder_held, 1, __ATOMIC_RELEASE);
  art_music_starts = 0;
  ui_games_play_built_in(0);
  press(UI_KEY_OK, 1);
  press(UI_KEY_TEXT, 1);
  run_for(1900);
  expect(ui_games_intro_open() && !ui_game_intro_showing() && !ui_game_scene() &&
    !art_music_starts, "game intro: keys other than Back do nothing while the cover decodes");
  run_for(200);
  expect(ui_game_intro_plain() && !ui_game_intro_art_opa() && !ui_game_scene() &&
    art_music_starts == 1, "game intro: a cover not ready after 2 s opens the plain cover");
  press(UI_KEY_OK, 1);
  expect(ui_game_intro_plain() && !ui_game_scene(),
    "game intro: the plain cover ignores OK for its first 300 ms");
  __atomic_store_n(&art_decoder_held, 0, __ATOMIC_RELEASE);
  wait_for_art();
  run_for(COVER_WAIT_MS);
  expect(ui_game_intro_plain() && !ui_game_scene() && game_art_bytes_held() == play_bytes,
    "game art: a cover that arrives after 2 s is freed and the plain cover stays");
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  expect(!ui_games_intro_open() && ui_game_scene() && ui_games_tile_shown() &&
    art_music_starts >= 1, "game intro: OK on the plain cover starts the game");
  press(UI_KEY_EXIT, 1);
  __atomic_store_n(&art_decoder_held, 1, __ATOMIC_RELEASE);
  ui_games_play_built_in(3);
  run_for(500);
  press(UI_KEY_BACK, 1);
  expect(!ui_game_playing(), "game intro: Back while the cover decodes returns to the games list");
  __atomic_store_n(&art_decoder_held, 0, __ATOMIC_RELEASE);
  wait_for_art();
  run_for(2500);
  expect(!ui_game_playing() && !game_art_bytes_held(),
    "game intro: art that arrives after Back is freed and starts nothing");
}

static void show_cover_overlay(int overlay) {
  if (overlay == 0) ui_help_show(UI_HELP_MENU, 0);
  if (overlay == 1) show_sample_notice(UI_NOTICE_SLEEP, "Going to standby in 60 seconds", "",
    "Keep watching", "");
  if (overlay == 2) ui_screensaver_start();
}

static int cover_overlay_showing(int overlay) {
  if (overlay == 0) return ui_help_showing();
  if (overlay == 1) return ui_notice_shown() != UI_NOTICE_NONE;
  return ui_screensaver_showing();
}

static void hide_cover_overlay(int overlay) {
  if (overlay == 0) ui_help_hide();
  if (overlay == 1) ui_hide_notice(UI_NOTICE_SLEEP);
  if (overlay == 2) ui_screensaver_stop();
}

static void check_cover_wait_under_overlays(void) {
  static const char *const overlay_names[] = {"Help", "a notice", "the screensaver"};
  for (int overlay = 0; overlay < 3; overlay++) {
    __atomic_store_n(&art_decoder_held, 1, __ATOMIC_RELEASE);
    ui_games_play_built_in(0);
    run_for(500);
    if (overlay != 2) show_cover_overlay(overlay);
    run_for(COVER_WAIT_MS);
    if (overlay == 2) show_cover_overlay(overlay);
    char what[128];
    snprintf(what, sizeof what, "game intro: the plain cover opens under %s and starts nothing",
      overlay_names[overlay]);
    expect(ui_game_intro_plain() && !ui_game_scene() && cover_overlay_showing(overlay), what);
    hide_cover_overlay(overlay);
    __atomic_store_n(&art_decoder_held, 0, __ATOMIC_RELEASE);
    wait_for_art();
    snprintf(what, sizeof what, "game intro: the plain cover waits for OK after %s closes",
      overlay_names[overlay]);
    expect(ui_game_intro_plain() && !ui_game_scene(), what);
    press(UI_KEY_BACK, 1);
    wait_for_art();
    expect(!ui_game_playing() && !game_art_bytes_held(),
      "game intro: Back on the plain cover returns to the games list and frees the art");
  }
}

static void check_back_cancels_art(void) {
  __atomic_store_n(&art_decoder_held, 1, __ATOMIC_RELEASE);
  ui_games_play_built_in(4);
  run_for(500);
  press(UI_KEY_BACK, 1);
  __atomic_store_n(&art_decodes, 0, __ATOMIC_RELEASE);
  __atomic_store_n(&art_decoder_held, 0, __ATOMIC_RELEASE);
  wait_for_art();
  expect(!ui_game_playing() && __atomic_load_n(&art_decodes, __ATOMIC_ACQUIRE) == 1 &&
    !game_art_bytes_held(), "game art: Back during the cover wait stops the queued decodes");
}

static int end_title_is_art(enum ui_end_title title) {
  lv_obj_t *probe = ui_game_modal_title(lv_layer_top(), title, 100);
  const int art = ui_game_modal_title_is_art(probe);
  lv_obj_delete(probe);
  return art;
}

static void check_failed_cover_keeps_play_art(void) {
  __atomic_store_n(&art_decodes_to_fail, 1, __ATOMIC_RELEASE);
  ui_games_play_built_in(4);
  wait_for_art();
  expect(ui_game_intro_plain() && !ui_game_scene(),
    "game art: a failed cover opens the plain cover and waits for OK");
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  expect(!ui_games_intro_open() && ui_game_scene() && ui_games_tile_shown() &&
    ui_games_golf_field_shown() && end_title_is_art(UI_END_ROUND_OVER),
    "game art: a failed cover still leaves the tile, the carpet and the end titles");
  press(UI_KEY_EXIT, 1);
  wait_for_art();
  expect(!ui_game_playing() && !game_art_bytes_held(),
    "game art: Exit after a failed cover frees the tile, the carpet and the end titles");
}

static void check_late_cover_keeps_play_art(void) {
  __atomic_store_n(&art_decoder_held, 1, __ATOMIC_RELEASE);
  ui_games_play_built_in(4);
  run_for(COVER_WAIT_MS + 100);
  expect(ui_game_intro_plain() && !ui_game_scene(),
    "game art: Mini golf opens the plain cover after the 2 s wait");
  __atomic_store_n(&art_decoder_held, 0, __ATOMIC_RELEASE);
  wait_for_art();
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  expect(ui_game_scene() && ui_games_tile_shown() && ui_games_golf_field_shown() &&
    end_title_is_art(UI_END_ROUND_OVER),
    "game art: a late cover still leaves the tile, the carpet and the end titles");
  press(UI_KEY_EXIT, 1);
  wait_for_art();
  expect(!ui_game_playing() && !game_art_bytes_held(),
    "game art: Exit after a late cover frees the tile, the carpet and the end titles");
}

static void check_held_ok(void) {
  ui_games_play_built_in(0);
  wait_for_art();
  for (int repeat = 0; repeat < 20; repeat++) {
    press(UI_KEY_OK, 1);
    run_for(100);
  }
  expect(ui_games_intro_open() && !ui_game_scene(),
    "game intro: OK repeated every 100 ms for 2 s does not start the game");
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  expect(ui_game_scene() != NULL, "game intro: OK after the repeats stop starts the game");
  press(UI_KEY_EXIT, 1);
}

static void check_closed_cover_decode(void) {
  __atomic_store_n(&art_decoder_held, 1, __ATOMIC_RELEASE);
  __atomic_store_n(&cover_layer_reads, 0, __ATOMIC_RELEASE);
  ui_games_play_built_in(2);
  run_for(COVER_WAIT_MS);
  __atomic_store_n(&art_decoder_held, 0, __ATOMIC_RELEASE);
  wait_for_art();
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  expect(ui_game_scene() && ui_games_tile_shown(),
    "game tiles: the tile shows when play starts from the plain cover");
  expect(!__atomic_load_n(&cover_layer_reads, __ATOMIC_ACQUIRE),
    "game art: a cover closed during its plate decode skips its atlas decode");
  press(UI_KEY_EXIT, 1);
}

static void check_cover_under_help(void) {
  ui_games_play_built_in(5);
  wait_for_art();
  run_for(1500);
  ui_help_show(UI_HELP_MENU, 0);
  expect(!sprites_change_within(6000), "game intro: the cover does not animate under help");
  ui_help_hide();
  expect(sprites_change_within(5000), "game intro: the cover animates again after help");
  press(UI_KEY_BACK, 1);
}

static void check_watch_closes_cover(void) {
  ui_games_play_built_in(1);
  wait_for_art();
  run_for(500);
  expect(ui_watch_channel(2), "game intro: a watch request tunes with a cover open");
  wait_for_art();
  expect(!ui_games_intro_open() && !ui_game_intro_animating() && !game_art_bytes_held(),
    "game intro: a watch request closes the cover and frees its art");
  ui_handle_key(UI_KEY_STOP);
  go_to_rail(RAIL_LIVE);
}

static void check_cover_scene(void) {
  ui_games_play_built_in(4);
  wait_for_art();
  const char *scene = ui_animation_scene();
  expect(scene && !strcmp(scene, "cover"), "game intro: the open cover is the \"cover\" frame scene");
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  scene = ui_animation_scene();
  expect(scene && !strcmp(scene, "game:golf"), "game intro: golf play is the \"game:golf\" scene");
  press(UI_KEY_EXIT, 1);
}

static void skip_cover_pin(int passed) {
  (void)passed;
}

static void cover_ok_in_entrance(int game) {
  ui_games_play_built_in(game);
  wait_for_art();
  run_for(400);
  press(UI_KEY_OK, 1);
  wait_for_art();
  run_for(200);
  press(UI_KEY_EXIT, 1);
}

static void cover_back_mid_slam(int game) {
  ui_games_play_built_in(game);
  wait_for_art();
  run_for(700);
  press(UI_KEY_BACK, 1);
}

static void cover_under_help(int game) {
  ui_games_play_built_in(game);
  wait_for_art();
  run_for(1500);
  ui_help_show(UI_HELP_MENU, 0);
  run_for(500);
  ui_help_hide();
  press(UI_KEY_BACK, 1);
}

static void cover_under_pin(int game) {
  ui_games_play_built_in(game);
  wait_for_art();
  run_for(1500);
  ui_pin_open(UI_PIN_CHOOSE, skip_cover_pin);
  run_for(500);
  ui_pin_cancel();
  press(UI_KEY_BACK, 1);
}

static void cover_standby(int game) {
  ui_games_play_built_in(game);
  wait_for_art();
  run_for(1500);
  ui_game_interrupt();
  ui_game_close_cover();
}

static void check_cover_paths_flat(void) {
  static const struct {
    const char *name;
    void (*run)(int game);
  } paths[] = {
    {"OK during the entrance", cover_ok_in_entrance}, {"Back mid-slam", cover_back_mid_slam},
    {"help over the cover", cover_under_help}, {"PIN over the cover", cover_under_pin},
    {"standby", cover_standby},
  };
  for (size_t i = 0; i < sizeof paths / sizeof *paths; i++) {
    for (int game = 0; game < GAME_ART_GAMES; game++) paths[i].run(game);
    wait_for_art();
    run_for(500);
    const size_t before = lvgl_heap_in_use();
    for (int cycle = 0; cycle < 12; cycle++) paths[i].run(cycle % GAME_ART_GAMES);
    wait_for_art();
    run_for(500);
    const long change = (long)lvgl_heap_in_use() - (long)before;
    fprintf(stderr, "game intro: %s, 12 cycles, LVGL heap change %ld bytes, art held %zu bytes\n",
      paths[i].name, change, game_art_bytes_held());
    char what[128];
    snprintf(what, sizeof what, "game intro: %s leaves the LVGL heap flat and holds no art",
      paths[i].name);
    expect(labs(change) < 1024 && !game_art_bytes_held() && !ui_games_intro_open(), what);
  }
}

static void check_cover_ok_guard(void) {
  ui_games_play_built_in(3);
  wait_for_art();
  press(UI_KEY_OK, 1);
  expect(ui_games_intro_open() && !ui_game_scene(),
    "game intro: OK in the first 300 ms does not start the game");
  run_for(COVER_OK_GUARD_MS);
  expect(ui_game_intro_animating(), "game intro: the entrance still runs at 320 ms");
  press(UI_KEY_OK, 1);
  expect(!ui_games_intro_open() && ui_game_scene(),
    "game intro: OK after 300 ms skips the entrance and starts the game");
  press(UI_KEY_EXIT, 1);
}

static void check_intro_back(void) {
  ui_set_games_menu(1);
  ui_open_place(UI_PLACE_TENNIS);
  expect(ui_games_intro_open(), "game intro: \"play tennis\" opens the Tennis cover");
  press(UI_KEY_BACK, 1);
  expect(!ui_game_playing() && text_shown(lv_screen_active(), "Tennis"),
    "game intro: Back closes the cover and shows the games list");
  ui_games_play_built_in(0);
  press(UI_KEY_BACK, 1);
  wait_for_art();
  expect(game_art_bytes_held() == 0, "game art: art that arrives after Back is freed");
}

static void check_cover_standby(void) {
  open_intro_with_art(2);
  expect(ui_game_cover_open(), "game intro: the cover reports itself open");
  ui_set_screensaver_held(0);
  ui_set_screensaver(1, 1);
  run_for(61000);
  expect(ui_screensaver_showing(), "game intro: the screensaver starts over an idle cover");
  expect(!sprites_change_within(6000),
    "game intro: the cover does not animate behind the screensaver");
  ui_screensaver_stop();
  art_music_stops = 0;
  art_music_starts = 0;
  ui_game_interrupt();
  ui_game_close_cover();
  wait_for_art();
  run_for(1000);
  expect(!ui_game_playing() && !game_art_bytes_held(),
    "game intro: standby closes the cover and frees its art");
  expect(art_music_stops > 0 && !art_music_starts, "game intro: standby stops the cover music");
  ui_set_screensaver(0, 1);
  ui_set_screensaver_held(1);
  open_intro_with_art(3);
  press(UI_KEY_OK, 1);
  expect(!ui_game_cover_open() && ui_game_playing(), "game intro: the cover is closed in play");
  ui_game_close_cover();
  expect(ui_game_playing(), "game intro: closing the cover leaves a game in play");
  press(UI_KEY_EXIT, 1);
}

static void check_intro_fallback(lv_display_t *display, const char *directory) {
  art_decoder_broken = 1;
  ui_games_play_built_in(4);
  wait_for_art();
  expect(ui_game_intro_plain() && !ui_game_scene(),
    "game intro: with no decoder the plain cover opens and waits for OK");
  capture_after(display, directory, "ga-fallback-golf-cover", COVER_OK_GUARD_MS + 400);
  press(UI_KEY_OK, 1);
  expect(ui_game_scene() && !ui_games_tile_shown(),
    "game intro: OK on the plain cover starts the game with no tile");
  capture_after(display, directory, "ga-fallback-golf-play", 0);
  press(UI_KEY_EXIT, 1);
  ui_games_play_built_in(1);
  wait_for_art();
  capture_after(display, directory, "ga-fallback-tennis-cover", COVER_OK_GUARD_MS + 400);
  press(UI_KEY_BACK, 1);
  art_decoder_broken = 0;
}

static void run_art_cycle(int cycle) {
  const int game = cycle % GAME_ART_GAMES;
  if (cycle % 5 == 4) {
    ui_games_play_built_in(game);
    press(UI_KEY_BACK, 1);
    wait_for_art();
    return;
  }
  open_intro_with_art(game);
  press(cycle % 2 ? UI_KEY_BACK : UI_KEY_OK, 1);
  wait_for_art();
  run_for(200);
  if (ui_game_playing()) press(UI_KEY_EXIT, 1);
}

static void check_art_leaks(void) {
  for (int cycle = 0; cycle < 10; cycle++) run_art_cycle(cycle);
  const size_t heap_before = heap_in_use();
  const size_t lvgl_before = lvgl_heap_in_use();
  for (int cycle = 0; cycle < 50; cycle++) {
    run_art_cycle(cycle);
    if (cycle % 10 != 9) continue;
    fprintf(stderr, "game art leak check: after %d cycles heap %+ld bytes, LVGL heap %+ld bytes\n",
      cycle + 1, (long)heap_in_use() - (long)heap_before,
      (long)lvgl_heap_in_use() - (long)lvgl_before);
  }
  const long heap_change = (long)heap_in_use() - (long)heap_before;
  const long lvgl_change = (long)lvgl_heap_in_use() - (long)lvgl_before;
  fprintf(stderr, "game art leak check: 50 cycles, heap change %ld bytes, LVGL heap change %ld "
    "bytes, art held %zu bytes\n", heap_change, lvgl_change, game_art_bytes_held());
  expect(labs(lvgl_change) < 4 * 1024 && !game_art_bytes_held(),
    "game art: 50 intro cycles leave the LVGL heap flat and hold no art");
}

static uint64_t stage_draws;
static uint64_t stage_pixels;

static void note_stage_draw(lv_event_t *event) {
  lv_area_t drawn;
  lv_obj_t *stage = lv_event_get_current_target(event);
  lv_layer_t *layer = lv_event_get_layer(event);
  lv_area_t coords;
  lv_obj_get_coords(stage, &coords);
  stage_draws++;
  if (lv_area_intersect(&drawn, &layer->_clip_area, &coords)) {
    stage_pixels += lv_area_get_size(&drawn);
  }
}

static void note_render_start(lv_event_t *event) {
  uint64_t *started = lv_event_get_user_data(event);
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  *started = (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec;
}

static void note_render_ready(lv_event_t *event) {
  uint64_t *spent = lv_event_get_user_data(event);
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  spent[1] += (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec - spent[0];
}

static void measure_play_cost(lv_display_t *display, int game, int with_tile) {
  art_decoder_broken = !with_tile;
  ui_games_play_built_in(game);
  wait_for_art();
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  wait_for_art();
  run_for(500);
  uint64_t timing[2] = {0, 0};
  stage_draws = 0;
  stage_pixels = 0;
  lv_obj_add_event_cb(ui_games_stage(), note_stage_draw, LV_EVENT_DRAW_MAIN_BEGIN, NULL);
  lv_display_add_event_cb(display, note_render_start, LV_EVENT_RENDER_START, timing);
  lv_display_add_event_cb(display, note_render_ready, LV_EVENT_RENDER_READY, timing);
  const struct redraw_cost cost = measure_redraw_for(display, 6000);
  lv_display_remove_event_cb_with_user_data(display, note_render_start, timing);
  lv_display_remove_event_cb_with_user_data(display, note_render_ready, timing);
  lv_obj_remove_event_cb(ui_games_stage(), note_stage_draw);
  const uint64_t frames = cost.frames ? (uint64_t)cost.frames : 1;
  fprintf(stderr, "game cost: %s %s FRAMES=%d DIRTY_PX_MEAN=%llu RENDER_US_MEAN=%.1f "
    "STAGE_DRAWS_PER_FRAME=%.3f STAGE_PX_PER_FRAME=%llu\n", art_game_names[game],
    with_tile ? "tile" : "plain", cost.frames, (unsigned long long)(cost.total / frames),
    (double)timing[1] / frames / 1000.0, (double)stage_draws / (double)frames,
    (unsigned long long)(stage_pixels / frames));
  press(UI_KEY_EXIT, 1);
  art_decoder_broken = 0;
}

static void report_cover_cost(lv_display_t *display, int game, const char *phase,
  int duration_ms) {
  uint64_t timing[2] = {0, 0};
  int full = 0;
  lv_display_add_event_cb(display, note_render_start, LV_EVENT_RENDER_START, timing);
  lv_display_add_event_cb(display, note_render_ready, LV_EVENT_RENDER_READY, timing);
  lv_display_add_event_cb(display, note_full_frame, LV_EVENT_RENDER_START, &full);
  const struct redraw_cost cost = measure_redraw_for(display, duration_ms);
  lv_display_remove_event_cb_with_user_data(display, note_render_start, timing);
  lv_display_remove_event_cb_with_user_data(display, note_render_ready, timing);
  lv_display_remove_event_cb_with_user_data(display, note_full_frame, &full);
  const uint64_t frames = cost.frames ? (uint64_t)cost.frames : 1;
  fprintf(stderr, "cover cost: %s %s FRAMES=%d DIRTY_PX_MEAN=%llu DIRTY_PX_MOST=%llu "
    "FULL_FRAMES=%d RENDER_US_MEAN=%.1f\n", art_game_names[game], phase, cost.frames,
    (unsigned long long)(cost.total / frames), (unsigned long long)cost.most, full,
    (double)timing[1] / frames / 1000.0);
}

static void measure_cover_cost(lv_display_t *display, int game) {
  ui_games_play_built_in(game);
  run_for(100);
  wait_for_art();
  report_cover_cost(display, game, "entrance", 1000);
  run_for(500);
  report_cover_cost(display, game, "loop", 10000);
  press(UI_KEY_BACK, 1);
}

static void capture_cover_sequence(lv_display_t *display, const char *directory, int game) {
  char name[64];
  ui_games_play_built_in(game);
  wait_for_art();
  for (int frame = 0; frame < 175; frame++) {
    snprintf(name, sizeof name, "cover-sequence-%03d", frame);
    capture_after(display, directory, name, frame ? 40 : 0);
  }
  press(UI_KEY_BACK, 1);
}

#define GOLF_FIELD_REDRAWS 50

static const int golf_field_holes[] = {2, 7, 13, 18};

static double golf_board_redraw_ms(lv_display_t *display) {
  struct timespec start;
  struct timespec end;
  clock_gettime(CLOCK_MONOTONIC, &start);
  for (int i = 0; i < GOLF_FIELD_REDRAWS; i++) {
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(display);
  }
  clock_gettime(CLOCK_MONOTONIC, &end);
  const double spent = (double)(end.tv_sec - start.tv_sec) * 1000.0 +
    (double)(end.tv_nsec - start.tv_nsec) / 1e6;
  return spent / GOLF_FIELD_REDRAWS;
}

static void hide_golf_field(lv_obj_t *object) {
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) hide_golf_field(lv_obj_get_child(object, i));
  if (object != ui_games_stage() && lv_obj_get_style_bg_image_src(object, 0)) {
    lv_obj_set_style_bg_image_src(object, NULL, 0);
  }
}

static int capture_golf_field(lv_display_t *display, const char *directory) {
  const int with_art = strcmp(getenv("FREETVBOX_GOLF_FIELD"), "off") != 0;
  art_work_directory = directory;
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  game_art_start(&host_art_source);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_play_built_in(4);
  wait_for_art();
  run_for(600);
  pass_game_intro();
  wait_for_art();
  run_for(600);
  expect(ui_games_golf_field_shown(), "golf field: the carpet shows in play");
  if (!with_art) hide_golf_field(lv_screen_active());
  struct golf_game *game = (struct golf_game *)ui_games_golf();
  char name[64];
  for (size_t i = 0; i < sizeof golf_field_holes / sizeof *golf_field_holes; i++) {
    const int hole = golf_field_holes[i] - 1;
    show_golf_mock_hole(game, hole, golf_hole_at(hole));
    label_golf_hole(lv_screen_active(), hole);
    snprintf(name, sizeof name, "golf-field-%s-%02d", with_art ? "carpet" : "flat", hole + 1);
    capture_after(display, directory, name, 0);
    fprintf(stderr, "golf field %s hole %d full redraw: HOST_MS_MEAN=%.3f\n",
      with_art ? "carpet" : "flat", hole + 1, golf_board_redraw_ms(display));
    report_golf_hole_cost(display, game, hole, golf_course_shots[hole][0]);
  }
  for (int hole = 0; hole < GOLF_HOLES; hole++) {
    show_golf_mock_hole(game, hole, golf_hole_at(hole));
    label_golf_hole(lv_screen_active(), hole);
    snprintf(name, sizeof name, "golf-field-%s-hole-%02d", with_art ? "carpet" : "flat", hole + 1);
    capture_after(display, directory, name, 0);
  }
  fprintf(stderr, "golf field %s holds %zu bytes\n", with_art ? "carpet" : "flat",
    game_art_bytes_held());
  expect(!ui_games_golf_line_overflow(), "golf field: the line points last every hole");
  press(UI_KEY_EXIT, 1);
  wait_for_art();
  expect(!game_art_bytes_held(), "golf field: Exit frees the art");
  return failures ? 1 : 0;
}

static int env_is(const char *name, const char *value);

#define RUNNER_ART_STEER_MS 4000
#define RUNNER_ART_COST_MS 20000
#define RUNNER_ART_CLIP_FRAMES 125
#define RUNNER_ART_CLIP_ZONE 40
#define RUNNER_ART_CLIP_CRASH 80
#define RUNNER_ART_CLIP_LEAD_MS 2000
#define RUNNER_ART_CLIP_MS 40
#define RUNNER_ART_COURSE_METRES 9010
#define RUNNER_ART_LEAK_CYCLES 10
#define RUNNER_ART_SLOW_STEP_MS 80

static const int runner_art_metres[] = {10, 3010, 6010, 7010, 9010};

static void open_runner_with_art(void) {
  ui_games_play_built_in(3);
  wait_for_art();
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  wait_for_art();
  run_for(200);
}

#define RUNNER_ART_FRAME_LIMIT 2000

struct frame_times {
  uint64_t started;
  int count;
  uint32_t spent_us[RUNNER_ART_FRAME_LIMIT];
};

static void note_frame_start(lv_event_t *event) {
  struct frame_times *times = lv_event_get_user_data(event);
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  times->started = (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec;
}

static void note_frame_ready(lv_event_t *event) {
  struct frame_times *times = lv_event_get_user_data(event);
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  const uint64_t ended = (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec;
  if (times->count < RUNNER_ART_FRAME_LIMIT) {
    times->spent_us[times->count++] = (uint32_t)((ended - times->started) / 1000u);
  }
}

static int compare_frame_us(const void *a, const void *b) {
  const uint32_t left = *(const uint32_t *)a;
  const uint32_t right = *(const uint32_t *)b;
  return (left > right) - (left < right);
}

static void report_runner_art_cost(lv_display_t *display, const char *look, int zone) {
  static struct frame_times times;
  times.count = 0;
  struct redraw_cost cost = {0, 0, 0};
  const struct runner_game *game = ui_games_runner();
  const float scenery_before = game->scenery;
  lv_display_add_event_cb(display, note_redraw, LV_EVENT_RENDER_START, &cost);
  lv_display_add_event_cb(display, note_frame_start, LV_EVENT_RENDER_START, &times);
  lv_display_add_event_cb(display, note_frame_ready, LV_EVENT_RENDER_READY, &times);
  parallax_steer_for((struct runner_game *)game, RUNNER_ART_COST_MS);
  lv_display_remove_event_cb_with_user_data(display, note_redraw, &cost);
  lv_display_remove_event_cb_with_user_data(display, note_frame_start, &times);
  lv_display_remove_event_cb_with_user_data(display, note_frame_ready, &times);
  const uint64_t frames = cost.frames ? (uint64_t)cost.frames : 1;
  uint64_t total_us = 0;
  for (int i = 0; i < times.count; i++) total_us += times.spent_us[i];
  qsort(times.spent_us, (size_t)times.count, sizeof times.spent_us[0], compare_frame_us);
  const int count = times.count ? times.count : 1;
  const float speed = (game->scenery - scenery_before) * 2 * 1000.0f / RUNNER_ART_COST_MS;
  fprintf(stderr, "runner art cost: %s zone %d FRAMES=%d DIRTY_PX_MEAN=%llu DIRTY_PX_MOST=%llu "
    "RENDER_US_MEAN=%.1f RENDER_US_P95=%u RENDER_US_MOST=%u FULL_REDRAW_MS=%.3f "
    "UNITS_PER_S=%.0f\n", look, zone, cost.frames, (unsigned long long)(cost.total / frames),
    (unsigned long long)cost.most, (double)total_us / count,
    times.spent_us[count * 95 / 100 < count ? count * 95 / 100 : count - 1],
    times.count ? times.spent_us[times.count - 1] : 0, golf_board_redraw_ms(display),
    (double)speed);
}

static void stage_runner_art_course(struct runner_game *game, float shift);

static void capture_runner_art_clip_frames(lv_display_t *display, const char *directory,
  struct runner_game *game, int first, int last) {
  char name[64];
  for (int i = first; i < last; i++) {
    if (parallax_held_shields && runner_press_due(game)) press(UI_KEY_OK, 1);
    if (parallax_held_shields) game->shields = parallax_held_shields;
    game->lives = RUNNER_START_LIVES;
    snprintf(name, sizeof name, "runner-art-clip-%03d", i);
    capture_after(display, directory, name, RUNNER_ART_CLIP_MS);
  }
}

static void capture_runner_art_clip(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  parallax_start(game, 5, 10);
  parallax_steer_for(game, RUNNER_ART_CLIP_LEAD_MS);
  parallax_held_shields = 1;
  capture_runner_art_clip_frames(display, directory, game, 0, RUNNER_ART_CLIP_ZONE);
  parallax_start(game, 5, 7010);
  parallax_steer_for(game, RUNNER_ART_CLIP_LEAD_MS);
  capture_runner_art_clip_frames(display, directory, game, RUNNER_ART_CLIP_ZONE,
    RUNNER_ART_CLIP_CRASH);
  parallax_held_shields = 0;
  stage_runner(game, 3010);
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 260.0f, RUNNER_CHIP, RUNNER_STACK, 2,
    0});
  capture_runner_art_clip_frames(display, directory, game, RUNNER_ART_CLIP_CRASH,
    RUNNER_ART_CLIP_FRAMES);
}

static void check_runner_hero_respawn(struct runner_game *game) {
  parallax_start(game, 17, 3010);
  run_for(500);
  game->respawn_ms = 600;
  run_for(100);
  expect(!ui_games_runner_hero_shown(), "runner art: the runner sprite hides after a crash");
  run_for(100);
  expect(game->respawn_ms && ui_games_runner_hero_shown() && ui_games_runner_beam_shown(),
    "runner art: the runner sprite beams back in before the respawn ends");
  run_for(900);
  expect(!game->respawn_ms && ui_games_runner_hero_shown(),
    "runner art: the runner sprite comes back after the respawn");
}

#define RUNNER_BEAM_CLIP_FRAMES 50
#define RUNNER_BEAM_CLIP_MS 40

static void capture_runner_beam_clip(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  runner_start(game, 9);
  runner_beam_in(game);
  char name[64];
  for (int i = 0; i < RUNNER_BEAM_CLIP_FRAMES; i++) {
    if (runner_press_due(game)) press(UI_KEY_OK, 1);
    snprintf(name, sizeof name, "runner-beam-clip-%03d", i);
    capture_after(display, directory, name, i ? RUNNER_BEAM_CLIP_MS : 0);
  }
}

#define RUNNER_EFFECTS_FRAMES 40
#define RUNNER_EFFECTS_MS 40

static void capture_runner_effects_scene(lv_display_t *display, const char *directory,
  struct runner_game *game, const char *scene) {
  stage_runner(game, 300);
  game->lives = strcmp(scene, "last-life") ? RUNNER_START_LIVES : 1;
  game->shields = strcmp(scene, "shield") ? 0 : 1;
  if (!strcmp(scene, "pop")) add_staged_chip(game, RUNNER_X + 160.0f, 0, RUNNER_YELLOW_CHIP);
  else add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 200.0f, RUNNER_CHIP,
    RUNNER_STACK, 2, 0});
  char name[64];
  for (int i = 0; i < RUNNER_EFFECTS_FRAMES; i++) {
    snprintf(name, sizeof name, "runner-effects-%s-%03d", scene, i);
    capture_after(display, directory, name, RUNNER_EFFECTS_MS);
  }
}

static void capture_runner_effects_clip(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  static const char *const scenes[] = {"death", "shield", "pop", "last-life"};
  run_for(RUNNER_START_MS + 200);
  for (size_t i = 0; i < sizeof scenes / sizeof *scenes; i++) {
    capture_runner_effects_scene(display, directory, game, scenes[i]);
  }
}

static void check_runner_art_beam(lv_display_t *display, const char *directory, const char *look) {
  const struct runner_game *game = ui_games_runner();
  char name[64];
  expect(!game->running && ui_games_runner_beam_shown() && ui_games_runner_shown(),
    "runner art: the runner beams in after the cover");
  snprintf(name, sizeof name, "runner-art-%s-beam-falling", look);
  capture_after(display, directory, name, RUNNER_BEAM_FALLING_MS - 200);
  snprintf(name, sizeof name, "runner-art-%s-beam-landed", look);
  capture_after(display, directory, name, RUNNER_BEAM_LANDED_MS - RUNNER_BEAM_FALLING_MS);
  run_for(RUNNER_START_MS - RUNNER_BEAM_LANDED_MS + 20);
  expect(game->running && !ui_games_runner_beam_shown() && ui_games_runner_shown(),
    "runner art: the run starts by itself after the beam");
}

#define RUNNER_ART_DEATH_FRAMES 8
#define RUNNER_ART_DEATH_STEP_MS 75

static void stage_runner_art_course(struct runner_game *game, float shift) {
  stage_runner(game, RUNNER_ART_COURSE_METRES);
  game->zone = 9;
  game->course_zone = 10;
  game->zone_post = RUNNER_X + 640 + shift;
  game->best_metres = RUNNER_ART_COURSE_METRES + 13;
  game->shields = 2;
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 110 + shift, RUNNER_SPRING_WIDTH,
    RUNNER_SPRING, 0, 0});
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 260 + shift, RUNNER_CHIP,
    RUNNER_STACK, 1, 0});
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 340 + shift, 140, RUNNER_BAR, 0, 0});
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 540 + shift, RUNNER_CHIP,
    RUNNER_STACK, 3, 0});
  game->portal = (struct runner_portal){RUNNER_X + 720 + shift, RUNNER_RING_LOW,
    RUNNER_RING_LOW + RUNNER_PORTAL_LIFT, 1, 0};
  const float meets = RUNNER_X + 250 + shift;
  game->rope = (struct runner_rope){meets + RUNNER_ROPE_LENGTH * sinf(RUNNER_ROPE_SWING),
    -RUNNER_ROPE_SWING, meets, 0, 1, 0, 0};
  add_staged_chip(game, RUNNER_X + 190 + shift, 110, RUNNER_SHIELD_CHIP);
  for (int i = 0; i < 4; i++) {
    add_staged_chip(game, RUNNER_X + 380 + shift + 50.0f * (float)i, 160, RUNNER_YELLOW_CHIP);
  }
}

static void capture_runner_art_course(lv_display_t *display, const char *directory,
  struct runner_game *game, const char *look) {
  stage_runner(game, RUNNER_ART_COURSE_METRES);
  const float shift = V3_BUSY_WAIT_MS / 1000.0f * runner_speed(game);
  stage_runner_art_course(game, shift);
  ui_games_runner_settle_score();
  char name[64];
  snprintf(name, sizeof name, "runner-art-%s-course", look);
  capture_after(display, directory, name, V3_BUSY_WAIT_MS);
}

static int runner_shield_gone(const struct runner_game *game) {
  return game->shields == 0;
}

static int runner_chips_taken(const struct runner_game *game) {
  for (int i = 0; i < RUNNER_PICKUPS; i++) {
    if (game->pickups[i].shown) return 0;
  }
  return 1;
}

static void capture_runner_art_moment(lv_display_t *display, const char *directory,
  const char *look, const char *moment, int wait_ms) {
  char name[64];
  snprintf(name, sizeof name, "runner-art-%s-%s", look, moment);
  capture_after(display, directory, name, wait_ms);
}

static void capture_runner_art_death(lv_display_t *display, const char *directory,
  struct runner_game *game, const char *look) {
  stage_runner(game, 300);
  game->lives = RUNNER_START_LIVES;
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 200.0f, RUNNER_CHIP, RUNNER_STACK, 2,
    0});
  wait_for_runner(runner_hurt, 3000);
  for (int frame = 0; frame < RUNNER_ART_DEATH_FRAMES; frame++) {
    char moment[32];
    snprintf(moment, sizeof moment, "death-%d", frame + 1);
    capture_runner_art_moment(display, directory, look, moment,
      frame ? RUNNER_ART_DEATH_STEP_MS : 30);
  }
  run_for(1600);
  stage_runner(game, 300);
  game->lives = RUNNER_START_LIVES;
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 120.0f, 300.0f, RUNNER_CHASM, 0, 0});
  wait_for_runner(runner_hurt, 4000);
  capture_runner_art_moment(display, directory, look, "fall", 250);
  run_for(1600);
}

static void capture_runner_art_moments(lv_display_t *display, const char *directory,
  struct runner_game *game, const char *look) {
  capture_runner_art_death(display, directory, game, look);
  stage_runner(game, 300);
  game->shields = 1;
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 200.0f, RUNNER_CHIP, RUNNER_STACK, 2,
    0});
  wait_for_runner(runner_shield_gone, 3000);
  capture_runner_art_moment(display, directory, look, "shatter", 120);
  run_for(1200);
  stage_runner(game, 300);
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 120.0f, RUNNER_SPRING_WIDTH,
    RUNNER_SPRING, 0, 0});
  wait_for_runner(runner_sprung, 2000);
  capture_runner_art_moment(display, directory, look, "spring", 10);
  wait_for_runner(runner_sprung_landed, 3000);
  capture_runner_art_moment(display, directory, look, "dust", 60);
  stage_runner(game, 300);
  add_staged_chip(game, RUNNER_X + 160.0f, 0, RUNNER_YELLOW_CHIP);
  wait_for_runner(runner_chips_taken, 2000);
  capture_runner_art_moment(display, directory, look, "sparkle", 80);
  const int low = v3_find_phrase(v3_has_low_flyer, 3000);
  v3_start(game, 3000, low, low);
  const float speed = runner_speed(game);
  while (game->flyers[0].x + RUNNER_FLYER_SIZE / 2 > RUNNER_X + RUNNER_SIZE / 2 + 0.64f * speed) {
    run_for(10);
  }
  press(UI_KEY_OK, 1);
  wait_for_runner(v3_bounced, 2000);
  capture_runner_art_moment(display, directory, look, "bounce", 60);
}

static void report_runner_death_cost(lv_display_t *display, struct runner_game *game,
  const char *look) {
  stage_runner(game, 3010);
  game->lives = RUNNER_START_LIVES;
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 200.0f, RUNNER_CHIP, RUNNER_STACK, 2,
    0});
  const struct redraw_cost cost = measure_redraw_for(display, 1600);
  const uint64_t frames = cost.frames ? (uint64_t)cost.frames : 1;
  fprintf(stderr, "runner art cost: %s death FRAMES=%d DIRTY_PX_MEAN=%llu DIRTY_PX_MOST=%llu\n",
    look, cost.frames, (unsigned long long)(cost.total / frames), (unsigned long long)cost.most);
}

static void exercise_runner_skins(void) {
  struct runner_game *game = (struct runner_game *)ui_games_runner();
  stage_runner_art_course(game, 0);
  const int lives = game->lives;
  run_for(1200);
  stage_runner(game, 300);
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 200.0f, RUNNER_CHIP, RUNNER_STACK, 2,
    0});
  run_for(1500);
  expect(game->lives < lives, "runner art: each staged play ends in a crash");
}

static int capture_runner_art(lv_display_t *display, const char *directory) {
  const int with_art = !env_is("FREETVBOX_RUNNER_ART", "off");
  const char *look = with_art ? "art" : "now";
  art_work_directory = directory;
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  game_art_start(&host_art_source);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  __atomic_store_n(&art_skips_runner, !with_art, __ATOMIC_RELEASE);
  open_runner_with_art();
  expect(ui_games_runner_art_shown() == with_art, "runner art: the art shows only when it loads");
  expect(ui_games_tile_shown(), "runner art: the edge tile shows with or without the Runner art");
  fprintf(stderr, "runner art: %s holds %zu bytes\n", look, game_art_bytes_held());
  fprintf(stderr, "runner art: %s pit colour 0x%06x\n", look, ui_games_runner_pit_colour());
  expect(with_art || ui_games_runner_pit_colour() == COLOUR_SURFACE_1,
    "runner art: with no art the pits keep today's colour");
  struct runner_game *game = (struct runner_game *)ui_games_runner();
  if (env_is("FREETVBOX_RUNNER_ART_CLIP", "effects")) {
    capture_runner_effects_clip(display, directory, game);
    return failures ? 1 : 0;
  }
  if (env_is("FREETVBOX_RUNNER_ART_CLIP", "beam")) {
    capture_runner_beam_clip(display, directory, game);
    return failures ? 1 : 0;
  }
  check_runner_art_beam(display, directory, look);
  game->best_metres = 0;
  if (env_is("FREETVBOX_RUNNER_ART_CLIP", "1")) {
    capture_runner_art_clip(display, directory, game);
    return failures ? 1 : 0;
  }
  char name[64];
  for (size_t i = 0; i < sizeof runner_art_metres / sizeof *runner_art_metres; i++) {
    parallax_start(game, 17, runner_art_metres[i]);
    parallax_steer_for(game, RUNNER_ART_STEER_MS);
    snprintf(name, sizeof name, "runner-art-%s-zone-%d", look, game->zone);
    capture_after(display, directory, name, 0);
    report_runner_art_cost(display, look, game->zone);
    if (!with_art) continue;
    parallax_start(game, 17, runner_art_metres[i]);
    ui_games_runner_hold_skyline(1);
    parallax_steer_for(game, RUNNER_ART_STEER_MS);
    report_runner_art_cost(display, "art, skyline held", game->zone);
    ui_games_runner_hold_skyline(0);
    parallax_start(game, 17, runner_art_metres[i]);
    ui_games_runner_space_skyline(RUNNER_ART_SLOW_STEP_MS);
    parallax_steer_for(game, RUNNER_ART_STEER_MS);
    report_runner_art_cost(display, "art, skyline every 80 ms", game->zone);
    ui_games_runner_space_skyline(0);
  }
  v3_mock_busy(display, directory, game);
  for (size_t i = 0; i < sizeof runner_art_metres / sizeof *runner_art_metres; i++) {
    parallax_start(game, 17, runner_art_metres[i]);
    parallax_held_shields = 2;
    parallax_steer_for(game, RUNNER_ART_STEER_MS);
    snprintf(name, sizeof name, "%s, shield held", look);
    report_runner_art_cost(display, name, game->zone);
    parallax_held_shields = 0;
  }
  capture_runner_art_course(display, directory, game, look);
  capture_runner_art_moments(display, directory, game, look);
  report_runner_death_cost(display, game, look);
  if (with_art) check_runner_hero_respawn(game);
  parallax_start(game, 9, 0);
  run_for(3000);
  fprintf(stderr, "runner art: %s frames that differ from a full redraw: %d of 200\n", look,
    runner_frames_differ(display, 200));
  press(UI_KEY_EXIT, 1);
  wait_for_art();
  expect(!game_art_bytes_held(), "runner art: Exit frees the art");
  __atomic_store_n(&art_skips_runner, 0, __ATOMIC_RELEASE);
  return failures ? 1 : 0;
}

static int runner_shield_used(const struct runner_game *game) {
  return game->shields < RUNNER_MOST_SHIELDS;
}

static void open_game_with_art(int game) {
  ui_games_play_built_in(game);
  wait_for_art();
  run_for(COVER_OK_GUARD_MS);
  for (int tries = 0; tries < 10 && ui_games_intro_open(); tries++) {
    press(UI_KEY_OK, 1);
    run_for(300);
  }
  wait_for_art();
  run_for(200);
}

static void close_game_with_art(void) {
  press(UI_KEY_EXIT, 1);
  wait_for_art();
}

static void capture_hud_frame(lv_display_t *display, const char *directory, const char *look,
  const char *moment, int wait_ms) {
  char name[64];
  snprintf(name, sizeof name, "hud-%s-%s", look, moment);
  capture_after(display, directory, name, wait_ms);
}

static void capture_snake_hud(lv_display_t *display, const char *directory, const char *look) {
  static const int lives[] = {SNAKE_START_LIVES, SNAKE_MOST_LIVES, SNAKE_START_LIVES - 1,
    SNAKE_START_LIVES, SNAKE_START_LIVES};
  static const int bumpers[] = {SNAKE_START_BUMPERS, SNAKE_START_BUMPERS, SNAKE_START_BUMPERS,
    SNAKE_START_BUMPERS - 1, SNAKE_MOST_BUMPERS};
  static const char *const moments[] = {"snake", "snake-extra", "snake-below",
    "snake-bumper-used", "snake-bumpers-most"};
  for (int i = 0; i < 5; i++) {
    open_game_with_art(0);
    ((struct snake_game *)ui_games_snake())->lives = lives[i];
    ((struct snake_game *)ui_games_snake())->bumpers = bumpers[i];
    ui_games_jump_to_stage(12, 0);
    capture_hud_frame(display, directory, look, moments[i], 300);
    close_game_with_art();
  }
}

static void capture_golf_gauge_levels(lv_display_t *display, const char *directory,
  const char *look, const struct golf_game *game) {
  static const int notches[] = {0, 1, GOLF_POWER_NOTCHES / 2, GOLF_POWER_NOTCHES};
  static const char *const moments[] = {"golf-gauge-0", "golf-gauge-3", "golf-gauge-50",
    "golf-gauge-100"};
  lv_area_t box;
  lv_obj_get_coords(lv_obj_get_parent(ui_games_golf_power_fill()), &box);
  fprintf(stderr, "golf gauge box: %d %d %d %d\n", (int)box.x1, (int)box.y1, (int)box.x2,
    (int)box.y2);
  for (int i = 0; i < 4; i++) {
    wait_for_golf_notch(game, notches[i]);
    capture_hud_frame(display, directory, look, moments[i], 0);
  }
}

struct gauge_cost {
  lv_area_t box;
  uint64_t total;
  uint64_t most;
};

static void note_gauge_redraw(lv_event_t *event) {
  struct gauge_cost *cost = lv_event_get_user_data(event);
  const lv_display_t *shown = lv_event_get_target(event);
  uint64_t dirty = 0;
  for (uint32_t i = 0; i < shown->inv_p; i++) {
    lv_area_t overlap;
    if (shown->inv_area_joined[i]) continue;
    if (lv_area_intersect(&overlap, &shown->inv_areas[i], &cost->box)) {
      dirty += lv_area_get_size(&overlap);
    }
  }
  cost->total += dirty;
  if (dirty > cost->most) cost->most = dirty;
}

static void measure_golf_gauge(lv_display_t *display, const char *look) {
  struct gauge_cost cost = {{0}, 0, 0};
  lv_obj_get_coords(lv_obj_get_parent(ui_games_golf_power_fill()), &cost.box);
  lv_area_increase(&cost.box, 0, ui_px(40));
  lv_display_add_event_cb(display, note_gauge_redraw, LV_EVENT_RENDER_START, &cost);
  double total_ms = 0;
  double most_ms = 0;
  const int frames = 160;
  for (int frame = 0; frame < frames; frame++) {
    struct timespec start;
    struct timespec end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    run_for(20);
    clock_gettime(CLOCK_MONOTONIC, &end);
    const double ms = (double)(end.tv_sec - start.tv_sec) * 1000.0 +
      (double)(end.tv_nsec - start.tv_nsec) / 1e6;
    total_ms += ms;
    most_ms = ms > most_ms ? ms : most_ms;
  }
  lv_display_remove_event_cb_with_user_data(display, note_gauge_redraw, &cost);
  fprintf(stderr, "golf gauge cost %s: FRAMES=%d GAUGE_DIRTY_PX_MEAN=%llu GAUGE_DIRTY_PX_MOST=%llu "
    "STEP_MS_MEAN=%.3f STEP_MS_MOST=%.3f\n", look, frames,
    (unsigned long long)(cost.total / (uint64_t)frames), (unsigned long long)cost.most,
    total_ms / frames, most_ms);
}

static void capture_golf_hud(lv_display_t *display, const char *directory, const char *look) {
  open_game_with_art(4);
  const struct golf_game *game = ui_games_golf();
  if (getenv("FREETVBOX_GOLF_GAUGE_COST")) measure_golf_gauge(display, look);
  wait_for_golf_notch(game, 6);
  capture_hud_frame(display, directory, look, "golf-power", 0);
  capture_golf_gauge_levels(display, directory, look, game);
  for (int shot = 0; shot < GOLF_STROKE_CAP && game->phase == GOLF_AIMING; shot++) {
    const struct golf_shot planned = golf_course_shots[0][shot];
    aim_golf(game, planned.notch ? planned.aim : game->aim_degrees);
    wait_for_golf_notch(game, planned.notch ? planned.notch : 1);
    press(UI_KEY_OK, 1);
    roll_golf(display, directory, 0);
  }
  capture_hud_frame(display, directory, look, "golf-holed", GOLF_HOLED_SHOWN_MS);
  close_game_with_art();
}

static const int free_play_games[] = {0, 1, 2, 3, 5};
static const char *const free_play_game_names[] = {"snake", "tennis", "bricks", "runner", "racer"};

static void capture_free_play_options(lv_display_t *display, const char *directory) {
  set_game_choices(1, GAME_DIFFICULTY_HARD, 0, 0);
  ui_games_play_built_in(1);
  wait_for_cover();
  wait_for_art();
  run_for(1000);
  press(UI_KEY_YELLOW, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  expect(ui_game_options_chosen().difficulty == GAME_DIFFICULTY_FREE_PLAY,
    "free play: Free play follows Hard");
  capture(display, directory, "free-play-a-options");
  press(UI_KEY_OK, 1);
  expect(ui_settings_game_choices(1).difficulty == GAME_DIFFICULTY_FREE_PLAY,
    "free play: OK saves Free play");
  capture(display, directory, "free-play-b-intro");
  press(UI_KEY_EXIT, 1);
  ui_games_play_built_in(4);
  wait_for_cover();
  press(UI_KEY_YELLOW, 1);
  press(UI_KEY_DOWN, 1);
  int golf_offers_free_play = 0;
  for (int i = 0; i < GAME_DIFFICULTY_COUNT; i++) {
    press(UI_KEY_LEFT, 1);
    golf_offers_free_play |= ui_game_options_chosen().difficulty == GAME_DIFFICULTY_FREE_PLAY;
  }
  expect(!golf_offers_free_play, "free play: Mini golf has no Free play");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_EXIT, 1);
  ui_show_home();
}

static void capture_free_play_huds(lv_display_t *display, const char *directory) {
  char name[64];
  for (int simple = 0; simple < 2; simple++) {
    for (size_t i = 0; i < sizeof free_play_games / sizeof *free_play_games; i++) {
      set_game_choices(free_play_games[i], GAME_DIFFICULTY_FREE_PLAY, simple, 0);
      if (free_play_games[i] == 5) ui_games_set_racer_seed(RACER_CAPTURE_SEED);
      open_game_with_art(free_play_games[i]);
      expect(game_difficulty() == GAME_DIFFICULTY_FREE_PLAY, "free play: the game plays Free play");
      if (!simple) expect(ui_game_mark(UI_MARK_UNLIMITED) != NULL,
        "free play: Detailed has the painted infinity mark");
      snprintf(name, sizeof name, "free-play-hud-%s-%s", simple ? "simple" : "detailed",
        free_play_game_names[i]);
      capture_after(display, directory, name, 800);
      close_game_with_art();
    }
  }
}

static void capture_free_play_end(lv_display_t *display, const char *directory) {
  set_game_choices(0, GAME_DIFFICULTY_FREE_PLAY, 0, 0);
  open_game_with_art(0);
  ui_games_jump_to_stage(12, 0);
  run_for(300);
  press(UI_KEY_BACK, 1);
  run_for(300);
  expect(text_shown(lv_screen_active(), "Paused · Free play"), "free play: the pause sheet names it");
  capture(display, directory, "free-play-c-paused");
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
  run_for(1200);
  expect(text_shown(lv_screen_active(), "Free play · no best saved"),
    "free play: Quit shows the end card with no best");
  capture(display, directory, "free-play-d-well-played");
  press(UI_KEY_BACK, 1);
  wait_for_art();
  expect(!ui_games_intro_open(), "free play: Back on the end card goes to Games");
}

static void capture_free_play_tennis(lv_display_t *display, const char *directory) {
  set_game_choices(1, GAME_DIFFICULTY_FREE_PLAY, 0, 0);
  open_game_with_art(1);
  run_for(500);
  lose_tennis_point(12, TENNIS_WINNING_SCORE + 1);
  run_for(2500);
  const struct tennis_game *tennis = ui_games_tennis();
  expect(!tennis->over && tennis->match == 1 && tennis->scores[TENNIS_COMPUTER] == 9 &&
    !text_starts_shown(lv_screen_active(), "Match"),
    "free play: Tennis counts on past 7 in one match, with no Match pill");
  capture(display, directory, "free-play-g-tennis-12-9");
  press(UI_KEY_BACK, 1);
  run_for(300);
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
  run_for(1200);
  expect(text_shown(lv_screen_active(), "Free play · no best saved") &&
    text_shown(lv_screen_active(), "Score 12–9"),
    "free play: Quit in Tennis shows the end card with the score");
  capture(display, directory, "free-play-h-tennis-well-played");
  close_game_with_art();
}

static int free_play_paused(void) {
  return text_shown(lv_screen_active(), "Paused · Free play");
}

static void check_free_play_idle_pause(lv_display_t *display, const char *directory) {
  set_game_choices(3, GAME_DIFFICULTY_FREE_PLAY, 1, 0);
  open_game_with_art(3);
  for (int waited = 0; waited < 120000 && !free_play_paused(); waited += 250) run_for(250);
  expect(free_play_paused(), "free play: Runner pauses after 3 crashes with no key press");
  capture(display, directory, "free-play-i-runner-idle-pause");
  close_game_with_art();
}

static void capture_free_play_setting(lv_display_t *display, const char *directory) {
  ui_show_home();
  open_games_settings_with_games_in_rail();
  focus_settings_row(ROW_GAMES_FREE_PLAY);
  capture(display, directory, "free-play-e-settings-games");
  open_settings_row(ROW_GAMES_FREE_PLAY, "Allow free play");
  capture(display, directory, "free-play-f-settings-row");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(!ui_settings_free_play_allowed() &&
    ui_settings_game_choices(0).difficulty == GAME_DIFFICULTY_EASY,
    "free play: turning it off moves games back to Easy");
  ui_set_games_free_play(1);
  ui_show_home();
}

static void check_free_play(lv_display_t *display, const char *directory) {
  ui_set_game_tips_seen(ALL_GAME_TIPS_SEEN);
  reset_game_choices();
  ui_set_games_free_play(1);
  capture_free_play_options(display, directory);
  capture_free_play_huds(display, directory);
  capture_free_play_end(display, directory);
  capture_free_play_tennis(display, directory);
  check_free_play_idle_pause(display, directory);
  capture_free_play_setting(display, directory);
  reset_game_choices();
}

static int capture_hud_marks(lv_display_t *display, const char *directory) {
  const int with_art = !env_is("FREETVBOX_HUD_MARKS", "off");
  const char *look = with_art ? "art" : "plain";
  art_work_directory = directory;
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    with_art ? game_art_load : NULL, with_art ? game_art_drop : NULL, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  game_art_start(&host_art_source);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  capture_snake_hud(display, directory, look);
  open_game_with_art(1);
  ui_games_jump_to_stage(2, 0);
  capture_hud_frame(display, directory, look, "tennis", 600);
  close_game_with_art();
  open_game_with_art(2);
  ui_games_jump_to_stage(2, 0);
  capture_hud_frame(display, directory, look, "bricks", 600);
  close_game_with_art();
  ui_games_set_racer_seed(RACER_CAPTURE_SEED);
  open_game_with_art(5);
  capture_hud_frame(display, directory, look, "racer", 600);
  close_game_with_art();
  capture_golf_hud(display, directory, look);
  expect(!game_art_bytes_held(), "hud marks: Exit frees the art");
  return failures ? 1 : 0;
}

static int runner_life_lost(const struct runner_game *game) {
  return game->lives < RUNNER_START_LIVES;
}

static int runner_respawned(const struct runner_game *game) {
  return !game->respawn_ms && game->grounded;
}

static void refresh_runner_header(struct runner_game *game) {
  add_staged_chip(game, RUNNER_X + 80.0f, 0, RUNNER_YELLOW_CHIP);
  wait_for_runner(runner_chips_taken, 2000);
}

static void capture_runner_lives_marks(lv_display_t *display, const char *directory,
  struct runner_game *game) {
  stage_runner(game, 300);
  game->lives = RUNNER_MOST_LIVES;
  game->shields = RUNNER_MOST_SHIELDS;
  refresh_runner_header(game);
  capture_after(display, directory, "runner-lives-extra", 300);
  stage_runner(game, 300);
  game->lives = RUNNER_START_LIVES;
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 200.0f, RUNNER_CHIP, RUNNER_STACK, 2,
    0});
  wait_for_runner(runner_life_lost, 3000);
  wait_for_runner(runner_respawned, 3000);
  game->shields = RUNNER_MOST_SHIELDS;
  refresh_runner_header(game);
  capture_after(display, directory, "runner-lives-below", 300);
}

static int capture_runner_shield_marks(lv_display_t *display, const char *directory) {
  const int with_art = !env_is("FREETVBOX_RUNNER_SHIELD_MARKS", "off");
  art_work_directory = directory;
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  game_art_start(&host_art_source);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  __atomic_store_n(&art_skips_runner, !with_art, __ATOMIC_RELEASE);
  open_runner_with_art();
  expect(ui_games_runner_art_shown() == with_art, "shield marks: the art shows only when it loads");
  struct runner_game *game = (struct runner_game *)ui_games_runner();
  game->best_metres = 0;
  parallax_start(game, 17, runner_art_metres[1]);
  parallax_held_shields = RUNNER_MOST_SHIELDS;
  parallax_steer_for(game, RUNNER_ART_STEER_MS);
  parallax_held_shields = 0;
  capture_after(display, directory, "runner-shield-marks-held", 0);
  stage_runner(game, 300);
  game->shields = RUNNER_MOST_SHIELDS;
  add_staged_hazard(game, (struct runner_hazard){RUNNER_X + 200.0f, RUNNER_CHIP, RUNNER_STACK, 2,
    0});
  wait_for_runner(runner_shield_used, 3000);
  capture_after(display, directory, "runner-shield-marks-used", 20);
  capture_runner_lives_marks(display, directory, game);
  press(UI_KEY_EXIT, 1);
  wait_for_art();
  __atomic_store_n(&art_skips_runner, 0, __ATOMIC_RELEASE);
  return failures ? 1 : 0;
}

static void check_runner_art_leaks(void) {
  open_runner_with_art();
  expect(ui_games_runner_art_shown(), "runner art: the art shows in play");
  press(UI_KEY_EXIT, 1);
  wait_for_art();
  const size_t heap_before = heap_in_use();
  const size_t lvgl_before = lvgl_heap_in_use();
  for (int cycle = 0; cycle < RUNNER_ART_LEAK_CYCLES; cycle++) {
    open_runner_with_art();
    exercise_runner_skins();
    press(UI_KEY_EXIT, 1);
    wait_for_art();
  }
  const long heap_change = (long)heap_in_use() - (long)heap_before;
  const long lvgl_change = (long)lvgl_heap_in_use() - (long)lvgl_before;
  fprintf(stderr, "runner art leak check: %d plays, heap change %ld bytes, LVGL heap change %ld "
    "bytes, art held %zu bytes\n", RUNNER_ART_LEAK_CYCLES, heap_change, lvgl_change,
    game_art_bytes_held());
  expect(labs(lvgl_change) < 4 * 1024 && !game_art_bytes_held(),
    "runner art: plays with art leave the LVGL heap flat and hold no art");
}

static void check_plain_options(lv_display_t *display, const char *directory, int game) {
  press(UI_KEY_YELLOW, 1);
  press(UI_KEY_RIGHT, 1);
  char check[128];
  snprintf(check, sizeof check, "plain look: %s offers Simple graphics only",
    art_game_names[game]);
  expect(ui_game_options_showing() && !strcmp(ui_game_options_graphics(), "Simple") &&
    !text_shown(lv_screen_active(), "Detailed"), check);
  if (game == 1) capture(display, directory, "plain-options-tennis");
  press(UI_KEY_OK, 1);
  run_for(400);
}

static void check_plain_game(lv_display_t *display, const char *directory, int game) {
  char check[128];
  char name[64];
  __atomic_store_n(&art_decodes, 0, __ATOMIC_RELEASE);
  ui_games_play_built_in(game);
  snprintf(check, sizeof check, "plain look: %s opens the plain cover at once",
    art_game_names[game]);
  expect(ui_games_intro_open() && ui_game_intro_plain() && !game_art_busy(), check);
  run_for(600);
  snprintf(name, sizeof name, "plain-cover-%s", art_game_names[game]);
  capture(display, directory, name);
  check_plain_options(display, directory, game);
  pass_game_intro();
  run_for(1500);
  snprintf(name, sizeof name, "plain-play-%s", art_game_names[game]);
  capture(display, directory, name);
  snprintf(check, sizeof check, "plain look: %s plays with no art decoded", art_game_names[game]);
  expect(ui_game_playing() && !game_art_bytes_held() &&
    __atomic_load_n(&art_decodes, __ATOMIC_ACQUIRE) == 0, check);
  quit_built_in();
  snprintf(check, sizeof check, "plain look: %s quits and holds no art", art_game_names[game]);
  expect(!ui_game_playing() && !game_art_bytes_held(), check);
}

static int check_plain_look(lv_display_t *display, const char *directory) {
  for (int game = 0; game < GAME_ART_GAMES; game++) check_plain_game(display, directory, game);
  return failures ? 1 : 0;
}

struct hud_shot {
  int game;
  enum game_difficulty difficulty;
  int simple;
  int crowded;
  const char *name;
  int rivals;
};

static const struct hud_shot hud_shots[] = {
  {0, GAME_DIFFICULTY_EASY, 0, 0, "snake-easy-1-rival", 1},
  {1, GAME_DIFFICULTY_NORMAL, 0, 0, "tennis-normal", 0},
  {2, GAME_DIFFICULTY_HARD, 0, 0, "bricks-hard", 0},
  {3, GAME_DIFFICULTY_NORMAL, 0, 0, "runner-normal", 0},
  {4, GAME_DIFFICULTY_NORMAL, 0, 0, "golf-normal", 0},
  {5, GAME_DIFFICULTY_EASY, 0, 0, "racer-easy", 0},
  {2, GAME_DIFFICULTY_HARD, 1, 0, "bricks-hard-simple", 0},
  {1, GAME_DIFFICULTY_FREE_PLAY, 0, 0, "tennis-free-play", 0},
  {0, GAME_DIFFICULTY_NORMAL, 0, 0, "snake-normal-no-best-2-rivals", 2},
  {0, GAME_DIFFICULTY_EASY, 0, 1, "snake-easy-crowded", 2},
  {3, GAME_DIFFICULTY_NORMAL, 0, 1, "runner-normal-crowded", 0},
};

static void set_hud_bests(void) {
  ui_set_game_best("Snake fence level Easy", 28);
  ui_set_game_best("Snake fence level", 0);
  ui_set_game_best("Tennis", 9);
  ui_set_game_best("Bricks Hard", 12400);
  ui_set_game_best("Runner zones", 1670900);
  ui_set_game_best("Mini golf v2", 52);
  ui_set_game_best("Racer Easy", 1240);
}

static void stage_hud_progress(const struct hud_shot *shot) {
  if (shot->game == 0) {
    struct snake_game *snake = ui_games_snake();
    if (shot->crowded) {
      snake->lives = SNAKE_MOST_LIVES;
      snake->bumpers = SNAKE_MOST_BUMPERS;
    }
    ui_games_jump_to_stage(shot->crowded ? 45 : 25, 0);
    if (shot->crowded) {
      snake->fence.sides = 0xf;
      snake->fence.gems_left = 12;
    }
    return;
  }
  if (shot->game == 3) {
    struct runner_game *runner = (struct runner_game *)ui_games_runner();
    runner->zone = 3;
    runner->shields = shot->crowded ? RUNNER_MOST_SHIELDS : 1;
    if (shot->crowded) runner->lives = RUNNER_MOST_LIVES;
    ui_games_jump_to_stage(1, 0);
    return;
  }
  if (shot->game == 1 && shot->difficulty == GAME_DIFFICULTY_FREE_PLAY) {
    lose_tennis_point(12, 9);
    run_for(2500);
    return;
  }
  if (shot->game == 1 || shot->game == 2) ui_games_jump_to_stage(2, 0);
}

static int label_centre_x(const char *text) {
  lv_obj_t *label = find_label(lv_screen_active(), text);
  if (!label) return -1;
  lv_area_t area;
  lv_obj_get_coords(lv_obj_get_parent(label), &area);
  return (area.x1 + area.x2 + 1) / 2;
}

static void check_hud_shot(const struct hud_shot *shot) {
  const int centre = WIDTH / 2;
  if (shot->game == 1 && shot->difficulty != GAME_DIFFICULTY_FREE_PLAY) {
    expect(abs(label_centre_x("Match: 2") - centre) <= 1, "hud: Match: 2 sits centred on the net");
  }
  if (shot->game == 2 && !shot->simple) {
    expect(abs(label_centre_x("Round: 2") - centre) <= 1, "hud: Round: 2 sits centred");
  }
  if (shot->game == 3) {
    expect(abs(label_centre_x("Zone: 3") - centre) <= 1, "hud: Zone: 3 sits centred");
  }
  if (shot->game == 2 && !shot->simple) {
    expect(text_shown(lv_screen_active(), "Hard") &&
      text_shown(lv_screen_active(), "Best: 12,400"), "hud: Bricks shows Hard and its best");
  }
  if (shot->game == 4) {
    expect(text_shown(lv_screen_active(), "Best round: 52"), "hud: Mini golf shows Best round: 52");
  }
  if (shot->difficulty == GAME_DIFFICULTY_FREE_PLAY) {
    expect(text_shown(lv_screen_active(), "Free play") &&
      !text_starts_shown(lv_screen_active(), "Best"), "hud: Free play shows the pill alone");
  }
  if (shot->game == 1 && shot->difficulty == GAME_DIFFICULTY_FREE_PLAY) {
    expect(!text_starts_shown(lv_screen_active(), "Match") &&
      !ui_games_tennis()->over && ui_games_tennis()->scores[TENNIS_COMPUTER] == 10,
      "hud: Tennis Free play shows 12–10 with no Match pill");
  }
  if (shot->game == 0 && shot->rivals) {
    expect(abs(label_centre_x("Rival snakes") - centre) <= 1 &&
      snake_rivals_due(ui_games_snake()->foods_eaten) == shot->rivals,
      "hud: Rival snakes sits centred, with a dot for each rival");
  }
  if (shot->game == 0 && shot->difficulty == GAME_DIFFICULTY_NORMAL) {
    expect(text_shown(lv_screen_active(), "Normal") &&
      !text_starts_shown(lv_screen_active(), "Best"), "hud: with no best, the pill shows alone");
  }
}

static void capture_hud_shot(lv_display_t *display, const char *directory,
  const struct hud_shot *shot) {
  char name[64];
  snprintf(name, sizeof name, "hud-%s", shot->name);
  set_game_choices(shot->game, shot->difficulty, shot->simple, 0);
  if (shot->game == 5) ui_games_set_racer_seed(RACER_CAPTURE_SEED);
  open_game_with_art(shot->game);
  stage_hud_progress(shot);
  run_for(800);
  wait_for_art();
  capture_after(display, directory, name, 200);
  check_hud_shot(shot);
  close_game_with_art();
}

static void capture_hud_shots(lv_display_t *display, const char *directory) {
  ui_set_game_tips_seen(ALL_GAME_TIPS_SEEN);
  ui_set_games_free_play(1);
  set_hud_bests();
  for (size_t i = 0; i < sizeof hud_shots / sizeof *hud_shots; i++) {
    capture_hud_shot(display, directory, &hud_shots[i]);
  }
  reset_game_choices();
}

static int capture_games_art(lv_display_t *display, const char *directory) {
  art_work_directory = directory;
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, note_art_music, ignore_game_pause, game_art_load,
    game_art_drop, NULL, NULL, count_game_sounds};
  ui_set_games_handlers(&handlers);
  ui_set_settings_handlers(&(struct ui_settings_handlers){.set_game_choices = note_game_choices,
    .play_game = note_playing_game});
  game_art_start(&host_art_source);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  if (getenv("FREETVBOX_MODE_THUMBS")) return capture_mode_thumbs(display, directory);
  if (getenv("FREETVBOX_HUD_LEVEL")) {
    capture_hud_shots(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_GAME_OPTIONS")) {
    check_game_options(display, directory);
    check_free_play(display, directory);
    return failures ? 1 : 0;
  }
  if (!host_art_ready()) return check_plain_look(display, directory);
  const char *sequence = getenv("FREETVBOX_COVER_SEQUENCE");
  if (sequence) {
    capture_cover_sequence(display, directory, atoi(sequence));
    return failures ? 1 : 0;
  }
  capture_intros(display, directory);
  check_game_options(display, directory);
  check_cover_motion();
  check_cover_ok_guard();
  check_cover_prompt();
  check_cover_wait();
  check_cover_wait_under_overlays();
  check_back_cancels_art();
  check_late_cover_keeps_play_art();
  check_failed_cover_keeps_play_art();
  check_held_ok();
  check_closed_cover_decode();
  check_cover_under_help();
  check_cover_scene();
  check_watch_closes_cover();
  check_cover_paths_flat();
  check_intro_back();
  check_cover_standby();
  check_intro_fallback(display, directory);
  check_art_leaks();
  check_runner_art_leaks();
  for (int game = 0; game < GAME_ART_GAMES; game++) measure_cover_cost(display, game);
  for (int game = 0; game < GAME_ART_GAMES; game++) {
    measure_play_cost(display, game, 0);
    measure_play_cost(display, game, 1);
  }
  return failures ? 1 : 0;
}

static void check_pin_wait(lv_display_t *display, const char *directory) {
  unlock_from_live_tv();
  type_pin("1234");
  const int row = ui_settings_row();
  go_to_rail(RAIL_GUIDE);
  ui_settings_lock_again();
  unlock_from_live_tv();
  type_pin_keys("1234");
  expect(ui_pin_checking() && ui_pin_showing(), "PIN wait: the last digit starts the check");
  expect(!hint_shown(lv_layer_top(), "OK", "Type the digit") &&
    hint_shown(lv_layer_top(), "Back", "Cancel"),
    "PIN wait: only Back and Exit are left");
  run_for(500);
  capture_now(display, directory, "60q-pin-checking");
  type_pin_keys("77");
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RED, 1);
  run_for(UI_PIN_CHECK_MS - 640);
  expect(ui_pin_checking() && ui_pin_showing(), "PIN wait: it lasts 1 second, also with keys");
  run_for(80);
  expect(!ui_pin_checking() && !ui_pin_showing(), "PIN wait: then Settings open");
  expect_page_title(settings_group_titles[SETTINGS_SYSTEM]);
  expect(ui_settings_row() == row, "PIN wait: the keys did not reach Settings");
  go_to_rail(RAIL_GUIDE);
  ui_settings_lock_again();
  unlock_from_live_tv();
  type_pin_keys("9999");
  run_for(UI_PIN_CHECK_MS - 40);
  expect(ui_pin_checking() && !text_starts_shown(lv_layer_top(), "Wrong PIN. Try"),
    "PIN wait: a wrong PIN shows nothing before 1 second");
  run_for(80);
  expect(!ui_pin_checking() && ui_pin_showing() && pin_text_starts("Wrong PIN. Try"),
    "PIN wait: then the message shows");
  type_pin_keys("1234");
  press(UI_KEY_BACK, 1);
  expect(!ui_pin_showing() && !ui_pin_checking(), "PIN wait: Back cancels at once");
  run_for(UI_PIN_CHECK_MS + 100);
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing() && !ui_pin_checking(), "PIN wait: a cancelled right PIN opens nothing");
  type_pin_keys("1234");
  press(UI_KEY_EXIT, 1);
  run_for(UI_PIN_CHECK_MS + 100);
  expect(!ui_pin_showing() && !ui_pin_checking(), "PIN wait: Exit cancels too");
  go_to_rail(RAIL_LIVE);
}

static void ask_to_empty_deleted(void) {
  load_sample_deleted();
  open_deleted_tab();
  press(UI_KEY_RED, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
}

static void check_empty_deleted_pin(lv_display_t *display, const char *directory) {
  ask_to_empty_deleted();
  expect(ui_pin_showing() && sample_deleted_count == 4,
    "delete for good: Empty Deleted asks for the PIN");
  capture(display, directory, "60p-pin-empty-deleted");
  type_pin("9999");
  expect(ui_pin_showing() && sample_deleted_count == 4, "delete for good: a wrong PIN empties nothing");
  press(UI_KEY_BACK, 1);
  expect(!ui_pin_showing() && sample_deleted_count == 4 && ui_recordings_on_deleted(),
    "delete for good: Back returns to Deleted with nothing gone");
  press(UI_KEY_RED, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  type_pin("1234");
  expect(!ui_pin_showing() && sample_deleted_count == 0, "delete for good: the PIN empties Deleted");
}

static const char *newest_deleted(void) {
  int newest = 0;
  for (int i = 1; i < sample_deleted_count; i++) {
    if (sample_deleted[i].deleted_at > sample_deleted[newest].deleted_at) newest = i;
  }
  return sample_deleted[newest].uuid;
}

static void check_lock_off_keeps_recordings(void) {
  ask_to_empty_deleted();
  expect(ui_pin_showing(), "delete for good: the question waits for the PIN");
  ui_set_settings_lock(0);
  publish_recordings();
  expect(!ui_pin_showing() && sample_deleted_count == 4,
    "delete for good: the lock turned off elsewhere deletes nothing");
  ui_set_settings_lock(1);
  ask_to_empty_deleted();
  type_pin_keys("1234");
  ui_set_settings_lock(0);
  run_for(UI_PIN_CHECK_MS + 100);
  publish_recordings();
  expect(!ui_pin_showing() && sample_deleted_count == 4,
    "delete for good: nor during the check of the PIN");
  press(UI_KEY_RED, 1);
  expect(text_shown(lv_screen_active(), "Empty Deleted?"), "delete for good: it is asked again");
  press(UI_KEY_BACK, 1);
  load_sample_recordings();
  const int kept = sample_recording_count;
  ui_set_settings_lock(1);
  ui_disk_space_ask_delete_all(0);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing(), "delete all: it asks for the PIN");
  ui_set_settings_lock(0);
  publish_recordings();
  expect(!ui_pin_showing() && sample_recording_count == kept,
    "delete all: the lock turned off elsewhere deletes nothing");
  ui_set_settings_lock(1);
}

static void check_delete_now_pin(void) {
  load_sample_deleted();
  open_deleted_tab();
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_GREEN, 1);
  expect(!ui_pin_showing() && sample_deleted_count == 3, "delete for good: Restore needs no PIN");
  press(UI_KEY_RED, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing() && sample_deleted_count == 3, "delete for good: Delete now asks for the PIN");
  char wanted[UI_TEXT];
  snprintf(wanted, sizeof wanted, "%s", newest_deleted());
  const struct ui_recording first = sample_deleted[0];
  sample_deleted[0] = sample_deleted[2];
  sample_deleted[2] = first;
  ui_set_deleted_recordings(sample_deleted, sample_deleted_count);
  type_pin("1234");
  expect(sample_deleted_count == 2 && strcmp(sample_deleted[0].uuid, wanted) &&
    strcmp(sample_deleted[1].uuid, wanted),
    "delete for good: the chosen recording goes, also after the list changes");
  press(UI_KEY_RED, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  sample_deleted_count = 0;
  ui_set_deleted_recordings(sample_deleted, 0);
  const int kept = sample_recording_count;
  type_pin("1234");
  expect(!ui_pin_showing() && sample_recording_count == kept,
    "delete for good: a recording that is gone already takes no other one with it");
}

static void check_delete_pin_follows_keep(void) {
  load_sample_deleted();
  open_recordings_at_top();
  press(UI_KEY_DOWN, 4);
  const int before = sample_recording_count;
  press(UI_KEY_RED, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(!ui_pin_showing() && sample_recording_count == before - 1 && sample_deleted_count == 5,
    "delete for good: a move to Deleted needs no PIN");
  ui_recordings_set_keep_deleted(0);
  press(UI_KEY_RED, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing() && sample_recording_count == before - 1,
    "delete for good: with Keep deleted recordings off, a delete asks for the PIN");
  type_pin("1234");
  expect(sample_recording_count == before - 2 && sample_deleted_count == 5,
    "delete for good: the PIN deletes it, and Deleted stays as it was");
  open_recordings_at_top();
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_INFO, 1);
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 1);
  const int left = sample_recording_count;
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing() && sample_recording_count == left,
    "delete for good: a whole series asks for the PIN");
  type_pin("1234");
  expect(sample_recording_count < left - 1, "delete for good: the PIN deletes the series");
  ui_recordings_set_keep_deleted(1);
  load_sample_recordings();
}

static void capture_settings_lock(lv_display_t *display, const char *directory) {
  const struct ui_settings_lock_handlers handlers = {
    host_lock_check, host_lock_wait, host_lock_set, host_lock_clear,
  };
  ui_set_settings_lock_handlers(&handlers);
  check_choose_settings_pin(display, directory);
  check_settings_pin_gate(display, directory);
  check_pairing_pin(display, directory);
  check_pairing_prompt_expires();
  check_pairing_waits_for_settings_pin();
  check_computer_pairing_pin(display, directory);
  check_uninstall_locks_again();
  check_games_without_pin(display, directory);
  check_pin_wait(display, directory);
  check_empty_deleted_pin(display, directory);
  check_lock_off_keeps_recordings();
  check_delete_now_pin();
  check_delete_pin_follows_keep();
  check_lock_turned_off_elsewhere(display, directory);
  ui_set_settings_lock_handlers(&(struct ui_settings_lock_handlers){0});
  go_to_rail(RAIL_LIVE);
}

struct parental_channel {
  int number;
  const char *name;
  const char *now;
  const char *uuid;
  enum ui_rating rating;
};

static const struct parental_channel parental_channels[] = {
  {2, "ABC TV", "Now: Separated At Birth", "0000000000000000000000000000a002", UI_RATING_PG},
  {3, "SBS ONE", "Now: SBS World News", "0000000000000000000000000000a003", UI_RATING_NONE},
  {7, "7 Sydney", "Now: Home and Away", "0000000000000000000000000000a007", UI_RATING_PG},
  {9, "9HD Sydney", "Now: A Current Affair", "0000000000000000000000000000a009", UI_RATING_PG},
  {10, "10 HD", "Now: The Falconio Witness", "0000000000000000000000000000a010", UI_RATING_M},
  {73, "7mate", "Now: The Conjuring", "0000000000000000000000000000a073", UI_RATING_MA15},
};

#define PARENTAL_CHANNEL_COUNT ((int)(sizeof parental_channels / sizeof parental_channels[0]))

static int64_t parental_programme_start = SAMPLE_NOW - 12 * 60;
static int64_t parental_programme_stop = SAMPLE_NOW + 48 * 60;
static enum ui_rating parental_late_rating = UI_RATING_NONE;
static const char *parental_late_title;

static void show_parental_channels(void) {
  struct ui_channel channels[PARENTAL_CHANNEL_COUNT];
  for (int i = 0; i < PARENTAL_CHANNEL_COUNT; i++) {
    const struct parental_channel *sample = &parental_channels[i];
    channels[i] = (struct ui_channel){
      .number = sample->number, .definition = UI_DEFINITION_SD,
      .now_start = parental_programme_start, .now_stop = parental_programme_stop,
      .now_rating = sample->rating, .blocked = host_blocked_index(sample->uuid) >= 0,
    };
    const int late = parental_late_title && sample->number == 73;
    if (late) channels[i].now_rating = parental_late_rating;
    snprintf(channels[i].name, sizeof channels[i].name, "%s", sample->name);
    snprintf(channels[i].now, sizeof channels[i].now, "%s", late ? parental_late_title : sample->now);
    snprintf(channels[i].uuid, sizeof channels[i].uuid, "%s", sample->uuid);
  }
  host_parental_channels_shown = 1;
  ui_set_channels(channels, PARENTAL_CHANNEL_COUNT);
}

static void show_rated_recordings(void) {
  for (int i = 0; i < sample_recording_count; i++) sample_recordings[i].rating = UI_RATING_NONE;
  for (int i = 0; i < sample_recording_count; i++) {
    if (!strcmp(sample_recordings[i].title, "Muriel's Wedding")) {
      sample_recordings[i].rating = UI_RATING_M;
    }
    if (!strcmp(sample_recordings[i].title, "The Dish")) sample_recordings[i].rating = UI_RATING_PG;
  }
  ui_set_recordings(sample_recordings, sample_recording_count);
}

static int recording_row_titled(const char *title) {
  for (int i = 0; i < sample_recording_count; i++) {
    if (!strcmp(sample_recordings[i].title, title)) return i;
  }
  return -1;
}

static int screen_text_shown(const char *text) {
  return text_shown(lv_screen_active(), text) || text_shown(lv_layer_top(), text);
}

static void check_parental_settings(lv_display_t *display, const char *directory) {
  unlock_from_live_tv();
  type_pin("1234");
  focus_settings_row(ROW_PARENTAL);
  expect(screen_text_shown("PG and below"), "parental: the System row shows the rating limit");
  capture(display, directory, "70a-system-parental-row");
  open_settings_row(ROW_PARENTAL, "Parental controls");
  capture(display, directory, "70b-parental-controls");
  open_settings_row(ROW_RATING_LIMIT, "Rating limit");
  capture(display, directory, "70c-rating-limit");
  expect(screen_text_shown("MA15+ and below"), "parental: the MA15+ limit is a choice");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(host_parental.limit == UI_LIMIT_M, "parental: M and below is saved");
  expect_page_title("Parental controls");
  open_settings_row(ROW_RATING_LIMIT, "Rating limit");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect(host_parental.limit == UI_LIMIT_PG, "parental: PG and below is saved");
  open_settings_row(ROW_RATING_LIMIT, "Rating limit");
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_OK, 1);
  expect(host_parental.limit == UI_LIMIT_MA15, "parental: MA15+ and below is saved");
  open_settings_row(ROW_RATING_LIMIT, "Rating limit");
  press(UI_KEY_UP, 2);
  press(UI_KEY_OK, 1);
  expect(host_parental.limit == UI_LIMIT_PG, "parental: PG and below is saved again");
  open_settings_row(ROW_BLOCKED_CHANNELS, "Blocked channels");
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_OK, 1);
  expect(host_parental.blocked_count == 1 && ui_channel_number_blocked(7),
    "parental: OK blocks 7 Sydney");
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  press(UI_KEY_UP, 3);
  expect(host_parental.blocked_count == 2, "parental: a second channel blocks");
  capture(display, directory, "70d-blocked-channels");
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  expect(host_parental.blocked_count == 1, "parental: OK again unblocks");
  press(UI_KEY_BACK, 1);
  open_settings_row(ROW_UNRATED, "Programmes with no rating");
  capture(display, directory, "70e-unrated");
  press(UI_KEY_BACK, 1);
  open_settings_row(ROW_PARENTAL_LOCK, "Lock Settings with a PIN");
  capture(display, directory, "70f-lock-settings");
  const int clears = host_lock_clears;
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(host_lock_clears == clears && ui_settings_lock_on(),
    "parental: the lock stays on while parental controls are set");
  capture_after(display, directory, "70g-lock-needed", 100);
  run_for(4000);
  press(UI_KEY_BACK, 1);
  capture(display, directory, "70h-parental-controls-set");
  go_to_rail(RAIL_LIVE);
}

static void check_parental_guide(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  settle(display);
  capture(display, directory, "71a-guide-rating");
  press(UI_KEY_OK, 1);
  capture(display, directory, "71b-guide-detail-rating");
  press(UI_KEY_BACK, 2);
  go_to_rail(RAIL_LIVE);
}

static void check_parental_live(lv_display_t *display, const char *directory) {
  const int stops = stop_count;
  played_index = -1;
  ui_watch_channel(2);
  expect(played_index >= 0 && !ui_lock_screen_showing(), "parental: PG plays under a PG limit");
  capture_after(display, directory, "72a-live-banner-rating", 200);
  played_index = -1;
  press(UI_KEY_DIGIT_7, 1);
  press(UI_KEY_DIGIT_3, 1);
  run_for(2500);
  expect(played_index < 0 && ui_lock_screen_showing(), "parental: MA15+ shows the locked screen");
  expect(stop_count > stops, "parental: the locked screen stops the picture");
  capture(display, directory, "72b-locked-rating");
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing(), "parental: OK opens the PIN pad");
  capture(display, directory, "72c-locked-pin");
  type_pin("1111");
  expect(ui_pin_showing() && ui_lock_screen_showing(), "parental: a wrong PIN stays locked");
  type_pin("1234");
  expect(!ui_lock_screen_showing() && played_index >= 0, "parental: the right PIN plays it");
  capture_after(display, directory, "72d-unlocked", 200);
  press(UI_KEY_CHANNEL_UP, 1);
  expect(!ui_lock_screen_showing(), "parental: zapping to an allowed channel plays");
  press(UI_KEY_CHANNEL_DOWN, 1);
  expect(!ui_lock_screen_showing(), "parental: the unlock lasts until the programme ends");
  ui_parental_relock();
  expect(ui_lock_screen_showing(), "parental: standby relocks the programme");
  played_index = -1;
  ui_watch_channel(7);
  expect(ui_lock_screen_showing() && played_index < 0, "parental: a blocked channel locks");
  capture(display, directory, "72e-locked-blocked");
  press(UI_KEY_CHANNEL_UP, 1);
  expect(!ui_lock_screen_showing(), "parental: Ch + leaves a locked channel");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_STOP, 1);
  go_to_rail(RAIL_LIVE);
}

static void set_parental_clock(int64_t now) {
  struct ui_status status = sample_status();
  status.now = now;
  ui_update(&status);
}

static void next_parental_programme(const char *title, enum ui_rating rating) {
  parental_programme_start = parental_programme_stop;
  parental_programme_stop += 60 * 60;
  parental_late_title = title;
  parental_late_rating = rating;
  show_parental_channels();
}

static void check_parental_boundary(lv_display_t *display, const char *directory) {
  ui_parental_relock();
  set_parental_clock(SAMPLE_NOW);
  ui_watch_channel(73);
  press(UI_KEY_OK, 1);
  type_pin("1234");
  expect(!ui_lock_screen_showing(), "parental: boundary test starts unlocked");
  set_parental_clock(parental_programme_stop - 1);
  expect(!ui_lock_screen_showing(), "parental: the unlock holds until the last second");
  set_parental_clock(parental_programme_stop);
  expect(ui_lock_screen_showing(), "parental: the unlock ends when the programme ends");
  played_index = -1;
  next_parental_programme("Now: Bluey", UI_RATING_G);
  expect(!ui_lock_screen_showing() && played_index >= 0,
    "parental: a next programme under the limit plays");
  next_parental_programme("Now: Alien", UI_RATING_MA15);
  set_parental_clock(parental_programme_start);
  expect(ui_lock_screen_showing(), "parental: a next programme above the limit locks");
  capture(display, directory, "72f-locked-next-programme");
  press(UI_KEY_STOP, 1);
  parental_programme_start = SAMPLE_NOW - 12 * 60;
  parental_programme_stop = SAMPLE_NOW + 48 * 60;
  parental_late_title = NULL;
  show_parental_channels();
  set_parental_clock(SAMPLE_NOW);
  go_to_rail(RAIL_LIVE);
}

static void check_parental_first_use(lv_display_t *display, const char *directory) {
  ui_parental_relock();
  host_lock_clear();
  ui_set_settings_lock(0);
  host_parental = (struct ui_parental){0};
  host_blocked_count = 0;
  ui_set_parental(&host_parental);
  open_settings_group(SETTINGS_SYSTEM);
  focus_settings_row(ROW_PARENTAL);
  expect(screen_text_shown("Off"), "parental: the System row says Off with no PIN");
  open_settings_row(ROW_PARENTAL, "Parental controls");
  open_settings_row(ROW_RATING_LIMIT, "Rating limit");
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_OK, 1);
  expect(ui_pin_showing() && host_parental.limit == UI_LIMIT_NONE,
    "parental: a first limit asks for a new PIN before it is saved");
  capture(display, directory, "70i-first-limit-choose-pin");
  type_pin("1234");
  type_pin("1234");
  expect(ui_settings_lock_on() && host_parental.limit == UI_LIMIT_PG,
    "parental: the new PIN turns the lock on and saves the limit");
  expect_page_title("Parental controls");
  go_to_rail(RAIL_LIVE);
}

static void check_parental_recordings(lv_display_t *display, const char *directory) {
  show_rated_recordings();
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_RIGHT, 1);
  settle(display);
  capture(display, directory, "73a-recordings-rating");
  const int muriel = recording_row_titled("Muriel's Wedding");
  ui_watch_recording(muriel, UI_RECORDING_PLAY);
  expect(ui_lock_screen_showing(), "parental: an M recording locks under PG");
  capture(display, directory, "73b-locked-recording");
  press(UI_KEY_STOP, 1);
  expect(!ui_lock_screen_showing(), "parental: Stop leaves the locked recording");
  go_to_rail(RAIL_LIVE);
}

static int screen_text_starts(const char *start) {
  return text_starts_shown(lv_screen_active(), start) || text_starts_shown(lv_layer_top(), start);
}

static void remove_sample_episodes_of(const char *series_uuid) {
  int kept = 0;
  for (int i = 0; i < sample_scheduled_count; i++) {
    const struct ui_scheduled *entry = &sample_scheduled[i];
    if (!strcmp(entry->series, series_uuid) && !entry->recording_now) continue;
    sample_scheduled[kept++] = *entry;
  }
  sample_scheduled_count = kept;
}

static void put_paused_rules_last(void) {
  struct ui_series_rule ordered[UI_SERIES_LIMIT];
  int count = 0;
  for (int i = 0; i < sample_series_count; i++) {
    if (!sample_series[i].paused) ordered[count++] = sample_series[i];
  }
  for (int i = 0; i < sample_series_count; i++) {
    if (sample_series[i].paused) ordered[count++] = sample_series[i];
  }
  memcpy(sample_series, ordered, sizeof ordered[0] * (size_t)count);
}

static void apply_pause_action(enum ui_schedule_action action, const char *uuid) {
  const int pausing = action == UI_SCHEDULE_PAUSE_SERIES;
  for (int i = 0; i < sample_series_count; i++) {
    struct ui_series_rule *rule = &sample_series[i];
    if (strcmp(rule->uuid, uuid)) continue;
    rule->paused = pausing;
    if (pausing) remove_sample_episodes_of(uuid);
    else add_scheduled(uuid, rule->title, "Episode 15", rule->channel, 3 * DAY, 30 * 60);
  }
  put_paused_rules_last();
  schedule_changed = 1;
}

static void load_pause_schedule(void) {
  sample_scheduled_count = 0;
  sample_series_count = 0;
  add_series("a0", "Hard Quiz", "ABC TV");
  add_series("b0", "Gogglebox Australia", "10 HD");
  add_series("c0", "Back Roads", "");
  add_series("d0", "Muster Dogs", "ABC TV");
  add_series("e0", "The Chase Australia", "7 Sydney");
  sample_series[3].paused = 1;
  sample_series[4].paused = 1;
  add_scheduled("", "Hard Quiz", "", "ABC TV", 58 * 60, HOUR);
  add_scheduled("a0", "Hard Quiz", "Episode 12", "ABC TV", DAY + 28 * 60, 30 * 60);
  add_scheduled("a0", "Hard Quiz", "Episode 13", "ABC TV", 8 * DAY + 28 * 60, 30 * 60);
  add_scheduled("b0", "Gogglebox Australia", "Episode 10 of Season 23", "10 HD", 2 * DAY, 4500);
  publish_schedule();
}

static void open_pause_scheduled(void) {
  ui_show_home();
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_RIGHT, 1);
  ui_recordings_show_tab(0);
  ui_recordings_show_tab(1);
}

static void capture_pause_rules(lv_display_t *display, const char *directory) {
  show_clock(SAMPLE_NOW, 0);
  load_pause_schedule();
  open_pause_scheduled();
  press(UI_KEY_DOWN, 1);
  expect(colour_hint_shown("Pause series"), "pause: a running series offers Pause series");
  capture(display, directory, "pause-01-series-focused");
  press(UI_KEY_DOWN, 3);
  expect(colour_hint_shown("Resume series"), "pause: a paused series offers Resume series");
  expect(text_shown(lv_screen_active(), "Paused"), "pause: the paused row says Paused");
  capture(display, directory, "pause-02-paused-focused");
  press(UI_KEY_UP, 3);
  press(UI_KEY_RED, 1);
  settle(display);
  expect(text_shown(lv_screen_active(), "Resume series"), "pause: Red flips the hint at once");
  capture(display, directory, "pause-03-after-pause");
  run_for(300);
  expect(!ui_scheduled_in_folder(), "pause: Red does not open the folder");
  expect(sample_series[0].paused == 0 && sample_series[sample_series_count - 1].paused,
    "pause: the daemon moves the paused rule to the end");
  settle(display);
  ui_show_home();
  open_pause_scheduled();
  capture(display, directory, "pause-04-three-paused");
  press(UI_KEY_DOWN, 4);
  press(UI_KEY_OK, 1);
  expect(!ui_scheduled_in_folder(), "pause: OK on a paused series opens choices, not episodes");
  expect(!text_shown(lv_screen_active(), "Show episodes"), "pause: a paused series has no episodes");
  capture(display, directory, "pause-05-paused-sheet");
  press(UI_KEY_BACK, 1);
  press(UI_KEY_RED, 1);
  run_for(300);
  expect(sample_series[sample_series_count - 1].paused && sample_series[0].paused == 0,
    "pause: Red resumes a paused series and it leaves the end");
  ui_show_home();
  open_pause_scheduled();
  capture(display, directory, "pause-06-after-resume");
  expect(!colour_hint_shown("Pause series") && !colour_hint_shown("Resume series"),
    "pause: a one-off recording has no pause hint");
  press(UI_KEY_RED, 1);
  expect(sample_series_count == 5, "pause: Red on a one-off changes nothing");
  load_sample_schedule();
}

static void give_channels_ids(void) {
  for (int i = 0; i < FILTER_CHANNELS; i++) {
    snprintf(filter_channels[i].uuid, sizeof filter_channels[i].uuid,
      "0000000000000000000000000000c%03d", filter_channels[i].number);
    filter_channels[i].hidden = 0;
    filter_channels[i].favourite = 0;
  }
  ui_set_channels(filter_channels, FILTER_CHANNELS);
}

static void host_set_channel_hidden(const char *uuid, int hidden) {
  for (int i = 0; i < FILTER_CHANNELS; i++) {
    if (!strcmp(filter_channels[i].uuid, uuid)) filter_channels[i].hidden = hidden;
  }
  ui_set_channels(filter_channels, FILTER_CHANNELS);
}

static void hide_host_channel(int number, int hidden) {
  for (int i = 0; i < FILTER_CHANNELS; i++) {
    if (filter_channels[i].number == number) filter_channels[i].hidden = hidden;
  }
  ui_set_channels(filter_channels, FILTER_CHANNELS);
}

static void open_hide_channels_page(void) {
  open_settings_group(SETTINGS_CHANNELS);
  open_settings_row(ROW_HIDE_CHANNELS, "Hide channels");
}

static void check_hide_in_settings(lv_display_t *display, const char *directory) {
  open_settings_group(SETTINGS_CHANNELS);
  focus_settings_row(ROW_HIDE_CHANNELS);
  expect(text_shown(lv_screen_active(), "Hide channels"), "hide: the Channels group lists it");
  capture(display, directory, "hide-01-channels-group");
  press(UI_KEY_OK, 1);
  expect_page_title("Hide channels");
  settings_to_first_row();
  expect(text_shown(lv_screen_active(), "None hidden"), "hide: the page starts with none hidden");
  capture(display, directory, "hide-02-page-none-hidden");
  press(UI_KEY_DOWN, 5);
  press(UI_KEY_OK, 1);
  settle(display);
  expect(ui_channel_number_hidden(10), "hide: OK hides the focused channel");
  expect(text_shown(lv_screen_active(), "1 hidden"), "hide: the tally counts it");
  press(UI_KEY_DOWN, 3);
  press(UI_KEY_OK, 1);
  settle(display);
  expect(ui_channel_number_hidden(22) && !ui_channel_number_hidden(7), "hide: a second channel");
  press(UI_KEY_UP, 3);
  capture(display, directory, "hide-03-page-two-hidden");
  press(UI_KEY_OK, 1);
  expect(!ui_channel_number_hidden(10), "hide: OK on a hidden channel shows it again");
  press(UI_KEY_OK, 1);
  press(UI_KEY_BACK, 1);
  expect(text_shown(lv_screen_active(), "2 hidden"), "hide: the group row shows the count");
  capture(display, directory, "hide-04-channels-group-count");
}

static void check_hide_in_live_and_guide(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  expect(!text_shown(lv_screen_active(), "10 HD") && !text_shown(lv_screen_active(), "ABC Kids/ABC Family"),
    "hide: hidden channels leave Live TV");
  capture(display, directory, "hide-05-live-list");
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  settle(display);
  expect(!ui_channel_number_shown(10) && ui_channel_number_shown(9),
    "hide: hidden channels leave the Guide, others stay");
  capture(display, directory, "hide-06-guide");
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  played_index = -1;
  press(UI_KEY_DIGIT_1, 1);
  press(UI_KEY_DIGIT_0, 1);
  capture_after(display, directory, "hide-07-number-typed", 100);
  capture_after(display, directory, "hide-08-number-hidden", 1500);
  expect(played_index < 0 && screen_text_starts("Channel"),
    "hide: number entry of a hidden channel says it is hidden and does not tune");
  played_index = -1;
  press(UI_KEY_DIGIT_9, 1);
  capture_after(display, directory, "hide-09-number-single", 1500);
  expect(played_index >= 0, "hide: a shown channel tunes by number");
  ui_player_update(UI_PLAYER_PLAYING, "");
  press(UI_KEY_CHANNEL_UP, 1);
  expect(played_index >= 0 && filter_channels[played_index].number == 11,
    "hide: Ch+ skips the hidden channel 10");
  press(UI_KEY_CHANNEL_DOWN, 1);
  press(UI_KEY_CHANNEL_DOWN, 1);
  expect(filter_channels[played_index].number == 7, "hide: Ch- skips channel 10 going down");
  expect(!ui_watch_channel(10), "hide: a voice or reminder request for a hidden channel is refused");
  press(UI_KEY_STOP, 1);
}

static void check_hide_watched_channel(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  played_index = -1;
  ui_watch_channel(11);
  ui_player_update(UI_PLAYER_PLAYING, "");
  const int playing = played_index;
  open_hide_channels_page();
  settings_to_first_row();
  press(UI_KEY_DOWN, 6);
  press(UI_KEY_OK, 1);
  settle(display);
  expect(ui_channel_number_hidden(11), "hide: the channel being watched can be hidden");
  expect(played_index == playing, "hide: hiding the watched channel does not retune");
  capture(display, directory, "hide-10-hide-watched-channel");
  hide_host_channel(11, 0);
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_STOP, 1);
}

static void check_hide_last_channel(lv_display_t *display, const char *directory) {
  for (int i = 1; i < FILTER_CHANNELS; i++) filter_channels[i].hidden = 1;
  ui_set_channels(filter_channels, FILTER_CHANNELS);
  open_hide_channels_page();
  settings_to_first_row();
  capture(display, directory, "hide-11-all-but-one-hidden");
  press(UI_KEY_OK, 1);
  capture_after(display, directory, "hide-12-last-channel-refused", 100);
  expect(!ui_channel_number_hidden(1) && screen_text_starts("At least"),
    "hide: the last shown channel cannot be hidden");
  for (int i = 0; i < FILTER_CHANNELS; i++) filter_channels[i].hidden = 1;
  ui_set_channels(filter_channels, FILTER_CHANNELS);
  run_for(4000);
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  expect(screen_text_starts("All channels are"),
    "hide: a list with every channel hidden says so");
  capture(display, directory, "hide-13-live-all-hidden");
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  settle(display);
  capture(display, directory, "hide-14-guide-all-hidden");
  for (int i = 0; i < FILTER_CHANNELS; i++) filter_channels[i].hidden = 0;
  ui_set_channels(filter_channels, FILTER_CHANNELS);
}

static void check_hide_with_filter_and_favourites(lv_display_t *display, const char *directory) {
  hide_host_channel(9, 1);
  ui_set_channel_filter(UI_CHANNEL_FILTER_HD);
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  expect(!text_shown(lv_screen_active(), "9HD Sydney") && text_shown(lv_screen_active(), "ABCTV HD"),
    "hide: HD filter and a hidden HD channel together");
  capture(display, directory, "hide-15-hd-filter-and-hidden");
  ui_set_channel_filter(UI_CHANNEL_FILTER_ALL);
  hide_host_channel(9, 0);
  set_host_favourite(9, 1);
  set_host_favourite(10, 1);
  set_host_favourite(20, 1);
  hide_host_channel(10, 1);
  press(UI_KEY_YELLOW, 1);
  expect(!text_shown(lv_screen_active(), "10 HD") && text_shown(lv_screen_active(), "9HD Sydney"),
    "hide: a hidden favourite leaves the favourites list");
  capture(display, directory, "hide-16-favourites-with-hidden");
  hide_host_channel(9, 1);
  hide_host_channel(20, 1);
  expect(text_shown(lv_screen_active(), "SBS ONE"),
    "hide: favourites mode falls back to all when every favourite is hidden");
  capture(display, directory, "hide-17-favourites-all-hidden");
  press(UI_KEY_YELLOW, 1);
  clear_host_favourites();
  for (int i = 0; i < FILTER_CHANNELS; i++) filter_channels[i].hidden = 0;
  ui_set_channels(filter_channels, FILTER_CHANNELS);
}

static void check_hide_after_rescan(lv_display_t *display, const char *directory) {
  hide_host_channel(22, 1);
  struct ui_channel rescanned[FILTER_CHANNELS + 1];
  const int found_at = 4;
  memcpy(rescanned, filter_channels, sizeof filter_channels[0] * found_at);
  memcpy(rescanned + found_at + 1, filter_channels + found_at,
    sizeof filter_channels[0] * (FILTER_CHANNELS - found_at));
  rescanned[found_at] = (struct ui_channel){
    .number = 8, .name = "New Channel", .now = "Now: First Programme",
    .definition = UI_DEFINITION_SD, .now_start = SAMPLE_NOW - 600, .now_stop = SAMPLE_NOW + 1800,
  };
  snprintf(rescanned[found_at].uuid, sizeof rescanned[0].uuid,
    "0000000000000000000000000000c008");
  ui_set_channels(rescanned, FILTER_CHANNELS + 1);
  go_to_rail(RAIL_LIVE);
  press(UI_KEY_RIGHT, 1);
  expect(ui_channel_number_hidden(22) && !ui_channel_number_hidden(8),
    "hide: a rescan keeps hidden ones hidden and shows a new channel");
  capture(display, directory, "hide-18-live-after-rescan");
  ui_set_channels(filter_channels, FILTER_CHANNELS);
  hide_host_channel(22, 0);
}

static void check_hide_apart_from_blocked(void) {
  filter_channels[3].blocked = 1;
  hide_host_channel(7, 1);
  expect(ui_channel_number_hidden(7) && ui_channel_number_blocked(7),
    "hide: a channel can be hidden and blocked");
  hide_host_channel(7, 0);
  expect(!ui_channel_number_hidden(7) && ui_channel_number_blocked(7),
    "hide: showing a channel again keeps it blocked");
  filter_channels[3].blocked = 0;
  ui_set_channels(filter_channels, FILTER_CHANNELS);
}

static void capture_hidden_channels(lv_display_t *display, const char *directory) {
  ui_set_settings_handlers(&(struct ui_settings_handlers){
    .set_channel_hidden = host_set_channel_hidden,
  });
  give_channels_ids();
  check_hide_in_settings(display, directory);
  check_hide_in_live_and_guide(display, directory);
  check_hide_watched_channel(display, directory);
  check_hide_last_channel(display, directory);
  check_hide_with_filter_and_favourites(display, directory);
  check_hide_after_rescan(display, directory);
  check_hide_apart_from_blocked();
  ui_set_settings_handlers(&(struct ui_settings_handlers){0});
}

static int capture_pause_and_hide(lv_display_t *display, const char *directory) {
  capture_pause_rules(display, directory);
  capture_hidden_channels(display, directory);
  return failures ? 1 : 0;
}

static void capture_parental(lv_display_t *display, const char *directory) {
  const struct ui_settings_lock_handlers handlers = {
    host_lock_check, host_lock_wait, host_lock_set, host_lock_clear,
  };
  ui_set_settings_lock_handlers(&handlers);
  host_lock_set("1234");
  ui_set_settings_lock(1);
  host_parental = (struct ui_parental){.pin_set = 1, .limit = UI_LIMIT_PG};
  host_blocked_count = 0;
  ui_set_parental(&host_parental);
  show_parental_channels();
  check_parental_settings(display, directory);
  check_parental_guide(display, directory);
  check_parental_live(display, directory);
  check_parental_boundary(display, directory);
  check_parental_recordings(display, directory);
  check_parental_first_use(display, directory);
  ui_parental_relock();
  host_parental = (struct ui_parental){0};
  host_blocked_count = 0;
  ui_set_parental(&host_parental);
  host_parental_channels_shown = 0;
  ui_set_settings_lock(0);
  ui_set_settings_lock_handlers(&(struct ui_settings_lock_handlers){0});
  load_samples();
  ui_watch_channel(2);
  press(UI_KEY_STOP, 1);
  go_to_rail(RAIL_LIVE);
}

static void expect_scroll_bar_on_entry(lv_display_t *display, const char *directory, const char *name) {
  char check[128];
  snprintf(check, sizeof check, "scroll hint: %s shows the scroll bar on entry", name);
  advance(200);
  expect(ui_scroll_thumb_shown(), check);
  char capture_name[128];
  snprintf(capture_name, sizeof capture_name, "62-scroll-hint-%s", name);
  capture_after(display, directory, capture_name, 0);
  advance(1600);
  snprintf(check, sizeof check, "scroll hint: the bar on %s fades after an idle", name);
  expect(!ui_scroll_thumb_shown(), check);
}

static void expect_no_scroll_bar(const char *check) {
  advance(200);
  expect(!ui_scroll_thumb_shown(), check);
}

static void check_scroll_hint(lv_display_t *display, const char *directory) {
  ui_set_hide_scroll_bars(1);
  go_to_rail(RAIL_GUIDE);
  settle(display);
  press(UI_KEY_UP, 1);
  expect_scroll_bar_on_entry(display, directory, "live-tv");
  press(UI_KEY_RIGHT, 1);
  expect_no_scroll_bar("scroll hint: moving into the same list shows no bar");
  press(UI_KEY_DOWN, 1);
  expect_no_scroll_bar("scroll hint: a step inside the list shows no bar");
  go_to_rail(RAIL_RECORDINGS);
  expect_scroll_bar_on_entry(display, directory, "recordings");
  focus_settings_group(SETTINGS_SYSTEM);
  settle(display);
  press(UI_KEY_OK, 1);
  expect_scroll_bar_on_entry(display, directory, "settings-system");
  focus_settings_row(ROW_CLOCK);
  press(UI_KEY_OK, 1);
  expect_no_scroll_bar("scroll hint: a page that fits shows no bar");
  press(UI_KEY_BACK, 1);
  expect_scroll_bar_on_entry(display, directory, "settings-system-back");
  reset_paging_view();
  show_many_voice_results();
  expect_scroll_bar_on_entry(display, directory, "voice-results");
  press(UI_KEY_DOWN, 1);
  expect_no_scroll_bar("scroll hint: a step inside rebuilt voice results shows no bar");
  ui_voice_hide();
  go_to_rail(RAIL_LIVE);
  ui_set_hide_scroll_bars(0);
  settle(display);
}

#define GAME_OVER_ROW_LIMIT 8
#define GAME_OVER_IDLE_LIMIT_MS 240000
#define GAME_OVER_MOTION_MS 1000
#define GAME_OVER_STILL_MS 1000
#define GAME_OVER_FRAME_STEP_MS 20

static const int game_over_keyframes[] = {60, 160, 400, 700, 1100};

static void open_game_over_row(int row) {
  games_to_first_row();
  press(UI_KEY_DOWN, row);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  run_for(600);
}

static void run_until_game_over_shows(void) {
  for (int spent = 0; spent < GAME_OVER_IDLE_LIMIT_MS && ui_game_scene();
    spent += GAME_OVER_FRAME_STEP_MS) {
    run_for(GAME_OVER_FRAME_STEP_MS);
  }
  if (ui_game_scene()) fprintf(stderr, "Game over: the end was not reached\n");
}

static void capture_settled_game_over(lv_display_t *display, const char *directory,
  const char *name) {
  run_until_game_over_shows();
  for (int spent = 0; spent < GAME_OVER_IDLE_LIMIT_MS && ui_game_over_animating();
    spent += GAME_OVER_FRAME_STEP_MS) {
    run_for(GAME_OVER_FRAME_STEP_MS);
  }
  capture_after(display, directory, name, 0);
}

static void capture_game_over_keyframes(lv_display_t *display, const char *directory,
  const char *game) {
  run_until_game_over_shows();
  int shown_ms = 0;
  char name[64];
  for (size_t i = 0; i < sizeof game_over_keyframes / sizeof game_over_keyframes[0]; i++) {
    run_for(game_over_keyframes[i] - shown_ms);
    shown_ms = game_over_keyframes[i];
    snprintf(name, sizeof name, "go-%s-%04d", game, shown_ms);
    capture_after(display, directory, name, 0);
  }
}

static int check_game_over_cost(lv_display_t *display, const char *game) {
  run_until_game_over_shows();
  int full = 0;
  lv_display_add_event_cb(display, note_full_frame, LV_EVENT_RENDER_START, &full);
  const struct redraw_cost motion = measure_redraw_for(display, GAME_OVER_MOTION_MS);
  lv_display_remove_event_cb_with_user_data(display, note_full_frame, &full);
  const struct redraw_cost still = measure_redraw_for(display, GAME_OVER_STILL_MS);
  const uint64_t mean = motion.frames ? motion.total / (uint64_t)motion.frames : 0;
  fprintf(stderr, "game over %s motion: FRAMES=%d FULL=%d SCREEN_PERCENT_MEAN=%.2f; "
    "still frames after: %d\n", game, motion.frames, full,
    100.0 * (double)mean / (double)(WIDTH * HEIGHT), still.frames);
  return still.frames != 0;
}

static void end_snake_game(void) {
  open_game_over_row(0);
  ui_games_jump_to_stage(49, 0);
  run_snake_until_lives(0);
}

static void crash_racer_until_over(void) {
  for (int life = 0; life < RACER_START_LIVES && !ui_games_racer()->over; life++) {
    clear_racer_road();
    stage_racer_car(racer_lane(), 12);
    drive_racer(racer_crashed, 0, 2000, "a crash before the end");
    drive_racer(racer_ended_or_back, 0, 4000, "the end or the return to the road");
  }
  expect(ui_games_racer()->over, "racer: the capture reaches the end within the starting lives");
}

static void end_racer_game(void) {
  ui_games_set_racer_seed(RACER_CAPTURE_SEED);
  open_game_over_row(RACER_ROW);
  drive_racer(racer_crashed, 1, 20000, "a long drive");
  crash_racer_until_over();
}

static void end_golf_game(lv_display_t *display, const char *directory) {
  open_game_over_row(4);
  for (int hole = 0; hole < GOLF_HOLES; hole++) play_golf_hole(display, directory, hole);
}

static void end_idle_game(int row) {
  open_game_over_row(row);
}

static void set_game_over_bests(void) {
  ui_set_game_best("Snake fence level", 60);
  ui_set_game_best("Tennis", 9);
  ui_set_game_best("Bricks", 1200);
  ui_set_game_best("Racer", 400);
  ui_set_game_best("Mini golf v2", 58);
}

static int capture_game_over_mockup(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  ui_set_games_menu(1);
  set_game_over_bests();
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  settle(display);
  end_racer_game();
  capture_game_over_keyframes(display, directory, "racer");
  press(UI_KEY_BACK, 1);
  if (!strcmp(getenv("FREETVBOX_GAME_OVER_MOCKUP"), "racer")) return 0;
  end_snake_game();
  capture_game_over_keyframes(display, directory, "snake");
  press(UI_KEY_BACK, 1);
  end_golf_game(display, directory);
  capture_game_over_keyframes(display, directory, "golf");
  press(UI_KEY_BACK, 1);
  end_idle_game(1);
  capture_game_over_keyframes(display, directory, "tennis");
  press(UI_KEY_BACK, 1);
  end_idle_game(2);
  capture_game_over_keyframes(display, directory, "bricks");
  press(UI_KEY_BACK, 1);
  set_game_over_bests();
  int failures = 0;
  end_racer_game();
  failures += check_game_over_cost(display, "racer");
  press(UI_KEY_BACK, 1);
  end_golf_game(display, directory);
  failures += check_game_over_cost(display, "golf");
  press(UI_KEY_BACK, 1);
  if (failures) fprintf(stderr, "Game over: the screen kept redrawing after its motion\n");
  return failures;
}

static void crash_long_snake(void) {
  ui_set_games_menu(1);
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  games_to_first_row();
  press(UI_KEY_OK, 1);
  pass_game_intro();
  run_for(SNAKE_START_WAIT_MS);
  ui_games_snake()->growth = SNAKE_GIF_GROWTH;
  ui_games_snake()->lives = 1;
  run_snake_until_lives(0);
}

static int measure_snake_burst(lv_display_t *display) {
  crash_long_snake();
  struct redraw_cost cost = {0, 0, 0};
  lv_display_add_event_cb(display, note_redraw, LV_EVENT_RENDER_START, &cost);
  for (int spent = 0; spent < SNAKE_BURST_LIMIT_MS; spent += 10) {
    run_for(10);
    if (spent > SNAKE_BURST_SKIP_AFTER_MS && !ui_games_snake_pieces_shown()) break;
  }
  lv_display_remove_event_cb_with_user_data(display, note_redraw, &cost);
  fprintf(stderr, "snake burst alone, %d segments:\n", ui_games_snake()->length);
  print_redraw("over the snake burst", cost);
  return 0;
}

static int capture_snake_burst_frames(lv_display_t *display, const char *directory) {
  if (getenv("FREETVBOX_SNAKE_BURST_COST")) return measure_snake_burst(display);
  crash_long_snake();
  char name[64];
  for (int frame = 0; frame < SNAKE_GIF_FRAMES; frame++) {
    snprintf(name, sizeof name, "snake-burst-%02d", frame);
    capture_after(display, directory, name, frame ? SNAKE_BURST_FRAME_MS : 0);
  }
  return 0;
}

#define TENNIS_RALLY_FRAME_MS 40
#define TENNIS_RALLY_MS 20000
#define TENNIS_RALLY_TAIL_MS 1800
#define TENNIS_RALLY_MISS_FROM_MS 8000
#define TENNIS_RALLY_SMASH_EVERY 3
#define TENNIS_RALLY_SWING_LEAD 70.0f

static int capture_tennis_rally(lv_display_t *display, const char *directory) {
  char path[512];
  snprintf(path, sizeof path, "%s/frames.raw", directory);
  FILE *frames = fopen(path, "wb");
  if (!frames) return 1;
  open_tennis_for_rally();
  struct tennis_game *tennis = ui_games_tennis();
  const int lost_before = tennis->scores[TENNIS_COMPUTER];
  int last_rally = -1;
  int tail_ms = TENNIS_RALLY_TAIL_MS;
  for (int elapsed = 0; elapsed < TENNIS_RALLY_MS && tail_ms > 0;
    elapsed += TENNIS_RALLY_FRAME_MS) {
    if (elapsed < TENNIS_RALLY_MISS_FROM_MS) last_rally = steer_tennis_rally(last_rally);
    else dodge_tennis_ball();
    if (tennis->scores[TENNIS_COMPUTER] > lost_before) tail_ms -= TENNIS_RALLY_FRAME_MS;
    run_for(TENNIS_RALLY_FRAME_MS);
    lv_refr_now(display);
    fwrite(composed_frame(), 4, (size_t)(WIDTH * HEIGHT), frames);
  }
  fclose(frames);
  printf("%s %dx%d\n", path, WIDTH, HEIGHT);
  return 0;
}

static void open_tennis_for_rally(void) {
  ui_set_games_menu(1);
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  games_to_first_row();
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  pass_game_intro();
}

static void dodge_tennis_ball(void) {
  struct tennis_game *tennis = ui_games_tennis();
  const float ball_y = tennis->balls[0].y + TENNIS_BALL_SIZE / 2;
  tennis->player_target = ball_y < TENNIS_HEIGHT / 2 ? tennis_travel() : 0;
}

static int steer_tennis_rally(int last_rally) {
  struct tennis_game *tennis = ui_games_tennis();
  const struct tennis_ball *ball = &tennis->balls[0];
  if (!tennis_ball_in_play(ball) || ball->speed_x >= 0) return last_rally;
  const float offset = ball->rally / 2 % 2 ? 24.0f : -30.0f;
  const float wanted = ball->y + TENNIS_BALL_SIZE / 2 - TENNIS_PADDLE_HEIGHT / 2 + offset;
  tennis->player_target = fminf(fmaxf(wanted, 0), tennis_travel());
  const float face = TENNIS_PADDLE_INSET + TENNIS_PADDLE_WIDTH;
  const int smash_turn = ball->rally % TENNIS_RALLY_SMASH_EVERY == 1;
  if (!smash_turn || ball->rally == last_rally || ball->x - face > TENNIS_RALLY_SWING_LEAD) {
    return last_rally;
  }
  press(UI_KEY_OK, 1);
  return ball->rally;
}

static int env_is(const char *name, const char *value) {
  const char *set = getenv(name);
  return set && !strcmp(set, value);
}

#define END_SCREEN_PLAY_MS 1500
#define END_SCREEN_SETTLE_MS 700

static int end_screen_pack;
#define END_SCREEN_CARD_MS 1200
#define TITLE_ENTRANCE_STEP_MS 20
#define TITLE_ENTRANCE_FRAMES 40

static void open_built_in_with_art(int row) {
  games_to_first_row();
  press(UI_KEY_DOWN, row);
  press(UI_KEY_OK, 1);
  pass_game_intro();
  wait_for_art();
}

static void end_snake_with_art(void) {
  open_built_in_with_art(0);
  ui_games_jump_to_stage(49, 0);
  run_snake_until_lives(0);
  run_until_game_over_shows();
}

static int overflowing_objects(lv_obj_t *object) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return 0;
  const int hidden = lv_obj_get_scroll_top(object) + lv_obj_get_scroll_bottom(object) +
    lv_obj_get_scroll_left(object) + lv_obj_get_scroll_right(object);
  int count = lv_obj_has_flag(object, LV_OBJ_FLAG_SCROLLABLE) && hidden > 0;
  const uint32_t children = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < children; i++) count += overflowing_objects(lv_obj_get_child(object, i));
  return count;
}

static void expect_card_without_scroll_bar(const char *card) {
  const int hides = ui_scroll_thumb_hides();
  ui_set_hide_scroll_bars(0);
  ui_scroll_refit();
  char check[128];
  snprintf(check, sizeof check, "game cards: a data refresh shows no scroll bar on the %s", card);
  expect(!ui_scroll_thumb_shown(), check);
  ui_scroll_hint_view();
  snprintf(check, sizeof check, "game cards: a scroll hint finds nothing on the %s", card);
  expect(!ui_scroll_thumb_shown(), check);
  snprintf(check, sizeof check, "game cards: nothing on the %s scrolls", card);
  expect(!overflowing_objects(ui_games_stage()) && !overflowing_objects(lv_layer_top()), check);
  ui_scroll_thumb_hide();
  ui_set_hide_scroll_bars(hides);
}

#define GAME_OVER_CARD_FILL 0x0b1117
#define GAME_OVER_CARD_INSET ui_px(6)

static lv_obj_t *game_over_card(void) {
  lv_obj_t *stage = ui_games_stage();
  for (int i = (int)lv_obj_get_child_count(stage) - 1; i >= 0; i--) {
    lv_obj_t *tint = lv_obj_get_child(stage, i);
    if (lv_obj_has_flag(tint, LV_OBJ_FLAG_HIDDEN) || !lv_obj_get_child_count(tint)) continue;
    if (lv_obj_get_style_bg_opa(tint, 0) == MODAL_TINT_OPA) return lv_obj_get_child(tint, 0);
  }
  return NULL;
}

static int card_corners_clean(const lv_area_t *card) {
  const int inset = GAME_OVER_CARD_INSET;
  const int xs[] = {card->x1 + inset, card->x2 - inset};
  const int ys[] = {card->y1 + inset, card->y2 - inset};
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) {
      if (screen_pixel(xs[i], ys[j]) != (0xff000000U | GAME_OVER_CARD_FILL)) return 0;
    }
  }
  return 1;
}

static int frame_redraws_same(lv_display_t *display) {
  static uint32_t before[MAX_PIXELS];
  lv_refr_now(display);
  memcpy(before, pixels, sizeof(uint32_t) * (size_t)(WIDTH * HEIGHT));
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(display);
  return !memcmp(before, pixels, sizeof(uint32_t) * (size_t)(WIDTH * HEIGHT));
}

static void expect_clean_game_over(lv_display_t *display, const char *game) {
  lv_obj_t *card = game_over_card();
  char check[128];
  snprintf(check, sizeof check, "game over: the %s card is up", game);
  expect(card != NULL, check);
  if (!card) return;
  lv_refr_now(display);
  lv_area_t area;
  lv_obj_get_coords(card, &area);
  snprintf(check, sizeof check, "game over: the settled %s card is its own opaque fill", game);
  expect(card_corners_clean(&area), check);
  snprintf(check, sizeof check, "game over: a full redraw of the settled %s card changes nothing",
    game);
  expect(frame_redraws_same(display), check);
}

#define RACER_END_FRAMES_MS 700
#define RACER_END_FRAME_STEP_MS 20
#define RACER_END_SLAM_CHECK_MS 300

static void end_racer_with_art(void) {
  ui_games_set_racer_seed(RACER_CAPTURE_SEED);
  open_built_in_with_art(RACER_ROW);
  stage_racer_car(racer_lane(), 12);
  drive_racer(racer_crashed, 0, 20000, "a crash");
  crash_racer_until_over();
  run_until_game_over_shows();
}

static void capture_racer_end(lv_display_t *display, const char *directory) {
  ui_set_game_best("Racer", 20000);
  end_racer_with_art();
  char name[64];
  for (int shown = 0; shown <= RACER_END_FRAMES_MS; shown += RACER_END_FRAME_STEP_MS) {
    if (shown % 100 == 0) {
      snprintf(name, sizeof name, "end-racer-over-%04d", shown);
      capture_after(display, directory, name, 0);
    }
    if (shown == RACER_END_SLAM_CHECK_MS) {
      expect_card_without_scroll_bar("Racer game over card during the slam");
    }
    run_for(RACER_END_FRAME_STEP_MS);
  }
  expect(!ui_game_over_animating(), "end screens: the Racer game over card settles");
  capture_after(display, directory, "end-racer-game-over", 0);
  expect_clean_game_over(display, "Racer");
  expect(measure_redraw_for(display, GAME_OVER_STILL_MS).frames == 0,
    "end screens: the settled Racer card with art draws no more frames");
  const int hides = ui_scroll_thumb_hides();
  ui_set_hide_scroll_bars(0);
  ui_scroll_refit();
  capture_after(display, directory, "end-racer-after-refresh", 0);
  ui_set_hide_scroll_bars(hides);
  expect_card_without_scroll_bar("Racer game over card");
  press(UI_KEY_BACK, 1);
  set_game_over_bests();
}

static void capture_snake_end(lv_display_t *display, const char *directory, const char *name) {
  end_snake_with_art();
  run_for(END_SCREEN_SETTLE_MS);
  expect_clean_game_over(display, "Snake");
  expect_card_without_scroll_bar("Snake game over card");
  expect(!ui_game_over_animating(), "end screens: the game over card settles in 620 ms");
  const int text_title = text_shown(lv_screen_active(), "GAME OVER") ||
    text_shown(lv_screen_active(), "NEW BEST");
  expect(text_title == !end_screen_pack,
    "end screens: the title is chrome art with the game pack and text without it");
  capture_settled_game_over(display, directory, name);
  press(UI_KEY_BACK, 1);
}

static void capture_title_entrance(lv_display_t *display, const char *directory) {
  end_snake_with_art();
  char name[64];
  for (int frame = 0; frame < TITLE_ENTRANCE_FRAMES; frame++) {
    snprintf(name, sizeof name, "entrance-%03d", frame);
    capture_after(display, directory, name, 0);
    run_for(TITLE_ENTRANCE_STEP_MS);
  }
  press(UI_KEY_BACK, 1);
}

static void capture_stage_card(lv_display_t *display, const char *directory, int row,
  const char *game) {
  char name[64];
  open_built_in_with_art(row);
  snprintf(name, sizeof name, "end-%s-play", game);
  capture_after(display, directory, name, END_SCREEN_PLAY_MS);
  ui_games_jump_to_stage(3, 1);
  snprintf(name, sizeof name, "end-%s-card", game);
  capture_after(display, directory, name, END_SCREEN_CARD_MS);
  snprintf(name, sizeof name, "%s stage card", game);
  expect_card_without_scroll_bar(name);
  quit_built_in();
}

static void capture_snake_pause(lv_display_t *display, const char *directory) {
  open_built_in_with_art(0);
  capture_after(display, directory, "end-snake-play", END_SCREEN_PLAY_MS);
  press(UI_KEY_OK, 1);
  capture_after(display, directory, "end-snake-pause", 0);
  expect_card_without_scroll_bar("pause sheet");
  press(UI_KEY_DOWN, PAUSE_QUIT_ROW);
  press(UI_KEY_OK, 1);
}

static void capture_golf_end(lv_display_t *display, const char *directory) {
  ui_set_game_best("Mini golf v2", 15);
  open_built_in_with_art(4);
  golf_hole_cards_checked = 1;
  for (int hole = 0; hole < GOLF_HOLES; hole++) play_golf_hole(display, directory, hole);
  golf_hole_cards_checked = 0;
  capture_settled_game_over(display, directory, "end-golf-round-over");
  expect_card_without_scroll_bar("Mini golf round card");
  expect_golf_badges_fit("round card");
  expect(!text_shown(ui_games_stage(), "Mini golf"),
    "end screens: the round card hides the HUD title");
  press(UI_KEY_BACK, 1);
}

static void capture_play_fields(lv_display_t *display, const char *directory) {
  static const char *const games[] = {"snake", "tennis", "bricks", "runner", "golf", "racer"};
  char name[64];
  for (int row = 0; row < (int)(sizeof games / sizeof games[0]); row++) {
    open_built_in_with_art(row);
    snprintf(name, sizeof name, "field-%s", games[row]);
    capture_after(display, directory, name, END_SCREEN_PLAY_MS);
    quit_built_in();
  }
}

static int capture_end_screens(lv_display_t *display, const char *directory, const char *which) {
  end_screen_pack = !env_is("FREETVBOX_GAME_PACK", "off");
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  art_work_directory = directory;
  ui_set_games_handlers(&handlers);
  game_art_start(&host_art_source);
  ui_set_games_menu(1);
  set_game_over_bests();
  go_to_rail(RAIL_RECORDINGS);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_RIGHT, 1);
  settle(display);
  if (!strcmp(which, "field")) {
    capture_play_fields(display, directory);
    return 0;
  }
  if (!strcmp(which, "entrance")) {
    capture_title_entrance(display, directory);
    return 0;
  }
  if (!strcmp(which, "racer")) {
    capture_racer_end(display, directory);
    return failures ? 1 : 0;
  }
  capture_snake_end(display, directory, "end-snake-game-over");
  if (!strcmp(which, "game-over")) return 0;
  capture_snake_pause(display, directory);
  capture_stage_card(display, directory, 1, "tennis");
  capture_stage_card(display, directory, 2, "bricks");
  ui_set_game_best("Snake fence level", 30);
  capture_snake_end(display, directory, "end-snake-new-best");
  capture_golf_end(display, directory);
  capture_racer_end(display, directory);
  return failures ? 1 : 0;
}

#define SPRITE_BOARD_EVENTS 64
#define SPRITE_REFRESH_MS 20
#define SPRITE_PLAY_MS 5000
#define SPRITE_OVER_LIMIT_MS 120000

struct sprite_board {
  int running;
  int paused;
  const struct board_game *game;
  struct ui_board_place place;
  struct sprite_frame frame;
  uint32_t *still;
  int ready_held;
  uint32_t keys[SPRITE_BOARD_EVENTS];
  uint32_t keys_written;
  uint32_t keys_read;
  uint32_t events[SPRITE_BOARD_EVENTS];
  uint32_t written;
  uint32_t read;
  int starts;
};

static struct sprite_board sprite_board;

static int sprite_start(const char *name, const struct ui_board_place *place, int best,
  unsigned hints_seen) {
  const struct board_game *game = board_game_named(name);
  if (!game) return 1;
  sprite_board.starts++;
  if (!sprite_board.running) {
    sprite_board.place = *place;
    const size_t count = (size_t)place->width * (size_t)place->height;
    sprite_board.frame = (struct sprite_frame){calloc(count, sizeof(uint32_t)), place->width,
      place->height, place->width};
    const struct board_start start = {place->width, place->height,
      hints_seen & UI_BOARD_HINT_SHIFT ? GAME_BOARD_HINT_SHIFT : 0,
      host_art_ready() ? GAME_ART_PACK_HOST_DIRECTORY : NULL};
    if (game->start(&start)) return 1;
    sprite_board.game = game;
  }
  sprite_board.game->restart(11, best);
  sprite_board.game->draw(&sprite_board.frame, 0);
  sprite_board.keys_read = sprite_board.keys_written;
  sprite_board.running = 1;
  sprite_board.paused = 0;
  if (!sprite_board.ready_held) ui_games_board_frame_ready();
  return 0;
}

static void release_sprite_board_ready(void) {
  sprite_board.ready_held = 0;
  ui_games_board_frame_ready();
}

static void sprite_key(enum ui_key key, int released, int sends_release) {
  const int code = key == UI_KEY_OK ? GAME_BOARD_KEY_OK : key == UI_KEY_LEFT ? GAME_BOARD_KEY_LEFT
    : key == UI_KEY_RIGHT ? GAME_BOARD_KEY_RIGHT : key == UI_KEY_UP ? GAME_BOARD_KEY_UP
    : key == UI_KEY_DOWN ? GAME_BOARD_KEY_DOWN : -1;
  if (code < 0) return;
  const uint32_t flags = (released ? GAME_BOARD_KEY_RELEASED : 0) |
    (sends_release ? GAME_BOARD_KEY_SENDS_RELEASE : 0);
  sprite_board.keys[sprite_board.keys_written++ % SPRITE_BOARD_EVENTS] = (uint32_t)code | flags;
}

static int sprite_state(void *out, size_t size) {
  if (!sprite_board.running || size != sprite_board.game->state_size) return 0;
  memcpy(out, sprite_board.game->state(), size);
  return 1;
}

static int sprite_event(uint32_t *events) {
  if (sprite_board.read == sprite_board.written) return 0;
  *events = sprite_board.events[sprite_board.read++ % SPRITE_BOARD_EVENTS];
  return 1;
}

static void sprite_next_stage(void) {
  if (!sprite_board.running || !sprite_board.game->next_stage) return;
  sprite_board.game->next_stage();
  sprite_board.game->draw(&sprite_board.frame, 0);
  sprite_board.keys_read = sprite_board.keys_written;
  sprite_board.paused = 0;
}

static void sprite_pause(int paused) {
  if (paused && sprite_board.running && sprite_board.game->pause) sprite_board.game->pause();
  sprite_board.paused = paused;
}

static void sprite_quit(void) {
  if (!sprite_board.running) return;
  sprite_board.game->stop();
  free(sprite_board.frame.pixels);
  free(sprite_board.still);
  sprite_board = (struct sprite_board){0};
}

static int sprite_snapshot(const uint32_t **pixels, int *width, int *height) {
  if (!sprite_board.running) return 0;
  const size_t bytes = (size_t)sprite_board.frame.width * (size_t)sprite_board.frame.height * 4;
  free(sprite_board.still);
  sprite_board.still = malloc(bytes);
  if (!sprite_board.still) return 0;
  memcpy(sprite_board.still, sprite_board.frame.pixels, bytes);
  *pixels = sprite_board.still;
  *width = sprite_board.frame.width;
  *height = sprite_board.frame.height;
  return 1;
}

static void step_sprite_board(void) {
  if (!sprite_board.running || sprite_board.paused) return;
  uint32_t events = 0;
  const struct board_game *game = sprite_board.game;
  while (sprite_board.keys_read != sprite_board.keys_written) {
    events |= game->key(sprite_board.keys[sprite_board.keys_read++ % SPRITE_BOARD_EVENTS]);
  }
  events |= game->advance(SPRITE_REFRESH_MS);
  game->draw(&sprite_board.frame, SPRITE_REFRESH_MS);
  if (events) sprite_board.events[sprite_board.written++ % SPRITE_BOARD_EVENTS] = events;
}

static void run_sprite_board_for(int advance_ms, int steer) {
  for (int spent = 0; spent < advance_ms; spent += SPRITE_REFRESH_MS) {
    const struct runner_game *game = runner_board_game();
    const int due = sprite_board.running && (runner_press_due(game) || runner_extra_due(game));
    if (steer && due && ui_game_board_showing()) press(UI_KEY_OK, 1);
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
  }
}

static void capture_sprite_board(lv_display_t *display, const char *directory, const char *name) {
  lv_refr_now(display);
  if (ui_game_board_showing()) {
    const struct ui_board_place *place = &sprite_board.place;
    for (int y = 0; y < place->height; y++) {
      memcpy(pixels + (size_t)(place->y + y) * WIDTH + (size_t)place->x,
        sprite_board.frame.pixels + (size_t)y * (size_t)place->width,
        (size_t)place->width * sizeof(uint32_t));
      uint32_t *target = box_layer + (size_t)(place->y + y) * WIDTH + (size_t)place->x;
      const uint32_t *source = sprite_board.frame.pixels + (size_t)y * (size_t)place->width;
      for (int x = 0; x < place->width; x++) target[x] = source[x] | 0xff000000U;
    }
  }
  char path[512];
  snprintf(path, sizeof path, "%s/%s.bmp", directory, name);
  write_bmp(path);
  printf("%s\n", path);
}

static int run_until_runner_over(void) {
  for (int spent = 0; spent < SPRITE_OVER_LIMIT_MS; spent += SPRITE_REFRESH_MS) {
    if (!ui_game_board_showing() && runner_board_game()->over) return 1;
    run_sprite_board_for(SPRITE_REFRESH_MS, 0);
  }
  return 0;
}

static int capture_runner_child_shield_marks(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  const struct ui_board_handlers board = {sprite_start, sprite_key, sprite_state, sprite_event,
    sprite_pause, sprite_quit, sprite_snapshot, sprite_next_stage, game_art_load_backdrop, NULL};
  ui_set_board_handlers(&board);
  open_runner_with_art();
  expect(ui_game_board_showing(), "shield marks: Runner plays in the sprite board");
  struct runner_game *game = (struct runner_game *)runner_board_game();
  for (int spent = 0; spent < RUNNER_ART_STEER_MS; spent += SPRITE_REFRESH_MS) {
    game->lives = RUNNER_START_LIVES;
    game->shields = RUNNER_MOST_SHIELDS;
    run_sprite_board_for(SPRITE_REFRESH_MS, 1);
  }
  capture_sprite_board(display, directory, "runner-shield-marks-child");
  press(UI_KEY_BACK, 1);
  run_for(200);
  return failures ? 1 : 0;
}

static int capture_runner_sprites(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  const struct ui_board_handlers board = {sprite_start, sprite_key, sprite_state, sprite_event,
    sprite_pause, sprite_quit, sprite_snapshot, sprite_next_stage, game_art_load_backdrop, NULL};
  ui_set_board_handlers(&board);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_play_built_in(3);
  run_for(200);
  expect(ui_game_board_showing(), "runner sprites: Runner plays in the sprite board");
  expect(ui_game_scene() && !strcmp(ui_game_scene(), "game:runner-sprites"),
    "runner sprites: the frame log names the sprite Runner");
  press(UI_KEY_OK, 1);
  run_sprite_board_for(SPRITE_PLAY_MS, 1);
  expect(ui_games_runner()->metres > 0, "runner sprites: the header follows the board state");
  capture_sprite_board(display, directory, "runner-sprites-play");
  press(UI_KEY_BACK, 1);
  run_for(300);
  expect(!ui_game_board_showing() && sprite_board.paused,
    "runner sprites: Back pauses the board and shows the sheet");
  capture_sprite_board(display, directory, "runner-sprites-paused");
  press(UI_KEY_BACK, 1);
  run_for(100);
  expect(ui_game_board_showing() && !sprite_board.paused, "runner sprites: Back resumes play");
  expect(run_until_runner_over(), "runner sprites: the run ends when the lives are gone");
  run_for(1500);
  capture_sprite_board(display, directory, "runner-sprites-game-over");
  const int starts = sprite_board.starts;
  press(UI_KEY_OK, 1);
  run_for(300);
  expect(ui_game_board_showing() && sprite_board.starts == starts + 1 &&
    !runner_board_game()->over, "runner sprites: OK plays again in the same board");
  press(UI_KEY_OK, 1);
  run_sprite_board_for(1000, 1);
  press(UI_KEY_BACK, 1);
  run_for(300);
  sprite_quit();
  ui_game_file_failed("This game stopped");
  run_for(300);
  expect(!ui_game_playing() && !ui_game_board_showing(),
    "runner sprites: a failed board returns to the games list");
  capture_sprite_board(display, directory, "runner-sprites-failed");
  ui_games_play_built_in(0);
  run_for(500);
  expect(ui_game_playing() && !ui_game_board_showing(),
    "runner sprites: Snake plays on LVGL after the sprite Runner");
  capture_sprite_board(display, directory, "runner-sprites-then-snake");
  press(UI_KEY_EXIT, 1);
  run_for(300);
  return failures ? 1 : 0;
}

#define RACER_SPRITES_GAME 5
#define RACER_CLIP_SEED 21
#define RACER_CLIP_FRAMES 750

static void use_sprite_boards(void) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  const struct ui_board_handlers board = {sprite_start, sprite_key, sprite_state, sprite_event,
    sprite_pause, sprite_quit, sprite_snapshot, sprite_next_stage, game_art_load_backdrop, NULL};
  ui_set_board_handlers(&board);
}

static void use_sprite_board_with_art(void) {
  const struct ui_board_handlers board = {sprite_start, sprite_key, sprite_state, sprite_event,
    sprite_pause, sprite_quit, sprite_snapshot, sprite_next_stage, game_art_load_backdrop, NULL};
  ui_set_board_handlers(&board);
}

static void steer_racer_board_for(int advance_ms) {
  for (int spent = 0; spent < advance_ms; spent += SPRITE_REFRESH_MS) {
    const int due = sprite_board.running ? racer_steer_due(racer_board_game()) : 0;
    if (due && ui_game_board_showing()) press(due < 0 ? UI_KEY_LEFT : UI_KEY_RIGHT, 1);
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
  }
}

static void crash_racer_board(void) {
  struct racer_game *game = racer_board_stage();
  game->lives = 1;
  game->blink_ms = 0;
  game->crash_ms = 0;
  for (int i = 0; i < RACER_ITEMS; i++) {
    struct racer_item *item = &game->items[i];
    if (item->kind != RACER_EMPTY) continue;
    *item = (struct racer_item){0};
    item->kind = RACER_BLUE_CAR;
    item->lane = (uint8_t)lroundf(game->x / RACER_LANE_WIDTH + 1);
    item->to_lane = item->lane;
    item->x = racer_lane_x(item->lane);
    item->ahead = 3;
    return;
  }
}

static int run_until_racer_over(void) {
  for (int spent = 0; spent < SPRITE_OVER_LIMIT_MS; spent += SPRITE_REFRESH_MS) {
    if (!ui_game_board_showing() && racer_board_game()->over) return 1;
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
  }
  return 0;
}

static void check_racer_board_keys(void) {
  struct racer_game *game = racer_board_stage();
  game->crash_ms = 0;
  const float target = game->target;
  press(target > racer_lane_x(0) ? UI_KEY_LEFT : UI_KEY_RIGHT, 1);
  step_sprite_board();
  run_for(SPRITE_REFRESH_MS);
  expect(game->target != target, "racer sprites: an arrow reaches the child as a steer");
  hold_racer_key(UI_KEY_UP);
  for (int spent = 0; spent < 600; spent += SPRITE_REFRESH_MS) {
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
  }
  expect(racer_board_game()->gear > 1 && ui_games_racer()->gear == racer_board_game()->gear,
    "racer sprites: holding Up shifts up in the child and the header copy follows");
  release_racer_key(UI_KEY_UP);
  steer_racer_board_for(SPRITE_REFRESH_MS);
  struct racer_game *board_game = racer_board_stage();
  memset(board_game->items, 0, sizeof board_game->items);
  memset(board_game->hazards, 0, sizeof board_game->hazards);
  memset(board_game->jumps, 0, sizeof board_game->jumps);
  board_game->traffic_due = 1e6f;
  const int gear = board_game->gear;
  steer_racer_board_for(1000);
  expect(racer_board_game()->gear == gear, "racer sprites: releasing Up keeps the gear");
}

static int capture_racer_sprites(lv_display_t *display, const char *directory) {
  use_sprite_boards();
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_play_built_in(RACER_SPRITES_GAME);
  run_for(200);
  expect(ui_game_board_showing(), "racer sprites: Racer plays in the sprite board");
  expect(ui_game_scene() && !strcmp(ui_game_scene(), "game:racer-sprites"),
    "racer sprites: the frame log names the sprite Racer");
  expect(scene_holds_lists(ui_animation_scene()), "racer sprites: play holds the list rebuilds");
  steer_racer_board_for(SPRITE_PLAY_MS);
  expect(ui_games_racer()->distance == racer_board_game()->distance &&
    ui_games_racer()->distance > 0, "racer sprites: the header follows the board distance");
  capture_sprite_board(display, directory, "racer-sprites-play");
  check_racer_board_keys();
  hold_racer_key(UI_KEY_UP);
  steer_racer_board_for(200);
  press(UI_KEY_BACK, 1);
  run_for(300);
  expect(!ui_game_board_showing() && sprite_board.paused &&
    racer_board_game()->shift_key == RACER_KEY_NONE,
    "racer sprites: Back pauses the board and lets go of the held key");
  expect(!scene_holds_lists(ui_animation_scene()),
    "racer sprites: a paused board lets the lists rebuild");
  capture_sprite_board(display, directory, "racer-sprites-paused");
  press(UI_KEY_BACK, 1);
  run_for(100);
  expect(ui_game_board_showing() && !sprite_board.paused, "racer sprites: Back resumes play");
  crash_racer_board();
  expect(run_until_racer_over(), "racer sprites: the run ends when the last life is gone");
  run_for(1500);
  expect(ui_games_racer()->over, "racer sprites: the end card reads the board state");
  expect(!scene_holds_lists(ui_animation_scene()),
    "racer sprites: the end card lets the lists rebuild");
  capture_sprite_board(display, directory, "racer-sprites-game-over");
  const int starts = sprite_board.starts;
  run_for(1000);
  press(UI_KEY_OK, 1);
  run_for(300);
  expect(ui_game_board_showing() && sprite_board.starts == starts + 1 &&
    !racer_board_game()->over, "racer sprites: OK plays again in the same board");
  press(UI_KEY_EXIT, 1);
  run_for(300);
  expect(!ui_game_playing() && !sprite_board.running, "racer sprites: Exit ends the board");
  expect(!scene_holds_lists(ui_animation_scene()), "racer sprites: Exit lets the lists rebuild");
  return failures ? 1 : 0;
}

#define RACER_V2_FRAME_MS 40

static void add_racer_v2_prizes(struct racer_game *game, int lane);

static void quiet_racer_board(struct racer_game *game) {
  memset(game->items, 0, sizeof game->items);
  memset(game->hazards, 0, sizeof game->hazards);
  memset(game->jumps, 0, sizeof game->jumps);
  game->air = 0;
  game->carried = 0;
  game->traffic_due = 1e6f;
  game->chip_due = 1e6f;
  game->hazard_due = 1e6f;
  game->next_jump_at = 1e9f;
  game->bend_start = game->travelled + 1e6f;
  game->curve = 0;
  game->stage_shown_ms = 0;
  game->shield_due = 1e9f;
  game->life_due = 1e9f;
}

static void set_racer_board_gear(struct racer_game *game, int gear) {
  game->gear = gear;
  game->last_gear = gear;
  game->throttle = racer_gear_share(gear);
}

static void record_racer_v2(lv_display_t *display, const char *directory, const char *scene,
  int frames) {
  char name[64];
  for (int frame = 0; frame < frames; frame++) {
    for (int spent = 0; spent < RACER_V2_FRAME_MS; spent += SPRITE_REFRESH_MS) {
      step_sprite_board();
      run_for(SPRITE_REFRESH_MS);
    }
    snprintf(name, sizeof name, "racer-v2-%s-%03d", scene, frame);
    capture_sprite_board(display, directory, name);
  }
}

static void settle_racer_board(int ms) {
  for (int spent = 0; spent < ms; spent += SPRITE_REFRESH_MS) {
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
  }
}

static int capture_racer_v2(lv_display_t *display, const char *directory) {
  const int lvgl = env_is("FREETVBOX_RACER_V2", "lvgl");
  art_work_directory = directory;
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  game_art_start(&host_art_source);
  const struct ui_board_handlers board = {sprite_start, sprite_key, sprite_state, sprite_event,
    sprite_pause, sprite_quit, sprite_snapshot, sprite_next_stage, game_art_load_backdrop, NULL};
  if (!lvgl) ui_set_board_handlers(&board);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_play_built_in(RACER_SPRITES_GAME);
  wait_for_art();
  run_for(COVER_OK_GUARD_MS);
  if (!ui_game_board_showing()) press(UI_KEY_OK, 1);
  wait_for_art();
  run_for(200);
  expect(lvgl || ui_game_board_showing(), "racer v2: Racer plays in the sprite board");
  struct racer_game *game = lvgl ? (struct racer_game *)ui_games_racer() : racer_board_stage();
  quiet_racer_board(game);
  set_racer_board_gear(game, 1);
  settle_racer_board(600);
  hold_racer_key(UI_KEY_UP);
  record_racer_v2(display, directory, "gears", 70);
  release_racer_key(UI_KEY_UP);
  expect(game->gear == RACER_GEARS, "racer v2: a held Up reaches gear 5");
  quiet_racer_board(game);
  set_racer_board_gear(game, 4);
  game->shields = 1;
  settle_racer_board(400);
  const int lane = (int)lroundf(game->x / RACER_LANE_WIDTH) + 1;
  game->items[0] = (struct racer_item){.ahead = 40, .x = racer_lane_x(lane),
    .kind = RACER_ORANGE_CAR, .lane = (uint8_t)lane, .to_lane = (uint8_t)lane, .count = 1,
    .turn = 1};
  record_racer_v2(display, directory, "shield", 45);
  expect(game->lives == RACER_START_LIVES && !game->shields,
    "racer v2: the shield takes the crash");
  quiet_racer_board(game);
  set_racer_board_gear(game, 3);
  game->blink_ms = 0;
  settle_racer_board(400);
  game->jumps[0] = (struct racer_jump){.ahead = 55, .flight = RACER_AIR_SECONDS *
    racer_cruise_speed(game), .ramps = (uint8_t)(1u << lane), .life = 1};
  record_racer_v2(display, directory, "life", 60);
  expect(game->lives == RACER_START_LIVES + 1, "racer v2: the life is taken");
  quiet_racer_board(game);
  set_racer_board_gear(game, 3);
  game->shields = 1;
  settle_racer_board(400);
  game->jumps[0] = (struct racer_jump){.ahead = 50, .flight = RACER_AIR_SECONDS *
    racer_cruise_speed(game), .ramps = (uint8_t)(1u << (lane ? 0 : 2)), .gap = 1};
  record_racer_v2(display, directory, "gap", 60);
  expect(game->lives == RACER_START_LIVES + 1 && !game->shields,
    "racer v2: the shield carries the car over the gap");
  quiet_racer_board(game);
  add_racer_v2_prizes(game, lane);
  record_racer_v2(display, directory, "prizes", 30);
  quiet_racer_board(game);
  game->lives = 4;
  game->shields = 2;
  settle_racer_board(200);
  capture_sprite_board(display, directory, "racer-v2-hud-4-lives");
  game->lives = 5;
  game->shields = 3;
  settle_racer_board(200);
  capture_sprite_board(display, directory, "racer-v2-hud-5-lives");
  game->lives = 2;
  game->shields = 0;
  settle_racer_board(200);
  capture_sprite_board(display, directory, "racer-v2-hud-2-lives");
  return failures ? 1 : 0;
}

static void add_racer_v2_prizes(struct racer_game *game, int lane) {
  const int other = lane ? 0 : 2;
  game->items[0] = (struct racer_item){.ahead = 30, .x = racer_lane_x(other), .kind = RACER_CHIP,
    .lane = (uint8_t)other, .to_lane = (uint8_t)other, .count = 3, .turn = 3,
    .spacing = 0.25f * racer_cruise_speed(game), .prize = RACER_SHIELD_PRIZE, .prize_chip = 1};
  game->items[1] = (struct racer_item){.ahead = 45, .x = racer_lane_x(lane), .kind = RACER_CHIP,
    .lane = (uint8_t)lane, .to_lane = (uint8_t)lane, .count = 3, .turn = 3,
    .spacing = 0.25f * racer_cruise_speed(game), .prize = RACER_LIFE_PRIZE, .prize_chip = 2};
}

static int capture_racer_lvgl_clip(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_set_racer_seed(RACER_CLIP_SEED);
  ui_games_play_built_in(RACER_SPRITES_GAME);
  expect(ui_game_playing() && !ui_game_board_showing(), "racer clip: Racer plays on LVGL");
  char name[64];
  for (int i = 0; i < RACER_CLIP_FRAMES; i++) {
    const int due = racer_steer_due(ui_games_racer());
    if (due) press(due < 0 ? UI_KEY_LEFT : UI_KEY_RIGHT, 1);
    snprintf(name, sizeof name, "racer-lvgl-clip-%04d", i);
    capture_after(display, directory, name, SPRITE_REFRESH_MS);
  }
  return failures ? 1 : 0;
}

#define TENNIS_SPRITES_GAME 1
#define TENNIS_CLIP_FRAMES 750
#define TENNIS_SMASH_EVERY 3
#define TENNIS_SWING_LEAD 70.0f
#define TENNIS_SPRITE_PLAY_MS 3000
#define TENNIS_CARD_MS 1800
#define TENNIS_HOLD_MS 400

static int tennis_rally = -1;

static const struct tennis_ball *incoming_tennis_ball(const struct tennis_game *game) {
  const struct tennis_ball *nearest = NULL;
  for (int i = 0; i < game->ball_count; i++) {
    const struct tennis_ball *ball = &game->balls[i];
    if (!tennis_ball_in_play(ball) || ball->speed_x >= 0) continue;
    if (!nearest || ball->x < nearest->x) nearest = ball;
  }
  return nearest;
}

static void steer_tennis(struct tennis_game *game) {
  const struct tennis_ball *ball = incoming_tennis_ball(game);
  if (!ball) return;
  const float offset = ball->rally / 2 % 2 ? 24.0f : -30.0f;
  const float wanted = ball->y + TENNIS_BALL_SIZE / 2 - TENNIS_PADDLE_HEIGHT / 2 + offset;
  game->player_target = fminf(fmaxf(wanted, 0), tennis_travel());
  const float face = TENNIS_PADDLE_INSET + TENNIS_PADDLE_WIDTH;
  const int smash_turn = ball->rally % TENNIS_SMASH_EVERY == 1;
  if (!smash_turn || ball->rally == tennis_rally || ball->x - face > TENNIS_SWING_LEAD) return;
  press(UI_KEY_OK, 1);
  tennis_rally = ball->rally;
}

static void run_tennis_board_for(int advance_ms, int steer) {
  for (int spent = 0; spent < advance_ms; spent += SPRITE_REFRESH_MS) {
    if (steer && sprite_board.running && ui_game_board_showing()) {
      steer_tennis(tennis_board_stage());
    }
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
    game_art_apply();
  }
}

static void settle_tennis_board(void) {
  tennis_board_wait_for_art();
  wait_for_art();
  run_tennis_board_for(SPRITE_REFRESH_MS, 1);
}

static void capture_tennis_match(lv_display_t *display, const char *directory, int match) {
  char name[64];
  snprintf(name, sizeof name, "tennis-sprites-%s-%dp-match-%d",
    host_art_ready() ? "art" : "plain", HEIGHT, match);
  capture_sprite_board(display, directory, name);
}

static void end_tennis_point(enum tennis_side scorer) {
  struct tennis_game *game = tennis_board_stage();
  game->scores[scorer] = TENNIS_WINNING_SCORE - 1;
  for (int i = 0; i < game->ball_count; i++) {
    struct tennis_ball *ball = &game->balls[i];
    ball->serve_wait_ms = 0;
    ball->away_ms = 0;
    ball->y = TENNIS_HEIGHT / 2;
    ball->speed_y = 0;
    ball->x = scorer == TENNIS_PLAYER ? TENNIS_WIDTH - 1 : 1 - TENNIS_BALL_SIZE;
    ball->speed_x = scorer == TENNIS_PLAYER ? 2000.0f : -2000.0f;
  }
  game->player_target = game->balls[0].y < TENNIS_HEIGHT / 2 ? tennis_travel() : 0;
}

static void check_tennis_board_keys(void) {
  struct tennis_game *game = tennis_board_stage();
  game->player_target = tennis_travel() / 2;
  hold_racer_key(UI_KEY_DOWN);
  run_tennis_board_for(SPRITE_REFRESH_MS, 0);
  const float stepped = game->player_target;
  expect(stepped > tennis_travel() / 2, "tennis sprites: Down reaches the child as a paddle step");
  run_tennis_board_for(TENNIS_HOLD_MS, 0);
  expect(game->player_target > stepped,
    "tennis sprites: a held Down keeps the paddle running in the child");
  press(UI_KEY_BACK, 1);
  run_for(200);
  expect(!ui_game_board_showing() && sprite_board.paused,
    "tennis sprites: Back pauses the board and shows the sheet");
  press(UI_KEY_BACK, 1);
  run_tennis_board_for(SPRITE_REFRESH_MS, 0);
  const float resumed = game->player_target;
  run_tennis_board_for(TENNIS_HOLD_MS, 0);
  expect(game->player_target == resumed, "tennis sprites: the pause ends the held Down");
  release_racer_key(UI_KEY_DOWN);
  game->smashes_used = TENNIS_SMASHES_PER_POINT;
  game->swing_ms = TENNIS_SWING_REST_MS;
  press(UI_KEY_OK, 1);
  run_tennis_board_for(SPRITE_REFRESH_MS, 0);
  expect(game->swing_ms >= TENNIS_SWING_REST_MS,
    "tennis sprites: with no smashes left OK does not swing in the child");
  game->smashes_used = 0;
  press(UI_KEY_OK, 1);
  run_tennis_board_for(SPRITE_REFRESH_MS, 0);
  expect(game->swing_ms < TENNIS_SWING_REST_MS && ui_games_tennis()->swing_ms == game->swing_ms,
    "tennis sprites: OK swings in the child and the header copy follows");
}

static int tennis_board_game_match(void) {
  return tennis_board_state()->game.match;
}

static void win_tennis_match(int match) {
  end_tennis_point(TENNIS_PLAYER);
  run_tennis_board_for(TENNIS_CARD_MS, 0);
  expect(!ui_game_board_showing() && ui_games_tennis()->over,
    "tennis sprites: a won match shows the match card");
  press(UI_KEY_OK, 1);
  run_tennis_board_for(SPRITE_REFRESH_MS, 0);
  expect(ui_game_board_showing() && tennis_board_game_match() == match + 1 &&
    ui_games_tennis()->match == match + 1,
    "tennis sprites: OK on the card starts the next match in the child");
}

static int capture_tennis_sprites(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  const struct ui_board_handlers board = {sprite_start, sprite_key, sprite_state, sprite_event,
    sprite_pause, sprite_quit, sprite_snapshot, sprite_next_stage, game_art_load_backdrop, NULL};
  ui_set_board_handlers(&board);
  art_work_directory = directory;
  game_art_start(&host_art_source);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_play_built_in(TENNIS_SPRITES_GAME);
  wait_for_art();
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  expect(!host_art_ready() || (ui_games_tennis_stand_shown() && !ui_games_tile_shown()),
    "tennis sprites: Tennis opens on the stand, never the racket tile");
  wait_for_art();
  run_tennis_board_for(200, 0);
  expect(!host_art_ready() || (ui_games_tennis_stand_shown() && !ui_games_tile_shown()),
    "tennis sprites: the stand stays once the board reports its court");
  expect(ui_game_board_showing(), "tennis sprites: Tennis plays in the sprite board");
  expect(ui_game_scene() && !strcmp(ui_game_scene(), "game:tennis-sprites"),
    "tennis sprites: the frame log names the sprite Tennis");
  expect(tennis_board_has_art() == host_art_ready(),
    "tennis sprites: the board paints the court only when the pack is ready");
  run_tennis_board_for(TENNIS_SPRITE_PLAY_MS, 1);
  settle_tennis_board();
  expect(!host_art_ready() || game_art_bytes_held() >= (size_t)(WIDTH * HEIGHT * 4),
    "tennis sprites: the TV app holds the stand of the match");
  const struct tennis_game *shown = &tennis_board_state()->game;
  expect(ui_games_tennis()->match == 1 &&
    ui_games_tennis()->scores[TENNIS_COMPUTER] == shown->scores[TENNIS_COMPUTER],
    "tennis sprites: the header follows the board state");
  capture_tennis_match(display, directory, 1);
  check_tennis_board_keys();
  for (int match = 1; match < TENNIS_COURTS; match++) {
    win_tennis_match(match);
    run_tennis_board_for(TENNIS_SPRITE_PLAY_MS, 1);
    settle_tennis_board();
    capture_tennis_match(display, directory, match + 1);
  }
  end_tennis_point(TENNIS_COMPUTER);
  run_tennis_board_for(TENNIS_CARD_MS, 0);
  expect(ui_games_tennis()->over && !ui_game_board_showing(),
    "tennis sprites: a lost match ends the run");
  capture_sprite_board(display, directory, "tennis-sprites-game-over");
  const int starts = sprite_board.starts;
  run_for(1000);
  press(UI_KEY_OK, 1);
  run_tennis_board_for(300, 1);
  expect(ui_game_board_showing() && sprite_board.starts == starts + 1 &&
    tennis_board_game_match() == 1 && ui_games_tennis()->match == 1,
    "tennis sprites: OK plays again from match 1 in the same board");
  press(UI_KEY_EXIT, 1);
  run_for(300);
  expect(!ui_game_playing() && !sprite_board.running, "tennis sprites: Exit ends the board");
  return failures ? 1 : 0;
}

#define LOAD_POP_IN_MS 100
#define LOAD_BOB_MS 900
#define LOAD_HELD_MS 1500
#define LOAD_POP_OUT_LIMIT_MS 900
#define LOAD_OUT_STEP_MS 60

static void open_cover_before_stand(int game) {
  ui_games_play_built_in(game);
  const struct timespec pause = {0, 1000000};
  while (!ui_game_intro_art_opa() && game_art_busy()) {
    nanosleep(&pause, NULL);
    game_art_apply();
  }
  run_for(COVER_OK_GUARD_MS);
}

static void capture_load_frame(lv_display_t *display, const char *directory, int game,
  int frame, int advance_ms) {
  char name[64];
  snprintf(name, sizeof name, "gl-%s-%02d", art_game_names[game], frame);
  run_for(advance_ms);
  capture_sprite_board(display, directory, name);
}

static int run_until_load_cover_ends(lv_display_t *display, const char *directory, int game,
  int first_frame) {
  int frame = first_frame;
  for (int spent = 0; spent < LOAD_POP_OUT_LIMIT_MS && ui_game_load_showing();
    spent += LOAD_OUT_STEP_MS) {
    capture_load_frame(display, directory, game, frame++, LOAD_OUT_STEP_MS);
  }
  return frame;
}

#define LOAD_HINT_CHECK_MS 4500

static void check_help_on_load_cover(void) {
  press(UI_KEY_BLUE, 1);
  release_sprite_board_ready();
  run_for(LOAD_POP_OUT_LIMIT_MS);
  expect(ui_help_showing() && ui_game_load_showing(),
    "game load: Help opens over the cover and holds the cover while open");
  press(UI_KEY_BACK, 1);
  sprite_board.ready_held = 1;
}

static void check_game_load(lv_display_t *display, const char *directory, int game) {
  sprite_board.ready_held = 1;
  if (game == TENNIS_SPRITES_GAME) open_cover_before_stand(game);
  else open_intro_with_art(game);
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  expect(ui_game_load_showing() && !ui_game_board_showing(),
    "game load: OK covers the stage until the board draws its first frame");
  capture_load_frame(display, directory, game, 0, LOAD_POP_IN_MS);
  expect(ui_game_load_chips_shown() > 0, "game load: the chips pop in on the cover");
  capture_load_frame(display, directory, game, 1, LOAD_BOB_MS);
  capture_load_frame(display, directory, game, 2, LOAD_HELD_MS - LOAD_BOB_MS);
  expect(ui_game_load_showing(), "game load: the chips stay while the board loads");
  if (game != TENNIS_SPRITES_GAME) check_help_on_load_cover();
  release_sprite_board_ready();
  const int waits_for_stand = game == TENNIS_SPRITES_GAME && host_art_ready() &&
    !ui_games_tennis_stand_shown();
  if (waits_for_stand) {
    run_for(LOAD_POP_OUT_LIMIT_MS);
    expect(ui_game_load_showing() && ui_game_load_chips_shown() == BRAND_CHIP_COUNT,
      "game load: the cover waits for the Tennis stand");
    wait_for_art();
  }
  const int frame = run_until_load_cover_ends(display, directory, game, 3);
  expect(!ui_game_load_showing() && ui_game_board_showing(),
    "game load: the chips pop out and the board shows in a hard cut");
  expect(game != TENNIS_SPRITES_GAME || !host_art_ready() || ui_games_tennis_stand_shown(),
    "game load: Tennis shows its stand when the cover ends");
  capture_load_frame(display, directory, game, frame, 0);
  run_for(LOAD_HINT_CHECK_MS);
  expect(ui_games_play_hints_shown(), "game load: the play hints get their full time after the cut");
  press(UI_KEY_EXIT, 1);
  run_for(300);
  expect(!ui_game_playing() && !ui_game_load_showing(), "game load: Exit ends the game");
}

static void check_game_load_exit(int game) {
  sprite_board.ready_held = 1;
  open_intro_with_art(game);
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  run_for(LOAD_BOB_MS);
  press(UI_KEY_BACK, 1);
  run_for(100);
  expect(!ui_game_playing() && !ui_game_load_showing() && !sprite_board.running,
    "game load: Back on the cover quits the game");
}

static int capture_game_load(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  const struct ui_board_handlers board = {sprite_start, sprite_key, sprite_state, sprite_event,
    sprite_pause, sprite_quit, sprite_snapshot, sprite_next_stage, game_art_load_backdrop, NULL};
  ui_set_board_handlers(&board);
  art_work_directory = directory;
  game_art_start(&host_art_source);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  check_game_load(display, directory, TENNIS_SPRITES_GAME);
  check_game_load(display, directory, 0);
  check_game_load_exit(0);
  return failures ? 1 : 0;
}

static int capture_tennis_lvgl_clip(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_play_built_in(TENNIS_SPRITES_GAME);
  expect(ui_game_playing() && !ui_game_board_showing(), "tennis clip: Tennis plays on LVGL");
  char name[64];
  for (int i = 0; i < TENNIS_CLIP_FRAMES; i++) {
    steer_tennis(ui_games_tennis());
    snprintf(name, sizeof name, "tennis-lvgl-clip-%04d", i);
    capture_after(display, directory, name, SPRITE_REFRESH_MS);
  }
  return failures ? 1 : 0;
}

#define GOLF_SPRITES_GAME 4
#define GOLF_CLIP_FIRST_HOLE 16
#define GOLF_CLIP_AIM_MS 500
#define GOLF_CLIP_CARD_MS 1400
#define GOLF_CLIP_STEP_LIMIT 3000
#define GOLF_SPRITE_LAST_HOLE 17

static void step_golf_board_for(int advance_ms) {
  for (int spent = 0; spent < advance_ms; spent += SPRITE_REFRESH_MS) {
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
  }
}

static void play_golf_board_hole(int hole) {
  for (int shot = 0; shot < GOLF_STROKE_CAP; shot++) {
    if (golf_board_game()->phase != GOLF_AIMING) return;
    const struct golf_shot planned = golf_course_shots[hole][shot];
    if (planned.notch) golf_board_stage()->aim_degrees = planned.aim;
    const int notch = planned.notch ? planned.notch : 1;
    for (int i = 0; i < GOLF_CLIP_STEP_LIMIT && golf_power_notch(golf_board_game()) != notch; i++) {
      step_golf_board_for(SPRITE_REFRESH_MS);
    }
    press(UI_KEY_OK, 1);
    step_golf_board_for(SPRITE_REFRESH_MS);
    for (int i = 0; i < GOLF_CLIP_STEP_LIMIT && golf_board_game()->phase == GOLF_ROLLING; i++) {
      step_golf_board_for(SPRITE_REFRESH_MS);
    }
  }
}

static void step_golf_board_until_card(void) {
  for (int i = 0; i < GOLF_CLIP_STEP_LIMIT && golf_board_game()->phase == GOLF_HOLE_DONE; i++) {
    step_golf_board_for(SPRITE_REFRESH_MS);
  }
}

static void check_golf_board_keys(void) {
  const int aim = golf_board_game()->aim_degrees;
  press(UI_KEY_RIGHT, 1);
  step_golf_board_for(SPRITE_REFRESH_MS);
  expect(golf_board_game()->aim_degrees == (aim + GOLF_AIM_STEP) % 360 &&
    ui_games_golf()->aim_degrees == golf_board_game()->aim_degrees,
    "golf sprites: Right turns the aim in the child and the UI copy follows");
  press(UI_KEY_DOWN, 1);
  step_golf_board_for(SPRITE_REFRESH_MS);
  expect(golf_board_game()->aim_degrees == (aim + GOLF_AIM_STEP + GOLF_AIM_FINE_STEP) % 360,
    "golf sprites: Down turns the aim one fine step");
}

static void use_golf_sprite_art(const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  const struct ui_board_handlers board = {sprite_start, sprite_key, sprite_state, sprite_event,
    sprite_pause, sprite_quit, sprite_snapshot, sprite_next_stage, game_art_load_backdrop, NULL};
  ui_set_board_handlers(&board);
  art_work_directory = directory;
  game_art_start(&host_art_source);
}

static void check_golf_board_state_guard(void) {
  struct golf_game *stage = golf_board_stage();
  const int power_ms = stage->power_ms;
  const int hole = stage->hole;
  stage->power_ms = GOLF_POWER_MS + 1;
  run_for(SPRITE_REFRESH_MS);
  expect(ui_games_golf()->power_ms != GOLF_POWER_MS + 1,
    "golf sprites: the UI skips a board state with power out of range");
  stage->power_ms = power_ms;
  stage->hole = hole;
  run_for(SPRITE_REFRESH_MS);
}

static int capture_golf_sprites(lv_display_t *display, const char *directory) {
  use_golf_sprite_art(directory);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  open_game_with_art(GOLF_SPRITES_GAME);
  expect(ui_game_board_showing(), "golf sprites: Mini golf plays in the sprite board");
  expect(ui_game_scene() && !strcmp(ui_game_scene(), "game:golf-sprites"),
    "golf sprites: the frame log names the sprite Mini golf");
  step_golf_board_for(500);
  capture_sprite_board(display, directory, "golf-sprites-aim");
  check_golf_board_keys();
  check_golf_board_state_guard();
  play_golf_board_hole(0);
  expect(ui_games_golf()->strokes[0] == golf_board_game()->strokes[0] &&
    golf_board_game()->strokes[0] > 0, "golf sprites: the header copy counts the strokes");
  step_golf_board_for(600);
  capture_sprite_board(display, directory, "golf-sprites-holed");
  step_golf_board_until_card();
  step_golf_board_for(GOLF_CLIP_CARD_MS);
  expect(golf_board_game()->phase == GOLF_PROGRESS, "golf sprites: the scorecard follows a hole");
  capture_sprite_board(display, directory, "golf-sprites-scorecard");
  press(UI_KEY_OK, 1);
  step_golf_board_for(100);
  expect(golf_board_game()->hole == 1 && ui_games_golf()->hole == 1 &&
    ui_games_golf()->course == golf_hole_at(1), "golf sprites: OK on the scorecard starts hole 2");
  press(UI_KEY_BACK, 1);
  run_for(300);
  expect(!ui_game_board_showing() && sprite_board.paused,
    "golf sprites: Back pauses the board");
  capture_sprite_board(display, directory, "golf-sprites-paused");
  press(UI_KEY_BACK, 1);
  run_for(100);
  expect(ui_game_board_showing() && !sprite_board.paused, "golf sprites: Back resumes play");
  golf_board_start_hole(GOLF_SPRITE_LAST_HOLE);
  step_golf_board_for(100);
  play_golf_board_hole(GOLF_SPRITE_LAST_HOLE);
  step_golf_board_for(GOLF_HOLE_DONE_MS + 200);
  expect(ui_games_golf()->phase == GOLF_OVER, "golf sprites: the round ends after hole 18");
  for (int i = 0; i < 300 && ui_game_board_showing(); i++) step_golf_board_for(SPRITE_REFRESH_MS);
  run_for(1500);
  capture_sprite_board(display, directory, "golf-sprites-game-over");
  expect(!ui_game_board_showing(), "golf sprites: the end card replaces the board");
  const int starts = sprite_board.starts;
  run_for(1000);
  press(UI_KEY_OK, 1);
  run_for(300);
  expect(ui_game_board_showing() && sprite_board.starts == starts + 1 &&
    golf_board_game()->hole == 0 && golf_board_game()->strokes[0] == 0,
    "golf sprites: OK plays again in the same board");
  press(UI_KEY_EXIT, 1);
  run_for(300);
  expect(!ui_game_playing() && !sprite_board.running, "golf sprites: Exit ends the board");
  return failures ? 1 : 0;
}

static void step_golf_lvgl_clip(lv_display_t *display, const char *directory, int *frame) {
  char name[64];
  snprintf(name, sizeof name, "golf-lvgl-clip-%04d", (*frame)++);
  capture_after(display, directory, name, SPRITE_REFRESH_MS);
}

static void play_golf_lvgl_hole(lv_display_t *display, const char *directory, int *frame,
  int hole) {
  struct golf_game *game = (struct golf_game *)ui_games_golf();
  for (int shot = 0; shot < GOLF_STROKE_CAP; shot++) {
    if (game->phase != GOLF_AIMING) return;
    const struct golf_shot planned = golf_course_shots[hole][shot];
    if (planned.notch) game->aim_degrees = planned.aim;
    const int notch = planned.notch ? planned.notch : 1;
    for (int i = 0; i < GOLF_CLIP_STEP_LIMIT && golf_power_notch(game) != notch; i++) {
      step_golf_lvgl_clip(display, directory, frame);
    }
    press(UI_KEY_OK, 1);
    for (int i = 0; i < GOLF_CLIP_STEP_LIMIT && game->phase == GOLF_ROLLING; i++) {
      step_golf_lvgl_clip(display, directory, frame);
    }
  }
}

static int capture_golf_lvgl_clip(lv_display_t *display, const char *directory) {
  struct golf_game *game = open_golf_for_mockup(display);
  game->hole = GOLF_CLIP_FIRST_HOLE;
  ui_games_golf_show(golf_hole_at(GOLF_CLIP_FIRST_HOLE));
  int frame = 0;
  for (int hole = GOLF_CLIP_FIRST_HOLE; hole < GOLF_HOLES; hole++) {
    for (int spent = 0; spent < GOLF_CLIP_AIM_MS; spent += SPRITE_REFRESH_MS) {
      step_golf_lvgl_clip(display, directory, &frame);
    }
    play_golf_lvgl_hole(display, directory, &frame, hole);
    for (int i = 0; i < GOLF_CLIP_STEP_LIMIT && game->phase == GOLF_HOLE_DONE; i++) {
      step_golf_lvgl_clip(display, directory, &frame);
    }
    if (game->phase != GOLF_PROGRESS) break;
    for (int spent = 0; spent < GOLF_CLIP_CARD_MS; spent += SPRITE_REFRESH_MS) {
      step_golf_lvgl_clip(display, directory, &frame);
    }
    press(UI_KEY_OK, 1);
  }
  for (int spent = 0; spent < GOLF_CLIP_CARD_MS; spent += SPRITE_REFRESH_MS) {
    step_golf_lvgl_clip(display, directory, &frame);
  }
  return failures ? 1 : 0;
}

#define SNAKE_SPRITES_GAME 0
#define BRICKS_SPRITES_GAME 2
#define BOARD_CLIP_SEED 21
#define BOARD_CLIP_FRAMES 750
#define BOARD_CLIP_STEER_FRAMES 600
#define BRICKS_STEER_EVERY 4
#define SKIP_AFTER_MS 400

static enum ui_key snake_turn_key(int turn) {
  if (turn == SNAKE_UP) return UI_KEY_UP;
  if (turn == SNAKE_DOWN) return UI_KEY_DOWN;
  return turn == SNAKE_LEFT ? UI_KEY_LEFT : UI_KEY_RIGHT;
}

static void play_snake_board_for(int advance_ms, int steer) {
  for (int spent = 0; spent < advance_ms; spent += SPRITE_REFRESH_MS) {
    const int turn = sprite_board.running ? snake_autopilot_turn(snake_board_game())
      : AUTOPILOT_NO_TURN;
    const int turning = steer && turn != AUTOPILOT_NO_TURN && ui_game_board_showing();
    if (turning) press(snake_turn_key(turn), 1);
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
  }
}

static int run_until_board_finished(void) {
  for (int spent = 0; spent < SPRITE_OVER_LIMIT_MS; spent += SPRITE_REFRESH_MS) {
    if (!ui_game_board_showing()) return 1;
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
  }
  return 0;
}

static void check_snake_board_lives(void) {
  struct snake_game *game = snake_board_stage();
  game->lives = 2;
  fence_every_side(game);
  const int lives = ui_games_snake()->lives;
  for (int spent = 0; spent < SPRITE_OVER_LIMIT_MS && snake_board_game()->lives == 2;
    spent += SPRITE_REFRESH_MS) {
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
  }
  run_for(SPRITE_REFRESH_MS);
  expect(ui_games_snake()->lives == 1 && lives != 1 && ui_game_board_showing(),
    "snake sprites: a lost life reaches the header and play goes on");
}

#define FENCE_ROW 6
#define FENCE_BODY 6

static void stage_fence_snake(int x, int level, struct snake_cell food) {
  struct snake_game *game = snake_board_stage();
  game->foods_eaten = level - 1;
  game->length = FENCE_BODY;
  game->growth = 0;
  for (int i = 0; i < FENCE_BODY; i++) {
    game->body[i] = snake_wrapped((struct snake_cell){(int8_t)(x - i), FENCE_ROW});
  }
  game->heading = SNAKE_RIGHT;
  game->turn_count = 0;
  game->food = food;
  game->wait_ms = 0;
  game->pending_ms = 0;
  game->step_ms = 200;
  game->bonus_count = 0;
  game->bumper_steps = 0;
  game->bump_ms = 0;
  game->lives = SNAKE_START_LIVES;
  for (int r = 0; r < SNAKE_RIVALS; r++) game->rivals[r].state = SNAKE_RIVAL_ABSENT;
}

static void capture_fence_frames(lv_display_t *display, const char *directory, const char *scene,
  int frames, int steer) {
  char name[96];
  for (int frame = 0; frame < frames; frame++) {
    play_snake_board_for(SPRITE_REFRESH_MS, steer);
    snprintf(name, sizeof name, "snake-fence-%s-%03d", scene, frame);
    capture_sprite_board(display, directory, name);
  }
}

static int capture_snake_fence(lv_display_t *display, const char *directory) {
  art_work_directory = directory;
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  const struct ui_board_handlers board = {sprite_start, sprite_key, sprite_state, sprite_event,
    sprite_pause, sprite_quit, sprite_snapshot, sprite_next_stage, game_art_load_backdrop, NULL};
  ui_set_board_handlers(&board);
  game_art_start(&host_art_source);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  open_game_with_art(SNAKE_SPRITES_GAME);
  expect(ui_game_board_showing(), "snake fence: Snake plays in the sprite board");
  struct snake_game *game = snake_board_stage();
  play_snake_board_for(400, 0);
  stage_fence_snake(SNAKE_COLUMNS - 6, 4, (struct snake_cell){6, 2});
  play_snake_board_for(200, 0);
  capture_fence_frames(display, directory, "wrap", 80, 0);
  stage_fence_snake(8, SNAKE_FENCE_FIRST_LEVEL - 1, (struct snake_cell){10, FENCE_ROW});
  play_snake_board_for(200, 0);
  capture_fence_frames(display, directory, "warning", 160, 0);
  expect(game->fence.sides == SNAKE_SIDES_ACROSS, "snake fence: level 7 starts the fence");
  capture_fence_frames(display, directory, "live", 60, 1);
  expect(snake_fence_solid(game) == SNAKE_SIDES_ACROSS, "snake fence: the fence goes live");
  game->fence = (struct snake_fence){.sides = SNAKE_SIDES_ACROSS, .gems = 4, .gems_left = 4,
    .clean = 1};
  game->bumpers = SNAKE_START_BUMPERS;
  stage_fence_snake(SNAKE_COLUMNS - 5, SNAKE_FENCE_FIRST_LEVEL, (struct snake_cell){3, 11});
  play_snake_board_for(200, 0);
  capture_fence_frames(display, directory, "bump", 70, 0);
  game->fence.gems_left = 1;
  stage_fence_snake(9, SNAKE_FENCE_FIRST_LEVEL + 1, (struct snake_cell){12, FENCE_ROW});
  play_snake_board_for(200, 0);
  capture_fence_frames(display, directory, "down", 70, 0);
  expect(!game->fence.sides && game->fence.finished, "snake fence: the last gem switches it off");
  stage_fence_snake(SNAKE_COLUMNS / 2, 21, (struct snake_cell){SNAKE_COLUMNS / 2 + 2, FENCE_ROW});
  play_snake_board_for(200, 0);
  capture_fence_frames(display, directory, "all-warning", 40, 0);
  game->heading = SNAKE_UP;
  capture_fence_frames(display, directory, "all-wrap", 120, 0);
  capture_fence_frames(display, directory, "all-live", 60, 1);
  expect(snake_fence_solid(game) == SNAKE_SIDES_ALL, "snake fence: level 22 goes live on every side");
  game->fence = (struct snake_fence){.sides = SNAKE_SIDES_ACROSS, .gems = 2, .gems_left = 2,
    .finished = 1};
  game->bumpers = 0;
  stage_fence_snake(SNAKE_COLUMNS - 4, SNAKE_FENCE_FIRST_LEVEL + 2, (struct snake_cell){3, 11});
  play_snake_board_for(200, 0);
  capture_fence_frames(display, directory, "zap", 50, 0);
  press(UI_KEY_BACK, 1);
  run_for(200);
  return failures ? 1 : 0;
}

static int capture_snake_fence_lvgl(lv_display_t *display, const char *directory) {
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_play_built_in(SNAKE_SPRITES_GAME);
  pass_game_intro();
  run_for(SNAKE_START_WAIT_MS);
  struct snake_game *game = ui_games_snake();
  game->foods_eaten = SNAKE_FENCE_FIRST_LEVEL - 1;
  game->fence = (struct snake_fence){.sides = SNAKE_SIDES_ALL, .warning_steps = 15,
    .warning_length = 15, .gems = 4, .gems_left = 4, .clean = 1};
  game->pending_ms = -100000;
  capture_after(display, directory, "snake-fence-lvgl-warning-0", 20);
  capture_after(display, directory, "snake-fence-lvgl-warning-1", 80);
  game->fence.warning_steps = 0;
  capture_after(display, directory, "snake-fence-lvgl-live-0", 20);
  capture_after(display, directory, "snake-fence-lvgl-live-1", 80);
  return failures ? 1 : 0;
}

static int capture_snake_fence_lvgl_kinds(lv_display_t *display, const char *directory) {
  static const char *const names[SNAKE_FENCE_KINDS] = {"electric", "fire", "stone"};
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_play_built_in(SNAKE_SPRITES_GAME);
  pass_game_intro();
  run_for(SNAKE_START_WAIT_MS);
  struct snake_game *game = ui_games_snake();
  char name[64];
  for (int kind = 0; kind < SNAKE_FENCE_KINDS; kind++) {
    game->foods_eaten = 29;
    game->lives = SNAKE_MOST_LIVES;
    game->bumpers = 0;
    game->fence = (struct snake_fence){.sides = SNAKE_SIDES_ALL, .gems = 4, .gems_left = 4,
      .finished = kind};
    const int lives = game->lives;
    for (int frame = 0; frame < 160 && game->lives == lives; frame++) run_for(40);
    for (int frame = 0; frame < 30; frame++) {
      snprintf(name, sizeof name, "snake-fence-lvgl-kill-%s-%03d", names[kind], frame);
      capture_after(display, directory, name, 40);
    }
    expect(game->lives == lives - 1, "snake fence lvgl: the live fence costs a life");
    run_for(800);
  }
  return failures ? 1 : 0;
}

static void stage_fence_kind(struct snake_game *game, int kind, int warning_steps) {
  game->fence = (struct snake_fence){.sides = SNAKE_SIDES_ALL, .warning_steps = warning_steps,
    .warning_length = warning_steps ? 12 : 0, .gems = 4, .gems_left = 4, .finished = kind};
  game->bumpers = 0;
}

static int capture_snake_fence_kinds(lv_display_t *display, const char *directory) {
  static const char *const names[SNAKE_FENCE_KINDS] = {"electric", "fire", "stone"};
  art_work_directory = directory;
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  const struct ui_board_handlers board = {sprite_start, sprite_key, sprite_state, sprite_event,
    sprite_pause, sprite_quit, sprite_snapshot, sprite_next_stage, game_art_load_backdrop, NULL};
  ui_set_board_handlers(&board);
  game_art_start(&host_art_source);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  open_game_with_art(SNAKE_SPRITES_GAME);
  expect(ui_game_board_showing(), "snake fence kinds: Snake plays in the sprite board");
  struct snake_game *game = snake_board_stage();
  play_snake_board_for(400, 0);
  stage_fence_snake(SNAKE_COLUMNS - 3, 30, (struct snake_cell){3, 11});
  stage_fence_kind(game, SNAKE_FENCE_ELECTRIC, 0);
  play_snake_board_for(1800, 0);
  char scene[48];
  for (int kind = 0; kind < SNAKE_FENCE_KINDS; kind++) {
    stage_fence_snake(9, 30, (struct snake_cell){3, 11});
    stage_fence_kind(game, kind, 12);
    play_snake_board_for(100, 0);
    snprintf(scene, sizeof scene, "warning-%s", names[kind]);
    capture_fence_frames(display, directory, scene, 30, 0);
    stage_fence_snake(9, 30, (struct snake_cell){3, 11});
    stage_fence_kind(game, kind, 0);
    game->heading = SNAKE_UP;
    play_snake_board_for(100, 0);
    snprintf(scene, sizeof scene, "idle-%s", names[kind]);
    stage_fence_snake(9, 30, (struct snake_cell){3, 11});
    game->step_ms = 100000;
    capture_fence_frames(display, directory, scene, 40, 0);
    stage_fence_snake(SNAKE_COLUMNS - 3, 30, (struct snake_cell){3, 11});
    stage_fence_kind(game, kind, 0);
    play_snake_board_for(40, 0);
    snprintf(scene, sizeof scene, "kill-%s", names[kind]);
    capture_fence_frames(display, directory, scene, 85, 0);
    expect(game->lives == SNAKE_START_LIVES - 1, "snake fence kinds: the live fence costs a life");
    play_snake_board_for(1200, 0);
  }
  stage_fence_snake(SNAKE_COLUMNS - 3, 30, (struct snake_cell){3, 11});
  stage_fence_kind(game, SNAKE_FENCE_STONE, 0);
  game->lives = 1;
  play_snake_board_for(40, 0);
  capture_fence_frames(display, directory, "over-stone", 110, 0);
  expect(game->over, "snake fence kinds: the last life ends the game at the fence");
  press(UI_KEY_BACK, 1);
  run_for(200);
  return failures ? 1 : 0;
}

static int capture_snake_sprites(lv_display_t *display, const char *directory) {
  use_sprite_boards();
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_play_built_in(SNAKE_SPRITES_GAME);
  run_for(200);
  expect(ui_game_board_showing(), "snake sprites: Snake plays in the sprite board");
  expect(ui_game_scene() && !strcmp(ui_game_scene(), "game:snake-sprites"),
    "snake sprites: the frame log names the sprite Snake");
  play_snake_board_for(SPRITE_PLAY_MS, 1);
  expect(ui_games_snake()->foods_eaten == snake_board_game()->foods_eaten &&
    snake_board_game()->foods_eaten > 0, "snake sprites: the header follows the board level");
  capture_sprite_board(display, directory, "snake-sprites-play");
  press(UI_KEY_BACK, 1);
  run_for(300);
  expect(!ui_game_board_showing() && sprite_board.paused, "snake sprites: Back pauses the board");
  capture_sprite_board(display, directory, "snake-sprites-paused");
  press(UI_KEY_BACK, 1);
  run_for(100);
  expect(ui_game_board_showing() && !sprite_board.paused, "snake sprites: Back resumes play");
  check_snake_board_lives();
  snake_board_stage()->lives = 1;
  fence_every_side(snake_board_stage());
  for (int spent = 0; spent < SPRITE_OVER_LIMIT_MS && !snake_board_game()->over;
    spent += SPRITE_REFRESH_MS) {
    play_snake_board_for(SPRITE_REFRESH_MS, 0);
  }
  expect(snake_board_game()->over && ui_game_board_showing(),
    "snake sprites: the last life ends the run with the burst on the board");
  press(UI_KEY_OK, 1);
  run_for(SKIP_AFTER_MS);
  press(UI_KEY_OK, 1);
  play_snake_board_for(200, 0);
  expect(!ui_game_board_showing() && ui_games_snake()->over,
    "snake sprites: OK skips the burst to the end card");
  run_for(1500);
  capture_sprite_board(display, directory, "snake-sprites-game-over");
  const int starts = sprite_board.starts;
  press(UI_KEY_OK, 1);
  run_for(300);
  expect(ui_game_board_showing() && sprite_board.starts == starts + 1 &&
    !snake_board_game()->over, "snake sprites: OK plays again in the same board");
  press(UI_KEY_EXIT, 1);
  run_for(300);
  expect(!ui_game_playing() && !sprite_board.running, "snake sprites: Exit ends the board");
  return failures ? 1 : 0;
}

static void play_bricks_board_for(int advance_ms) {
  int frame = 0;
  for (int spent = 0; spent < advance_ms; spent += SPRITE_REFRESH_MS) {
    const int direction = sprite_board.running && frame++ % BRICKS_STEER_EVERY == 0
      ? bricks_autopilot_direction(bricks_board_game()) : 0;
    if (direction && ui_game_board_showing()) press(direction < 0 ? UI_KEY_LEFT : UI_KEY_RIGHT, 1);
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
  }
}

#define RUNNER_SPRITES_GAME 3
#define THUMB_STILL_MS 100000
#define THUMB_LIMIT_MS 30000
#define THUMB_SETTLE_MS 600
#define THUMB_SNAKE_LEVEL 22
#define THUMB_SNAKE_STEP_MS 200
#define THUMB_TENNIS_RALLY 3
#define THUMB_BRICKS_PLAY_MS 20000
#define THUMB_BRICKS_BREAK_MS 40
#define THUMB_QUIET_MS 700
#define THUMB_RUNNER_PLAY_MS 6000
#define THUMB_RUNNER_APEX_HEIGHT 150.0f
#define THUMB_GOLF_HOLE 8
#define THUMB_GOLF_NEAR_SHARE 0.3f
#define THUMB_RACER_PLAY_MS 4000
#define THUMB_RACER_SETTLE_MS 200

static const struct snake_cell thumb_snake_body[] = {
  {15, 7}, {15, 6}, {15, 5}, {15, 4}, {14, 4}, {13, 4}, {12, 4}, {11, 4}, {10, 4}, {10, 5},
  {10, 6}, {10, 7}, {10, 8}, {10, 9}, {10, 10}, {9, 10}, {8, 10}, {7, 10}, {6, 10}, {5, 10},
};
static const struct snake_cell thumb_snake_rival[] = {{17, 9}, {18, 9}, {19, 9}, {20, 9}, {20, 8}};
static const struct snake_cell thumb_snake_gems[] = {{12, 7}, {19, 4}, {4, 5}, {14, 11}};

static void freeze_snake(struct snake_game *game) {
  game->wait_ms = THUMB_STILL_MS;
  game->pending_ms = 0;
  game->rival_pending_ms = 0;
}

static void eat_to_thumb_level(void) {
  struct snake_game *game = snake_board_stage();
  stage_fence_snake(8, THUMB_SNAKE_LEVEL - 1, (struct snake_cell){9, FENCE_ROW});
  game->step_ms = THUMB_SNAKE_STEP_MS;
  for (int spent = 0; spent < THUMB_LIMIT_MS && snake_level(game) < THUMB_SNAKE_LEVEL;
    spent += SPRITE_REFRESH_MS) {
    play_snake_board_for(SPRITE_REFRESH_MS, 0);
  }
}

static void lay_thumb_snake(struct snake_game *game) {
  const int length = (int)(sizeof thumb_snake_body / sizeof thumb_snake_body[0]);
  for (int i = 0; i < length; i++) game->body[i] = thumb_snake_body[i];
  game->length = length;
  game->growth = 0;
  game->heading = SNAKE_DOWN;
  game->turn_count = 0;
  game->food = (struct snake_cell){15, 10};
  game->bonus_count = 0;
  for (size_t i = 0; i < sizeof thumb_snake_gems / sizeof thumb_snake_gems[0]; i++) {
    game->bonus[game->bonus_count++] = thumb_snake_gems[i];
  }
}

static void lay_thumb_rival(struct snake_game *game) {
  struct snake_rival *rival = &game->rivals[0];
  const int length = (int)(sizeof thumb_snake_rival / sizeof thumb_snake_rival[0]);
  for (int i = 0; i < length; i++) rival->body[i] = thumb_snake_rival[i];
  rival->length = length;
  rival->growth = 0;
  rival->heading = SNAKE_LEFT;
  rival->state = SNAKE_RIVAL_ACTIVE;
  rival->wait_ms = 0;
  game->rivals[1].state = SNAKE_RIVAL_ABSENT;
}

static void light_thumb_fence(struct snake_game *game) {
  const struct snake_fence_run run = snake_fence_run(THUMB_SNAKE_LEVEL);
  game->fence = (struct snake_fence){.sides = run.sides, .gems = run.gems,
    .gems_left = run.gems - 1, .fence_gems = run.fence_gems, .clean = 1,
    .finished = SNAKE_FENCE_FIRE};
}

static void stage_snake_thumb(void) {
  eat_to_thumb_level();
  struct snake_game *game = snake_board_stage();
  lay_thumb_snake(game);
  lay_thumb_rival(game);
  light_thumb_fence(game);
  game->bump_ms = 0;
  game->bumper_steps = 0;
  freeze_snake(game);
  snake_board_wait_for_art();
  play_snake_board_for(THUMB_SETTLE_MS, 0);
  game_art_apply();
  expect(snake_level(ui_games_snake()) == THUMB_SNAKE_LEVEL,
    "tip thumbs: the Snake header shows the staged level");
  expect(snake_fence_solid(game) == SNAKE_SIDES_ALL, "tip thumbs: the Snake fence is live");
  printf("thumb state snake: level %d length %d gems %d fence %u\n", snake_level(game),
    game->length, game->bonus_count, game->fence.sides);
}

static int tennis_mid_rally(const struct tennis_game *game) {
  const struct tennis_ball *ball = &game->balls[0];
  return ball->rally >= THUMB_TENNIS_RALLY && ball->speed_x > 0 &&
    ball->x > TENNIS_WIDTH * 0.38f && ball->x < TENNIS_WIDTH * 0.48f &&
    ball->y > TENNIS_HEIGHT * 0.3f && ball->y < TENNIS_HEIGHT * 0.6f;
}

static void stage_tennis_thumb(void) {
  for (int spent = 0; spent < THUMB_LIMIT_MS && !tennis_mid_rally(tennis_board_stage());
    spent += SPRITE_REFRESH_MS) {
    run_tennis_board_for(SPRITE_REFRESH_MS, 1);
  }
  const struct tennis_ball *ball = &tennis_board_stage()->balls[0];
  expect(tennis_mid_rally(tennis_board_stage()), "tip thumbs: the Tennis ball is mid-rally");
  printf("thumb state tennis: rally %d ball %.0f,%.0f\n", ball->rally, ball->x, ball->y);
}

static int bricks_ball_off_wall(const struct bricks_game *game) {
  const struct bricks_ball *ball = &game->balls[0];
  return ball->live && ball->speed_y > 0 && ball->y < BRICKS_HEIGHT * 0.45f &&
    ball->x > BRICKS_WIDTH * 0.3f && ball->x < BRICKS_WIDTH * 0.7f;
}

static int brick_nearest_ball(const struct bricks_game *game) {
  const struct bricks_ball *ball = &game->balls[0];
  int nearest = -1;
  float best = 0;
  for (int index = 0; index < BRICKS_COUNT; index++) {
    if (game->kinds[index] != BRICKS_BLUE) continue;
    const float x = bricks_brick_x(index % BRICKS_COLUMNS) + bricks_brick_width() / 2;
    const float y = bricks_brick_y(index / BRICKS_COLUMNS) + BRICKS_BRICK_HEIGHT / 2;
    const float distance = hypotf(x - ball->x, y - ball->y);
    if (nearest >= 0 && distance >= best) continue;
    nearest = index;
    best = distance;
  }
  return nearest;
}

static void stage_bricks_thumb(void) {
  play_bricks_board_for(THUMB_BRICKS_PLAY_MS);
  struct bricks_game *game = bricks_board_stage();
  int left = bricks_left(game);
  int quiet_ms = 0;
  for (int spent = 0; spent < THUMB_LIMIT_MS &&
    !(quiet_ms >= THUMB_QUIET_MS && bricks_ball_off_wall(game)); spent += SPRITE_REFRESH_MS) {
    play_bricks_board_for(SPRITE_REFRESH_MS);
    quiet_ms = bricks_left(game) == left ? quiet_ms + SPRITE_REFRESH_MS : 0;
    left = bricks_left(game);
  }
  const int broken = brick_nearest_ball(game);
  expect(broken >= 0, "tip thumbs: a brick sits near the ball");
  if (broken >= 0) game->kinds[broken] = BRICKS_EMPTY;
  if (broken >= 0) game->hits_left[broken] = 0;
  run_sprite_board_for(THUMB_BRICKS_BREAK_MS, 0);
  game_art_apply();
  printf("thumb state bricks: left %d score %d ball %.0f,%.0f\n", bricks_left(game), game->score,
    game->balls[0].x, game->balls[0].y);
}

static int runner_clear_apex(const struct runner_game *game, float rise_before, int quiet_ms) {
  return !game->grounded && rise_before > 0 && game->rise <= 0 &&
    game->height > THUMB_RUNNER_APEX_HEIGHT && quiet_ms >= THUMB_QUIET_MS;
}

static void stage_runner_thumb(void) {
  run_sprite_board_for(THUMB_RUNNER_PLAY_MS, 1);
  const struct runner_game *game = runner_board_game();
  float rise = game->rise;
  int chips = game->chips;
  int quiet_ms = 0;
  for (int spent = 0; spent < THUMB_LIMIT_MS && !runner_clear_apex(game, rise, quiet_ms);
    spent += SPRITE_REFRESH_MS) {
    rise = game->rise;
    run_sprite_board_for(SPRITE_REFRESH_MS, 1);
    quiet_ms = game->chips == chips ? quiet_ms + SPRITE_REFRESH_MS : 0;
    chips = game->chips;
  }
  game_art_apply();
  expect(runner_clear_apex(game, rise, quiet_ms), "tip thumbs: the runner is at the top of a jump");
  printf("thumb state runner: score %d height %.0f\n", game->score, game->height);
}

static float golf_cup_distance(const struct golf_game *game) {
  return hypotf(game->course->cup.x - game->ball_x, game->course->cup.y - game->ball_y);
}

static void stage_golf_thumb(void) {
  golf_board_start_hole(THUMB_GOLF_HOLE);
  step_golf_board_for(300);
  const struct golf_shot planned = golf_course_shots[THUMB_GOLF_HOLE][0];
  golf_board_stage()->aim_degrees = planned.aim;
  const struct golf_game *game = golf_board_game();
  for (int i = 0; i < GOLF_CLIP_STEP_LIMIT && golf_power_notch(game) != planned.notch; i++) {
    step_golf_board_for(SPRITE_REFRESH_MS);
  }
  const float start = golf_cup_distance(game);
  press(UI_KEY_OK, 1);
  step_golf_board_for(SPRITE_REFRESH_MS);
  for (int i = 0; i < GOLF_CLIP_STEP_LIMIT && game->phase == GOLF_ROLLING &&
    golf_cup_distance(game) > start * THUMB_GOLF_NEAR_SHARE; i++) {
    step_golf_board_for(SPRITE_REFRESH_MS);
  }
  game_art_apply();
  expect(game->phase == GOLF_ROLLING, "tip thumbs: the golf ball is rolling");
  printf("thumb state golf: hole %d ball %.0f,%.0f\n", game->hole + 1, game->ball_x, game->ball_y);
}

static void place_thumb_car(struct racer_game *game, int slot, int kind, int lane, float ahead) {
  struct racer_item *item = &game->items[slot];
  *item = (struct racer_item){0};
  item->kind = (uint8_t)kind;
  item->lane = (uint8_t)lane;
  item->to_lane = (uint8_t)lane;
  item->x = racer_lane_x(lane);
  item->ahead = ahead;
  item->count = 1;
}

static void stage_racer_thumb(void) {
  steer_racer_board_for(THUMB_RACER_PLAY_MS);
  struct racer_game *game = racer_board_stage();
  memset(game->items, 0, sizeof game->items);
  memset(game->hazards, 0, sizeof game->hazards);
  memset(game->jumps, 0, sizeof game->jumps);
  game->traffic_due = game->chip_due = game->hazard_due = game->next_jump_at = 1e6f;
  game->x = game->target = racer_lane_x(1);
  place_thumb_car(game, 0, RACER_BLUE_CAR, 0, 14);
  place_thumb_car(game, 1, RACER_ORANGE_CAR, 2, 24);
  place_thumb_car(game, 2, RACER_BLUE_CAR, 1, 48);
  run_sprite_board_for(THUMB_RACER_SETTLE_MS, 0);
  game_art_apply();
  printf("thumb state racer: travelled %.0f gear %d\n", game->travelled, game->gear);
}

static void stage_thumb(int game) {
  if (game == SNAKE_SPRITES_GAME) stage_snake_thumb();
  if (game == TENNIS_SPRITES_GAME) stage_tennis_thumb();
  if (game == BRICKS_SPRITES_GAME) stage_bricks_thumb();
  if (game == RUNNER_SPRITES_GAME) stage_runner_thumb();
  if (game == GOLF_SPRITES_GAME) stage_golf_thumb();
  if (game == RACER_SPRITES_GAME) stage_racer_thumb();
}

static int capture_mode_thumbs(lv_display_t *display, const char *directory) {
  char name[64];
  use_sprite_board_with_art();
  for (int game = 0; game < GAME_ART_GAMES; game++) {
    ui_games_play_built_in(game);
    wait_for_cover();
    pass_game_intro();
    wait_for_art();
    stage_thumb(game);
    expect(ui_game_board_showing(), "tip thumbs: the game plays in the sprite board");
    snprintf(name, sizeof name, "thumb-%s", art_game_names[game]);
    capture_sprite_board(display, directory, name);
    press(UI_KEY_EXIT, 1);
  }
  return failures ? 1 : 0;
}

static void check_bricks_board_hold(void) {
  struct bricks_game *game = bricks_board_stage();
  game->paddle_target = 0;
  const float start = game->paddle_target;
  hold_racer_key(UI_KEY_RIGHT);
  for (int spent = 0; spent < 600; spent += SPRITE_REFRESH_MS) {
    step_sprite_board();
    run_for(SPRITE_REFRESH_MS);
  }
  const float held = bricks_board_game()->paddle_target;
  expect(held > start + bricks_travel(game) / BRICKS_STEPS,
    "bricks sprites: holding Right runs the paddle in the child");
  release_racer_key(UI_KEY_RIGHT);
  step_sprite_board();
  const float released = bricks_board_game()->paddle_target;
  for (int spent = 0; spent < 200; spent += SPRITE_REFRESH_MS) step_sprite_board();
  expect(bricks_board_game()->paddle_target == released,
    "bricks sprites: letting go of Right stops the paddle");
}

static void clear_bricks_board_wall(void) {
  struct bricks_game *game = bricks_board_stage();
  memset(game->kinds, BRICKS_EMPTY, sizeof game->kinds);
  memset(game->hits_left, 0, sizeof game->hits_left);
  game->kinds[0] = BRICKS_BLUE;
  game->hits_left[0] = 1;
  game->level = BRICKS_LEVELS - 1;
  struct bricks_ball *ball = &game->balls[0];
  ball->x = bricks_brick_x(0) + 10;
  ball->y = bricks_brick_y(0) + BRICKS_BRICK_HEIGHT + 4;
  ball->speed_x = 0;
  ball->speed_y = -400;
  ball->live = 1;
  ball->launch_wait_ms = 0;
}

static void drop_bricks_board_ball(void) {
  struct bricks_game *game = bricks_board_stage();
  game->lives = 1;
  game->paddle_target = game->paddle_x = 0;
  for (int i = 0; i < game->ball_count; i++) {
    struct bricks_ball *ball = &game->balls[i];
    ball->x = BRICKS_WIDTH - 40;
    ball->y = BRICKS_PADDLE_Y - 30;
    ball->speed_x = 0;
    ball->speed_y = 500;
    ball->live = 1;
    ball->launch_wait_ms = 0;
  }
}

static void capture_bricks_bezel(lv_display_t *display, const char *directory);

static int capture_bricks_sprites(lv_display_t *display, const char *directory) {
  use_sprite_boards();
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_play_built_in(BRICKS_SPRITES_GAME);
  run_for(200);
  expect(ui_game_board_showing(), "bricks sprites: Bricks plays in the sprite board");
  expect(ui_game_scene() && !strcmp(ui_game_scene(), "game:bricks-sprites"),
    "bricks sprites: the frame log names the sprite Bricks");
  play_bricks_board_for(SPRITE_PLAY_MS);
  expect(ui_games_bricks()->score == bricks_board_game()->score &&
    bricks_board_game()->score > 0, "bricks sprites: the header follows the board score");
  capture_sprite_board(display, directory, "bricks-sprites-play");
  check_bricks_board_hold();
  press(UI_KEY_BACK, 1);
  run_for(300);
  expect(!ui_game_board_showing() && sprite_board.paused, "bricks sprites: Back pauses the board");
  press(UI_KEY_BACK, 1);
  run_for(100);
  clear_bricks_board_wall();
  expect(run_until_board_finished() && ui_games_bricks()->won,
    "bricks sprites: clearing the last wall wins the round");
  run_for(1500);
  capture_sprite_board(display, directory, "bricks-sprites-round-card");
  press(UI_KEY_OK, 1);
  run_for(100);
  step_sprite_board();
  expect(ui_game_board_showing() && bricks_board_game()->round == 2 &&
    !bricks_board_game()->over && ui_games_bricks()->round == 2,
    "bricks sprites: OK on the card starts the next round in the child");
  play_bricks_board_for(1000);
  capture_sprite_board(display, directory, "bricks-sprites-next-round");
  drop_bricks_board_ball();
  expect(run_until_board_finished() && ui_games_bricks()->over && !ui_games_bricks()->won,
    "bricks sprites: losing the last ball ends the run");
  run_for(1500);
  capture_sprite_board(display, directory, "bricks-sprites-game-over");
  press(UI_KEY_EXIT, 1);
  run_for(300);
  expect(!ui_game_playing() && !sprite_board.running, "bricks sprites: Exit ends the board");
  capture_bricks_bezel(display, directory);
  return failures ? 1 : 0;
}

static void capture_bricks_bezel(lv_display_t *display, const char *directory) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause,
    game_art_load, game_art_drop, NULL, NULL, NULL};
  ui_set_games_handlers(&handlers);
  art_work_directory = directory;
  game_art_start(&host_art_source);
  ui_games_play_built_in(BRICKS_SPRITES_GAME);
  wait_for_art();
  run_for(COVER_OK_GUARD_MS);
  press(UI_KEY_OK, 1);
  wait_for_art();
  play_bricks_board_for(1000);
  expect(ui_game_board_showing() && lv_obj_get_style_bg_image_src(ui_games_stage(), 0),
    "bricks sprites: the painted look frames the board with the bezel");
  capture_sprite_board(display, directory, "bricks-sprites-bezel");
  press(UI_KEY_EXIT, 1);
  run_for(300);
}

static int capture_board_lvgl_clip(lv_display_t *display, const char *directory, int game) {
  const struct ui_games_handlers handlers = {ignore_game_file, ignore_game_pause,
    ignore_game_action, ignore_game_action, ignore_game_key, ignore_game_best, ignore_game_sound,
    note_deleted_game, note_cleared_game, ignore_game_sound, ignore_game_pause, NULL, NULL, NULL,
    NULL, NULL};
  ui_set_games_handlers(&handlers);
  ui_set_games_menu(1);
  go_to_rail(RAIL_LIVE);
  ui_games_set_snake_seed(BOARD_CLIP_SEED);
  ui_games_play_built_in(game);
  expect(ui_game_playing() && !ui_game_board_showing(), "board clip: the game plays on LVGL");
  const char *stem = game == SNAKE_SPRITES_GAME ? "snake" : "bricks";
  char name[64];
  for (int i = 0; i < BOARD_CLIP_FRAMES; i++) {
    if (game == SNAKE_SPRITES_GAME) {
      const int turn = snake_autopilot_turn(ui_games_snake());
      if (i < BOARD_CLIP_STEER_FRAMES && turn != AUTOPILOT_NO_TURN) press(snake_turn_key(turn), 1);
    } else if (i % BRICKS_STEER_EVERY == 0) {
      const int direction = bricks_autopilot_direction(ui_games_bricks());
      if (direction) press(direction < 0 ? UI_KEY_LEFT : UI_KEY_RIGHT, 1);
    }
    snprintf(name, sizeof name, "%s-lvgl-clip-%04d", stem, i);
    capture_after(display, directory, name, SPRITE_REFRESH_MS);
  }
  return failures ? 1 : 0;
}

static int up_next_index(const char *title, const char *subtitle) {
  for (int i = 0; i < sample_recording_count; i++) {
    const struct ui_recording *recording = &sample_recordings[i];
    if (!strcmp(recording->title, title) && !strcmp(recording->subtitle, subtitle)) return i;
  }
  return -1;
}

static int label_contains(lv_obj_t *object, const char *needle) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return 0;
  if (lv_obj_check_type(object, &lv_label_class) && strstr(lv_label_get_text(object), needle)) {
    return 1;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    if (label_contains(lv_obj_get_child(object, i), needle)) return 1;
  }
  return 0;
}

static void up_next_reach_end(int index) {
  const int length = sample_recordings[index].duration_seconds;
  ui_player_update(UI_PLAYER_PLAYING, "");
  ui_player_set_progress(length / 2, length);
  ui_player_set_progress(length - 1, length);
  pass_key_guard();
}

static void up_next_watch(int index) {
  if (ui_watching()) press(UI_KEY_STOP, 1);
  ui_watch_recording(index, UI_RECORDING_PLAY);
  run_for(3000);
  started_recording = -1;
  up_next_reach_end(index);
}

static void up_next_frame(lv_display_t *display, const char *directory, const char *name) {
  capture_after(display, directory, name, 0);
}

static void check_up_next_countdown(lv_display_t *display, const char *directory,
  const char *first, const char *second) {
  const int ep6 = up_next_index("Gogglebox Australia", "Episode 6 of Season 23");
  const int ep7 = up_next_index("Gogglebox Australia", "Episode 7 of Season 23");
  up_next_watch(ep6);
  expect(ui_up_next_counting(), "up next: a finished episode offers the next with a countdown");
  expect(screen_text_shown("Episode 7 of Season 23"),
    "up next: the next unwatched episode by number is offered");
  expect(screen_text_shown("Playing in 10 seconds"), "up next: the countdown starts at 10");
  up_next_frame(display, directory, first);
  run_for(7000);
  expect(screen_text_shown("Playing in 3 seconds"), "up next: the countdown reaches 3");
  up_next_frame(display, directory, second);
  run_for(3000);
  expect(started_recording == ep7 && started_action == UI_RECORDING_CONTINUE,
    "up next: the countdown plays the next episode from its resume point");
  expect(ui_watching() && !ui_up_next_showing(), "up next: the card closes as the episode plays");
}

static void check_up_next_keys(void) {
  const int ep6 = up_next_index("Gogglebox Australia", "Episode 6 of Season 23");
  const int ep7 = up_next_index("Gogglebox Australia", "Episode 7 of Season 23");
  const int ep8 = up_next_index("Gogglebox Australia", "Episode 8 of Season 23");
  up_next_watch(ep6);
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_INFO, 1);
  expect(ui_up_next_counting(), "up next keys: Left and Info leave the countdown running");
  press(UI_KEY_BACK, 1);
  expect(!ui_up_next_showing() && ui_watching() && started_recording == -1,
    "up next keys: Back closes the card and stays on the finished episode");
  run_for(12000);
  expect(started_recording == -1, "up next keys: nothing plays after Back");
  ui_player_set_progress(sample_recordings[ep6].duration_seconds,
    sample_recordings[ep6].duration_seconds);
  expect(!ui_up_next_showing(), "up next keys: the card stays closed at the same end");
  ui_player_set_progress(1000, sample_recordings[ep6].duration_seconds);
  up_next_reach_end(ep6);
  expect(ui_up_next_showing(), "up next keys: rewinding and reaching the end offers it again");
  press(UI_KEY_OK, 1);
  expect(started_recording == ep7 && !ui_up_next_showing(), "up next keys: OK plays at once");
  started_recording = -1;
  up_next_reach_end(ep7);
  press(UI_KEY_PLAY_PAUSE, 1);
  expect(started_recording == ep8 && started_action == UI_RECORDING_PLAY,
    "up next keys: Play plays an unstarted episode from the beginning");
  up_next_watch(ep6);
  press(UI_KEY_STOP, 1);
  expect(!ui_up_next_showing() && !ui_watching(), "up next keys: Stop leaves the recording");
  up_next_watch(ep6);
  press(UI_KEY_MENU, 1);
  expect(!ui_up_next_showing() && !ui_watching(), "up next keys: Menu opens the menu");
  run_for(12000);
  expect(started_recording == -1, "up next keys: nothing plays once the menu is open");
}

static void check_up_next_choices(void) {
  const int ep3 = up_next_index("Gogglebox Australia", "Episode 3 of Season 23");
  const int ep8 = up_next_index("Gogglebox Australia", "Episode 8 of Season 23");
  const int quiz = up_next_index("Hard Quiz", "Episode 10");
  const int muriel = up_next_index("Muriel's Wedding", "");
  const int traitors3 = up_next_index("The Traitors", "Episode 3 of Season 3");
  const int traitors4 = up_next_index("The Traitors", "Episode 4 of Season 3");
  up_next_watch(ep8);
  expect(!ui_up_next_showing(), "up next: the last episode offers nothing");
  up_next_watch(ep3);
  expect(screen_text_shown("Episode 7 of Season 23"),
    "up next: watched episodes 4 to 6 are skipped for unwatched 7");
  up_next_watch(quiz);
  expect(screen_text_shown("Big Brains special"),
    "up next: episodes with no season follow air date, past a watched one");
  up_next_watch(muriel);
  expect(!ui_up_next_showing(), "up next: a one-off recording offers nothing");
  up_next_watch(0);
  expect(!ui_up_next_showing(), "up next: a recording still in progress offers nothing");
  sample_recordings[traitors4].recording_now = 1;
  ui_set_recordings(sample_recordings, sample_recording_count);
  up_next_watch(traitors3);
  expect(!ui_up_next_showing(), "up next: a next episode still recording is not offered");
  sample_recordings[traitors4].recording_now = 0;
  sample_recordings[traitors4].size_bytes = 0;
  ui_set_recordings(sample_recordings, sample_recording_count);
  up_next_watch(traitors3);
  expect(!ui_up_next_showing(), "up next: an empty recording is not offered");
  sample_recordings[traitors4].size_bytes = 4200LL * 650000;
  ui_set_recordings(sample_recordings, sample_recording_count);
  press(UI_KEY_STOP, 1);
}

static void check_up_next_covered(void) {
  const int ep6 = up_next_index("Gogglebox Australia", "Episode 6 of Season 23");
  const int ep7 = up_next_index("Gogglebox Australia", "Episode 7 of Season 23");
  up_next_watch(ep6);
  press(UI_KEY_BLUE, 1);
  run_for(12000);
  expect(started_recording == -1, "up next: the countdown holds while help is open");
  press(UI_KEY_BACK, 1);
  expect(ui_up_next_counting(), "up next: closing help leaves the card counting");
  run_for(10000);
  expect(started_recording == ep7, "up next: the countdown finishes after help closes");
  if (ui_watching()) press(UI_KEY_STOP, 1);
  ui_watch_recording(ep6, UI_RECORDING_PLAY);
  run_for(3000);
  const struct ui_audio_choices tracks = {2, 0, 1, {"English", "Audio description"}, 1};
  ui_player_set_audio_choices(&tracks);
  press(UI_KEY_YELLOW, 1);
  expect(ui_subtitles_sheet_open(), "up next: the subtitles sheet opens before the end");
  started_recording = -1;
  up_next_reach_end(ep6);
  expect(!ui_subtitles_sheet_open() && ui_up_next_counting(),
    "up next: an open subtitles sheet closes for the card and the countdown runs");
  const struct ui_audio_choices one_track = {1, 0, 0, {"English"}, 1};
  ui_player_set_audio_choices(&one_track);
  press(UI_KEY_STOP, 1);
  up_next_watch(ep6);
  struct ui_notice notice = {.kind = UI_NOTICE_SLEEP};
  snprintf(notice.title, sizeof notice.title, "Going to standby in 60 seconds");
  snprintf(notice.detail, sizeof notice.detail, "Press any button to stay on.");
  ui_show_notice(&notice);
  pass_key_guard();
  run_for(12000);
  expect(started_recording == -1, "up next: the standby notice holds the countdown");
  ui_hide_notice(UI_NOTICE_SLEEP);
  run_for(10000);
  expect(started_recording == ep7, "up next: the countdown resumes after the notice");
  up_next_watch(ep6);
  ui_show_home();
  ui_handle_key(UI_KEY_STOP);
  expect(!ui_up_next_showing() && !ui_watching(), "up next: standby closes the card");
  run_for(12000);
  expect(started_recording == -1, "up next: nothing plays in standby");
}

static void check_up_next_locked(lv_display_t *display, const char *directory) {
  const int ep6 = up_next_index("Gogglebox Australia", "Episode 6 of Season 23");
  const int ep7 = up_next_index("Gogglebox Australia", "Episode 7 of Season 23");
  const struct ui_settings_lock_handlers handlers = {
    host_lock_check, host_lock_wait, host_lock_set, host_lock_clear,
  };
  ui_set_settings_lock_handlers(&handlers);
  host_lock_set("1234");
  ui_set_settings_lock(1);
  host_parental = (struct ui_parental){.pin_set = 1, .limit = UI_LIMIT_PG};
  ui_set_parental(&host_parental);
  sample_recordings[ep7].rating = UI_RATING_MA15;
  ui_set_recordings(sample_recordings, sample_recording_count);
  up_next_watch(ep6);
  expect(ui_up_next_showing() && !ui_up_next_counting(),
    "up next: a locked next episode shows with no countdown");
  expect(screen_text_shown("Needs the PIN to watch"), "up next: the card says a PIN is needed");
  up_next_frame(display, directory, "un-05-locked");
  run_for(12000);
  expect(started_recording == -1, "up next: a locked episode never plays on its own");
  press(UI_KEY_OK, 1);
  expect(started_recording == -1 && ui_lock_screen_showing(),
    "up next: OK on a locked episode opens the lock screen, not the picture");
  press(UI_KEY_STOP, 1);
  ui_parental_relock();
  host_parental = (struct ui_parental){0};
  ui_set_parental(&host_parental);
  ui_set_settings_lock(0);
  host_lock_clear();
  sample_recordings[ep7].rating = 0;
  ui_set_recordings(sample_recordings, sample_recording_count);
}

static void check_up_next_failure(void) {
  const int ep6 = up_next_index("Gogglebox Australia", "Episode 6 of Season 23");
  const int ep7 = up_next_index("Gogglebox Australia", "Episode 7 of Season 23");
  up_next_watch(ep6);
  press(UI_KEY_OK, 1);
  expect(started_recording == ep7, "up next failure: OK starts the next file");
  started_recording = -1;
  ui_player_update(UI_PLAYER_FAILED, "This recording can’t be played");
  expect(!ui_watching() && !ui_up_next_showing(), "up next failure: a missing file stops playback");
  run_for(12000);
  expect(started_recording == -1, "up next failure: nothing plays after a missing file");
}

static void check_up_next_run_limit(lv_display_t *display, const char *directory) {
  const char *const episodes[] = {"Episode 4 of Season 23", "Episode 5 of Season 23",
    "Episode 6 of Season 23"};
  for (int i = 0; i < 3; i++) {
    sample_recordings[up_next_index("Gogglebox Australia", episodes[i])].watched = 0;
  }
  ui_set_recordings(sample_recordings, sample_recording_count);
  press(UI_KEY_STOP, 1);
  up_next_watch(up_next_index("Gogglebox Australia", "Episode 3 of Season 23"));
  for (int played = 0; played < UP_NEXT_CHAIN_LIMIT; played++) {
    run_for(10000);
    const int now_playing = started_recording;
    expect(now_playing >= 0, "up next run: each countdown plays the next episode");
    if (now_playing < 0) break;
    started_recording = -1;
    up_next_reach_end(now_playing);
  }
  expect(ui_up_next_showing() && !ui_up_next_counting(),
    "up next run: after three in a row with no button, the card waits for OK");
  up_next_frame(display, directory, "un-06-after-three-in-a-row");
  press(UI_KEY_OK, 1);
  const int now_playing = started_recording;
  started_recording = -1;
  if (now_playing >= 0) up_next_reach_end(now_playing);
  expect(ui_up_next_counting(), "up next run: a button press starts the countdowns again");
  press(UI_KEY_STOP, 1);
  load_sample_recordings();
}

static void check_up_next_setting(lv_display_t *display, const char *directory) {
  const int ep6 = up_next_index("Gogglebox Australia", "Episode 6 of Season 23");
  ui_show_home();
  open_playback_page();
  focus_settings_row(ROW_PLAY_NEXT);
  expect(screen_text_shown("Play the next episode automatically"),
    "up next setting: the Playback page lists the row");
  capture(display, directory, "un-09-settings-playback-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Play the next episode automatically");
  capture(display, directory, "un-10-settings-page");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  up_next_watch(ep6);
  expect(ui_up_next_showing() && !ui_up_next_counting(),
    "up next setting: Off shows the card and waits for OK");
  up_next_frame(display, directory, "un-07-setting-off");
  run_for(12000);
  expect(started_recording == -1, "up next setting: Off never plays on its own");
  press(UI_KEY_STOP, 1);
  ui_show_home();
  open_playback_page();
  open_settings_row(ROW_PLAY_NEXT, "Play the next episode automatically");
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  up_next_watch(ep6);
  expect(ui_up_next_counting(), "up next setting: On counts down again");
  press(UI_KEY_STOP, 1);
  ui_show_home();
}

static void check_up_next_long_title(lv_display_t *display, const char *directory) {
  for (int i = 0; i < sample_recording_count; i++) {
    struct ui_recording *recording = &sample_recordings[i];
    if (strcmp(recording->title, "The Traitors")) continue;
    snprintf(recording->title, sizeof recording->title, "%s",
      "The Real Housewives of Sydney and Melbourne: The Reunion Special");
    if (recording->episode == 4) {
      snprintf(recording->subtitle, sizeof recording->subtitle, "%s",
        "Part Four of the Reunion, in Which Everybody Finally Says Exactly What They Think");
    }
  }
  ui_set_recordings(sample_recordings, sample_recording_count);
  up_next_watch(up_next_index("The Real Housewives of Sydney and Melbourne: The Reunion Special",
    "Episode 3 of Season 3"));
  expect(ui_up_next_showing(), "up next long: the long series still offers its next episode");
  expect(label_contains(lv_screen_active(), "\xe2\x80\xa6"), "up next long: long text is cut");
  expect(!label_contains(lv_screen_active(), " \xe2\x80\xa6"),
    "up next long: no space before the ellipsis");
  up_next_frame(display, directory, "un-08-long-title");
  press(UI_KEY_STOP, 1);
  load_sample_recordings();
}

static int check_up_next(lv_display_t *display, const char *directory) {
  const int before = failures;
  show_clock(SAMPLE_NOW, 0);
  ui_set_play_next_episode(1);
  ui_show_home();
  check_up_next_countdown(display, directory, "un-01-card-10s", "un-02-card-3s");
  press(UI_KEY_STOP, 1);
  check_up_next_keys();
  check_up_next_choices();
  check_up_next_covered();
  check_up_next_locked(display, directory);
  check_up_next_failure();
  check_up_next_run_limit(display, directory);
  check_up_next_long_title(display, directory);
  check_up_next_setting(display, directory);
  return failures > before;
}

#define HOLD_CHIPS_BOTTOM_Y 338
#define HOLD_LIFT_LIMIT 11
#define HOLD_FRAME_COUNT 4
#define HOLD_CYCLE_MS 1600
#define HOLD_STEP_MS 20

static void write_hold_flag(const char *path, const char *content) {
  FILE *file = fopen(path, "w");
  if (!file) return;
  fputs(content, file);
  fclose(file);
}

static void apply_host_install_hold(struct install_hold *hold, int64_t now_ms) {
  const enum install_hold_state state = install_hold_poll(hold, now_ms);
  if (state == INSTALL_HOLD_ON) ui_intro_skip();
  ui_set_install_hold(state == INSTALL_HOLD_ON ? UI_INSTALL_RUNNING
    : state == INSTALL_HOLD_STOPPED ? UI_INSTALL_STOPPED : UI_INSTALL_NONE);
}

static lv_obj_t *top_layer_child(void) {
  const uint32_t count = lv_obj_get_child_count(lv_layer_top());
  return count ? lv_obj_get_child(lv_layer_top(), (int32_t)count - 1) : NULL;
}

static int hold_covers_screen(void) {
  lv_obj_t *top = top_layer_child();
  if (top) lv_obj_update_layout(top);
  return top && text_shown(top, "Installing") && text_starts_shown(top, "This can take 15 minutes.") &&
    lv_obj_get_width(top) >= SCREEN_WIDTH &&
    lv_obj_get_height(top) >= SCREEN_HEIGHT && lv_obj_get_style_bg_opa(top, 0) == LV_OPA_COVER;
}

static int hold_chips_steady(void) {
  lv_obj_t *top = top_layer_child();
  if (!top) return 0;
  const int bottom_line = ui_px(HOLD_CHIPS_BOTTOM_Y);
  int painted = 0;
  for (uint32_t i = 0; i < lv_obj_get_child_count(top); i++) {
    lv_obj_t *chip = lv_obj_get_child(top, (int32_t)i);
    if (lv_obj_check_type(chip, &lv_label_class)) continue;
    const int shown = !lv_obj_has_flag(chip, LV_OBJ_FLAG_HIDDEN);
    if (!shown || lv_obj_get_style_bg_opa(chip, 0) != LV_OPA_COVER) return 0;
    lv_obj_update_layout(chip);
    const int bottom = lv_obj_get_y(chip) + lv_obj_get_height(chip);
    const int lifted = bottom_line - bottom;
    if (lv_obj_get_width(chip) <= 0 || lifted < 0 || lifted > ui_px(HOLD_LIFT_LIMIT)) return 0;
    painted++;
  }
  return painted == BRAND_CHIP_COUNT;
}

static int hold_chip_centres(int *centres) {
  lv_obj_t *top = top_layer_child();
  if (top) lv_obj_update_layout(top);
  int chip = 0;
  for (uint32_t i = 0; top && i < lv_obj_get_child_count(top) && chip < BRAND_CHIP_COUNT; i++) {
    lv_obj_t *object = lv_obj_get_child(top, (int32_t)i);
    if (lv_obj_check_type(object, &lv_label_class)) continue;
    centres[chip++] = 2 * lv_obj_get_x(object) + lv_obj_get_width(object);
  }
  return chip == BRAND_CHIP_COUNT;
}

static void check_install_hold_cycle(void) {
  int rest[BRAND_CHIP_COUNT];
  int now[BRAND_CHIP_COUNT];
  int steady = hold_chip_centres(rest);
  for (int elapsed = 0; elapsed < HOLD_CYCLE_MS && steady; elapsed += HOLD_STEP_MS) {
    run_for(HOLD_STEP_MS);
    steady = hold_chips_steady() && hold_chip_centres(now);
    for (int i = 0; i < BRAND_CHIP_COUNT && steady; i++) steady = abs(now[i] - rest[i]) <= 2;
  }
  expect(steady, "install hold: every chip stays painted, centred and on its base all cycle");
}

static void capture_install_hold_frames(lv_display_t *display, const char *directory) {
  const int frame_gaps_ms[HOLD_FRAME_COUNT] = {320, 160, 320, 192};
  for (int i = 0; i < HOLD_FRAME_COUNT; i++) {
    char name[64];
    snprintf(name, sizeof name, "01j-install-hold-%d", i + 1);
    capture_after(display, directory, name, frame_gaps_ms[i]);
    expect(hold_chips_steady(), "install hold: every chip is painted on its base line");
  }
}

static void check_install_hold_after_key(const char *path, int64_t start_ms) {
  write_hold_flag(path, "1\n");
  struct install_hold hold;
  install_hold_start(&hold, path);
  apply_host_install_hold(&hold, start_ms);
  apply_host_install_hold(&hold, start_ms + INSTALL_HOLD_STALE_MS);
  expect(install_hold_dismiss(&hold), "install hold: a key leaves the stopped page");
  install_hold_beat(path, start_ms);
  apply_host_install_hold(&hold, start_ms + INSTALL_HOLD_STALE_MS + INSTALL_HOLD_POLL_MS);
  expect(!ui_install_hold_showing() && text_shown(lv_screen_active(), "Set up your remote"),
    "install hold: after a key in the remote set-up, a late beat leaves the set-up on screen");
  install_hold_clear(path);
  apply_host_install_hold(&hold, start_ms + INSTALL_HOLD_STALE_MS + 2 * INSTALL_HOLD_POLL_MS);
}

static void check_install_hold(lv_display_t *display, const char *directory) {
  char path[512];
  snprintf(path, sizeof path, "%s/install-hold-flag", directory);
  write_hold_flag(path, "1\n");
  struct install_hold hold;
  install_hold_start(&hold, path);
  ui_show_home();
  ui_show_learning(UI_KEY_UP, 0, 10, 0);
  ui_start_intro(0);
  run_for(100);
  const int64_t start_ms = INSTALL_HOLD_STALE_MS;
  apply_host_install_hold(&hold, start_ms);
  expect(ui_install_hold_showing() && hold_covers_screen(),
    "install hold: a fresh flag shows Installing over the remote set-up");
  expect(!ui_intro_playing(), "install hold: the intro morph is skipped");
  expect(!ui_on_menu_screen() && !ui_notice_allowed(), "install hold: menus and notices wait");
  capture_install_hold_frames(display, directory);
  check_install_hold_cycle();
  apply_host_install_hold(&hold, start_ms + INSTALL_HOLD_STALE_MS - INSTALL_HOLD_POLL_MS);
  expect(ui_install_hold_showing(), "install hold: still held just under five minutes");
  apply_host_install_hold(&hold, start_ms + INSTALL_HOLD_STALE_MS);
  expect(ui_install_hold_showing() && text_shown(top_layer_child(), "The install stopped") &&
    !text_shown(top_layer_child(), "Installing"),
    "install hold: a flag without a beat for five minutes says that the install stopped");
  capture_after(display, directory, "01k-install-stopped", 100);
  install_hold_beat(path, start_ms);
  apply_host_install_hold(&hold, start_ms + INSTALL_HOLD_STALE_MS + INSTALL_HOLD_POLL_MS);
  expect(ui_install_hold_showing() && hold_covers_screen(), "install hold: a new beat holds again");
  install_hold_clear(path);
  apply_host_install_hold(&hold, start_ms + INSTALL_HOLD_STALE_MS + 2 * INSTALL_HOLD_POLL_MS);
  expect(!ui_install_hold_showing() && text_shown(lv_screen_active(), "Press Up"),
    "install hold: a cleared flag shows the remote set-up");
  const int64_t after_key_ms = start_ms + INSTALL_HOLD_STALE_MS + 3 * INSTALL_HOLD_POLL_MS;
  check_install_hold_after_key(path, after_key_ms);
  write_hold_flag(path, "1\n");
  struct install_hold restarted;
  install_hold_start(&restarted, path);
  apply_host_install_hold(&restarted, 10 * INSTALL_HOLD_STALE_MS);
  expect(ui_install_hold_showing(), "install hold: a new start gives an unchanged flag a grace");
  ui_show_home();
  ui_set_install_hold(1);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 2);
  press(UI_KEY_OK, 1);
  expect(!ui_watching() && hold_covers_screen(), "install hold: remote keys do nothing");
  ui_set_install_hold(0);
  install_hold_clear(path);
  expect(!ui_install_hold_showing(), "install hold: the cover goes");
}

static int reset_starts;
static enum ui_reset_answer reset_start_answer;
static enum ui_reset_answer reset_later_answer;

static enum ui_reset_answer host_reset_start(void) {
  reset_starts++;
  return reset_start_answer;
}

static enum ui_reset_answer host_reset_answer(void) {
  return reset_later_answer;
}

static int reset_asks_first(lv_obj_t *page) {
  return text_shown(page, "Reset settings?");
}

static void reset_to_second_question(void) {
  ui_reset_handle_key(UI_KEY_DOWN);
  ui_reset_handle_key(UI_KEY_OK);
  if (ui_pin_showing()) type_pin("1234");
}

static void check_reset_forgets(lv_obj_t *page) {
  reset_to_second_question();
  expect(text_shown(page, "Reset settings now?"), "reset: the PIN opens the second question");
  expect(!ui_reset_handle_key(UI_KEY_BACK) && reset_asks_first(page),
    "reset: Back forgets the PIN and the question");
  reset_to_second_question();
  expect(!ui_reset_handle_key(UI_KEY_LEFT) && reset_asks_first(page),
    "reset: Left forgets the PIN and the question");
  reset_to_second_question();
  expect(!ui_reset_handle_key(UI_KEY_OK) && reset_asks_first(page), "reset: so does Cancel");
  reset_to_second_question();
  ui_screensaver_start();
  ui_screensaver_stop();
  expect(reset_asks_first(page), "reset: so does the screensaver");
  reset_to_second_question();
  ui_settings_lock_again();
  expect(reset_asks_first(page), "reset: so does standby");
  reset_to_second_question();
  ui_reset_open();
  expect(reset_asks_first(page), "reset: so does a new visit");
  reset_to_second_question();
  ui_reset_refresh(0);
  expect(reset_asks_first(page), "reset: so does another page");
  ui_reset_handle_key(UI_KEY_DOWN);
  ui_reset_handle_key(UI_KEY_OK);
  ui_reset_forget();
  type_pin("1234");
  expect(reset_asks_first(page), "reset: a PIN after the page closed opens nothing");
}

static void check_reset_needs_pin(lv_obj_t *page) {
  ui_set_settings_lock(0);
  ui_reset_open();
  reset_to_second_question();
  expect(text_shown(page, "Reset settings now?"), "reset: no PIN goes to the second question");
  ui_set_settings_lock(1);
  ui_reset_handle_key(UI_KEY_DOWN);
  ui_reset_handle_key(UI_KEY_OK);
  expect(reset_starts == 0 && reset_asks_first(page),
    "reset: a PIN set meanwhile must be typed first");
  ui_pin_cancel();
  ui_reset_forget();
}

static int message_shown(lv_obj_t *object, const char *message) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return 0;
  if (lv_obj_check_type(object, &lv_label_class)) {
    const char *shown = lv_label_get_text(object);
    const char *wanted = message;
    while (*shown && *wanted) {
      const int hard = !strncmp(shown, "\xc2\xa0", 2);
      const int breaks = hard || *shown == '\n' || *shown == ' ';
      if (breaks ? *wanted != ' ' : *shown != *wanted) break;
      shown += hard ? 2 : 1;
      wanted++;
    }
    if (!*shown && !*wanted) return 1;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    if (message_shown(lv_obj_get_child(object, (int32_t)i), message)) return 1;
  }
  return 0;
}

static void check_reset_refusals(lv_display_t *display) {
  static const struct {
    enum ui_reset_answer answer;
    const char *message;
  } refusals[] = {
    {UI_RESET_RECORDING, "Settings can't be reset during a recording"},
    {UI_RESET_SCANNING, "Settings can't be reset during a channel scan"},
    {UI_RESET_UPDATING, "Settings can't be reset until the update finishes"},
    {UI_RESET_FAILED, "Settings not reset. Check the recordings disk"},
  };
  for (size_t i = 0; i < sizeof refusals / sizeof refusals[0]; i++) {
    reset_start_answer = refusals[i].answer;
    reset_to_second_question();
    ui_reset_handle_key(UI_KEY_DOWN);
    ui_reset_handle_key(UI_KEY_OK);
    lv_refr_now(display);
    expect(message_shown(lv_screen_active(), refusals[i].message), refusals[i].message);
    expect(!ui_reset_running(), "reset: a refusal shows no reset screen");
  }
}

static void check_reset_late_failure(lv_display_t *display) {
  reset_start_answer = UI_RESET_STARTED;
  reset_later_answer = UI_RESET_STARTED;
  reset_to_second_question();
  ui_reset_handle_key(UI_KEY_DOWN);
  ui_reset_handle_key(UI_KEY_OK);
  settle(display);
  expect(ui_reset_running() && text_shown(lv_layer_top(), "Resetting settings"),
    "reset: the reset screen shows");
  reset_later_answer = UI_RESET_FAILED;
  run_for(300);
  expect(!ui_reset_running() && !text_shown(lv_layer_top(), "Resetting settings"),
    "reset: a failed save closes the reset screen");
  expect(message_shown(lv_screen_active(), "Settings not reset. Check the recordings disk"),
    "reset: a failed save is reported");
}

static void check_reset_page(lv_display_t *display) {
  const struct ui_settings_lock_handlers lock = {
    host_lock_check, host_lock_wait, host_lock_set, host_lock_clear,
  };
  ui_set_settings_lock_handlers(&lock);
  host_lock_set("1234");
  ui_set_settings_lock(1);
  ui_set_reset_handlers(&(struct ui_reset_handlers){host_reset_start, host_reset_answer});
  struct ui_status idle = sample_status();
  idle.recordings_in_progress = 0;
  ui_update(&idle);
  lv_obj_t *page = lv_obj_create(lv_screen_active());
  ui_reset_create(page);
  check_reset_forgets(page);
  check_reset_needs_pin(page);
  check_reset_refusals(display);
  check_reset_late_failure(display);
}

#include "settings-checks.h"
#include "media-checks.h"
static void check_welcome_page(lv_display_t *display, const char *directory);
static void check_remote_setup(lv_display_t *display, const char *directory);
static void check_recording_marks(lv_display_t *display, const char *directory);
#include "panel-open-checks.h"
#include "panel-motion-checks.h"
#include "design-checks.h"

int main(int argc, char **argv) {
  const char *directory = argc > 1 ? argv[1] : ".";
  setenv("TZ", "Australia/Sydney", 1);
  tzset();
  ui_set_sharp(host_sharp());
  fake_ms = tick_start();
  lv_init();
  lv_tick_set_cb(tick);
  lv_display_t *display = lv_display_create(WIDTH, HEIGHT);
  lv_display_set_color_format(display, LV_COLOR_FORMAT_ARGB8888);
  use_display_buffers(display);
  load_preview_frame();
  ui_set_kids_available(ui_kids_ready() || getenv("FREETVBOX_KIDS"));
  ui_create();
  ui_set_game_tips_seen(ALL_GAME_TIPS_SEEN);
  ui_set_game_thumbs_loader(game_art_thumbs);
  ui_set_screensaver_held(1);
  ui_set_player_handlers(ignore_play, ignore_stop, ignore_pause);
  ui_set_speed_handler(ignore_speed);
  ui_set_skip_handler(note_skip);
  ui_set_recording_handler(apply_recording_action);
  ui_set_deleted_handler(apply_deleted_action);
  ui_set_guide_handler(print_guide_action);
  ui_set_schedule_handler(apply_schedule_action);
  set_subtitle_handlers();
  const char *imagery_samples = getenv("FREETVBOX_IMAGERY_SAMPLES");
  if (imagery_samples && getenv("FREETVBOX_SHEET_OVER_LIVE")) {
    return capture_sheet_over_live(display, directory, imagery_samples);
  }
  if (imagery_samples) return capture_imagery(display, directory, imagery_samples);
  load_samples();
  ui_recordings_set_disk(907);
  if (getenv("FREETVBOX_DAMAGED")) {
    capture_damaged(display, directory);
    return failures != 0;
  }
  if (getenv("FREETVBOX_DESIGN_SCREENS")) return capture_design_screens(display, directory);
  if (getenv("FREETVBOX_DISK_SCREEN")) return capture_disk_screen(display, directory);
  if (getenv("FREETVBOX_LIVE_MENU_VARIANTS")) return capture_live_menu_variants(display, directory);
  if (getenv("FREETVBOX_RECORD_CHECK")) {
    check_recording_marks(display, directory);
    return 0;
  }
  if (getenv("FREETVBOX_LIVE_RECORD_MOCKUP")) return capture_live_record_mockup(display, directory);
  if (getenv("FREETVBOX_IP_ADDRESS")) return check_ip_address(display, directory) != 0;
  if (getenv("FREETVBOX_PIP_V2")) return capture_pip_v2(display, directory);
  if (getenv("FREETVBOX_PAUSE_HIDE")) return capture_pause_and_hide(display, directory);
  if (getenv("FREETVBOX_LIVE_INFO_ONLY")) return check_live_info(display, directory);
  if (getenv("FREETVBOX_UP_NEXT")) return check_up_next(display, directory);
  if (getenv("FREETVBOX_STOP_HINT_BANNERS")) return capture_stop_hint_banners(display, directory);
  if (getenv("FREETVBOX_SCREENSAVER_CLIP")) return capture_screensaver_clip(display, directory);
  if (getenv("FREETVBOX_GAME_MOTION")) return capture_game_motion(display, directory);
  if (getenv("FREETVBOX_RUNNER_MOCKUP")) return capture_runner_mockup(display, directory);
  if (getenv("FREETVBOX_RUNNER_V3_MOCKUP")) return capture_runner_v3_mockup(display, directory);
  if (getenv("FREETVBOX_RUNNER_PARALLAX")) return capture_runner_parallax(display, directory);
  if (getenv("FREETVBOX_RUNNER_FLYERS_MOCKUP")) {
    return capture_runner_flyers_mockup(display, directory);
  }
  if (getenv("FREETVBOX_GOLF_FIELD")) return capture_golf_field(display, directory);
  if (getenv("FREETVBOX_HUD_MARKS")) return capture_hud_marks(display, directory);
  if (getenv("FREETVBOX_RUNNER_SHIELD_MARKS")) {
    if (capture_runner_shield_marks(display, directory)) return 1;
    return capture_runner_child_shield_marks(display, directory);
  }
  if (getenv("FREETVBOX_RUNNER_ART")) return capture_runner_art(display, directory);
  if (getenv("FREETVBOX_RUNNER_SPRITES")) return capture_runner_sprites(display, directory);
  if (getenv("FREETVBOX_RACER_SPRITES")) return capture_racer_sprites(display, directory);
  if (getenv("FREETVBOX_RACER_LVGL_CLIP")) return capture_racer_lvgl_clip(display, directory);
  if (getenv("FREETVBOX_RACER_V2")) return capture_racer_v2(display, directory);
  if (getenv("FREETVBOX_TENNIS_SPRITES")) return capture_tennis_sprites(display, directory);
  if (getenv("FREETVBOX_GAME_LOAD")) return capture_game_load(display, directory);
  if (getenv("FREETVBOX_TENNIS_LVGL_CLIP")) return capture_tennis_lvgl_clip(display, directory);
  if (getenv("FREETVBOX_GOLF_SPRITES")) return capture_golf_sprites(display, directory);
  if (getenv("FREETVBOX_GOLF_LVGL_CLIP")) return capture_golf_lvgl_clip(display, directory);
  if (getenv("FREETVBOX_SNAKE_SPRITES")) return capture_snake_sprites(display, directory);
  if (getenv("FREETVBOX_SNAKE_FENCE")) return capture_snake_fence(display, directory);
  if (getenv("FREETVBOX_SNAKE_FENCE_KINDS")) return capture_snake_fence_kinds(display, directory);
  if (getenv("FREETVBOX_SNAKE_FENCE_LVGL_KINDS")) {
    return capture_snake_fence_lvgl_kinds(display, directory);
  }
  if (getenv("FREETVBOX_SNAKE_FENCE_LVGL")) return capture_snake_fence_lvgl(display, directory);
  if (getenv("FREETVBOX_BRICKS_SPRITES")) return capture_bricks_sprites(display, directory);
  if (getenv("FREETVBOX_SNAKE_LVGL_CLIP")) {
    return capture_board_lvgl_clip(display, directory, SNAKE_SPRITES_GAME);
  }
  if (getenv("FREETVBOX_BRICKS_LVGL_CLIP")) {
    return capture_board_lvgl_clip(display, directory, BRICKS_SPRITES_GAME);
  }
  if (getenv("FREETVBOX_GOLF_SURROUND")) return capture_golf_surround(display, directory);
  if (getenv("FREETVBOX_GOLF_MOCKUP")) return capture_golf_mockup(display, directory);
  if (getenv("FREETVBOX_GAME_OVER_MOCKUP")) return capture_game_over_mockup(display, directory);
  if (getenv("FREETVBOX_SNAKE_BURST_FRAMES")) return capture_snake_burst_frames(display, directory);
  if (getenv("FREETVBOX_TENNIS_RALLY")) return capture_tennis_rally(display, directory);
  if (getenv("FREETVBOX_RACER_MOCKUP")) return capture_racer_mockup(display, directory);
  if (getenv("FREETVBOX_RACER_THROTTLE_FRAMES")) {
    return capture_racer_throttle_frames(display, directory);
  }
  if (getenv("FREETVBOX_MENU_TITLE_MOCKUP")) return capture_menu_title_mockup(display, directory);
  if (getenv("FREETVBOX_MENU_TITLE_CHECK")) return check_menu_title(display);
  if (getenv("FREETVBOX_NETWORK_SYMBOL")) return capture_network_symbol(display, directory);
  if (getenv("FREETVBOX_PARITY_SCREENS")) return capture_parity_screens(display, directory);
  if (getenv("FREETVBOX_WEAK_CHANNELS")) {
    ui_show_home();
    return capture_weak_channels(display, directory);
  }
  if (getenv("FREETVBOX_FAVOURITES_RADIO")) return capture_favourites_radio(display, directory);
  if (getenv("FREETVBOX_SCROLL_HINT")) {
    check_scroll_hint(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_GAMES_ART")) return capture_games_art(display, directory);
  if (getenv("FREETVBOX_RESET_CHECKS")) {
    check_reset_page(display);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_WELCOME_PAGE")) {
    check_welcome_page(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_REMOTE_SETUP")) {
    check_remote_setup(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_PIN_CLIP")) {
    record_pin_wait(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_SETTINGS_LOCK")) {
    capture_settings_lock(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_REMOTE_PAGES")) {
    check_remote_pages(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_SETTINGS_RUN")) {
    capture_settings_run(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_RADIO_ENTRY_FRAMES")) return capture_radio_entry(display, directory);
  if (getenv("FREETVBOX_OWN_STREAMS")) return capture_own_streams(display, directory) ? 1 : 0;
  if (getenv("FREETVBOX_VIDEO")) return check_picture_shows(display) ? 1 : 0;
  if (getenv("FREETVBOX_YOUR_MEDIA")) return capture_your_media(display, directory);
  if (getenv("FREETVBOX_PANEL_MOTION")) return check_panel_motion(display);
  if (getenv("FREETVBOX_PANEL_OPEN")) return check_panel_open(display, directory);
  if (getenv("FREETVBOX_RADIO")) return capture_radio(display, directory) || failures ? 1 : 0;
  if (getenv("FREETVBOX_AGENTS")) {
    check_agents(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_PLAYER_STOPPED")) {
    check_player_stopped(display, directory);
    check_key_guard();
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_GAME_PAGES")) {
    load_samples();
    check_pages_over_games(display, directory);
    check_updating_over_game();
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_STILL_THERE")) {
    load_samples();
    check_still_there(display, directory);
    check_update_over_question();
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_TV_OVER_GAMES")) {
    load_samples();
    check_tv_over_games();
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_PIP_WATCH")) {
    load_samples();
    check_phone_under_pip();
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_LIBRARY_SIZE")) {
    check_library_size(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_INTERRUPTED")) {
    check_interrupted();
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_KIDS")) {
    check_kids(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_KIDS_FULLEST")) {
    check_fullest_menu(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_RAIL_GAP")) {
    check_rail_hint_gap(display, directory);
    return failures ? 1 : 0;
  }
  if (getenv("FREETVBOX_PARENTAL")) {
    ui_set_settings_handlers(&(struct ui_settings_handlers){
      .set_rating_limit = host_set_rating_limit,
      .set_unrated_needs_pin = host_set_unrated_needs_pin,
      .set_channel_blocked = host_set_channel_blocked,
    });
    capture_parental(display, directory);
    return failures ? 1 : 0;
  }
  const char *game_clip_name = getenv("FREETVBOX_GAME_CLIP");
  if (game_clip_name) return capture_game_clip(display, directory, game_clip_name);
  const char *soak_presses = getenv("FREETVBOX_SOAK_PRESSES");
  if (soak_presses) {
    const char *seed = getenv("FREETVBOX_SOAK_SEED");
    return run_soak(display, atoi(soak_presses), seed ? (uint32_t)strtoul(seed, NULL, 10) : 1);
  }
  if (getenv("FREETVBOX_SCREENSAVER_GOAL_CLIP")) {
    return capture_screensaver_goal_clip(display, directory);
  }
  if (getenv("FREETVBOX_SCREENSAVER_COLLISION_CLIP")) {
    return capture_screensaver_collision_clip(display, directory);
  }
  const char *scroll_inset = getenv("FREETVBOX_SCROLL_INSET");
  if (scroll_inset) ui_set_scroll_bar_inset(atoi(scroll_inset));
  if (getenv("FREETVBOX_SCROLL_INSET_CAPTURES")) return capture_scroll_inset(display, directory);
  const char *end_screens = getenv("FREETVBOX_END_SCREEN_CAPTURES");
  if (end_screens) return capture_end_screens(display, directory, end_screens);
  if (getenv("FREETVBOX_PAGING_WALK")) {
    paging_directory = directory;
    return check_paging(display) ? 1 : 0;
  }
  if (check_exit_without_channel()) return 1;
  if (check_dots_without_space()) return 1;
  ui_start_intro(0);
  capture_after(display, directory, "00a-intro-chips", 160);
  capture_after(display, directory, "00b-intro-bob", 160);
  capture_after(display, directory, "00c-intro-bars", 300);
  capture_after(display, directory, "00d-intro-rise", 140);
  capture_after(display, directory, "00e-intro-word", 400);
  capture_after(display, directory, "00f-intro-handoff", 1050);
  capture_after(display, directory, "00g-intro-done", 600);
  ui_show_learning(UI_KEY_VOLUME_UP, 0, 3, 1);
  expect_no_hint("Exit");
  capture(display, directory, "01-learning");
  ui_show_learning(UI_KEY_UP, 0, 10, 0);
  capture(display, directory, "01h-first-press");
  ui_show_learning(UI_KEY_DOWN, 1, 10, 0);
  capture(display, directory, "01i-first-new-remote");
  ui_set_learning_cancel_seconds(20);
  ui_show_learning(UI_KEY_UP, 0, 9, 0);
  expect(text_shown(lv_screen_active(), "Set up another remote"),
    "remote set-up: setting up again names another remote");
  expect_hint("Exit", "Cancel");
  capture(display, directory, "01b-relearning");
  ui_set_learning_working_remote(1);
  ui_show_learning(UI_KEY_UP, 0, 9, 0);
  expect(text_shown(lv_screen_active(),
    "The remote you pressed is already set up.\nPress Up on the other remote."),
    "remote set-up: a working remote's key shows a note");
  capture(display, directory, "01g-relearning-working-remote");
  ui_set_learning_working_remote(0);
  ui_show_learning(UI_KEY_VOLUME_UP, 6, 9, 1);
  expect_hint("OK", "Skip");
  expect_hint("Exit", "Cancel");
  capture(display, directory, "01d-relearning-volume");
  ui_show_learning(UI_KEY_MUTE, 8, 10, 1);
  capture(display, directory, "01e-relearning-mute");
  ui_show_learning(UI_KEY_TEXT, 9, 10, 1);
  expect(text_shown(lv_screen_active(), "Press Text"), "remote set-up: the last step asks for Text");
  capture(display, directory, "01f-relearning-text");
  check_remote_setup(display, directory);
  check_install_hold(display, directory);
  check_welcome_page(display, directory);
  ui_show_home();
  ui_show_message("No button press arrived. Your old buttons still work");
  capture(display, directory, "01c-relearn-cancelled");
  capture(display, directory, "02-home");
  capture_help(display, directory, "02h-help-menu");
  ui_handle_key(UI_KEY_RIGHT);
  ui_handle_key(UI_KEY_DOWN);
  ui_handle_key(UI_KEY_DOWN);
  capture(display, directory, "03-live-list");
  press(UI_KEY_DOWN, 2);
  capture(display, directory, "03l-live-next-focused-long");
  press(UI_KEY_DOWN, 2);
  capture(display, directory, "03m-live-lowest-row");
  press(UI_KEY_DOWN, 2);
  capture_after(display, directory, "03n-live-list-end", 600);
  press(UI_KEY_REWIND, 1);
  capture_after(display, directory, "03o-live-page-up", 600);
  press(UI_KEY_UP, 2);
  press(UI_KEY_FAST_FORWARD, 1);
  capture_after(display, directory, "03p-live-page-down", 600);
  press(UI_KEY_UP, 4);
  capture_help(display, directory, "03h-help-live-tv");
  ui_handle_key(UI_KEY_OK);
  capture(display, directory, "04-channel-chosen");
  capture_after(display, directory, "04b-slow-start", 5100);
  ui_player_update(UI_PLAYER_PLAYING, "");
  capture(display, directory, "05-watching");
  capture_help(display, directory, "05x-help-watching");
  ui_show_volume(45, 0);
  capture(display, directory, "05b-volume");
  capture_pair(display, directory, "05c-pair");
  ui_handle_key(UI_KEY_BACK);
  expect_pair_closed("Back over live TV must close it and keep watching");
  capture_uninstall(display, directory);
  capture_live_pause(display, directory);
  check_live_skips(display, directory);
  ui_handle_key(UI_KEY_BACK);
  capture(display, directory, "05m-menu-over-live");
  capture_pair(display, directory, "05m-pair-over-menu");
  ui_handle_key(UI_KEY_EXIT);
  expect_pair_closed("Exit over a menu must close it and go to TV");
  ui_handle_key(UI_KEY_BACK);
  ui_handle_key(UI_KEY_STOP);
  capture(display, directory, "05n-menu-after-stop");
  ui_handle_key(UI_KEY_OK);
  ui_player_update(UI_PLAYER_FAILED, "All tuners are busy");
  capture(display, directory, "06-failed");
  ui_handle_key(UI_KEY_BACK);
  ui_handle_key(UI_KEY_DOWN);
  capture(display, directory, "06b-guide");
  ui_handle_key(UI_KEY_DOWN);
  capture(display, directory, "07-recordings");
  capture_help(display, directory, "07-help-menu-recordings");
  capture_recordings(display, directory);
  ui_player_update(UI_PLAYER_PLAYING, "");
  ui_player_set_progress(754, 3480);
  capture(display, directory, "07p-recording-playing");
  capture_help(display, directory, "07ph-help-recording");
  ui_player_update(UI_PLAYER_PAUSED, "");
  capture(display, directory, "08-recording-paused");
  ui_handle_key(UI_KEY_FAST_FORWARD);
  ui_handle_key(UI_KEY_FAST_FORWARD);
  ui_player_set_progress(1210, 3480);
  capture(display, directory, "08x-recording-fast-forward");
  ui_handle_key(UI_KEY_REWIND);
  capture(display, directory, "08y-recording-rewind");
  ui_handle_key(UI_KEY_LEFT);
  capture(display, directory, "08z-recording-skip-back");
  capture_ad_break_playback(display, directory);
  check_recording_skips(display, directory);
  ui_handle_key(UI_KEY_EXIT);
  capture(display, directory, "08za-recording-exit");
  check_seek_pictures(display, directory);
  check_tempo(display, directory);
  ui_handle_key(UI_KEY_OK);
  ui_player_update(UI_PLAYER_PLAYING, "");
  ui_handle_key(UI_KEY_BACK);
  go_to_rail(RAIL_SETTINGS);
  capture(display, directory, "08b-settings");
  capture_settings(display, directory);
  const int screensaver_failures = capture_screensaver(display, directory);
  capture_ad_break_settings(display, directory);
  check_playback_settings(display, directory);
  capture_settings_lock(display, directory);
  check_scroll_hint(display, directory);
  capture_parental(display, directory);
  capture_weak_channels(display, directory);
  go_to_status_list();
  capture(display, directory, "09-status");
  show_network(UI_NETWORK_ETHERNET, "192.168.1.50");
  capture(display, directory, "10-status-ethernet");
  show_network(UI_NETWORK_NONE, "No network connection yet");
  capture(display, directory, "11-status-offline");
  capture_status_health(display, directory);
  capture_guide(display, directory);
  capture_channel_filter(display, directory);
  capture_favourites(display, directory);
  capture_favourite_order(display, directory);
  capture_subtitles(display, directory);
  check_recording_marks(display, directory);
  load_samples();
  capture_live_recording(display, directory);
  const int live_failures = check_live_details(display, directory) +
    check_guide_rail_focus(display, directory) +
    check_menu_over_live(display, directory) + check_guide_future_window(display, directory);
  check_start_over(display, directory);
  capture_resolution(display, directory);
  capture_voice_mockups(display, directory);
  const int voice_failures = check_voice_results(display, directory) +
    check_voice_everywhere(display, directory) +
    check_voice_places(display, directory) + check_voice_while_watching(display, directory) +
    check_voice_suggestions(display, directory) + check_wayfinding(display, directory);
  capture_tv_extras(display, directory);
  capture_text_input(display, directory);
  capture_recording_priority(display, directory);
  capture_recording_rules(display, directory);
  check_keyboard_moves();
  const int scroll_failures = check_scroll_rests(display);
  const int paging_failures = check_paging(display);
  const int games_failures = capture_games(display, directory);
  const int wrap_failures = check_list_wrap(display, directory);
  check_right_and_info(display);
  capture_deleted(display, directory);
  capture_pins(display, directory);
  capture_damaged(display, directory);
  check_play_all();
  const int menu_title_failures = check_menu_title(display) +
    check_network_symbol(display, directory) + check_ip_address(display, directory);
  const int live_info_failures = check_live_info(display, directory);
  capture_your_media(display, directory);
  load_samples();
  check_panel_open(display, directory);
  load_samples();
  check_panel_motion(display);
  load_samples();
  const int radio_failures = capture_radio(display, directory);
  capture_own_streams(display, directory);
  check_picture_shows(display);
  check_rail_hint_gap(display, directory);
  check_fullest_menu(display, directory);
  check_kids(display, directory);
  check_player_stopped(display, directory);
  check_key_guard();
  check_pages_over_games(display, directory);
  check_phone_under_pip();
  check_tv_over_games();
  check_still_there(display, directory);
  check_agents(display, directory);
  capture_settings_run(display, directory);
  check_remote_pages(display, directory);
  check_interrupted();
  check_library_size(display, directory);
  check_hint_order();
  capture_update_notices(display, directory);
  check_reset_page(display);
  check_update_over_question();
  check_updating_over_game();
  return radio_failures || live_info_failures || failures || paging_failures || scroll_failures || live_failures || voice_failures ||
    screensaver_failures || games_failures || wrap_failures || menu_title_failures ? 1 : 0;
}

#define RADIO_AIRING(minutes_in, minutes_long) \
  AIRING_TIMES(minutes_in, minutes_long), 0, 0, 0, 0, 0, 1
#define RADIO_SILENT 0, 0, 0, "", 0, 0, 0, 0, 0, 1
#define RADIO_LONG_NAME "SBS PopAsia Digital Radio Australia Extra Long Station Name"
#define MINUTE_MS (60 * 1000)

static struct ui_channel radio_samples[] = {
  {2, "ABC TV", "Now: ABC News at Seven", "Next: Gardening Australia", "",
    UI_DEFINITION_SD, AIRING(12, 30)},
  {7, "7 Sydney", "Now: Home and Away", "Next: The Chase Australia", "",
    UI_DEFINITION_SD, AIRING(12, 30)},
  {9, "9HD Sydney", "Now: A Current Affair", "Next: The Block", "", UI_DEFINITION_HD,
    AIRING(12, 30)},
  {22, "ABC Kids/ABC Family", "Now: Bluey", "Next: Peppa Pig", "", UI_DEFINITION_SD,
    AIRING(2, 7)},
  {24, "ABC NEWS", "Now: ABC News", "Next: The World", "", UI_DEFINITION_SD, AIRING(20, 30)},
  {25, "ABC SYDNEY", "Now: Drive with Richard Glover", "Next: Evenings", "",
    UI_DEFINITION_UNKNOWN, RADIO_AIRING(50, 180)},
  {26, "ABC RN", "Now: Late Night Live", "Next: The Philosopher's Zone", "",
    UI_DEFINITION_UNKNOWN, RADIO_AIRING(20, 60)},
  {27, "ABC Classic", "Now: Classic Drive", "Next: Saturday Night at the Opera", "",
    UI_DEFINITION_UNKNOWN, RADIO_AIRING(80, 120)},
  {28, "triple j", "Now: Mix Up with Kailyn Crabbe", "Next: triple j", "",
    UI_DEFINITION_UNKNOWN, RADIO_AIRING(35, 120)},
  {29, "triple j Unearthed", "", "", "", UI_DEFINITION_UNKNOWN, RADIO_SILENT},
  {30, "SBS HD", "Now: SBS World News", "Next: Mastermind Australia", "", UI_DEFINITION_HD,
    AIRING(42, 60)},
  {200, "Double J", "Now: Double J Nights", "Next: Overnights", "", UI_DEFINITION_UNKNOWN,
    RADIO_AIRING(40, 180)},
  {201, "ABC Jazz", "", "", "", UI_DEFINITION_UNKNOWN, RADIO_SILENT},
  {204, "ABC NewsRadio", "Now: BBC World", "Next: Continuous News", "", UI_DEFINITION_UNKNOWN,
    RADIO_AIRING(10, 60)},
  {301, "SBS Radio 1", "Now: SBS Arabic", "Next: SBS Greek", "", UI_DEFINITION_UNKNOWN,
    RADIO_AIRING(25, 60)},
  {307, RADIO_LONG_NAME, "Now: PopAsia Party with a very long programme title that keeps going",
    "Next: PopAsia Playlist", "", UI_DEFINITION_UNKNOWN, RADIO_AIRING(5, 60)},
};
#define RADIO_SAMPLES ((int)(sizeof radio_samples / sizeof radio_samples[0]))

struct radio_event_sample {
  int number;
  int minutes_in;
  int minutes_long;
  const char *title;
  const char *description;
};

static const struct radio_event_sample radio_event_samples[] = {
  {2, 12, 30, "ABC News at Seven", ""}, {2, -18, 30, "Gardening Australia", ""},
  {7, 12, 30, "Home and Away", ""}, {7, -18, 60, "The Chase Australia", ""},
  {9, 12, 30, "A Current Affair", ""}, {9, -18, 90, "The Block", ""},
  {22, 2, 7, "Bluey", ""}, {22, -5, 10, "Peppa Pig", ""},
  {24, 20, 30, "ABC News", ""}, {24, -10, 30, "The World", ""},
  {30, 42, 60, "SBS World News", ""}, {30, -18, 60, "Mastermind Australia", ""},
  {25, 50, 180, "Drive with Richard Glover",
    "News, conversation and music for the trip home across Sydney."},
  {25, -130, 120, "Evenings with Sarah Macdonald", ""},
  {26, 20, 60, "Late Night Live", "Ideas and argument from around the world."},
  {26, -40, 30, "The Philosopher's Zone", ""},
  {27, 80, 120, "Classic Drive", "Music for the drive home."},
  {27, -40, 180, "Saturday Night at the Opera", ""},
  {28, 35, 120, "Mix Up with Kailyn Crabbe", "Dance music, mixed live."},
  {28, -85, 120, "triple j", ""},
  {200, 40, 180, "Double J Nights", "A mix of your favourite music, new tunes and stories."},
  {200, -140, 300, "Overnights", ""},
  {204, 10, 60, "BBC World", ""}, {204, -50, 60, "Continuous News", ""},
  {301, 25, 60, "SBS Arabic", ""}, {301, -35, 60, "SBS Greek", ""},
  {307, 5, 60, "PopAsia Party with a very long programme title that keeps going", ""},
  {307, -55, 60, "PopAsia Playlist", ""},
};
#define RADIO_EVENT_SAMPLES \
  ((int)(sizeof radio_event_samples / sizeof radio_event_samples[0]))

static struct ui_guide radio_guide;
static struct ui_guide_event radio_guide_events[RADIO_EVENT_SAMPLES];

static void load_radio_guide(void) {
  sample_text_used = 1;
  memset(&radio_guide, 0, sizeof radio_guide);
  radio_guide.live = 1;
  int event_count = 0;
  for (int i = 0; i < RADIO_SAMPLES; i++) {
    struct ui_guide_channel *channel = &radio_guide.channels[radio_guide.channel_count];
    channel->number = radio_samples[i].number;
    snprintf(channel->name, sizeof channel->name, "%s", radio_samples[i].name);
    channel->first_event = event_count;
    channel->event_count = 0;
    for (int at = 0; at < RADIO_EVENT_SAMPLES; at++) {
      const struct radio_event_sample *sample = &radio_event_samples[at];
      if (sample->number != channel->number) continue;
      struct ui_guide_event *event = &radio_guide_events[event_count++];
      memset(event, 0, sizeof *event);
      event->start = SAMPLE_NOW - sample->minutes_in * 60;
      event->stop = event->start + sample->minutes_long * 60;
      event->id = 9000 + (uint32_t)at;
      event->channel = (uint16_t)radio_guide.channel_count;
      event->title = pool_text(sample->title);
      event->description = pool_text(sample->description);
      event->rating = UI_RATING_NONE;
      channel->event_count++;
    }
    radio_guide.channel_count++;
  }
  radio_guide.event_count = event_count;
  radio_guide.events = radio_guide_events;
  radio_guide.text = sample_text;
  radio_guide.text_size = sample_text_used;
  ui_set_guide(&radio_guide);
}

static void load_radio_samples(void) {
  ui_set_channels(radio_samples, RADIO_SAMPLES);
  load_radio_guide();
}

static int radio_rail_shown(void) {
  return text_shown(lv_screen_active(), "Radio");
}

static void tune_number(int number) {
  ui_watch_channel(number);
  ui_player_update(UI_PLAYER_PLAYING, "");
}

static void capture_radio_placement(lv_display_t *display, const char *directory) {
  ui_handle_key(UI_KEY_MENU);
  expect(radio_rail_shown(), "radio: the rail shows Radio when stations exist");
  capture(display, directory, "radio-place-a1-rail-live-tv");
  expect(!text_shown(lv_screen_active(), "ABC RN"), "radio: Live TV lists no stations");
  press(UI_KEY_DOWN, RAIL_STEPS_TO_RADIO);
  capture(display, directory, "radio-place-a2-rail-radio");
  expect(text_shown(lv_screen_active(), "ABC RN"), "radio: the Radio list shows stations");
  expect(!text_shown(lv_screen_active(), "ABC TV"), "radio: the Radio list shows no TV");
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "radio-place-a3-radio-list");
  press(UI_KEY_DOWN, 9);
  capture_after(display, directory, "radio-place-a4-radio-list-end", 600);
  press(UI_KEY_UP, 9);
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_UP, RAIL_STEPS_TO_RADIO - RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  capture(display, directory, "radio-place-a5-guide-tv-only");
  expect(!text_shown(lv_screen_active(), "ABC RN"), "radio: the Guide lists no stations");
  press(UI_KEY_BACK, 1);
}

#define RADIO_ENTRY_FRAMES 30
#define RADIO_ENTRY_FRAME_MS 16
#define EXTRA_TV_CHANNELS 16

static lv_obj_t *shown_label_with_text(lv_obj_t *object, const char *text) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return NULL;
  if (lv_obj_check_type(object, &lv_label_class) && !strcmp(lv_label_get_text(object), text)) {
    return object;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    lv_obj_t *found = shown_label_with_text(lv_obj_get_child(object, (int32_t)i), text);
    if (found) return found;
  }
  return NULL;
}

static int row_y_of(const char *name) {
  lv_obj_t *label = shown_label_with_text(lv_screen_active(), name);
  if (!label) return INT32_MIN;
  lv_area_t row;
  lv_obj_get_coords(lv_obj_get_parent(label), &row);
  return row.y1;
}

static int row_moves_after_key(lv_display_t *display, const char *directory, enum ui_key key,
  const char *row_name, const char *frames_name) {
  const int frames_saved = getenv("FREETVBOX_RADIO_ENTRY_FRAMES") != NULL;
  ui_handle_key(key);
  lv_refr_now(display);
  const int first_y = row_y_of(row_name);
  int moves = first_y == INT32_MIN;
  for (int frame = 0; frame < RADIO_ENTRY_FRAMES; frame++) {
    if (frames_saved) {
      char path[512];
      snprintf(path, sizeof path, "%s/radio-entry-%s-%02d.bmp", directory, frames_name, frame);
      write_bmp(path);
      printf("%s\n", path);
    }
    fake_ms += RADIO_ENTRY_FRAME_MS;
    lv_timer_handler();
    lv_refr_now(display);
    if (row_y_of(row_name) != first_y) moves = 1;
  }
  return moves;
}

static void load_radio_samples_with_many_tv(void) {
  static struct ui_channel channels[RADIO_SAMPLES + EXTRA_TV_CHANNELS];
  memcpy(channels, radio_samples, sizeof radio_samples);
  for (int i = 0; i < EXTRA_TV_CHANNELS; i++) {
    struct ui_channel *extra = &channels[RADIO_SAMPLES + i];
    *extra = radio_samples[0];
    extra->number = 40 + i;
    snprintf(extra->name, sizeof extra->name, "TV Extra %d", 40 + i);
  }
  ui_set_channels(channels, RADIO_SAMPLES + EXTRA_TV_CHANNELS);
}

static void scroll_list_from_rail(int downs) {
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, downs);
  press(UI_KEY_LEFT, 1);
}

static void check_radio_entry_still(lv_display_t *display, const char *directory) {
  load_radio_samples_with_many_tv();
  ui_handle_key(UI_KEY_MENU);
  scroll_list_from_rail(EXTRA_TV_CHANNELS + 4);
  press(UI_KEY_DOWN, RAIL_RECORDINGS);
  settle(display);
  expect(!row_moves_after_key(display, directory, UI_KEY_DOWN, "ABC SYDNEY", "from-recordings"),
    "radio: the Radio list does not slide when the rail moves onto Radio from Recordings");
  settle(display);
  scroll_list_from_rail(9);
  press(UI_KEY_UP, RAIL_STEPS_TO_RADIO - RAIL_GUIDE);
  settle(display);
  expect(!row_moves_after_key(display, directory, UI_KEY_UP, "ABC TV", "back-to-live-tv"),
    "radio: the Live TV list does not slide when the rail moves back onto Live TV");
  settle(display);
  press(UI_KEY_DOWN, RAIL_RECORDINGS);
  settle(display);
  expect(!row_moves_after_key(display, directory, UI_KEY_DOWN, "ABC SYDNEY", "second-visit"),
    "radio: the Radio list does not slide on a second visit to Radio");
  settle(display);
  press(UI_KEY_BACK, 1);
  load_radio_samples();
  settle(display);
}

static int row_lit(const char *name) {
  lv_obj_t *label = shown_label_with_text(lv_screen_active(), name);
  for (lv_obj_t *at = label; at; at = lv_obj_get_parent(at)) if (is_lit_row(at)) return 1;
  return 0;
}

static void open_menu_at_top_on_rail(lv_display_t *display, enum rail_section rail) {
  ui_stop_live();
  ui_show_home();
  load_radio_samples_with_many_tv();
  ui_handle_key(UI_KEY_MENU);
  press(UI_KEY_DOWN, (int)rail);
  settle(display);
}

static void open_menu_at_top_on_recordings(lv_display_t *display) {
  open_menu_at_top_on_rail(display, RAIL_RECORDINGS);
}

static void reload_channels_while_watching(lv_display_t *display) {
  load_radio_samples_with_many_tv();
  settle(display);
}

static void type_channel_number(lv_display_t *display, int number) {
  ui_handle_key((enum ui_key)(UI_KEY_DIGIT_0 + number / 10));
  ui_handle_key((enum ui_key)(UI_KEY_DIGIT_0 + number % 10));
  settle(display);
}

static void expect_menu_opens_on_watched_row(lv_display_t *display, const char *directory,
  enum ui_key key, const char *row_name, const char *path) {
  char frames_name[64];
  snprintf(frames_name, sizeof frames_name, "menu-over-%s", path);
  char message[160];
  snprintf(message, sizeof message,
    "live: the Live TV list does not slide when the menu opens over a channel from %s", path);
  expect(!row_moves_after_key(display, directory, key, row_name, frames_name), message);
  snprintf(message, sizeof message,
    "live: the watched row is focused when the menu opens over a channel from %s", path);
  expect(row_lit(row_name), message);
  settle(display);
}

static void check_menu_over_watched_channel(lv_display_t *display, const char *directory) {
  open_menu_at_top_on_rail(display, RAIL_LIVE);
  ui_watch_channel(55);
  settle(display);
  expect_menu_opens_on_watched_row(display, directory, UI_KEY_EXIT, "TV Extra 55",
    "the web app over the Live TV rail");
  open_menu_at_top_on_recordings(display);
  ui_watch_channel(55);
  settle(display);
  reload_channels_while_watching(display);
  expect_menu_opens_on_watched_row(display, directory, UI_KEY_EXIT, "TV Extra 55",
    "the web app");
  open_menu_at_top_on_recordings(display);
  ui_watch_channel(2);
  settle(display);
  press(UI_KEY_DOWN, 1);
  settle(display);
  reload_channels_while_watching(display);
  expect_menu_opens_on_watched_row(display, directory, UI_KEY_BACK, "TV Extra 55", "zapping");
  open_menu_at_top_on_recordings(display);
  ui_watch_channel(2);
  settle(display);
  type_channel_number(display, 47);
  expect_menu_opens_on_watched_row(display, directory, UI_KEY_EXIT, "TV Extra 47",
    "number entry");
  open_menu_at_top_on_recordings(display);
  ui_watch_channel(55);
  settle(display);
  expect_menu_opens_on_watched_row(display, directory, UI_KEY_STOP, "TV Extra 55",
    "the web app after Stop");
  ui_stop_live();
  ui_show_home();
  load_radio_samples();
  settle(display);
}

static int capture_radio_entry(lv_display_t *display, const char *directory) {
  ui_stop_live();
  ui_show_home();
  load_radio_samples();
  check_radio_entry_still(display, directory);
  check_menu_over_watched_channel(display, directory);
  return failures ? 1 : 0;
}

static lv_obj_t *label_with_text(lv_obj_t *object, const char *text) {
  if (lv_obj_check_type(object, &lv_label_class) && !strcmp(lv_label_get_text(object), text)) {
    return object;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    lv_obj_t *found = label_with_text(lv_obj_get_child(object, (int32_t)i), text);
    if (found) return found;
  }
  return NULL;
}

static int centred_in_row(const char *name) {
  lv_obj_t *label = label_with_text(lv_screen_active(), name);
  if (!label) return 0;
  lv_area_t own;
  lv_area_t row;
  lv_obj_get_coords(label, &own);
  lv_obj_get_coords(lv_obj_get_parent(label), &row);
  const int label_middle = (own.y1 + own.y2) / 2;
  const int row_middle = (row.y1 + row.y2) / 2;
  return abs(label_middle - row_middle) <= ui_px(1);
}

static void check_lone_rows(lv_display_t *display, const char *directory) {
  ui_handle_key(UI_KEY_MENU);
  press(UI_KEY_DOWN, RAIL_STEPS_TO_RADIO);
  settle(display);
  expect(centred_in_row("triple j Unearthed"),
    "list: a station with no programme centres its name in the row");
  expect(!centred_in_row("ABC RN"), "list: a station with a programme keeps its name on top");
  capture(display, directory, "radio-row-01-radio-name-centred");
  struct ui_channel mixed[RADIO_SAMPLES];
  memcpy(mixed, radio_samples, sizeof mixed);
  for (int i = 0; i < RADIO_SAMPLES; i++) mixed[i].radio = 0;
  ui_set_channels(mixed, RADIO_SAMPLES);
  ui_handle_key(UI_KEY_MENU);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 9);
  settle(display);
  expect(centred_in_row("triple j Unearthed"),
    "list: a TV row with no programme centres its name in the row too");
  capture_after(display, directory, "radio-row-02-tv-name-centred", 600);
  press(UI_KEY_BACK, 1);
  load_radio_samples();
}

static void tune_station_from_list(int row) {
  ui_handle_key(UI_KEY_MENU);
  press(UI_KEY_DOWN, RAIL_STEPS_TO_RADIO);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, row);
  press(UI_KEY_OK, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
}

static void capture_radio_loop(lv_display_t *display, const char *directory) {
  static const char *const names[UI_RADIO_PLACE_COUNT] = {
    "radio-loop-1-centre", "radio-loop-2-top", "radio-loop-3-bottom", "radio-loop-4-left",
    "radio-loop-5-right",
  };
  ui_set_radio_dim(UI_RADIO_DIM_NEVER);
  ui_set_radio_black(UI_RADIO_BLACK_NEVER);
  tune_station_from_list(3);
  expect(ui_watched_channel_number() == 28, "radio: OK on a station tunes it");
  capture_after(display, directory, "radio-loop-0-banner-hides-details", 1000);
  expect(ui_radio_look() == UI_RADIO_LOOK_BLACK, "radio: the details hide while the banner shows");
  capture_after(display, directory, names[0], 5000);
  int in_order = ui_radio_place_now() == UI_RADIO_PLACE_CENTRE;
  for (int place = 1; place < UI_RADIO_PLACE_COUNT; place++) {
    capture_after(display, directory, names[place], MINUTE_MS);
    in_order &= ui_radio_place_now() == (enum ui_radio_place)place;
  }
  expect(in_order, "radio: the details go centre, top, bottom, left, right");
  capture_after(display, directory, "radio-loop-6-centre-again", MINUTE_MS);
  expect(ui_radio_place_now() == UI_RADIO_PLACE_CENTRE, "radio: the loop starts again");
  capture_after(display, directory, "radio-loop-7-top-again", MINUTE_MS);
  press(UI_KEY_RECORD, 1);
  expect(ui_radio_look() == UI_RADIO_LOOK_BLACK, "radio: the details hide while a toast shows");
  capture(display, directory, "radio-loop-8-toast-hides-details");
  capture_after(display, directory, "radio-loop-8b-toast-gone", 3000);
  expect(ui_radio_look() == UI_RADIO_LOOK_REST, "radio: the details come back after the toast");
  ui_set_radio_move(UI_RADIO_MOVE_EVERY_5_MINUTES);
  expect(ui_radio_place_now() == UI_RADIO_PLACE_CENTRE,
    "radio: a new move time applies at once from the centre");
  capture_after(display, directory, "radio-loop-9-every-5-minutes-holds", 4 * MINUTE_MS);
  expect(ui_radio_place_now() == UI_RADIO_PLACE_CENTRE, "radio: every 5 minutes holds the spot");
  ui_set_radio_move(UI_RADIO_MOVE_EVERY_MINUTE);
  ui_set_radio_dim(UI_RADIO_DIM_2_MINUTES);
  ui_set_radio_black(UI_RADIO_BLACK_15_MINUTES);
  press(UI_KEY_STOP, 1);
}

static void capture_radio_screen(lv_display_t *display, const char *directory) {
  ui_handle_key(UI_KEY_MENU);
  tune_number(28);
  capture(display, directory, "radio-screen-01-tuned-banner");
  expect_no_hint("Record");
  capture_after(display, directory, "radio-screen-02-rest", 8000);
  expect(ui_radio_look() == UI_RADIO_LOOK_REST, "radio: details stay bright at first");
  capture_after(display, directory, "radio-screen-04-dimmed", 2 * MINUTE_MS);
  expect(ui_radio_look() == UI_RADIO_LOOK_DIMMED, "radio: details dim after 2 minutes");
  capture_after(display, directory, "radio-screen-05-black", 13 * MINUTE_MS);
  expect(ui_radio_look() == UI_RADIO_LOOK_BLACK, "radio: the screen goes black after 15 minutes");
  press(UI_KEY_CHANNEL_UP, 1);
  expect(ui_watched_channel_number() == 28, "radio: the waking key keeps the station");
  expect(ui_radio_look() == UI_RADIO_LOOK_REST, "radio: any key brings the details back");
  capture(display, directory, "radio-screen-06-woke");
  ui_set_radio_dim(UI_RADIO_DIM_5_MINUTES);
  capture_after(display, directory, "radio-screen-07-dim-5-not-yet", 3 * MINUTE_MS);
  expect(ui_radio_look() == UI_RADIO_LOOK_REST, "radio: a longer dim time applies at once");
  ui_set_radio_dim(UI_RADIO_DIM_2_MINUTES);
  press(UI_KEY_OK, 1);
  press(UI_KEY_OK, 1);
  capture(display, directory, "radio-screen-08-banner-again");
  press(UI_KEY_PLAY_PAUSE, 1);
  expect(text_shown(lv_screen_active(), "Radio can't be paused"), "radio: Pause names the limit");
  capture(display, directory, "radio-screen-09-pause");
  press(UI_KEY_INFO, 1);
  press(UI_KEY_INFO, 1);
  capture_after(display, directory, "radio-screen-10-info", 600);
  press(UI_KEY_BACK, 1);
  expect(ui_watching(), "radio: Back closes the details and keeps listening");
  capture_after(display, directory, "radio-screen-11-rest-after-info", 6000);
}

static int middle_of(lv_obj_t *object) {
  lv_area_t area;
  lv_obj_get_coords(object, &area);
  return (area.y1 + area.y2) / 2;
}

static int top_of(lv_obj_t *object) {
  lv_area_t area;
  lv_obj_get_coords(object, &area);
  return area.y1;
}

static int radio_title_off_by(void) {
  return abs(middle_of(ui_radio_name_label()) - middle_of(ui_radio_mark()));
}

static void grow_to_cover(lv_obj_t *object, lv_area_t *group, int *seen) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return;
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) grow_to_cover(lv_obj_get_child(object, (int32_t)i), group, seen);
  if (object == ui_radio_block()) return;
  lv_area_t area;
  lv_obj_get_coords(object, &area);
  if (!*seen) *group = area;
  *seen = 1;
  if (area.x1 < group->x1) group->x1 = area.x1;
  if (area.y1 < group->y1) group->y1 = area.y1;
  if (area.x2 > group->x2) group->x2 = area.x2;
  if (area.y2 > group->y2) group->y2 = area.y2;
}

static lv_area_t radio_group_area(void) {
  lv_area_t group = {0};
  int seen = 0;
  grow_to_cover(ui_radio_block(), &group, &seen);
  return group;
}

static int larger_of(int first, int second) {
  return first > second ? first : second;
}

static int radio_offset_from_spot(lv_area_t group) {
  const int inset = ui_px(96);
  const int centre_x = (group.x1 + group.x2 + 1) / 2;
  const int centre_y = (group.y1 + group.y2 + 1) / 2;
  const int across = centre_x - SCREEN_WIDTH / 2;
  const int down = centre_y - SCREEN_HEIGHT / 2;
  const int from_bottom = group.y2 + 1 - (SCREEN_HEIGHT - inset);
  const int from_right = group.x2 + 1 - (SCREEN_WIDTH - inset);
  switch (ui_radio_place_now()) {
  case UI_RADIO_PLACE_TOP: return larger_of(abs(across), abs(group.y1 - inset));
  case UI_RADIO_PLACE_BOTTOM: return larger_of(abs(across), abs(from_bottom));
  case UI_RADIO_PLACE_LEFT: return larger_of(abs(group.x1 - inset), abs(down));
  case UI_RADIO_PLACE_RIGHT: return larger_of(abs(from_right), abs(down));
  default: return larger_of(abs(across), abs(down));
  }
}

static int radio_group_at_its_spot(void) {
  const lv_area_t group = radio_group_area();
  const int off_by = radio_offset_from_spot(group);
  printf("radio group place %d: x %d..%d y %d..%d, off by %d px at %dx%d\n",
    (int)ui_radio_place_now(), group.x1, group.x2, group.y1, group.y2, off_by, WIDTH, HEIGHT);
  return off_by <= 1;
}

static int radio_block_matches_group(void) {
  const lv_area_t group = radio_group_area();
  lv_area_t block;
  lv_obj_get_coords(ui_radio_block(), &block);
  return abs(block.x1 - group.x1) <= 1 && abs(block.x2 - group.x2) <= 1 &&
    abs(block.y1 - group.y1) <= 1 && abs(block.y2 - group.y2) <= 1;
}

static void check_radio_group_at_every_spot(lv_display_t *display, const char *directory,
  int station, const char *label, int title_on_top) {
  char capture_name[96];
  ui_handle_key(UI_KEY_MENU);
  tune_number(station == 26 ? 25 : 26);
  ui_handle_key(UI_KEY_MENU);
  tune_number(station);
  for (int place = 0; place < UI_RADIO_PLACE_COUNT; place++) {
    snprintf(capture_name, sizeof capture_name, "radio-group-%s-%d", label, place + 1);
    capture_after(display, directory, capture_name, place ? MINUTE_MS : 8000);
    expect(ui_radio_place_now() == (enum ui_radio_place)place, "radio group: the spot moves on");
    expect(ui_radio_look() == UI_RADIO_LOOK_REST, "radio group: the details show");
    expect(radio_block_matches_group(), "radio group: the block is the box of what shows");
    expect(radio_group_at_its_spot(), "radio group: the shown group sits at its spot");
    if (title_on_top) {
      expect(top_of(ui_radio_name_label()) == top_of(ui_radio_mark()),
        "radio group: a station with a programme keeps its name on top");
    } else {
      expect(radio_title_off_by() <= 1, "radio group: a lone name centres on the chip");
    }
  }
}

static void check_radio_long_name_cut(void) {
  const char *text = lv_label_get_text(ui_radio_name_label());
  const size_t length = strlen(text);
  const char *ellipsis = "\xe2\x80\xa6";
  expect(length > 3 && !strcmp(text + length - 3, ellipsis) && text[length - 4] != ' ',
    "radio group: a long name is cut with an ellipsis and no space before it");
}

static void check_radio_title_centring(lv_display_t *display, const char *directory) {
  ui_set_radio_dim(UI_RADIO_DIM_NEVER);
  ui_set_radio_black(UI_RADIO_BLACK_NEVER);
  ui_set_radio_move(UI_RADIO_MOVE_EVERY_MINUTE);
  check_radio_group_at_every_spot(display, directory, 201, "no-info", 0);
  char original_name[UI_TEXT];
  snprintf(original_name, sizeof original_name, "%s", radio_samples[12].name);
  snprintf(radio_samples[12].name, sizeof radio_samples[12].name, "%s", RADIO_LONG_NAME);
  load_radio_samples();
  check_radio_group_at_every_spot(display, directory, 201, "no-info-long", 0);
  check_radio_long_name_cut();
  snprintf(radio_samples[12].name, sizeof radio_samples[12].name, "%s", original_name);
  load_radio_samples();
  check_radio_group_at_every_spot(display, directory, 307, "with-info-long", 1);
  check_radio_long_name_cut();
  check_radio_group_at_every_spot(display, directory, 28, "with-info", 1);
  ui_set_radio_move(UI_RADIO_MOVE_EVERY_MINUTE);
  ui_set_radio_dim(UI_RADIO_DIM_2_MINUTES);
  ui_set_radio_black(UI_RADIO_BLACK_15_MINUTES);
}

static void capture_radio_icons(lv_display_t *display, const char *directory) {
  capture(display, directory, "radio-icon-radio-set");
}

static void check_radio_edges(lv_display_t *display, const char *directory) {
  press(UI_KEY_CHANNEL_UP, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  expect(ui_watched_channel_number() == 29, "radio: Ch+ moves to the next station");
  capture_after(display, directory, "radio-edge-01-no-guide", 8000);
  press(UI_KEY_CHANNEL_DOWN, 5);
  ui_player_update(UI_PLAYER_PLAYING, "");
  expect(ui_watched_channel_number() == 307, "radio: Ch- wraps within the stations");
  capture_after(display, directory, "radio-edge-02-long-name", 8000);
  press(UI_KEY_CHANNEL_UP, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  expect(ui_watched_channel_number() == 25, "radio: Ch+ never crosses into TV");
  press(UI_KEY_DIGIT_2, 1);
  capture_after(display, directory, "radio-edge-03-number-to-tv", 3000);
  ui_player_update(UI_PLAYER_PLAYING, "");
  expect(ui_watched_channel_number() == 2, "radio: number entry reaches TV");
  expect(!ui_radio_showing(), "radio: TV hides the radio screen");
  capture(display, directory, "radio-edge-04-tv-again");
  press(UI_KEY_CHANNEL_DOWN, 1);
  ui_player_update(UI_PLAYER_PLAYING, "");
  expect(ui_watched_channel_number() == 30, "radio: Ch- on TV wraps to TV, never radio");
  press(UI_KEY_DIGIT_2, 1);
  press(UI_KEY_DIGIT_0, 1);
  press(UI_KEY_DIGIT_0, 1);
  capture_after(display, directory, "radio-edge-05-number-to-radio", 3000);
  ui_player_update(UI_PLAYER_PLAYING, "");
  expect(ui_watched_channel_number() == 200, "radio: number entry reaches a station");
  expect(ui_radio_showing(), "radio: a station from TV shows the radio screen");
  press(UI_KEY_BACK, 1);
  expect(text_shown(lv_screen_active(), "Stop radio"), "radio: the menu offers Stop radio");
  capture(display, directory, "radio-edge-06-menu-over-radio");
  press(UI_KEY_STOP, 1);
  expect(!ui_radio_showing(), "radio: Stop clears the radio screen");
  capture(display, directory, "radio-edge-07-stopped");
}

static void load_radio_samples_with_favourites(const int *numbers, int count) {
  struct ui_channel marked[RADIO_SAMPLES];
  memcpy(marked, radio_samples, sizeof marked);
  for (int i = 0; i < RADIO_SAMPLES; i++) {
    for (int at = 0; at < count; at++) {
      if (marked[i].number == numbers[at]) marked[i].favourite = at + 1;
    }
  }
  ui_set_channels(marked, RADIO_SAMPLES);
}

static void capture_favourites_radio_guides(lv_display_t *display, const char *directory) {
  static const int tv_favourite[] = {2};
  static const int both_kinds[] = {2, 28, 26, 200};
  load_radio_samples_with_favourites(tv_favourite, 1);
  ui_set_favourites_only(1);
  ui_set_radio_favourites_only(1);
  ui_open_place(UI_PLACE_RADIO);
  ui_handle_key(UI_KEY_LEFT);
  expect(text_shown(lv_screen_active(), "Recordings"), "menu order: the rail shows");
  capture(display, directory, "favr-6-menu-new-order");
  ui_handle_key(UI_KEY_GUIDE);
  expect(ui_guide_radio(), "radio guide: the Guide key from Radio opens the radio guide");
  expect(text_shown(lv_screen_active(), "Choose favourites"),
    "radio guide: no favourite station offers Choose favourites");
  capture(display, directory, "favr-7-radio-guide");
  load_radio_samples_with_favourites(both_kinds, 4);
  expect(text_shown(lv_screen_active(), "All stations") &&
    !text_shown(lv_screen_active(), "ABC Classic"),
    "radio guide: favourites only keeps favourite stations");
  capture(display, directory, "favr-8-radio-guide-favourites");
  ui_set_favourites_only(0);
  ui_set_radio_favourites_only(0);
  ui_open_place(UI_PLACE_GUIDE);
  press(UI_KEY_DOWN, 5);
  expect(!ui_guide_radio() && !text_shown(lv_screen_active(), "ABC RN"),
    "TV guide: no radio rows");
  capture(display, directory, "favr-9-tv-guide");
  capture_radio_tabs(display, directory);
  capture_favourite_switches(display, directory);
}

static void capture_favourite_switches(lv_display_t *display, const char *directory) {
  static const int tv_only[] = {2, 9};
  static const int both_kinds[] = {2, 9, 28, 26};
  load_radio_samples_with_favourites(both_kinds, 4);
  ui_set_favourites_only(1);
  ui_set_radio_favourites_only(0);
  ui_open_place(UI_PLACE_LIVE_TV);
  ui_handle_key(UI_KEY_LEFT);
  expect(!text_shown(lv_screen_active(), "7 Sydney") &&
    text_shown(lv_screen_active(), "All channels"), "switches: Live TV keeps favourite channels");
  capture(display, directory, "favr-15-live-tv-favourites-on");
  ui_open_place(UI_PLACE_RADIO);
  expect(text_shown(lv_screen_active(), "ABC Classic") &&
    text_shown(lv_screen_active(), "Favourites"), "switches: Radio still shows every station");
  capture(display, directory, "favr-16-radio-all-stations");
  ui_handle_key(UI_KEY_YELLOW);
  expect(!text_shown(lv_screen_active(), "ABC Classic"), "switches: yellow in Radio filters radio");
  ui_open_place(UI_PLACE_LIVE_TV);
  expect(!text_shown(lv_screen_active(), "7 Sydney"), "switches: radio's yellow leaves TV alone");
  ui_handle_key(UI_KEY_YELLOW);
  ui_open_place(UI_PLACE_RADIO);
  expect(!text_shown(lv_screen_active(), "ABC Classic"),
    "switches: TV's yellow leaves radio alone");
  ui_handle_key(UI_KEY_BLUE);
  expect(text_shown(lv_screen_active(), "Play the station"), "help: Radio has its own page");
  capture_after(display, directory, "favr-19-radio-help", 0);
  ui_handle_key(UI_KEY_OK);
  open_settings_group(SETTINGS_CHANNELS);
  open_settings_row(ROW_RADIO, "Radio");
  focus_settings_row(ROW_SHOWN_STATIONS);
  expect(text_shown(lv_screen_active(), "Shown in Radio"), "switches: the Radio page lists Shown in Radio");
  capture(display, directory, "favr-17-settings-show-in-radio-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Shown in Radio");
  capture(display, directory, "favr-18-show-in-radio-page");
  load_radio_samples_with_favourites(tv_only, 2);
  ui_open_place(UI_PLACE_RADIO);
  press(UI_KEY_DOWN, 2);
  ui_handle_key(UI_KEY_YELLOW);
  expect_page_title("Favourite radio stations");
  press(UI_KEY_BACK, 1);
  expect(text_shown(lv_screen_active(), "ABC Classic") &&
    text_shown(lv_screen_active(), "Live radio"),
    "back: Back from the page opened by yellow returns to Radio");
  capture(display, directory, "favr-21-back-to-radio");
  load_radio_samples();
  ui_open_place(UI_PLACE_LIVE_TV);
  ui_handle_key(UI_KEY_BLUE);
  expect(text_shown(lv_screen_active(), "Choose favourites"),
    "help: no TV favourites offers Choose favourites");
  capture_after(display, directory, "favr-20-help-choose-favourites", 0);
  ui_handle_key(UI_KEY_OK);
  tune_number(28);
  ui_handle_key(UI_KEY_BLUE);
  expect(text_shown(lv_screen_active(), "Change station") &&
    text_shown(lv_screen_active(), "Open the Guide tab"),
    "help: a playing station shows the radio lines");
  capture_after(display, directory, "favr-23-help-listening", 0);
  ui_handle_key(UI_KEY_OK);
  press(UI_KEY_STOP, 1);
  ui_set_favourites_only(0);
  ui_set_radio_favourites_only(0);
}

static lv_obj_t *content_label(lv_obj_t *object, const char *text) {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) return NULL;
  if (lv_obj_check_type(object, &lv_label_class) && !strcmp(lv_label_get_text(object), text)) {
    lv_area_t area;
    lv_obj_get_coords(object, &area);
    if (area.x1 >= CONTENT_X) return object;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    lv_obj_t *found = content_label(lv_obj_get_child(object, i), text);
    if (found) return found;
  }
  return NULL;
}

static int tab_box_of(const char *text, lv_area_t *area) {
  lv_obj_t *label = content_label(lv_screen_active(), text);
  if (!label) return 0;
  lv_obj_get_coords(lv_obj_get_parent(label), area);
  return 1;
}

static void capture_radio_tabs(lv_display_t *display, const char *directory) {
  static const int tv_favourite[] = {2};
  static const int both_kinds[] = {2, 28, 26, 200};
  load_radio_samples_with_favourites(tv_favourite, 1);
  ui_set_favourites_only(1);
  ui_set_radio_favourites_only(1);
  ui_open_place(UI_PLACE_RADIO);
  settle(display);
  lv_area_t radio_tab;
  const int radio_tab_found = tab_box_of("Live radio", &radio_tab);
  lv_area_t first_station;
  lv_obj_get_coords(lv_obj_get_parent(find_label(lv_screen_active(), "ABC SYDNEY")),
    &first_station);
  expect(radio_tab_found && text_shown(lv_screen_active(), "Guide"),
    "radio tabs: Radio opens on the Live radio tab");
  capture(display, directory, "favr-10-radio-live-tab");
  ui_handle_key(UI_KEY_BLUE);
  expect(text_shown(lv_screen_active(), "Open the Guide tab"),
    "radio tabs: Help names the Guide tab for the Guide key");
  capture_after(display, directory, "favr-10h-help-live-radio", 0);
  ui_handle_key(UI_KEY_OK);
  press(UI_KEY_UP, 12);
  press(UI_KEY_RIGHT, 1);
  expect(ui_guide_radio(), "radio tabs: Right on the tabs opens the Guide tab");
  capture(display, directory, "favr-11-radio-guide-tab");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_DOWN, 4);
  expect(text_shown(lv_screen_active(), "No information"),
    "radio tabs: a station with no guide data shows No information");
  capture(display, directory, "favr-13-radio-no-guide-data");
  load_radio_samples_with_favourites(both_kinds, 4);
  expect(text_shown(lv_screen_active(), "All stations") &&
    !text_shown(lv_screen_active(), "ABC Classic"),
    "radio tabs: favourites only keeps favourite stations in the Guide tab");
  capture(display, directory, "favr-12-radio-guide-favourites");
  press(UI_KEY_UP, 12);
  press(UI_KEY_LEFT, 1);
  expect(!text_shown(lv_screen_active(), "Today") && text_shown(lv_screen_active(), "Live radio"),
    "radio tabs: Left on the tabs returns to Live radio");
  press(UI_KEY_BACK, 1);
  ui_set_favourites_only(0);
  ui_set_radio_favourites_only(0);
  ui_open_place(UI_PLACE_RECORDINGS);
  settle(display);
  lv_area_t recordings_tab;
  const int recordings_tab_found = tab_box_of("Recordings", &recordings_tab);
  printf("tab rows: radio x %d y %d, recordings x %d y %d; first station top %d\n",
    radio_tab.x1, radio_tab.y1, recordings_tab.x1, recordings_tab.y1, first_station.y1);
  expect(radio_tab_found && recordings_tab_found && radio_tab.x1 == recordings_tab.x1 &&
    radio_tab.y1 == recordings_tab.y1, "radio tabs: the tab row lines up with Recordings");
  expect(first_station.y1 == CONTENT_Y - RECORDINGS_RAISE + RECORDINGS_LIST_Y,
    "radio tabs: the first station row sits where the first recording row sits");
  capture(display, directory, "favr-14-recordings-tabs");
}

static void expect_rail_hint_fits(const char *text) {
  settle(lv_display_get_default());
  lv_obj_t *label = find_label(lv_screen_active(), text);
  if (!label) {
    expect(0, "favourites radio: the rail hint shows");
    return;
  }
  lv_obj_t *bar = lv_obj_get_parent(lv_obj_get_parent(label));
  lv_point_t size;
  lv_text_get_size(&size, text, lv_obj_get_style_text_font(label, 0), 0, 0, LV_COORD_MAX,
    LV_TEXT_FLAG_NONE);
  lv_area_t label_area;
  lv_area_t bar_area;
  lv_obj_get_coords(label, &label_area);
  lv_obj_get_coords(bar, &bar_area);
  const int spare = bar_area.x2 - (label_area.x1 + size.x - 1);
  printf("rail hint \"%s\": text %d px, label %d px, %d px spare in a %d px bar\n", text,
    size.x, lv_area_get_width(&label_area), spare, lv_area_get_width(&bar_area));
  expect(spare >= 0 && lv_area_get_width(&label_area) >= size.x &&
    lv_area_get_height(&label_area) < 2 * size.y, "favourites radio: the rail hint fits");
}

static int capture_favourites_radio(lv_display_t *display, const char *directory) {
  static const int tv_favourite[] = {2};
  static const int both_kinds[] = {2, 28, 26, 200};
  ui_stop_live();
  ui_show_home();
  load_radio_samples();
  load_radio_samples_with_favourites(tv_favourite, 1);
  ui_set_favourites_only(1);
  ui_set_radio_favourites_only(1);
  ui_open_place(UI_PLACE_RADIO);
  ui_handle_key(UI_KEY_LEFT);
  expect(text_shown(lv_screen_active(), "ABC RN"), "favourites radio: every station shows");
  expect(text_shown(lv_screen_active(), "Choose favourites"),
    "favourites radio: the hint offers Choose favourites");
  expect_rail_hint_fits("Choose favourites");
  capture(display, directory, "favr-1-radio-no-station-favourites");
  ui_handle_key(UI_KEY_YELLOW);
  expect_page_title("Favourite radio stations");
  expect(text_shown(lv_screen_active(), "None selected"),
    "favourites radio: the station page counts stations only");
  expect(text_shown(lv_screen_active(), "Press OK on a station to add it here."),
    "favourites radio: the station page shows its note");
  expect(!text_shown(lv_screen_active(), "ABC TV"), "favourites radio: no TV on the station page");
  capture(display, directory, "favr-4-favourite-stations-page");
  load_radio_samples_with_favourites(both_kinds, 4);
  ui_open_place(UI_PLACE_RADIO);
  ui_handle_key(UI_KEY_LEFT);
  expect(!text_shown(lv_screen_active(), "ABC Classic"),
    "favourites radio: the Radio list keeps favourite stations only");
  expect(text_shown(lv_screen_active(), "All stations"),
    "favourites radio: the hint offers All stations");
  expect_rail_hint_fits("All stations");
  capture(display, directory, "favr-2-radio-favourite-stations");
  open_settings_group(SETTINGS_CHANNELS);
  expect(text_shown(lv_screen_active(), "Favourite channels") &&
    text_shown(lv_screen_active(), "1 channel"),
    "favourites radio: Channels counts the favourite channels only");
  capture(display, directory, "favr-3-settings-channels");
  open_settings_row(ROW_RADIO, "Radio");
  expect(text_shown(lv_screen_active(), "Favourite radio stations") &&
    text_shown(lv_screen_active(), "3 stations"),
    "favourites radio: Radio counts the favourite stations");
  capture(display, directory, "favr-5-settings-radio");
  capture_favourites_radio_guides(display, directory);
  return failures ? 1 : 0;
}

static void check_radio_filters(lv_display_t *display, const char *directory) {
  ui_set_channel_filter(UI_CHANNEL_FILTER_HD);
  ui_handle_key(UI_KEY_MENU);
  expect(!text_shown(lv_screen_active(), "ABC TV"), "radio: HD only hides SD TV");
  press(UI_KEY_DOWN, RAIL_STEPS_TO_RADIO);
  expect(text_shown(lv_screen_active(), "ABC RN"), "radio: HD only keeps every station");
  capture(display, directory, "radio-edge-08-hd-only-radio");
  ui_set_channel_filter(UI_CHANNEL_FILTER_ALL);
  struct ui_channel with_favourite[RADIO_SAMPLES];
  memcpy(with_favourite, radio_samples, sizeof with_favourite);
  with_favourite[0].favourite = 1;
  ui_set_channels(with_favourite, RADIO_SAMPLES);
  ui_set_favourites_only(1);
  ui_set_radio_favourites_only(1);
  expect(text_shown(lv_screen_active(), "ABC RN") &&
    text_shown(lv_screen_active(), "Choose favourites"),
    "radio: favourites only with no favourite stations lists every station");
  capture(display, directory, "radio-edge-09-favourites-no-stations");
  ui_set_favourites_only(0);
  ui_set_radio_favourites_only(0);
  load_radio_samples();
  struct ui_channel tv_only[RADIO_SAMPLES];
  int tv_count = 0;
  for (int i = 0; i < RADIO_SAMPLES; i++) {
    if (!radio_samples[i].radio) tv_only[tv_count++] = radio_samples[i];
  }
  ui_set_channels(tv_only, tv_count);
  expect(!radio_rail_shown(), "radio: a scan with no stations hides Radio");
  expect(text_shown(lv_screen_active(), "ABC TV"), "radio: losing stations falls back to TV");
  capture(display, directory, "radio-edge-10-scan-removed-radio");
  load_radio_samples();
  expect(radio_rail_shown(), "radio: a scan that finds stations shows Radio again");
  capture(display, directory, "radio-edge-11-scan-added-radio");
}

static void capture_radio_guide(lv_display_t *display, const char *directory) {
  go_to_rail(RAIL_GUIDE);
  press(UI_KEY_RIGHT, 1);
  press(UI_KEY_DOWN, 5);
  capture(display, directory, "radio-guide-1-tv-only");
  expect(!text_shown(lv_screen_active(), "triple j"), "guide: the TV guide lists no stations");
  ui_open_place(UI_PLACE_RADIO);
  press(UI_KEY_GUIDE, 1);
  expect(ui_guide_radio(), "guide: the Guide key from the Radio list opens the radio guide");
  expect(text_shown(lv_screen_active(), "Live radio"), "guide: the radio guide shows the tabs");
  expect(!text_shown(lv_screen_active(), "ABC TV"), "guide: the radio guide lists no TV");
  capture(display, directory, "radio-guide-2-radio");
  press(UI_KEY_DOWN, 4);
  expect(text_shown(lv_screen_active(), "No information"),
    "guide: a station with no programmes shows No information");
  capture(display, directory, "radio-guide-3-stations-without-info");
  press(UI_KEY_BACK, 1);
  expect(ui_guide_radio(), "guide: Back keeps the radio Guide tab behind the menu");
  go_to_rail(RAIL_GUIDE);
  expect(!ui_guide_radio(), "guide: the Guide menu item opens the TV guide");
  press(UI_KEY_BACK, 1);
}

static void check_radio_menu_setting(lv_display_t *display, const char *directory) {
  expect(ui_radio_menu(), "radio menu: Radio shows in the menu at first");
  open_settings_group(SETTINGS_CHANNELS);
  open_settings_row(ROW_RADIO, "Radio");
  focus_settings_row(ROW_RADIO_MENU);
  capture(display, directory, "radio-menu-01-row-on");
  press(UI_KEY_OK, 1);
  expect_page_title("Show radio in the menu");
  capture(display, directory, "radio-menu-02-page");
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(!ui_radio_menu(), "radio menu: choosing Don't show applies at once");
  capture(display, directory, "radio-menu-03-group-off");
  ui_handle_key(UI_KEY_MENU);
  expect(!radio_rail_shown(), "radio menu: Radio leaves the rail with stations present");
  capture_after(display, directory, "radio-menu-04-rail-off", 600);
  ui_open_place(UI_PLACE_RADIO);
  expect(!text_shown(lv_screen_active(), "ABC RN"), "radio menu: the Radio place lists no stations");
  ui_set_radio_menu(1);
  ui_handle_key(UI_KEY_MENU);
  expect(radio_rail_shown(), "radio menu: Radio comes back when switched on");
  capture_after(display, directory, "radio-menu-05-rail-on", 600);
}

static void capture_radio_settings(lv_display_t *display, const char *directory) {
  open_settings_group(SETTINGS_CHANNELS);
  open_settings_row(ROW_RADIO, "Radio");
  focus_settings_row(ROW_RADIO_SCREEN);
  capture(display, directory, "radio-setting-01-row");
  press(UI_KEY_OK, 1);
  expect_page_title("Radio screen");
  capture(display, directory, "radio-setting-02-page");
  static const char *const titles[] = {"Move the details", "Dim the details",
    "Turn the screen black"};
  static const char *const names[] = {"radio-setting-03-move", "radio-setting-04-dim",
    "radio-setting-05-black"};
  for (int row = 0; row < 3; row++) {
    focus_settings_row(row);
    press(UI_KEY_OK, 1);
    expect_page_title(titles[row]);
    capture(display, directory, names[row]);
    press(UI_KEY_BACK, 1);
  }
  focus_settings_row(2);
  press(UI_KEY_OK, 1);
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect(ui_radio_timing_now().black == UI_RADIO_BLACK_30_MINUTES,
    "settings: choosing 30 minutes applies at once");
  capture(display, directory, "radio-setting-06-page-after-choice");
  ui_set_radio_black(UI_RADIO_BLACK_15_MINUTES);
  press(UI_KEY_BACK, 1);
  press(UI_KEY_BACK, 1);
  check_radio_menu_setting(display, directory);
}

static void check_radio_start(lv_display_t *display, const char *directory) {
  ui_handle_key(UI_KEY_MENU);
  tune_number(204);
  expect(ui_radio_showing(), "radio: a station as the last channel at start shows radio");
  capture_after(display, directory, "radio-edge-12-start-on-radio", 8000);
  ui_set_radio_black(UI_RADIO_BLACK_AT_ONCE);
  tune_number(201);
  capture_after(display, directory, "radio-black-02-after-banner-and-10s", 17000);
  expect(ui_radio_look() == UI_RADIO_LOOK_BLACK, "radio: black after 10 seconds");
  ui_set_radio_black(UI_RADIO_BLACK_15_MINUTES);
  press(UI_KEY_STOP, 1);
}

static void check_radio_voice_place(lv_display_t *display, const char *directory) {
  ui_open_place(UI_PLACE_LIVE_TV);
  ui_open_place(UI_PLACE_RADIO);
  expect(text_shown(lv_screen_active(), "ABC RN"), "voice: the Radio place opens the Radio list");
  capture(display, directory, "radio-voice-01-radio-place");
}

static int capture_radio(lv_display_t *display, const char *directory) {
  const int failures_before = failures;
  ui_stop_live();
  ui_show_home();
  load_radio_samples();
  capture_radio_placement(display, directory);
  check_lone_rows(display, directory);
  capture_radio_loop(display, directory);
  capture_radio_screen(display, directory);
  check_radio_title_centring(display, directory);
  capture_radio_icons(display, directory);
  check_radio_edges(display, directory);
  check_radio_filters(display, directory);
  check_radio_start(display, directory);
  check_radio_voice_place(display, directory);
  capture_radio_guide(display, directory);
  capture_radio_settings(display, directory);
  check_radio_entry_still(display, directory);
  check_menu_over_watched_channel(display, directory);
  load_samples();
  return failures > failures_before;
}

#define RAIL_HINT_GAP_MIN ui_px(20)
#define RAIL_HINT_STEPS 4

static lv_obj_t *rail_item_named(lv_obj_t *object, const char *name) {
  const int is_label = lv_obj_check_type(object, &lv_label_class);
  if (is_label && !strcmp(lv_label_get_text(object), name)) {
    lv_obj_t *item = lv_obj_get_parent(object);
    if (lv_obj_get_width(item) == ui_px(220) && lv_obj_get_x(item) < ui_px(100)) return item;
  }
  const uint32_t count = lv_obj_get_child_count(object);
  for (uint32_t i = 0; i < count; i++) {
    lv_obj_t *found = rail_item_named(lv_obj_get_child(object, (int32_t)i), name);
    if (found) return found;
  }
  return NULL;
}

static lv_obj_t *add_rail_hint(int step, const char *key, uint32_t colour, const char *text) {
  lv_obj_t *bar = ui_hint_bar(lv_screen_active(), ui_px(220), 0);
  if (key) ui_key_hint(bar, key, text);
  else ui_colour_hint(bar, colour, text);
  lv_obj_align(bar, LV_ALIGN_BOTTOM_LEFT, SCREEN_PAD + ui_px(20),
    -SCREEN_PAD - UI_RAIL_HINT_STEP * step);
  return bar;
}

static int rail_hint_gap(lv_display_t *display) {
  settle(display);
  lv_obj_t *settings = rail_item_named(lv_screen_active(), "Settings");
  lv_obj_t *help = label_with_text(lv_screen_active(), "Help");
  if (!settings || !help) return -1;
  lv_area_t item;
  lv_area_t hint;
  lv_obj_get_coords(settings, &item);
  lv_obj_get_coords(lv_obj_get_parent(lv_obj_get_parent(help)), &hint);
  const int top_hint = hint.y1 - (RAIL_HINT_STEPS - 1) * UI_RAIL_HINT_STEP;
  return top_hint - item.y2 - 1;
}

static void check_rail_hint_gap(lv_display_t *display, const char *directory) {
  ui_stop_live();
  ui_show_home();
  ui_set_games_menu(0);
  load_radio_samples();
  go_to_rail(RAIL_SETTINGS);
  const int normal_gap = rail_hint_gap(display);
  printf("RAIL HINT GAP normal %d px at %dx%d\n", normal_gap, WIDTH, HEIGHT);
  expect(normal_gap >= RAIL_HINT_GAP_MIN, "rail: the normal rail clears four hint rows");
  capture(display, directory, "rail-gap-1-normal");
  ui_set_games_menu(1);
  ui_handle_key(UI_KEY_MENU);
  press(UI_KEY_DOWN, 5);
  lv_obj_t *mock_hints[] = {
    add_rail_hint(1, NULL, COLOUR_KEY_YELLOW, "Favourites"),
    add_rail_hint(2, NULL, COLOUR_KEY_GREEN, "Picture in picture"),
    add_rail_hint(3, "Stop", 0, "Stop TV"),
  };
  const int worst_gap = rail_hint_gap(display);
  printf("RAIL HINT GAP worst %d px at %dx%d\n", worst_gap, WIDTH, HEIGHT);
  expect(worst_gap >= RAIL_HINT_GAP_MIN,
    "rail: every rail item and every hint keep a clear gap");
  capture(display, directory, "rail-gap-2-worst-case");
  for (size_t i = 0; i < sizeof mock_hints / sizeof mock_hints[0]; i++) {
    lv_obj_delete(mock_hints[i]);
  }
  ui_set_games_menu(0);
  load_samples();
}

#include "stream-checks.h"
#include "video-checks.h"
#include "kids-checks.h"
#include "pin-clip.h"
#include "player-stopped-checks.h"
#include "key-guard-checks.h"
#include "agent-checks.h"
#include "game-page-checks.h"
#include "welcome-checks.h"
#include "still-there-checks.h"
#include "remote-pages-checks.h"
#include "pip-watch-checks.h"
#include "record-checks.h"
#include "interrupted-checks.h"
#include "library-size-checks.h"
#include "remote-setup-checks.h"
