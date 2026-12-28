#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "bt_keymap.h"
#include "cec_messages.h"
#include "display.h"
#include "maker_library.h"
#include "monotonic.h"
#include "nexus_sizes.h"
#include "remote.h"
#include "settings.h"
#include "tv_ask_plan.h"
#include "tv_cec.h"
#include "tv_follow.h"
#include "tv_power_report.h"

int yhw_vout_setHdmiCecInit(void);
int yhw_vout_sendHdmiCecMessage(int destination, int opcode, int length, const uint8_t *operands);
int yhw_vout_getStbHdmiCecInfo(uint8_t *info);
int yhw_vout_getHdmiConnectStatus(int *connected, int *powered);
typedef void (*cec_received_fn)(const uint8_t *buffer, unsigned length, const uint8_t *physical,
  uint8_t logical);
int yhw_vout_setHdmiCecCallback(cec_received_fn callback);
void NEXUS_Platform_GetConfiguration(void *configuration);
void NEXUS_Cec_GetSettings(void *cec, void *settings);
int NEXUS_Cec_SetSettings(void *cec, const void *settings);
int NEXUS_Cec_GetStatus(void *cec, void *status);

#define CEC_INFO_BYTES 16
#define CEC_RETRY_US 200000
#define CEC_GAP_US 400000
#define CEC_MESSAGE_LIMIT 16
#define CEC_FIRST_QUERY_SECONDS 20
#define CEC_QUERY_TICK_SECONDS 1
#define CEC_OPEN_RETRY_SECONDS 5
#define CEC_NAME_LIMIT 14
#define CEC_OUTBOX_SIZE 16
#define CEC_KEY_PAIR 2
#define CEC_KEY_FRAME_LIMIT 8
#define CEC_ADDRESS_BYTES_BEFORE_OPCODE 2
#define CEC_ABORT_WRONG_MODE 0x01
#define CEC_DEVICE_FILE "/tmp/sda1/freetvbox/cec-device.txt"
#define CEC_DEVICE_NAME_LIMIT 16
#define CEC_TV_OFF_FILE "/tmp/sda1/freetvbox/tv-off.txt"
#define CEC_TV_OFF_NAME_LIMIT 32
#define CEC_TV_OFF_CHECK_SECONDS 5
#define CEC_ACTIVE_FILE "/tmp/sda1/freetvbox/cec-active"
#define CEC_ACTIVE_TEMP_FILE CEC_ACTIVE_FILE ".new"
#define NEXUS_CONFIGURATION_BYTES 4096
#define NEXUS_CONFIGURATION_CEC_OFFSET 0x104
#define NEXUS_CEC_SETTINGS_WORDS 256
#define NEXUS_CEC_POLLING_OFF_BYTE 40
#define NEXUS_CEC_LOGICAL_BYTE 41
#define NEXUS_CEC_DEVICE_TYPE_WORD 11
#define NEXUS_CEC_STATUS_WORDS 256
#define NEXUS_CEC_STATUS_LOGICAL_BYTE 3

static volatile int ready;
static pthread_mutex_t send_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t reply_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t box_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t outbox_filled = PTHREAD_COND_INITIALIZER;
static volatile int hotplug_noted;
static struct tv_follow follow;
static struct tv_power_report power_report;
static struct tv_ask_plan ask_plan = {.awake = 1};
static char osd_name[CEC_NAME_LIMIT + 1];
static struct cec_box box = {
  .logical = CEC_ADDRESS_BROADCAST, .device_type = CEC_DEVICE_TYPE_TUNER, .awake = 1,
};
static struct cec_hold hold;
static struct cec_reply outbox[CEC_OUTBOX_SIZE];
static unsigned outbox_head;
static unsigned outbox_tail;
static int active_unsaved;

static void *start_thread(void *argument);
static void *turn_on_thread(void *argument);
static void *outbox_thread(void *argument);
static void *query_thread(void *argument);
static void *try_turn_off_thread(void *argument);
static struct cec_tv_off_way chosen_tv_off_way(void);
static void list_tv_off_ways(char *out, size_t size);
static void send_tv_off(enum cec_tv_off_frames frames);
static int read_physical_address(void);
static int address_usable(const uint8_t physical[2]);
static void load_active(void);
static void save_active(int active);
static void note_active_change(int was_active);
static void claim_device(void);
static const char *read_first_word(const char *path, char *word, size_t size);
static void *nexus_cec_handle(void);
static int set_nexus_claim(void *cec, struct cec_claim claim);
static uint8_t nexus_logical(void *cec);
static void announce_device(void);
static void announce_active_source(void);
static int send_message(const char *name, int destination, int opcode, int length,
  const uint8_t *operands);
static int send_within(int attempts, const char *name, int destination, int opcode, int length,
  const uint8_t *operands);
