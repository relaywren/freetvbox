#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "remote.h"

#define KEYS_PATH keys_path()
#define RESTART_WAIT_US 1100000
#define IDLE_WAIT_US (REMOTE_RELEARN_CANCEL_SECONDS * 1000000 + 100000)
#define FETCH_UP 0xc200
#define FETCH_DOWN 0xc400
#define FETCH_LEFT 0xc100
#define FETCH_RIGHT 0xc300
#define FETCH_OK 0x1004
#define FETCH_BACK 0xd500
#define FETCH_EXIT 0xcb00
#define BLUETOOTH_UP (REMOTE_KEY_TAG | UI_KEY_UP)
#define BLUETOOTH_EXIT (REMOTE_KEY_TAG | UI_KEY_EXIT)
#define TV_EXIT (REMOTE_TV_KEY_TAG | UI_KEY_EXIT)
#define OTHER_UP 0x1101
#define OTHER_OK 0x1105
#define OTHER_BACK 0x1106

static int failures;

static const char *keys_path(void) {
  static char path[64];
  if (!path[0]) snprintf(path, sizeof path, "build/tests/remote-keys-%d", (int)getpid());
  return path;
}

static void test_first_run_adopts_fetch_remote(void);
static void test_first_run_bluetooth_adopts_fetch_remote(void);
static void test_first_run_late_bluetooth_adopts_fetch_remote(void);
static void test_first_run_web_key_finishes(void);
static void test_relearn_exit_cancels_from_any_remote(void);
static void test_relearn_bluetooth_key_is_not_learned(void);
static void test_relearn_bluetooth_key_keeps_set_up_open(void);
static void test_relearn_learns_fetch_up(void);
static void test_relearn_skips_optional_steps(void);
static void test_relearn_cancel_keeps_old_buttons(void);
static void test_relearn_fetch_ok_skips_volume(void);
static void test_relearn_idle_volume_step_skips_and_saves(void);
static void test_relearn_idle_required_step_cancels(void);
static void test_text_key_learns(void);
static void test_key_names_inject_keys(void);
static void test_learned_key_name_pushes_learned_code(void);
static void test_held_keys_never_reach_set_up(void);
static uint32_t pushed_code(void);
static void start_relearning(void);
static void run_in_child(void (*test)(void));
static void learn_other_remote(const char *test);
static void expect(int condition, const char *test, const char *what);

static void test_other_remotes(void);
static void test_system_events_are_no_button(void);
static void test_system_events_are_skipped(void);
static int captures_button(void);
static void test_extra_codes_of_the_fetch_remote(void);
static void test_no_digits_in_the_log(void);
static void test_each_source_gives_the_same_key(void);
static void test_held_buttons_are_marked(void);

int main(void) {
  remove(KEYS_PATH);
  run_in_child(test_first_run_bluetooth_adopts_fetch_remote);
  run_in_child(test_first_run_late_bluetooth_adopts_fetch_remote);
  run_in_child(test_first_run_web_key_finishes);
  run_in_child(test_learned_key_name_pushes_learned_code);
  run_in_child(test_key_names_inject_keys);
  run_in_child(test_held_keys_never_reach_set_up);
  run_in_child(test_each_source_gives_the_same_key);
  run_in_child(test_held_buttons_are_marked);
  test_other_remotes();
  test_system_events_are_no_button();
  test_system_events_are_skipped();
  test_extra_codes_of_the_fetch_remote();
  test_no_digits_in_the_log();
  test_first_run_adopts_fetch_remote();
  test_relearn_learns_fetch_up();
  test_relearn_skips_optional_steps();
  test_relearn_cancel_keeps_old_buttons();
  test_relearn_fetch_ok_skips_volume();
  test_relearn_idle_volume_step_skips_and_saves();
  test_relearn_idle_required_step_cancels();
  test_text_key_learns();
  test_relearn_exit_cancels_from_any_remote();
  test_relearn_bluetooth_key_is_not_learned();
  test_relearn_bluetooth_key_keeps_set_up_open();
  remove(KEYS_PATH);
  if (failures) {
    printf("remote_test: %d failure%s\n", failures, failures == 1 ? "" : "s");
    return 1;
  }
  printf("remote_test: all passed\n");
  return 0;
}

