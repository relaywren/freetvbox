#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "../freetvboxd/cjson/cJSON.h"
#include "../freetvboxd/large_file.h"
#include "../freetvboxd/recorded_length.h"
#include "finished.h"
#include "guide_api.h"
#include "live_relay.h"
#include "lock_watch.h"
#include "media.h"
#include "pairing.h"
#include "upstream.h"

#define LARGEST_NUMBER 1e15
#define MEDIA_PREFIX "/media/"
#define RECORDING_PREFIX "/media/recordings/"
#define PLAYLIST_PATH "/media/playlist.m3u"
#define CHANNEL_PREFIX "/media/channels/"
#define CHANNEL_LIMIT 200
#define TVHEADEND_RECORDINGS "/recordings/"
#define MEDIA_KEY_FILE "media-key.txt"
#define MEDIA_KEY_HEX 32
#define UUID_HEX 32
#define MEDIA_LIMIT 4
#define SEND_CHUNK 65536
#define PLAYLIST_LINE_LIMIT 512
#define SUBTITLE_IN_NAME_LIMIT 40
#define WINDOWS_UNSAFE "<>:\"/\\|?*"

struct recording_file {
  char path[768];
  char download_name[200];
  char etag[80];
  uint64_t size;
};

struct playlist {
  char *data;
  size_t used;
  size_t size;
};

struct byte_range {
  uint64_t first;
  uint64_t last;
  int partial;
};

static struct api_config settings;
static pthread_mutex_t media_lock = PTHREAD_MUTEX_INITIALIZER;
static int media_active;
static char media_key[MEDIA_KEY_HEX + 1];

static int media_allowed(const struct http_request *request);
static int reply_playlist(int client, const struct http_request *request);
static void append_channels(struct playlist *text, const struct tv_channel *channels, int count,
  const char *base, const char *key);
static void append_recordings(struct playlist *text, const cJSON *entries, const char *base,
  const char *key);
static void append(struct playlist *text, const char *format, ...);
static int reply_channel(int client, const struct http_request *request);
static int uuid_of(const char *id, char uuid[UUID_HEX + 1]);
static int reply_recording(int client, const struct http_request *request, int head_only);
static int serve_file(int client, const struct http_request *request, const char *uuid,
  struct recording_file *file, int head_only);
static int send_range(int client, int fd, const struct byte_range *range,
  struct lock_watch *lock);
static int send_file_headers(int client, int status, const struct recording_file *file,
  const struct byte_range *range);
static int find_recording(const char *uuid, struct recording_file *file);
static const cJSON *entry_with_uuid(const cJSON *grid, const char *uuid);
static int host_path_of(const char *tvheadend_path, char *out, size_t size);
static void download_name_of(const cJSON *entry, char *out, size_t size);
static void stored_name_of(const char *path, char *out, size_t size);
static void joined_name_of(const cJSON *entry, const char *episode, char *out, size_t size);
static void episode_code_of(const char *text, char *out, size_t size);
static void clean_file_name(const char *text, char *out, size_t size);
static void ascii_name_of(const char *text, char *out, size_t size);
static int parse_range(const char *text, uint64_t size, struct byte_range *range);
static int load_media_key(char out[MEDIA_KEY_HEX + 1]);
static int query_key(const char *query, char out[MEDIA_KEY_HEX + 1]);
static int same_text(const char *a, const char *b, size_t length);
static int random_hex(char *out, size_t hex_length);
static int take_media_slot(void);
static void release_media_slot(void);
static int reply_error(int client, int status, const char *message);
static const char *string_of(const cJSON *object, const char *name);
static double number_of(const cJSON *object, const char *name);
static int valid_hex(const char *text, size_t length);

void media_configure(const struct api_config *config) {
  settings = *config;
  live_relay_configure(&settings.tvheadend, &settings.freetvboxd);
  recorded_length_use_store(settings.lengths_file);
}

int media_route(int client, const struct http_request *request) {
  if (strncmp(request->path, MEDIA_PREFIX, strlen(MEDIA_PREFIX))) return 0;
  const int head_only = !strcmp(request->method, "HEAD");
  if (!head_only && strcmp(request->method, "GET")) return reply_error(client, 405, "GET only");
  if (!media_allowed(request)) {
    return reply_error(client, 401, "Open this link from the Freetvbox web app");
  }
  if (!strcmp(request->path, PLAYLIST_PATH)) return reply_playlist(client, request);
  if (!strncmp(request->path, RECORDING_PREFIX, strlen(RECORDING_PREFIX))) {
    return reply_recording(client, request, head_only);
  }
  if (!strncmp(request->path, CHANNEL_PREFIX, strlen(CHANNEL_PREFIX)) && !head_only) {
    return reply_channel(client, request);
  }
  return reply_error(client, 404, "Not found");
}

