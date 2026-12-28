#include "tv_cec.c"

#define KEY_PAIR 2
#define ROOM_FOR_OTHERS 7
#define MANY_PRESSES 60
#define ASSISTANT_STEPS 5
#define ASSISTANT_STEP_MS 150
#define SLOW_FRAME_MS 300
#define WAITING_PAIRS_LIMIT 4

static int failures;

static void test_each_press_has_its_release(void);
static void test_no_press_alone_in_the_last_slot(void);
static void test_presses_do_not_pile_up(void);
static void test_other_messages_keep_their_room(void);
static void test_five_steps_all_go_out(void);
static void test_keys_go_out_again_after_a_full_queue(void);
static void empty_outbox(void);
static int take_frame(struct cec_reply *frame);
static unsigned waiting_frames(void);
static int waiting_with_opcode(uint8_t opcode);
static void post_others(int count);
static void expect(int condition, const char *test, const char *what);

int main(void) {
  ready = 1;
  test_each_press_has_its_release();
  test_no_press_alone_in_the_last_slot();
  test_presses_do_not_pile_up();
  test_other_messages_keep_their_room();
  test_five_steps_all_go_out();
  test_keys_go_out_again_after_a_full_queue();
  if (failures) return 1;
  printf("cec_outbox_test: all passed\n");
  return 0;
}

static void test_each_press_has_its_release(void) {
  const char *test = "each press has its release";
  struct cec_reply frame;
  int held = 0;
  int presses = 0;
  int alone = 0;
  empty_outbox();
  for (int i = 0; i < MANY_PRESSES; i++) {
    tv_cec_press_tv_key(TV_CEC_VOLUME_UP);
    tv_cec_press_tv_key(TV_CEC_VOLUME_UP);
    if (!take_frame(&frame)) continue;
    const int pressed = frame.opcode == CEC_USER_CONTROL_PRESSED;
    alone += pressed == held;
    presses += pressed;
    held = pressed;
  }
  while (take_frame(&frame)) {
    const int pressed = frame.opcode == CEC_USER_CONTROL_PRESSED;
    alone += pressed == held;
    held = pressed;
  }
  expect(presses > 0, test, "presses go out");
  expect(alone == 0, test, "press and release take turns");
  expect(!held, test, "the last frame is a release");
}

static void test_no_press_alone_in_the_last_slot(void) {
  const char *test = "no press alone in the last slot";
  empty_outbox();
  post_others(CEC_OUTBOX_SIZE - KEY_PAIR);
  tv_cec_press_tv_key(TV_CEC_MUTE);
  expect(!waiting_with_opcode(CEC_USER_CONTROL_PRESSED), test, "no press without room for both");
  expect(waiting_frames() == CEC_OUTBOX_SIZE - KEY_PAIR, test, "the other messages stay");
}

static void test_presses_do_not_pile_up(void) {
  const char *test = "presses do not pile up";
  empty_outbox();
  for (int i = 0; i < MANY_PRESSES; i++) tv_cec_press_tv_key(TV_CEC_VOLUME_DOWN);
  const int presses = waiting_with_opcode(CEC_USER_CONTROL_PRESSED);
  expect(presses > 0 && presses <= WAITING_PAIRS_LIMIT, test, "few presses wait");
  expect(waiting_with_opcode(CEC_USER_CONTROL_RELEASED) == presses, test, "each has a release");
}

static void test_other_messages_keep_their_room(void) {
  const char *test = "other messages keep their room";
  empty_outbox();
  for (int i = 0; i < MANY_PRESSES; i++) tv_cec_press_tv_key(TV_CEC_VOLUME_UP);
  post_others(ROOM_FOR_OTHERS);
  expect(waiting_with_opcode(CEC_ACTIVE_SOURCE) == ROOM_FOR_OTHERS, test, "all of them wait");
}

