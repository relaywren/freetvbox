#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include "../freetvboxd/cjson/cJSON.h"
#include "api.h"
#include "http.h"
#include "live_relay.h"

#define OUTSIDE_PROFILE "freetvbox-outside"
#define TVHEADEND_STREAM "/stream/channel/%s?profile=" OUTSIDE_PROFILE
#define PROFILE_LIST "/api/profile/list"
#define PROFILE_CREATE "/api/profile/create"
#define PROFILE_UNIMPORTANT 5
#define HOLD_PATH "/outside-stream?channel=%s%s"
#define HOLD_FOR_APP "&app=1"
#define TUNE_TIMEOUT_SECONDS 20
#define HOLD_TIMEOUT_SECONDS 2
#define HANDOVER_WAIT_SECONDS 3
#define RELAY_CHUNK 65536
#define POLL_MS 1000
#define GUEST_CHECK_SECONDS 10
#define STALLED_CLIENT_SECONDS 10

struct live_stream {
  int active;
  unsigned id;
  int stop;
  int upstream;
  int hold;
  int in_app;
  char channel[LIVE_RELAY_CHANNEL_LIMIT];
};

static struct upstream tvheadend;
static struct upstream freetvboxd;
static pthread_mutex_t live_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t live_changed = PTHREAD_COND_INITIALIZER;
static struct live_stream streams[LIVE_RELAY_PLACES];
static unsigned last_id;
static int tuners_for_apps = 1;
static int screens_waiting;

static struct live_stream *take_place(const char *channel_name,
  const struct live_relay_guest *guest);
static void make_room_for_screen(void);
static struct live_stream *wait_for_place(int in_app);
static struct live_stream *free_place(int in_app);
static struct live_stream *newest_app(void);
static struct live_stream *screen_stream(void);
static int streams_running(void);
static void attach_sockets(struct live_stream *stream, int upstream, int hold);
static void release_place(struct live_stream *stream);
static int still_wanted(const struct live_stream *stream);
static void stop_stream(struct live_stream *stream);
static int open_hold(const char *channel_name, int in_app);
static int relay(int client, struct live_stream *stream, struct lock_watch *lock,
  const struct live_relay_guest *guest);
static int send_to_client(int client, const struct live_stream *stream, const char *data,
  size_t size);
static int guest_refused(const struct live_relay_guest *guest, const struct live_stream *stream,
  time_t *next_check);
static int over_the_count(const struct live_stream *stream, int tuners);
static int connection_closed(int fd);
static int ensure_outside_profile(void);
static int outside_profile_listed(void);

void live_relay_configure(const struct upstream *tvheadend_target,
  const struct upstream *freetvboxd_target) {
  tvheadend = *tvheadend_target;
  freetvboxd = *freetvboxd_target;
}

int live_relay_serve(int client, const char *channel_uuid, const char *channel_name,
  const struct live_relay_guest *guest) {
  struct live_stream *stream = take_place(channel_name, guest);
  if (!stream) {
    const int busy = guest ? 503 : 409;
    http_reply_error(client, busy, guest ? "Every shared tuner is in use"
      : "Live TV is already playing on another screen");
    return busy;
  }
  connection_leave_page_pool();
  if (ensure_outside_profile()) {
    release_place(stream);
    http_reply_error(client, 502, "No response from the TV service");
    return 502;
  }
  const int hold = open_hold(channel_name, guest != NULL);
  if (guest && hold < 0) {
    release_place(stream);
    http_reply_error(client, 503, "No response from the box");
    return 503;
  }
  char path[96];
  snprintf(path, sizeof path, TVHEADEND_STREAM, channel_uuid);
  const int upstream = upstream_open_stream(&tvheadend, path, TUNE_TIMEOUT_SECONDS);
  attach_sockets(stream, upstream, hold);
  struct lock_watch lock;
  lock_watch_start(&lock, &freetvboxd, "channel", channel_uuid);
  int status = 502;
  if (upstream < 0) http_reply_error(client, 502, "No response from the TV service");
  else status = relay(client, stream, &lock, guest);
  if (guest && upstream >= 0 && status < 0) {
    http_reply_error(client, 503, "No tuner is free");
    status = 503;
  }
  release_place(stream);
  if (upstream >= 0) close(upstream);
  if (hold >= 0) close(hold);
  printf("WEB LIVE_END channel=%s status=%d\n", channel_name, status);
  return status;
}

void live_relay_watching(struct live_relay_watching *out) {
  memset(out, 0, sizeof *out);
  pthread_mutex_lock(&live_lock);
  for (int i = 0; i < LIVE_RELAY_PLACES; i++) {
    const struct live_stream *stream = &streams[i];
    if (!stream->active) continue;
    char *name = stream->in_app ? out->apps[out->app_count++] : out->screen;
    snprintf(name, LIVE_RELAY_CHANNEL_LIMIT, "%s", stream->channel);
  }
  pthread_mutex_unlock(&live_lock);
}

