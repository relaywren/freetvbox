#include <stdio.h>
#include "input_shape.h"
#include "remote.h"

#define HIGHEST_KIND 2
#define HIGHEST_CODE 0xffff
#define KIND_TV_CONNECTED 0x7e
#define KIND_TV_REMOVED 0x7f
#define KIND_SYSTEM 0x100
#define CODE_TV_CABLE 0x64
#define CODE_TV_HOTPLUG 0x2f
#define REMOTE_FAMILY_MASK 0xffffu

static int holds_a_digit(uint32_t word);
static int is_digit(uint32_t code);
static uint32_t turned(uint32_t half);

int input_shape_known(uint32_t kind, uint32_t code) {
  return kind <= HIGHEST_KIND && code <= HIGHEST_CODE;
}

int input_shape_of_tv(uint32_t kind, uint32_t code) {
  const int is_cable = kind == KIND_TV_CONNECTED || kind == KIND_TV_REMOVED;
  return (is_cable && code == CODE_TV_CABLE) || (kind == KIND_SYSTEM && code == CODE_TV_HOTPLUG);
}

int input_shape_correct_layout(const uint32_t *event, struct maker_event_layout *layout) {
  static const struct maker_event_layout usual = {MAKER_CONFIRMED, 2, 3, 4};
  if (input_shape_of_tv(event[layout->kind], event[layout->code])) return 0;
  if (!input_shape_of_tv(event[usual.kind], event[usual.code])) return 0;
  *layout = usual;
  return 1;
}

void input_shape_text(const uint32_t *event, char *out, size_t size) {
  size_t used = 0;
  out[0] = 0;
  for (int i = 0; i < INPUT_SHAPE_WORDS; i++) {
    if (!holds_a_digit(event[i])) continue;
    snprintf(out, size, "digit");
    return;
  }
  for (int i = 0; i < INPUT_SHAPE_WORDS && used < size; i++) {
    used += (size_t)snprintf(out + used, size - used, i ? ",%x" : "%x", (unsigned)event[i]);
  }
}

void input_remote_text(uint32_t raw, char *out, size_t size) {
  if (remote_frame_whole(raw)) snprintf(out, size, "%x", (unsigned)(raw & REMOTE_FAMILY_MASK));
  else snprintf(out, size, "%s", raw ? "unknown" : "none");
}

int input_wants_raw_button(const struct input_notes *notes, int result, int interrupted,
  int other_remote_in_use) {
  if (result != INPUT_NOT_TRANSLATED || interrupted) return 0;
  return other_remote_in_use || notes->not_translated < INPUT_NOTES;
}

uint32_t input_read_unprinted(int (*read_button)(void), int *maker_prints) {
  if (!read_button) return 0;
  if (!maker_prints) return (uint32_t)read_button();
  const int before = *maker_prints;
  *maker_prints = 0;
  const uint32_t raw = (uint32_t)read_button();
  *maker_prints = before;
  return raw;
}

int input_result_is_new(struct input_notes *notes, int result, int interrupted) {
  if (result == INPUT_TIMED_OUT || interrupted) return 0;
  if (result == INPUT_NOT_TRANSLATED) {
    if (notes->not_translated == INPUT_NOTES) return 0;
    notes->not_translated++;
    return 1;
  }
  for (int i = 0; i < notes->result_count; i++) if (notes->results[i] == result) return 0;
  if (notes->result_count == INPUT_NOTES) return 0;
  notes->results[notes->result_count++] = result;
  return 1;
}

static int holds_a_digit(uint32_t word) {
  const uint32_t low = word & 0xffff;
  const uint32_t high = word >> 16;
  return is_digit(low) || is_digit(high) || is_digit(turned(low)) || is_digit(turned(high));
}

static int is_digit(uint32_t code) {
  const enum ui_key key = remote_translate(code);
  return code && key >= UI_KEY_DIGIT_0 && key <= UI_KEY_DIGIT_9;
}

static uint32_t turned(uint32_t half) {
  return (half >> 8 | half << 8) & 0xffff;
}
