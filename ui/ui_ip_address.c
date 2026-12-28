#include <stdio.h>
#include <string.h>
#include "ui_ip_address.h"
#include "ui_clock.h"
#include "ui_settings_rows.h"

#define LIST_ROWS 6
#define LINK_ROWS 2
#define SECOND_LINK_GAP ui_px(12)
#define NOTE_Y (ui_settings_row_y(0) + ui_px(362))
#define DIGITS_Y ui_px(74)
#define TILE_WIDTH ui_px(56)
#define TILE_HEIGHT ui_px(80)
#define TILE_GAP ui_px(6)
#define ARROW_SIZE ui_px(20)
#define ARROW_GAP ui_px(6)
#define TILES_HEIGHT (TILE_HEIGHT + 2 * (ARROW_SIZE + ARROW_GAP))
#define EDIT_NOTE_Y (DIGITS_Y + TILES_HEIGHT + ui_px(14))
#define EDIT_ADVICE_Y (EDIT_NOTE_Y + ui_px(44))
#define SPINNER_ROOM ui_px(48)
#define GROUPS 4
#define GROUP_DIGITS (UI_ADDRESS_DIGITS / GROUPS)

enum link_row { ROW_AUTOMATIC, ROW_FIXED };

static const char *const link_names[UI_ADDRESS_LINKS] = {"Ethernet", "Wi-Fi"};
static const char benefit_note[] = "A fixed address keeps the web app at the same address.";
static const char reserve_note[] =
  "Reserve this address in your router too, so that no other device gets it.";

static struct ui_address_handlers handlers;
static struct ui_address_state links[UI_ADDRESS_LINKS];
static struct ui_address_edit edit;
static enum ui_address_link edited;
static int editing_open;
static int checking;
static char fault[UI_LONG_TEXT];
static lv_obj_t *link_rows[UI_ADDRESS_LINKS][LINK_ROWS];
static lv_obj_t *note;
static lv_obj_t *edit_heading;
static lv_obj_t *fixed_part;
static lv_obj_t *digit_columns[UI_ADDRESS_DIGITS];
static lv_obj_t *group_dots[GROUPS];
static lv_obj_t *edit_note;
static lv_obj_t *edit_spinner;

static lv_obj_t *build_digit(lv_obj_t *row);
static lv_obj_t *build_arrow(lv_obj_t *column, enum ui_glyph kind);
static void refresh_link(enum ui_address_link link, int focused_row);
static void refresh_note(void);
static void refresh_edit(void);
static void refresh_digit(int index);
static void show(lv_obj_t *object, int visible);
static void describe_links(char *out, size_t size);
static int describe_unused(enum ui_address_link link, char *out, size_t size);
static void describe_range(char *out, size_t size);
static void describe_fault(uint32_t address, enum ui_address_fault kind);
static int editable(enum ui_address_link link);
static void tell_why_not_editable(enum ui_address_link link);
static void open_edit(enum ui_address_link link);
static void try_edited(void);
static int step_of(enum ui_key key);
static void show_fault(const char *text);
static void say(enum ui_address_link link, const char *words);

void ui_set_address_handlers(const struct ui_address_handlers *address_handlers) {
  handlers = *address_handlers;
}

void ui_set_addresses(const struct ui_address_state *states) {
  memcpy(links, states, sizeof links);
  ui_settings_refresh_games();
}