static void send_reply(const struct cec_reply *reply);
static void send_capabilities_if_panasonic(void);
static void set_capabilities_sent(int sent);
static void log_sent(const char *name, int destination, int opcode, int length,
  const uint8_t *operands, int attempt, int rc);
static void query_power(void);
static void query_names(void);
static void open_once_connected(void);
static void note_display_connection(void);
static int display_connected(void);
static int power_query_due(void);
static unsigned names_due(void);
static int doubt_standby_report(const char *reason);
static void ask_after(const char *reason);
static void note_key_used(const char *reason);
static void check_power_now(void);
static void ask_names_again(void);
static void note_tv_message(const struct cec_frame *frame);
static int tells_of_wake(uint8_t opcode);
static void note_name_answers(const struct cec_frame *frame);
static void act_on_follow(enum tv_follow_action action);
static void log_follow_change(enum cec_tv_power power, enum tv_input input);
static void *answer_wake_thread(void *argument);
static void receive_message(const uint8_t *buffer, unsigned length, const uint8_t *physical,
  uint8_t logical);
static void log_frame(const struct cec_frame *frame);
static void answer_frame(const struct cec_frame *frame, uint8_t logical);
static void post_replies(const struct cec_reply *replies, int count);
static void post_key_pair(const struct cec_reply pair[CEC_KEY_PAIR]);
static int key_pair_fits(void);
static void add_to_outbox(const struct cec_reply *reply);
static unsigned outbox_room(void);
static unsigned key_frames_waiting(void);
static void handle_key_frame(const struct cec_frame *frame);
static void read_reply(const struct cec_frame *frame);

void tv_cec_start(void) {
  pthread_t thread;
  if (pthread_create(&thread, NULL, start_thread, NULL)) return;
  pthread_detach(thread);
}

void tv_cec_copy_reply(enum ui_cec_reply *reply, char *name, size_t size) {
  pthread_mutex_lock(&reply_lock);
  *reply = tv_power_report_reply(&power_report, monotonic_ms());
  snprintf(name, size, "%s", osd_name);
  pthread_mutex_unlock(&reply_lock);
}

void tv_cec_turn_off(enum tv_cec_off_moment moment) {
  if (!ready) return;
  const struct cec_tv_off_way way = chosen_tv_off_way();
  const enum tv_cec_off_moment way_moment = way.after_mute
    ? TV_CEC_OFF_AFTER_MUTE
    : TV_CEC_OFF_BEFORE_MUTE;
  if (moment != way_moment) return;
  printf("FREETVBOXD CEC TV_OFF WAY=%s\n", way.name);
  send_tv_off(way.frames);
  set_capabilities_sent(0);
}

int tv_cec_try_turn_off(const char *way_name, char *out, size_t size) {
  if (!ready) {
    snprintf(out, size, "CEC not ready\n");
    return -1;
  }
  const struct cec_tv_off_way *way = cec_tv_off_way_of_name(way_name);
  if (!way) {
    list_tv_off_ways(out, size);
    return -1;
  }
  pthread_t thread;
  if (pthread_create(&thread, NULL, try_turn_off_thread, (void *)way)) {
    snprintf(out, size, "Thread failed\n");
    return -1;
  }
  pthread_detach(thread);
  snprintf(out, size, "SENDING %s; TV power check in %d s\n", way->name, CEC_TV_OFF_CHECK_SECONDS);
  return 0;
}

void tv_cec_turn_on(void) {
  if (!ready) return;
  pthread_t thread;
  if (pthread_create(&thread, NULL, turn_on_thread, NULL)) return;
  pthread_detach(thread);
}

void tv_cec_ask_input(void) {
  if (!ready) return;
  ask_after("bedtime");
  const struct cec_reply question = cec_ask_active_source();
  post_replies(&question, 1);
}

int tv_cec_shows_box(void) {
  pthread_mutex_lock(&box_lock);
  const int shows = ready && cec_tv_shows_box(&box);
  pthread_mutex_unlock(&box_lock);
  return shows;
}

int tv_cec_press_tv_key(uint8_t code) {
  if (!ready) return -1;
  const struct cec_reply press[CEC_KEY_PAIR] = {
    {"USER_CONTROL_PRESSED", CEC_ADDRESS_TV, CEC_USER_CONTROL_PRESSED, {code}, 1},
    {"USER_CONTROL_RELEASED", CEC_ADDRESS_TV, CEC_USER_CONTROL_RELEASED, {0}, 0},
  };
  post_key_pair(press);
  return 0;
}

void tv_cec_note_own_key(void) {
  if (!ready || !settings_tv_control()) return;
  struct cec_reply replies[CEC_REPLY_LIMIT];
  pthread_mutex_lock(&box_lock);
  const int was_active = box.active;
  const int count = cec_own_key_replies(&box, replies);
  note_active_change(was_active);
  pthread_mutex_unlock(&box_lock);
  if (count) printf("FREETVBOXD CEC ONE_TOUCH_PLAY\n");
  post_replies(replies, count);
}

