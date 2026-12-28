#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "arp_probe.h"
#include "boot_files.h"
#include "disk_flush.h"
#include "durable_file.h"
#include "fixed_address.h"
#include "monotonic.h"
#include "network.h"
#include "updates.h"

#ifndef FIXED_ADDRESS_CONF
#define FIXED_ADDRESS_CONF "/root/freetvbox/fixed-address.conf"
#define FIXED_ADDRESS_SCRIPT "/root/freetvbox/udhcpc.script"
#define FIXED_ADDRESS_TRIAL "/tmp/freetvbox-fixed-trial"
#define FIXED_ADDRESS_TAKEN "/tmp/freetvbox-fixed-taken"
#define FIXED_ADDRESS_STATE "/tmp/freetvbox-dhcp"
#define FIXED_ADDRESS_CARRIER "/sys/class/net/eth0/carrier"
#endif
#define WORK_PAUSE_US 250000
#define PATH_TEXT 512
#define LINE_TEXT 160
#define LEASE_PREFIX 24

enum job { JOB_NONE, JOB_TRY, JOB_AUTOMATIC };
enum answer { ANSWER_NONE, ANSWER_KEEP, ANSWER_REVERT };

struct wanted_job {
  enum job kind;
  enum ui_address_link link;
  uint32_t address;
};

struct address_trial {
  int active;
  enum ui_address_link link;
  uint32_t address;
  uint32_t previous;
  int64_t started_ms;
};

struct outcome {
  unsigned generation;
  enum ui_address_link link;
  enum ui_address_outcome kind;
  uint32_t address;
};

struct published {
  struct ui_address_state links[UI_ADDRESS_LINKS];
  struct address_trial trial;
  struct outcome outcome;
};

static const char *const interfaces[UI_ADDRESS_LINKS] = {"eth0", "wlan0"};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct wanted_job job;
static enum answer answer;
static struct published published;
static struct address_trial trial;
static struct ui_address_state links[UI_ADDRESS_LINKS];
static uint32_t fixed[UI_ADDRESS_LINKS];
static uint32_t watched[UI_ADDRESS_LINKS];
static struct published shown;
static int question_seconds = -1;
static int question_answered;

static void *work(void *argument);
static void work_once(void);
static struct wanted_job take_job(void);
static enum answer take_answer(void);
static void try_address(enum ui_address_link link, uint32_t address);
static int check_address(enum ui_address_link link, uint32_t address);
static void begin_trial(enum ui_address_link link, uint32_t address);
static void follow_trial(void);
static void keep_trial(void);
static void revert_trial(enum ui_address_outcome kind);
static void use_automatic(enum ui_address_link link);
static void watch_for_other_devices(enum ui_address_link link);
static void publish(void);
static void tell(enum ui_address_link link, enum ui_address_outcome kind, uint32_t address);
static void show_question(const struct address_trial *question);
static void read_links(void);
static void read_link(enum ui_address_link link, struct ui_address_state *state);
static int link_connected(enum ui_address_link link);
static int read_lease(enum ui_address_link link, struct ui_address_network *network);
static void read_older_lease(enum ui_address_link link, struct ui_address_network *network);
static uint32_t read_current(enum ui_address_link link, int *prefix);
static enum ui_address_choice read_choice(enum ui_address_link link);
static int state_line(enum ui_address_link link, const char *name, char *out, size_t size);
static int reapply(enum ui_address_link link);
static int save_fixed(enum ui_address_link link, uint32_t address);
static void load_fixed(void);
static int write_mark(const char *folder, enum ui_address_link link, uint32_t address);
static int remove_mark(const char *folder, enum ui_address_link link);
static void mark_path(const char *folder, enum ui_address_link link, char *out, size_t size);
static int first_line(const char *path, char *out, size_t size);
static void add_link_json(cJSON *network, const char *name, const struct ui_address_state *state);

