#define CABLE_LEASE 0xc0a80132u
#define WIFI_LEASE_ADDRESS 0xc0a80133u
#define HOME_ROUTER 0xc0a80101u
#define ADDRESS_60 0xc0a8013cu
#define ADDRESS_61 0xc0a8013du

static struct ui_address_state address_links[UI_ADDRESS_LINKS];
static int address_link_tried = -1;
static uint32_t address_tried;
static int address_automatic_link = -1;
static int address_answer = -1;

static void note_address_try(enum ui_address_link link, uint32_t address) {
  address_link_tried = (int)link;
  address_tried = address;
}

static void note_address_automatic(enum ui_address_link link) {
  address_automatic_link = (int)link;
}

static void note_address_answer(int keep) {
  address_answer = keep;
}

static struct ui_address_state address_state(uint32_t current, uint32_t fixed,
  enum ui_address_choice choice) {
  return (struct ui_address_state){{current, HOME_ROUTER, 24}, current, fixed, choice};
}

static void show_addresses(struct ui_address_state cable, struct ui_address_state wifi) {
  address_links[UI_ADDRESS_ETHERNET] = cable;
  address_links[UI_ADDRESS_WIFI] = wifi;
  ui_set_addresses(address_links);
}

static void show_automatic_addresses(void) {
  show_addresses(address_state(CABLE_LEASE, 0, UI_ADDRESS_AUTOMATIC),
    address_state(WIFI_LEASE_ADDRESS, 0, UI_ADDRESS_AUTOMATIC));
}

static int words_shown(const char *text);

static void expect_words(const char *text) {
  char check[200];
  snprintf(check, sizeof check, "ip address: shows \"%s\"", text);
  settle(lv_display_get_default());
  expect(words_shown(text), check);
}

static void expect_message(lv_display_t *display, const char *directory, const char *name,
  const char *text) {
  char check[200];
  snprintf(check, sizeof check, "ip address: says \"%s\"", text);
  run_for(100);
  expect(words_shown(text), check);
  capture_now(display, directory, name);
}

static void type_last_number(const char *digits) {
  for (; *digits; digits++) press(UI_KEY_DIGIT_0 + (*digits - '0'), 1);
}

static void open_address_edit(int row, const char *title) {
  settings_to_first_row();
  press(UI_KEY_DOWN, row);
  press(UI_KEY_OK, 1);
  expect_page_title(title);
}

static void check_address_page(lv_display_t *display, const char *directory) {
  show_automatic_addresses();
  open_settings_group(SETTINGS_NETWORK);
  focus_settings_row(ROW_IP_ADDRESS);
  expect_words("Automatic");
  capture(display, directory, "ip-01-network-row");
  open_settings_row(ROW_IP_ADDRESS, "IP address");
  expect_hint("Back", "Network");
  expect(ui_settings_row() == 0, "ip address: opens on the choice in use");
  capture(display, directory, "ip-02-page");
  press(UI_KEY_OK, 1);
  expect(address_automatic_link < 0, "ip address: Automatic does nothing when it is in use");
  press(UI_KEY_DOWN, 1);
  capture(display, directory, "ip-03-page-fixed-focused");
}

