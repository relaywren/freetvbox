#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include "monotonic.h"
#include "remote.h"

#define QUEUE_SIZE 32
#define SKIPPED_CODE 0
#define RAW_SOURCE_SHIFT 24
#define RAW_REMOTE_FAMILY_MASK 0xffffu
#define INFRARED_SOURCE 0x10
#define INFRARED_SECOND_SOURCE 0x1e
#define FETCH_REMOTE_FAMILY 0x4664
#define NEC_COMMAND_SHIFT 16
#define NEC_INVERSE_SHIFT 24
#define NEC_IDENTITY_MASK 0xffffffu
#define FETCH_EXTRA_PAIRING 0xa4
#define FETCH_EXTRA_AFTER_OK 0xa5
#define RESTART_IGNORE_MS 1000
#define RELEARN_ABANDON_MS (REMOTE_RELEARN_CANCEL_SECONDS * 1000)

static const char *const file_names[UI_KEY_COUNT] = {
  [UI_KEY_UP] = "up", [UI_KEY_DOWN] = "down", [UI_KEY_LEFT] = "left", [UI_KEY_RIGHT] = "right",
  [UI_KEY_OK] = "ok", [UI_KEY_BACK] = "back", [UI_KEY_VOLUME_UP] = "volup",
  [UI_KEY_VOLUME_DOWN] = "voldown", [UI_KEY_MUTE] = "mute", [UI_KEY_TEXT] = "text",
};
static const enum ui_key learnable_keys[] = {
  UI_KEY_UP, UI_KEY_DOWN, UI_KEY_LEFT, UI_KEY_RIGHT, UI_KEY_OK, UI_KEY_BACK, UI_KEY_VOLUME_UP,
  UI_KEY_VOLUME_DOWN, UI_KEY_MUTE, UI_KEY_TEXT,
};
#define LEARNABLE_COUNT (sizeof learnable_keys / sizeof learnable_keys[0])

struct named_key {
  const char *name;
  enum ui_key key;
};

static const struct named_key named_keys[] = {
  {"up", UI_KEY_UP}, {"down", UI_KEY_DOWN}, {"left", UI_KEY_LEFT}, {"right", UI_KEY_RIGHT},
  {"ok", UI_KEY_OK}, {"back", UI_KEY_BACK}, {"menu", UI_KEY_MENU}, {"exit", UI_KEY_EXIT},
  {"guide", UI_KEY_GUIDE}, {"info", UI_KEY_INFO}, {"chup", UI_KEY_CHANNEL_UP},
  {"chdown", UI_KEY_CHANNEL_DOWN}, {"playpause", UI_KEY_PLAY_PAUSE}, {"stop", UI_KEY_STOP},
  {"rewind", UI_KEY_REWIND}, {"fastforward", UI_KEY_FAST_FORWARD},
  {"forward", UI_KEY_FAST_FORWARD}, {"record", UI_KEY_RECORD}, {"red", UI_KEY_RED},
  {"green", UI_KEY_GREEN}, {"yellow", UI_KEY_YELLOW}, {"blue", UI_KEY_BLUE},
  {"0", UI_KEY_DIGIT_0}, {"1", UI_KEY_DIGIT_1}, {"2", UI_KEY_DIGIT_2}, {"3", UI_KEY_DIGIT_3},
  {"4", UI_KEY_DIGIT_4}, {"5", UI_KEY_DIGIT_5}, {"6", UI_KEY_DIGIT_6}, {"7", UI_KEY_DIGIT_7},
  {"8", UI_KEY_DIGIT_8}, {"9", UI_KEY_DIGIT_9}, {"power", UI_KEY_POWER}, {"text", UI_KEY_TEXT},
  {"clear", UI_KEY_CLEAR}, {"mic", UI_KEY_MIC}, {"netflix", UI_KEY_NETFLIX},
  {"apps", UI_KEY_APPS}, {"numbers", UI_KEY_NUMBER_MODE},
};
#define NAMED_KEY_COUNT (sizeof named_keys / sizeof named_keys[0])

static struct remote_signal queue[QUEUE_SIZE];
static unsigned queue_head;
static unsigned queue_tail;
static pthread_mutex_t queue_lock = PTHREAD_MUTEX_INITIALIZER;
static int keys_held;
static uint32_t codes[UI_KEY_COUNT];
static int known[UI_KEY_COUNT];
static enum ui_key learning_keys[LEARNABLE_COUNT];
static int learning_count;
static int learning_step = -1;
static const char *keys_path;
static long long ignore_until_ms;
static long long last_learning_ms;
static int relearning;
static uint32_t kept_codes[UI_KEY_COUNT];
static int kept_known[UI_KEY_COUNT];

