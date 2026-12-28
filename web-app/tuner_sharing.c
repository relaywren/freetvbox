#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include "../freetvboxd/cjson/cJSON.h"
#include "../freetvboxd/tuner_sharing.h"
#include "guide_api.h"
#include "live_relay.h"
#include "media.h"
#include "tuner_sharing.h"
#include "upstream.h"

#define STREAM_PREFIX "/tuner/"
#define STREAM_SUFFIX ".ts"
#define MODEL "Freetvbox"
#define FIRMWARE_VERSION "1"
#define CHANNEL_LIMIT 200
#define UUID_HEX 32
#define NAME_LIMIT 128
#define BASE_LIMIT 160
#define NO_CHANNELS "No response from the TV service"

struct sharing {
  int on;
  int allowed;
  int tuners;
  char name[NAME_LIMIT];
  char device_id[16];
};

struct shared_channels {
  struct tv_channel *list;
  int count;
};

static struct api_config settings;

static int answer(int client, const struct http_request *request, const struct sharing *sharing);
static int known_path(const char *path);
static unsigned peer_of(int client);
static int read_sharing(unsigned peer, struct sharing *sharing);
static int reply_discover(int client, const struct http_request *request,
  const struct sharing *sharing);
static int reply_device(int client, const struct http_request *request,
  const struct sharing *sharing);
static int reply_lineup(int client, const struct http_request *request);
static int reply_lineup_status(int client);
static int reply_stream(int client, const struct http_request *request,
  const struct sharing *sharing);
static int tuners_now(unsigned peer);
static int tuners_in(const cJSON *json);
static int read_shared_channels(struct shared_channels *shared);
static void add_listed(cJSON *left_out, const cJSON *list);
static int listed(const cJSON *uuids, const char *uuid);
static int uuid_of_stream(const char *path, char uuid[UUID_HEX + 1]);
static void escape_xml(const char *text, char *out, size_t size);
static cJSON *box_json(const char *path);
static int reply_json(int client, cJSON *json);
static int refuse(int client, int status, const char *message);

void tuner_sharing_configure(const struct api_config *config) {
  settings = *config;
}

int tuner_sharing_route(int client, const struct http_request *request) {
  if (!known_path(request->path)) return 0;
  struct sharing sharing;
  if (read_sharing(peer_of(client), &sharing)) {
    return refuse(client, 503, "No response from the box");
  }
  if (!sharing.on) return refuse(client, 404, "Not found");
  if (!sharing.allowed) return refuse(client, 403, "Use this from the home network");
  return answer(client, request, &sharing);
}

static int answer(int client, const struct http_request *request, const struct sharing *sharing) {
  const int posts = !strcmp(request->method, "POST");
  if (!strcmp(request->path, "/lineup.post")) {
    return posts ? reply_json(client, cJSON_CreateObject()) : refuse(client, 405, "POST only");
  }
  if (strcmp(request->method, "GET")) return refuse(client, 405, "GET only");
  if (!strcmp(request->path, "/discover.json")) return reply_discover(client, request, sharing);
  if (!strcmp(request->path, "/device.xml")) return reply_device(client, request, sharing);
  if (!strcmp(request->path, "/lineup.json")) return reply_lineup(client, request);
  if (!strcmp(request->path, "/lineup_status.json")) return reply_lineup_status(client);
  return reply_stream(client, request, sharing);
}

static int known_path(const char *path) {
  static const char *const paths[] = {
    "/discover.json", "/device.xml", "/lineup.json", "/lineup_status.json", "/lineup.post",
  };
  for (size_t i = 0; i < sizeof paths / sizeof paths[0]; i++) {
    if (!strcmp(path, paths[i])) return 1;
  }
  return !strncmp(path, STREAM_PREFIX, strlen(STREAM_PREFIX));
}

static unsigned peer_of(int client) {
  struct sockaddr_in peer = {0};
  socklen_t size = sizeof peer;
  if (getpeername(client, (struct sockaddr *)&peer, &size) || peer.sin_family != AF_INET) return 0;
  return ntohl(peer.sin_addr.s_addr);
}

static int read_sharing(unsigned peer, struct sharing *sharing) {
  char path[64];
  snprintf(path, sizeof path, "/tuner-sharing?peer=%u.%u.%u.%u", peer >> 24, peer >> 16 & 255,
    peer >> 8 & 255, peer & 255);
  cJSON *json = box_json(path);
  const cJSON *on = cJSON_GetObjectItem(json, "on");
  const cJSON *name = cJSON_GetObjectItem(json, "name");
  const cJSON *id = cJSON_GetObjectItem(json, "device_id");
  const int known = cJSON_IsBool(on) && cJSON_IsString(name) && cJSON_IsString(id);
  if (known) {
    sharing->on = cJSON_IsTrue(on);
    sharing->allowed = cJSON_IsTrue(cJSON_GetObjectItem(json, "allowed"));
    sharing->tuners = tuners_in(json);
    snprintf(sharing->name, sizeof sharing->name, "%s", name->valuestring);
    snprintf(sharing->device_id, sizeof sharing->device_id, "%s", id->valuestring);
  }
  cJSON_Delete(json);
  return known ? 0 : -1;
}