int media_reply_links(int client, const struct http_request *request) {
  char key[MEDIA_KEY_HEX + 1];
  if (load_media_key(key)) return reply_error(client, 503, "Could not make the playlist link");
  char base[160];
  media_base_url(client, request, base, sizeof base);
  struct live_relay_watching watching;
  live_relay_watching(&watching);
  const int in_app = !watching.screen[0] && watching.app_count;
  cJSON *links = cJSON_CreateObject();
  char playlist[300];
  snprintf(playlist, sizeof playlist, "%s%s?key=%s", base, PLAYLIST_PATH, key);
  cJSON_AddStringToObject(links, "playlist", playlist);
  cJSON_AddStringToObject(links, "live_channel", in_app ? watching.apps[0] : watching.screen);
  cJSON_AddBoolToObject(links, "live_in_app", in_app);
  cJSON *apps = cJSON_AddArrayToObject(links, "app_channels");
  for (int i = 0; i < watching.app_count; i++) {
    cJSON_AddItemToArray(apps, cJSON_CreateString(watching.apps[i]));
  }
  char *json = cJSON_PrintUnformatted(links);
  cJSON_Delete(links);
  if (!json) return reply_error(client, 503, "Out of memory");
  http_reply_json(client, 200, json);
  free(json);
  return 200;
}

static int media_allowed(const struct http_request *request) {
  char offered[MEDIA_KEY_HEX + 1];
  char key[MEDIA_KEY_HEX + 1];
  if (!query_key(request->query, offered) && !load_media_key(key)) {
    if (same_text(offered, key, MEDIA_KEY_HEX)) return 1;
  }
  if (request->bearer_token[0]) return pairing_token_valid(request->bearer_token);
  return pairing_token_valid(request->cookie_token);
}

static int reply_playlist(int client, const struct http_request *request) {
  char key[MEDIA_KEY_HEX + 1];
  if (load_media_key(key)) return reply_error(client, 503, "Could not make the playlist");
  struct tv_channel *channels = malloc(sizeof *channels * CHANNEL_LIMIT);
  cJSON *grid = finished_recordings();
  const int channel_count = channels ? guide_api_tv_channels(channels, CHANNEL_LIMIT) : -1;
  if (!grid || channel_count < 0) {
    free(channels);
    cJSON_Delete(grid);
    return reply_error(client, 502, "No response from the TV service");
  }
  const cJSON *entries = cJSON_GetObjectItem(grid, "entries");
  const size_t lines = (size_t)channel_count + (size_t)cJSON_GetArraySize(entries);
  struct playlist text = {malloc(16 + lines * PLAYLIST_LINE_LIMIT), 0,
    16 + lines * PLAYLIST_LINE_LIMIT};
  if (text.data) {
    char base[160];
    media_base_url(client, request, base, sizeof base);
    append(&text, "#EXTM3U\n");
    append_channels(&text, channels, channel_count, base, key);
    append_recordings(&text, entries, base, key);
  }
  free(channels);
  cJSON_Delete(grid);
  if (!text.data) return reply_error(client, 503, "Out of memory");
  http_reply(client, 200, "audio/x-mpegurl; charset=utf-8",
    "Content-Disposition: attachment; filename=\"Freetvbox.m3u\"\r\n"
    "Cache-Control: no-store\r\n", text.data, text.used);
  free(text.data);
  return 200;
}

static void append_channels(struct playlist *text, const struct tv_channel *channels, int count,
  const char *base, const char *key) {
  for (int i = 0; i < count; i++) {
    append(text, "#EXTINF:-1 group-title=\"%s\",%d %s\n%s%s%s.ts?key=%s\n",
      channels[i].radio ? "Radio" : "Live TV", channels[i].number, channels[i].name, base,
      CHANNEL_PREFIX, channels[i].uuid, key);
  }
}

static void append_recordings(struct playlist *text, const cJSON *entries, const char *base,
  const char *key) {
  const cJSON *entry;
  cJSON_ArrayForEach(entry, entries) {
    char name[200];
    download_name_of(entry, name, sizeof name);
    name[strlen(name) > 3 ? strlen(name) - 3 : 0] = 0;
    append(text, "#EXTINF:%.0f group-title=\"Recordings\",%s\n%s%s%s.ts?key=%s\n",
      (double)media_recorded_seconds(entry), name, base, RECORDING_PREFIX,
      string_of(entry, "uuid"), key);
  }
}

