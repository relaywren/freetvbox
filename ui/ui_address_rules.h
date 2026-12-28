#ifndef FREETVBOX_UI_ADDRESS_RULES_H
#define FREETVBOX_UI_ADDRESS_RULES_H

#include <stddef.h>
#include <stdint.h>

#define UI_IPV4_TEXT 20
#define UI_ADDRESS_DIGITS 12
#define UI_ADDRESS_SMALLEST_PREFIX 1
#define UI_ADDRESS_LARGEST_PREFIX 30
#define UI_ADDRESS_TYPING_PAUSE_MS 2000

enum ui_address_fault { UI_ADDRESS_FITS, UI_ADDRESS_OUTSIDE_RANGE, UI_ADDRESS_IS_ROUTER };
enum ui_address_step {
  UI_ADDRESS_STEP_UP, UI_ADDRESS_STEP_DOWN, UI_ADDRESS_STEP_LEFT, UI_ADDRESS_STEP_RIGHT
};

struct ui_address_network {
  uint32_t address;
  uint32_t router;
  int prefix;
};

struct ui_address_edit {
  int digits[UI_ADDRESS_DIGITS];
  int first;
  int at;
  int typed;
  int64_t typed_at;
};

int ui_address_parse(const char *text, uint32_t *address);
void ui_address_text(uint32_t address, char *out, size_t size);
int ui_address_network_known(const struct ui_address_network *network);
void ui_address_range(const struct ui_address_network *network, uint32_t *lowest,
  uint32_t *highest);
enum ui_address_fault ui_address_check(const struct ui_address_network *network, uint32_t address);
void ui_address_edit_start(struct ui_address_edit *edit, const struct ui_address_network *network,
  uint32_t address);
void ui_address_edit_step(struct ui_address_edit *edit, enum ui_address_step step);
void ui_address_edit_type(struct ui_address_edit *edit, int digit, int64_t now_ms);
int ui_address_edit_value(const struct ui_address_edit *edit, uint32_t *address);
void ui_address_edit_text(const struct ui_address_edit *edit, char *out, size_t size);

#endif
