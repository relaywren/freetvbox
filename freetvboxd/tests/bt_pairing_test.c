#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define execv fake_execv
static int fake_execv(const char *path, char *const arguments[]);
#include "bt_bond.h"
static int watched_bond_write(const char *path, const struct bt_bond *bond);
#define bt_bond_write watched_bond_write
#include "../bt_service.c"

int bsa_sizes_fit(enum bsa_part part) { return part >= BSA_PART_CORE; }
#undef bt_bond_write
#undef execv
#include "fake_bsa.h"

static int failures;
static int restarts;
static char after_restart_text[16];
static const char *command_during_save;
static int expire_during_save;
static int save_fails;
static char *arguments[] = {"/box/freetvbox-bt", NULL};
static const uint8_t first_remote[BT_ADDRESS_BYTES] = {0xbc, 0x6d, 0x05, 0x2e, 0xdd, 0x52};
static const uint8_t second_remote[BT_ADDRESS_BYTES] = {0xbc, 0x6d, 0x05, 0x2e, 0xdd, 0x53};
static const uint8_t *remote = first_remote;
static const uint8_t pad_address[BT_ADDRESS_BYTES] = {1, 2, 3, 4, 5, 6};

static void test_pair_forget_pair(void);
static void test_pair_twice_without_forget(void);
static void test_pair_after_restored_bond(void);
static void test_late_open_after_cancel(void);
static void test_cancel_while_reading(void);
static void test_close_reaches_the_slot(void);
static void test_stuck_slot_is_cleared(void);
static void test_restart_once(void);
static void test_no_restart_with_a_pad(void);
static void test_timeout_restarts_at_next_pair(void);
static void test_connect_at_first_sight(void);
static void test_wait_for_the_name(void);
static void test_seen_at_the_end_is_not_lost(void);
static void test_result_when_seen(void);
static void test_ble_pad_twice(void);
static void test_new_remote_in_place_of_the_old(void);
static void test_messages_to_the_page(void);
static void test_command_during_save(void);
static void test_failed_save(void);
static void test_cancel_during_add(void);
static void test_old_bond_is_cured(void);
static void test_cure_waits(void);
static void test_old_link_and_held_key(void);
static void test_second_pair_keeps_the_cure(void);
static void test_old_remote_keeps_the_suspicion(void);
static void test_old_key_after_forget(void);
static void test_failed_open_is_tried_again(void);
static void test_failed_opens_end(void);
static void test_paired_remote_without_its_key(void);
static int pair_as_the_box_does(void);
static void hold_key(void);
static void cancel_now(void);
static int page_shows(int page, const char *fields);
static void begin(void);
static void pair_pad(void);
static void pair_low_energy_pad(void);
static void test_pad_key_after_forget(void);
static void see(const char *name, int limited);
static void scan_ends(void);
static void find_remote(void);
static uint8_t pair_remote(void);
static void read_descriptor(uint8_t handle);
static void send_keys(const uint8_t *address);
static int result_is(const char *result);
static void expect(int condition, const char *test, const char *what);

int main(void) {
  program_arguments = arguments;
  test_pair_forget_pair();
  test_pair_twice_without_forget();
  test_pair_after_restored_bond();
  test_late_open_after_cancel();
  test_cancel_while_reading();
  test_close_reaches_the_slot();
  test_stuck_slot_is_cleared();
  test_restart_once();
  test_no_restart_with_a_pad();
  test_timeout_restarts_at_next_pair();
  test_connect_at_first_sight();
  test_wait_for_the_name();
  test_seen_at_the_end_is_not_lost();
  test_result_when_seen();
  test_ble_pad_twice();
  test_new_remote_in_place_of_the_old();
  test_messages_to_the_page();
  test_command_during_save();
  test_failed_save();
  test_cancel_during_add();
  test_old_bond_is_cured();
  test_cure_waits();
  test_old_link_and_held_key();
  test_second_pair_keeps_the_cure();
  test_old_remote_keeps_the_suspicion();
  test_old_key_after_forget();
  test_failed_open_is_tried_again();
  test_failed_opens_end();
  test_paired_remote_without_its_key();
  test_pad_key_after_forget();
  if (failures) {
    printf("bt_pairing_test: %d failure%s\n", failures, failures == 1 ? "" : "s");
    return 1;
  }
  printf("bt_pairing_test: all passed\n");
  return 0;
}

