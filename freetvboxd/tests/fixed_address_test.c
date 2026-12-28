#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[64];
static char conf_path[128];
static char trial_folder[128];
static char taken_folder[128];
static int64_t now_ms = 1000;

static int64_t test_clock(void) {
  return now_ms;
}

#define FIXED_ADDRESS_CONF conf_path
#define FIXED_ADDRESS_SCRIPT "boot-hook/udhcpc.script"
#define FIXED_ADDRESS_TRIAL trial_folder
#define FIXED_ADDRESS_TAKEN taken_folder
#define FIXED_ADDRESS_STATE "state"
#define FIXED_ADDRESS_CARRIER "carrier"
#define monotonic_ms test_clock
#define fopen open_in_root
static FILE *open_in_root(const char *path, const char *mode);
#include "fixed_address.c"
#undef fopen

#define HOME_LEASE 0xc0a80129u
#define WANTED 0xc0a8013cu
#define OTHER_WANTED 0xc0a80146u
#define ROUTER 0xc0a80101u

static int failures;
static int updating;
static int script_result;
static uint32_t taken_address;
static int router_answers = 1;
static int probes;
static char wifi_name[UI_TEXT];
static enum ui_address_outcome last_outcome;
static uint32_t last_address;
static int outcomes;
static int question_shown;
static uint32_t question_previous;
static struct ui_address_state shown_links[UI_ADDRESS_LINKS];

int updates_installing(void) { return updating; }
int boot_files_install_dhcp_script(void) { return script_result; }
int disk_flush(const char *path) { (void)path; return 0; }
void network_copy(struct ui_network *network) {
  memset(network, 0, sizeof *network);
  snprintf(network->wifi_ssid, sizeof network->wifi_ssid, "%s", wifi_name);
}
enum arp_answer arp_probe(const char *interface, uint32_t sender, uint32_t target) {
  (void)interface;
  probes++;
  if (target == ROUTER) return sender && router_answers ? ARP_ANSWERED : ARP_NO_ANSWER;
  return target == taken_address ? ARP_ANSWERED : ARP_NO_ANSWER;
}
void ui_set_addresses(const struct ui_address_state *states) {
  memcpy(shown_links, states, sizeof shown_links);
}
void ui_address_outcome(enum ui_address_link link, enum ui_address_outcome outcome,
  uint32_t address) {
  (void)link;
  last_outcome = outcome;
  last_address = address;
  outcomes++;
}
void ui_address_confirm_show(enum ui_address_link link, uint32_t address, uint32_t previous,
  int seconds) {
  (void)link;
  (void)address;
  question_shown = seconds;
  question_previous = previous;
}
void ui_resolution_confirm_hide(void) { question_shown = 0; }

static FILE *open_in_root(const char *path, const char *mode) {
  char full[PATH_TEXT * 2];
  if (path[0] == '/') return fopen(path, mode);
  snprintf(full, sizeof full, "%s/%s", root, path);
  return fopen(full, mode);
}

static void expect(int condition, const char *name) {
  if (condition) return;
  printf("FAIL fixed address: %s\n", name);
  failures++;
}

static void run(const char *command) {
  if (system(command)) expect(0, command);
}

static void write_file(const char *name, const char *text) {
  char path[256];
  snprintf(path, sizeof path, "%s/%s", root, name);
  FILE *file = fopen(path, "w");
  if (!file) return;
  fputs(text, file);
  fclose(file);
}

static void set_path(const char *name, const char *file) {
  char path[256];
  snprintf(path, sizeof path, "%s/%s", root, file);
  setenv(name, path, 1);
}

static void lease(const char *interface, const char *ip, const char *router) {
  char command[512];
  snprintf(command, sizeof command, "interface=%s ip=%s mask=24 router=%s dns=9.9.9.9 domain= "
    "sh boot-hook/udhcpc.script bound", interface, ip, router);
  run(command);
}