void fixed_address_start(void) {
  load_fixed();
  for (int link = 0; link < UI_ADDRESS_LINKS; link++) {
    if (!remove_mark(FIXED_ADDRESS_TRIAL, link)) reapply(link);
  }
  pthread_t thread;
  if (pthread_create(&thread, NULL, work, NULL) == 0) pthread_detach(thread);
}

void fixed_address_poll(void) {
  pthread_mutex_lock(&lock);
  const struct published fresh = published;
  pthread_mutex_unlock(&lock);
  if (memcmp(fresh.links, shown.links, sizeof fresh.links)) ui_set_addresses(fresh.links);
  show_question(&fresh.trial);
  if (fresh.outcome.generation != shown.outcome.generation) {
    ui_address_outcome(fresh.outcome.link, fresh.outcome.kind, fresh.outcome.address);
  }
  shown = fresh;
}

void fixed_address_try(enum ui_address_link link, uint32_t address) {
  pthread_mutex_lock(&lock);
  job = (struct wanted_job){JOB_TRY, link, address};
  pthread_mutex_unlock(&lock);
}

void fixed_address_use_automatic(enum ui_address_link link) {
  pthread_mutex_lock(&lock);
  job = (struct wanted_job){JOB_AUTOMATIC, link, 0};
  pthread_mutex_unlock(&lock);
}

void fixed_address_answer(int keep) {
  question_answered = 1;
  pthread_mutex_lock(&lock);
  if (published.trial.active) answer = keep ? ANSWER_KEEP : ANSWER_REVERT;
  pthread_mutex_unlock(&lock);
}

void fixed_address_cancel_trial(void) {
  fixed_address_answer(0);
}

void fixed_address_forget(void) {
  if (unlink(FIXED_ADDRESS_CONF)) return;
  disk_flush(FIXED_ADDRESS_CONF);
  printf("FREETVBOXD FIXED_ADDRESS FORGOTTEN\n");
}

void fixed_address_add_json(cJSON *network) {
  pthread_mutex_lock(&lock);
  const struct published now = published;
  pthread_mutex_unlock(&lock);
  add_link_json(network, "ethernet", &now.links[UI_ADDRESS_ETHERNET]);
  add_link_json(network, "wifi", &now.links[UI_ADDRESS_WIFI]);
}

static void *work(void *argument) {
  (void)argument;
  for (;;) {
    work_once();
    usleep(WORK_PAUSE_US);
  }
  return NULL;
}

static void work_once(void) {
  read_links();
  publish();
  if (trial.active) {
    follow_trial();
    return;
  }
  const struct wanted_job next = take_job();
  if (next.kind == JOB_TRY) try_address(next.link, next.address);
  if (next.kind == JOB_AUTOMATIC) use_automatic(next.link);
  if (next.kind != JOB_NONE) return;
  for (int link = 0; link < UI_ADDRESS_LINKS; link++) watch_for_other_devices(link);
}

static struct wanted_job take_job(void) {
  pthread_mutex_lock(&lock);
  const struct wanted_job taken = job;
  job.kind = JOB_NONE;
  answer = ANSWER_NONE;
  pthread_mutex_unlock(&lock);
  return taken;
}

static enum answer take_answer(void) {
  pthread_mutex_lock(&lock);
  const enum answer taken = answer;
  answer = ANSWER_NONE;
  pthread_mutex_unlock(&lock);
  return taken;
}

static void try_address(enum ui_address_link link, uint32_t address) {
  const uint32_t current = links[link].current;
  if (updates_installing()) {
    tell(link, UI_ADDRESS_WAIT_FOR_UPDATE, address);
    return;
  }
  if (check_address(link, address)) return;
  if (boot_files_install_dhcp_script() < 0) {
    tell(link, UI_ADDRESS_NOT_SAVED, address);
    return;
  }
  if (address != current) {
    begin_trial(link, address);
    return;
  }
  const int failed = save_fixed(link, address) || reapply(link);
  read_links();
  tell(link, failed ? UI_ADDRESS_NOT_SAVED : UI_ADDRESS_KEPT, address);
}