static void append(struct playlist *text, const char *format, ...) {
  va_list values;
  va_start(values, format);
  const int written = vsnprintf(text->data + text->used, text->size - text->used, format, values);
  va_end(values);
  if (written > 0 && (size_t)written < text->size - text->used) text->used += (size_t)written;
}

static int reply_channel(int client, const struct http_request *request) {
  char uuid[UUID_HEX + 1];
  if (uuid_of(request->path + strlen(CHANNEL_PREFIX), uuid)) {
    return reply_error(client, 404, "No channel with that id");
  }
  struct tv_channel *channels = malloc(sizeof *channels * CHANNEL_LIMIT);
  const int count = channels ? guide_api_tv_channels(channels, CHANNEL_LIMIT) : -1;
  char name[128] = "";
  for (int i = 0; i < count; i++) {
    if (!strcmp(channels[i].uuid, uuid)) snprintf(name, sizeof name, "%s", channels[i].name);
  }
  free(channels);
  if (count < 0) return reply_error(client, 502, "No response from the TV service");
  if (!name[0]) return reply_error(client, 404, "No channel with that id");
  const int refused = media_parental_refusal(client, "channel", uuid);
  if (refused) return refused;
  return live_relay_serve(client, uuid, name, NULL);
}

int media_parental_refusal(int client, const char *kind, const char *uuid) {
  char path[96];
  snprintf(path, sizeof path, "/parental/locked?%s=%s", kind, uuid);
  struct upstream_response response;
  if (upstream_get(&settings.freetvboxd, path, &response)) {
    return reply_error(client, 503, "Could not check parental controls. Try again");
  }
  cJSON *answer = response.status == 200 ? cJSON_Parse(response.body) : NULL;
  upstream_response_free(&response);
  const cJSON *locked = cJSON_GetObjectItem(answer, "locked");
  const int known = cJSON_IsBool(locked);
  const int blocked = known && cJSON_IsTrue(locked);
  cJSON_Delete(answer);
  if (!known) return reply_error(client, 503, "Could not check parental controls. Try again");
  if (!blocked) return 0;
  return reply_error(client, 403, "Parental controls block this. Watch it on the TV and enter "
    "the PIN");
}

static int uuid_of(const char *id, char uuid[UUID_HEX + 1]) {
  const size_t id_length = strcspn(id, ".");
  if (id_length != UUID_HEX || (id[id_length] && strcmp(id + id_length, ".ts"))) return -1;
  memcpy(uuid, id, UUID_HEX);
  uuid[UUID_HEX] = 0;
  return valid_hex(uuid, UUID_HEX) ? 0 : -1;
}

static int reply_recording(int client, const struct http_request *request, int head_only) {
  char uuid[UUID_HEX + 1];
  if (uuid_of(request->path + strlen(RECORDING_PREFIX), uuid)) {
    return reply_error(client, 404, "No recording with that id");
  }
  const int refused = media_parental_refusal(client, "recording", uuid);
  if (refused) return refused;
  struct recording_file file;
  const int found = find_recording(uuid, &file);
  if (found) return reply_error(client, found, found == 404
    ? "No recording with that id" : "No response from the TV service");
  if (!take_media_slot()) {
    return reply_error(client, 503, "Too many downloads at once. Try again when one finishes");
  }
  connection_leave_page_pool();
  const int status = serve_file(client, request, uuid, &file, head_only);
  release_media_slot();
  return status;
}

static int serve_file(int client, const struct http_request *request, const char *uuid,
  struct recording_file *file, int head_only) {
  const int fd = large_file_open(file->path);
  if (fd < 0) return reply_error(client, 410, "The recording file is missing");
  file->size = large_file_size(fd);
  snprintf(file->etag, sizeof file->etag, "\"%s-%llu\"", uuid, (unsigned long long)file->size);
  struct byte_range range;
  const char *range_text = request->if_range[0] && strcmp(request->if_range, file->etag)
    ? "" : request->range;
  if (parse_range(range_text, file->size, &range)) {
    char header[96];
    snprintf(header, sizeof header, "Content-Range: bytes */%llu\r\n",
      (unsigned long long)file->size);
    http_reply(client, 416, "application/json; charset=utf-8", header, "{}\n", 3);
    close(fd);
    return 416;
  }
  const int status = range.partial ? 206 : 200;
  struct lock_watch lock;
  lock_watch_start(&lock, &settings.freetvboxd, "recording", uuid);
  const int failed = send_file_headers(client, status, file, &range) ||
    (!head_only && file->size && send_range(client, fd, &range, &lock));
  close(fd);
  return failed ? -1 : status;
}

