#include "input_shape.h"
#include "maker_library.h"
#include "raw_button.h"

typedef int (*read_button_fn)(void);

static read_button_fn maker_read_button(void);

int raw_button_found(void) {
  return maker_read_button() != NULL;
}

uint32_t raw_button_read(void) {
  return input_read_unprinted(maker_read_button(), maker_function("ENABLE_MESSAGE_PRINT"));
}

static read_button_fn maker_read_button(void) {
  return (read_button_fn)(uintptr_t)maker_function("yhw_input_getIRkey_ori");
}
