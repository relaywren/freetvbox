#ifndef FREETVBOX_WEB_LIVE_RELAY_H
#define FREETVBOX_WEB_LIVE_RELAY_H

#include <stddef.h>
#include "lock_watch.h"
#include "upstream.h"

#define LIVE_RELAY_PLACES 4
#define LIVE_RELAY_CHANNEL_LIMIT 128

void live_relay_configure(const struct upstream *tvheadend, const struct upstream *freetvboxd);

struct live_relay_guest {
  int (*tuners_now)(unsigned peer);
  unsigned peer;
  int tuners;
};

struct live_relay_watching {
  char screen[LIVE_RELAY_CHANNEL_LIMIT];
  char apps[LIVE_RELAY_PLACES][LIVE_RELAY_CHANNEL_LIMIT];
  int app_count;
};

int live_relay_serve(int client, const char *channel_uuid, const char *channel_name,
  const struct live_relay_guest *guest);
void live_relay_watching(struct live_relay_watching *out);

#endif