static void check_address_edit(lv_display_t *display, const char *directory) {
  press(UI_KEY_OK, 1);
  expect_page_title("Fixed Ethernet address");
  expect_hint("OK", "Try this address");
  expect_hint("Back", "IP address");
  expect_words("Choose from 192.168.1.2 to 192.168.1.254");
  capture(display, directory, "ip-04-edit");
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_UP, 1);
  capture(display, directory, "ip-05-edit-60");
  press(UI_KEY_OK, 1);
  expect(address_link_tried == UI_ADDRESS_ETHERNET && address_tried == ADDRESS_60,
    "ip address: Left, Up, OK tries .60 on Ethernet");
  expect_words("Checking");
  capture(display, directory, "ip-06-checking");
  address_tried = 0;
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect(!address_tried, "ip address: keys wait while it checks");
  ui_address_outcome(UI_ADDRESS_ETHERNET, UI_ADDRESS_IN_USE, ADDRESS_60);
  expect_words("192.168.1.60 is in use by another device");
  capture(display, directory, "ip-07-in-use");
  type_last_number("260");
  press(UI_KEY_OK, 1);
  expect(!address_tried, "ip address: an address outside the range is not tried");
  expect_words("192.168.1.260 is outside 192.168.1.2 to 192.168.1.254");
  capture(display, directory, "ip-08-outside");
  run_for(2100);
  type_last_number("1");
  press(UI_KEY_OK, 1);
  expect_words("192.168.1.1 is the address of the router");
  type_last_number("51");
  press(UI_KEY_OK, 1);
  expect_words("Wi-Fi already has 192.168.1.51");
  expect(!address_tried, "ip address: the address of the other connection is not tried");
  run_for(2100);
  type_last_number("60");
  press(UI_KEY_OK, 1);
  expect(address_tried == ADDRESS_60, "ip address: 6, 0, OK tries .60");
  ui_address_outcome(UI_ADDRESS_ETHERNET, UI_ADDRESS_NO_ROUTER, ADDRESS_60);
  expect_words("No reply from the router. The address stays as it was");
  capture(display, directory, "ip-09-no-router");
}

static void check_address_question(lv_display_t *display, const char *directory) {
  press(UI_KEY_OK, 1);
  ui_address_confirm_show(UI_ADDRESS_ETHERNET, ADDRESS_60, CABLE_LEASE, 30);
  expect_words("Returns to 192.168.1.50 in 30 seconds.");
  capture(display, directory, "ip-10-question");
  ui_address_confirm_show(UI_ADDRESS_ETHERNET, ADDRESS_60, CABLE_LEASE, 1);
  expect_words("Returns to 192.168.1.50 in 1 second.");
  press(UI_KEY_BACK, 1);
  expect(address_answer == 0 && !ui_resolution_confirm_showing(), "ip address: Back reverts");
  ui_address_outcome(UI_ADDRESS_ETHERNET, UI_ADDRESS_RETURNED, CABLE_LEASE);
  expect_message(display, directory, "ip-11-returned", "Ethernet address is 192.168.1.50 again");
  expect_page_title("IP address");
  open_address_edit(1, "Fixed Ethernet address");
  type_last_number("60");
  press(UI_KEY_OK, 1);
  ui_address_confirm_show(UI_ADDRESS_ETHERNET, ADDRESS_60, CABLE_LEASE, 30);
  press(UI_KEY_LEFT, 1);
  press(UI_KEY_OK, 1);
  expect(address_answer == 1, "ip address: Left, OK keeps");
  show_addresses(address_state(ADDRESS_60, ADDRESS_60, UI_ADDRESS_FIXED),
    address_state(WIFI_LEASE_ADDRESS, 0, UI_ADDRESS_AUTOMATIC));
  ui_address_outcome(UI_ADDRESS_ETHERNET, UI_ADDRESS_KEPT, ADDRESS_60);
  expect_message(display, directory, "ip-12-kept", "Ethernet address kept");
  expect_page_title("IP address");
  expect(ui_settings_row() == 1, "ip address: back on Fixed after Keep");
}

static void check_row_after_wifi_edit(void) {
  open_address_edit(3, "Fixed Wi-Fi address");
  press(UI_KEY_BACK, 1);
  expect(ui_settings_row() == 3, "ip address: Back returns to the Wi-Fi row that was open");
  press(UI_KEY_OK, 1);
  type_last_number("61");
  press(UI_KEY_OK, 1);
  ui_address_outcome(UI_ADDRESS_WIFI, UI_ADDRESS_RETURNED, WIFI_LEASE_ADDRESS);
  expect(ui_settings_row() == 3, "ip address: on Wi-Fi Fixed after no answer");
  press(UI_KEY_OK, 1);
  type_last_number("61");
  press(UI_KEY_OK, 1);
  ui_address_outcome(UI_ADDRESS_WIFI, UI_ADDRESS_KEPT, ADDRESS_61);
  expect(ui_settings_row() == 3, "ip address: on Wi-Fi Fixed after Keep");
  settings_to_first_row();
  press(UI_KEY_DOWN, 1);
}

