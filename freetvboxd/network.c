#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "cjson/cJSON.h"
#include "fixed_address.h"
#include "network.h"

#define CHECK_SECONDS 3
#define ETHERNET_CARRIER "/sys/class/net/eth0/carrier"
#define ETHERNET_ADDRESS "/tmp/freetvbox-dhcp/eth0/address"
#define WIFI_INTERFACE "/sys/class/net/wlan0"
#define UNASSOCIATED_BSSID "00:00:00:00:00:00"
#define WL_LINE_SIZE 256

static struct ui_network current;
static pthread_mutex_t network_lock = PTHREAD_MUTEX_INITIALIZER;

static void *watch_thread(void *argument);
static void measure(struct ui_network *network);
static int ethernet_active(void);
static int wifi_associated(void);
static void read_wifi(struct ui_network *network);
static void read_address(const char *path, char *out, size_t size);
static int run_line(const char *command, char *out, size_t size);
static int first_line(const char *path, char *out, size_t size);
static int next_ssid_byte(const char **cursor, const char *end);
static int hex_value(char digit);

int network_start(void) {
  pthread_t thread;
  if (pthread_create(&thread, NULL, watch_thread, NULL)) return 1;
  pthread_detach(thread);
  return 0;
}

void network_copy(struct ui_network *network) {
  pthread_mutex_lock(&network_lock);
  *network = current;
  pthread_mutex_unlock(&network_lock);
}

void network_describe_json(char *out, size_t size) {
  struct ui_network network;
  network_copy(&network);
  cJSON *root = cJSON_CreateObject();
  cJSON_AddStringToObject(root, "kind", network_kind_name(network.kind));
  cJSON_AddStringToObject(root, "ssid", network.ssid);
  cJSON_AddNumberToObject(root, "rssi_dbm", network.rssi_dbm);
  cJSON_AddNumberToObject(root, "bars", network.bars);
  cJSON_AddStringToObject(root, "address", network.address);
  fixed_address_add_json(root);
  char *text = cJSON_PrintUnformatted(root);
  snprintf(out, size, "%s\n", text ? text : "{}");
  free(text);
  cJSON_Delete(root);
}

int network_bars(int rssi_dbm) {
  if (rssi_dbm >= 0) return 0;
  if (rssi_dbm >= -55) return 4;
  if (rssi_dbm >= -65) return 3;
  if (rssi_dbm >= -75) return 2;
  if (rssi_dbm >= -85) return 1;
  return 0;
}

const char *network_kind_name(enum ui_network_kind kind) {
  if (kind == UI_NETWORK_ETHERNET) return "ethernet";
  if (kind == UI_NETWORK_WIFI) return "wifi";
  return "none";
}

int network_wl_ssid(const char *line, char *out, size_t size) {
  out[0] = 0;
  const char *start = strchr(line, '"');
  const char *end = strrchr(line, '"');
  if (!start || end <= start) return 1;
  size_t length = 0;
  int unprintable = 0;
  for (const char *cursor = start + 1; cursor < end && length < size - 1;) {
    const int byte = next_ssid_byte(&cursor, end);
    unprintable |= byte < ' ' || byte == 0x7f;
    out[length++] = (char)byte;
  }
  out[length] = 0;
  if (length && !unprintable) return 0;
  out[0] = 0;
  return 1;
}

static void *watch_thread(void *argument) {
  (void)argument;
  for (;;) {
    struct ui_network fresh;
    measure(&fresh);
    pthread_mutex_lock(&network_lock);
    current = fresh;
    pthread_mutex_unlock(&network_lock);
    sleep(CHECK_SECONDS);
  }
  return NULL;
}

static void measure(struct ui_network *network) {
  memset(network, 0, sizeof *network);
  struct ui_network wifi;
  memset(&wifi, 0, sizeof wifi);
  const int associated = wifi_associated();
  if (associated) read_wifi(&wifi);
  snprintf(network->wifi_ssid, sizeof network->wifi_ssid, "%s", wifi.ssid);
  if (ethernet_active()) {
    network->kind = UI_NETWORK_ETHERNET;
    read_address(ETHERNET_ADDRESS, network->address, sizeof network->address);
    return;
  }
  if (!associated) return;
  network->kind = UI_NETWORK_WIFI;
  snprintf(network->ssid, sizeof network->ssid, "%s", wifi.ssid);
  network->rssi_dbm = wifi.rssi_dbm;
  network->bars = wifi.bars;
  read_address(NETWORK_WIFI_ADDRESS, network->address, sizeof network->address);
}

static int ethernet_active(void) {
  char carrier[8] = {0};
  if (first_line(ETHERNET_CARRIER, carrier, sizeof carrier)) return 0;
  return carrier[0] == '1' && access(ETHERNET_ADDRESS, F_OK) == 0;
}

static int wifi_associated(void) {
  if (access(WIFI_INTERFACE, F_OK) || access(NETWORK_WL, X_OK)) return 0;
  char bssid[UI_TEXT] = {0};
  if (run_line(NETWORK_WL " -i wlan0 bssid 2>/dev/null", bssid, sizeof bssid)) return 0;
  return bssid[0] && strncmp(bssid, UNASSOCIATED_BSSID, strlen(UNASSOCIATED_BSSID)) != 0;
}

static void read_wifi(struct ui_network *network) {
  char line[WL_LINE_SIZE] = {0};
  if (!run_line(NETWORK_WL " -i wlan0 ssid 2>/dev/null", line, sizeof line)) {
    network_wl_ssid(line, network->ssid, sizeof network->ssid);
  }
  if (!run_line(NETWORK_WL " -i wlan0 rssi 2>/dev/null", line, sizeof line)) {
    network->rssi_dbm = atoi(line);
  }
  network->bars = network_bars(network->rssi_dbm);
}

static void read_address(const char *path, char *out, size_t size) {
  if (first_line(path, out, size)) return;
  out[strcspn(out, "/")] = 0;
}

static int run_line(const char *command, char *out, size_t size) {
  FILE *pipe = popen(command, "r");
  if (!pipe) return 1;
  const int missing = fgets(out, (int)size, pipe) == NULL;
  pclose(pipe);
  if (missing) return 1;
  out[strcspn(out, "\r\n")] = 0;
  return 0;
}

static int first_line(const char *path, char *out, size_t size) {
  FILE *file = fopen(path, "r");
  if (!file) return 1;
  const int missing = fgets(out, (int)size, file) == NULL;
  fclose(file);
  if (missing) return 1;
  out[strcspn(out, "\r\n")] = 0;
  return 0;
}

static int next_ssid_byte(const char **cursor, const char *end) {
  const char *at = *cursor;
  const int escaped_hex = at + 3 < end && at[1] == 'x' && hex_value(at[2]) >= 0 &&
    hex_value(at[3]) >= 0;
  if (*at == '\\' && escaped_hex) {
    *cursor = at + 4;
    return hex_value(at[2]) * 16 + hex_value(at[3]);
  }
  if (*at == '\\' && at + 1 < end && at[1] == '\\') {
    *cursor = at + 2;
    return '\\';
  }
  *cursor = at + 1;
  return (unsigned char)*at;
}

static int hex_value(char digit) {
  if (digit >= '0' && digit <= '9') return digit - '0';
  if (digit >= 'a' && digit <= 'f') return digit - 'a' + 10;
  if (digit >= 'A' && digit <= 'F') return digit - 'A' + 10;
  return -1;
}