static void test_pair_forget_pair(void) {
  const char *test = "pair, forget, pair";
  begin();
  for (int round = 0; round < 3; round++) {
    const int opens = fake.opens;
    const uint8_t handle = pair_remote();
    expect(bt.paired && result_is("paired"), test, "each round pairs");
    expect(fake.opens == opens + 1, test, "the first open is accepted");
    fake_link_closes(handle);
    handle_command("forget");
    expect(!bt.paired && !fake_slot_of_address(remote), test, "Forget removes the device");
  }
  expect(restarts == 0, test, "no restart is needed");
}

static void test_pair_twice_without_forget(void) {
  const char *test = "pair twice";
  begin();
  for (int round = 0; round < 3; round++) {
    const int opens = fake.opens;
    const uint8_t handle = pair_remote();
    expect(result_is("paired") && fake.opens == opens + 1, test, "each round pairs at once");
    fake_link_closes(handle);
  }
}

static void test_pair_after_restored_bond(void) {
  const char *test = "restored bond";
  begin();
  pair_remote();
  memset(&fake, 0, sizeof fake);
  bt.connected = 0;
  restore_bond();
  pair_remote();
  expect(result_is("paired") && fake.opens == 1, test, "pairs again after a start");
}

static void test_late_open_after_cancel(void) {
  const char *test = "late open";
  begin();
  find_remote();
  handle_command("cancel");
  fake_link_opens(remote);
  expect(!fake_slot_of_address(remote), test, "a link nobody waits for is removed");
  expect(!bt.connected, test, "it does not count as connected");
  pair_remote();
  expect(result_is("paired") && fake.opens == 2, test, "the next pairing works");
}

static void test_cancel_while_reading(void) {
  const char *test = "cancel while reading";
  begin();
  find_remote();
  send_keys(remote);
  fake_link_opens(remote);
  expect(bt.phase == PAIR_READING, test, "HID is open");
  handle_command("cancel");
  expect(!fake_slot_of_address(remote) && !bt.connected, test, "the open device is removed");
  pair_remote();
  expect(result_is("paired") && fake.opens == 2, test, "the next pairing works");
}

static void test_close_reaches_the_slot(void) {
  const char *test = "close";
  begin();
  const uint8_t handle = pair_remote();
  fake_link_closes(handle);
  const struct fake_slot *slot = fake_slot_of_address(remote);
  expect(slot && slot->handle == handle && !slot->open, test, "the slot of the remote closes");
}

static void test_stuck_slot_is_cleared(void) {
  const char *test = "stuck slot";
  begin();
  fake_new_slot(remote, 0)->open = 1;
  pair_remote();
  expect(result_is("paired") && fake.opens == 2, test, "a refused open is cured and tried again");
  expect(restarts == 0, test, "with no restart");
}

static void test_restart_once(void) {
  const char *test = "restart";
  begin();
  fake.open_always = FAKE_ALREADY_OPEN;
  find_remote();
  expect(restarts == 1, test, "a refusal that stays starts the stack again");
  begin();
  setenv(AFTER_RESTART_VARIABLE, PAIR_AFTER_RESTART, 1);
  expect(!strcmp(take_after_restart(), PAIR_AFTER_RESTART) && !getenv(AFTER_RESTART_VARIABLE), test,
    "the new start pairs once");
  bt.stack_restarted = 1;
  fake.open_always = FAKE_ALREADY_OPEN;
  start_pairing();
  see("FTV", 1);
  run_pairing(monotonic_ms());
  scan_ends();
  run_pairing(monotonic_ms());
  expect(restarts == 0 && result_is("failed"), test, "a second refusal ends as failed");
  handle_command("pair");
  expect(restarts == 1, test, "the next Pair may start the stack again");
}