static struct live_stream *take_place(const char *channel_name,
  const struct live_relay_guest *guest) {
  pthread_mutex_lock(&live_lock);
  if (guest) tuners_for_apps = guest->tuners;
  else make_room_for_screen();
  struct live_stream *stream = wait_for_place(guest != NULL);
  if (stream) {
    *stream = (struct live_stream){.active = 1, .id = ++last_id, .upstream = -1, .hold = -1,
      .in_app = guest != NULL};
    snprintf(stream->channel, sizeof stream->channel, "%s", channel_name);
  }
  pthread_mutex_unlock(&live_lock);
  return stream;
}

static void make_room_for_screen(void) {
  struct live_stream *screen = screen_stream();
  if (screen) stop_stream(screen);
  while (streams_running() >= tuners_for_apps) {
    struct live_stream *app = newest_app();
    if (!app) return;
    stop_stream(app);
  }
}

static struct live_stream *wait_for_place(int in_app) {
  struct timespec deadline;
  clock_gettime(CLOCK_REALTIME, &deadline);
  deadline.tv_sec += HANDOVER_WAIT_SECONDS;
  if (!in_app) screens_waiting++;
  struct live_stream *place = free_place(in_app);
  while (!place) {
    const int late = pthread_cond_timedwait(&live_changed, &live_lock, &deadline) == ETIMEDOUT;
    place = free_place(in_app);
    if (late) break;
  }
  if (!in_app) {
    screens_waiting--;
    pthread_cond_broadcast(&live_changed);
  }
  return place;
}

static struct live_stream *free_place(int in_app) {
  if (in_app ? screens_waiting > 0 : screen_stream() != NULL) return NULL;
  struct live_stream *place = NULL;
  int active = 0;
  for (int i = 0; i < LIVE_RELAY_PLACES; i++) {
    active += streams[i].active;
    if (!streams[i].active && !place) place = &streams[i];
  }
  return active < tuners_for_apps ? place : NULL;
}

static struct live_stream *newest_app(void) {
  struct live_stream *newest = NULL;
  for (int i = 0; i < LIVE_RELAY_PLACES; i++) {
    struct live_stream *stream = &streams[i];
    if (!stream->active || !stream->in_app || stream->stop) continue;
    if (!newest || stream->id > newest->id) newest = stream;
  }
  return newest;
}

static struct live_stream *screen_stream(void) {
  for (int i = 0; i < LIVE_RELAY_PLACES; i++) {
    if (streams[i].active && !streams[i].in_app) return &streams[i];
  }
  return NULL;
}

static int streams_running(void) {
  int running = 0;
  for (int i = 0; i < LIVE_RELAY_PLACES; i++) running += streams[i].active && !streams[i].stop;
  return running;
}

static void attach_sockets(struct live_stream *stream, int upstream, int hold) {
  pthread_mutex_lock(&live_lock);
  stream->upstream = upstream;
  stream->hold = hold;
  if (stream->stop) stop_stream(stream);
  pthread_mutex_unlock(&live_lock);
}

static void release_place(struct live_stream *stream) {
  pthread_mutex_lock(&live_lock);
  stream->active = 0;
  pthread_cond_broadcast(&live_changed);
  pthread_mutex_unlock(&live_lock);
}

static int still_wanted(const struct live_stream *stream) {
  pthread_mutex_lock(&live_lock);
  const int wanted = !stream->stop;
  pthread_mutex_unlock(&live_lock);
  return wanted;
}

static void stop_stream(struct live_stream *stream) {
  stream->stop = 1;
  if (stream->upstream >= 0) shutdown(stream->upstream, SHUT_RDWR);
  if (stream->hold >= 0) shutdown(stream->hold, SHUT_RDWR);
}

static int open_hold(const char *channel_name, int in_app) {
  char encoded[400];
  http_percent_encode(channel_name, encoded, sizeof encoded);
  char path[480];
  snprintf(path, sizeof path, HOLD_PATH, encoded, in_app ? HOLD_FOR_APP : "");
  const int fd = upstream_open_stream(&freetvboxd, path, HOLD_TIMEOUT_SECONDS);
  if (fd < 0) return -1;
  char reply[16] = "";
  const ssize_t got = recv(fd, reply, sizeof reply - 1, 0);
  const int accepted = got >= 12 && !strncmp(reply, "HTTP/1.", 7) && !strncmp(reply + 9, "200", 3);
  if (accepted) return fd;
  close(fd);
  return -1;
}