static void test_first_run_adopts_fetch_remote(void) {
  const char *test = "first run adopts Fetch remote";
  expect(!remote_load(KEYS_PATH), test, "no keys file loads as unlearned");
  remote_learning_start();
  expect(remote_learning_wanted() == UI_KEY_UP, test, "first step wants Up");
  expect(remote_learn_code(FETCH_UP) == 1, test, "Fetch Up finishes learning");
  expect(!remote_learning(), test, "learning stops");
  expect(remote_translate(FETCH_BACK) == UI_KEY_BACK, test, "Fetch Back translates");
}

static void test_first_run_bluetooth_adopts_fetch_remote(void) {
  const char *test = "first run Bluetooth adopts Fetch remote";
  expect(!remote_load(KEYS_PATH), test, "no keys file loads as unlearned");
  remote_learning_start();
  expect(!remote_learning_cancels(BLUETOOTH_EXIT), test, "first run has no cancel");
  expect(remote_learn_code(BLUETOOTH_UP) == 1, test, "Bluetooth Up finishes learning");
  expect(!remote_learning(), test, "learning stops");
  expect(remote_translate(FETCH_UP) == UI_KEY_UP, test, "Fetch Up translates");
  remove(KEYS_PATH);
}

static int captures_no_button(void) {
  return 0;
}

static void test_first_run_web_key_finishes(void) {
  const char *test = "first run web key finishes";
  struct remote_signal signal = {0};
  expect(!remote_load(KEYS_PATH), test, "no keys file loads as unlearned");
  remote_learning_start();
  expect(remote_learning_wanted() == UI_KEY_UP, test, "first step wants Up");
  expect(!remote_push_key_name("down"), test, "another web key is accepted");
  expect(remote_pop_button(&signal, captures_no_button), test, "the web key arrives");
  expect(remote_learn_code(signal.code) == 1 && !remote_learning(), test, "the set-up ends");
  expect(remote_load(KEYS_PATH), test, "the next start needs no set-up");
  expect(remote_translate(FETCH_UP) == UI_KEY_UP, test, "Fetch Up works after it");
  remove(KEYS_PATH);
}

static void test_first_run_late_bluetooth_adopts_fetch_remote(void) {
  const char *test = "first run late Bluetooth adopts Fetch remote";
  expect(!remote_load(KEYS_PATH), test, "no keys file loads as unlearned");
  remote_learning_start();
  expect(remote_learn_code(OTHER_UP) == 0, test, "another remote's Up learns");
  expect(remote_learn_code(BLUETOOTH_UP) == 1, test, "a Bluetooth key on the Down step finishes");
  expect(remote_translate(OTHER_UP) == UI_KEY_UP, test, "learned Up stays");
  expect(remote_translate(FETCH_DOWN) == UI_KEY_DOWN, test, "Fetch Down fills the rest");
  remove(KEYS_PATH);
}

static void test_relearn_learns_fetch_up(void) {
  const char *test = "relearn learns Fetch Up";
  start_relearning();
  expect(remote_learn_code(FETCH_UP) == 0, test, "Fetch Up does not end relearning");
  expect(remote_learning(), test, "learning continues");
  expect(remote_learning_wanted() == UI_KEY_DOWN, test, "next step wants Down");
  remote_learning_cancel();
}

static void test_relearn_skips_optional_steps(void) {
  const char *test = "relearn skips optional steps";
  start_relearning();
  learn_other_remote(test);
  expect(remote_learning_skippable(), test, "volume step is skippable");
  expect(remote_learn_code(OTHER_OK) == 0, test, "OK skips volume up");
  expect(remote_learn_code(OTHER_OK) == 0, test, "OK skips volume down");
  expect(remote_learn_code(OTHER_OK) == 0, test, "OK skips mute");
  expect(remote_learning_wanted() == UI_KEY_TEXT, test, "last step wants Text");
  expect(remote_learning_skippable(), test, "Text step is skippable");
  expect(remote_learn_code(OTHER_OK) == 1, test, "OK skips Text and finishes");
  expect(!remote_learning(), test, "learning stops");
  expect(remote_translate(OTHER_UP) == UI_KEY_UP, test, "learned Up translates");
  expect(remote_translate(OTHER_BACK) == UI_KEY_BACK, test, "learned Back translates");
}

