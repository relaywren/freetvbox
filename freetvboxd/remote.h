#ifndef FREETVBOX_REMOTE_H
#define FREETVBOX_REMOTE_H

#include <stddef.h>
#include <stdint.h>
#include "ui.h"

#ifndef REMOTE_RELEARN_CANCEL_SECONDS
#define REMOTE_RELEARN_CANCEL_SECONDS 20
#endif
#define REMOTE_KEY_TAG 0xb7000000u
#define REMOTE_KEY_TAG_MASK 0xff000000u
#define REMOTE_TV_KEY_TAG 0xb8000000u
#define REMOTE_OTHER_TAG 0x01000000u
#define REMOTE_KEY_MASK 0xffu
#define REMOTE_RELEASE_FLAG 0x100u
#define REMOTE_PAD_FLAG 0x200u
#define REMOTE_HELD_GAP_MS 700
#define REMOTE_INPUT_TEXT 40

struct remote_signal {
  uint32_t code;
  int infrared;
  int repeated;
  int64_t at_ms;
};

void remote_push_code(uint32_t code);
void remote_push_input(uint32_t code, uint32_t raw, int repeated);
void remote_input_text(uint32_t code, uint32_t raw, char *out, size_t size);
void remote_push_other_remote(uint32_t raw);
int remote_frame_whole(uint32_t raw);
int remote_pop_code(uint32_t *code);
int remote_pop_signal(struct remote_signal *signal);
int remote_pop_button(struct remote_signal *signal, int (*captures_button)(void));
void remote_hold_keys(int held);
int remote_push_key_name(const char *name);
void remote_push_key(enum ui_key key);
void remote_push_tv_key(enum ui_key key, int repeated);
void remote_push_bluetooth_key(enum ui_key key, int released, int from_pad);
int remote_code_is_release(uint32_t code);
int remote_signal_is_no_button(const struct remote_signal *signal);
int remote_code_is_other_remote(uint32_t code);
int remote_code_is_pad(uint32_t code);
int remote_code_is_key(uint32_t code);
int remote_code_is_tv_key(uint32_t code);
uint32_t remote_fetch_code(enum ui_key key);
int remote_load(const char *path);
int remote_save(void);
enum ui_key remote_translate(uint32_t code);
void remote_learning_start(void);
void remote_learning_restart(void);
int remote_learning_abandoned(void);
int remote_learning_skip_idle(void);
void remote_learning_cancel(void);
int remote_learning(void);
enum ui_key remote_learning_wanted(void);
int remote_learning_step(void);
int remote_learning_skippable(void);
int remote_learning_steps(void);
enum ui_key remote_learning_cancel_key(void);
int remote_learning_cancels(uint32_t code);
int remote_learn_code(uint32_t code);

#endif
