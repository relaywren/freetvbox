#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include "agent_access.h"
#include "box_restart.h"
#include "channel_scan.h"
#include "developer_access.h"
#include "fixed_address.h"
#include "reset_now.h"
#include "reset_settings.h"
#include "tailnet.h"
#include "tvheadend_logins.h"
#include "updates.h"

#ifndef UPDATE_TRIAL
#define UPDATE_TRIAL "/root/freetvbox/update/trial"
#endif
#define TAILNET_WAIT_SECONDS 17
#define LOGIN_WAIT_SECONDS 5

static const char *data;
static const char *running_version;
static int (*recordings)(void);
static void (*close_games)(void);
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int working;
static enum ui_reset_answer last_answer;

static enum ui_reset_answer refusal(void);
static int scanning(void);
static void *run_reset(void *unused);
static void settle(enum ui_reset_answer answer);
static void revoke_access(void);
static void wait_for_login_removal(void);
static void end_session(pid_t pid);

void reset_now_configure(const char *data_directory, const char *version,
  int (*recordings_now)(void), void (*close_games_now)(void)) {
  data = data_directory;
  running_version = version;
  recordings = recordings_now;
  close_games = close_games_now;
}

enum ui_reset_answer reset_now(void) {
  pthread_mutex_lock(&lock);
  const int joined = working;
  working = 1;
  if (!joined) last_answer = UI_RESET_STARTED;
  pthread_mutex_unlock(&lock);
  if (joined) return UI_RESET_STARTED;
  enum ui_reset_answer answer = refusal();
  if (answer == UI_RESET_STARTED && close_games) close_games();
  pthread_t thread;
  if (answer == UI_RESET_STARTED && pthread_create(&thread, NULL, run_reset, NULL)) {
    answer = UI_RESET_FAILED;
  }
  if (answer == UI_RESET_STARTED) pthread_detach(thread);
  else settle(answer);
  return answer;
}

int reset_now_waiting(void) {
  pthread_mutex_lock(&lock);
  const int waiting = working;
  pthread_mutex_unlock(&lock);
  return waiting;
}

enum ui_reset_answer reset_now_answer(void) {
  pthread_mutex_lock(&lock);
  const enum ui_reset_answer answer = last_answer;
  pthread_mutex_unlock(&lock);
  return answer;
}

static enum ui_reset_answer refusal(void) {
  if (!data) return UI_RESET_FAILED;
  if (recordings && recordings()) return UI_RESET_RECORDING;
  if (scanning()) return UI_RESET_SCANNING;
  if (updates_installing()) return UI_RESET_UPDATING;
  return access(UPDATE_TRIAL, F_OK) ? UI_RESET_STARTED : UI_RESET_UPDATING;
}

static int scanning(void) {
  struct ui_channel_scan_status scan;
  channel_scan_copy(&scan);
  return scan.stage != UI_CHANNEL_SCAN_IDLE && scan.stage != UI_CHANNEL_SCAN_DONE &&
    scan.stage != UI_CHANNEL_SCAN_FAILED;
}

static void *run_reset(void *unused) {
  (void)unused;
  if (reset_settings_request(data, running_version)) {
    settle(UI_RESET_FAILED);
    return NULL;
  }
  printf("FREETVBOXD RESET REQUESTED\n");
  fixed_address_forget();
  revoke_access();
  box_restart();
  return NULL;
}

static void settle(enum ui_reset_answer answer) {
  pthread_mutex_lock(&lock);
  working = 0;
  last_answer = answer;
  pthread_mutex_unlock(&lock);
}

static void revoke_access(void) {
  developer_access_forget_all();
  agent_access_forget_all();
  reset_settings_revoke(data);
  const int ended = reset_settings_end_sessions("/proc", end_session);
  printf("FREETVBOXD RESET SESSIONS_ENDED=%d\n", ended);
  tvheadend_logins_request(TVHEADEND_APP_TURN_OFF);
  tailnet_sign_out();
  tailnet_wait_signed_out(TAILNET_WAIT_SECONDS);
  wait_for_login_removal();
}

static void wait_for_login_removal(void) {
  for (int waited = 0; waited < LOGIN_WAIT_SECONDS; waited++) {
    struct tvheadend_app_view view;
    tvheadend_logins_view(&view);
    if (view.state != TVHEADEND_APP_WORKING) return;
    sleep(1);
  }
}

static void end_session(pid_t pid) {
  kill(pid, SIGTERM);
}