static int reply_discover(int client, const struct http_request *request,
  const struct sharing *sharing) {
  char base[BASE_LIMIT];
  media_base_url(client, request, base, sizeof base);
  char lineup[BASE_LIMIT + 16];
  snprintf(lineup, sizeof lineup, "%s/lineup.json", base);
  cJSON *json = cJSON_CreateObject();
  cJSON_AddStringToObject(json, "FriendlyName", sharing->name);
  cJSON_AddStringToObject(json, "Manufacturer", MODEL);
  cJSON_AddStringToObject(json, "ModelNumber", MODEL);
  cJSON_AddStringToObject(json, "FirmwareName", "freetvbox");
  cJSON_AddStringToObject(json, "FirmwareVersion", FIRMWARE_VERSION);
  cJSON_AddStringToObject(json, "DeviceID", sharing->device_id);
  cJSON_AddStringToObject(json, "DeviceAuth", "");
  cJSON_AddStringToObject(json, "BaseURL", base);
  cJSON_AddStringToObject(json, "LineupURL", lineup);
  cJSON_AddNumberToObject(json, "TunerCount", sharing->tuners);
  return reply_json(client, json);
}

static int reply_device(int client, const struct http_request *request,
  const struct sharing *sharing) {
  char base[BASE_LIMIT];
  media_base_url(client, request, base, sizeof base);
  char name[NAME_LIMIT * 6];
  escape_xml(sharing->name, name, sizeof name);
  char xml[2048];
  const int length = snprintf(xml, sizeof xml,
    "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
    "<root xmlns=\"urn:schemas-upnp-org:device-1-0\">"
    "<specVersion><major>1</major><minor>0</minor></specVersion>"
    "<URLBase>%s</URLBase><device>"
    "<deviceType>urn:schemas-upnp-org:device:MediaServer:1</deviceType>"
    "<friendlyName>%s</friendlyName><manufacturer>" MODEL "</manufacturer>"
    "<modelName>" MODEL "</modelName><modelNumber>" MODEL "</modelNumber>"
    "<serialNumber>%s</serialNumber><UDN>uuid:%s-0000-5000-8000-667265657476</UDN>"
    "</device></root>\n", base, name, sharing->device_id, sharing->device_id);
  http_reply(client, 200, "application/xml; charset=utf-8", "Cache-Control: no-store\r\n", xml,
    (size_t)length);
  return 200;
}

static int reply_lineup(int client, const struct http_request *request) {
  struct shared_channels shared;
  if (read_shared_channels(&shared)) return refuse(client, 503, NO_CHANNELS);
  char base[BASE_LIMIT];
  media_base_url(client, request, base, sizeof base);
  cJSON *lineup = cJSON_CreateArray();
  for (int i = 0; i < shared.count; i++) {
    const struct tv_channel *channel = &shared.list[i];
    char number[16];
    char url[BASE_LIMIT + 64];
    snprintf(number, sizeof number, "%d", channel->number);
    snprintf(url, sizeof url, "%s" STREAM_PREFIX "%s" STREAM_SUFFIX, base, channel->uuid);
    cJSON *entry = cJSON_CreateObject();
    cJSON_AddStringToObject(entry, "GuideNumber", number);
    cJSON_AddStringToObject(entry, "GuideName", channel->name);
    if (channel->hd) cJSON_AddNumberToObject(entry, "HD", 1);
    cJSON_AddStringToObject(entry, "URL", url);
    cJSON_AddItemToArray(lineup, entry);
  }
  free(shared.list);
  return reply_json(client, lineup);
}

static int reply_lineup_status(int client) {
  static const char *const sources[] = {"Antenna"};
  cJSON *json = cJSON_CreateObject();
  cJSON_AddNumberToObject(json, "ScanInProgress", 0);
  cJSON_AddNumberToObject(json, "ScanPossible", 0);
  cJSON_AddStringToObject(json, "Source", sources[0]);
  cJSON_AddItemToObject(json, "SourceList", cJSON_CreateStringArray(sources, 1));
  return reply_json(client, json);
}

