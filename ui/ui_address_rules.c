#include <stdio.h>
#include "ui_address_rules.h"

#define OCTETS 4
#define DIGITS_PER_OCTET 3
#define LARGEST_OCTET 255
#define HUNDREDS_CHOICES 3

static uint32_t host_mask(int prefix);
static int octet_of(const struct ui_address_edit *edit, int octet);
static void clear_octet(struct ui_address_edit *edit, int octet);

int ui_address_parse(const char *text, uint32_t *address) {
  unsigned octets[OCTETS];
  char extra;
  if (sscanf(text, "%3u.%3u.%3u.%3u%c", &octets[0], &octets[1], &octets[2], &octets[3],
    &extra) != OCTETS) return 1;
  uint32_t value = 0;
  for (int i = 0; i < OCTETS; i++) {
    if (octets[i] > LARGEST_OCTET) return 1;
    value = value << 8 | octets[i];
  }
  *address = value;
  return 0;
}

void ui_address_text(uint32_t address, char *out, size_t size) {
  snprintf(out, size, "%u.%u.%u.%u", (unsigned)(address >> 24), (unsigned)(address >> 16 & 255),
    (unsigned)(address >> 8 & 255), (unsigned)(address & 255));
}

int ui_address_network_known(const struct ui_address_network *network) {
  return network->address && network->router && network->prefix >= UI_ADDRESS_SMALLEST_PREFIX &&
    network->prefix <= UI_ADDRESS_LARGEST_PREFIX;
}

void ui_address_range(const struct ui_address_network *network, uint32_t *lowest,
  uint32_t *highest) {
  const uint32_t hosts = host_mask(network->prefix);
  *lowest = (network->address & ~hosts) + 1;
  *highest = (network->address | hosts) - 1;
  if (*lowest == network->router) ++*lowest;
  if (*highest == network->router) --*highest;
}

enum ui_address_fault ui_address_check(const struct ui_address_network *network,
  uint32_t address) {
  uint32_t lowest;
  uint32_t highest;
  if (address == network->router) return UI_ADDRESS_IS_ROUTER;
  ui_address_range(network, &lowest, &highest);
  return address < lowest || address > highest ? UI_ADDRESS_OUTSIDE_RANGE : UI_ADDRESS_FITS;
}

void ui_address_edit_start(struct ui_address_edit *edit, const struct ui_address_network *network,
  uint32_t address) {
  for (int i = 0; i < OCTETS; i++) {
    const int octet = (int)(address >> (8 * (OCTETS - 1 - i)) & LARGEST_OCTET);
    edit->digits[i * DIGITS_PER_OCTET] = octet / 100;
    edit->digits[i * DIGITS_PER_OCTET + 1] = octet / 10 % 10;
    edit->digits[i * DIGITS_PER_OCTET + 2] = octet % 10;
  }
  edit->first = network->prefix / 8 * DIGITS_PER_OCTET;
  edit->at = UI_ADDRESS_DIGITS - 1;
  edit->typed = 0;
}

void ui_address_edit_step(struct ui_address_edit *edit, enum ui_address_step step) {
  const int editable = UI_ADDRESS_DIGITS - edit->first;
  const int choices = edit->at % DIGITS_PER_OCTET ? 10 : HUNDREDS_CHOICES;
  int *digit = &edit->digits[edit->at];
  edit->typed = 0;
  if (step == UI_ADDRESS_STEP_UP) *digit = (*digit + 1) % choices;
  if (step == UI_ADDRESS_STEP_DOWN) *digit = (*digit + choices - 1) % choices;
  if (step == UI_ADDRESS_STEP_LEFT) {
    edit->at = edit->first + (edit->at - edit->first + editable - 1) % editable;
  }
  if (step == UI_ADDRESS_STEP_RIGHT) {
    edit->at = edit->first + (edit->at - edit->first + 1) % editable;
  }
}

void ui_address_edit_type(struct ui_address_edit *edit, int digit, int64_t now_ms) {
  const int octet = edit->at / DIGITS_PER_OCTET;
  int *digits = &edit->digits[octet * DIGITS_PER_OCTET];
  const int starts_again = !edit->typed || edit->typed == DIGITS_PER_OCTET ||
    now_ms - edit->typed_at >= UI_ADDRESS_TYPING_PAUSE_MS;
  if (starts_again) {
    clear_octet(edit, octet);
    edit->typed = 0;
  }
  digits[0] = digits[1];
  digits[1] = digits[2];
  digits[2] = digit;
  edit->typed++;
  edit->typed_at = now_ms;
  edit->at = octet * DIGITS_PER_OCTET + DIGITS_PER_OCTET - 1;
}

int ui_address_edit_value(const struct ui_address_edit *edit, uint32_t *address) {
  uint32_t value = 0;
  for (int i = 0; i < OCTETS; i++) {
    const int octet = octet_of(edit, i);
    if (octet > LARGEST_OCTET) return 1;
    value = value << 8 | (uint32_t)octet;
  }
  *address = value;
  return 0;
}

void ui_address_edit_text(const struct ui_address_edit *edit, char *out, size_t size) {
  snprintf(out, size, "%d.%d.%d.%d", octet_of(edit, 0), octet_of(edit, 1), octet_of(edit, 2),
    octet_of(edit, 3));
}

static uint32_t host_mask(int prefix) {
  return prefix >= 32 ? 0 : UINT32_MAX >> prefix;
}

static int octet_of(const struct ui_address_edit *edit, int octet) {
  const int *digits = &edit->digits[octet * DIGITS_PER_OCTET];
  return digits[0] * 100 + digits[1] * 10 + digits[2];
}

static void clear_octet(struct ui_address_edit *edit, int octet) {
  for (int i = 0; i < DIGITS_PER_OCTET; i++) edit->digits[octet * DIGITS_PER_OCTET + i] = 0;
}
