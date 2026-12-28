#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "tvheadend_logins.h"

static char trial_path[128];
static int refuse_thread;

static int create_thread(pthread_t *thread, const pthread_attr_t *attributes,
  void *(*run)(void *), void *argument) {
  return refuse_thread ? 11 : pthread_create(thread, attributes, run, argument);
}

static unsigned no_sleep(unsigned seconds);

#define UPDATE_TRIAL trial_path
#define pthread_create create_thread
#define sleep no_sleep
#include "reset_now.c"
#undef pthread_create
#undef sleep

#define STEP_LIMIT 16

static int failures;
static pthread_mutex_t steps_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t steps_changed = PTHREAD_COND_INITIALIZER;
static const char *steps[STEP_LIMIT];
static int step_count;
static int recordings_running;
static int installing;
static int waiting_when_asked;
static enum ui_channel_scan_stage scan_stage;
static int request_fails;
static int hold_request;
static int games_closed;
static int closed_before_save;
static pthread_t ui_thread;
static int worked_on_ui_thread;
static int waited_for_sign_out;

static void test_refuses_during_a_recording(void);
static void test_refuses_during_a_scan(void);
static void test_refuses_during_an_update_trial(void);
static void test_update_and_reset_exclude_each_other(void);
static void test_refuses_without_a_thread(void);
static void test_reports_a_failed_save(void);
static void test_starts_off_the_ui_thread(void);
static void note(const char *step);
static int step_at(const char *step);
static void wait_for_step(const char *step);
static void hold(int held);
static int count_recordings(void);
static void close_games_now(void);
static void expect(int condition, const char *what);

int main(void) {
  ui_thread = pthread_self();
  snprintf(trial_path, sizeof trial_path, "/tmp/reset-now-test-%d", (int)getpid());
  expect(reset_now() == UI_RESET_FAILED, "nothing starts before the set-up");
  reset_now_configure("/tmp", "1.2.3", count_recordings, close_games_now);
  test_refuses_during_a_recording();
  test_refuses_during_a_scan();
  test_refuses_during_an_update_trial();
  test_update_and_reset_exclude_each_other();
  test_refuses_without_a_thread();
  test_reports_a_failed_save();
  test_starts_off_the_ui_thread();
  if (failures) return 1;
  printf("reset_now_test: all passed\n");
  return 0;
}

static void test_refuses_during_a_recording(void) {
  recordings_running = 1;
  expect(reset_now() == UI_RESET_RECORDING, "a recording refuses the reset");
  recordings_running = 0;
  expect(!games_closed, "a refused reset closes no game");
}

static void test_refuses_during_a_scan(void) {
  scan_stage = UI_CHANNEL_SCAN_SCANNING;
  expect(reset_now() == UI_RESET_SCANNING, "a channel scan refuses the reset");
  scan_stage = UI_CHANNEL_SCAN_DONE;
}

static void test_refuses_during_an_update_trial(void) {
  FILE *trial = fopen(trial_path, "w");
  if (trial) fclose(trial);
  expect(reset_now() == UI_RESET_UPDATING, "an update trial refuses the reset");
  remove(trial_path);
}

static void test_update_and_reset_exclude_each_other(void) {
  installing = 1;
  expect(reset_now() == UI_RESET_UPDATING, "an install under way refuses the reset");
  expect(waiting_when_asked, "the reset is marked before it looks for an install");
  expect(!reset_now_waiting(), "a refused reset holds no update back");
  installing = 0;
}

static void test_refuses_without_a_thread(void) {
  refuse_thread = 1;
  expect(reset_now() == UI_RESET_FAILED, "no thread refuses the reset");
  refuse_thread = 0;
  expect(step_count == 0, "a refused reset changes nothing");
  games_closed = 0;
}

static void test_reports_a_failed_save(void) {
  request_fails = 1;
  expect(reset_now() == UI_RESET_STARTED, "the save runs on its own thread");
  while (reset_now_answer() == UI_RESET_STARTED) usleep(1000);
  expect(reset_now_answer() == UI_RESET_FAILED, "a failed save is reported");
  expect(step_at("forget fixed address") < 0, "a failed save keeps the fixed address");
  expect(step_at("forget computers") < 0 && step_at("restart") < 0,
    "a failed save changes nothing");
  expect(!reset_now_waiting(), "a failed save holds no update back");
  request_fails = 0;
  step_count = 0;
}

