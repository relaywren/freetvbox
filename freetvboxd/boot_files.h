#ifndef FREETVBOX_BOOT_FILES_H
#define FREETVBOX_BOOT_FILES_H

#include <stddef.h>

#define BOOT_FILES_SCREEN_INSTALLED 1
#define BOOT_FILES_SCRIPT_INSTALLED 2
#define BOOT_FILES_FAILED -1
#define BOOT_FILES_SPARE_BYTES (64.0 * 1024)

#define UPDATE_SCRIPT_SELF_CHECK_ANSWER "update.sh ok"

struct update_script_paths {
  const char *script;
  const char *kept;
  const char *trial;
};

struct boot_files_paths {
  const char *program;
  const char *screen;
  const char *script;
  const char *trial;
};

typedef int (*boot_files_healthy_fn)(void);

int boot_files_screen_fits(double free_bytes, double program_bytes);
int boot_files_install(const struct boot_files_paths *paths, const char *script_text,
  size_t script_size);
int boot_files_install_dhcp_script(void);
int boot_files_replace_dhcp_script(const struct update_script_paths *paths, const char *text,
  size_t size);
int boot_files_install_script(const char *path, const char *trial, const char *text,
  size_t size);
int boot_files_install_update_script(const struct update_script_paths *paths, const char *text,
  size_t size);
void boot_files_start(boot_files_healthy_fn healthy);

#endif