static void test_relearn_cancel_keeps_old_buttons(void) {
  const char *test = "relearn cancel keeps old buttons";
  start_relearning();
  expect(remote_learn_code(0x1234) == 0, test, "a new code learns Up");
  remote_learning_cancel();
  expect(!remote_learning(), test, "learning stops");
  expect(remote_translate(OTHER_UP) == UI_KEY_UP, test, "old Up still translates");
  expect(remote_translate(0x1234) == UI_KEY_NONE, test, "new code is dropped");
}

static void test_relearn_fetch_ok_skips_volume(void) {
  const char *test = "relearn Fetch OK skips volume";
  start_relearning();
  learn_other_remote(test);
  expect(remote_learn_code(FETCH_OK) == 0, test, "Fetch OK skips volume up at once");
  expect(remote_learning_wanted() == UI_KEY_VOLUME_DOWN, test, "next step wants Volume down");
  remote_learning_cancel();
}

static void test_relearn_idle_volume_step_skips_and_saves(void) {
  const char *test = "relearn idle volume step skips and saves";
  start_relearning();
  learn_other_remote(test);
  expect(remote_learning_skip_idle() == 0, test, "no skip before the wait ends");
  usleep(IDLE_WAIT_US);
  expect(!remote_learning_abandoned(), test, "volume step does not cancel set-up");
  expect(remote_learning_skip_idle() == 1, test, "wait skips the volume steps");
  expect(!remote_learning(), test, "learning stops");
  expect(remote_translate(OTHER_UP) == UI_KEY_UP, test, "learned Up translates");
  expect(remote_push_key_name("volup") == 1, test, "skipped Volume up stays with the TV");
  expect(remote_load(KEYS_PATH) == 1, test, "saved keys file is complete");
}

static void test_key_names_inject_keys(void) {
  const char *test = "key names inject keys";
  const struct {const char *name; enum ui_key key;} cases[] = {
    {"up", UI_KEY_UP}, {"down", UI_KEY_DOWN}, {"left", UI_KEY_LEFT}, {"right", UI_KEY_RIGHT},
    {"ok", UI_KEY_OK}, {"back", UI_KEY_BACK}, {"menu", UI_KEY_MENU}, {"exit", UI_KEY_EXIT},
    {"guide", UI_KEY_GUIDE}, {"info", UI_KEY_INFO}, {"chup", UI_KEY_CHANNEL_UP},
    {"chdown", UI_KEY_CHANNEL_DOWN}, {"playpause", UI_KEY_PLAY_PAUSE}, {"stop", UI_KEY_STOP},
    {"rewind", UI_KEY_REWIND}, {"fastforward", UI_KEY_FAST_FORWARD}, {"record", UI_KEY_RECORD},
    {"red", UI_KEY_RED}, {"green", UI_KEY_GREEN}, {"yellow", UI_KEY_YELLOW},
    {"blue", UI_KEY_BLUE}, {"0", UI_KEY_DIGIT_0}, {"1", UI_KEY_DIGIT_1}, {"2", UI_KEY_DIGIT_2},
    {"3", UI_KEY_DIGIT_3}, {"4", UI_KEY_DIGIT_4}, {"5", UI_KEY_DIGIT_5}, {"6", UI_KEY_DIGIT_6},
    {"7", UI_KEY_DIGIT_7}, {"8", UI_KEY_DIGIT_8}, {"9", UI_KEY_DIGIT_9},
    {"power", UI_KEY_POWER}, {"text", UI_KEY_TEXT},
  };
  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    expect(remote_push_key_name(cases[i].name) == 0, test, cases[i].name);
    expect(remote_translate(pushed_code()) == cases[i].key, test, cases[i].name);
  }
  expect(remote_push_key_name("nonsense") == 1, test, "unknown name fails");
  expect(remote_push_key_name("0xb7000016") == 1, test, "raw code is not a name");
  expect(remote_push_key_name("volup") == 1, test, "volume names stay with the TV");
  remote_push_code(0xb7000016);
  expect(remote_translate(pushed_code()) == UI_KEY_GREEN, test, "raw Green code still works");
  remote_push_code(FETCH_EXIT);
  expect(remote_translate(pushed_code()) == UI_KEY_EXIT, test, "raw Fetch code still works");
}