void ui_address_outcome(enum ui_address_link link, enum ui_address_outcome outcome,
  uint32_t address) {
  char text[UI_IPV4_TEXT];
  char message[UI_LONG_TEXT];
  ui_address_text(address, text, sizeof text);
  const int waiting = checking && editing_open && link == edited;
  checking = 0;
  if (outcome == UI_ADDRESS_KEPT) say(link, "address kept");
  if (outcome == UI_ADDRESS_NOW_AUTOMATIC) say(link, "address is automatic");
  if (outcome == UI_ADDRESS_RETURNED) {
    snprintf(message, sizeof message, "address is %s again", text);
    say(link, message);
  }
  if (outcome == UI_ADDRESS_IN_USE) {
    snprintf(message, sizeof message, "%s is in use by another device", text);
    show_fault(message);
  }
  if (outcome == UI_ADDRESS_NO_ROUTER) {
    show_fault("No reply from the router. The address stays as it was");
  }
  if (outcome == UI_ADDRESS_WAIT_FOR_UPDATE) show_fault("Wait for the update to finish");
  if (outcome == UI_ADDRESS_NOT_SAVED) show_fault("The address could not be changed");
  const int done = outcome == UI_ADDRESS_KEPT || outcome == UI_ADDRESS_RETURNED;
  if (editing_open && done) ui_settings_close_page();
  else if (waiting || done) ui_settings_refresh_games();
}

void ui_address_answer(int keep) {
  if (handlers.answer) handlers.answer(keep);
}

void ui_ip_address_create(lv_obj_t *page) {
  lv_obj_t *list = ui_settings_list(page, LIST_ROWS);
  for (int link = 0; link < UI_ADDRESS_LINKS; link++) {
    lv_obj_t *name = ui_text(list, ui_fonts.body, COLOUR_TEXT_2, link_names[link]);
    if (link) lv_obj_set_style_margin_top(name, SECOND_LINK_GAP, 0);
    link_rows[link][ROW_AUTOMATIC] = ui_settings_choice_create(list, "Automatic");
    link_rows[link][ROW_FIXED] = ui_settings_choice_create(list, "Fixed");
  }
  note = ui_settings_note_create(page, 0);
  lv_obj_set_y(note, NOTE_Y);
}

void ui_ip_address_edit_create(lv_obj_t *page, lv_obj_t *heading) {
  edit_heading = heading;
  lv_obj_t *row = lv_obj_create(page);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, ROW_SPAN, TILES_HEIGHT);
  lv_obj_set_pos(row, ROW_INSET, DIGITS_Y);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(row, TILE_GAP, 0);
  lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  fixed_part = ui_text(row, ui_fonts.display, COLOUR_TEXT_2, "");
  for (int i = 0; i < UI_ADDRESS_DIGITS; i++) {
    if (i && i % GROUP_DIGITS == 0) {
      group_dots[i / GROUP_DIGITS] = ui_text(row, ui_fonts.display, COLOUR_TEXT_2, ".");
    }
    digit_columns[i] = build_digit(row);
  }
  edit_spinner = ui_spinner(page);
  lv_obj_set_pos(edit_spinner, ROW_INSET, EDIT_NOTE_Y + ui_px(2));
  edit_note = ui_settings_note_create(page, 0);
  lv_obj_set_y(edit_note, EDIT_NOTE_Y);
  lv_obj_t *advice = ui_settings_note_create(page, 0);
  lv_obj_set_width(advice, ROW_SPAN);
  lv_obj_set_y(advice, EDIT_ADVICE_Y);
  ui_set_wrapped_text(advice, reserve_note);
}

const char *ui_ip_address_summary(void) {
  const int ethernet = links[UI_ADDRESS_ETHERNET].fixed != 0;
  const int wifi = links[UI_ADDRESS_WIFI].fixed != 0;
  if (ethernet && wifi) return "Fixed";
  if (ethernet) return "Ethernet fixed";
  return wifi ? "Wi-Fi fixed" : "Automatic";
}

int ui_ip_address_first_row(void) {
  const int wifi_only = !links[UI_ADDRESS_ETHERNET].current && links[UI_ADDRESS_WIFI].current;
  const enum ui_address_link link = wifi_only ? UI_ADDRESS_WIFI : UI_ADDRESS_ETHERNET;
  return (int)link * LINK_ROWS + (links[link].fixed ? ROW_FIXED : ROW_AUTOMATIC);
}

int ui_ip_address_edited_row(void) {
  return (int)edited * LINK_ROWS + ROW_FIXED;
}