static void test_no_restart_with_a_pad(void) {
  const char *test = "pad connected";
  begin();
  pair_remote();
  handle_command("forget");
  pair_pad();
  fake_link_opens(pad_address);
  expect(bt_pad_is_open(), test, "the pad is open");
  fake.open_always = FAKE_ALREADY_OPEN;
  find_remote();
  expect(restarts == 0 && result_is("failed"), test, "the stack stays up");
  expect(bt_pad_is_open() && fake_slot_of_address(pad_address), test, "the pad stays connected");
  fake_link_closes(fake_slot_of_address(pad_address)->handle);
  handle_command("pair");
  expect(restarts == 1, test, "the next Pair with no pad starts the stack again");
  handle_command("cancel");
  bt_pad_command("pad-forget", 1, 0);
}

static void test_timeout_restarts_at_next_pair(void) {
  const char *test = "connect timeout";
  begin();
  find_remote();
  run_pairing(bt.deadline);
  expect(result_is("failed") && restarts == 0, test, "a connection with no answer fails");
  handle_command("pair");
  expect(restarts == 1, test, "the next Pair starts the stack again");
}

static void test_connect_at_first_sight(void) {
  const char *test = "first sight";
  begin();
  handle_command("pair");
  run_pairing(monotonic_ms());
  expect(fake.update == REPORT_EVERY_RESULT, test, "the scan reports each result at once");
  see("FTV", 1);
  run_pairing(monotonic_ms());
  expect(fake.aborts == 1 && fake.opens == 0, test, "the scan stops before the open");
  scan_ends();
  run_pairing(monotonic_ms());
  expect(fake.opens == 1 && bt.phase == PAIR_CONNECTING, test, "then the remote connects");
  begin();
  handle_command("pair");
  see("FTV", 1);
  const long long now = monotonic_ms();
  run_pairing(now);
  run_pairing(now + SCAN_STOP_MS);
  run_pairing(now + SCAN_STOP_MS);
  expect(fake.opens == 1 && fake.aborts == 1, test, "a scan end that never comes is not awaited");
}

static void test_wait_for_the_name(void) {
  const char *test = "name";
  begin();
  handle_command("pair");
  see("", 1);
  run_pairing(monotonic_ms());
  expect(fake.aborts == 0, test, "a remote with no name yet waits a moment");
  see("FTV", 0);
  run_pairing(monotonic_ms());
  scan_ends();
  run_pairing(monotonic_ms());
  expect(!strcmp(bt.pending.name, "FTV"), test, "the name of the second result is kept");
  begin();
  handle_command("pair");
  see("", 1);
  run_pairing(monotonic_ms() + NAME_WAIT_MS);
  scan_ends();
  run_pairing(monotonic_ms());
  expect(!strcmp(bt.pending.name, "Bluetooth remote"), test, "no name does not stop the pairing");
}

static void test_seen_at_the_end_is_not_lost(void) {
  const char *test = "seen at the end";
  begin();
  handle_command("pair");
  see("FTV", 0);
  run_pairing(bt.deadline);
  scan_ends();
  run_pairing(bt.deadline);
  expect(bt.phase == PAIR_CONNECTING, test, "a remote seen before the end still connects");
}

static void test_result_when_seen(void) {
  const char *test = "results";
  begin();
  handle_command("pair");
  run_pairing(bt.deadline);
  expect(result_is("not_found"), test, "nothing seen is not_found");
  begin();
  find_remote();
  run_pairing(bt.deadline);
  expect(result_is("failed"), test, "seen but not connected is failed");
}

