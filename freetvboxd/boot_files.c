#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include "boot_files.h"
#include "boot_script.h"
#include "disk_flush.h"
#include "updates.h"

#define SETTLE_SECONDS 600
#define HEALTH_POLL_SECONDS 30
#define COMMAND_TEXT 640
#define PATH_TEXT 512
#define SWITCH_FILE "/tmp/sda1/freetvbox/boot-files.enabled"
#define UNINSTALL_SCRIPT_FILE "/root/freetvbox/uninstall.sh"
#define LOG_CAP_SCRIPT_FILE "/tmp/sda1/freetvbox/log-cap.sh"
#define FIXED_ADDRESS_FILE "/root/freetvbox/fixed-address.conf"
#define SELF_CHECK_TEXT 64
#define DHCP_SCRIPT_SELF_CHECK_ANSWER "udhcpc.script ok"
#define UPDATE_SCRIPT_LAST_LINE "main \"$@\""

static const struct boot_files_paths box_paths = {
  .program = "/proc/self/exe",
  .screen = "/root/freetvbox/disk-screen",
  .script = "/root/freetvbox/boot.sh",
  .trial = "/root/freetvbox/update/trial",
};

static const struct update_script_paths update_script_box_paths = {
  .script = "/root/freetvbox/update.sh",
  .kept = "/root/freetvbox/update.sh.previous",
  .trial = "/root/freetvbox/update/trial",
};

static const struct update_script_paths dhcp_script_box_paths = {
  .script = "/root/freetvbox/udhcpc.script",
  .kept = "/root/freetvbox/udhcpc.script.previous",
  .trial = "/root/freetvbox/update/trial",
};

static boot_files_healthy_fn healthy_source;

static void *install_when_settled(void *argument);
static void install_update_scripts(void);
static void install_boot_files(void);
static int install_screen(const char *program, const char *screen);
static int room_for_screen(const char *screen, size_t size);
static int install_script(const char *script, const char *text, size_t size);
static int update_script_ready(const char *path);
static int self_check_answers(const char *path, const char *wanted);
static int keep_running_copy(const struct update_script_paths *paths);
static int update_script_whole(const char *path);
static int ends_with_line(const char *data, size_t size, const char *line);
static int copy_file(const char *from, const char *to);
static char *read_all(const char *path, size_t *size);
static int same_contents(const char *path, const char *data, size_t size);
static int write_new(const char *path, const char *data, size_t size, mode_t mode);
static int parses(const char *path);

int boot_files_screen_fits(double free_bytes, double program_bytes) {
  return program_bytes > 0 && free_bytes >= 2 * program_bytes + BOOT_FILES_SPARE_BYTES;
}

int boot_files_install(const struct boot_files_paths *paths, const char *script_text,
  size_t script_size) {
  if (access(paths->trial, F_OK) == 0) return 0;
  const int screen = install_screen(paths->program, paths->screen);
  const int script = install_script(paths->script, script_text, script_size);
  if (screen < 0 || script < 0) return BOOT_FILES_FAILED;
  return (screen ? BOOT_FILES_SCREEN_INSTALLED : 0) | (script ? BOOT_FILES_SCRIPT_INSTALLED : 0);
}

int boot_files_install_script(const char *path, const char *trial, const char *text,
  size_t size) {
  if (access(trial, F_OK) == 0) return 0;
  return install_script(path, text, size);
}

int boot_files_install_update_script(const struct update_script_paths *paths, const char *text,
  size_t size) {
  if (access(paths->trial, F_OK) == 0) return 0;
  if (!size || same_contents(paths->script, text, size)) return 0;
  char staged[PATH_TEXT];
  snprintf(staged, sizeof staged, "%s.check", paths->script);
  if (write_new(staged, text, size, 0755)) return BOOT_FILES_FAILED;
  const int ready = update_script_ready(staged) && access(paths->trial, F_OK) != 0;
  if (!ready || keep_running_copy(paths) || rename(staged, paths->script)) {
    unlink(staged);
    return BOOT_FILES_FAILED;
  }
  disk_flush(paths->script);
  return 1;
}