void tv_cec_note_standby(enum standby_cause cause) {
  pthread_mutex_lock(&box_lock);
  box.awake = 0;
  tv_follow_enter_standby(&follow, cause);
  pthread_mutex_unlock(&box_lock);
  pthread_mutex_lock(&reply_lock);
  tv_ask_note_standby(&ask_plan, monotonic_ms());
  pthread_mutex_unlock(&reply_lock);
  printf("FREETVBOXD CEC STANDBY CAUSE=%s\n", cause == STANDBY_CAUSE_TV_OFF ? "tv-off" : "box");
}

void tv_cec_note_awake(void) {
  pthread_mutex_lock(&box_lock);
  box.awake = 1;
  tv_follow_wake(&follow, monotonic_ms());
  pthread_mutex_unlock(&box_lock);
  doubt_standby_report("wake");
  pthread_mutex_lock(&reply_lock);
  tv_ask_note_awake(&ask_plan, monotonic_ms());
  pthread_mutex_unlock(&reply_lock);
}

void tv_cec_note_use(void) {
  note_key_used("use");
}

void tv_cec_note_screensaver(void) {
  ask_after("screensaver");
}

void tv_cec_note_hotplug(void) {
  hotplug_noted = 1;
}

void tv_cec_answer_tv_wake(void) {
  if (!ready) return;
  pthread_t thread;
  if (pthread_create(&thread, NULL, answer_wake_thread, NULL)) return;
  pthread_detach(thread);
}

static void *start_thread(void *argument) {
  (void)argument;
  open_once_connected();
  ready = 1;
  read_physical_address();
  load_active();
  claim_device();
  printf("FREETVBOXD CEC CALLBACK RC=%d\n", yhw_vout_setHdmiCecCallback(receive_message));
  pthread_t thread;
  if (!pthread_create(&thread, NULL, outbox_thread, NULL)) pthread_detach(thread);
  announce_device();
  if (!pthread_create(&thread, NULL, query_thread, NULL)) pthread_detach(thread);
  return NULL;
}

static void open_once_connected(void) {
  int logged = 0;
  for (;;) {
    const int rc = yhw_vout_setHdmiCecInit();
    if (!rc || rc != logged) printf("FREETVBOXD CEC INIT RC=%d\n", rc);
    if (!rc) return;
    logged = rc;
    do sleep(CEC_OPEN_RETRY_SECONDS); while (!display_connected());
  }
}

static void *turn_on_thread(void *argument) {
  (void)argument;
  if (!send_message("IMAGE_VIEW_ON", CEC_ADDRESS_TV, CEC_IMAGE_VIEW_ON, 1, NULL)) {
    ask_after("image-view-on");
  }
  usleep(CEC_GAP_US);
  send_message("TEXT_VIEW_ON", CEC_ADDRESS_TV, CEC_TEXT_VIEW_ON, 1, NULL);
  usleep(CEC_GAP_US);
  announce_active_source();
  usleep(CEC_GAP_US);
  send_capabilities_if_panasonic();
  return NULL;
}

static void *answer_wake_thread(void *argument) {
  (void)argument;
  announce_active_source();
  usleep(CEC_GAP_US);
  send_capabilities_if_panasonic();
  return NULL;
}

static void *outbox_thread(void *argument) {
  (void)argument;
  for (;;) {
    pthread_mutex_lock(&box_lock);
    while (outbox_head == outbox_tail && !active_unsaved) {
      pthread_cond_wait(&outbox_filled, &box_lock);
    }
    if (outbox_head == outbox_tail) {
      active_unsaved = 0;
      const int active = box.active;
      pthread_mutex_unlock(&box_lock);
      save_active(active);
      continue;
    }
    const struct cec_reply reply = outbox[outbox_tail];
    outbox_tail = (outbox_tail + 1) % CEC_OUTBOX_SIZE;
    pthread_mutex_unlock(&box_lock);
    send_reply(&reply);
  }
  return NULL;
}

static void *query_thread(void *argument) {
  (void)argument;
  sleep(CEC_FIRST_QUERY_SECONDS);
  for (;;) {
    note_display_connection();
    if (power_query_due()) query_power();
    if (names_due()) query_names();
    sleep(CEC_QUERY_TICK_SECONDS);
  }
  return NULL;
}

static void *try_turn_off_thread(void *argument) {
  const struct cec_tv_off_way *way = argument;
  printf("FREETVBOXD CEC TV_OFF_EXPERIMENT WAY=%s\n", way->name);
  send_tv_off(way->frames);
  sleep(CEC_TV_OFF_CHECK_SECONDS);
  check_power_now();
  return NULL;
}

static struct cec_tv_off_way chosen_tv_off_way(void) {
  char name[CEC_TV_OFF_NAME_LIMIT] = {0};
  if (!read_first_word(CEC_TV_OFF_FILE, name, sizeof name)) return cec_tv_off_default();
  const struct cec_tv_off_way *way = cec_tv_off_way_of_name(name);
  if (way) return *way;
  printf("FREETVBOXD CEC TV_OFF_UNKNOWN NAME=%s\n", name);
  return cec_tv_off_default();
}