static void check_resolution_question_unchanged(void) {
  ui_resolution_confirm_show("720p", 15);
  address_answer = -1;
  expect(!words_shown("Ethernet now uses 192.168.1.60. If you keep it, pair your phones and tablets again."),
    "resolution question: no words about the address");
  press(UI_KEY_BACK, 1);
  expect(address_answer == -1, "resolution question: its answer stays its own");
}

static void check_address_states(lv_display_t *display, const char *directory) {
  run_for(6000);
  press(UI_KEY_UP, 1);
  press(UI_KEY_OK, 1);
  expect(address_automatic_link == UI_ADDRESS_ETHERNET, "ip address: OK on Automatic applies it");
  ui_address_outcome(UI_ADDRESS_ETHERNET, UI_ADDRESS_NOW_AUTOMATIC, CABLE_LEASE);
  expect_words("Ethernet address is automatic");
  run_for(6000);
  show_addresses(address_state(CABLE_LEASE, 0xc0a80a3cu, UI_ADDRESS_OUTSIDE),
    address_state(0, 0, UI_ADDRESS_AUTOMATIC));
  expect_words("192.168.10.60 is outside this network. Automatic is used.");
  capture(display, directory, "ip-13-other-network");
  show_addresses(address_state(CABLE_LEASE, ADDRESS_60, UI_ADDRESS_TAKEN),
    address_state(WIFI_LEASE_ADDRESS, ADDRESS_61, UI_ADDRESS_FIXED));
  expect_words("192.168.1.60 is in use by another device. Automatic is used.");
  capture(display, directory, "ip-14-taken");
  show_addresses(address_state(0, 0, UI_ADDRESS_AUTOMATIC),
    address_state(ADDRESS_61, ADDRESS_61, UI_ADDRESS_FIXED));
  settings_to_first_row();
  press(UI_KEY_DOWN, 1);
  press(UI_KEY_OK, 1);
  expect_message(display, directory, "ip-15-no-cable",
    "Plug in the cable to set a fixed Ethernet address");
  expect_page_title("IP address");
  run_for(6000);
  open_address_edit(3, "Fixed Wi-Fi address");
  capture(display, directory, "ip-16-edit-wifi");
  press(UI_KEY_BACK, 1);
  expect_page_title("IP address");
  press(UI_KEY_BACK, 1);
  focus_settings_row(ROW_IP_ADDRESS);
  expect_words("Wi-Fi fixed");
  capture(display, directory, "ip-17-network-row-wifi-fixed");
}

static void capture_other_network(lv_display_t *display, const char *directory, const char *name,
  struct ui_address_network network, uint32_t current) {
  show_addresses((struct ui_address_state){network, current, 0, UI_ADDRESS_AUTOMATIC},
    address_state(0, 0, UI_ADDRESS_AUTOMATIC));
  open_settings_row(ROW_IP_ADDRESS, "IP address");
  open_address_edit(1, "Fixed Ethernet address");
  capture(display, directory, name);
  press(UI_KEY_BACK, 2);
}

static void check_address_network_sizes(lv_display_t *display, const char *directory) {
  capture_other_network(display, directory, "ip-18-edit-larger-network",
    (struct ui_address_network){0x0a000432u, 0x0a000401u, 22}, 0x0a000432u);
  capture_other_network(display, directory, "ip-19-edit-widest-network",
    (struct ui_address_network){0x0ac8c832u, 0x0a000001u, 8}, 0x0ac8c832u);
  capture_other_network(display, directory, "ip-20-edit-smaller-network",
    (struct ui_address_network){0xc0a80182u, 0xc0a80181u, 25}, 0xc0a80182u);
}

static int check_ip_address(lv_display_t *display, const char *directory) {
  const int failures_before = failures;
  ui_set_address_handlers(&(struct ui_address_handlers){note_address_try, note_address_automatic,
    note_address_answer});
  ui_show_home();
  check_address_page(display, directory);
  check_address_edit(display, directory);
  check_address_question(display, directory);
  check_row_after_wifi_edit();
  check_resolution_question_unchanged();
  check_address_states(display, directory);
  check_address_network_sizes(display, directory);
  show_automatic_addresses();
  ui_show_home();
  return failures - failures_before;
}