static void test_ble_pad_twice(void) {
  const char *test = "BLE pad";
  begin();
  pair_remote();
  for (int round = 0; round < 2; round++) {
    const int opens = fake.opens;
    pair_pad();
    expect(fake.opens == opens + 1, test, "the first open is accepted");
    const uint8_t handle = fake_link_opens(pad_address);
    read_descriptor(handle);
    fake_link_closes(handle);
    bt_pad_command("pad-forget", 1, 0);
    expect(!fake_slot_of_address(pad_address), test, "Forget removes the pad");
    expect(fake_slot_of_address(remote) != NULL, test, "and leaves the remote");
  }
}

static void test_new_remote_in_place_of_the_old(void) {
  const char *test = "new remote";
  begin();
  fake_link_closes(pair_remote());
  remote = second_remote;
  find_remote();
  run_pairing(bt.deadline);
  expect(result_is("failed") && bt.paired && same_address(bt.bond.address, first_remote), test,
    "a new remote that fails leaves the old one paired");
  bt.stack_suspect = 0;
  for (int round = 0; round < 4; round++) {
    remote = round % 2 ? first_remote : second_remote;
    const uint8_t *old = round % 2 ? second_remote : first_remote;
    const uint8_t handle = pair_remote();
    expect(result_is("paired") && same_address(bt.bond.address, remote), test, "takes its place");
    expect(!fake_slot_of_address(old), test, "the old one is removed");
    fake_link_closes(handle);
  }
  expect(fake.opens == 6 && restarts == 0, test, "each open is accepted at once");
  remote = first_remote;
}

static void test_messages_to_the_page(void) {
  const char *test = "messages";
  begin();
  char path[PATH_BYTES];
  run_path(path, BT_UI_SOCKET);
  const int page = bind_socket(path);
  expect(page >= 0, test, "the socket opens");
  if (page < 0) return;
  fcntl(page, F_SETFL, O_NONBLOCK);
  handle_command("pair");
  expect(page_shows(page, "pairing=1 connecting=0 result=none"), test, "searching");
  see("FTV", 1);
  run_pairing(monotonic_ms());
  scan_ends();
  run_pairing(monotonic_ms());
  expect(bt.changed, test, "a found remote is news");
  send_state();
  expect(page_shows(page, "pairing=1 connecting=1 result=none"), test, "connecting");
  run_pairing(bt.deadline);
  send_state();
  expect(page_shows(page, "pairing=0 connecting=0 result=failed"), test, "failed");
  close(page);
  unlink(path);
}

static void test_command_during_save(void) {
  const char *test = "command during the save";
  begin();
  command_during_save = "cancel";
  pair_remote();
  expect(result_is("paired") && bt.paired && fake_slot_of_address(remote), test,
    "Cancel leaves a remote that works");
  begin();
  expire_during_save = 1;
  pair_remote();
  expect(result_is("paired") && fake_slot_of_address(remote), test,
    "the timeout leaves a remote that works");
  begin();
  command_during_save = "forget";
  pair_remote();
  run_forget();
  char path[PATH_BYTES];
  data_path(path, BOND_FILE);
  expect(!bt.paired && !fake_slot_of_address(remote) && access(path, F_OK), test,
    "Forget removes the remote after the save");
  run_forget();
  pair_remote();
  run_forget();
  expect(bt.paired, test, "Forget acts once");
}

static void test_failed_save(void) {
  const char *test = "failed save";
  begin();
  save_fails = 1;
  pair_remote();
  expect(result_is("failed") && !bt.paired && !fake_slot_of_address(remote), test,
    "ends as failed with nothing left");
}

static void test_cancel_during_add(void) {
  const char *test = "cancel during the add";
  begin();
  find_remote();
  send_keys(remote);
  fake.during_add = cancel_now;
  fake_link_opens(remote);
  expect(bt.phase == PAIR_IDLE && !fake_slot_of_address(remote), test, "no row is left");
}

