#ifndef FREETVBOX_OUTSIDE_STREAM_H
#define FREETVBOX_OUTSIDE_STREAM_H

#include <stddef.h>
#include "cjson/cJSON.h"

enum outside_stream_reason {
  OUTSIDE_STREAM_FOR_TV,
  OUTSIDE_STREAM_FOR_RECORDING,
};

void outside_stream_hold(int client, const char *path);
int outside_stream_active(void);
int outside_stream_evict(enum outside_stream_reason reason, const cJSON *subscriptions);
void outside_stream_note(enum outside_stream_reason reason);
void outside_stream_channels(int in_app, char *out, size_t size);
int outside_stream_take_message(char *out, size_t size);
void outside_stream_channel_of(const char *path, char *out, size_t size);

#endif
