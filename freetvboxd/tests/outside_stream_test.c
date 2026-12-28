#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "outside_stream.h"
#include "outside_stream_rules.h"
#include "recording_sharing.h"

static int failures;

static void expect_text(const char *got, const char *wanted, const char *test);
static void expect_number(int got, int wanted, const char *test);
static void test_channel_names(void);
static void test_hold_and_evict(void);
static void test_app_hold(void);
static void test_web_app_close(void);
static void test_several_holds(void);
static void test_full(void);
static void test_sharing_switch(void);
static void *hold_thread(void *argument);
static void wait_until_active(int wanted);

int main(void) {
  test_channel_names();
  test_hold_and_evict();
  test_app_hold();
  test_web_app_close();
  test_several_holds();
  test_several_holds();
  test_full();
  test_sharing_switch();
  if (failures) return 1;
  printf("outside_stream_test: all passed\n");
  return 0;
}

static void test_channel_names(void) {
  char channel[64];
  outside_stream_channel_of("/outside-stream?channel=9HD%20Sydney HTTP/1.0", channel,
    sizeof channel);
  expect_text(channel, "9HD Sydney", "percent-decoded name");
  outside_stream_channel_of("/outside-stream?channel=ABC+TV&x=1 HTTP/1.0", channel,
    sizeof channel);
  expect_text(channel, "ABC TV", "plus as a space, stops at the next field");
  outside_stream_channel_of("/outside-stream?channel=A%0AB HTTP/1.0", channel, sizeof channel);
  expect_text(channel, "AB", "control characters dropped");
  outside_stream_channel_of("/outside-stream HTTP/1.0", channel, sizeof channel);
  expect_text(channel, "", "no channel");
}

static void test_hold_and_evict(void) {
  int pair[2];
  socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
  char message[160];
  expect_number(outside_stream_evict(OUTSIDE_STREAM_FOR_TV, NULL), 0, "nothing to evict");
  expect_number(outside_stream_take_message(message, sizeof message), 0, "no message yet");
  pthread_t thread;
  pthread_create(&thread, NULL, hold_thread, &pair[1]);
  wait_until_active(1);
  char channel[64];
  outside_stream_channels(0, channel, sizeof channel);
  expect_text(channel, "9HD Sydney", "held channel");
  char reply[64] = "";
  recv(pair[0], reply, sizeof reply - 1, 0);
  expect_number(!strncmp(reply, "HTTP/1.0 200", 12), 1, "hold answers 200");
  expect_number(outside_stream_evict(OUTSIDE_STREAM_FOR_TV, NULL), 1, "evicted for the TV");
  pthread_join(thread, NULL);
  expect_number(outside_stream_active(), 0, "inactive after eviction");
  expect_number(outside_stream_take_message(message, sizeof message), 0,
    "no message before the tuner is free");
  outside_stream_note(OUTSIDE_STREAM_FOR_TV);
  expect_number(outside_stream_take_message(message, sizeof message), 1, "message waiting");
  expect_text(message, "Live TV on the other screen stopped so this channel can play",
    "TV message");
  expect_number(outside_stream_take_message(message, sizeof message), 0, "message taken once");
  close(pair[0]);
  close(pair[1]);
}

static void *app_hold_thread(void *argument) {
  outside_stream_hold(*(int *)argument, "/outside-stream?channel=9HD%20Sydney&app=1 HTTP/1.0");
  return NULL;
}

static void test_app_hold(void) {
  int pair[2];
  socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
  pthread_t thread;
  pthread_create(&thread, NULL, app_hold_thread, &pair[1]);
  wait_until_active(1);
  char channel[64];
  outside_stream_channels(0, channel, sizeof channel);
  expect_text(channel, "", "no other screen");
  outside_stream_channels(1, channel, sizeof channel);
  expect_text(channel, "9HD Sydney", "the app's channel");
  outside_stream_evict(OUTSIDE_STREAM_FOR_RECORDING, NULL);
  pthread_join(thread, NULL);
  outside_stream_channels(1, channel, sizeof channel);
  expect_text(channel, "", "no app after eviction");
  outside_stream_note(OUTSIDE_STREAM_FOR_RECORDING);
  char message[160];
  outside_stream_take_message(message, sizeof message);
  expect_text(message, "Live TV in Plex or Jellyfin stopped for a recording", "app message");
  close(pair[0]);
  close(pair[1]);
}

static void test_web_app_close(void) {
  int pair[2];
  socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
  pthread_t thread;
  pthread_create(&thread, NULL, hold_thread, &pair[1]);
  wait_until_active(1);
  close(pair[0]);
  pthread_join(thread, NULL);
  expect_number(outside_stream_active(), 0, "inactive after the web app closes");
  char message[160];
  expect_number(outside_stream_take_message(message, sizeof message), 0,
    "no message when the viewer stops");
  close(pair[1]);
}

struct holder {
  int pair[2];
  char path[96];
  pthread_t thread;
};

static void *holder_thread(void *argument) {
  struct holder *holder = argument;
  outside_stream_hold(holder->pair[1], holder->path);
  shutdown(holder->pair[1], SHUT_RDWR);
  return NULL;
}