static int send_range(int client, int fd, const struct byte_range *range,
  struct lock_watch *lock) {
  if (large_file_seek(fd, range->first)) return -1;
  char *chunk = malloc(SEND_CHUNK);
  if (!chunk) return -1;
  uint64_t remaining = range->last - range->first + 1;
  int failed = 0;
  while (remaining && !failed) {
    if (lock_watch_locked(lock)) break;
    const size_t want = remaining < SEND_CHUNK ? (size_t)remaining : SEND_CHUNK;
    const ssize_t got = read(fd, chunk, want);
    if (got < 0 && errno == EINTR) continue;
    if (got <= 0) failed = 1;
    else {
      failed = http_send_all(client, chunk, (size_t)got);
      remaining -= (uint64_t)got;
    }
  }
  free(chunk);
  return failed || remaining ? -1 : 0;
}

static int send_file_headers(int client, int status, const struct recording_file *file,
  const struct byte_range *range) {
  char ascii[200];
  char encoded[600];
  ascii_name_of(file->download_name, ascii, sizeof ascii);
  http_percent_encode(file->download_name, encoded, sizeof encoded);
  char content_range[96] = "";
  if (range->partial) {
    snprintf(content_range, sizeof content_range, "Content-Range: bytes %llu-%llu/%llu\r\n",
      (unsigned long long)range->first, (unsigned long long)range->last,
      (unsigned long long)file->size);
  }
  const uint64_t length = file->size ? range->last - range->first + 1 : 0;
  char header[1400];
  const int written = snprintf(header, sizeof header,
    "HTTP/1.1 %d %s\r\nContent-Type: video/mp2t\r\nContent-Length: %llu\r\n%s"
    "Accept-Ranges: bytes\r\nETag: %s\r\n"
    "Content-Disposition: attachment; filename=\"%s\"; filename*=UTF-8''%s\r\n"
    "Cache-Control: private, no-cache\r\nX-Content-Type-Options: nosniff\r\n"
    "Connection: close\r\n\r\n", status, http_reason(status), (unsigned long long)length,
    content_range, file->etag, ascii, encoded);
  if (written <= 0 || (size_t)written >= sizeof header) return -1;
  return http_send_all(client, header, (size_t)written);
}

int media_recorded_seconds(const cJSON *entry) {
  const cJSON *duration = cJSON_GetObjectItem(entry, "duration");
  const int planned = cJSON_IsNumber(duration) ? duration->valueint : 0;
  char path[512];
  if (host_path_of(string_of(entry, "filename"), path, sizeof path)) return planned;
  return recorded_length_of_file(path, planned);
}

static int find_recording(const char *uuid, struct recording_file *file) {
  memset(file, 0, sizeof *file);
  cJSON *grid = finished_recordings();
  if (!grid) return 502;
  const cJSON *entry = entry_with_uuid(grid, uuid);
  const int status = entry && !host_path_of(string_of(entry, "filename"), file->path,
    sizeof file->path) ? 0 : 404;
  if (!status) download_name_of(entry, file->download_name, sizeof file->download_name);
  cJSON_Delete(grid);
  return status;
}

static const cJSON *entry_with_uuid(const cJSON *grid, const char *uuid) {
  const cJSON *entry;
  cJSON_ArrayForEach(entry, cJSON_GetObjectItem(grid, "entries")) {
    if (!strcmp(string_of(entry, "uuid"), uuid)) return entry;
  }
  return NULL;
}

static int host_path_of(const char *tvheadend_path, char *out, size_t size) {
  if (strncmp(tvheadend_path, TVHEADEND_RECORDINGS, strlen(TVHEADEND_RECORDINGS))) return -1;
  if (strstr(tvheadend_path, "/../") || strstr(tvheadend_path, "/./")) return -1;
  const int written = snprintf(out, size, "%s%s", settings.recordings_root, tvheadend_path);
  return written <= 0 || (size_t)written >= size;
}