static int relay(int client, struct live_stream *stream, struct lock_watch *lock,
  const struct live_relay_guest *guest) {
  char *chunk = malloc(RELAY_CHUNK);
  if (!chunk || fcntl(client, F_SETFL, fcntl(client, F_GETFL) | O_NONBLOCK) < 0) {
    free(chunk);
    return -1;
  }
  struct pollfd watched[3] = {
    {stream->upstream, POLLIN, 0}, {stream->hold, POLLIN, 0}, {guest ? client : -1, POLLIN, 0},
  };
  size_t relayed = 0;
  int quiet_seconds = 0;
  time_t next_check = time(NULL) + GUEST_CHECK_SECONDS;
  while (still_wanted(stream) && !lock_watch_locked(lock)) {
    if (guest && guest_refused(guest, stream, &next_check)) break;
    const int ready = poll(watched, 3, POLL_MS);
    if (ready < 0 && errno == EINTR) continue;
    if (ready < 0) break;
    if (ready == 0 && ++quiet_seconds >= TUNE_TIMEOUT_SECONDS) break;
    if (ready == 0) continue;
    if (watched[1].revents && connection_closed(stream->hold)) break;
    if (watched[2].revents && connection_closed(client)) break;
    if (!watched[0].revents) continue;
    quiet_seconds = 0;
    const ssize_t got = recv(stream->upstream, chunk, RELAY_CHUNK, 0);
    if (got < 0 && errno == EINTR) continue;
    if (got <= 0 || send_to_client(client, stream, chunk, (size_t)got)) break;
    relayed += (size_t)got;
  }
  free(chunk);
  return relayed ? 200 : -1;
}

static int send_to_client(int client, const struct live_stream *stream, const char *data,
  size_t size) {
  struct pollfd watched[2] = {{client, POLLOUT, 0}, {stream->hold, POLLIN, 0}};
  int stalled_seconds = 0;
  while (size) {
    const ssize_t sent = send(client, data, size, 0);
    if (sent > 0) {
      data += sent;
      size -= (size_t)sent;
      stalled_seconds = 0;
      continue;
    }
    if (sent < 0 && errno == EINTR) continue;
    if (sent == 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) return -1;
    const int ready = poll(watched, 2, POLL_MS);
    if (ready < 0 && errno != EINTR) return -1;
    if (ready == 0 && ++stalled_seconds >= STALLED_CLIENT_SECONDS) return -1;
    if (ready > 0 && watched[1].revents && connection_closed(stream->hold)) return -1;
    if (!still_wanted(stream)) return -1;
  }
  return 0;
}

static int guest_refused(const struct live_relay_guest *guest, const struct live_stream *stream,
  time_t *next_check) {
  const time_t now = time(NULL);
  if (now < *next_check && *next_check - now <= GUEST_CHECK_SECONDS) return 0;
  *next_check = now + GUEST_CHECK_SECONDS;
  const int tuners = guest->tuners_now(guest->peer);
  return !tuners || over_the_count(stream, tuners);
}

static int over_the_count(const struct live_stream *stream, int tuners) {
  int ahead = 0;
  pthread_mutex_lock(&live_lock);
  tuners_for_apps = tuners;
  for (int i = 0; i < LIVE_RELAY_PLACES; i++) {
    const struct live_stream *other = &streams[i];
    const int first = !other->in_app || other->id < stream->id;
    ahead += other != stream && other->active && !other->stop && first;
  }
  pthread_mutex_unlock(&live_lock);
  return ahead >= tuners;
}

static int connection_closed(int fd) {
  char ignored[256];
  const ssize_t got = recv(fd, ignored, sizeof ignored, MSG_DONTWAIT);
  if (got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return 0;
  return got <= 0;
}

static int ensure_outside_profile(void) {
  static pthread_mutex_t profile_lock = PTHREAD_MUTEX_INITIALIZER;
  static int ready;
  pthread_mutex_lock(&profile_lock);
  if (!ready && !outside_profile_listed()) {
    char form[256];
    snprintf(form, sizeof form, "class=profile-mpegts&conf=%%7B%%22name%%22%%3A%%22"
      OUTSIDE_PROFILE "%%22%%2C%%22enabled%%22%%3Atrue%%2C%%22priority%%22%%3A%d%%7D",
      PROFILE_UNIMPORTANT);
    struct upstream_response created;
    if (!upstream_post_form(&tvheadend, PROFILE_CREATE, form, &created)) {
      printf("WEB OUTSIDE_PROFILE CREATED status=%d\n", created.status);
      upstream_response_free(&created);
    }
  }
  if (!ready) ready = outside_profile_listed();
  const int failed = !ready;
  pthread_mutex_unlock(&profile_lock);
  return failed ? -1 : 0;
}

static int outside_profile_listed(void) {
  struct upstream_response response;
  if (upstream_get(&tvheadend, PROFILE_LIST, &response)) return 0;
  cJSON *list = response.status == 200 ? cJSON_Parse(response.body) : NULL;
  upstream_response_free(&response);
  int listed = 0;
  const cJSON *entry;
  cJSON_ArrayForEach(entry, cJSON_GetObjectItem(list, "entries")) {
    const cJSON *name = cJSON_GetObjectItem(entry, "val");
    if (cJSON_IsString(name) && !strcmp(name->valuestring, OUTSIDE_PROFILE)) listed = 1;
  }
  cJSON_Delete(list);
  return listed;
}
