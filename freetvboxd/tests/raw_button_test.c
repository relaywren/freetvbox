#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "crash_note.h"
#include "maker_library.h"
#include "raw_button.h"

int raw_buttons_read(void);

static int failures;

static void expect(int holds, const char *what) {
  if (holds) return;
  failures++;
  printf("raw button: failed: %s\n", what);
}

static void test_crash_text(void) {
  char text[CRASH_NOTE_TEXT];
  char wanted[CRASH_NOTE_TEXT];
  const uintptr_t here = (uintptr_t)maker_function("raw_buttons_read");
  crash_note_text(SIGSEGV, &(struct crash_place){0, here}, text, sizeof text);
  snprintf(wanted, sizeof wanted, "FREETVBOXD CRASH SIGNAL=11 AT=0 FROM=libfake.so+");
  expect(!strncmp(text, wanted, strlen(wanted)), text);
}

int main(int argc, char **argv) {
  setvbuf(stdout, NULL, _IONBF, 0);
  crash_note_start();
  if (argc > 1 && !strcmp(argv[1], "crash")) ((void (*)(void))(uintptr_t)strtol("0", NULL, 0))();
  const int has_function = argc > 1 && !strcmp(argv[1], "usual");
  expect(raw_button_found() == has_function, "the function is found only where it is");
  expect(raw_button_read() == (has_function ? 0x3dc24664 : 0), "a missing function gives no button");
  expect(raw_buttons_read() == has_function, "the maker's line with the button is off");
  test_crash_text();
  printf("raw button %s: %s\n", argc > 1 ? argv[1] : "", failures ? "FAILED" : "all passed");
  return failures != 0;
}