static void list_tv_off_ways(char *out, size_t size) {
  size_t used = (size_t)snprintf(out, size, "Unknown variant. Use one of:");
  for (unsigned i = 0; i < cec_tv_off_way_count && used < size; i++) {
    used += (size_t)snprintf(out + used, size - used, " %s", cec_tv_off_ways[i].name);
  }
  if (used < size) snprintf(out + used, size - used, "\n");
}

static void send_tv_off(enum cec_tv_off_frames frames) {
  struct cec_reply replies[CEC_REPLY_LIMIT];
  pthread_mutex_lock(&box_lock);
  const int count = cec_tv_off_replies(frames, &box, replies);
  pthread_mutex_unlock(&box_lock);
  for (int i = 0; i < count; i++) {
    if (i) usleep(CEC_GAP_US);
    send_reply(&replies[i]);
  }
  if (frames != CEC_TV_OFF_INACTIVE_THEN_DIRECT) return;
  pthread_mutex_lock(&box_lock);
  const int was_active = box.active;
  box.active = 0;
  note_active_change(was_active);
  pthread_mutex_unlock(&box_lock);
  post_replies(NULL, 0);
}

static void note_display_connection(void) {
  const int connected = display_connected();
  const int hotplug = hotplug_noted;
  if (hotplug) hotplug_noted = 0;
  const int64_t now = monotonic_ms();
  pthread_mutex_lock(&reply_lock);
  const int was_connected = ask_plan.connected;
  if (hotplug) tv_ask_note_hotplug(&ask_plan, connected, now);
  else tv_ask_note_connection(&ask_plan, connected, now);
  pthread_mutex_unlock(&reply_lock);
  if (!hotplug && connected == was_connected) return;
  printf("FREETVBOXD CEC DISPLAY CONNECTED=%d HOTPLUG=%d\n", connected, hotplug);
}

static int display_connected(void) {
  int connected = 0;
  int powered = 0;
  return yhw_vout_getHdmiConnectStatus(&connected, &powered) != 0 || connected;
}

static int power_query_due(void) {
  const int64_t now = monotonic_ms();
  const int follows = settings_follow_tv();
  pthread_mutex_lock(&reply_lock);
  const enum ui_cec_reply reply = tv_power_report_reply(&power_report, now);
  const int due = tv_ask_power_due(&ask_plan, reply, follows, now);
  pthread_mutex_unlock(&reply_lock);
  return due;
}

static unsigned names_due(void) {
  pthread_mutex_lock(&reply_lock);
  const unsigned due = tv_ask_names_due(&ask_plan, monotonic_ms());
  pthread_mutex_unlock(&reply_lock);
  return due;
}

static int doubt_standby_report(const char *reason) {
  pthread_mutex_lock(&reply_lock);
  const int doubted = tv_power_report_doubt_standby(&power_report, monotonic_ms());
  pthread_mutex_unlock(&reply_lock);
  if (doubted) printf("FREETVBOXD CEC STANDBY_REPORT_DOUBTED CAUSE=%s\n", reason);
  return doubted;
}

static void ask_after(const char *reason) {
  doubt_standby_report(reason);
  pthread_mutex_lock(&reply_lock);
  tv_ask_note_event(&ask_plan, monotonic_ms());
  pthread_mutex_unlock(&reply_lock);
}

static void note_key_used(const char *reason) {
  const int doubted = doubt_standby_report(reason);
  const int64_t now = monotonic_ms();
  pthread_mutex_lock(&reply_lock);
  tv_ask_note_key(&ask_plan, doubted, tv_power_report_reply(&power_report, now), now);
  pthread_mutex_unlock(&reply_lock);
}

static void check_power_now(void) {
  pthread_mutex_lock(&reply_lock);
  tv_ask_note_tv_sign(&ask_plan, monotonic_ms());
  pthread_mutex_unlock(&reply_lock);
}

static void ask_names_again(void) {
  pthread_mutex_lock(&reply_lock);
  tv_ask_names_again(&ask_plan);
  pthread_mutex_unlock(&reply_lock);
}

static void note_tv_message(const struct cec_frame *frame) {
  if (frame->source != CEC_ADDRESS_TV || !tells_of_wake(frame->opcode)) return;
  const int64_t now = monotonic_ms();
  pthread_mutex_lock(&reply_lock);
  tv_ask_note_tv_message(&ask_plan, tv_power_report_reply(&power_report, now), now);
  pthread_mutex_unlock(&reply_lock);
}

