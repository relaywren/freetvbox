#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "fetch_keymap.h"
#include "remote.h"

#define CODES 255

static int failures;
static int added;
static int answer;
static unsigned customer;
static unsigned codes[CODES];

static void expect(int holds, const char *what) {
  if (holds) return;
  failures++;
  printf("fetch keymap: failed: %s\n", what);
}

static int read_as_the_maker(const char *path) {
  added++;
  char line[32];
  FILE *file = fopen(path, "r");
  if (!file || !fgets(line, sizeof line, file)) return -100;
  customer = (unsigned)strtol(line, NULL, 10);
  int count = 0;
  while (count < CODES && fgets(line, sizeof line, file)) {
    codes[count++] = (unsigned)strtol(line, NULL, 10);
  }
  fclose(file);
  expect(count == CODES, "each command has a line");
  return answer;
}

static void write_file(const char *folder, const char *name, const char *text) {
  char path[128];
  snprintf(path, sizeof path, "%s/%s", folder, name);
  FILE *file = fopen(path, "w");
  if (!file) exit(1);
  fputs(text, file);
  fclose(file);
}

static void remove_file(const char *folder, const char *name) {
  char path[128];
  snprintf(path, sizeof path, "%s/%s", folder, name);
  unlink(path);
}

static void expect_state(const char *folder, const char *own, int (*add)(const char *),
  const char *wanted) {
  const struct fetch_keymap_paths paths = {folder, own};
  expect(!strcmp(fetch_keymap_add(&paths, add), wanted), wanted);
}

static void test_translation(void) {
  static const struct {
    unsigned command;
    enum ui_key key;
  } buttons[] = {
    {0xc2, UI_KEY_UP}, {0xc4, UI_KEY_DOWN}, {0xc1, UI_KEY_LEFT}, {0xc3, UI_KEY_RIGHT},
    {0x38, UI_KEY_OK}, {0xd5, UI_KEY_BACK}, {0xe4, UI_KEY_EXIT}, {0xd9, UI_KEY_MENU},
    {0xe0, UI_KEY_GUIDE}, {0xc8, UI_KEY_BLUE}, {0xc7, UI_KEY_YELLOW}, {0x0b, UI_KEY_DIGIT_0},
    {0x02, UI_KEY_DIGIT_1}, {0x0a, UI_KEY_DIGIT_9}, {0x5d, UI_KEY_POWER}, {0xd2, UI_KEY_RECORD},
  };
  expect(customer == 0x4664, "the keymap is for the Fetch remote");
  for (size_t i = 0; i < sizeof buttons / sizeof buttons[0]; i++) {
    expect(remote_translate(codes[buttons[i].command]) == buttons[i].key, "a button has its key");
  }
}

int main(void) {
  char own[] = "/tmp/fetch-keymap-test-XXXXXX";
  close(mkstemp(own));
  char folder[] = "/tmp/fetch-keymaps-XXXXXX";
  if (!mkdtemp(folder)) return 1;
  write_file(folder, "first", "16448\r\n2864\r\n");
  write_file(folder, "second", "20544\r\n1528\r\n");
  write_file(folder, "third", "18020\r\n0\r\n");
  expect_state(folder, "/nowhere/own", read_as_the_maker, "of_maker");
  remove_file(folder, "third");
  write_file(folder, "empty", "");
  expect_state(folder, own, NULL, "no_function");
  expect_state(folder, "/nowhere/own", read_as_the_maker, "not_written");
  expect(!added, "the maker's library is left alone in each of these");
  expect_state(folder, own, read_as_the_maker, "added");
  expect_state("/nowhere", own, read_as_the_maker, "added");
  test_translation();
  answer = -100;
  expect_state(folder, own, read_as_the_maker, "refused");
  remove_file(folder, "first");
  remove_file(folder, "second");
  remove_file(folder, "empty");
  rmdir(folder);
  unlink(own);
  printf("fetch keymap: %s\n", failures ? "FAILED" : "all passed");
  return failures != 0;
}