static void test_each_source_gives_the_same_key(void) {
  const char *test = "each source gives the same key";
  int from_fetch_remote = 0;
  for (int number = UI_KEY_NONE + 1; number < UI_KEY_COUNT; number++) {
    const enum ui_key key = (enum ui_key)number;
    remote_push_bluetooth_key(key, 0, 0);
    expect(remote_translate(pushed_code()) == key, test, "Bluetooth remote");
    remote_push_bluetooth_key(key, 0, 1);
    expect(remote_translate(pushed_code()) == key, test, "game pad");
    remote_push_tv_key(key, 0);
    expect(remote_translate(pushed_code()) == key, test, "TV remote");
    remote_push_key(key);
    expect(remote_translate(pushed_code()) == key, test, "web Remote");
    if (!remote_fetch_code(key)) continue;
    remote_push_input(remote_fetch_code(key), 0, 0);
    expect(remote_translate(pushed_code()) == key, test, "Fetch remote");
    from_fetch_remote++;
  }
  expect(from_fetch_remote > 30, test, "the Fetch remote has its keys");
}

static void test_held_buttons_are_marked(void) {
  const char *test = "held buttons are marked";
  struct remote_signal signal;
  static const int repeated[] = {0, 1, 1, 0, 0};
  for (int i = 0; i < 5; i++) {
    if (i == 3) {
      remote_push_bluetooth_key(UI_KEY_MENU, 1, 0);
      remote_pop_signal(&signal);
    }
    remote_push_bluetooth_key(i == 4 ? UI_KEY_TEXT : UI_KEY_MENU, 0, 0);
    expect(remote_pop_signal(&signal) && signal.repeated == repeated[i], test, "Bluetooth remote");
  }
  remote_push_tv_key(UI_KEY_MENU, 1);
  expect(remote_pop_signal(&signal) && signal.repeated, test, "TV remote");
  remote_push_key(UI_KEY_MENU);
  expect(remote_pop_signal(&signal) && !signal.repeated, test, "web Remote");
}

static void test_learned_key_name_pushes_learned_code(void) {
  const char *test = "learned key name pushes learned code";
  expect(!remote_load(KEYS_PATH), test, "no keys file loads as unlearned");
  remote_learning_start();
  remote_learn_code(OTHER_UP);
  expect(remote_learn_code(BLUETOOTH_UP) == 1, test, "learning finishes");
  expect(remote_push_key_name("up") == 0, test, "learned name pushes");
  expect(pushed_code() == OTHER_UP, test, "the learned code is pushed");
  expect(remote_push_key_name("green") == 0, test, "other name pushes");
  expect(remote_translate(pushed_code()) == UI_KEY_GREEN, test, "other name injects the key");
  remove(KEYS_PATH);
}

static uint32_t pushed_code(void) {
  uint32_t code = 0;
  remote_pop_code(&code);
  return code;
}

static void test_text_key_learns(void) {
  const char *test = "Text key learns";
  start_relearning();
  learn_other_remote(test);
  const uint32_t volume[] = {0x1107, 0x1108, 0x1109};
  for (size_t i = 0; i < sizeof volume / sizeof volume[0]; i++) remote_learn_code(volume[i]);
  expect(remote_learning_wanted() == UI_KEY_TEXT, test, "Text step follows Mute");
  expect(remote_learn_code(0x1110) == 1, test, "a new code learns Text and finishes");
  expect(remote_translate(0x1110) == UI_KEY_TEXT, test, "learned Text translates");
  expect(remote_load(KEYS_PATH) == 1, test, "saved keys file loads");
  expect(remote_translate(0x1110) == UI_KEY_TEXT, test, "reloaded Text translates");
}

static void test_relearn_idle_required_step_cancels(void) {
  const char *test = "relearn idle required step cancels";
  start_relearning();
  usleep(IDLE_WAIT_US);
  expect(remote_learning_skip_idle() == 0, test, "required step is not skipped");
  expect(remote_learning_abandoned(), test, "required step cancels set-up");
  remote_learning_cancel();
  expect(remote_translate(OTHER_UP) == UI_KEY_UP, test, "old Up still translates");
}