static int tells_of_wake(uint8_t opcode) {
  switch (opcode) {
  case CEC_FEATURE_ABORT:
  case CEC_STANDBY:
  case CEC_SET_OSD_NAME:
  case CEC_DEVICE_VENDOR_ID:
  case CEC_GIVE_POWER_STATUS:
  case CEC_REPORT_POWER_STATUS:
  case CEC_USER_CONTROL_PRESSED:
  case CEC_USER_CONTROL_RELEASED:
    return 0;
  default:
    return 1;
  }
}

static int read_physical_address(void) {
  uint8_t info[CEC_INFO_BYTES] = {0};
  const int info_rc = yhw_vout_getStbHdmiCecInfo(info);
  if (info_rc) {
    printf("FREETVBOXD CEC ADDRESS_FAILED RC=%d\n", info_rc);
    return 0;
  }
  pthread_mutex_lock(&box_lock);
  const int kept = address_usable(box.physical) && !address_usable(info);
  const int changed = !kept && (box.physical[0] != info[0] || box.physical[1] != info[1]);
  if (changed) memcpy(box.physical, info, sizeof box.physical);
  pthread_mutex_unlock(&box_lock);
  printf("FREETVBOXD CEC ADDRESS=%02x%02x%s\n", info[0], info[1], kept ? " KEPT_LAST" : "");
  return changed;
}

static int address_usable(const uint8_t physical[2]) {
  const int unset = !physical[0] && !physical[1];
  const int invalid = physical[0] == 0xff && physical[1] == 0xff;
  return !unset && !invalid;
}

static void load_active(void) {
  FILE *file = fopen(CEC_ACTIVE_FILE, "r");
  if (!file) return;
  const int active = fgetc(file) == '1';
  fclose(file);
  pthread_mutex_lock(&box_lock);
  box.active = active;
  pthread_mutex_unlock(&box_lock);
  printf("FREETVBOXD CEC ACTIVE=%d LOADED\n", active);
}

static void save_active(int active) {
  FILE *file = fopen(CEC_ACTIVE_TEMP_FILE, "w");
  if (!file) return;
  const int printed = fprintf(file, "%d\n", active) > 0;
  const int flushed = !fflush(file) && !fsync(fileno(file));
  const int closed = !fclose(file);
  if (printed && flushed && closed && !rename(CEC_ACTIVE_TEMP_FILE, CEC_ACTIVE_FILE)) return;
  unlink(CEC_ACTIVE_TEMP_FILE);
  printf("FREETVBOXD CEC ACTIVE_SAVE_FAILED\n");
}

static void note_active_change(int was_active) {
  if (box.active == was_active) return;
  printf("FREETVBOXD CEC ACTIVE=%d\n", box.active);
  active_unsaved = 1;
}

static void claim_device(void) {
  char name[CEC_DEVICE_NAME_LIMIT] = {0};
  const struct cec_claim claim = cec_claim_of_name(read_first_word(CEC_DEVICE_FILE, name,
    sizeof name));
  void *cec = nexus_cec_handle();
  const int keeps_polled = claim.logical == CEC_ADDRESS_UNKNOWN;
  const int rc = !cec ? -1 : keeps_polled ? 0 : set_nexus_claim(cec, claim);
  const uint8_t logical = cec ? nexus_logical(cec) : CEC_ADDRESS_UNKNOWN;
  const int claimed = rc == 0 && (keeps_polled || logical == claim.logical);
  pthread_mutex_lock(&box_lock);
  box.device_type = claimed ? claim.device_type : CEC_DEVICE_TYPE_TUNER;
  const uint8_t device_type = box.device_type;
  pthread_mutex_unlock(&box_lock);
  printf("FREETVBOXD CEC CLAIM NAME=%s TYPE=%x LOGICAL=%x RC=%d\n", name[0] ? name : "default",
    device_type, logical, rc);
}

static const char *read_first_word(const char *path, char *word, size_t size) {
  FILE *file = fopen(path, "r");
  if (!file) return NULL;
  const int read = fgets(word, (int)size, file) != NULL;
  fclose(file);
  if (!read) return NULL;
  word[strcspn(word, " \t\r\n")] = 0;
  return word;
}

static void *nexus_cec_handle(void) {
  static uint8_t configuration[NEXUS_CONFIGURATION_BYTES] __attribute__((aligned(8)));
  if (!maker_can(MAKER_TV_NAME)) return NULL;
  NEXUS_Platform_GetConfiguration(configuration);
  void *cec = NULL;
  memcpy(&cec, configuration + NEXUS_CONFIGURATION_CEC_OFFSET, sizeof cec);
  return nexus_size_fits(NEXUS_SIZE_CEC, cec) ? cec : NULL;
}

static int set_nexus_claim(void *cec, struct cec_claim claim) {
  uint32_t settings[NEXUS_CEC_SETTINGS_WORDS] = {0};
  NEXUS_Cec_GetSettings(cec, settings);
  uint8_t *bytes = (uint8_t *)settings;
  bytes[NEXUS_CEC_POLLING_OFF_BYTE] = 1;
  bytes[NEXUS_CEC_LOGICAL_BYTE] = claim.logical;
  settings[NEXUS_CEC_DEVICE_TYPE_WORD] = claim.device_type;
  return NEXUS_Cec_SetSettings(cec, settings);
}