struct fetch_key {
  uint32_t code;
  enum ui_key key;
};

static const struct fetch_key fetch_keys[] = {
  {0xc200, UI_KEY_UP}, {0xc400, UI_KEY_DOWN}, {0xc100, UI_KEY_LEFT}, {0xc300, UI_KEY_RIGHT},
  {0x1004, UI_KEY_OK}, {0xd500, UI_KEY_BACK}, {0xd900, UI_KEY_MENU}, {0xcb00, UI_KEY_EXIT},
  {0xe0, UI_KEY_GUIDE}, {0xd1, UI_KEY_INFO}, {0xde00, UI_KEY_CHANNEL_UP},
  {0xdb00, UI_KEY_CHANNEL_DOWN}, {0xda00, UI_KEY_PLAY_PAUSE}, {0xcd00, UI_KEY_STOP},
  {0xdd00, UI_KEY_REWIND}, {0xcc00, UI_KEY_FAST_FORWARD}, {0xd2, UI_KEY_RECORD},
  {0xce00, UI_KEY_RED}, {0xc900, UI_KEY_GREEN}, {0xc700, UI_KEY_YELLOW}, {0xc800, UI_KEY_BLUE},
  {0x0b30, UI_KEY_DIGIT_0}, {0x0231, UI_KEY_DIGIT_1}, {0x0332, UI_KEY_DIGIT_2},
  {0x0433, UI_KEY_DIGIT_3}, {0x0534, UI_KEY_DIGIT_4}, {0x0635, UI_KEY_DIGIT_5},
  {0x0736, UI_KEY_DIGIT_6}, {0x0837, UI_KEY_DIGIT_7}, {0x0938, UI_KEY_DIGIT_8},
  {0x0a39, UI_KEY_DIGIT_9}, {0xcf00, UI_KEY_CLEAR}, {0x5d, UI_KEY_POWER}, {0xe700, UI_KEY_APPS},
  {0xa0, UI_KEY_NETFLIX}, {0xe900, UI_KEY_MIC}, {0x1003, UI_KEY_NUMBER_MODE}, {0xe6, UI_KEY_TEXT},
};
#define FETCH_KEY_COUNT (sizeof fetch_keys / sizeof fetch_keys[0])

static void push_signal(const struct remote_signal *signal);
static int bluetooth_repeat(enum ui_key key, int released);
static int raw_is_infrared(uint32_t raw);
static int raw_is_fetch_extra(uint32_t raw);
static enum ui_key fetch_key_of(uint32_t code);
static enum ui_key working_remote_key_of(uint32_t code);
static int from_working_remote(uint32_t code);
static void adopt_fetch_remote(void);
static enum ui_key key_by_name(const char *name);
static enum ui_key named_key_by_name(const char *name);
static int code_taken(uint32_t code);
static int optional_key(enum ui_key key);
static int skip_code(uint32_t code);
static int idle(void);
static int finish_learning(void);
static void finish_step(enum ui_key key, uint32_t code);

void remote_push_code(uint32_t code) {
  push_signal(&(struct remote_signal){.code = code, .infrared = !remote_code_is_key(code)});
}

void remote_push_input(uint32_t code, uint32_t raw, int repeated) {
  if (raw_is_fetch_extra(raw)) return;
  push_signal(&(struct remote_signal){
    .code = code, .infrared = raw_is_infrared(raw), .repeated = repeated,
  });
}

void remote_input_text(uint32_t code, uint32_t raw, char *out, size_t size) {
  const enum ui_key key = remote_translate(code);
  if (key >= UI_KEY_DIGIT_0 && key <= UI_KEY_DIGIT_9) snprintf(out, size, "CODE=digit");
  else snprintf(out, size, "CODE=%x RAW=%x", code, raw);
}

void remote_hold_keys(int held) {
  pthread_mutex_lock(&queue_lock);
  keys_held = held != 0;
  if (keys_held) queue_tail = queue_head;
  pthread_mutex_unlock(&queue_lock);
}