int boot_files_install_dhcp_script(void) {
  const int result = boot_files_replace_dhcp_script(&dhcp_script_box_paths, dhcp_script,
    dhcp_script_size);
  printf("FREETVBOXD DHCP_SCRIPT RESULT=%d\n", result);
  return result;
}

int boot_files_replace_dhcp_script(const struct update_script_paths *paths, const char *text,
  size_t size) {
  if (access(paths->trial, F_OK) == 0 || !size) return BOOT_FILES_FAILED;
  if (same_contents(paths->script, text, size)) return 0;
  char staged[PATH_TEXT];
  snprintf(staged, sizeof staged, "%s.check", paths->script);
  if (write_new(staged, text, size, 0755)) return BOOT_FILES_FAILED;
  const int ready = parses(staged) && self_check_answers(staged, DHCP_SCRIPT_SELF_CHECK_ANSWER);
  const int keeps_old = access(paths->script, F_OK) == 0 && parses(paths->script);
  if (!ready || (keeps_old && copy_file(paths->script, paths->kept)) ||
    rename(staged, paths->script)) {
    unlink(staged);
    return BOOT_FILES_FAILED;
  }
  disk_flush(paths->script);
  return 1;
}

void boot_files_start(boot_files_healthy_fn healthy) {
  healthy_source = healthy;
  pthread_t thread;
  if (pthread_create(&thread, NULL, install_when_settled, NULL) == 0) pthread_detach(thread);
}

static void *install_when_settled(void *argument) {
  (void)argument;
  const int boot_files_wanted = access(SWITCH_FILE, F_OK) == 0;
  sleep(SETTLE_SECONDS);
  while (!healthy_source()) sleep(HEALTH_POLL_SECONDS);
  if (updates_installing()) return NULL;
  install_update_scripts();
  if (access(FIXED_ADDRESS_FILE, F_OK) == 0) boot_files_install_dhcp_script();
  if (boot_files_wanted) install_boot_files();
  return NULL;
}

static void install_update_scripts(void) {
  const int update = boot_files_install_update_script(&update_script_box_paths, update_script,
    update_script_size);
  const int log_cap = boot_files_install_script(LOG_CAP_SCRIPT_FILE, box_paths.trial,
    log_cap_script, log_cap_script_size);
  printf("FREETVBOXD UPDATE_SCRIPTS UPDATE=%d LOG_CAP=%d\n", update, log_cap);
}

static void install_boot_files(void) {
  const int uninstall = boot_files_install_script(UNINSTALL_SCRIPT_FILE, box_paths.trial,
    uninstall_script, uninstall_script_size);
  printf("FREETVBOXD BOOT_FILES UNINSTALL RESULT=%d\n", uninstall);
  if (uninstall < 0) return;
  const int result = boot_files_install(&box_paths, boot_script, boot_script_size);
  printf("FREETVBOXD BOOT_FILES RESULT=%d\n", result);
}

static int install_screen(const char *program, const char *screen) {
  size_t size = 0;
  char *data = read_all(program, &size);
  if (!data) return -1;
  const int changed = !same_contents(screen, data, size);
  const int failed = changed &&
    (!room_for_screen(screen, size) || write_new(screen, data, size, 0755));
  free(data);
  return failed ? -1 : changed;
}

static int room_for_screen(const char *screen, size_t size) {
  char folder[PATH_TEXT];
  snprintf(folder, sizeof folder, "%s", screen);
  char *slash = strrchr(folder, '/');
  if (!slash) return 0;
  *slash = 0;
  struct statvfs storage;
  if (statvfs(folder, &storage)) return 0;
  return boot_files_screen_fits((double)storage.f_bavail * storage.f_frsize, (double)size);
}