static void test_relearn_exit_cancels_from_any_remote(void) {
  const char *test = "relearn Exit cancels from any remote";
  start_relearning();
  expect(remote_learning_cancel_key() == UI_KEY_EXIT, test, "Exit is the cancel key");
  expect(remote_learning_cancels(FETCH_EXIT), test, "Fetch infrared Exit cancels");
  expect(remote_learning_cancels(BLUETOOTH_EXIT), test, "Bluetooth Exit cancels");
  expect(remote_learning_cancels(TV_EXIT), test, "TV remote Exit cancels");
  expect(!remote_learning_cancels(BLUETOOTH_UP), test, "Bluetooth Up does not cancel");
  expect(!remote_learning_cancels(FETCH_UP), test, "Fetch Up does not cancel");
  expect(!remote_learning_cancels(OTHER_UP), test, "another remote's code does not cancel");
  remote_learning_cancel();
  expect(!remote_learning_cancels(FETCH_EXIT), test, "Exit does nothing after set-up ends");
}

static void test_relearn_bluetooth_key_is_not_learned(void) {
  const char *test = "relearn Bluetooth key is not learned";
  start_relearning();
  expect(remote_learn_code(BLUETOOTH_UP) == 0, test, "Bluetooth Up does not finish");
  expect(remote_learning_wanted() == UI_KEY_UP, test, "Up is still wanted");
  expect(remote_learn_code(OTHER_UP) == 0, test, "another remote's Up learns");
  expect(remote_learning_wanted() == UI_KEY_DOWN, test, "next step wants Down");
  remote_learning_cancel();
}

static void test_relearn_bluetooth_key_keeps_set_up_open(void) {
  const char *test = "relearn Bluetooth key keeps set-up open";
  start_relearning();
  usleep(IDLE_WAIT_US / 2);
  remote_learn_code(BLUETOOTH_UP);
  usleep(IDLE_WAIT_US / 2);
  expect(!remote_learning_abandoned(), test, "a Bluetooth press restarts the wait");
  usleep(IDLE_WAIT_US);
  expect(remote_learning_abandoned(), test, "the wait still cancels later");
  remote_learning_cancel();
}

static void run_in_child(void (*test)(void)) {
  fflush(stdout);
  const pid_t child = fork();
  if (child == 0) {
    test();
    fflush(stdout);
    _exit(failures ? 1 : 0);
  }
  int status = 0;
  waitpid(child, &status, 0);
  if (!WIFEXITED(status) || WEXITSTATUS(status)) failures++;
}

static void start_relearning(void) {
  remote_learning_restart();
  usleep(RESTART_WAIT_US);
}

static void learn_other_remote(const char *test) {
  const uint32_t codes[] = {OTHER_UP, 0x1102, 0x1103, 0x1104, OTHER_OK, OTHER_BACK};
  for (size_t i = 0; i < sizeof codes / sizeof codes[0]; i++) {
    expect(remote_learn_code(codes[i]) == 0, test, "required step learns");
  }
}

static void test_no_digits_in_the_log(void) {
  const char *test = "log of the infrared codes";
  static const uint32_t digits[] = {0x0b30, 0x0231, 0x0332, 0x0433, 0x0534, 0x0635, 0x0736, 0x0837,
    0x0938, 0x0a39};
  char text[REMOTE_INPUT_TEXT];
  for (size_t i = 0; i < sizeof digits / sizeof digits[0]; i++) {
    remote_input_text(digits[i], 0x10004664 | digits[i] >> 8 << 16, text, sizeof text);
    expect(!strcmp(text, "CODE=digit"), test, "a digit has no number, because a PIN has digits");
  }
  remote_input_text(0x1004, 0x10384664, text, sizeof text);
  expect(!strcmp(text, "CODE=1004 RAW=10384664"), test, "other buttons keep their codes");
}

static void test_extra_codes_of_the_fetch_remote(void) {
  const char *test = "extra codes of the Fetch remote";
  struct remote_signal signal;
  while (remote_pop_signal(&signal)) continue;
  remote_push_input(0x1004, 0x10384664, 0);
  remote_push_input(0xa5, 0x10a54664, 0);
  remote_push_input(0xa4, 0x10a44664, 0);
  remote_push_input(0xa5, 0x1ea54664, 1);
  expect(remote_pop_signal(&signal) && signal.code == 0x1004, test, "OK is a press");
  expect(!remote_pop_signal(&signal), test, "a5 and a4 are no press, so nothing can learn them");
  remote_push_input(0xa5, 0x10a54040, 0);
  expect(remote_pop_signal(&signal), test, "another remote keeps its a5");
  remote_push_input(0xa0, 0x10a04664, 0);
  expect(remote_pop_signal(&signal), test, "Netflix is still a press");
}

