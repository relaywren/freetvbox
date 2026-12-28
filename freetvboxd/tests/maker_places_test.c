#include "maker_library_file.h"
#include "maker_places.h"

#define PRETEND_SETTOP 0x20000
#define PRETEND_SETTOP_BYTES 0x2000
#define PRETEND_POINTER 0x3000
#define PRETEND_CODE 0x1000
#define CODE_HALFWORDS 24
#define THUMB 1
#define NOTHING 0xbf00
#define EVENT_STORES 0x2bc
#define FIRST_COUNT_LOAD 0x74
#define END_WINDOW_LOAD 0x58

struct pretend_code {
  uint16_t code[CODE_HALFWORDS];
};

static int failures;

static void check(int holds, const char *what);
static int pretend_word(const struct maker_image *image, uint32_t address, uint32_t *value);
static int pretend_function(const struct maker_image *image, const char *name, uint32_t *start,
  uint32_t *size);
static void test_a_short_function(void);
static void test_a_wide_offset(void);
static void test_the_real_library(void);
static void test_a_moved_place(void);
static void test_an_unsure_place(void);
static void test_two_answers(void);
static void test_a_changed_function(void);
static void test_a_missing_function(void);
static void test_the_channel_facts(void);
static void test_the_button_press(void);
static void test_a_smaller_object(void);
static struct maker_places places_of(struct maker_library_file *library);
static void open_library(struct maker_library_file *library);
static void close_library(struct maker_library_file *library);
static uint8_t *code_at(struct maker_library_file *library, const char *function, uint32_t skip);
static void put_offset(struct maker_library_file *library, const char *function, uint32_t skip,
  uint16_t was, uint16_t becomes);

int main(void) {
  test_a_short_function();
  test_a_wide_offset();
  test_an_unsure_place();
  struct maker_library_file library;
  if (library_open(&library, LIBRARY_PATH)) {
    const char *needed = getenv("FREETVBOX_NEEDS_MAKER_LIBRARY");
    const int is_needed = needed && *needed == '1';
    printf("maker places: SKIPPED the real library: no %s%s\n", LIBRARY_PATH,
      is_needed ? ", and this computer makes releases: FAILED" : "");
    return failures || is_needed;
  }
  close_library(&library);
  test_the_real_library();
  test_a_moved_place();
  test_two_answers();
  test_a_changed_function();
  test_a_missing_function();
  test_the_channel_facts();
  test_the_button_press();
  test_a_smaller_object();
  printf("maker places: %s\n", failures ? "FAILED" : "all passed");
  return failures != 0;
}

static void test_a_short_function(void) {
  const struct pretend_code pretend = {{
    0x4b02, 0x681b, 0x6d98, 0x64d8, 0x4770, NOTHING, PRETEND_POINTER, 0,
  }};
  const struct maker_image image = {pretend_word, pretend_function, PRETEND_SETTOP,
    PRETEND_SETTOP_BYTES, &pretend};
  struct maker_reading reading;
  check(maker_code_read(&image, "pretend", &reading) == 2, "two uses of the object are read");
  check(reading.accesses[0].offset == 0x58 && reading.accesses[0].kind == 4, "a load is read");
  check(reading.accesses[1].offset == 0x4c && reading.accesses[1].kind == (4 | MAKER_STORE),
    "a store is read");
}

static void test_a_wide_offset(void) {
  const struct pretend_code pretend = {{
    0x4b02, 0x681b, 0xf503, 0x5380, 0x6858, 0x4770, PRETEND_POINTER, 0,
  }};
  const struct maker_image image = {pretend_word, pretend_function, PRETEND_SETTOP,
    PRETEND_SETTOP_BYTES, &pretend};
  struct maker_reading reading;
  check(maker_code_read(&image, "pretend", &reading) == 1 &&
    reading.accesses[0].offset == 0x1004, "an offset in two steps is read");
}

static void test_the_real_library(void) {
  struct maker_library_file library;
  open_library(&library);
  const struct maker_places places = places_of(&library);
  for (int i = 0; i < MAKER_PLACE_COUNT; i++) {
    const enum maker_place place = (enum maker_place)i;
    check(places.found[i].state == MAKER_CONFIRMED &&
      places.found[i].offset == maker_place_usual(place), maker_place_name(place));
  }
  check(places.event.state == MAKER_CONFIRMED && places.event.kind == 2 &&
    places.event.code == 3 && places.event.raw == 4, "the words of a button press are confirmed");
  check(places.mpeg.state == MAKER_CONFIRMED && places.mpeg.copied_bytes == 1480 &&
    !places.mpeg.is_too_short, "the channel facts are confirmed");
  check(places.mpeg.video_pid == 8 && places.mpeg.audio_pid == 60 && places.mpeg.pcr_pid == 1444,
    "the channel facts are at the known places");
  close_library(&library);
}

