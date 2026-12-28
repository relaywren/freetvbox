#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "boot_files.h"

const char boot_script[] = "";
const size_t boot_script_size = 0;
const char uninstall_script[] = "";
const size_t uninstall_script_size = 0;
const char update_script[] = "";
const size_t update_script_size = 0;
const char dhcp_script[] = "";
const size_t dhcp_script_size = 0;
const char log_cap_script[] = "";
const size_t log_cap_script_size = 0;

static const char good_update[] =
  "#!/bin/sh\nmain() {\n  [ \"$1\" = self-check ] && { echo \"update.sh ok\"; return 0; }\n}\n"
  "main \"$@\"\n";
static const char newer_update[] =
  "#!/bin/sh\nversion=2\nmain() {\n  [ \"$1\" = self-check ] && { echo \"update.sh ok\"; return 0; }\n"
  "}\nmain \"$@\"\n";
static const char cut_short_update[] = "#!/bin/sh\nmain() {\n  echo \"update.sh ok\"\n}\n";
static const char unparsed_update[] = "#!/bin/sh\nif then fi (\n";
static const char old_update[] =
  "#!/bin/sh\nmain() {\n  echo \"Use: update.sh boot\" >&2\n  return 2\n}\nmain \"$@\"\n";

static const char old_dhcp[] = "#!/bin/sh\necho lease\n";
static const char new_dhcp[] =
  "#!/bin/sh\n[ \"$1\" = self-check ] && { echo \"udhcpc.script ok\"; exit 0; }\necho lease\n";

int updates_installing(void) { return 0; }

static int failures;
static char root[] = "/tmp/boot-files-test-XXXXXX";
static char program[256];
static char screen[256];
static char script[256];
static char trial[256];

static void expect(int condition, const char *test, const char *what);
static void write_text(const char *path, const char *text);
static int has_text(const char *path, const char *text);
static int executable(const char *path);
static struct boot_files_paths paths(void);
static void remove_root(void);
static void test_first_install(void);
static void test_nothing_changed(void);
static void test_screen_needs_room(void);
static void test_broken_script_kept_out(void);
static void test_trial_waits(void);
static void test_uninstall_script(void);
static void test_update_script_installed(void);
static void test_update_script_refused(void);
static void test_update_script_waits_for_trial(void);
static void test_empty_running_copy_not_kept(void);
static void test_dhcp_script(void);
static struct update_script_paths update_paths(void);
static char update_script_path[256];
static char update_kept_path[256];

int main(void) {
  if (!mkdtemp(root)) return 1;
  snprintf(program, sizeof program, "%s/freetvboxd", root);
  snprintf(screen, sizeof screen, "%s/disk-screen", root);
  snprintf(script, sizeof script, "%s/boot.sh", root);
  snprintf(trial, sizeof trial, "%s/trial", root);
  write_text(program, "program v2");
  test_first_install();
  test_nothing_changed();
  test_screen_needs_room();
  test_broken_script_kept_out();
  test_trial_waits();
  test_uninstall_script();
  snprintf(update_script_path, sizeof update_script_path, "%s/update.sh", root);
  snprintf(update_kept_path, sizeof update_kept_path, "%s/update.sh.previous", root);
  test_update_script_installed();
  test_update_script_refused();
  test_update_script_waits_for_trial();
  test_empty_running_copy_not_kept();
  test_dhcp_script();
  remove_root();
  if (failures) {
    printf("boot_files_test: %d failure%s\n", failures, failures == 1 ? "" : "s");
    return 1;
  }
  printf("boot_files_test: all passed\n");
  return 0;
}

static void test_first_install(void) {
  write_text(script, "echo old\n");
  const char text[] = "echo new\n";
  const struct boot_files_paths where = paths();
  const int result = boot_files_install(&where, text, strlen(text));
  expect(result == (BOOT_FILES_SCREEN_INSTALLED | BOOT_FILES_SCRIPT_INSTALLED), "first install",
    "both installed");
  expect(has_text(screen, "program v2"), "first install", "screen copied");
  expect(executable(screen), "first install", "screen executable");
  expect(has_text(script, "echo new\n"), "first install", "script replaced");
}

