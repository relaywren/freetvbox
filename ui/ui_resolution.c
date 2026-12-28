#include <stdio.h>
#include "ui_internal.h"

#define CONFIRM_WIDTH ui_px(620)
#define CONFIRM_PAD ui_px(32)
#define CONFIRM_TEXT_WIDTH (CONFIRM_WIDTH - 2 * CONFIRM_PAD)
#define BUTTON_GAP ui_px(16)
#define BUTTON_HEIGHT ui_px(56)
#define BUTTON_WIDTH ((CONFIRM_TEXT_WIDTH - BUTTON_GAP) / 2)
#define KEEP_BUTTON 0
#define REVERT_BUTTON 1
#define BUTTON_COUNT 2

static const char *const button_names[BUTTON_COUNT] = {"Keep", "Revert"};

static lv_obj_t *backdrop;
static lv_obj_t *question;
static lv_obj_t *detail;
static lv_obj_t *countdown;
static int asks_for_address;
static lv_obj_t *buttons[BUTTON_COUNT];
static lv_obj_t *button_labels[BUTTON_COUNT];
static char previous[UI_TEXT];
static int selected = REVERT_BUTTON;

static lv_obj_t *confirm_text(lv_obj_t *card, const lv_font_t *font, uint32_t colour);
static void build_buttons(lv_obj_t *card);
static void style_buttons(void);
static void show_confirm(const char *title, const char *previous_picture, int seconds_left);
static void show_question(const char *title, const char *explanation, const char *previous_state,
  int seconds_left);
static void show_countdown(int seconds_left);

void ui_resolution_confirm_create(lv_obj_t *screen) {
  backdrop = lv_obj_create(screen);
  lv_obj_remove_style_all(backdrop);
  lv_obj_set_size(backdrop, SCREEN_WIDTH, SCREEN_HEIGHT);
  lv_obj_set_style_bg_color(backdrop, lv_color_hex(COLOUR_BG), 0);
  lv_obj_set_style_bg_opa(backdrop, MODAL_TINT_OPA, 0);
  lv_obj_remove_flag(backdrop, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
  lv_obj_t *card = ui_card(backdrop, CONFIRM_WIDTH, LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(card, CONFIRM_PAD, 0);
  lv_obj_set_style_bg_color(card, lv_color_hex(COLOUR_SURFACE_2), 0);
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(card, ui_px(12), 0);
  lv_obj_center(card);
  question = confirm_text(card, ui_fonts.title, COLOUR_TEXT_1);
  detail = confirm_text(card, ui_fonts.body, COLOUR_TEXT_2);
  countdown = confirm_text(card, ui_fonts.body, COLOUR_TEXT_2);
  lv_obj_set_style_pad_bottom(countdown, ui_px(12), 0);
  build_buttons(card);
}

void ui_resolution_confirm_show(const char *previous_format, int seconds_left) {
  show_confirm("Keep this resolution?", previous_format, seconds_left);
}

void ui_picture_rate_confirm_show(enum ui_picture_rate tried, int seconds_left) {
  const int sixty = tried == UI_PICTURE_RATE_60;
  char title[UI_TEXT];
  snprintf(title, sizeof title, "Keep %s?", ui_picture_rate_name(tried));
  show_confirm(title, ui_picture_rate_name(sixty ? UI_PICTURE_RATE_50 : UI_PICTURE_RATE_60),
    seconds_left);
}

void ui_address_confirm_show(enum ui_address_link link, uint32_t address, uint32_t previous_address,
  int seconds_left) {
  char tried[UI_IPV4_TEXT];
  char before[UI_IPV4_TEXT];
  char text[UI_LONG_TEXT];
  ui_address_text(address, tried, sizeof tried);
  ui_address_text(previous_address, before, sizeof before);
  snprintf(text, sizeof text, "%s now uses %s. If you keep it, pair your phones and tablets again.",
    link == UI_ADDRESS_WIFI ? "Wi-Fi" : "Ethernet", tried);
  show_question("Keep this address?", text, before, seconds_left);
}

int ui_address_confirm_showing(void) {
  return ui_resolution_confirm_showing() && asks_for_address;
}

void ui_resolution_confirm_hide(void) {
  lv_obj_add_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
}

int ui_resolution_confirm_showing(void) {
  return backdrop && !lv_obj_has_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
}

int ui_resolution_confirm_handle_key(enum ui_key key) {
  if (key == UI_KEY_LEFT) selected = KEEP_BUTTON;
  if (key == UI_KEY_RIGHT) selected = REVERT_BUTTON;
  style_buttons();
  if (key == UI_KEY_BACK || key == UI_KEY_EXIT) selected = REVERT_BUTTON;
  if (key != UI_KEY_OK && key != UI_KEY_BACK && key != UI_KEY_EXIT) return -1;
  ui_resolution_confirm_hide();
  return selected == KEEP_BUTTON;
}

static void show_confirm(const char *title, const char *previous_picture, int seconds_left) {
  show_question(title, "", previous_picture, seconds_left);
}

static void show_question(const char *title, const char *explanation, const char *previous_state,
  int seconds_left) {
  ui_screensaver_stop();
  if (!ui_resolution_confirm_showing()) {
    ui_game_interrupt();
    ui_set_wrapped_text(question, title);
    ui_set_wrapped_text(detail, explanation);
    asks_for_address = explanation[0] != 0;
    lv_obj_set_flag(detail, LV_OBJ_FLAG_HIDDEN, !asks_for_address);
    snprintf(previous, sizeof previous, "%s", previous_state);
    selected = REVERT_BUTTON;
    style_buttons();
    lv_obj_remove_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(backdrop);
  }
  show_countdown(seconds_left);
}

static void show_countdown(int seconds_left) {
  char text[UI_LONG_TEXT];
  snprintf(text, sizeof text, "Returns to %s in %d second%s.", previous, seconds_left,
    seconds_left == 1 ? "" : "s");
  ui_set_wrapped_text(countdown, text);
}

static lv_obj_t *confirm_text(lv_obj_t *card, const lv_font_t *font, uint32_t colour) {
  lv_obj_t *label = ui_text(card, font, colour, "");
  lv_obj_set_width(label, CONFIRM_TEXT_WIDTH);
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
  return label;
}

static void build_buttons(lv_obj_t *card) {
  lv_obj_t *row = lv_obj_create(card);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, CONFIRM_TEXT_WIDTH, BUTTON_HEIGHT);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(row, BUTTON_GAP, 0);
  lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  for (int i = 0; i < BUTTON_COUNT; i++) {
    lv_obj_t *button = lv_obj_create(row);
    lv_obj_remove_style_all(button);
    lv_obj_set_size(button, BUTTON_WIDTH, BUTTON_HEIGHT);
    lv_obj_set_style_radius(button, ROW_RADIUS, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    button_labels[i] = ui_text(button, ui_fonts.section, COLOUR_TEXT_1, button_names[i]);
    lv_obj_center(button_labels[i]);
    buttons[i] = button;
  }
}

static void style_buttons(void) {
  for (int i = 0; i < BUTTON_COUNT; i++) {
    const int focused = i == selected;
    lv_obj_set_style_bg_color(buttons[i],
      lv_color_hex(focused ? COLOUR_PRIMARY : COLOUR_SURFACE_3), 0);
    lv_obj_set_style_text_color(button_labels[i],
      lv_color_hex(focused ? COLOUR_ON_PRIMARY : COLOUR_TEXT_1), 0);
  }
}
