#include <stdio.h>
#include <string.h>
#include "ui_internal.h"

#define SIGNAL_ROW_HEIGHT ui_px(67)
#define SIGNAL_LIST_PAD ui_px(6)
#define SIGNAL_LIST_INSET ui_px(20)
#define SIGNAL_VISIBLE_ROWS 6
#define SIGNAL_NAMES_WIDTH ui_px(400)
#define SIGNAL_READING_X ui_px(420)
#define SIGNAL_METER_WIDTH ui_px(170)
#define SIGNAL_METER_HEIGHT ui_px(8)
#define SIGNAL_LINE_GAP ui_px(1)
#define SIGNAL_ROWS (UI_SIGNAL_GROUPS + 2)
#define CHECKED_NOW_SECONDS 60

struct signal_row {
  lv_obj_t *box;
  lv_obj_t *names;
  lv_obj_t *tuning;
  lv_obj_t *reading;
  lv_obj_t *errors;
  lv_obj_t *meter;
};

static lv_obj_t *list;
static lv_obj_t *nothing;
static struct signal_row rows[SIGNAL_ROWS];
static int row_count;
static int top_row;

static void build_row(struct signal_row *row, int index);
static lv_obj_t *build_line(lv_obj_t *box, const lv_font_t *font, int x, int width);
static void place_lines(lv_obj_t *upper, lv_obj_t *lower);
static void show_group(struct signal_row *row, const struct ui_signal_group *group,
  const struct ui_status *status);
static void show_reading(struct signal_row *row, const struct ui_signal_group *group);
static void describe_check(const struct ui_signal_group *group, const struct ui_status *status,
  char *out, size_t size);
static void describe_errors(const struct ui_signal_group *group, char *out, size_t size);
static void show_watching(struct signal_row *row, const char *who, const char *channels);
static void set_shown(lv_obj_t *object, int shown);

lv_obj_t *ui_signal_create(lv_obj_t *parent, int y) {
  list = ui_card(parent, ROW_SPAN, SIGNAL_ROW_HEIGHT);
  lv_obj_set_style_border_width(list, 0, 0);
  lv_obj_set_style_pad_ver(list, SIGNAL_LIST_PAD, 0);
  lv_obj_set_style_pad_hor(list, SIGNAL_LIST_INSET, 0);
  lv_obj_set_pos(list, ROW_INSET, y);
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
  for (int i = 0; i < SIGNAL_ROWS; i++) build_row(&rows[i], i);
  nothing = ui_text(list, ui_fonts.body, COLOUR_TEXT_3, "Not read yet");
  lv_obj_align(nothing, LV_ALIGN_LEFT_MID, 0, 0);
  return list;
}

void ui_signal_show(const struct ui_status *status) {
  const struct ui_signal *signal = &status->signal;
  for (int i = 0; i < signal->count; i++) show_group(&rows[i], &signal->groups[i], status);
  row_count = signal->count;
  const char *screen = status->outside_stream;
  const char *apps = status->outside_app_stream;
  if (screen[0]) show_watching(&rows[row_count++], "Another screen", screen);
  if (apps[0]) show_watching(&rows[row_count++], "Plex or Jellyfin", apps);
  for (int i = 0; i < SIGNAL_ROWS; i++) set_shown(rows[i].box, i < row_count);
  set_shown(nothing, row_count == 0);
  const int visible = LV_CLAMP(1, row_count, SIGNAL_VISIBLE_ROWS);
  lv_obj_set_height(list, visible * SIGNAL_ROW_HEIGHT + 2 * SIGNAL_LIST_PAD);
  ui_signal_scroll(0);
}

void ui_signal_scroll(int step) {
  const int last = LV_MAX(0, row_count - SIGNAL_VISIBLE_ROWS);
  const int wanted = LV_CLAMP(0, top_row + step, last);
  if (wanted == top_row) return;
  top_row = wanted;
  lv_obj_update_layout(list);
  ui_scroll_to_y(list, top_row * SIGNAL_ROW_HEIGHT);
}

void ui_signal_to_top(void) {
  top_row = 0;
  lv_obj_scroll_to_y(list, 0, LV_ANIM_OFF);
}

