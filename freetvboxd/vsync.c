#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <time.h>
#include "maker_library.h"
#include "monotonic.h"
#include "vsync.h"

#define STEADY_SINCE_US 100000
#define PERIOD_50HZ_US 20000
#define PERIOD_SLACK_US 500
#define PERIOD_SMOOTHING 16

struct nexus_callback {
  void (*callback)(void *context, int param);
  void *context;
  int param;
};

int NEXUS_Display_SetVsyncCallback(void *display, const struct nexus_callback *callback);

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t arrived;
static uint32_t count;
static int running;
static uint64_t last_us;
static int64_t period_us;

static void on_vsync(void *context, int param);
static void note_period(uint64_t now_us);
static struct timespec deadline_after(int timeout_ms);

int vsync_start(void) {
  void *display = maker_handle(MAKER_DISPLAY);
  if (!display) return 1;
  pthread_condattr_t attributes;
  pthread_condattr_init(&attributes);
  pthread_condattr_setclock(&attributes, CLOCK_MONOTONIC);
  pthread_cond_init(&arrived, &attributes);
  const struct nexus_callback callback = {on_vsync, 0, 0};
  if (NEXUS_Display_SetVsyncCallback(display, &callback)) return 2;
  running = 1;
  return 0;
}

int vsync_steady_50hz(void) {
  if (!running) return 0;
  pthread_mutex_lock(&lock);
  const uint64_t since_us = monotonic_us() - last_us;
  const int64_t period = period_us;
  pthread_mutex_unlock(&lock);
  return since_us < STEADY_SINCE_US && period > PERIOD_50HZ_US - PERIOD_SLACK_US &&
    period < PERIOD_50HZ_US + PERIOD_SLACK_US;
}

uint32_t vsync_count(void) {
  return __atomic_load_n(&count, __ATOMIC_ACQUIRE);
}

uint32_t vsync_since_us(void) {
  pthread_mutex_lock(&lock);
  const uint64_t since_us = monotonic_us() - last_us;
  pthread_mutex_unlock(&lock);
  return (uint32_t)since_us;
}

uint32_t vsync_period_us(void) {
  if (!running) return 0;
  pthread_mutex_lock(&lock);
  const uint64_t since_us = monotonic_us() - last_us;
  const int64_t period = period_us;
  pthread_mutex_unlock(&lock);
  return since_us < STEADY_SINCE_US && period > 0 ? (uint32_t)period : 0;
}

uint32_t vsync_wait_after(uint32_t seen, int timeout_ms) {
  const struct timespec deadline = deadline_after(timeout_ms);
  pthread_mutex_lock(&lock);
  while (count == seen) {
    if (pthread_cond_timedwait(&arrived, &lock, &deadline) == ETIMEDOUT) break;
  }
  const uint32_t now = count;
  pthread_mutex_unlock(&lock);
  return now;
}

static void on_vsync(void *context, int param) {
  (void)context;
  (void)param;
  const uint64_t now_us = monotonic_us();
  pthread_mutex_lock(&lock);
  note_period(now_us);
  __atomic_add_fetch(&count, 1, __ATOMIC_RELEASE);
  pthread_cond_broadcast(&arrived);
  pthread_mutex_unlock(&lock);
}

static void note_period(uint64_t now_us) {
  const int64_t interval_us = last_us ? (int64_t)(now_us - last_us) : 0;
  last_us = now_us;
  if (interval_us <= 0 || interval_us >= STEADY_SINCE_US) return;
  if (!period_us) period_us = interval_us;
  period_us += (interval_us - period_us) / PERIOD_SMOOTHING;
}

static struct timespec deadline_after(int timeout_ms) {
  struct timespec deadline;
  clock_gettime(CLOCK_MONOTONIC, &deadline);
  deadline.tv_nsec += (long)timeout_ms * 1000000L;
  deadline.tv_sec += deadline.tv_nsec / 1000000000L;
  deadline.tv_nsec %= 1000000000L;
  return deadline;
}