static uint8_t nexus_logical(void *cec) {
  uint32_t status[NEXUS_CEC_STATUS_WORDS] = {0};
  if (NEXUS_Cec_GetStatus(cec, status)) return CEC_ADDRESS_UNKNOWN;
  const uint8_t logical = ((const uint8_t *)status)[NEXUS_CEC_STATUS_LOGICAL_BYTE];
  return logical <= CEC_ADDRESS_BROADCAST ? logical : CEC_ADDRESS_UNKNOWN;
}

static void announce_device(void) {
  pthread_mutex_lock(&box_lock);
  const struct cec_reply report = {"REPORT_PHYSICAL_ADDRESS", CEC_ADDRESS_BROADCAST,
    CEC_REPORT_PHYSICAL_ADDRESS, {box.physical[0], box.physical[1], box.device_type}, 3};
  pthread_mutex_unlock(&box_lock);
  post_replies(&report, 1);
}

static void announce_active_source(void) {
  read_physical_address();
  pthread_mutex_lock(&box_lock);
  const uint8_t address[2] = {box.physical[0], box.physical[1]};
  pthread_mutex_unlock(&box_lock);
  if (send_message("ACTIVE_SOURCE", CEC_ADDRESS_BROADCAST, CEC_ACTIVE_SOURCE, 3, address)) return;
  pthread_mutex_lock(&box_lock);
  const int was_active = box.active;
  box.active = 1;
  box.route_heard = 1;
  note_active_change(was_active);
  pthread_mutex_unlock(&box_lock);
  const struct cec_reply menu = cec_menu_activated();
  post_replies(&menu, 1);
}

static int send_message(const char *name, int destination, int opcode, int length,
  const uint8_t *operands) {
  return send_within(TV_ASK_SEND_ATTEMPTS, name, destination, opcode, length, operands);
}

static int send_within(int attempts, const char *name, int destination, int opcode, int length,
  const uint8_t *operands) {
  int rc = -1;
  for (int attempt = 1; attempt <= attempts; attempt++) {
    pthread_mutex_lock(&send_lock);
    rc = yhw_vout_sendHdmiCecMessage(destination, opcode, length, operands);
    pthread_mutex_unlock(&send_lock);
    log_sent(name, destination, opcode, length, operands, attempt, rc);
    if (rc == 0) return 0;
    usleep(CEC_RETRY_US);
  }
  return rc;
}

static void send_reply(const struct cec_reply *reply) {
  const int rc = send_message(reply->name, reply->destination, reply->opcode,
    (int)reply->operand_count + 1, reply->operands);
  if (rc == 0 && reply->opcode == CEC_VENDOR_COMMAND) set_capabilities_sent(1);
}

static void send_capabilities_if_panasonic(void) {
  pthread_mutex_lock(&box_lock);
  const int wanted = box.tv_panasonic && !box.capabilities_sent;
  pthread_mutex_unlock(&box_lock);
  if (!wanted) return;
  const struct cec_reply capabilities = cec_panasonic_capabilities();
  send_reply(&capabilities);
}

static void set_capabilities_sent(int sent) {
  pthread_mutex_lock(&box_lock);
  box.capabilities_sent = sent;
  pthread_mutex_unlock(&box_lock);
}

static void log_sent(const char *name, int destination, int opcode, int length,
  const uint8_t *operands, int attempt, int rc) {
  const int key_frame = opcode == CEC_USER_CONTROL_PRESSED;
  const int shown = operands && !key_frame && length > 1 ? length - 1 : 0;
  char bytes[CEC_MESSAGE_LIMIT * 3 + 1] = {0};
  for (int i = 0; i < shown && i < CEC_MESSAGE_LIMIT; i++) {
    sprintf(bytes + i * 3, "%02x ", operands[i]);
  }
  printf("FREETVBOXD CEC SENT %s DST=%x OPCODE=%02x OPERANDS=%sATTEMPT=%d RC=%d\n", name,
    destination, opcode, bytes, attempt, rc);
}

static void query_power(void) {
  const int64_t now = monotonic_ms();
  pthread_mutex_lock(&reply_lock);
  const int attempts = tv_ask_power_attempts(&ask_plan);
  tv_power_report_ask(&power_report, now);
  tv_ask_note_power_asked(&ask_plan, now);
  pthread_mutex_unlock(&reply_lock);
  const int rc = send_within(attempts, "GIVE_POWER_STATUS", CEC_ADDRESS_TV,
    CEC_GIVE_POWER_STATUS, 1, NULL);
  pthread_mutex_lock(&reply_lock);
  tv_ask_note_power_sent(&ask_plan, rc == 0);
  pthread_mutex_unlock(&reply_lock);
}