static int reply_stream(int client, const struct http_request *request,
  const struct sharing *sharing) {
  char uuid[UUID_HEX + 1];
  if (uuid_of_stream(request->path, uuid)) return refuse(client, 404, "No channel with that id");
  struct shared_channels shared;
  if (read_shared_channels(&shared)) return refuse(client, 503, NO_CHANNELS);
  char name[NAME_LIMIT] = "";
  for (int i = 0; i < shared.count; i++) {
    if (!strcmp(shared.list[i].uuid, uuid)) {
      snprintf(name, sizeof name, "%s", shared.list[i].name);
    }
  }
  free(shared.list);
  if (!name[0]) return refuse(client, 404, "No channel with that id");
  const int refused = media_parental_refusal(client, "channel", uuid);
  if (refused) return refused;
  const struct live_relay_guest guest = {tuners_now, peer_of(client), sharing->tuners};
  return live_relay_serve(client, uuid, name, &guest);
}

static int tuners_now(unsigned peer) {
  struct sharing sharing;
  const int allowed = !read_sharing(peer, &sharing) && sharing.on && sharing.allowed;
  return allowed ? sharing.tuners : 0;
}

static int tuners_in(const cJSON *json) {
  const cJSON *tuners = cJSON_GetObjectItem(json, "tuners");
  return cJSON_IsNumber(tuners) ? tuner_sharing_count(tuners->valueint) : TUNER_SHARING_DEFAULT;
}

static int read_shared_channels(struct shared_channels *shared) {
  cJSON *hidden = box_json("/channels/hidden");
  cJSON *parental = box_json("/parental");
  const cJSON *hidden_list = cJSON_GetObjectItem(hidden, "channels");
  const cJSON *blocked_list = cJSON_GetObjectItem(parental, "blocked_channels");
  const cJSON *active = cJSON_GetObjectItem(parental, "active");
  const int known = cJSON_IsArray(hidden_list) && cJSON_IsArray(blocked_list) &&
    cJSON_IsBool(active);
  cJSON *left_out = cJSON_CreateArray();
  add_listed(left_out, hidden_list);
  if (cJSON_IsTrue(active)) add_listed(left_out, blocked_list);
  cJSON_Delete(hidden);
  cJSON_Delete(parental);
  shared->list = known ? malloc(sizeof *shared->list * CHANNEL_LIMIT) : NULL;
  const int found = shared->list ? guide_api_tv_channels(shared->list, CHANNEL_LIMIT) : -1;
  shared->count = 0;
  for (int i = 0; i < found; i++) {
    const struct tv_channel channel = shared->list[i];
    if (channel.radio || channel.number <= 0 || listed(left_out, channel.uuid)) continue;
    shared->list[shared->count++] = channel;
  }
  cJSON_Delete(left_out);
  if (found >= 0) return 0;
  free(shared->list);
  shared->list = NULL;
  return -1;
}

static void add_listed(cJSON *left_out, const cJSON *list) {
  const cJSON *item;
  cJSON_ArrayForEach(item, list) {
    if (cJSON_IsString(item)) cJSON_AddItemToArray(left_out, cJSON_CreateString(item->valuestring));
  }
}

static int listed(const cJSON *uuids, const char *uuid) {
  const cJSON *item;
  cJSON_ArrayForEach(item, uuids) {
    if (!strcmp(item->valuestring, uuid)) return 1;
  }
  return 0;
}

static int uuid_of_stream(const char *path, char uuid[UUID_HEX + 1]) {
  const char *start = path + strlen(STREAM_PREFIX);
  if (strspn(start, "0123456789abcdef") != UUID_HEX) return -1;
  if (strcmp(start + UUID_HEX, STREAM_SUFFIX)) return -1;
  memcpy(uuid, start, UUID_HEX);
  uuid[UUID_HEX] = 0;
  return 0;
}

static void escape_xml(const char *text, char *out, size_t size) {
  size_t used = 0;
  for (const char *at = text; *at && used + 7 < size; at++) {
    const char *entity = *at == '&' ? "&amp;" : *at == '<' ? "&lt;" : *at == '>' ? "&gt;"
      : *at == '"' ? "&quot;" : *at == '\'' ? "&apos;" : NULL;
    if (entity) used += (size_t)snprintf(out + used, size - used, "%s", entity);
    else out[used++] = *at;
  }
  out[used] = 0;
}

static cJSON *box_json(const char *path) {
  struct upstream_response response;
  if (upstream_get(&settings.freetvboxd, path, &response)) return NULL;
  cJSON *json = response.status == 200 ? cJSON_Parse(response.body) : NULL;
  upstream_response_free(&response);
  return json;
}

static int reply_json(int client, cJSON *json) {
  char *text = cJSON_PrintUnformatted(json);
  cJSON_Delete(json);
  if (!text) return refuse(client, 503, "Out of memory");
  http_reply_json(client, 200, text);
  free(text);
  return 200;
}

static int refuse(int client, int status, const char *message) {
  http_reply_error(client, status, message);
  return status;
}