int ui_ip_address_choose(int row) {
  const enum ui_address_link link = (enum ui_address_link)(row / LINK_ROWS);
  if (row % LINK_ROWS == ROW_AUTOMATIC) {
    if (links[link].fixed && handlers.use_automatic) handlers.use_automatic(link);
    return 0;
  }
  if (!editable(link)) {
    tell_why_not_editable(link);
    return 0;
  }
  open_edit(link);
  return 1;
}

void ui_ip_address_refresh(int focused_row, int editing) {
  for (int link = 0; link < UI_ADDRESS_LINKS; link++) {
    refresh_link((enum ui_address_link)link, focused_row - link * LINK_ROWS);
  }
  refresh_note();
  if (editing) refresh_edit();
}

int ui_ip_address_handle_edit_key(enum ui_key key) {
  if (key == UI_KEY_BACK) return 0;
  if (checking) return 1;
  const int step = step_of(key);
  if (key == UI_KEY_OK) {
    try_edited();
    return 1;
  }
  if (step >= 0) ui_address_edit_step(&edit, (enum ui_address_step)step);
  if (key >= UI_KEY_DIGIT_0 && key <= UI_KEY_DIGIT_9) {
    ui_address_edit_type(&edit, key - UI_KEY_DIGIT_0, ui_clock_ms());
  }
  if (step >= 0 || (key >= UI_KEY_DIGIT_0 && key <= UI_KEY_DIGIT_9)) fault[0] = 0;
  return 1;
}

void ui_ip_address_edit_hints(lv_obj_t *bar) {
  ui_key_hint(bar, "OK", "Try this address");
  ui_glyph_hint(bar, UI_GLYPH_UP, UI_GLYPH_DOWN, "Change");
  ui_key_hint(bar, "\xe2\x80\xb9 \xe2\x80\xba", "Move");
  ui_key_hint(bar, "0\xe2\x80\x93" "9", "Type");
}

void ui_ip_address_leave_edit(void) {
  editing_open = 0;
  checking = 0;
}