static void query_names(void) {
  if (read_physical_address()) announce_device();
  const int64_t now = monotonic_ms();
  pthread_mutex_lock(&reply_lock);
  const unsigned due = tv_ask_names_due(&ask_plan, now);
  tv_ask_note_names_asked(&ask_plan, now);
  pthread_mutex_unlock(&reply_lock);
  if (due & TV_NAME_OSD) {
    usleep(CEC_GAP_US);
    send_message("GIVE_OSD_NAME", CEC_ADDRESS_TV, CEC_GIVE_OSD_NAME, 1, NULL);
  }
  if (!(due & TV_NAME_VENDOR)) return;
  usleep(CEC_GAP_US);
  send_message("GIVE_VENDOR_ID", CEC_ADDRESS_TV, CEC_GIVE_DEVICE_VENDOR_ID, 1, NULL);
}

static void receive_message(const uint8_t *buffer, unsigned length, const uint8_t *physical,
  uint8_t logical) {
  (void)physical;
  if (!buffer || length == 0) return;
  const uint8_t *addresses = buffer - CEC_ADDRESS_BYTES_BEFORE_OPCODE;
  struct cec_frame frame;
  if (!cec_frame_read(buffer, length, addresses, logical, &frame)) {
    printf("FREETVBOXD CEC IGNORED_OWN OPCODE=%02x\n", buffer[0]);
    return;
  }
  log_frame(&frame);
  read_reply(&frame);
  answer_frame(&frame, logical);
  handle_key_frame(&frame);
}

static void log_frame(const struct cec_frame *frame) {
  const int key_frame = frame->opcode == CEC_USER_CONTROL_PRESSED ||
    frame->opcode == CEC_USER_CONTROL_RELEASED;
  const unsigned shown = key_frame ? 0 : frame->operand_count;
  char bytes[CEC_MESSAGE_LIMIT * 3 + 1] = {0};
  for (unsigned i = 0; i < shown; i++) sprintf(bytes + i * 3, "%02x ", frame->operands[i]);
  printf("FREETVBOXD CEC RECEIVED SRC=%x DST=%x OPCODE=%02x OPERANDS=%s\n", frame->source,
    frame->destination, frame->opcode, bytes);
}

static void answer_frame(const struct cec_frame *frame, uint8_t logical) {
  struct cec_reply replies[CEC_REPLY_LIMIT];
  pthread_mutex_lock(&box_lock);
  box.logical = logical;
  const int was_active = box.active;
  const int was_panasonic = box.tv_panasonic;
  cec_follow_route(&box, frame);
  cec_follow_tv(&box, frame);
  if (box.tv_panasonic != was_panasonic) {
    printf("FREETVBOXD CEC TV_PANASONIC=%d\n", box.tv_panasonic);
  }
  note_active_change(was_active);
  const int count = cec_replies(&box, frame, replies);
  const enum cec_tv_power power_before = follow.power;
  const enum tv_input input_before = follow.input;
  const enum tv_follow_action action = tv_follow_frame(&follow, frame, box.physical,
    settings_follow_tv(), monotonic_ms());
  if (follow.power != power_before || follow.input != input_before) {
    log_follow_change(follow.power, follow.input);
  }
  const int tv_turned_on = follow.power == CEC_TV_POWER_ON && power_before != CEC_TV_POWER_ON;
  pthread_mutex_unlock(&box_lock);
  const int told_unasked = frame->opcode != CEC_REPORT_POWER_STATUS;
  if (tv_turned_on && told_unasked) {
    doubt_standby_report("tv-on");
    check_power_now();
  }
  if (tv_turned_on) ask_names_again();
  if (!tv_turned_on) note_tv_message(frame);
  post_replies(replies, count);
  act_on_follow(action);
}

static void act_on_follow(enum tv_follow_action action) {
  if (action == TV_FOLLOW_CHECK_POWER) {
    printf("FREETVBOXD CEC TV_STANDBY_FRAME CHECKING_POWER\n");
    check_power_now();
  }
  if (action == TV_FOLLOW_GO_TO_STANDBY) {
    printf("FREETVBOXD CEC TV_TURNED_OFF FOLLOWING\n");
    display_request_tv_off_standby();
  }
  if (action == TV_FOLLOW_WAKE) {
    printf("FREETVBOXD CEC TV_CHOSE_FREETVBOX WAKING\n");
    display_request_tv_wake();
  }
}

static void log_follow_change(enum cec_tv_power power, enum tv_input input) {
  static const char *const powers[] = {"unknown", "on", "standby"};
  printf("FREETVBOXD CEC TV_STATE POWER=%s INPUT=%s\n", powers[power],
    tv_follow_input_name(input));
}

static void post_replies(const struct cec_reply *replies, int count) {
  pthread_mutex_lock(&box_lock);
  for (int i = 0; i < count; i++) {
    if (!outbox_room()) {
      printf("FREETVBOXD CEC OUTBOX_FULL DROPPED=%s\n", replies[i].name);
      break;
    }
    add_to_outbox(&replies[i]);
  }
  if (count || active_unsaved) pthread_cond_signal(&outbox_filled);
  pthread_mutex_unlock(&box_lock);
}

