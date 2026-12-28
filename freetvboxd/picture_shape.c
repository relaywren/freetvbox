#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "maker_library.h"
#include "picture_shape.h"
#include "settings.h"

typedef uint32_t word;

void NEXUS_VideoWindow_GetSettings(void *window, void *settings);
int NEXUS_VideoWindow_SetSettings(void *window, const void *settings);
void NEXUS_VideoWindow_GetAfdSettings(void *window, void *settings);
int NEXUS_VideoWindow_SetAfdSettings(void *window, const void *settings);
void NEXUS_Display_GetSettings(void *display, void *settings);

#define OPAQUE_BYTES 1024
#define WINDOW_CONTENT_MODE 0x30
#define DISPLAY_ASPECT 0x10
#define AFD_MODE 0
#define AFD_CLIP 1
#define AFD_VALUE 2
#define AFD_WORDS 256

static pthread_mutex_t window_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t published_lock = PTHREAD_MUTEX_INITIALIZER;
static enum picture_source source = PICTURE_SOURCE_WIDE;
static struct picture_facts shown_facts;
static struct picture_shape shown_shape = {NEXUS_CONTENT_FULL, NEXUS_AFD_OFF};

static void apply_shape(struct picture_shape wanted);
static int apply_content_mode(void *window, word wanted);
static int apply_afd_mode(void *window, word wanted);
static void publish(const struct picture_facts *facts, struct picture_shape shape);
static const char *shape_from(const struct picture_facts *facts);
static word read_word(const uint8_t *bytes, int offset);

void picture_shape_follow(const struct picture_facts *facts) {
  const enum picture_source seen = picture_source_kept(source, picture_source_of(facts));
  if (seen != source) {
    printf("FREETVBOXD PICTURE SOURCE=%s SIZE=%ux%u ASPECT=%u SAMPLE=%u:%u FROM=%s\n",
      picture_source_name(seen), facts->width, facts->height, facts->aspect, facts->sample_x,
      facts->sample_y, shape_from(facts));
  }
  source = seen;
  const struct picture_shape wanted = picture_shape_for(settings_four_three(), source);
  apply_shape(wanted);
  publish(facts, wanted);
}

void picture_shape_rest(void) {
  const struct picture_shape plain = {NEXUS_CONTENT_FULL, NEXUS_AFD_OFF};
  apply_shape(plain);
  publish(&(struct picture_facts){0}, plain);
}

enum picture_shown picture_shape_shown(void) {
  pthread_mutex_lock(&published_lock);
  const int four_three = picture_source_of(&shown_facts) == PICTURE_SOURCE_FOUR_THREE;
  const word mode = shown_shape.content_mode;
  pthread_mutex_unlock(&published_lock);
  if (!four_three || mode == NEXUS_CONTENT_FULL) return PICTURE_SHOWN_WHOLE;
  return mode == NEXUS_CONTENT_ZOOM ? PICTURE_SHOWN_FILL : PICTURE_SHOWN_BARS;
}

void picture_shape_hold_window(void) {
  pthread_mutex_lock(&window_lock);
}

void picture_shape_let_window_go(void) {
  pthread_mutex_unlock(&window_lock);
}

void picture_shape_describe_json(char *out, size_t size) {
  static const char *const choices[UI_FOUR_THREE_COUNT] = {"bars", "fill", "stretch"};
  _Alignas(8) uint8_t window_settings[OPAQUE_BYTES] = {0};
  _Alignas(8) uint8_t display_settings[OPAQUE_BYTES] = {0};
  word afd[AFD_WORDS] = {0};
  void *window = maker_handle(MAKER_WINDOW);
  void *display = maker_handle(MAKER_DISPLAY);
  if (window) NEXUS_VideoWindow_GetSettings(window, window_settings);
  if (window) NEXUS_VideoWindow_GetAfdSettings(window, afd);
  if (display) NEXUS_Display_GetSettings(display, display_settings);
  pthread_mutex_lock(&published_lock);
  const struct picture_facts facts = shown_facts;
  pthread_mutex_unlock(&published_lock);
  snprintf(out, size,
    "{\"four_three\":\"%s\",\"source\":\"%s\",\"aspect\":%u,\"sample_aspect\":[%u,%u],"
    "\"shape_from\":\"%s\",\"content_mode\":%u,\"afd_mode\":%u,\"display_aspect\":%u}",
    choices[settings_four_three()], picture_source_name(picture_source_of(&facts)), facts.aspect,
    facts.sample_x, facts.sample_y, shape_from(&facts),
    read_word(window_settings, WINDOW_CONTENT_MODE), afd[AFD_MODE],
    read_word(display_settings, DISPLAY_ASPECT));
}

static void apply_shape(struct picture_shape wanted) {
  pthread_mutex_lock(&window_lock);
  void *window = maker_handle(MAKER_WINDOW);
  if (window && maker_can(MAKER_PICTURE_SHAPE)) {
    const int afd = apply_afd_mode(window, wanted.afd_mode);
    const int content = apply_content_mode(window, wanted.content_mode);
    if (afd || content) {
      printf("FREETVBOXD PICTURE SHAPE CONTENT_MODE=%u AFD_MODE=%u SOURCE=%s\n",
        wanted.content_mode, wanted.afd_mode, picture_source_name(source));
    }
  }
  pthread_mutex_unlock(&window_lock);
}

static int apply_content_mode(void *window, word wanted) {
  _Alignas(8) uint8_t settings[OPAQUE_BYTES] = {0};
  NEXUS_VideoWindow_GetSettings(window, settings);
  if (read_word(settings, WINDOW_CONTENT_MODE) == wanted) return 0;
  memcpy(settings + WINDOW_CONTENT_MODE, &wanted, sizeof wanted);
  const int rc = NEXUS_VideoWindow_SetSettings(window, settings);
  if (rc) printf("FREETVBOXD PICTURE SHAPE CONTENT_MODE=%u RC=%d\n", wanted, rc);
  return 1;
}

static int apply_afd_mode(void *window, word wanted) {
  word settings[AFD_WORDS] = {0};
  NEXUS_VideoWindow_GetAfdSettings(window, settings);
  if (settings[AFD_MODE] == wanted) return 0;
  settings[AFD_MODE] = wanted;
  settings[AFD_CLIP] = 0;
  settings[AFD_VALUE] = 0;
  const int rc = NEXUS_VideoWindow_SetAfdSettings(window, settings);
  if (rc) printf("FREETVBOXD PICTURE SHAPE AFD_MODE=%u RC=%d\n", wanted, rc);
  return 1;
}

static void publish(const struct picture_facts *facts, struct picture_shape shape) {
  pthread_mutex_lock(&published_lock);
  shown_facts = *facts;
  shown_shape = shape;
  pthread_mutex_unlock(&published_lock);
}

static const char *shape_from(const struct picture_facts *facts) {
  if (!facts->started) return "none";
  if (facts->shape_from_size) return "size";
  return picture_facts_have_shape(facts) ? "stream" : "none";
}

static word read_word(const uint8_t *bytes, int offset) {
  word value;
  memcpy(&value, bytes + offset, sizeof value);
  return value;
}
