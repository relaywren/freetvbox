#define PHONE_HINT_WORD "working?"
#define PHONE_HINT_ADDRESS "192.168.1.51"
#define LONG_BOX_ADDRESS "freetvbox-living-room-lounge.local"

static int phone_hint_shown(void) {
  return text_shown(lv_screen_active(), PHONE_HINT_WORD);
}

static void check_phone_hint_address(void) {
  show_network(UI_NETWORK_NONE, "");
  ui_show_learning(UI_KEY_UP, 0, 10, 0);
  run_for(30000);
  expect(!phone_hint_shown(), "remote set-up: no phone hint without an address");
  show_network(UI_NETWORK_WIFI, PHONE_HINT_ADDRESS);
  run_for(2000);
  expect(phone_hint_shown(), "remote set-up: the phone hint comes with a late address");
  expect_text_box(lv_screen_active(), PHONE_HINT_ADDRESS);
  show_network(UI_NETWORK_NONE, "");
  run_for(2000);
  expect(!phone_hint_shown(), "remote set-up: the phone hint goes with the address");
  show_network(UI_NETWORK_WIFI, PHONE_HINT_ADDRESS);
}

static void check_phone_hint_first_run_only(void) {
  ui_set_learning_cancel_seconds(20);
  ui_show_learning(UI_KEY_UP, 0, 9, 0);
  run_for(25000);
  expect(!phone_hint_shown(), "remote set-up: another remote gets no phone hint");
  ui_set_learning_cancel_seconds(0);
  ui_show_learning(UI_KEY_UP, 0, 10, 0);
  run_for(10000);
  ui_show_button_capture(20, UI_KEY_NONE);
  run_for(25000);
  expect(!phone_hint_shown(), "remote set-up: Add a button gets no phone hint");
  ui_hide_button_capture();
}

static void check_phone_hint_wait(void) {
  ui_show_learning(UI_KEY_UP, 0, 10, 0);
  run_for(15000);
  expect(!phone_hint_shown(), "remote set-up: no phone hint at once");
  ui_show_learning(UI_KEY_DOWN, 1, 10, 0);
  run_for(15000);
  expect(!phone_hint_shown(), "remote set-up: a button starts the wait again");
  run_for(7000);
  expect(phone_hint_shown(), "remote set-up: the phone hint comes after 20 seconds");
  ui_show_learning(UI_KEY_LEFT, 2, 10, 0);
  expect(!phone_hint_shown(), "remote set-up: a button removes the phone hint");
  ui_show_home();
  run_for(25000);
  expect(!phone_hint_shown(), "remote set-up: no phone hint after the set-up");
}

static void check_pairing_code_over_set_up(lv_display_t *display, const char *directory) {
  ui_show_learning(UI_KEY_UP, 0, 10, 0);
  run_for(22000);
  capture_pair(display, directory, "rs-6-pairing-code");
  ui_show_learning(UI_KEY_UP, 0, 10, 0);
  ui_pair_apply();
  run_for(100);
  lv_obj_t *top = lv_layer_top();
  lv_obj_t *front = lv_obj_get_child(top, -1);
  expect(ui_pair_showing() && ui_learning_showing() && text_shown(front, "Pair a device") &&
    lv_obj_get_width(front) == lv_obj_get_width(top) &&
    lv_obj_get_height(front) == lv_obj_get_height(top) &&
    lv_obj_get_style_bg_opa(front, 0) == LV_OPA_COVER,
    "remote set-up: the pairing code covers the set-up");
  ui_pair_request(NULL);
  ui_pair_apply();
  expect(!ui_pair_showing() && ui_learning_showing(),
    "remote set-up: the set-up comes back after the pairing code");
}

static void capture_remote_setup(lv_display_t *display, const char *directory) {
  ui_show_learning(UI_KEY_UP, 0, 10, 0);
  capture(display, directory, "rs-1-before");
  const int heading = label_top("Set up your remote");
  const int prompt = label_top("Press Up");
  run_for(22000);
  expect(heading > 0 && heading == label_top("Set up your remote") &&
    prompt > 0 && prompt == label_top("Press Up"),
    "remote set-up: the phone hint moves no other text");
  capture(display, directory, "rs-2-phone-hint");
  ui_show_learning(UI_KEY_DOWN, 1, 10, 0);
  run_for(22000);
  capture(display, directory, "rs-3-second-button");
  ui_show_learning(UI_KEY_VOLUME_UP, 6, 10, 1);
  run_for(22000);
  capture(display, directory, "rs-4-volume");
  show_network(UI_NETWORK_WIFI, LONG_BOX_ADDRESS);
  ui_show_learning(UI_KEY_UP, 0, 10, 0);
  run_for(22000);
  capture(display, directory, "rs-5-long-address");
  show_network(UI_NETWORK_WIFI, PHONE_HINT_ADDRESS);
}

static void check_remote_setup(lv_display_t *display, const char *directory) {
  ui_show_home();
  capture_remote_setup(display, directory);
  check_phone_hint_wait();
  check_phone_hint_address();
  check_phone_hint_first_run_only();
  check_pairing_code_over_set_up(display, directory);
  ui_show_home();
}