void remote_push_other_remote(uint32_t raw) {
  if (!remote_frame_whole(raw)) return;
  push_signal(&(struct remote_signal){
    .code = REMOTE_OTHER_TAG | (raw & NEC_IDENTITY_MASK), .infrared = 1,
  });
}

int remote_frame_whole(uint32_t raw) {
  const uint32_t command = (raw >> NEC_COMMAND_SHIFT) & 0xffu;
  const uint32_t inverse = raw >> NEC_INVERSE_SHIFT;
  return (command ^ inverse) == 0xffu && (raw & RAW_REMOTE_FAMILY_MASK);
}

int remote_pop_code(uint32_t *code) {
  struct remote_signal signal;
  if (!remote_pop_signal(&signal)) return 0;
  *code = signal.code;
  return 1;
}

int remote_pop_signal(struct remote_signal *signal) {
  pthread_mutex_lock(&queue_lock);
  const int available = queue_tail != queue_head;
  if (available) {
    *signal = queue[queue_tail];
    queue_tail = (queue_tail + 1) % QUEUE_SIZE;
  }
  pthread_mutex_unlock(&queue_lock);
  return available;
}

int remote_pop_button(struct remote_signal *signal, int (*captures_button)(void)) {
  while (remote_pop_signal(signal)) {
    const int takes_any_code = remote_learning() || captures_button();
    if (takes_any_code || !remote_signal_is_no_button(signal)) return 1;
  }
  return 0;
}

int remote_load(const char *path) {
  keys_path = path;
  FILE *file = fopen(path, "r");
  if (!file) return 0;
  char name[16];
  unsigned code;
  while (fscanf(file, "%15s %x", name, &code) == 2) {
    const enum ui_key key = key_by_name(name);
    if (key == UI_KEY_NONE) continue;
    codes[key] = code;
    known[key] = 1;
  }
  fclose(file);
  for (size_t i = 0; i < LEARNABLE_COUNT; i++) {
    if (!known[learnable_keys[i]] && learnable_keys[i] != UI_KEY_TEXT) return 0;
  }
  return 1;
}

void remote_push_key(enum ui_key key) {
  if (key > UI_KEY_NONE && key < UI_KEY_COUNT) remote_push_code(REMOTE_KEY_TAG | (uint32_t)key);
}

void remote_push_tv_key(enum ui_key key, int repeated) {
  if (key <= UI_KEY_NONE || key >= UI_KEY_COUNT) return;
  push_signal(&(struct remote_signal){
    .code = REMOTE_TV_KEY_TAG | (uint32_t)key, .repeated = repeated,
  });
}

void remote_push_bluetooth_key(enum ui_key key, int released, int from_pad) {
  if (key <= UI_KEY_NONE || key >= UI_KEY_COUNT) return;
  const uint32_t flags = (released ? REMOTE_RELEASE_FLAG : 0) | (from_pad ? REMOTE_PAD_FLAG : 0);
  push_signal(&(struct remote_signal){
    .code = REMOTE_KEY_TAG | flags | (uint32_t)key, .repeated = bluetooth_repeat(key, released),
  });
}

int remote_code_is_release(uint32_t code) {
  return (code & REMOTE_KEY_TAG_MASK) == REMOTE_KEY_TAG && (code & REMOTE_RELEASE_FLAG);
}

int remote_signal_is_no_button(const struct remote_signal *signal) {
  return !signal->infrared && remote_translate(signal->code) == UI_KEY_NONE;
}

int remote_code_is_other_remote(uint32_t code) {
  return (code & REMOTE_KEY_TAG_MASK) == REMOTE_OTHER_TAG;
}

int remote_code_is_pad(uint32_t code) {
  return (code & REMOTE_KEY_TAG_MASK) == REMOTE_KEY_TAG && (code & REMOTE_PAD_FLAG);
}

int remote_code_is_key(uint32_t code) {
  return (code & REMOTE_KEY_TAG_MASK) == REMOTE_KEY_TAG || remote_code_is_tv_key(code);
}

int remote_code_is_tv_key(uint32_t code) {
  return (code & REMOTE_KEY_TAG_MASK) == REMOTE_TV_KEY_TAG;
}

uint32_t remote_fetch_code(enum ui_key key) {
  for (size_t i = 0; i < FETCH_KEY_COUNT; i++) {
    if (fetch_keys[i].key == key) return fetch_keys[i].code;
  }
  return 0;
}

