#include <string.h>
#include "guide_grab.h"
#include "outside_stream_rules.h"

static int choose_all(const struct outside_stream *streams, int count, int *chosen);
static int stream_before(const struct outside_stream *streams, int count, int in_app,
  unsigned before);
static uint32_t frequency_of_stream(const struct outside_stream *stream,
  const cJSON *subscriptions);
static int only_streams_on(const struct outside_stream *streams, int count,
  const cJSON *subscriptions, uint32_t frequency_hz);
static int is_stream(const struct outside_stream *streams, int count, const cJSON *subscription);
static int is_recording(const cJSON *subscription);

int outside_streams_choose(const struct outside_stream *streams, int count,
  const cJSON *subscriptions, int *chosen) {
  if (!subscriptions) return choose_all(streams, count, chosen);
  uint32_t frequencies[OUTSIDE_STREAM_LIMIT] = {0};
  uint32_t freed_hz = 0;
  for (int i = 0; i < count; i++) {
    frequencies[i] = frequency_of_stream(&streams[i], subscriptions);
  }
  for (int in_app = 1; in_app >= 0 && !freed_hz; in_app--) {
    int at = stream_before(streams, count, in_app, UINT32_MAX);
    while (at >= 0 && !freed_hz) {
      const uint32_t frequency_hz = frequencies[at];
      if (frequency_hz && only_streams_on(streams, count, subscriptions, frequency_hz)) {
        freed_hz = frequency_hz;
      }
      at = stream_before(streams, count, in_app, streams[at].order);
    }
  }
  int total = 0;
  for (int i = 0; i < count; i++) {
    chosen[i] = !streams[i].stopping && (!frequencies[i] || frequencies[i] == freed_hz);
    total += chosen[i];
  }
  return total;
}

struct outside_stream_wait outside_stream_wait_start(int64_t first_try, int any) {
  return (struct outside_stream_wait){.next_try = first_try, .done = !any};
}

int outside_stream_wait_turn(const struct outside_stream_wait *wait, int64_t now) {
  return !wait->done && now >= wait->next_try;
}

void outside_stream_wait_later(struct outside_stream_wait *wait, int64_t now) {
  wait->next_try = now + OUTSIDE_STREAM_RETRY_MS;
}

int64_t outside_stream_wait_grab_cut(struct outside_stream_wait *wait, int64_t now) {
  wait->grab_cut = 1;
  wait->next_try = now + OUTSIDE_STREAM_GRAB_MS;
  return now + OUTSIDE_STREAM_HANDBACK_MS + OUTSIDE_STREAM_RETRY_MS;
}

int outside_stream_wait_stops_all(const struct outside_stream_wait *wait) {
  return wait->stopped >= OUTSIDE_STREAM_CHOSEN_TRIES;
}

int64_t outside_stream_wait_answer(struct outside_stream_wait *wait, int64_t now, int stopped) {
  wait->grab_cut = 0;
  if (!stopped) {
    wait->done = now >= wait->give_up;
    wait->next_try = wait->give_up;
    return 0;
  }
  wait->stopped++;
  wait->next_try = now + OUTSIDE_STREAM_NEXT_MS;
  wait->give_up = now + OUTSIDE_STREAM_HANDBACK_MS;
  return wait->give_up + OUTSIDE_STREAM_RETRY_MS;
}

static int choose_all(const struct outside_stream *streams, int count, int *chosen) {
  int total = 0;
  for (int i = 0; i < count; i++) {
    chosen[i] = !streams[i].stopping;
    total += chosen[i];
  }
  return total;
}

static int stream_before(const struct outside_stream *streams, int count, int in_app,
  unsigned before) {
  int newest = -1;
  for (int i = 0; i < count; i++) {
    const struct outside_stream *stream = &streams[i];
    if (stream->stopping || !stream->in_app != !in_app || stream->order >= before) continue;
    if (newest < 0 || stream->order > streams[newest].order) newest = i;
  }
  return newest;
}

static uint32_t frequency_of_stream(const struct outside_stream *stream,
  const cJSON *subscriptions) {
  const cJSON *entry;
  cJSON_ArrayForEach(entry, cJSON_GetObjectItem(subscriptions, "entries")) {
    const uint32_t frequency_hz = is_stream(stream, 1, entry) ? subscription_frequency(entry) : 0;
    if (frequency_hz) return frequency_hz;
  }
  return 0;
}

static int only_streams_on(const struct outside_stream *streams, int count,
  const cJSON *subscriptions, uint32_t frequency_hz) {
  const cJSON *entry;
  cJSON_ArrayForEach(entry, cJSON_GetObjectItem(subscriptions, "entries")) {
    if (subscription_frequency(entry) != frequency_hz) continue;
    if (!subscription_is_guide_grab(entry) && !is_stream(streams, count, entry)) return 0;
  }
  return 1;
}

static int is_stream(const struct outside_stream *streams, int count, const cJSON *subscription) {
  const cJSON *channel = cJSON_GetObjectItem(subscription, "channel");
  if (!cJSON_IsString(channel) || is_recording(subscription)) return 0;
  for (int i = 0; i < count; i++) {
    if (!strcmp(streams[i].channel, channel->valuestring)) return 1;
  }
  return 0;
}

static int is_recording(const cJSON *subscription) {
  const cJSON *title = cJSON_GetObjectItem(subscription, "title");
  return cJSON_IsString(title) &&
    !strncmp(title->valuestring, RECORDING_TITLE_PREFIX, strlen(RECORDING_TITLE_PREFIX));
}