static void test_old_bond_is_cured(void) {
  const char *test = "old bond";
  begin();
  fake_link_closes(pair_remote());
  find_remote();
  handle_command("cancel");
  expect(!fake_device_of_address(remote)->background, test, "nothing listens for it");
  const long long now = monotonic_ms();
  run_cure(now);
  expect(restarts == 0, test, "the cure waits a moment");
  run_cure(now + CURE_DELAY_MS + 1);
  expect(restarts == 1 && !strcmp(after_restart_text, "none"), test, "the stack starts again");
  run_cure(now + 2 * CURE_DELAY_MS);
  expect(restarts == 1, test, "once");
  memset(&fake, 0, sizeof fake);
  restore_bond();
  expect(fake_device_of_address(remote)->background, test, "then the box listens for it");
  begin();
  fake_link_closes(pair_remote());
  find_remote();
  run_pairing(bt.deadline);
  run_cure(monotonic_ms() + CURE_DELAY_MS + 1);
  expect(restarts == 1 && !strcmp(after_restart_text, "failed"), test, "the page keeps its result");
  setenv(AFTER_RESTART_VARIABLE, "failed", 1);
  expect(!strcmp(take_after_restart(), "failed"), test, "the new start reads the result");
}

static void test_cure_waits(void) {
  const char *test = "cure";
  begin();
  fake_link_closes(pair_remote());
  pair_pad();
  const uint8_t pad_handle = fake_link_opens(pad_address);
  find_remote();
  handle_command("cancel");
  const long long later = monotonic_ms() + CURE_DELAY_MS + 1;
  run_cure(later);
  expect(restarts == 0, test, "never with a pad connected");
  fake_link_closes(pad_handle);
  run_cure(later);
  expect(restarts == 1, test, "it follows when the pad is gone");
  bt_pad_command("pad-forget", 1, 0);
  begin();
  fake_link_closes(pair_remote());
  find_remote();
  handle_command("cancel");
  fake_link_opens(remote);
  run_cure(later + CURE_DELAY_MS);
  expect(restarts == 0 && bt.connected, test, "none when the old remote connects");
  begin();
  find_remote();
  handle_command("cancel");
  run_cure(later + CURE_DELAY_MS);
  expect(restarts == 0, test, "none with no old bond");
}

static void test_old_link_and_held_key(void) {
  const char *test = "old link";
  begin();
  const uint8_t old_handle = pair_remote();
  remote = second_remote;
  find_remote();
  send_keys(remote);
  fake_link_opens(remote);
  hold_key();
  handle_command("cancel");
  expect(bt.connected && bt.handle == old_handle, test, "the old remote stays connected");
  expect(bt.held == UI_KEY_NONE, test, "Cancel lets go of a held key");
  find_remote();
  send_keys(remote);
  fake_link_opens(remote);
  fake_link_closes(old_handle);
  handle_command("cancel");
  expect(!bt.connected, test, "an old remote that went away is not connected");
  remote = first_remote;
  begin();
  pair_remote();
  hold_key();
  handle_command("forget");
  expect(bt.held == UI_KEY_NONE, test, "Forget lets go of a held key");
}

static void test_second_pair_keeps_the_cure(void) {
  const char *test = "second Pair";
  begin();
  fake_link_closes(pair_remote());
  find_remote();
  handle_command("cancel");
  pair_pad();
  const uint8_t pad_handle = fake_link_opens(pad_address);
  handle_command("pair");
  handle_command("cancel");
  fake_link_closes(pad_handle);
  run_cure(monotonic_ms() + CURE_DELAY_MS + 1);
  expect(restarts == 1, test, "a search that ends early leaves the cure due");
  bt_pad_command("pad-forget", 1, 0);
  begin();
  fake_link_closes(pair_remote());
  find_remote();
  handle_command("cancel");
  bt.stack_suspect = 0;
  remote = second_remote;
  fake_link_closes(pair_remote());
  remote = first_remote;
  run_cure(monotonic_ms() + CURE_DELAY_MS + 1);
  expect(result_is("paired") && restarts == 0, test, "a pairing that works needs no cure");
}