static void test_dhcp_script(void) {
  const char *test = "dhcp script";
  char running[256];
  char kept[256];
  snprintf(running, sizeof running, "%s/udhcpc.script", root);
  snprintf(kept, sizeof kept, "%s/udhcpc.script.previous", root);
  const struct update_script_paths where = {running, kept, trial};
  write_text(running, old_dhcp);
  expect(boot_files_replace_dhcp_script(&where, unparsed_update, strlen(unparsed_update)) ==
    BOOT_FILES_FAILED, test, "text that does not parse is refused");
  expect(boot_files_replace_dhcp_script(&where, old_update, strlen(old_update)) ==
    BOOT_FILES_FAILED, test, "text that fails its self-check is refused");
  expect(has_text(running, old_dhcp) && access(kept, F_OK) != 0, test, "nothing touched yet");
  write_text(trial, "1.0.0");
  expect(boot_files_replace_dhcp_script(&where, new_dhcp, strlen(new_dhcp)) == BOOT_FILES_FAILED,
    test, "refused while an update is on trial");
  unlink(trial);
  expect(boot_files_replace_dhcp_script(&where, new_dhcp, strlen(new_dhcp)) == 1, test,
    "installed");
  expect(has_text(running, new_dhcp) && executable(running), test, "new script in place");
  expect(has_text(kept, old_dhcp), test, "old script kept");
  expect(boot_files_replace_dhcp_script(&where, new_dhcp, strlen(new_dhcp)) == 0, test,
    "no second write");
}

static void test_nothing_changed(void) {
  const char text[] = "echo new\n";
  const struct boot_files_paths where = paths();
  expect(boot_files_install(&where, text, strlen(text)) == 0, "nothing changed", "no writes");
}

static void test_screen_needs_room(void) {
  const double program_bytes = 4668172;
  const double needed = 2 * program_bytes + BOOT_FILES_SPARE_BYTES;
  expect(boot_files_screen_fits(needed, program_bytes), "room", "twice the size plus 64 KB fits");
  expect(!boot_files_screen_fits(needed - 1, program_bytes), "room", "one byte less does not");
  expect(!boot_files_screen_fits(needed, 0), "room", "an empty program is refused");
}

static void test_broken_script_kept_out(void) {
  const char text[] = "if then fi (\n";
  const struct boot_files_paths where = paths();
  expect(boot_files_install(&where, text, strlen(text)) == BOOT_FILES_FAILED, "broken script",
    "refused");
  expect(has_text(script, "echo new\n"), "broken script", "old script kept");
}

static void test_trial_waits(void) {
  write_text(trial, "0.45.1");
  write_text(program, "program v3");
  const char text[] = "echo newer\n";
  const struct boot_files_paths where = paths();
  expect(boot_files_install(&where, text, strlen(text)) == 0, "trial", "waits");
  expect(has_text(screen, "program v2"), "trial", "screen unchanged");
  unlink(trial);
}

static struct boot_files_paths paths(void) {
  return (struct boot_files_paths){program, screen, script, trial};
}

static void remove_root(void) {
  char command[320];
  snprintf(command, sizeof command, "rm -rf '%s'", root);
  if (system(command)) printf("boot_files_test: could not remove %s\n", root);
}

static void write_text(const char *path, const char *text) {
  FILE *file = fopen(path, "w");
  if (!file) return;
  fputs(text, file);
  fclose(file);
}

static int has_text(const char *path, const char *text) {
  char buffer[256] = {0};
  FILE *file = fopen(path, "r");
  if (!file) return 0;
  const size_t used = fread(buffer, 1, sizeof buffer - 1, file);
  fclose(file);
  return used == strlen(text) && !memcmp(buffer, text, used);
}

