#include <ctype.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include "outside_stream.h"
#include "outside_stream_rules.h"

#define HOLD_REPLY "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\n"
#define CHANNEL_QUERY "channel="
#define APP_QUERY "&app=1"
#define FULL_REPLY "HTTP/1.0 503 Service Unavailable\r\nContent-Type: text/plain\r\n\r\n"
#define SEPARATOR ", "
#define MESSAGE_LIMIT 160

static pthread_mutex_t outside_lock = PTHREAD_MUTEX_INITIALIZER;
static struct outside_stream held[OUTSIDE_STREAM_LIMIT];
static int held_count;
static unsigned last_order;
static int evicted_from_app;
static char pending_message[MESSAGE_LIMIT];

static int add_hold(int client, const char *channel, int in_app);
static void wait_for_close(int client);
static void forget_hold(int client);
static int hex_value(char digit);

void outside_stream_hold(int client, const char *path) {
  char channel[OUTSIDE_STREAM_CHANNEL_LIMIT];
  outside_stream_channel_of(path, channel, sizeof channel);
  if (add_hold(client, channel, strstr(path, APP_QUERY) != NULL)) {
    send(client, FULL_REPLY, strlen(FULL_REPLY), MSG_NOSIGNAL);
    return;
  }
  printf("FREETVBOXD OUTSIDE_STREAM START CHANNEL=%s\n", channel);
  if (send(client, HOLD_REPLY, strlen(HOLD_REPLY), MSG_NOSIGNAL) > 0) wait_for_close(client);
  forget_hold(client);
  printf("FREETVBOXD OUTSIDE_STREAM END CHANNEL=%s\n", channel);
}

int outside_stream_active(void) {
  pthread_mutex_lock(&outside_lock);
  const int active = held_count > 0;
  pthread_mutex_unlock(&outside_lock);
  return active;
}

int outside_stream_evict(enum outside_stream_reason reason, const cJSON *subscriptions) {
  int chosen[OUTSIDE_STREAM_LIMIT] = {0};
  pthread_mutex_lock(&outside_lock);
  const int evicted = outside_streams_choose(held, held_count, subscriptions, chosen);
  int by_app = 0;
  for (int i = 0; i < held_count; i++) {
    if (!chosen[i]) continue;
    held[i].stopping = 1;
    by_app |= held[i].in_app;
    shutdown(held[i].client, SHUT_RDWR);
    printf("FREETVBOXD OUTSIDE_STREAM EVICT CHANNEL=%s FOR=%s\n", held[i].channel,
      reason == OUTSIDE_STREAM_FOR_TV ? "TV" : "RECORDING");
  }
  if (evicted) evicted_from_app = by_app;
  pthread_mutex_unlock(&outside_lock);
  return evicted;
}

void outside_stream_note(enum outside_stream_reason reason) {
  pthread_mutex_lock(&outside_lock);
  snprintf(pending_message, sizeof pending_message, "Live TV %s stopped %s",
    evicted_from_app ? "in Plex or Jellyfin" : "on the other screen",
    reason == OUTSIDE_STREAM_FOR_TV ? "so this channel can play" : "for a recording");
  pthread_mutex_unlock(&outside_lock);
}

void outside_stream_channels(int in_app, char *out, size_t size) {
  size_t used = 0;
  out[0] = 0;
  pthread_mutex_lock(&outside_lock);
  for (int i = 0; i < held_count; i++) {
    if (!held[i].in_app != !in_app) continue;
    const size_t needed = strlen(held[i].channel) + (used ? strlen(SEPARATOR) : 0);
    if (used && used + needed >= size) break;
    const int written = snprintf(out + used, size - used, "%s%s", used ? SEPARATOR : "",
      held[i].channel);
    used += written > 0 ? (size_t)written : 0;
    if (used >= size) break;
  }
  pthread_mutex_unlock(&outside_lock);
}

int outside_stream_take_message(char *out, size_t size) {
  pthread_mutex_lock(&outside_lock);
  const int waiting = pending_message[0] != 0;
  if (waiting) snprintf(out, size, "%s", pending_message);
  pending_message[0] = 0;
  pthread_mutex_unlock(&outside_lock);
  return waiting;
}

void outside_stream_channel_of(const char *path, char *out, size_t size) {
  size_t used = 0;
  const char *query = strchr(path, '?');
  const char *at = query ? strstr(query, CHANNEL_QUERY) : NULL;
  at = at ? at + strlen(CHANNEL_QUERY) : "";
  while (*at && *at != '&' && *at != ' ' && used + 1 < size) {
    const int encoded = at[0] == '%' && hex_value(at[1]) >= 0 && hex_value(at[2]) >= 0;
    const char next = encoded ? (char)(hex_value(at[1]) * 16 + hex_value(at[2])) : *at;
    at += encoded ? 3 : 1;
    const int printable = (unsigned char)next >= 0x20 && next != 0x7f;
    if (printable) out[used++] = next == '+' && !encoded ? ' ' : next;
  }
  out[used] = 0;
}

static int add_hold(int client, const char *channel, int in_app) {
  pthread_mutex_lock(&outside_lock);
  const int full = held_count == OUTSIDE_STREAM_LIMIT;
  if (!full) {
    struct outside_stream *hold = &held[held_count++];
    *hold = (struct outside_stream){.client = client, .in_app = in_app, .order = ++last_order};
    snprintf(hold->channel, sizeof hold->channel, "%s", channel);
  }
  pthread_mutex_unlock(&outside_lock);
  return full;
}

static void wait_for_close(int client) {
  char ignored[64];
  for (;;) {
    const ssize_t got = recv(client, ignored, sizeof ignored, 0);
    if (got > 0) continue;
    if (got < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) continue;
    return;
  }
}

static void forget_hold(int client) {
  pthread_mutex_lock(&outside_lock);
  int at = 0;
  while (at < held_count && held[at].client != client) at++;
  if (at < held_count) {
    held_count--;
    memmove(&held[at], &held[at + 1], sizeof held[0] * (size_t)(held_count - at));
  }
  pthread_mutex_unlock(&outside_lock);
}

static int hex_value(char digit) {
  if (isdigit((unsigned char)digit)) return digit - '0';
  if (digit >= 'a' && digit <= 'f') return digit - 'a' + 10;
  if (digit >= 'A' && digit <= 'F') return digit - 'A' + 10;
  return -1;
}