static void test_old_remote_keeps_the_suspicion(void) {
  const char *test = "suspicion";
  begin();
  fake_link_closes(pair_remote());
  remote = second_remote;
  find_remote();
  run_pairing(bt.deadline);
  remote = first_remote;
  fake_link_closes(fake_link_opens(remote));
  expect(restarts == 0, test, "no restart by itself");
  handle_command("pair");
  expect(restarts == 1, test, "the next Pair starts the stack again when the old remote connects");
}

static void test_old_key_after_forget(void) {
  const char *test = "old key";
  begin();
  for (int round = 0; round < 3; round++) {
    const int opens = fake.opens;
    expect(pair_as_the_box_does(), test, "the first open after Forget finds no old key");
    expect(result_is("paired") && fake.opens == opens + 1, test, "each round pairs at once");
    struct fake_key *key = fake_key_of(remote);
    key->kept = key->linked = 1;
    handle_command("forget");
    expect(key->kept, test, "a key can't go while its link is up");
    key->linked = 0;
  }
}

static int pair_as_the_box_does(void) {
  find_remote();
  struct fake_key *key = fake_key_of(remote);
  const int clean = !key->kept;
  if (!clean) {
    fake_link_fails(remote, HID_SECURITY_FAILED);
    key->kept = 0;
    run_pairing(monotonic_ms() + PAIR_RETRY_MS);
  }
  if (bt.phase != PAIR_CONNECTING) return 0;
  send_keys(remote);
  read_descriptor(fake_link_opens(remote));
  return clean;
}

static void test_failed_open_is_tried_again(void) {
  const char *test = "failed open";
  begin();
  find_remote();
  const long long now = monotonic_ms();
  fake_link_fails(remote, HID_SECURITY_FAILED);
  expect(bt.phase == PAIR_CONNECTING && pairing_connects(), test, "the page keeps connecting");
  run_pairing(now);
  expect(fake.opens == 1, test, "the link gets time to go down");
  run_pairing(now + PAIR_RETRY_MS + 50);
  expect(fake.opens == 2, test, "then the box tries again");
  run_pairing(now + PAIR_RETRY_MS + 100);
  expect(fake.opens == 2, test, "once");
  send_keys(remote);
  read_descriptor(fake_link_opens(remote));
  expect(result_is("paired"), test, "and pairs");
  begin();
  find_remote();
  fake_link_fails(remote, HID_SECURITY_FAILED);
  handle_command("cancel");
  run_pairing(monotonic_ms() + PAIR_RETRY_MS + 50);
  expect(fake.opens == 1 && result_is("none"), test, "Cancel ends the tries");
}

static void test_failed_opens_end(void) {
  const char *test = "failed opens";
  begin();
  find_remote();
  for (int i = 0; i < 10 && bt.phase == PAIR_CONNECTING; i++) {
    fake_link_fails(remote, HID_SECURITY_FAILED);
    run_pairing(monotonic_ms() + PAIR_RETRY_MS + 50);
  }
  expect(fake.opens == PAIR_ATTEMPTS && result_is("failed"), test, "the tries have a limit");
  begin();
  find_remote();
  bt.deadline = monotonic_ms() + PAIR_ATTEMPT_MS - 1000;
  fake_link_fails(remote, HID_SECURITY_FAILED);
  expect(fake.opens == 1 && result_is("failed"), test, "no try starts too late to finish");
}

