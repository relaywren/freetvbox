#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "durable_save.h"
#include "settings.h"

static int failures;

static void expect(int condition, const char *name) {
  if (condition) return;
  printf("FAIL %s\n", name);
  failures++;
}

static void write_settings(const char *path, const char *text) {
  durable_save_flush();
  FILE *file = fopen(path, "w");
  if (!file) return;
  fputs(text, file);
  fclose(file);
}

int main(void) {
  char path[] = "/tmp/settings-space-XXXXXX";
  const int descriptor = mkstemp(path);
  close(descriptor);
  write_settings(path, "clock=12\nshare_tuner_count=many\n");
  settings_load(path);
  expect(settings_live_pause_hours() == 2, "Live pause keeps 2 hours at first");
  expect(settings_make_room(), "Make room for new recordings is on at first");
  expect(!settings_auto_delete_watched(), "Auto-delete watched recordings is off at first");
  expect(settings_keep_deleted(), "Keep deleted recordings is on at first");
  expect(settings_follow_late_programmes(), "Late programmes are followed at first");
  settings_set_follow_late_programmes(0);
  expect(!settings_share_tuners(), "Share tuners is off at first");
  settings_set_share_tuners(1);
  expect(settings_share_tuner_count() == 1, "One tuner is shared at first");
  settings_set_share_tuner_count(4);
  settings_set_share_tuner_count(3);
  settings_set_share_tuner_count(3);
  settings_set_live_pause_hours(4);
  expect(settings_skip_back_seconds() == 10, "Skip back is 10 seconds at first");
  expect(settings_skip_forward_seconds() == 30, "Skip forward is 30 seconds at first");
  settings_set_skip_back_seconds(30);
  settings_set_skip_forward_seconds(120);
  settings_set_skip_forward_seconds(60);
  settings_set_make_room(0);
  settings_set_auto_delete_watched(1);
  settings_set_keep_deleted(0);
  durable_save_flush();
  settings_load(path);
  expect(!settings_follow_late_programmes(), "Following late programmes turned off is kept");
  expect(!settings_make_room(), "Make room turned off is kept");
  expect(settings_auto_delete_watched(), "Auto-delete turned on is kept");
  expect(!settings_keep_deleted(), "Keep deleted turned off is kept");
  expect(settings_share_tuners(), "Share tuners turned on is kept");
  expect(settings_share_tuner_count() == 3, "Three shared tuners are kept");
  expect(settings_live_pause_hours() == 4, "Live pause of 4 hours is kept");
  expect(settings_skip_back_seconds() == 30, "Skip back of 30 seconds is kept");
  expect(settings_skip_forward_seconds() == 120, "A length outside the choices is refused");
  write_settings(path, "live_pause_hours=3\nskip_back_seconds=60\nskip_forward_seconds=-5\n");
  settings_load(path);
  expect(settings_live_pause_hours() == 2, "Live pause of 3 hours falls back to 2");
  expect(settings_skip_back_seconds() == 10, "Skip back of 60 seconds falls back to 10");
  expect(settings_skip_forward_seconds() == 30, "A negative skip forward falls back to 30");
  static const char *const wrong[] = {"0", "5", "-1", "10"};
  for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
    char line[64];
    snprintf(line, sizeof line, "share_tuner_count=4\nshare_tuner_count=%s\n", wrong[i]);
    write_settings(path, line);
    settings_load(path);
    expect(settings_share_tuner_count() == 1, "A wrong count of shared tuners is 1");
  }
  unlink(path);
  if (failures) return 1;
  printf("settings space tests passed\n");
  return 0;
}