static void test_a_moved_place(void) {
  struct maker_library_file library;
  open_library(&library);
  put_offset(&library, "ys_get_decode_status_pts", 0x54, 264, 268);
  const struct maker_places places = places_of(&library);
  check(places.found[MAKER_PASSTHROUGH_DECODER].state == MAKER_MOVED &&
    places.found[MAKER_PASSTHROUGH_DECODER].offset == 268, "a moved place is read from the code");
  check(places.found[MAKER_PCM_ACTIVE].state == MAKER_CONFIRMED, "its neighbour stays confirmed");
  close_library(&library);
}

static void test_an_unsure_place(void) {
  struct maker_places places = {0};
  const uint32_t bytes = 104204;
  check(maker_place_offset_in(&places, MAKER_AC3_LICENCE, bytes) == 148 &&
    maker_place_offset_in(&places, MAKER_DDP_LICENCE, bytes) == 216 &&
    maker_place_offset_in(&places, MAKER_HDCP_MODE, bytes) == 76,
    "an unsure place is the known place");
  check(maker_place_offset_in(&places, MAKER_AC3_LICENCE, 148) == -1,
    "the known place must be inside the object");
  check(maker_place_holds(&places, MAKER_AC3_LICENCE, 0) &&
    maker_place_holds(&places, MAKER_AC3_LICENCE, 7), "an unsure licence is written as before");
  check(maker_place_holds(&places, MAKER_CLOCK, 0) &&
    maker_place_holds(&places, MAKER_CLOCK, 0x4a5f0) && !maker_place_holds(&places, MAKER_CLOCK, 7),
    "an unsure handle must look like a handle");
  places.found[MAKER_AC3_LICENCE] = (struct maker_finding){MAKER_MOVED, 152};
  check(maker_place_offset_in(&places, MAKER_AC3_LICENCE, bytes) == 152, "a moved place is used");
  check(maker_place_holds(&places, MAKER_AC3_LICENCE, 1) &&
    !maker_place_holds(&places, MAKER_AC3_LICENCE, 0x2a5f0),
    "a moved licence must hold 0 or 1");
}

static void test_two_answers(void) {
  struct maker_library_file library;
  open_library(&library);
  put_offset(&library, "yhw_vout_getHybroadNexusWindowHandle", 10, 236, 240);
  struct maker_places places = places_of(&library);
  check(places.found[MAKER_WINDOW].state == MAKER_UNSURE &&
    maker_place_offset_in(&places, MAKER_WINDOW, library.image.settop_size) == 236,
    "one function that still uses the known place keeps it");
  close_library(&library);
  open_library(&library);
  put_offset(&library, "yhw_vout_getHybroadNexusWindowHandle", 10, 236, 240);
  put_offset(&library, "ys_uninit", END_WINDOW_LOAD, 236, 238);
  places = places_of(&library);
  check(places.found[MAKER_WINDOW].state == MAKER_LOST &&
    maker_place_offset_in(&places, MAKER_WINDOW, library.image.settop_size) == -1,
    "two functions that both left the known place, but do not agree, give no place");
  close_library(&library);
}

static void test_a_changed_function(void) {
  struct maker_library_file library;
  open_library(&library);
  const uint16_t nothing[2] = {NOTHING, NOTHING};
  memcpy(code_at(&library, "ys_get_decode_status_pts", 0x30), nothing, sizeof nothing);
  const struct maker_places places = places_of(&library);
  check(places.found[MAKER_PASSTHROUGH_DECODER].state == MAKER_UNSURE,
    "a function with another shape confirms nothing");
  check(places.found[MAKER_AUDIO_DECODER].state == MAKER_CONFIRMED,
    "another function still confirms its own place");
  close_library(&library);
}

static void test_a_missing_function(void) {
  struct maker_library_file library;
  open_library(&library);
  uint8_t *symbol = (uint8_t *)(uintptr_t)library_symbol(&library, "ys_get_hdcp_mode");
  memset(symbol + 14, 0, 2);
  const struct maker_places places = places_of(&library);
  check(places.found[MAKER_HDCP_MODE].state == MAKER_UNSURE, "a missing function confirms nothing");
  close_library(&library);
}