static void test_starts_off_the_ui_thread(void) {
  games_closed = 0;
  hold(1);
  expect(reset_now() == UI_RESET_STARTED, "the reset starts");
  expect(games_closed == 1 && closed_before_save, "a running game is closed before the save");
  expect(reset_now() == UI_RESET_STARTED, "a second start joins the first");
  expect(reset_now_waiting(), "an update waits while the reset runs");
  expect(step_at("request") < 0, "the UI thread does not wait for the save");
  hold(0);
  wait_for_step("restart");
  expect(!worked_on_ui_thread, "no step runs on the UI thread");
  expect(reset_now_answer() == UI_RESET_STARTED, "no failure is reported");
  expect(step_at("request") == 0, "the request is saved first");
  expect(step_at("forget fixed address") > 0, "the fixed address is forgotten");
  expect(step_at("revoke") > 0 && step_at("revoke") < step_at("remove login"),
    "the new admin password is saved before TVHeadend gets it");
  expect(step_at("wait for sign-out") > step_at("sign out"), "waits for the sign-out");
  expect(step_at("restart") == step_count - 1, "the restart is last");
  expect(reset_now_waiting(), "an update waits until the box restarts");
  expect(waited_for_sign_out >= 15, "the wait covers the sign-out limit of Tailscale");
}

static unsigned no_sleep(unsigned seconds) {
  (void)seconds;
  return 0;
}

int reset_settings_request(const char *data_directory, const char *version) {
  (void)data_directory;
  (void)version;
  pthread_mutex_lock(&steps_lock);
  while (hold_request) pthread_cond_wait(&steps_changed, &steps_lock);
  pthread_mutex_unlock(&steps_lock);
  if (request_fails) return -1;
  note("request");
  return 0;
}

int reset_settings_revoke(const char *data_directory) {
  (void)data_directory;
  note("revoke");
  return 0;
}

int reset_settings_end_sessions(const char *proc_directory, void (*end)(pid_t pid)) {
  (void)proc_directory;
  (void)end;
  note("end sessions");
  return 0;
}

int agent_access_forget_all(void) {
  note("agents");
  return 0;
}

int developer_access_forget_all(void) {
  note("forget computers");
  return 0;
}

void tailnet_sign_out(void) {
  note("sign out");
}

void tailnet_wait_signed_out(int longest_seconds) {
  waited_for_sign_out = longest_seconds;
  note("wait for sign-out");
}

void tvheadend_logins_request(enum tvheadend_app_action action) {
  if (action == TVHEADEND_APP_TURN_OFF) note("remove login");
}

void tvheadend_logins_view(struct tvheadend_app_view *view) {
  memset(view, 0, sizeof *view);
}

void channel_scan_copy(struct ui_channel_scan_status *status) {
  memset(status, 0, sizeof *status);
  status->stage = scan_stage;
}

int updates_installing(void) {
  waiting_when_asked = reset_now_waiting();
  return installing;
}

int box_restart(void) {
  note("restart");
  return 0;
}

void fixed_address_forget(void) {
  note("forget fixed address");
}

static void note(const char *step) {
  pthread_mutex_lock(&steps_lock);
  if (pthread_equal(pthread_self(), ui_thread)) worked_on_ui_thread = 1;
  if (step_count < STEP_LIMIT) steps[step_count++] = step;
  pthread_cond_broadcast(&steps_changed);
  pthread_mutex_unlock(&steps_lock);
}

static int step_at(const char *step) {
  int found = -1;
  pthread_mutex_lock(&steps_lock);
  for (int i = 0; i < step_count && found < 0; i++) if (!strcmp(steps[i], step)) found = i;
  pthread_mutex_unlock(&steps_lock);
  return found;
}

static void wait_for_step(const char *step) {
  while (step_at(step) < 0) usleep(1000);
}

static void hold(int held) {
  pthread_mutex_lock(&steps_lock);
  hold_request = held;
  pthread_cond_broadcast(&steps_changed);
  pthread_mutex_unlock(&steps_lock);
}

static void close_games_now(void) {
  games_closed++;
  closed_before_save = step_at("request") < 0 && reset_now_waiting();
}

static int count_recordings(void) {
  return recordings_running;
}

static void expect(int condition, const char *what) {
  if (condition) return;
  printf("FAIL reset_now_test: %s\n", what);
  failures++;
}
