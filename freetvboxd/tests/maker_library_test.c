#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "maker_library.h"

extern char gSettopParams[];

static int failures;

static void expect(int holds, const char *what) {
  if (holds) return;
  failures++;
  printf("maker library: failed: %s\n", what);
}

static void put(int offset, uint32_t value) {
  memcpy(gSettopParams + offset, &value, sizeof value);
}

static uint32_t word(int offset) {
  uint32_t value;
  memcpy(&value, gSettopParams + offset, sizeof value);
  return value;
}

static void test_no_witnesses(void) {
  expect(maker_library_read()->places.found[MAKER_HDCP_MODE].state == MAKER_UNSURE, "unsure");
  expect(maker_settings_offset(MAKER_HDCP_MODE) == 76, "copy protection is switched off at 76");
  expect(maker_settings_offset(MAKER_BUFFER_COUNT) == 68, "two framebuffers are asked for at 68");
  put(148, 0);
  put(216, 1);
  expect(!maker_put_word(MAKER_AC3_LICENCE, 1) && word(148) == 1, "AC3 is written at 148");
  expect(!maker_put_word(MAKER_DDP_LICENCE, 1) && word(216) == 1, "E-AC3 is written at 216");
  put(148, 7);
  expect(maker_place_usable(MAKER_AC3_LICENCE) && !maker_put_word(MAKER_AC3_LICENCE, 1) &&
    word(148) == 1, "another word at the known place is written as before");
  put(236, 0x40000);
  expect(maker_handle(MAKER_WINDOW) == (void *)0x40000, "the window comes from the library");
  put(252, 0x41000);
  expect(maker_handle(MAKER_CLOCK) == (void *)0x41000, "an unsure handle is used");
  put(252, 3);
  expect(!maker_handle(MAKER_CLOCK), "a word that is no handle is not used");
  uint32_t places[2] = {5, 5};
  expect(maker_decoder_places(places) == -1 && places[0] == 5, "an unread function is not called");
}

static void test_usual(void) {
  expect(maker_library_read()->places.found[MAKER_HDCP_MODE].state == MAKER_CONFIRMED, "confirmed");
  expect(maker_library_read()->settings_at_the_start, "the settings start the object");
  expect(maker_settings_offset(MAKER_HDCP_MODE) == 76, "copy protection at 76");
}

static void test_moved(void) {
  expect(maker_library_read()->places.found[MAKER_HDCP_MODE].state == MAKER_MOVED, "moved");
  expect(maker_settings_offset(MAKER_HDCP_MODE) == 80, "copy protection at 80");
}

static void test_other_settings(void) {
  expect(!maker_library_read()->settings_at_the_start, "the pattern test does not match");
  expect(maker_settings_offset(MAKER_HDCP_MODE) == 76, "copy protection is still switched off");
}

int main(int argc, char **argv) {
  const char *name = argc > 1 ? argv[1] : "";
  put(300, 77);
  maker_library_report(0);
  expect(word(300) == 77 && !word(0), "the object holds what it held before");
  expect(maker_library_read()->settop_size == 104204, "the size comes from the library");
  if (!strcmp(name, "usual")) test_usual();
  else if (!strcmp(name, "moved")) test_moved();
  else if (!strcmp(name, "none")) test_no_witnesses();
  else if (!strcmp(name, "other")) test_other_settings();
  else return 64;
  printf("maker library, %s: %s\n", name, failures ? "FAILED" : "all passed");
  return failures != 0;
}