static void build_row(struct signal_row *row, int index) {
  row->box = lv_obj_create(list);
  lv_obj_remove_style_all(row->box);
  lv_obj_set_size(row->box, ROW_SPAN - 2 * SIGNAL_LIST_INSET, SIGNAL_ROW_HEIGHT);
  lv_obj_set_pos(row->box, 0, index * SIGNAL_ROW_HEIGHT);
  lv_obj_remove_flag(row->box, LV_OBJ_FLAG_SCROLLABLE);
  const int reading_width = ROW_SPAN - 2 * SIGNAL_LIST_INSET - SIGNAL_READING_X -
    SIGNAL_METER_WIDTH - ui_px(20);
  row->names = build_line(row->box, ui_fonts.body, 0, SIGNAL_NAMES_WIDTH);
  row->tuning = build_line(row->box, ui_fonts.meta, 0, SIGNAL_NAMES_WIDTH);
  row->reading = build_line(row->box, ui_fonts.body, SIGNAL_READING_X, reading_width);
  row->errors = build_line(row->box, ui_fonts.meta, SIGNAL_READING_X, reading_width);
  lv_obj_set_style_text_color(row->tuning, lv_color_hex(COLOUR_TEXT_3), 0);
  place_lines(row->names, row->tuning);
  place_lines(row->reading, row->errors);
  row->meter = lv_bar_create(row->box);
  lv_obj_set_size(row->meter, SIGNAL_METER_WIDTH, SIGNAL_METER_HEIGHT);
  lv_obj_align(row->meter, LV_ALIGN_RIGHT_MID, 0, 0);
  lv_obj_set_style_bg_color(row->meter, lv_color_hex(COLOUR_SURFACE_3), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(row->meter, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(row->meter, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_radius(row->meter, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_bar_set_range(row->meter, 0, 100);
}

static lv_obj_t *build_line(lv_obj_t *box, const lv_font_t *font, int x, int width) {
  lv_obj_t *line = ui_text(box, font, COLOUR_TEXT_1, "");
  lv_obj_set_x(line, x);
  lv_obj_set_width(line, width);
  return line;
}

static void place_lines(lv_obj_t *upper, lv_obj_t *lower) {
  const int upper_height = lv_font_get_line_height(ui_fonts.body);
  const int lower_height = lv_font_get_line_height(ui_fonts.meta);
  const int top = (SIGNAL_ROW_HEIGHT - upper_height - lower_height - SIGNAL_LINE_GAP) / 2;
  lv_obj_set_y(upper, top);
  lv_obj_set_y(lower, top + upper_height + SIGNAL_LINE_GAP);
}

static void show_group(struct signal_row *row, const struct ui_signal_group *group,
  const struct ui_status *status) {
  char text[UI_LONG_TEXT];
  ui_text_fit(text, sizeof text, row->names, group->names, SIGNAL_NAMES_WIDTH, 1);
  lv_label_set_text(row->names, text);
  char checked[UI_TEXT];
  describe_check(group, status, checked, sizeof checked);
  lv_label_set_text_fmt(row->tuning, "%.1f MHz · %s", group->frequency_hz / 1e6, checked);
  show_reading(row, group);
}

static void show_reading(struct signal_row *row, const struct ui_signal_group *group) {
  const int read = group->checked && group->locked;
  const int weak = group->checked && ui_signal_weak(group);
  const uint32_t colour = weak ? COLOUR_WARNING : read ? COLOUR_TEXT_1 : COLOUR_TEXT_3;
  lv_obj_set_style_text_color(row->reading, lv_color_hex(colour), 0);
  set_shown(row->errors, read);
  set_shown(row->meter, read);
  if (!read) {
    lv_label_set_text(row->reading, "No reading");
    lv_obj_align(row->reading, LV_ALIGN_LEFT_MID, SIGNAL_READING_X, 0);
    return;
  }
  lv_obj_align(row->reading, LV_ALIGN_TOP_LEFT, SIGNAL_READING_X, 0);
  place_lines(row->reading, row->errors);
  lv_label_set_text_fmt(row->reading, "%s · %d%%", weak ? "Weak" : "Strong",
    group->strength_percent);
  char errors[UI_TEXT];
  describe_errors(group, errors, sizeof errors);
  lv_label_set_text(row->errors, errors);
  lv_obj_set_style_text_color(row->errors, lv_color_hex(weak ? COLOUR_WARNING : COLOUR_TEXT_3), 0);
  lv_bar_set_value(row->meter, group->strength_percent, LV_ANIM_OFF);
  lv_obj_set_style_bg_color(row->meter, lv_color_hex(weak ? COLOUR_WARNING : COLOUR_PRIMARY),
    LV_PART_INDICATOR);
}

static void describe_check(const struct ui_signal_group *group, const struct ui_status *status,
  char *out, size_t size) {
  if (!group->checked) {
    snprintf(out, size, "not checked yet");
    return;
  }
  if (group->checked_seconds_ago < CHECKED_NOW_SECONDS || status->now <= 0) {
    snprintf(out, size, "checked now");
    return;
  }
  char at[24];
  ui_guide_format_time(status->now - group->checked_seconds_ago, status->clock_24_hour, 0, at,
    sizeof at);
  snprintf(out, size, "checked %s", at);
}

static void describe_errors(const struct ui_signal_group *group, char *out, size_t size) {
  if (group->errors <= 0) snprintf(out, size, "No errors");
  else snprintf(out, size, "%d error%s in the last hour", group->errors,
    group->errors == 1 ? "" : "s");
}

static void show_watching(struct signal_row *row, const char *who, const char *channels) {
  char watching[UI_LONG_TEXT + sizeof "Watching "];
  char text[sizeof watching + 4];
  snprintf(watching, sizeof watching, "Watching %s", channels);
  ui_text_fit(text, sizeof text, row->tuning, watching, SIGNAL_NAMES_WIDTH, 1);
  lv_label_set_text(row->names, who);
  lv_label_set_text(row->tuning, text);
  lv_label_set_text(row->reading, "");
  set_shown(row->errors, 0);
  set_shown(row->meter, 0);
}

static void set_shown(lv_obj_t *object, int shown) {
  if (shown) lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
}