static void set_up(void) {
  char command[256];
  snprintf(root, sizeof root, "/tmp/fixed-address-test-XXXXXX");
  if (!mkdtemp(root)) exit(1);
  snprintf(command, sizeof command, "mkdir -p %s/bin %s/state", root, root);
  run(command);
  write_file("bin/ip", "#!/bin/sh\necho \"$*\" >> \"$IP_CALLS\"\n");
  snprintf(command, sizeof command, "chmod +x %s/bin/ip", root);
  run(command);
  char path[PATH_TEXT * 2];
  snprintf(path, sizeof path, "%s/bin:/usr/bin:/bin:/usr/sbin:/sbin", root);
  setenv("PATH", path, 1);
  snprintf(conf_path, sizeof conf_path, "%s/fixed.conf", root);
  snprintf(trial_folder, sizeof trial_folder, "%s/trial", root);
  snprintf(taken_folder, sizeof taken_folder, "%s/taken", root);
  set_path("IP_CALLS", "ip.calls");
  set_path("FREETVBOX_DHCP_ROOT", "state");
  set_path("FREETVBOX_RESOLV", "resolv.conf");
  set_path("FREETVBOX_ALPINE_RESOLV", "none/resolv.conf");
  set_path("FREETVBOX_LAN_ADDRESS", "lan-address");
  set_path("FREETVBOX_ETH0_CARRIER", "carrier");
  set_path("FREETVBOX_DHCP_LOG", "dhcp.log");
  set_path("FREETVBOX_FIXED_CONF", "fixed.conf");
  set_path("FREETVBOX_FIXED_TRIAL", "trial");
  set_path("FREETVBOX_FIXED_TAKEN", "taken");
  write_file("carrier", "1\n");
  memset(fixed, 0, sizeof fixed);
  memset(watched, 0, sizeof watched);
  memset(&trial, 0, sizeof trial);
  taken_address = 0;
  router_answers = 1;
  updating = script_result = probes = 0;
  wifi_name[0] = 0;
  lease("eth0", "192.168.1.41", "192.168.1.1");
}

static void turn(void) {
  work_once();
  fixed_address_poll();
}

static int saved(const char *text) {
  char now[256] = "";
  FILE *file = fopen(conf_path, "r");
  if (!file) return !text[0];
  now[fread(now, 1, sizeof now - 1, file)] = 0;
  fclose(file);
  return !strcmp(now, text);
}

static uint32_t ethernet(void) {
  read_links();
  return links[UI_ADDRESS_ETHERNET].current;
}

static void start_trial(uint32_t address) {
  fixed_address_try(UI_ADDRESS_ETHERNET, address);
  turn();
  turn();
}

static void test_keep(void) {
  set_up();
  turn();
  expect(shown_links[UI_ADDRESS_ETHERNET].current == HOME_LEASE, "shows the lease");
  start_trial(WANTED);
  expect(ethernet() == WANTED && question_shown == 30, "the trial uses the address and asks");
  expect(question_previous == HOME_LEASE, "the question names the old address");
  expect(saved(""), "nothing is saved during the trial");
  now_ms += 1200;
  turn();
  expect(question_shown == 29, "the countdown counts");
  fixed_address_answer(1);
  question_shown = 0;
  now_ms += 1000;
  fixed_address_poll();
  expect(!question_shown, "an answered question does not come back");
  turn();
  expect(saved("eth0=192.168.1.60\nwlan0=\n") && ethernet() == WANTED, "Keep saves");
  expect(last_outcome == UI_ADDRESS_KEPT && !question_shown, "Keep closes the question");
  now_ms += FIXED_ADDRESS_TRIAL_MS * 2;
  turn();
  expect(ethernet() == WANTED, "a kept address stays after the countdown");
}

static void test_revert_and_timeout(void) {
  set_up();
  start_trial(WANTED);
  fixed_address_answer(0);
  turn();
  expect(ethernet() == HOME_LEASE && last_outcome == UI_ADDRESS_RETURNED &&
    last_address == HOME_LEASE, "Revert returns to the lease");
  start_trial(WANTED);
  expect(ethernet() == WANTED && question_shown == 30, "a second trial asks again");
  now_ms += FIXED_ADDRESS_TRIAL_MS - 1;
  turn();
  expect(ethernet() == WANTED, "one millisecond is left");
  now_ms += 1;
  turn();
  expect(ethernet() == HOME_LEASE && saved(""), "no answer returns to the lease");
}

static void test_trial_from_a_fixed_address(void) {
  set_up();
  start_trial(WANTED);
  fixed_address_answer(1);
  turn();
  start_trial(OTHER_WANTED);
  expect(question_previous == WANTED, "the question names the old fixed address");
  fixed_address_answer(0);
  turn();
  expect(ethernet() == WANTED && saved("eth0=192.168.1.60\nwlan0=\n"), "the old one comes back");
  fixed_address_use_automatic(UI_ADDRESS_ETHERNET);
  turn();
  expect(ethernet() == HOME_LEASE && last_outcome == UI_ADDRESS_NOW_AUTOMATIC, "Automatic");
  expect(saved("eth0=\nwlan0=\n"), "Automatic is saved");
}

static void expect_refused(uint32_t address, enum ui_address_outcome outcome, const char *name) {
  const int before = outcomes;
  start_trial(address);
  expect(outcomes == before + 1 && last_outcome == outcome && ethernet() == HOME_LEASE &&
    !trial.active && saved(""), name);
}