static void test_paired_remote_without_its_key(void) {
  const char *test = "paired remote without its key";
  begin();
  fake_link_closes(pair_remote());
  handle_command("pair");
  run_pairing(monotonic_ms());
  fake_link_fails(remote, HID_SECURITY_FAILED);
  const long long later = monotonic_ms() + PAIR_RETRY_MS + 50;
  const int aborts = fake.aborts;
  run_pairing(later);
  expect(!fake_slot_of_address(remote), test, "the old bond leaves the stack");
  expect(bt.phase == PAIR_SEARCHING && bt.scanning && fake.aborts == aborts, test,
    "the search goes on");
  const int opens = fake.opens;
  see("FTV", 1);
  run_pairing(later);
  scan_ends();
  run_pairing(later);
  send_keys(remote);
  read_descriptor(fake_link_opens(remote));
  expect(result_is("paired") && fake.opens == opens + 1, test, "its advert pairs it");
  fake_link_closes(fake_device_of_address(remote)->handle);
  handle_command("pair");
  fake_link_fails(remote, HID_SECURITY_FAILED);
  run_pairing(later);
  run_pairing(bt.deadline);
  expect(result_is("not_found") && bt.paired, test, "with no advert the search ends as usual");
  expect(fake_slot_of_address(remote) && fake_device_of_address(remote)->background, test,
    "and the old bond is back");
  run_cure(monotonic_ms());
  expect(restarts == 0, test, "the restart waits a moment");
  run_cure(monotonic_ms() + CURE_DELAY_MS + 1);
  expect(restarts == 1 && !strcmp(after_restart_text, "not_found"), test,
    "the stack starts again, so that the box listens for the old remote");
  run_cure(monotonic_ms() + 2 * CURE_DELAY_MS);
  expect(restarts == 1, test, "once");
  handle_command("pair");
  fake_link_fails(remote, HID_SECURITY_FAILED);
  run_pairing(later);
  remote = second_remote;
  see("FTV", 1);
  run_pairing(later);
  scan_ends();
  run_pairing(later);
  run_pairing(bt.deadline);
  remote = first_remote;
  expect(result_is("failed") && fake_slot_of_address(remote), test,
    "a new remote that fails also leaves the old bond");
  begin();
  fake_link_closes(pair_remote());
  fake_link_fails(remote, HID_SECURITY_FAILED);
  run_pairing(later);
  expect(bt.phase == PAIR_IDLE && fake_slot_of_address(remote), test, "with no Pair nothing goes");
}

static void test_pad_key_after_forget(void) {
  const char *test = "key of a pad";
  begin();
  pair_low_energy_pad();
  read_descriptor(fake_link_opens(pad_address));
  struct fake_key *key = fake_key_of(pad_address);
  key->kept = key->linked = 1;
  bt_pad_command("pad-forget", 1, 0);
  expect(key->kept, test, "a key can't go while its link is up");
  key->linked = 0;
  pair_low_energy_pad();
  expect(!key->kept, test, "the next pairing finds no old key");
  handle_command("cancel");
  bt_pad_command("pad-cancel", 1, 0);
}

static void pair_low_energy_pad(void) {
  struct bsa_disc_new found;
  memset(&found, 0, sizeof found);
  memcpy(found.bd_addr, pad_address, sizeof pad_address);
  found.device_type = BT_DEVICE_TYPE_BLE;
  bt_pad_command("pad-search", 1, 0);
  fake.scan_callback(BSA_DISC_NEW_EVT, &found);
  pair_pad();
}

static void pair_pad(void) {
  fake_key_of(pad_address)->heard = 1;
  bt_pad_command("pad-pair 01:02:03:04:05:06", 1, 0);
}

static void hold_key(void) {
  change_key(UI_KEY_DOWN, 1, 0);
  if (bt.held != UI_KEY_DOWN) expect(0, "held key", "Down repeats");
}

static void cancel_now(void) {
  handle_command("cancel");
}

static int watched_bond_write(const char *path, const struct bt_bond *bond) {
  const char *command = command_during_save;
  command_during_save = NULL;
  if (save_fails) return 1;
  const int status = bt_bond_write(path, bond);
  if (command) handle_command(command);
  if (expire_during_save) run_pairing(bt.deadline);
  return status;
}

static int page_shows(int page, const char *fields) {
  char message[BT_MESSAGE_BYTES] = "";
  char last[BT_MESSAGE_BYTES] = "";
  for (;;) {
    const ssize_t got = recv(page, message, sizeof message - 1, 0);
    if (got <= 0) return strstr(last, fields) != NULL;
    message[got] = 0;
    if (!strncmp(message, "state ", 6)) memcpy(last, message, sizeof last);
  }
}

