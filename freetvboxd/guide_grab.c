#include <stdio.h>
#include <string.h>
#include "guide_grab.h"

static const cJSON *recording_on(const cJSON *subscriptions, uint32_t frequency_hz);
static int others_on(const cJSON *subscriptions, uint32_t frequency_hz);

int guide_grab_holds_every_tuner(const cJSON *subscriptions) {
  const cJSON *entries = cJSON_GetObjectItem(subscriptions, "entries");
  if (!cJSON_IsArray(entries) || !cJSON_GetArraySize(entries)) return 0;
  const cJSON *entry;
  cJSON_ArrayForEach(entry, entries) {
    if (!subscription_is_guide_grab(entry)) return 0;
  }
  return 1;
}

int subscriptions_record_on(const cJSON *subscriptions, uint32_t frequency_hz) {
  return recording_on(subscriptions, frequency_hz) != NULL;
}

int subscriptions_recording_channel_on(const cJSON *subscriptions, uint32_t frequency_hz,
  char *channel, size_t size) {
  const cJSON *entry = recording_on(subscriptions, frequency_hz);
  const cJSON *name = entry ? cJSON_GetObjectItem(entry, "channel") : NULL;
  snprintf(channel, size, "%s", cJSON_IsString(name) ? name->valuestring : "");
  return entry != NULL;
}

static const cJSON *recording_on(const cJSON *subscriptions, uint32_t frequency_hz) {
  char mux[32];
  snprintf(mux, sizeof mux, "/%u.%03u MHz", frequency_hz / 1000000, frequency_hz / 1000 % 1000);
  const cJSON *entry;
  cJSON_ArrayForEach(entry, cJSON_GetObjectItem(subscriptions, "entries")) {
    const cJSON *title = cJSON_GetObjectItem(entry, "title");
    const cJSON *service = cJSON_GetObjectItem(entry, "service");
    const size_t prefix = strlen(RECORDING_TITLE_PREFIX);
    const int recording = cJSON_IsString(title) &&
      !strncmp(title->valuestring, RECORDING_TITLE_PREFIX, prefix);
    if (recording && cJSON_IsString(service) && strstr(service->valuestring, mux)) return entry;
  }
  return NULL;
}

uint32_t subscriptions_grab_only_frequency(const cJSON *subscriptions) {
  const cJSON *entry;
  cJSON_ArrayForEach(entry, cJSON_GetObjectItem(subscriptions, "entries")) {
    if (!subscription_is_guide_grab(entry)) continue;
    const uint32_t frequency_hz = subscription_frequency(entry);
    if (frequency_hz && !others_on(subscriptions, frequency_hz)) return frequency_hz;
  }
  return 0;
}

uint32_t subscription_frequency(const cJSON *subscription) {
  const cJSON *service = cJSON_GetObjectItem(subscription, "service");
  if (!cJSON_IsString(service)) return 0;
  const char *mhz = strstr(service->valuestring, " MHz");
  const char *start = mhz;
  while (start > service->valuestring && start[-1] != '/') start--;
  unsigned whole = 0;
  unsigned thousandths = 0;
  if (!mhz || sscanf(start, "%u.%3u MHz", &whole, &thousandths) != 2) return 0;
  return whole * 1000000U + thousandths * 1000U;
}

static int others_on(const cJSON *subscriptions, uint32_t frequency_hz) {
  const cJSON *entry;
  cJSON_ArrayForEach(entry, cJSON_GetObjectItem(subscriptions, "entries")) {
    if (!subscription_is_guide_grab(entry) && subscription_frequency(entry) == frequency_hz) return 1;
  }
  return 0;
}

int subscription_is_guide_grab(const cJSON *subscription) {
  const cJSON *title = cJSON_GetObjectItem(subscription, "title");
  return cJSON_IsString(title) && !strcmp(title->valuestring, GUIDE_GRAB_TITLE);
}