int remote_push_key_name(const char *name) {
  const enum ui_key learnable = key_by_name(name);
  const int learned = learnable != UI_KEY_NONE && codes[learnable] != SKIPPED_CODE;
  if (learned && !remote_learning()) {
    remote_push_code(codes[learnable]);
    return 0;
  }
  const enum ui_key key = named_key_by_name(name);
  if (key == UI_KEY_NONE) return 1;
  remote_push_key(key);
  return 0;
}

enum ui_key remote_translate(uint32_t code) {
  if (code == SKIPPED_CODE) return UI_KEY_NONE;
  for (size_t i = 0; i < LEARNABLE_COUNT && !remote_code_is_key(code); i++) {
    if (codes[learnable_keys[i]] == code) return learnable_keys[i];
  }
  return working_remote_key_of(code);
}

void remote_learning_start(void) {
  learning_count = 0;
  for (size_t i = 0; i < LEARNABLE_COUNT; i++) {
    if (!known[learnable_keys[i]]) learning_keys[learning_count++] = learnable_keys[i];
  }
  learning_step = learning_count ? 0 : -1;
  last_learning_ms = monotonic_ms();
}

void remote_learning_restart(void) {
  memcpy(kept_codes, codes, sizeof codes);
  memcpy(kept_known, known, sizeof known);
  relearning = 1;
  for (size_t i = 0; i < LEARNABLE_COUNT; i++) {
    codes[learnable_keys[i]] = 0;
    known[learnable_keys[i]] = 0;
  }
  pthread_mutex_lock(&queue_lock);
  queue_tail = queue_head;
  pthread_mutex_unlock(&queue_lock);
  last_learning_ms = monotonic_ms();
  ignore_until_ms = last_learning_ms + RESTART_IGNORE_MS;
  remote_learning_start();
}

int remote_learning_abandoned(void) {
  return relearning && !remote_learning_skippable() && idle();
}

int remote_learning_skip_idle(void) {
  if (!relearning || !remote_learning_skippable() || !idle()) return 0;
  while (learning_step < learning_count) finish_step(learning_keys[learning_step], SKIPPED_CODE);
  return finish_learning();
}

void remote_learning_cancel(void) {
  memcpy(codes, kept_codes, sizeof codes);
  memcpy(known, kept_known, sizeof known);
  relearning = 0;
  learning_step = -1;
}

int remote_learning(void) {
  return learning_step >= 0;
}

enum ui_key remote_learning_wanted(void) {
  return remote_learning() ? learning_keys[learning_step] : UI_KEY_NONE;
}

int remote_learning_skippable(void) {
  return remote_learning() && optional_key(remote_learning_wanted());
}

int remote_learning_step(void) {
  return learning_step;
}

int remote_learning_steps(void) {
  return learning_count;
}

enum ui_key remote_learning_cancel_key(void) {
  return remote_learning_wanted() == UI_KEY_EXIT ? UI_KEY_BACK : UI_KEY_EXIT;
}

int remote_learning_cancels(uint32_t code) {
  if (!relearning || !remote_learning()) return 0;
  return working_remote_key_of(code) == remote_learning_cancel_key();
}

int remote_learn_code(uint32_t code) {
  if (!remote_learning() || code == SKIPPED_CODE || remote_code_is_other_remote(code)) return 0;
  last_learning_ms = monotonic_ms();
  if (!relearning && from_working_remote(code)) {
    adopt_fetch_remote();
    return remote_save() ? -1 : 1;
  }
  if (remote_code_is_key(code) || last_learning_ms < ignore_until_ms) return 0;
  const enum ui_key wanted = remote_learning_wanted();
  const int skip = optional_key(wanted) && skip_code(code);
  if (!skip && code_taken(code)) return 0;
  finish_step(wanted, skip ? SKIPPED_CODE : code);
  if (learning_step < learning_count) return 0;
  return finish_learning();
}

int remote_save(void) {
  if (!keys_path) return 1;
  char temporary[256];
  snprintf(temporary, sizeof temporary, "%s.new", keys_path);
  FILE *file = fopen(temporary, "w");
  if (!file) return 1;
  for (size_t i = 0; i < LEARNABLE_COUNT; i++) {
    const enum ui_key key = learnable_keys[i];
    if (known[key]) fprintf(file, "%s %08x\n", file_names[key], codes[key]);
  }
  const int failed = fflush(file) || fsync(fileno(file));
  if (fclose(file) || failed) return 1;
  return rename(temporary, keys_path) ? 1 : 0;
}