static void begin(void) {
  memset(&fake, 0, sizeof fake);
  restarts = 0;
  command_during_save = NULL;
  expire_during_save = 0;
  save_fails = 0;
  snprintf(run_directory, sizeof run_directory, "build/tests");
  snprintf(data_directory, sizeof data_directory, "build/tests");
  const struct bt_pad_sinks sinks = {send_pad_key, send_pad_buttons, send_ui};
  bt_pad_init(run_directory, data_directory, remote_owns_link, &sinks);
  bt = (struct service){
    .lock = PTHREAD_MUTEX_INITIALIZER, .available = 1, .result = "none", .battery = -1,
    .held = UI_KEY_NONE,
  };
}

static void see(const char *name, int limited) {
  struct bsa_disc_new found;
  memset(&found, 0, sizeof found);
  fake_key_of(remote)->heard = 1;
  memcpy(found.bd_addr, remote, BT_ADDRESS_BYTES);
  found.device_type = BT_DEVICE_TYPE_BLE;
  found.rssi = -50;
  const uint8_t advert[] = {2, 0x01, limited ? 0x05 : 0x06, 3, 0x03, 0x12, 0x18};
  memcpy(found.eir_data, advert, sizeof advert);
  snprintf(found.name, sizeof found.name, "%s", name);
  discovery_event(BSA_DISC_NEW_EVT, &found);
}

static void scan_ends(void) {
  discovery_event(BSA_DISC_CMPL_EVT, NULL);
}

static void find_remote(void) {
  handle_command("pair");
  see("FTV", 1);
  run_pairing(monotonic_ms());
  scan_ends();
  run_pairing(monotonic_ms());
}

static uint8_t pair_remote(void) {
  find_remote();
  if (bt.phase != PAIR_CONNECTING) return FAKE_NO_HANDLE;
  send_keys(remote);
  const uint8_t handle = fake_link_opens(remote);
  read_descriptor(handle);
  return handle;
}

static void read_descriptor(uint8_t handle) {
  union bsa_hh_msg message;
  memset(&message, 0, sizeof message);
  message.dscpinfo.handle = handle;
  message.dscpinfo.dscpdata.length = 4;
  hid_event(BSA_HH_GET_DSCPINFO_EVT, &message);
}

static void send_keys(const uint8_t *address) {
  union bsa_sec_msg message;
  memset(&message, 0, sizeof message);
  memcpy(message.ble_key.bd_addr, address, BT_ADDRESS_BYTES);
  message.ble_key.key_type = BT_KEY_PENC;
  security_event(BSA_SEC_BLE_KEY_EVT, &message);
}

static int result_is(const char *result) {
  return bt.phase == PAIR_IDLE && !strcmp(bt.result, result);
}

static int fake_execv(const char *path, char *const given[]) {
  const char *after = getenv(AFTER_RESTART_VARIABLE);
  restarts += path == given[0] && after;
  snprintf(after_restart_text, sizeof after_restart_text, "%s", after ? after : "");
  errno = ENOENT;
  return -1;
}

static void expect(int condition, const char *test, const char *what) {
  if (condition) return;
  failures++;
  printf("bt_pairing_test: %s: %s\n", test, what);
}

void bt_audio_init(const char *run, const char *data) {
  (void)run;
  (void)data;
}

int bt_audio_is_command(const char *command) {
  return !strncmp(command, "audio-", 6);
}

void bt_audio_command(const char *command, int ready) {
  (void)command;
  (void)ready;
}

int bt_audio_owns_address(const uint8_t address[BT_ADDRESS_BYTES]) {
  return !address;
}

uint8_t UIPC_Open(uint8_t channel, bsa_report_fn *callback) {
  (void)channel;
  return callback != NULL;
}

void GKI_freebuf(void *buffer) {
  (void)buffer;
}