static lv_obj_t *build_digit(lv_obj_t *row) {
  lv_obj_t *column = lv_obj_create(row);
  lv_obj_remove_style_all(column);
  lv_obj_set_size(column, TILE_WIDTH, TILES_HEIGHT);
  lv_obj_remove_flag(column, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *tile = lv_obj_create(column);
  lv_obj_remove_style_all(tile);
  lv_obj_set_size(tile, TILE_WIDTH, TILE_HEIGHT);
  lv_obj_center(tile);
  lv_obj_set_style_radius(tile, ROW_RADIUS, 0);
  lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
  lv_obj_remove_flag(tile, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_center(ui_text(tile, ui_fonts.display, COLOUR_TEXT_1, ""));
  lv_obj_align(build_arrow(column, UI_GLYPH_UP), LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_align(build_arrow(column, UI_GLYPH_DOWN), LV_ALIGN_BOTTOM_MID, 0, 0);
  return column;
}

static lv_obj_t *build_arrow(lv_obj_t *column, enum ui_glyph kind) {
  lv_obj_t *arrow = ui_glyph_create(column, ARROW_SIZE);
  lv_obj_set_style_text_color(arrow, lv_color_hex(COLOUR_PRIMARY), 0);
  ui_glyph_set(arrow, kind, 0);
  return arrow;
}

static void refresh_link(enum ui_address_link link, int focused_row) {
  const struct ui_address_state *state = &links[link];
  const int uses_fixed = state->current && state->current == state->fixed;
  char current[UI_IPV4_TEXT] = "Not connected";
  char wanted[UI_IPV4_TEXT] = "Not set";
  if (state->current) ui_address_text(state->current, current, sizeof current);
  if (state->fixed) ui_address_text(state->fixed, wanted, sizeof wanted);
  ui_settings_row_set_value(link_rows[link][ROW_AUTOMATIC], uses_fixed ? "" : current);
  ui_settings_row_set_value(link_rows[link][ROW_FIXED], wanted);
  ui_settings_row_mark_chosen(link_rows[link][ROW_AUTOMATIC], !state->fixed);
  ui_settings_row_mark_chosen(link_rows[link][ROW_FIXED], state->fixed != 0);
  for (int row = 0; row < LINK_ROWS; row++) {
    ui_settings_row_focus(link_rows[link][row], row == focused_row);
  }
  if (!editable(link)) {
    ui_settings_row_dim(link_rows[link][ROW_FIXED], focused_row == ROW_FIXED);
  }
}

static void refresh_note(void) {
  char text[UI_LONG_TEXT];
  describe_links(text, sizeof text);
  ui_set_wrapped_text(note, text);
}

static void refresh_edit(void) {
  char heading[UI_TEXT];
  char range[UI_LONG_TEXT];
  snprintf(heading, sizeof heading, "Fixed %s address", link_names[edited]);
  lv_label_set_text(edit_heading, heading);
  char part[UI_TEXT] = "";
  for (int i = 0; i < edit.first; i += GROUP_DIGITS) {
    const size_t used = strlen(part);
    snprintf(part + used, sizeof part - used, "%d.",
      edit.digits[i] * 100 + edit.digits[i + 1] * 10 + edit.digits[i + 2]);
  }
  lv_label_set_text(fixed_part, part);
  show(fixed_part, part[0] != 0);
  for (int i = 1; i < GROUPS; i++) show(group_dots[i], i * GROUP_DIGITS > edit.first);
  for (int i = 0; i < UI_ADDRESS_DIGITS; i++) refresh_digit(i);
  describe_range(range, sizeof range);
  ui_spinner_show(edit_spinner, checking);
  lv_obj_set_x(edit_note, checking ? SPINNER_ROOM : ROW_INSET);
  lv_obj_set_style_text_color(edit_note, lv_color_hex(fault[0] && !checking
    ? COLOUR_WARNING
    : COLOUR_TEXT_2), 0);
  ui_set_wrapped_text(edit_note, checking ? "Checking" : fault[0] ? fault : range);
}

static void refresh_digit(int index) {
  lv_obj_t *column = digit_columns[index];
  lv_obj_t *tile = lv_obj_get_child(column, 0);
  lv_obj_t *digit = lv_obj_get_child(tile, 0);
  const int group = index - index % GROUP_DIGITS;
  int leading = index % GROUP_DIGITS != GROUP_DIGITS - 1;
  for (int i = group; i <= index; i++) leading = leading && !edit.digits[i];
  const int lit = index == edit.at && !checking;
  show(column, index >= edit.first);
  show(lv_obj_get_child(column, 1), lit);
  show(lv_obj_get_child(column, 2), lit);
  lv_label_set_text_fmt(digit, "%d", edit.digits[index]);
  lv_obj_set_style_bg_color(tile, lv_color_hex(lit ? COLOUR_PRIMARY : COLOUR_SURFACE_2), 0);
  lv_obj_set_style_text_color(digit, lv_color_hex(lit ? COLOUR_ON_PRIMARY
    : leading ? COLOUR_TEXT_4
    : COLOUR_TEXT_1), 0);
}

static void show(lv_obj_t *object, int visible) {
  lv_obj_set_flag(object, LV_OBJ_FLAG_HIDDEN, !visible);
}

static void describe_links(char *out, size_t size) {
  for (int link = 0; link < UI_ADDRESS_LINKS; link++) {
    if (describe_unused((enum ui_address_link)link, out, size)) return;
  }
  snprintf(out, size, "%s", benefit_note);
}

static int describe_unused(enum ui_address_link link, char *out, size_t size) {
  static const char *const reasons[UI_ADDRESS_CHOICES] = {
    [UI_ADDRESS_OUTSIDE] = "is outside this network", [UI_ADDRESS_TAKEN] =
    "is in use by another device", [UI_ADDRESS_REFUSED] = "could not be used",
  };
  const struct ui_address_state *state = &links[link];
  if (!state->current || !state->fixed || !reasons[state->choice]) return 0;
  char text[UI_IPV4_TEXT];
  ui_address_text(state->fixed, text, sizeof text);
  snprintf(out, size, "%s %s. Automatic is used.", text, reasons[state->choice]);
  return 1;
}

static void describe_range(char *out, size_t size) {
  uint32_t lowest;
  uint32_t highest;
  char from[UI_IPV4_TEXT];
  char to[UI_IPV4_TEXT];
  ui_address_range(&links[edited].network, &lowest, &highest);
  ui_address_text(lowest, from, sizeof from);
  ui_address_text(highest, to, sizeof to);
  snprintf(out, size, "Choose from %s to %s", from, to);
}

static void describe_fault(uint32_t address, enum ui_address_fault kind) {
  uint32_t lowest;
  uint32_t highest;
  char text[UI_TEXT];
  char from[UI_IPV4_TEXT];
  char to[UI_IPV4_TEXT];
  ui_address_edit_text(&edit, text, sizeof text);
  if (kind == UI_ADDRESS_IS_ROUTER) {
    snprintf(fault, sizeof fault, "%s is the address of the router", text);
    return;
  }
  if (address && address == links[!edited].current) {
    snprintf(fault, sizeof fault, "%s already has %s", link_names[!edited], text);
    return;
  }
  ui_address_range(&links[edited].network, &lowest, &highest);
  ui_address_text(lowest, from, sizeof from);
  ui_address_text(highest, to, sizeof to);
  snprintf(fault, sizeof fault, "%s is outside %s to %s", text, from, to);
}

static int editable(enum ui_address_link link) {
  return links[link].current && ui_address_network_known(&links[link].network);
}

static void tell_why_not_editable(enum ui_address_link link) {
  if (links[link].current) {
    ui_show_message("The router has to give an address first");
    return;
  }
  ui_show_message(link == UI_ADDRESS_ETHERNET
    ? "Plug in the cable to set a fixed Ethernet address"
    : "Join Wi-Fi to set a fixed Wi-Fi address");
}

static void open_edit(enum ui_address_link link) {
  const struct ui_address_state *state = &links[link];
  const int fits = state->fixed &&
    ui_address_check(&state->network, state->fixed) == UI_ADDRESS_FITS;
  edited = link;
  editing_open = 1;
  checking = 0;
  fault[0] = 0;
  ui_address_edit_start(&edit, &state->network, fits ? state->fixed : state->current);
}

static void try_edited(void) {
  uint32_t address = 0;
  enum ui_address_fault kind = UI_ADDRESS_OUTSIDE_RANGE;
  if (!editable(edited)) {
    show_fault("The connection is gone. The address stays as it was");
    return;
  }
  if (!ui_address_edit_value(&edit, &address)) {
    kind = ui_address_check(&links[edited].network, address);
  }
  edit.typed = 0;
  if (kind != UI_ADDRESS_FITS || address == links[!edited].current) {
    describe_fault(address, kind);
    return;
  }
  fault[0] = 0;
  checking = 1;
  if (handlers.try_address) handlers.try_address(edited, address);
}

static int step_of(enum ui_key key) {
  if (key == UI_KEY_UP) return UI_ADDRESS_STEP_UP;
  if (key == UI_KEY_DOWN) return UI_ADDRESS_STEP_DOWN;
  if (key == UI_KEY_LEFT) return UI_ADDRESS_STEP_LEFT;
  return key == UI_KEY_RIGHT ? UI_ADDRESS_STEP_RIGHT : -1;
}

static void show_fault(const char *text) {
  if (editing_open) snprintf(fault, sizeof fault, "%s", text);
  else ui_show_message(text);
}

static void say(enum ui_address_link link, const char *words) {
  char message[UI_LONG_TEXT];
  snprintf(message, sizeof message, "%s %s", link_names[link], words);
  ui_show_message(message);
}