static void post_key_pair(const struct cec_reply pair[CEC_KEY_PAIR]) {
  pthread_mutex_lock(&box_lock);
  const int fits = key_pair_fits();
  for (int i = 0; fits && i < CEC_KEY_PAIR; i++) add_to_outbox(&pair[i]);
  if (fits) pthread_cond_signal(&outbox_filled);
  pthread_mutex_unlock(&box_lock);
  if (!fits) printf("FREETVBOXD CEC KEY_NOT_QUEUED\n");
}

static int key_pair_fits(void) {
  return outbox_room() >= CEC_KEY_PAIR &&
    key_frames_waiting() + CEC_KEY_PAIR <= CEC_KEY_FRAME_LIMIT;
}

static void add_to_outbox(const struct cec_reply *reply) {
  outbox[outbox_head] = *reply;
  outbox_head = (outbox_head + 1) % CEC_OUTBOX_SIZE;
}

static unsigned outbox_room(void) {
  return (outbox_tail + CEC_OUTBOX_SIZE - outbox_head - 1) % CEC_OUTBOX_SIZE;
}

static unsigned key_frames_waiting(void) {
  unsigned waiting = 0;
  for (unsigned at = outbox_tail; at != outbox_head; at = (at + 1) % CEC_OUTBOX_SIZE) {
    waiting += outbox[at].opcode == CEC_USER_CONTROL_PRESSED ||
      outbox[at].opcode == CEC_USER_CONTROL_RELEASED;
  }
  return waiting;
}

static void handle_key_frame(const struct cec_frame *frame) {
  if (frame->opcode == CEC_USER_CONTROL_RELEASED) {
    cec_hold_release(&hold);
    return;
  }
  if (frame->opcode != CEC_USER_CONTROL_PRESSED || frame->operand_count < 1) return;
  note_key_used("tv-key");
  const uint8_t code = frame->operands[0];
  const int64_t now = monotonic_ms();
  const enum ui_key key = cec_hold_press(&hold, code, now);
  const int first_press = hold.pressed_ms == now;
  if (first_press && key == UI_KEY_NONE) printf("FREETVBOXD CEC KEY UNKNOWN CODE=%02x\n", code);
  else if (first_press) {
    const char *use = settings_tv_remote() ? "USED" : "SETTING_OFF";
    printf("FREETVBOXD CEC KEY %s %s\n", bt_keymap_log_name(key), use);
  }
  if (key != UI_KEY_NONE && settings_tv_remote()) remote_push_tv_key(key, !first_press);
}

static void read_reply(const struct cec_frame *frame) {
  pthread_mutex_lock(&reply_lock);
  if (frame->opcode == CEC_REPORT_POWER_STATUS && frame->operand_count >= 1) {
    const int64_t now = monotonic_ms();
    tv_power_report_hear(&power_report, frame->operands[0], now);
    if (tv_power_report_reply(&power_report, now) == UI_CEC_TV_ON) tv_ask_note_tv_on(&ask_plan);
  }
  note_name_answers(frame);
  if (frame->opcode == CEC_SET_OSD_NAME && frame->operand_count >= 1) {
    const unsigned name_length = frame->operand_count < CEC_NAME_LIMIT
      ? frame->operand_count
      : CEC_NAME_LIMIT;
    for (unsigned i = 0; i < name_length; i++) {
      const uint8_t letter = frame->operands[i];
      const int plain = letter >= ' ' && letter < 0x7f && letter != '"' && letter != '\\';
      osd_name[i] = plain ? (char)letter : ' ';
    }
    osd_name[name_length] = 0;
  }
  pthread_mutex_unlock(&reply_lock);
}

static void note_name_answers(const struct cec_frame *frame) {
  if (frame->source != CEC_ADDRESS_TV) return;
  if (frame->opcode == CEC_SET_OSD_NAME) tv_ask_note_name_answered(&ask_plan, TV_NAME_OSD);
  if (frame->opcode == CEC_DEVICE_VENDOR_ID) {
    tv_ask_note_name_answered(&ask_plan, TV_NAME_VENDOR);
  }
  const int refused = frame->opcode == CEC_FEATURE_ABORT && frame->operand_count >= 1 &&
    (frame->operand_count < 2 || frame->operands[1] != CEC_ABORT_WRONG_MODE);
  if (!refused) return;
  if (frame->operands[0] == CEC_GIVE_OSD_NAME) tv_ask_note_name_answered(&ask_plan, TV_NAME_OSD);
  if (frame->operands[0] == CEC_GIVE_DEVICE_VENDOR_ID) {
    tv_ask_note_name_answered(&ask_plan, TV_NAME_VENDOR);
  }
}
