#ifndef FREETVBOX_OUTSIDE_STREAM_RULES_H
#define FREETVBOX_OUTSIDE_STREAM_RULES_H

#include <stdint.h>
#include "cjson/cJSON.h"

#define OUTSIDE_STREAM_LIMIT 8
#define OUTSIDE_STREAM_CHANNEL_LIMIT 128
#define OUTSIDE_STREAM_GRACE_MS 500
#define OUTSIDE_STREAM_RETRY_MS 500
#define OUTSIDE_STREAM_GRAB_MS 1000
#define OUTSIDE_STREAM_NEXT_MS 3000
#define OUTSIDE_STREAM_HANDBACK_MS 6000
#define OUTSIDE_STREAM_CHOSEN_TRIES 2

struct outside_stream {
  int client;
  int in_app;
  int stopping;
  unsigned order;
  char channel[OUTSIDE_STREAM_CHANNEL_LIMIT];
};

struct outside_stream_wait {
  int64_t next_try;
  int64_t give_up;
  int grab_cut;
  int stopped;
  int done;
};

int outside_streams_choose(const struct outside_stream *streams, int count,
  const cJSON *subscriptions, int *chosen);
struct outside_stream_wait outside_stream_wait_start(int64_t first_try, int any);
int outside_stream_wait_turn(const struct outside_stream_wait *wait, int64_t now);
void outside_stream_wait_later(struct outside_stream_wait *wait, int64_t now);
int64_t outside_stream_wait_grab_cut(struct outside_stream_wait *wait, int64_t now);
int outside_stream_wait_stops_all(const struct outside_stream_wait *wait);
int64_t outside_stream_wait_answer(struct outside_stream_wait *wait, int64_t now, int stopped);

#endif
