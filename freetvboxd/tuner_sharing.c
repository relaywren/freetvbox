#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include "cjson/cJSON.h"
#include "tuner_sharing.h"

#define PEER_QUERY TUNER_SHARING_PATH "?peer="
#define HASH_START 2166136261u
#define HASH_STEP 16777619u
#define ID_SEED "freetvbox"

static uint32_t hash_text(uint32_t hash, const char *text);
static unsigned id_checksum(uint32_t id);

unsigned tuner_sharing_peer_of(const char *path) {
  if (strncmp(path, PEER_QUERY, strlen(PEER_QUERY))) return 0;
  const char *start = path + strlen(PEER_QUERY);
  const size_t length = strcspn(start, " &");
  char text[INET_ADDRSTRLEN];
  if (!length || length >= sizeof text) return 0;
  memcpy(text, start, length);
  text[length] = 0;
  struct in_addr address;
  return inet_pton(AF_INET, text, &address) == 1 ? ntohl(address.s_addr) : 0;
}

uint32_t tuner_sharing_device_id(const char *mac) {
  const uint32_t id = hash_text(hash_text(HASH_START, ID_SEED), mac) & ~0xfu;
  return id | id_checksum(id);
}

int tuner_sharing_id_valid(uint32_t id) {
  return id_checksum(id) == 0;
}

char *tuner_sharing_json(const struct tuner_sharing_state *state) {
  char id[9];
  snprintf(id, sizeof id, "%08X", (unsigned)tuner_sharing_device_id(state->mac));
  cJSON *json = cJSON_CreateObject();
  cJSON_AddBoolToObject(json, "on", state->on);
  cJSON_AddBoolToObject(json, "allowed", state->on && state->allowed);
  cJSON_AddNumberToObject(json, "tuners", tuner_sharing_count(state->tuners));
  cJSON_AddStringToObject(json, "name", state->name);
  cJSON_AddStringToObject(json, "device_id", id);
  char *text = cJSON_PrintUnformatted(json);
  cJSON_Delete(json);
  return text;
}

static uint32_t hash_text(uint32_t hash, const char *text) {
  for (const unsigned char *at = (const unsigned char *)text; *at; at++) {
    hash = (hash ^ *at) * HASH_STEP;
  }
  return hash;
}

static unsigned id_checksum(uint32_t id) {
  static const unsigned char odd_digits[16] = {
    0xa, 0x5, 0xf, 0x6, 0x7, 0xc, 0x1, 0xb, 0x9, 0x2, 0x8, 0xd, 0x4, 0x3, 0xe, 0x0,
  };
  unsigned checksum = 0;
  for (int shift = 28; shift >= 0; shift -= 8) {
    checksum ^= odd_digits[(id >> shift) & 0xf];
    checksum ^= (id >> (shift - 4)) & 0xf;
  }
  return checksum;
}