static void download_name_of(const cJSON *entry, char *out, size_t size) {
  const char *title = string_of(entry, "disp_title");
  char episode[16];
  episode_code_of(string_of(entry, "episode_disp"), episode, sizeof episode);
  char stored[256];
  stored_name_of(string_of(entry, "filename"), stored, sizeof stored);
  const size_t title_length = strlen(title);
  const int stored_is_named = title_length && !strncmp(stored, title, title_length) &&
    !strncmp(stored + title_length, " - ", 3);
  char joined[400];
  if (!episode[0] && stored_is_named) snprintf(joined, sizeof joined, "%s", stored);
  else joined_name_of(entry, episode, joined, sizeof joined);
  char cleaned[200];
  clean_file_name(joined, cleaned, sizeof cleaned - 4);
  snprintf(out, size, "%s.ts", cleaned[0] ? cleaned : "Recording");
}

static void stored_name_of(const char *path, char *out, size_t size) {
  const char *slash = strrchr(path, '/');
  snprintf(out, size, "%s", slash ? slash + 1 : path);
  const size_t length = strlen(out);
  if (length > 3 && !strcmp(out + length - 3, ".ts")) out[length - 3] = 0;
}

static void joined_name_of(const cJSON *entry, const char *episode, char *out, size_t size) {
  const char *subtitle = string_of(entry, "disp_subtitle");
  const int short_subtitle = subtitle[0] && strlen(subtitle) <= SUBTITLE_IN_NAME_LIMIT;
  const double started = number_of(entry, "start");
  const time_t start = started > 0 && started <= INT32_MAX ? (time_t)started : 0;
  struct tm local;
  char day[16] = "";
  if (start > 0 && localtime_r(&start, &local)) strftime(day, sizeof day, "%Y-%m-%d", &local);
  snprintf(out, size, "%s%s%s%s%s%s%s", string_of(entry, "disp_title"),
    episode[0] ? " - " : "", episode, short_subtitle ? " - " : "",
    short_subtitle ? subtitle : "", day[0] ? " - " : "", day);
}

static void episode_code_of(const char *text, char *out, size_t size) {
  int numbers[2];
  int found = 0;
  for (const char *at = text; *at && found < 2; at++) {
    if (!isdigit((unsigned char)*at)) continue;
    numbers[found++] = atoi(at);
    while (isdigit((unsigned char)at[1])) at++;
  }
  if (found == 2) snprintf(out, size, "S%02dE%02d", numbers[0], numbers[1]);
  else if (found == 1) snprintf(out, size, "E%02d", numbers[0]);
  else out[0] = 0;
}

static void clean_file_name(const char *text, char *out, size_t size) {
  size_t used = 0;
  for (const unsigned char *at = (const unsigned char *)text; *at && used + 1 < size; at++) {
    const int unsafe = *at < 0x20 || *at == 0x7f || strchr(WINDOWS_UNSAFE, *at);
    if (unsafe && *at != ':') continue;
    out[used++] = *at == ':' ? '-' : (char)*at;
  }
  while (used && (out[used - 1] == ' ' || out[used - 1] == '.')) used--;
  out[used] = 0;
}

static void ascii_name_of(const char *text, char *out, size_t size) {
  size_t used = 0;
  for (const unsigned char *at = (const unsigned char *)text; *at && used + 1 < size; at++) {
    if ((*at & 0xc0) == 0x80) continue;
    out[used++] = *at < 0x80 ? (char)*at : '_';
  }
  out[used] = 0;
}

static int parse_range(const char *text, uint64_t size, struct byte_range *range) {
  range->first = 0;
  range->last = size ? size - 1 : 0;
  range->partial = 0;
  if (strncmp(text, "bytes=", 6) || strchr(text, ',')) return 0;
  const char *spec = text + 6;
  char *end = NULL;
  if (*spec == '-') {
    const uint64_t suffix = strtoull(spec + 1, &end, 10);
    if (end == spec + 1 || *end) return 0;
    if (!suffix || !size) return -1;
    range->first = suffix >= size ? 0 : size - suffix;
    range->partial = 1;
    return 0;
  }
  const uint64_t first = strtoull(spec, &end, 10);
  if (end == spec || *end != '-') return 0;
  const char *rest = end + 1;
  uint64_t last = size ? size - 1 : 0;
  if (*rest) {
    last = strtoull(rest, &end, 10);
    if (end == rest || *end || last < first) return 0;
  }
  if (first >= size) return -1;
  range->first = first;
  range->last = last >= size ? size - 1 : last;
  range->partial = 1;
  return 0;
}