static void start_holder(struct holder *holder, const char *channel, int in_app) {
  socketpair(AF_UNIX, SOCK_STREAM, 0, holder->pair);
  snprintf(holder->path, sizeof holder->path, "/outside-stream?channel=%s%s HTTP/1.0", channel,
    in_app ? "&app=1" : "");
  pthread_create(&holder->thread, NULL, holder_thread, holder);
  char reply[64];
  recv(holder->pair[0], reply, sizeof reply, 0);
}

static void end_holder(struct holder *holder) {
  shutdown(holder->pair[0], SHUT_RDWR);
  pthread_join(holder->thread, NULL);
  close(holder->pair[0]);
  close(holder->pair[1]);
}

static void test_several_holds(void) {
  struct holder holders[3];
  start_holder(&holders[0], "ABC", 1);
  start_holder(&holders[1], "Nine", 0);
  start_holder(&holders[2], "SBS", 1);
  char channels[64];
  outside_stream_channels(1, channels, sizeof channels);
  expect_text(channels, "ABC, SBS", "both apps play");
  outside_stream_channels(0, channels, sizeof channels);
  expect_text(channels, "Nine", "the other screen plays");
  cJSON *subscriptions = cJSON_Parse("{\"entries\":["
    "{\"channel\":\"ABC\",\"service\":\"IPTV #1/Freetvbox/226.500 MHz/ABC\"},"
    "{\"channel\":\"Nine\",\"service\":\"IPTV #1/Freetvbox/191.625 MHz/9\"},"
    "{\"channel\":\"SBS\",\"service\":\"IPTV #1/Freetvbox/177.500 MHz/SBS\"}]}");
  static const char *const apps_left[] = {"ABC", "", ""};
  static const char *const screens_left[] = {"Nine", "Nine", ""};
  static const int stopped_order[] = {2, 0, 1};
  for (int i = 0; i < 3; i++) {
    expect_number(outside_stream_evict(OUTSIDE_STREAM_FOR_RECORDING, subscriptions), 1,
      "one stream stops for each recording");
    end_holder(&holders[stopped_order[i]]);
    outside_stream_channels(1, channels, sizeof channels);
    expect_text(channels, apps_left[i], "the apps that play on");
    outside_stream_channels(0, channels, sizeof channels);
    expect_text(channels, screens_left[i], "the other screen after an eviction");
  }
  expect_number(outside_stream_evict(OUTSIDE_STREAM_FOR_RECORDING, subscriptions), 0,
    "nothing is left to stop");
  cJSON_Delete(subscriptions);
}

static void test_full(void) {
  struct holder holders[OUTSIDE_STREAM_LIMIT];
  for (int i = 0; i < OUTSIDE_STREAM_LIMIT; i++) start_holder(&holders[i], "ABC", 1);
  int pair[2];
  socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
  outside_stream_hold(pair[1], "/outside-stream?channel=SBS&app=1 HTTP/1.0");
  char reply[64] = "";
  recv(pair[0], reply, sizeof reply - 1, 0);
  expect_number(!strncmp(reply, "HTTP/1.0 503", 12), 1, "one hold too many is refused");
  close(pair[0]);
  close(pair[1]);
  char channels[24];
  outside_stream_channels(1, channels, sizeof channels);
  expect_text(channels, "ABC, ABC, ABC, ABC, ABC", "names that do not fit are left out");
  expect_number(outside_stream_evict(OUTSIDE_STREAM_FOR_TV, NULL), OUTSIDE_STREAM_LIMIT,
    "without the recorder's list every stream stops");
  for (int i = 0; i < OUTSIDE_STREAM_LIMIT; i++) end_holder(&holders[i]);
  expect_number(outside_stream_active(), 0, "all holds end");
}

static void test_sharing_switch(void) {
  char folder[] = "/tmp/freetvbox-sharing-XXXXXX";
  if (!mkdtemp(folder)) return;
  char marker[96];
  snprintf(marker, sizeof marker, "%s/dlna-disabled", folder);
  recording_sharing_use_marker(marker);
  expect_number(recording_sharing_on(), 1, "sharing on without the marker");
  expect_number(recording_sharing_set(0), 0, "switch off");
  expect_number(recording_sharing_on(), 0, "sharing off with the marker");
  expect_number(recording_sharing_set(1), 0, "switch on");
  expect_number(recording_sharing_on(), 1, "sharing on again");
  expect_number(recording_sharing_set(1), 0, "switch on twice");
  rmdir(folder);
}

static void *hold_thread(void *argument) {
  outside_stream_hold(*(int *)argument, "/outside-stream?channel=9HD%20Sydney HTTP/1.0");
  return NULL;
}

static void wait_until_active(int wanted) {
  for (int i = 0; i < 200 && outside_stream_active() != wanted; i++) usleep(5000);
}

static void expect_text(const char *got, const char *wanted, const char *test) {
  if (!strcmp(got, wanted)) return;
  printf("FAIL %s: wanted \"%s\", got \"%s\"\n", test, wanted, got);
  failures++;
}

static void expect_number(int got, int wanted, const char *test) {
  if (got == wanted) return;
  printf("FAIL %s: wanted %d, got %d\n", test, wanted, got);
  failures++;
}
