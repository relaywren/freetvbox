#ifndef FREETVBOX_TUNER_SHARING_H
#define FREETVBOX_TUNER_SHARING_H

#include <stddef.h>
#include <stdint.h>

#define TUNER_SHARING_PATH "/tuner-sharing"
#define TUNER_SHARING_DEFAULT 1
#define TUNER_SHARING_CHOICES {1, 2, 3, 4}

struct tuner_sharing_state {
  int on;
  int tuners;
  int allowed;
  const char *name;
  const char *mac;
};

static inline int tuner_sharing_count(int value) {
  static const int choices[] = TUNER_SHARING_CHOICES;
  for (size_t i = 0; i < sizeof choices / sizeof choices[0]; i++) {
    if (choices[i] == value) return value;
  }
  return TUNER_SHARING_DEFAULT;
}

unsigned tuner_sharing_peer_of(const char *path);
uint32_t tuner_sharing_device_id(const char *mac);
int tuner_sharing_id_valid(uint32_t id);
char *tuner_sharing_json(const struct tuner_sharing_state *state);

#endif