static int load_media_key(char out[MEDIA_KEY_HEX + 1]) {
  pthread_mutex_lock(&media_lock);
  int failed = 0;
  if (!media_key[0]) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s", settings.data_dir, MEDIA_KEY_FILE);
    FILE *saved = fopen(path, "r");
    char line[MEDIA_KEY_HEX + 2] = "";
    if (saved) {
      if (!fgets(line, sizeof line, saved)) line[0] = 0;
      fclose(saved);
    }
    if (strlen(line) >= MEDIA_KEY_HEX && valid_hex(line, MEDIA_KEY_HEX)) {
      memcpy(media_key, line, MEDIA_KEY_HEX);
      media_key[MEDIA_KEY_HEX] = 0;
    }
    else if (random_hex(media_key, MEDIA_KEY_HEX)) failed = 1;
    else {
      const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
      failed = fd < 0 || write(fd, media_key, MEDIA_KEY_HEX) != MEDIA_KEY_HEX;
      if (fd >= 0) close(fd);
      if (failed) media_key[0] = 0;
    }
  }
  if (!failed) memcpy(out, media_key, MEDIA_KEY_HEX + 1);
  pthread_mutex_unlock(&media_lock);
  return failed ? -1 : 0;
}

static int query_key(const char *query, char out[MEDIA_KEY_HEX + 1]) {
  for (const char *at = query; at && *at; at = strchr(at, '&') ? strchr(at, '&') + 1 : NULL) {
    if (strncmp(at, "key=", 4)) continue;
    const char *value = at + 4;
    const size_t length = strspn(value, "0123456789abcdef");
    if (length != MEDIA_KEY_HEX || (value[length] && value[length] != '&')) return -1;
    memcpy(out, value, MEDIA_KEY_HEX);
    out[MEDIA_KEY_HEX] = 0;
    return 0;
  }
  return -1;
}

static int same_text(const char *a, const char *b, size_t length) {
  unsigned char difference = 0;
  for (size_t i = 0; i < length; i++) difference |= (unsigned char)(a[i] ^ b[i]);
  return !difference;
}

static int random_hex(char *out, size_t hex_length) {
  static const char hex[] = "0123456789abcdef";
  unsigned char bytes[64];
  const size_t count = hex_length / 2;
  const int fd = open("/dev/urandom", O_RDONLY);
  if (fd < 0 || count > sizeof bytes) {
    if (fd >= 0) close(fd);
    return -1;
  }
  const int short_read = read(fd, bytes, count) != (ssize_t)count;
  close(fd);
  if (short_read) return -1;
  for (size_t i = 0; i < count; i++) {
    out[2 * i] = hex[bytes[i] >> 4];
    out[2 * i + 1] = hex[bytes[i] & 15];
  }
  out[hex_length] = 0;
  return 0;
}

void media_base_url(int client, const struct http_request *request, char *out, size_t size) {
  if (request->host[0]) {
    snprintf(out, size, "http://%s", request->host);
    return;
  }
  struct sockaddr_in own = {0};
  socklen_t own_size = sizeof own;
  char address[INET_ADDRSTRLEN] = "127.0.0.1";
  if (!getsockname(client, (struct sockaddr *)&own, &own_size)) {
    inet_ntop(AF_INET, &own.sin_addr, address, sizeof address);
  }
  const int port = ntohs(own.sin_port);
  if (port == 80) snprintf(out, size, "http://%s", address);
  else snprintf(out, size, "http://%s:%d", address, port);
}

static int take_media_slot(void) {
  pthread_mutex_lock(&media_lock);
  const int free_slot = media_active < MEDIA_LIMIT;
  if (free_slot) media_active++;
  pthread_mutex_unlock(&media_lock);
  return free_slot;
}

static void release_media_slot(void) {
  pthread_mutex_lock(&media_lock);
  media_active--;
  pthread_mutex_unlock(&media_lock);
}

static int reply_error(int client, int status, const char *message) {
  http_reply_error(client, status, message);
  return status;
}

static const char *string_of(const cJSON *object, const char *name) {
  const cJSON *item = cJSON_GetObjectItem(object, name);
  return cJSON_IsString(item) ? item->valuestring : "";
}

static double number_of(const cJSON *object, const char *name) {
  const cJSON *item = cJSON_GetObjectItem(object, name);
  return cJSON_IsNumber(item) && fabs(item->valuedouble) <= LARGEST_NUMBER ? item->valuedouble : 0;
}

static int valid_hex(const char *text, size_t length) {
  return strspn(text, "0123456789abcdef") >= length;
}