static void test_five_steps_all_go_out(void) {
  const char *test = "five steps all go out";
  struct cec_reply frame;
  int presses = 0;
  int releases = 0;
  int next_frame_ms = 0;
  empty_outbox();
  for (int step = 0; step < ASSISTANT_STEPS; step++) {
    const int now_ms = step * ASSISTANT_STEP_MS;
    tv_cec_press_tv_key(TV_CEC_VOLUME_UP);
    if (now_ms < next_frame_ms || !take_frame(&frame)) continue;
    next_frame_ms = now_ms + SLOW_FRAME_MS;
    presses += frame.opcode == CEC_USER_CONTROL_PRESSED;
    releases += frame.opcode == CEC_USER_CONTROL_RELEASED;
  }
  presses += waiting_with_opcode(CEC_USER_CONTROL_PRESSED);
  releases += waiting_with_opcode(CEC_USER_CONTROL_RELEASED);
  expect(presses == ASSISTANT_STEPS, test, "five presses");
  expect(releases == ASSISTANT_STEPS, test, "five releases");
}

static void test_keys_go_out_again_after_a_full_queue(void) {
  const char *test = "keys go out again after a full queue";
  empty_outbox();
  for (int i = 0; i < MANY_PRESSES; i++) tv_cec_press_tv_key(TV_CEC_VOLUME_UP);
  empty_outbox();
  expect(tv_cec_press_tv_key(TV_CEC_MUTE) == 0, test, "the key is taken");
  expect(waiting_frames() == KEY_PAIR, test, "press and release wait");
}

static void empty_outbox(void) {
  struct cec_reply frame;
  while (take_frame(&frame)) continue;
}

static int take_frame(struct cec_reply *frame) {
  if (outbox_head == outbox_tail) return 0;
  *frame = outbox[outbox_tail];
  outbox_tail = (outbox_tail + 1) % CEC_OUTBOX_SIZE;
  return 1;
}

static unsigned waiting_frames(void) {
  return (outbox_head + CEC_OUTBOX_SIZE - outbox_tail) % CEC_OUTBOX_SIZE;
}

static int waiting_with_opcode(uint8_t opcode) {
  int found = 0;
  for (unsigned at = outbox_tail; at != outbox_head; at = (at + 1) % CEC_OUTBOX_SIZE) {
    found += outbox[at].opcode == opcode;
  }
  return found;
}

static void post_others(int count) {
  const struct cec_reply other = {"ACTIVE_SOURCE", CEC_ADDRESS_BROADCAST, CEC_ACTIVE_SOURCE,
    {0x10, 0x00}, 2};
  for (int i = 0; i < count; i++) post_replies(&other, 1);
}

static void expect(int condition, const char *test, const char *what) {
  if (condition) return;
  failures++;
  printf("FAIL %s: %s\n", test, what);
}

int yhw_vout_setHdmiCecInit(void) { return 0; }
int yhw_vout_setHdmiCecCallback(cec_received_fn callback) { return !callback; }
int yhw_vout_getStbHdmiCecInfo(uint8_t *info) { return !info; }
int yhw_vout_getHdmiConnectStatus(int *connected, int *powered) {
  *connected = *powered = 1;
  return 0;
}
int yhw_vout_sendHdmiCecMessage(int destination, int opcode, int length,
  const uint8_t *operands) {
  (void)destination, (void)opcode, (void)length, (void)operands;
  return 0;
}
void NEXUS_Platform_GetConfiguration(void *configuration) { (void)configuration; }
void NEXUS_Cec_GetSettings(void *cec, void *settings) { (void)cec, (void)settings; }
int NEXUS_Cec_SetSettings(void *cec, const void *settings) { return !cec || !settings; }
int NEXUS_Cec_GetStatus(void *cec, void *status) { return !cec || !status; }
int maker_can(enum maker_feature feature) { return (int)feature < 0; }
int nexus_size_fits(enum nexus_size size, void *handle) { return (int)size >= 0 && handle; }
int settings_tv_control(void) { return 1; }
int settings_tv_remote(void) { return 1; }
int settings_follow_tv(void) { return 1; }
void display_request_tv_off_standby(void) {}
void display_request_tv_wake(void) {}
