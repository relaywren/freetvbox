#include <stdio.h>
#include <string.h>
#include "outside_stream_rules.h"

#define ON(channel, mhz) \
  "{\"title\":\"HTTP\",\"channel\":\"" channel "\",\"service\":\"IPTV #1/Freetvbox/" mhz " MHz/x\"}"
#define RECORDS(channel, mhz) \
  "{\"title\":\"DVR: News\",\"channel\":\"" channel "\",\"service\":\"IPTV #1/Freetvbox/" mhz \
  " MHz/x\"}"
#define GRAB(mhz) "{\"title\":\"epggrab\",\"service\":\"IPTV #1/Freetvbox/" mhz " MHz/x\"}"
#define LIST(entries) "{\"entries\":[" entries "]}"
#define FREE_AFTER_MS 700
#define TICK_MS 100

struct simulated_box {
  int guests;
  int guests_that_help;
  int free_at;
};

static int failures;

static void expect(int condition, const char *name) {
  if (condition) return;
  printf("FAIL %s\n", name);
  failures++;
}

static struct outside_stream stream(const char *channel, int in_app, unsigned order) {
  struct outside_stream made = {.client = (int)order, .in_app = in_app, .order = order};
  snprintf(made.channel, sizeof made.channel, "%s", channel);
  return made;
}

static void expect_choice(const struct outside_stream *streams, int count, const char *json,
  const char *wanted, const char *name) {
  int chosen[OUTSIDE_STREAM_LIMIT] = {0};
  char got[OUTSIDE_STREAM_LIMIT + 1] = "";
  cJSON *subscriptions = json ? cJSON_Parse(json) : NULL;
  outside_streams_choose(streams, count, subscriptions, chosen);
  cJSON_Delete(subscriptions);
  for (int i = 0; i < count; i++) got[i] = chosen[i] ? 'x' : '-';
  if (strcmp(got, wanted)) printf("%s: wanted %s, got %s\n", name, wanted, got);
  expect(!strcmp(got, wanted), name);
}

static void test_choice(void) {
  struct outside_stream streams[] = {
    stream("ABC", 1, 1), stream("Nine", 1, 2), stream("SBS", 0, 3), stream("Seven", 1, 4),
  };
  const char *apart = LIST(ON("ABC", "226.500") "," ON("Nine", "191.625") ","
    ON("SBS", "184.500") "," ON("Seven", "177.500"));
  expect_choice(streams, 4, apart, "---x", "the newest app stops first");
  streams[3].stopping = 1;
  expect_choice(streams, 4, apart, "-x--", "a second recording stops the next app");
  streams[1].stopping = 1;
  expect_choice(streams, 4, apart, "x---", "a third recording stops the last app");
  streams[0].stopping = 1;
  expect_choice(streams, 4, apart, "--x-", "the other screen stops last");
  streams[2].stopping = 1;
  expect_choice(streams, 4, apart, "----", "nothing is left to stop");
  streams[0].stopping = streams[1].stopping = streams[2].stopping = streams[3].stopping = 0;
  expect_choice(streams, 4, LIST(ON("ABC", "226.500") "," ON("Nine", "177.500") ","
    ON("SBS", "184.500") "," ON("Seven", "177.500")), "-x-x",
    "two apps on one frequency stop together, because one alone frees no tuner");
  expect_choice(streams, 4, LIST(ON("ABC", "226.500") "," ON("Nine", "191.625") ","
    ON("SBS", "184.500") "," ON("Seven", "177.500") "," RECORDS("Seven", "177.500")), "-x--",
    "an app that shares the frequency of a recording plays on");
  expect_choice(streams, 1, LIST(ON("ABC", "226.500") "," RECORDS("ABC NEWS", "226.500")), "-",
    "nothing stops when no stream has a tuner of its own");
  expect_choice(streams, 1, LIST(ON("ABC", "226.500") "," GRAB("226.500")), "x",
    "an app stops when only a guide grab shares its frequency");
  expect_choice(streams, 4, LIST(ON("ABC", "226.500") "," ON("Nine", "191.625") ","
    ON("SBS", "184.500")), "-x-x", "an app with no known frequency stops too");
  expect_choice(streams, 4, "{}", "xxxx", "no list of streams stops every app");
  expect_choice(streams, 4, NULL, "xxxx", "no answer from the recorder stops every app");
}

