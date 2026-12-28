#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tuner_sharing.h"

static int failures;

static void expect(int condition, const char *name) {
  if (condition) return;
  printf("FAIL %s\n", name);
  failures++;
}

static void expect_json(int on, int allowed, const char *part, const char *name) {
  const struct tuner_sharing_state state = {on, 3, allowed, "Mum's \"box\"", "02:00:00:00:00:01"};
  char *json = tuner_sharing_json(&state);
  expect(json && strstr(json, part), name);
  free(json);
}

static void test_device_id(void) {
  const uint32_t id = tuner_sharing_device_id("02:00:00:00:00:01");
  expect(id == tuner_sharing_device_id("02:00:00:00:00:01"), "the id is the same each time");
  expect(id != tuner_sharing_device_id("02:00:00:00:00:02"), "another box gets another id");
  expect(!tuner_sharing_id_valid(id ^ 1), "a changed digit fails the check");
  for (int box = 0; box < 256; box++) {
    char mac[18];
    snprintf(mac, sizeof mac, "02:00:00:00:00:%02x", box);
    if (!tuner_sharing_id_valid(tuner_sharing_device_id(mac))) expect(0, "every id passes the check");
  }
}

static void test_known_id_checks(void) {
  expect(tuner_sharing_id_valid(0x101ADD2B), "an id with a right check digit passes");
  expect(!tuner_sharing_id_valid(0x12345678), "12345678 fails");
}

static void test_peer(void) {
  expect(tuner_sharing_peer_of("/tuner-sharing?peer=192.168.1.4 HTTP/1.0") == 0xc0a80104,
    "a peer address is read");
  expect(!tuner_sharing_peer_of("/tuner-sharing HTTP/1.0"), "no peer is no address");
  expect(!tuner_sharing_peer_of("/tuner-sharing?peer= HTTP/1.0"), "an empty peer is no address");
  expect(!tuner_sharing_peer_of("/tuner-sharing?peer=192.168.1 HTTP/1.0"), "a short peer fails");
  expect(!tuner_sharing_peer_of("/tuner-sharing?peer=192.168.100.1000000 HTTP/1.0"),
    "a long peer fails");
}

int main(void) {
  test_device_id();
  test_known_id_checks();
  test_peer();
  expect_json(1, 1, "\"on\":true,\"allowed\":true", "on for a home device");
  expect_json(1, 0, "\"on\":true,\"allowed\":false", "on, but not for this device");
  expect_json(0, 1, "\"on\":false,\"allowed\":false", "off allows nobody");
  expect_json(1, 1, "\"tuners\":3", "the number of shared tuners");
  for (int count = 1; count <= 4; count++) {
    expect(tuner_sharing_count(count) == count, "1 to 4 fit");
  }
  expect(tuner_sharing_count(0) == 1 && tuner_sharing_count(5) == 1 && tuner_sharing_count(-2) == 1,
    "any other count is 1");
  expect_json(1, 1, "Mum's \\\"box\\\"", "the name is escaped");
  if (failures) return 1;
  printf("tuner sharing tests passed\n");
  return 0;
}