static int bluetooth_repeat(enum ui_key key, int released) {
  static enum ui_key held;
  static int64_t held_at_ms;
  const int64_t now = monotonic_ms();
  const int repeated = !released && key == held && now - held_at_ms < REMOTE_HELD_GAP_MS;
  held = released ? UI_KEY_NONE : key;
  held_at_ms = now;
  return repeated;
}

static void push_signal(const struct remote_signal *signal) {
  pthread_mutex_lock(&queue_lock);
  const unsigned next = (queue_head + 1) % QUEUE_SIZE;
  if (!keys_held && next != queue_tail) {
    queue[queue_head] = *signal;
    queue[queue_head].at_ms = monotonic_ms();
    queue_head = next;
  }
  pthread_mutex_unlock(&queue_lock);
}

static int raw_is_infrared(uint32_t raw) {
  const uint32_t source = raw >> RAW_SOURCE_SHIFT;
  return (source == INFRARED_SOURCE || source == INFRARED_SECOND_SOURCE) &&
    (raw & RAW_REMOTE_FAMILY_MASK);
}

static int raw_is_fetch_extra(uint32_t raw) {
  const uint32_t command = (raw >> NEC_COMMAND_SHIFT) & 0xffu;
  return raw_is_infrared(raw) && (raw & RAW_REMOTE_FAMILY_MASK) == FETCH_REMOTE_FAMILY &&
    (command == FETCH_EXTRA_PAIRING || command == FETCH_EXTRA_AFTER_OK);
}

static enum ui_key fetch_key_of(uint32_t code) {
  for (size_t i = 0; i < FETCH_KEY_COUNT; i++) {
    if (fetch_keys[i].code == code) return fetch_keys[i].key;
  }
  return UI_KEY_NONE;
}

static enum ui_key working_remote_key_of(uint32_t code) {
  if (!remote_code_is_key(code)) return fetch_key_of(code);
  const uint32_t key = code & REMOTE_KEY_MASK;
  return key < UI_KEY_COUNT ? (enum ui_key)key : UI_KEY_NONE;
}

static int from_working_remote(uint32_t code) {
  return remote_code_is_key(code) || (learning_step == 0 && fetch_key_of(code) != UI_KEY_NONE);
}

static void adopt_fetch_remote(void) {
  for (size_t i = 0; i < LEARNABLE_COUNT; i++) {
    const enum ui_key key = learnable_keys[i];
    if (known[key]) continue;
    codes[key] = remote_fetch_code(key);
    known[key] = 1;
  }
  learning_step = -1;
}

static int skip_code(uint32_t code) {
  const int learned_ok = known[UI_KEY_OK] && code == codes[UI_KEY_OK];
  const int old_ok = relearning && kept_known[UI_KEY_OK] && code == kept_codes[UI_KEY_OK];
  return learned_ok || old_ok || fetch_key_of(code) == UI_KEY_OK;
}

static int idle(void) {
  return remote_learning() && monotonic_ms() - last_learning_ms >= RELEARN_ABANDON_MS;
}

static int finish_learning(void) {
  learning_step = -1;
  relearning = 0;
  return remote_save() ? -1 : 1;
}

static void finish_step(enum ui_key key, uint32_t code) {
  codes[key] = code;
  known[key] = 1;
  learning_step++;
}

static int optional_key(enum ui_key key) {
  return key == UI_KEY_VOLUME_UP || key == UI_KEY_VOLUME_DOWN || key == UI_KEY_MUTE ||
    key == UI_KEY_TEXT;
}

static enum ui_key key_by_name(const char *name) {
  for (size_t i = 0; i < LEARNABLE_COUNT; i++) {
    if (strcmp(file_names[learnable_keys[i]], name) == 0) return learnable_keys[i];
  }
  return UI_KEY_NONE;
}

static enum ui_key named_key_by_name(const char *name) {
  for (size_t i = 0; i < NAMED_KEY_COUNT; i++) {
    if (strcmp(named_keys[i].name, name) == 0) return named_keys[i].key;
  }
  return UI_KEY_NONE;
}

static int code_taken(uint32_t code) {
  for (size_t i = 0; i < LEARNABLE_COUNT; i++) {
    if (known[learnable_keys[i]] && codes[learnable_keys[i]] == code) return 1;
  }
  return 0;
}