static int recording_start_ms(struct simulated_box box) {
  struct outside_stream_wait wait = outside_stream_wait_start(OUTSIDE_STREAM_GRACE_MS, 1);
  for (int now = 0; now < 30000; now += TICK_MS) {
    if (box.free_at && now >= box.free_at) return now;
    if (wait.done) return -now;
    if (!outside_stream_wait_turn(&wait, now)) continue;
    const int stopped = outside_stream_wait_stops_all(&wait) ? box.guests : box.guests > 0;
    box.guests -= stopped;
    const int helped = box.guests < box.guests_that_help;
    if (stopped && helped && !box.free_at) box.free_at = now + FREE_AFTER_MS;
    outside_stream_wait_answer(&wait, now, stopped);
  }
  return 0;
}

static void test_wait(void) {
  struct outside_stream_wait none = outside_stream_wait_start(0, 0);
  expect(none.done && !outside_stream_wait_turn(&none, 100), "no guest: live TV is asked at once");
  struct outside_stream_wait wait = outside_stream_wait_start(500, 1);
  expect(!outside_stream_wait_turn(&wait, 499), "a stream that ends by itself gets a moment");
  expect(outside_stream_wait_turn(&wait, 500), "then a guest stops");
  outside_stream_wait_later(&wait, 500);
  expect(!outside_stream_wait_turn(&wait, 900) && !wait.done,
    "no recording yet: asked again later");
  expect(outside_stream_wait_turn(&wait, 1000), "asked again");
  const int64_t deadline = outside_stream_wait_answer(&wait, 1000, 1);
  expect(deadline > 1000 + OUTSIDE_STREAM_HANDBACK_MS, "the recording waits for the tuner");
  expect(!outside_stream_wait_turn(&wait, 3999) && outside_stream_wait_turn(&wait, 4000),
    "the next guest stops when the first one did not help");
  expect(!outside_stream_wait_stops_all(&wait), "the second try stops only the next guest");
  const int64_t later = outside_stream_wait_answer(&wait, 4000, 1);
  expect(outside_stream_wait_stops_all(&wait), "the third try stops every guest that is left");
  expect(outside_stream_wait_turn(&wait, 7000), "a guide grab that is left is found");
  expect(outside_stream_wait_grab_cut(&wait, 7000) > 8000 && wait.grab_cut, "the grab stops");
  expect(!outside_stream_wait_turn(&wait, 7999) && outside_stream_wait_turn(&wait, 8000),
    "its tuner gets a moment");
  outside_stream_wait_answer(&wait, 8000, 0);
  expect(!wait.done && !wait.grab_cut && !outside_stream_wait_turn(&wait, 9999),
    "live TV is not asked while a stopped guest can still give its tuner back");
  expect(outside_stream_wait_turn(&wait, 10000) && later > 10000,
    "the last try comes before the deadline");
  outside_stream_wait_answer(&wait, 10000, 0);
  expect(wait.done && wait.stopped, "then live TV is asked");
}

static void test_recording_starts(void) {
  for (int guests = 1; guests <= 4; guests++) {
    for (int turn = 0; turn < 2; turn++) {
      const int at = recording_start_ms((struct simulated_box){guests, guests, 0});
      expect(at == OUTSIDE_STREAM_GRACE_MS + FREE_AFTER_MS, "one guest gives its tuner back");
    }
  }
  const int second = recording_start_ms((struct simulated_box){4, 1, 0});
  expect(second > 0 &&
    second <= OUTSIDE_STREAM_GRACE_MS + 2 * OUTSIDE_STREAM_NEXT_MS + FREE_AFTER_MS,
    "every guest stops when the first two did not help");
  const int taken = recording_start_ms((struct simulated_box){3, 2, 0});
  expect(taken == OUTSIDE_STREAM_GRACE_MS + OUTSIDE_STREAM_NEXT_MS + FREE_AFTER_MS,
    "one more guest stops when another recording took the first tuner");
  const int by_itself = recording_start_ms((struct simulated_box){4, 0, 300});
  expect(by_itself == 300, "a tuner that is free at once stops no guest");
  expect(recording_start_ms((struct simulated_box){4, 0, 0}) < 0, "no help: live TV is asked");
}

int main(void) {
  test_choice();
  test_wait();
  test_recording_starts();
  if (failures) return 1;
  printf("outside_stream_rules_test: all passed\n");
  return 0;
}