static int check_address(enum ui_address_link link, uint32_t address) {
  const struct ui_address_state *state = &links[link];
  enum ui_address_outcome refused = UI_ADDRESS_NO_ROUTER;
  int bad = !state->current || !ui_address_network_known(&state->network) ||
    ui_address_check(&state->network, address) != UI_ADDRESS_FITS;
  if (!bad && address == links[!link].current) {
    refused = UI_ADDRESS_IN_USE;
    bad = 1;
  }
  if (!bad && address != state->current) {
    const enum arp_answer other = arp_probe(interfaces[link], 0, address);
    if (other == ARP_ANSWERED) refused = UI_ADDRESS_IN_USE;
    bad = other != ARP_NO_ANSWER;
  }
  if (!bad) {
    bad = arp_probe(interfaces[link], address, state->network.router) != ARP_ANSWERED;
  }
  if (bad) tell(link, refused, address);
  return bad;
}

static void begin_trial(enum ui_address_link link, uint32_t address) {
  const uint32_t previous = links[link].current;
  remove_mark(FIXED_ADDRESS_TAKEN, link);
  const int failed = write_mark(FIXED_ADDRESS_TRIAL, link, address) || reapply(link);
  read_links();
  trial = (struct address_trial){1, link, address, previous, monotonic_ms()};
  printf("FREETVBOXD FIXED_ADDRESS TRIAL %s FAILED=%d\n", interfaces[link], failed);
  if (failed || links[link].current != address) {
    revert_trial(UI_ADDRESS_NOT_SAVED);
    return;
  }
  publish();
}

static void follow_trial(void) {
  const enum answer given = take_answer();
  if (given == ANSWER_KEEP) keep_trial();
  else if (given == ANSWER_REVERT ||
    monotonic_ms() - trial.started_ms >= FIXED_ADDRESS_TRIAL_MS) revert_trial(UI_ADDRESS_RETURNED);
}

static void keep_trial(void) {
  if (save_fixed(trial.link, trial.address)) {
    revert_trial(UI_ADDRESS_NOT_SAVED);
    return;
  }
  trial.active = 0;
  remove_mark(FIXED_ADDRESS_TRIAL, trial.link);
  reapply(trial.link);
  watched[trial.link] = trial.address;
  read_links();
  printf("FREETVBOXD FIXED_ADDRESS KEPT %s\n", interfaces[trial.link]);
  tell(trial.link, UI_ADDRESS_KEPT, trial.address);
}

static void revert_trial(enum ui_address_outcome kind) {
  trial.active = 0;
  remove_mark(FIXED_ADDRESS_TRIAL, trial.link);
  reapply(trial.link);
  read_links();
  printf("FREETVBOXD FIXED_ADDRESS REVERTED %s\n", interfaces[trial.link]);
  tell(trial.link, kind, links[trial.link].current);
}

static void use_automatic(enum ui_address_link link) {
  remove_mark(FIXED_ADDRESS_TAKEN, link);
  if (save_fixed(link, 0)) {
    tell(link, UI_ADDRESS_NOT_SAVED, 0);
    return;
  }
  reapply(link);
  read_links();
  printf("FREETVBOXD FIXED_ADDRESS AUTOMATIC %s\n", interfaces[link]);
  tell(link, UI_ADDRESS_NOW_AUTOMATIC, links[link].current);
}

static void watch_for_other_devices(enum ui_address_link link) {
  const uint32_t current = links[link].current;
  if (!current) remove_mark(FIXED_ADDRESS_TAKEN, link);
  if (current == watched[link]) return;
  watched[link] = current;
  if (!current || current != fixed[link]) return;
  if (arp_probe(interfaces[link], 0, current) != ARP_ANSWERED) return;
  if (write_mark(FIXED_ADDRESS_TAKEN, link, current)) return;
  printf("FREETVBOXD FIXED_ADDRESS TAKEN %s\n", interfaces[link]);
  reapply(link);
}

static void publish(void) {
  pthread_mutex_lock(&lock);
  memcpy(published.links, links, sizeof links);
  published.trial = trial;
  pthread_mutex_unlock(&lock);
}