static void test_checks_before_the_trial(void) {
  set_up();
  taken_address = WANTED;
  expect_refused(WANTED, UI_ADDRESS_IN_USE, "an address of another device");
  taken_address = 0;
  router_answers = 0;
  expect_refused(WANTED, UI_ADDRESS_NO_ROUTER, "no router");
  router_answers = 1;
  updating = 1;
  expect_refused(WANTED, UI_ADDRESS_WAIT_FOR_UPDATE, "an update");
  updating = 0;
  script_result = -1;
  expect_refused(WANTED, UI_ADDRESS_NOT_SAVED, "a DHCP script that can't be replaced");
  script_result = 0;
  expect_refused(0xc0a8023cu, UI_ADDRESS_NO_ROUTER, "another network");
  snprintf(wifi_name, sizeof wifi_name, "Home");
  lease("wlan0", "192.168.1.60", "192.168.1.1");
  expect_refused(WANTED, UI_ADDRESS_IN_USE, "the address of the Wi-Fi");
}

static void test_failed_save_returns(void) {
  set_up();
  start_trial(WANTED);
  snprintf(conf_path, sizeof conf_path, "%s/missing/fixed.conf", root);
  fixed_address_answer(1);
  turn();
  expect(ethernet() == HOME_LEASE && last_outcome == UI_ADDRESS_NOT_SAVED, "a failed save");
}

static void test_current_address_needs_no_trial(void) {
  set_up();
  start_trial(HOME_LEASE);
  expect(!trial.active && last_outcome == UI_ADDRESS_KEPT &&
    saved("eth0=192.168.1.41\nwlan0=\n"), "the address in use is kept at once");
}

static void test_taken_later(void) {
  set_up();
  write_file("fixed.conf", "eth0=192.168.1.60\nwlan0=\n");
  load_fixed();
  lease("eth0", "192.168.1.41", "192.168.1.1");
  taken_address = WANTED;
  turn();
  turn();
  expect(ethernet() == HOME_LEASE &&
    shown_links[UI_ADDRESS_ETHERNET].choice == UI_ADDRESS_TAKEN, "a device took the address");
  const int before = probes;
  turn();
  turn();
  expect(probes == before, "no probe while nothing changes");
  write_file("carrier", "0\n");
  turn();
  expect(!shown_links[UI_ADDRESS_ETHERNET].current, "cable out");
  taken_address = 0;
  write_file("carrier", "1\n");
  lease("eth0", "192.168.1.41", "192.168.1.1");
  turn();
  expect(ethernet() == WANTED, "the next connection tries it again");
  const int checked = probes;
  turn();
  turn();
  expect(probes == checked, "an address in use is checked once for each connection");
}

static void test_another_network(void) {
  set_up();
  write_file("fixed.conf", "eth0=192.168.1.60\nwlan0=\n");
  load_fixed();
  lease("eth0", "10.0.0.41", "10.0.0.1");
  turn();
  expect(shown_links[UI_ADDRESS_ETHERNET].choice == UI_ADDRESS_OUTSIDE &&
    ethernet() == 0x0a000029u, "another network uses the lease");
}

static void test_restart_ends_a_trial(void) {
  set_up();
  start_trial(WANTED);
  trial.active = 0;
  for (int link = 0; link < UI_ADDRESS_LINKS; link++) {
    if (!remove_mark(FIXED_ADDRESS_TRIAL, link)) reapply(link);
  }
  expect(ethernet() == HOME_LEASE, "a restart of freetvboxd ends the trial");
}

static void test_forget_and_json(void) {
  set_up();
  start_trial(WANTED);
  fixed_address_answer(1);
  turn();
  turn();
  cJSON *network = cJSON_CreateObject();
  fixed_address_add_json(network);
  char *text = cJSON_PrintUnformatted(network);
  expect(!strcmp(text, "{\"ethernet\":{\"address\":\"192.168.1.60\",\"fixed\":\"192.168.1.60\","
    "\"uses_fixed\":true}}"), text);
  free(text);
  cJSON_Delete(network);
  fixed_address_forget();
  expect(access(conf_path, F_OK) != 0, "a reset forgets the address");
}

int main(void) {
  test_keep();
  test_revert_and_timeout();
  test_trial_from_a_fixed_address();
  test_checks_before_the_trial();
  test_failed_save_returns();
  test_current_address_needs_no_trial();
  test_taken_later();
  test_another_network();
  test_restart_ends_a_trial();
  test_forget_and_json();
  if (failures) return 1;
  printf("fixed_address_test: all passed\n");
  return 0;
}