static int install_script(const char *script, const char *text, size_t size) {
  if (!size || same_contents(script, text, size)) return 0;
  char staged[PATH_TEXT];
  snprintf(staged, sizeof staged, "%s.check", script);
  if (write_new(staged, text, size, 0755)) return -1;
  const int good = parses(staged);
  unlink(staged);
  if (!good) return -1;
  return write_new(script, text, size, 0755) ? -1 : 1;
}

static int update_script_ready(const char *path) {
  return update_script_whole(path) && self_check_answers(path, UPDATE_SCRIPT_SELF_CHECK_ANSWER);
}

static int self_check_answers(const char *path, const char *wanted) {
  char command[COMMAND_TEXT];
  snprintf(command, sizeof command, "sh '%s' self-check 2> /dev/null", path);
  FILE *output = popen(command, "r");
  if (!output) return 0;
  char answer[SELF_CHECK_TEXT] = "";
  const int answered = fgets(answer, sizeof answer, output) != NULL;
  pclose(output);
  answer[strcspn(answer, "\n")] = 0;
  return answered && !strcmp(answer, wanted);
}

static int update_script_whole(const char *path) {
  size_t size = 0;
  char *data = read_all(path, &size);
  const int whole = data && size && ends_with_line(data, size, UPDATE_SCRIPT_LAST_LINE);
  free(data);
  return whole && parses(path);
}

static int ends_with_line(const char *data, size_t size, const char *line) {
  while (size && data[size - 1] == '\n') size--;
  const size_t length = strlen(line);
  if (size < length || memcmp(data + size - length, line, length)) return 0;
  return size == length || data[size - length - 1] == '\n';
}

static int keep_running_copy(const struct update_script_paths *paths) {
  if (!update_script_whole(paths->script)) return 0;
  return copy_file(paths->script, paths->kept);
}

static int copy_file(const char *from, const char *to) {
  size_t size = 0;
  char *data = read_all(from, &size);
  if (!data) return -1;
  const int failed = write_new(to, data, size, 0755);
  free(data);
  return failed;
}

static char *read_all(const char *path, size_t *size) {
  FILE *file = fopen(path, "rb");
  if (!file) return NULL;
  size_t capacity = 1 << 20;
  size_t used = 0;
  char *data = malloc(capacity);
  while (data) {
    used += fread(data + used, 1, capacity - used, file);
    if (used < capacity) break;
    char *bigger = realloc(data, capacity * 2);
    if (!bigger) {
      free(data);
      data = NULL;
      break;
    }
    data = bigger;
    capacity *= 2;
  }
  const int failed = ferror(file);
  fclose(file);
  if (failed) {
    free(data);
    return NULL;
  }
  *size = used;
  return data;
}

static int same_contents(const char *path, const char *data, size_t size) {
  size_t existing_size = 0;
  char *existing = read_all(path, &existing_size);
  const int same = existing && existing_size == size && !memcmp(existing, data, size);
  free(existing);
  return same;
}

static int write_new(const char *path, const char *data, size_t size, mode_t mode) {
  char staged[PATH_TEXT];
  snprintf(staged, sizeof staged, "%s.new", path);
  const int file = open(staged, O_WRONLY | O_CREAT | O_TRUNC, mode);
  if (file < 0) return -1;
  size_t written = 0;
  while (written < size) {
    const ssize_t step = write(file, data + written, size - written);
    if (step <= 0) break;
    written += (size_t)step;
  }
  const int complete = written == size && fchmod(file, mode) == 0 && fsync(file) == 0;
  close(file);
  if (!complete || rename(staged, path)) {
    unlink(staged);
    return -1;
  }
  disk_flush(path);
  return 0;
}

static int parses(const char *path) {
  char command[COMMAND_TEXT];
  snprintf(command, sizeof command, "sh -n '%s' > /dev/null 2>&1", path);
  return system(command) == 0;
}
