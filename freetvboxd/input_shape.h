#ifndef INPUT_SHAPE_H
#define INPUT_SHAPE_H

#include <stddef.h>
#include <stdint.h>
#include "maker_places.h"

#define INPUT_SHAPE_WORDS 8
#define INPUT_SHAPE_TEXT 128
#define INPUT_NOT_TRANSLATED (-1)
#define INPUT_TIMED_OUT (-2)
#define INPUT_NOTES 6
#define INPUT_REMOTE_TEXT 16

struct input_notes {
  int not_translated;
  int result_count;
  int results[INPUT_NOTES];
};

int input_shape_known(uint32_t kind, uint32_t code);
int input_shape_of_tv(uint32_t kind, uint32_t code);
int input_shape_correct_layout(const uint32_t *event, struct maker_event_layout *layout);
void input_shape_text(const uint32_t *event, char *out, size_t size);
void input_remote_text(uint32_t raw, char *out, size_t size);
int input_wants_raw_button(const struct input_notes *notes, int result, int interrupted,
  int other_remote_in_use);
uint32_t input_read_unprinted(int (*read_button)(void), int *maker_prints);
int input_result_is_new(struct input_notes *notes, int result, int interrupted);

#endif