static void tell(enum ui_address_link link, enum ui_address_outcome kind, uint32_t address) {
  publish();
  pthread_mutex_lock(&lock);
  published.outcome =
    (struct outcome){published.outcome.generation + 1, link, kind, address};
  pthread_mutex_unlock(&lock);
}

static void show_question(const struct address_trial *question) {
  if (!question->active) {
    if (question_seconds >= 0) ui_resolution_confirm_hide();
    question_seconds = -1;
    question_answered = 0;
    return;
  }
  const int64_t left = FIXED_ADDRESS_TRIAL_MS - (monotonic_ms() - question->started_ms);
  const int seconds = left > 0 ? (int)((left + 999) / 1000) : 0;
  if (question_answered || seconds == question_seconds) return;
  question_seconds = seconds;
  ui_address_confirm_show(question->link, question->address, question->previous, seconds);
}

static void read_links(void) {
  for (int link = 0; link < UI_ADDRESS_LINKS; link++) read_link(link, &links[link]);
}

static void read_link(enum ui_address_link link, struct ui_address_state *state) {
  memset(state, 0, sizeof *state);
  state->fixed = fixed[link];
  if (!link_connected(link)) return;
  state->current = read_current(link, &state->network.prefix);
  if (!state->current) return;
  if (read_lease(link, &state->network)) read_older_lease(link, &state->network);
  state->choice = read_choice(link);
}

static int link_connected(enum ui_address_link link) {
  if (link == UI_ADDRESS_ETHERNET) {
    char carrier[LINE_TEXT];
    return !first_line(FIXED_ADDRESS_CARRIER, carrier, sizeof carrier) && carrier[0] == '1';
  }
  struct ui_network network;
  network_copy(&network);
  return network.wifi_ssid[0] != 0;
}

static int read_lease(enum ui_address_link link, struct ui_address_network *network) {
  char path[PATH_TEXT];
  snprintf(path, sizeof path, FIXED_ADDRESS_STATE "/%s/lease", interfaces[link]);
  FILE *file = fopen(path, "r");
  if (!file) return 1;
  char line[LINE_TEXT];
  struct ui_address_network found = {0, 0, LEASE_PREFIX};
  while (fgets(line, sizeof line, file)) {
    line[strcspn(line, " \r\n")] = 0;
    if (!strncmp(line, "ip=", 3)) ui_address_parse(line + 3, &found.address);
    if (!strncmp(line, "mask=", 5)) found.prefix = atoi(line + 5);
    if (!strncmp(line, "router=", 7)) ui_address_parse(line + 7, &found.router);
  }
  fclose(file);
  if (!found.address) return 1;
  *network = found;
  return 0;
}

static void read_older_lease(enum ui_address_link link, struct ui_address_network *network) {
  char router[LINE_TEXT];
  network->address = read_current(link, &network->prefix);
  if (!state_line(link, "router", router, sizeof router)) {
    ui_address_parse(router, &network->router);
  }
}

static uint32_t read_current(enum ui_address_link link, int *prefix) {
  char line[LINE_TEXT];
  uint32_t address = 0;
  if (state_line(link, "address", line, sizeof line)) return 0;
  char *slash = strchr(line, '/');
  *prefix = slash ? atoi(slash + 1) : LEASE_PREFIX;
  if (slash) *slash = 0;
  return ui_address_parse(line, &address) ? 0 : address;
}

static enum ui_address_choice read_choice(enum ui_address_link link) {
  static const char *const names[UI_ADDRESS_CHOICES] = {
    [UI_ADDRESS_AUTOMATIC] = "automatic", [UI_ADDRESS_FIXED] = "fixed",
    [UI_ADDRESS_OUTSIDE] = "outside", [UI_ADDRESS_TAKEN] = "taken",
    [UI_ADDRESS_REFUSED] = "failed",
  };
  char line[LINE_TEXT];
  if (state_line(link, "choice", line, sizeof line)) return UI_ADDRESS_AUTOMATIC;
  line[strcspn(line, " ")] = 0;
  for (int i = 0; i < UI_ADDRESS_CHOICES; i++) if (!strcmp(line, names[i])) return i;
  return UI_ADDRESS_AUTOMATIC;
}