static void test_the_channel_facts(void) {
  struct maker_library_file library;
  open_library(&library);
  put_offset(&library, "ys_set_mpeg_info", 0x12, 0x62b9, 0x7296);
  struct maker_places places = places_of(&library);
  check(places.mpeg.copied_bytes == 300 && places.mpeg.is_too_short,
    "a copy that ends before our fields is a proven difference");
  close_library(&library);
  check(maker_places_mismatch(&places) != NULL,
    "a copy that is too short stops an install");
  open_library(&library);
  put_offset(&library, "ys_set_mpeg_info", 0x12, 0x62b9, 0x7296);
  const uint16_t another_source = 0x4611;
  memcpy(code_at(&library, "ys_set_mpeg_info", 2), &another_source, sizeof another_source);
  places = places_of(&library);
  check(!places.mpeg.copied_bytes &&
    !maker_places_mismatch(&places),
    "a short copy of something else proves nothing");
  close_library(&library);
  open_library(&library);
  put_offset(&library, "ys_set_mpeg_info", 0x12, 0x62b9, 0x7296);
  const uint16_t no_load[2] = {NOTHING, NOTHING};
  memcpy(code_at(&library, "ys_set_mpeg_info", FIRST_COUNT_LOAD), no_load, sizeof no_load);
  places = places_of(&library);
  check(places.mpeg.state == MAKER_UNSURE && places.mpeg.copied_bytes == 300 &&
    !maker_places_mismatch(&places), "a short copy in code that is not known stops nothing");
  close_library(&library);
  open_library(&library);
  put_offset(&library, "ys_set_mpeg_info", 0x12, 0x62b9, 0x62c8);
  places = places_of(&library);
  check(places.mpeg.copied_bytes == 1600 && !places.mpeg.is_too_short,
    "a longer copy alone proves nothing");
  close_library(&library);
}

static void test_the_button_press(void) {
  struct maker_library_file library;
  open_library(&library);
  const uint16_t words_later[] = {0x60fa, 0x613b, 0x6178};
  memcpy(code_at(&library, "yhw_input_getEvent", EVENT_STORES), words_later, sizeof words_later);
  struct maker_places places = places_of(&library);
  check(places.event.state == MAKER_MOVED && places.event.kind == 3 && places.event.code == 4 &&
    places.event.raw == 5, "moved words of a button press are read from the code");
  const uint16_t nothing = NOTHING;
  memcpy(code_at(&library, "yhw_input_getEvent", EVENT_STORES), &nothing, sizeof nothing);
  places = places_of(&library);
  check(places.event.state == MAKER_UNSURE && places.event.kind == 2 && places.event.code == 3,
    "another shape keeps the known words");
  close_library(&library);
}

static void test_a_smaller_object(void) {
  struct maker_library_file library;
  open_library(&library);
  library.image.settop_size = 1024;
  const struct maker_places places = places_of(&library);
  check(maker_place_offset_in(&places, MAKER_EXTRA_WINDOW, 1024) == -1,
    "a place past the end of the object is not used");
  check(places.found[MAKER_VIDEO_DECODER].state == MAKER_CONFIRMED,
    "a place inside a smaller object is confirmed");
  close_library(&library);
}

static struct maker_places places_of(struct maker_library_file *library) {
  struct maker_places places;
  maker_places_read(&library->image, &places);
  return places;
}

static void open_library(struct maker_library_file *library) {
  if (!library_open(library, LIBRARY_PATH)) return;
  printf("maker places: the maker's library does not open a second time\n");
  exit(1);
}

static void close_library(struct maker_library_file *library) {
  free(library->memory);
  free(library->file);
}

static uint8_t *code_at(struct maker_library_file *library, const char *function, uint32_t skip) {
  uint32_t start = 0;
  uint32_t size = 0;
  if (library_function(&library->image, function, &start, &size)) exit(1);
  return library->memory + (start & ~1u) + skip;
}

static void put_offset(struct maker_library_file *library, const char *function, uint32_t skip,
  uint16_t was, uint16_t becomes) {
  uint8_t *second_half = code_at(library, function, skip);
  uint16_t code = library_u16(second_half);
  const uint16_t mask = was < 0x1000 ? 0xfff : 0xffff;
  check((code & mask) == was, function);
  code = (uint16_t)((code & ~mask) | becomes);
  memcpy(second_half, &code, sizeof code);
}

static int pretend_word(const struct maker_image *image, uint32_t address, uint32_t *value) {
  const struct pretend_code *pretend = image->context;
  if (address == PRETEND_POINTER) {
    *value = PRETEND_SETTOP;
    return 0;
  }
  const uint32_t skip = address - PRETEND_CODE;
  if (skip >= sizeof pretend->code) return -1;
  memcpy(value, (const uint8_t *)pretend->code + skip, sizeof *value);
  return 0;
}

static int pretend_function(const struct maker_image *image, const char *name, uint32_t *start,
  uint32_t *size) {
  (void)image;
  (void)name;
  *start = PRETEND_CODE | THUMB;
  *size = 16;
  return 0;
}

static void check(int holds, const char *what) {
  if (holds) return;
  failures++;
  printf("maker places: failed: %s\n", what);
}