static int executable(const char *path) {
  struct stat info;
  return stat(path, &info) == 0 && (info.st_mode & S_IXUSR);
}

static void expect(int condition, const char *test, const char *what) {
  if (condition) return;
  failures++;
  printf("FAIL %s: %s\n", test, what);
}

static void test_uninstall_script(void) {
  char path[256];
  char no_trial[256];
  snprintf(path, sizeof path, "%s/uninstall.sh", root);
  snprintf(no_trial, sizeof no_trial, "%s/no-trial", root);
  const char text[] = "echo uninstall\n";
  write_text(trial, "0.70.0");
  expect(boot_files_install_script(path, trial, text, strlen(text)) == 0, "uninstall script",
    "waits during an update trial");
  expect(access(path, F_OK) != 0, "uninstall script", "nothing written during a trial");
  unlink(trial);
  expect(boot_files_install_script(path, no_trial, text, strlen(text)) == 1,
    "uninstall script", "installed");
  expect(has_text(path, "echo uninstall\n"), "uninstall script", "written");
  expect(executable(path), "uninstall script", "executable");
  expect(boot_files_install_script(path, no_trial, text, strlen(text)) == 0,
    "uninstall script", "no second write");
  const char broken[] = "if then fi (\n";
  expect(boot_files_install_script(path, no_trial, broken, strlen(broken)) == BOOT_FILES_FAILED,
    "uninstall script", "broken text refused");
  expect(has_text(path, "echo uninstall\n"), "uninstall script", "old copy kept");
}

static void test_update_script_installed(void) {
  const char *test = "update script installed";
  write_text(update_script_path, old_update);
  const struct update_script_paths where = update_paths();
  expect(boot_files_install_update_script(&where, good_update, strlen(good_update)) == 1, test,
    "installed");
  expect(has_text(update_script_path, good_update), test, "new copy in place");
  expect(executable(update_script_path), test, "executable");
  expect(has_text(update_kept_path, old_update), test, "running copy kept as previous");
  expect(boot_files_install_update_script(&where, good_update, strlen(good_update)) == 0, test,
    "no second write");
  expect(has_text(update_kept_path, old_update), test, "previous copy unchanged by a no-op");
}

static void test_update_script_refused(void) {
  const char *test = "update script refused";
  const struct update_script_paths where = update_paths();
  expect(boot_files_install_update_script(&where, unparsed_update, strlen(unparsed_update)) ==
    BOOT_FILES_FAILED, test, "text that does not parse");
  expect(boot_files_install_update_script(&where, cut_short_update, strlen(cut_short_update)) ==
    BOOT_FILES_FAILED, test, "text that fails its self-check");
  expect(has_text(update_script_path, good_update), test, "running copy kept");
  expect(has_text(update_kept_path, old_update), test, "previous copy unchanged");
  char staged[300];
  snprintf(staged, sizeof staged, "%s.check", update_script_path);
  expect(access(staged, F_OK) != 0, test, "staged copy removed");
}

static void test_update_script_waits_for_trial(void) {
  const char *test = "update script trial";
  write_text(trial, "0.76.0");
  const struct update_script_paths where = update_paths();
  expect(boot_files_install_update_script(&where, newer_update, strlen(newer_update)) == 0, test,
    "waits");
  expect(has_text(update_script_path, good_update), test, "nothing written during a trial");
  unlink(trial);
}

static void test_empty_running_copy_not_kept(void) {
  const char *test = "empty running copy";
  write_text(update_kept_path, good_update);
  write_text(update_script_path, "");
  const struct update_script_paths where = update_paths();
  expect(boot_files_install_update_script(&where, newer_update, strlen(newer_update)) == 1, test,
    "installed");
  expect(has_text(update_kept_path, good_update), test, "good previous copy kept");
  expect(has_text(update_script_path, newer_update), test, "new copy in place");
}

static struct update_script_paths update_paths(void) {
  return (struct update_script_paths){update_script_path, update_kept_path, trial};
}
