#include <stdio.h>
#include <string.h>
#include "ui_address_rules.h"

static int failures;

static void expect(int condition, const char *name) {
  if (condition) return;
  printf("FAIL address rules: %s\n", name);
  failures++;
}

static uint32_t address_of(const char *text) {
  uint32_t address = 0;
  ui_address_parse(text, &address);
  return address;
}

static struct ui_address_network network(const char *address, const char *router, int prefix) {
  return (struct ui_address_network){address_of(address), address_of(router), prefix};
}

static void expect_range(struct ui_address_network where, const char *lowest, const char *highest) {
  uint32_t from;
  uint32_t to;
  char text[80];
  ui_address_range(&where, &from, &to);
  snprintf(text, sizeof text, "range %s to %s", lowest, highest);
  expect(from == address_of(lowest) && to == address_of(highest), text);
}

static void expect_edit(const struct ui_address_edit *edit, const char *wanted, const char *name) {
  char text[UI_IPV4_TEXT];
  ui_address_edit_text(edit, text, sizeof text);
  expect(!strcmp(text, wanted), name);
}

static void test_parse(void) {
  static const char *const bad[] = {"", "1.2.3", "1.2.3.4.5", "1.2.3.256", "1.2.3.4x", "a.b.c.d"};
  uint32_t address;
  char text[UI_IPV4_TEXT];
  for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
    expect(ui_address_parse(bad[i], &address), bad[i]);
  }
  expect(!ui_address_parse("192.168.1.60", &address) && address == 0xc0a8013c, "parses");
  ui_address_text(address, text, sizeof text);
  expect(!strcmp(text, "192.168.1.60"), "writes");
}

static void test_ranges(void) {
  expect_range(network("192.168.1.50", "192.168.1.1", 24), "192.168.1.2", "192.168.1.254");
  expect_range(network("192.168.1.50", "192.168.1.254", 24), "192.168.1.1", "192.168.1.253");
  expect_range(network("192.168.1.50", "192.168.1.100", 24), "192.168.1.1", "192.168.1.254");
  expect_range(network("10.0.4.50", "10.0.4.1", 22), "10.0.4.2", "10.0.7.254");
  expect_range(network("192.168.1.130", "192.168.1.129", 25), "192.168.1.130", "192.168.1.254");
  expect_range(network("10.200.3.4", "10.0.0.1", 8), "10.0.0.2", "10.255.255.254");
}

static void test_checks(void) {
  const struct ui_address_network home = network("192.168.1.50", "192.168.1.100", 24);
  expect(ui_address_check(&home, address_of("192.168.1.60")) == UI_ADDRESS_FITS, "fits");
  expect(ui_address_check(&home, home.router) == UI_ADDRESS_IS_ROUTER, "router");
  expect(ui_address_check(&home, address_of("192.168.1.0")) == UI_ADDRESS_OUTSIDE_RANGE, "zero");
  expect(ui_address_check(&home, address_of("192.168.1.255")) == UI_ADDRESS_OUTSIDE_RANGE, "255");
  expect(ui_address_check(&home, address_of("192.168.2.60")) == UI_ADDRESS_OUTSIDE_RANGE, "next");
  const struct ui_address_network unknown = {home.address, 0, 24};
  const struct ui_address_network tiny = {home.address, home.router, 31};
  expect(ui_address_network_known(&home), "known");
  expect(!ui_address_network_known(&unknown) && !ui_address_network_known(&tiny), "unknown");
}

static void test_arrows(void) {
  const struct ui_address_network home = network("192.168.1.50", "192.168.1.1", 24);
  struct ui_address_edit edit;
  uint32_t address;
  ui_address_edit_start(&edit, &home, home.address);
  ui_address_edit_step(&edit, UI_ADDRESS_STEP_LEFT);
  ui_address_edit_step(&edit, UI_ADDRESS_STEP_UP);
  expect_edit(&edit, "192.168.1.60", "Left, Up gives .60");
  ui_address_edit_step(&edit, UI_ADDRESS_STEP_LEFT);
  ui_address_edit_step(&edit, UI_ADDRESS_STEP_DOWN);
  expect_edit(&edit, "192.168.1.260", "the first digit wraps from 0 to 2");
  expect(ui_address_edit_value(&edit, &address), "260 is no address");
  ui_address_edit_step(&edit, UI_ADDRESS_STEP_UP);
  ui_address_edit_step(&edit, UI_ADDRESS_STEP_LEFT);
  expect(edit.at == UI_ADDRESS_DIGITS - 1, "Left wraps inside the digits that can change");
  ui_address_edit_step(&edit, UI_ADDRESS_STEP_RIGHT);
  expect(edit.at == 9, "Right wraps too");
}

static void test_digits_follow_the_network_size(void) {
  static const struct { int prefix; int first; } sizes[] = {
    {30, 9}, {25, 9}, {24, 9}, {23, 6}, {16, 6}, {15, 3}, {8, 3}, {7, 0},
  };
  for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
    struct ui_address_edit edit;
    const struct ui_address_network where = {address_of("10.0.4.50"), address_of("10.0.4.1"),
      sizes[i].prefix};
    ui_address_edit_start(&edit, &where, where.address);
    expect(edit.first == sizes[i].first, "digits that can change");
  }
}

static void type(struct ui_address_edit *edit, const char *digits, int64_t at) {
  for (; *digits; digits++) ui_address_edit_type(edit, *digits - '0', at);
}

static void test_number_keys(void) {
  const struct ui_address_network home = network("192.168.1.50", "192.168.1.1", 24);
  struct ui_address_edit edit;
  ui_address_edit_start(&edit, &home, home.address);
  type(&edit, "60", 1000);
  expect_edit(&edit, "192.168.1.60", "the first number key clears the old number");
  type(&edit, "61", 1000 + UI_ADDRESS_TYPING_PAUSE_MS);
  expect_edit(&edit, "192.168.1.61", "a pause starts the number again");
  type(&edit, "200", 9000);
  type(&edit, "7", 9100);
  expect_edit(&edit, "192.168.1.7", "a fourth number key starts again");
  ui_address_edit_step(&edit, UI_ADDRESS_STEP_LEFT);
  type(&edit, "8", 9200);
  expect_edit(&edit, "192.168.1.8", "a move starts the number again");
  const struct ui_address_network large = network("10.0.4.50", "10.0.4.1", 22);
  ui_address_edit_start(&edit, &large, large.address);
  for (int i = 0; i < 3; i++) ui_address_edit_step(&edit, UI_ADDRESS_STEP_LEFT);
  type(&edit, "7", 20000);
  expect_edit(&edit, "10.0.7.50", "number keys fill the number in focus only");
}

int main(void) {
  test_parse();
  test_ranges();
  test_checks();
  test_arrows();
  test_digits_follow_the_network_size();
  test_number_keys();
  if (failures) return 1;
  printf("address_rules_test: all passed\n");
  return 0;
}
