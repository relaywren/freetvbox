#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "fetch_keymap.h"

#define FETCH_CUSTOMER_CODE 0x4664
#define KEYMAP_CODES 255
#define PATH_LIMIT 320
#define LINE_LIMIT 32

struct named_command {
  uint8_t command;
  uint16_t code;
};

static const struct named_command named_commands[] = {
  {0x01, 0x1002}, {0x02, 0x0231}, {0x03, 0x0332}, {0x04, 0x0433}, {0x05, 0x0534}, {0x06, 0x0635},
  {0x07, 0x0736}, {0x08, 0x0837}, {0x09, 0x0938}, {0x0a, 0x0a39}, {0x0b, 0x0b30}, {0x20, 0x1001},
  {0x32, 0x1003}, {0x33, 0xe700}, {0x34, 0xe900}, {0x38, 0x1004}, {0x48, 0x1005}, {0x49, 0x1006},
  {0x4a, 0x1007}, {0x4b, 0x1008}, {0x72, 0x100a}, {0x73, 0x1009}, {0xb1, 0xd400}, {0xc1, 0xc100},
  {0xc2, 0xc200}, {0xc3, 0xc300}, {0xc4, 0xc400}, {0xc5, 0xc500}, {0xc7, 0xc700}, {0xc8, 0xc800},
  {0xc9, 0xc900}, {0xcc, 0xcc00}, {0xcd, 0xcd00}, {0xce, 0xce00}, {0xd0, 0xd000}, {0xd5, 0xd500},
  {0xd7, 0xd700}, {0xd8, 0xd800}, {0xd9, 0xd900}, {0xda, 0xda00}, {0xdb, 0xdb00}, {0xdd, 0xdd00},
  {0xde, 0xde00}, {0xe4, 0xcb00}, {0xe7, 0xcf00}, {0xe8, 0x7d01}, {0xf1, 0x7d00},
};
#define NAMED_COMMAND_COUNT (sizeof named_commands / sizeof named_commands[0])

static int maker_has_keymap(const char *folder);
static int is_for_fetch_remote(const char *path);
static int write_keymap(const char *path);
static unsigned code_of(unsigned command);

const char *fetch_keymap_add(const struct fetch_keymap_paths *paths,
  int (*add_keymap)(const char *path)) {
  if (maker_has_keymap(paths->maker_folder)) return "of_maker";
  if (!add_keymap) return "no_function";
  if (write_keymap(paths->own)) return "not_written";
  return add_keymap(paths->own) ? "refused" : "added";
}

static int maker_has_keymap(const char *folder) {
  DIR *directory = opendir(folder);
  if (!directory) return 0;
  int found = 0;
  const struct dirent *entry;
  while (!found && (entry = readdir(directory))) {
    char path[PATH_LIMIT];
    const int length = snprintf(path, sizeof path, "%s/%s", folder, entry->d_name);
    found = length < (int)sizeof path && is_for_fetch_remote(path);
  }
  closedir(directory);
  return found;
}

static int is_for_fetch_remote(const char *path) {
  FILE *file = fopen(path, "r");
  if (!file) return 0;
  char line[LINE_LIMIT];
  const int matches = fgets(line, sizeof line, file) &&
    strtol(line, NULL, 10) == FETCH_CUSTOMER_CODE;
  fclose(file);
  return matches;
}

static int write_keymap(const char *path) {
  FILE *file = fopen(path, "w");
  if (!file) return -1;
  fprintf(file, "%u\n", FETCH_CUSTOMER_CODE);
  for (unsigned i = 0; i < KEYMAP_CODES; i++) fprintf(file, "%u\n", code_of(i));
  const int failed = ferror(file);
  return fclose(file) || failed;
}

static unsigned code_of(unsigned command) {
  for (size_t i = 0; i < NAMED_COMMAND_COUNT; i++) {
    if (named_commands[i].command == command) return named_commands[i].code;
  }
  return command;
}