static void test_system_events_are_no_button(void) {
  const char *test = "system events";
  static const uint32_t events[] = {0, 1, 2, 3, 6, 8, 0x64};
  struct remote_signal signal;
  while (remote_pop_signal(&signal)) continue;
  for (size_t i = 0; i < sizeof events / sizeof events[0]; i++) {
    remote_push_input(events[i], 0, 0);
    expect(remote_pop_signal(&signal) && remote_signal_is_no_button(&signal), test,
      "an event of the box, such as the end of a stream, is no button");
  }
  remote_push_input(0x5d, 0x105d4664, 0);
  expect(remote_pop_signal(&signal) && !remote_signal_is_no_button(&signal), test,
    "a button that is not set up still counts as any button");
  remote_push_key(UI_KEY_BACK);
  expect(remote_pop_signal(&signal) && !remote_signal_is_no_button(&signal), test,
    "a button from the phone is a button");
}

static int capturing;

static void test_system_events_are_skipped(void) {
  const char *test = "system events between buttons";
  struct remote_signal signal;
  while (remote_pop_signal(&signal)) continue;
  for (int turn = 0; turn < 2; turn++) {
    remote_push_input(2, 0, 0);
    remote_push_key(UI_KEY_BACK);
    remote_push_input(6, 0, 0);
    expect(remote_pop_button(&signal, captures_button) &&
      signal.code == (REMOTE_KEY_TAG | UI_KEY_BACK), test, "only the button comes out");
    expect(!remote_pop_button(&signal, captures_button), test, "an event alone is nothing");
    capturing = 1;
    remote_push_input(6, 0, 0);
    expect(remote_pop_button(&signal, captures_button) && signal.code == 6, test,
      "the page that learns a button gets each code");
    capturing = 0;
  }
}

static int captures_button(void) {
  return capturing;
}

static void expect(int condition, const char *test, const char *what) {
  if (condition) return;
  failures++;
  printf("FAIL %s: %s\n", test, what);
}

static void test_held_keys_never_reach_set_up(void) {
  const char *test = "held keys never reach the remote set-up";
  uint32_t code = 0;
  remove(KEYS_PATH);
  expect(!remote_load(KEYS_PATH), test, "no keys file loads as unlearned");
  remote_learning_start();
  remote_push_code(FETCH_DOWN);
  remote_hold_keys(1);
  expect(!remote_pop_code(&code), test, "a key queued before the hold is dropped");
  remote_push_code(FETCH_UP);
  remote_push_key(UI_KEY_OK);
  expect(!remote_push_key_name("down"), test, "a key route press is accepted");
  expect(!remote_pop_code(&code), test, "keys during the hold never queue");
  expect(remote_learning_wanted() == UI_KEY_UP, test, "set-up still wants Up");
  remote_hold_keys(0);
  remote_push_code(OTHER_UP);
  expect(remote_pop_code(&code) && code == OTHER_UP, test, "the first key after the hold arrives");
  expect(remote_learning_step() == 0, test, "set-up is still on its first step");
  remove(KEYS_PATH);
}

static void test_other_remotes(void) {
  const char *test = "other remotes";
  struct remote_signal signal;
  while (remote_pop_signal(&signal)) {}
  remote_push_other_remote(0xea15bf00);
  expect(remote_pop_signal(&signal) && signal.code == (REMOTE_OTHER_TAG | 0x15bf00) &&
    signal.infrared && !signal.repeated, test, "a whole frame arrives with its own code");
  expect(remote_code_is_other_remote(signal.code) && !remote_code_is_key(signal.code), test,
    "the code is marked");
  expect(remote_translate(signal.code) == UI_KEY_NONE, test, "it is no known key");
  remote_push_other_remote(0xeb15bf00);
  remote_push_other_remote(0xea150000);
  remote_push_other_remote(0);
  expect(!remote_pop_signal(&signal), test, "a damaged frame is dropped");
  remote_push_input(0x2f, 0x10000, 0);
  expect(remote_pop_signal(&signal) && !signal.infrared, test, "an HDMI event is not infrared");
  remote_push_input(0x5d, 0x105d4664, 1);
  expect(remote_pop_signal(&signal) && signal.infrared && signal.repeated, test,
    "a held Fetch button is marked");
  remote_learning_start();
  expect(!remote_learn_code(REMOTE_OTHER_TAG | 0x15bf00), test, "set-up does not learn it");
  remote_learning_cancel();
}