static int state_line(enum ui_address_link link, const char *name, char *out, size_t size) {
  char path[PATH_TEXT];
  snprintf(path, sizeof path, FIXED_ADDRESS_STATE "/%s/%s", interfaces[link], name);
  return first_line(path, out, size);
}

static int reapply(enum ui_address_link link) {
  char command[PATH_TEXT];
  snprintf(command, sizeof command, "interface=%s sh '%s' reapply > /dev/null 2>&1",
    interfaces[link], FIXED_ADDRESS_SCRIPT);
  return system(command) != 0;
}

static int save_fixed(enum ui_address_link link, uint32_t address) {
  uint32_t next[UI_ADDRESS_LINKS];
  memcpy(next, fixed, sizeof next);
  next[link] = address;
  char temporary[DURABLE_FILE_TEMPORARY_LIMIT];
  FILE *file = durable_file_open(FIXED_ADDRESS_CONF, temporary, sizeof temporary);
  if (!file) return 1;
  for (int i = 0; i < UI_ADDRESS_LINKS; i++) {
    char text[UI_IPV4_TEXT] = "";
    if (next[i]) ui_address_text(next[i], text, sizeof text);
    fprintf(file, "%s=%s\n", interfaces[i], text);
  }
  if (durable_file_commit(file, temporary, FIXED_ADDRESS_CONF)) return 1;
  disk_flush(FIXED_ADDRESS_CONF);
  fixed[link] = address;
  return 0;
}

static void load_fixed(void) {
  FILE *file = fopen(FIXED_ADDRESS_CONF, "r");
  if (!file) return;
  char line[LINE_TEXT];
  while (fgets(line, sizeof line, file)) {
    line[strcspn(line, "\r\n")] = 0;
    char *value = strchr(line, '=');
    if (!value) continue;
    *value++ = 0;
    for (int i = 0; i < UI_ADDRESS_LINKS; i++) {
      if (!strcmp(line, interfaces[i])) ui_address_parse(value, &fixed[i]);
    }
  }
  fclose(file);
}

static int write_mark(const char *folder, enum ui_address_link link, uint32_t address) {
  char path[PATH_TEXT];
  char text[UI_IPV4_TEXT];
  mark_path(folder, link, path, sizeof path);
  ui_address_text(address, text, sizeof text);
  mkdir(folder, 0755);
  FILE *file = fopen(path, "w");
  if (!file) return 1;
  const int written = fprintf(file, "%s\n", text) > 0;
  return fclose(file) || !written;
}

static int remove_mark(const char *folder, enum ui_address_link link) {
  char path[PATH_TEXT];
  mark_path(folder, link, path, sizeof path);
  return unlink(path);
}

static void mark_path(const char *folder, enum ui_address_link link, char *out, size_t size) {
  snprintf(out, size, "%s/%s", folder, interfaces[link]);
}

static int first_line(const char *path, char *out, size_t size) {
  FILE *file = fopen(path, "r");
  if (!file) return 1;
  const int missing = !fgets(out, (int)size, file);
  fclose(file);
  if (missing) return 1;
  out[strcspn(out, "\r\n")] = 0;
  return 0;
}

static void add_link_json(cJSON *network, const char *name, const struct ui_address_state *state) {
  if (!state->current && !state->fixed) return;
  char address[UI_IPV4_TEXT] = "";
  char wanted[UI_IPV4_TEXT] = "";
  if (state->current) ui_address_text(state->current, address, sizeof address);
  if (state->fixed) ui_address_text(state->fixed, wanted, sizeof wanted);
  cJSON *link = cJSON_AddObjectToObject(network, name);
  cJSON_AddStringToObject(link, "address", address);
  cJSON_AddStringToObject(link, "fixed", wanted);
  cJSON_AddBoolToObject(link, "uses_fixed", state->current && state->current == state->fixed);
}
