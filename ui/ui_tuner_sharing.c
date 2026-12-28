#include <stdio.h>
#include <string.h>
#include "ui_internal.h"

#define TEXT_X ui_px(4)
#define TEXT_WIDTH ui_px(720)
#define LINE_GAP ui_px(6)
#define NOTE_GAP ui_px(16)
#define TYPE_GAP ui_px(20)

static const char *const off_note = "Plex and Jellyfin can then show live TV from this box on your "
  "home network. The TV and your recordings always come first.";
static const char *const on_note = "If the TV or a recording needs a tuner, a channel in Plex or "
  "Jellyfin stops.";

static lv_obj_t *prompt;
static lv_obj_t *address_label;
static lv_obj_t *type_label;
static lv_obj_t *note;
static lv_obj_t *in_use;
static int off_top;
static int on_top;

static lv_obj_t *build_line(lv_obj_t *page, const lv_font_t *font, uint32_t colour);
static int place_below(lv_obj_t *line, int y, int gap);
static void set_shown(lv_obj_t *object, int shown);

void ui_tuner_sharing_create(lv_obj_t *page, int off_y, int on_y) {
  off_top = off_y;
  on_top = on_y;
  prompt = build_line(page, ui_fonts.body, COLOUR_TEXT_2);
  lv_label_set_text(prompt, "Type this address in Plex or Jellyfin:");
  address_label = ui_text(page, ui_fonts.section, COLOUR_TEXT_1, "");
  type_label = ui_text(page, ui_fonts.meta, COLOUR_TEXT_3, "Tuner type: HDHomeRun");
  note = build_line(page, ui_fonts.body, COLOUR_TEXT_2);
  in_use = build_line(page, ui_fonts.body, COLOUR_TEXT_1);
  ui_tuner_sharing_show(&(struct ui_tuner_sharing){0, "", ""});
}

void ui_tuner_sharing_show(const struct ui_tuner_sharing *sharing) {
  const int on = sharing->on;
  const int connected = on && sharing->address[0];
  const int used = on && sharing->watching[0];
  set_shown(prompt, connected);
  set_shown(address_label, on);
  set_shown(type_label, connected);
  set_shown(note, !used);
  set_shown(in_use, used);
  lv_label_set_text(address_label, connected ? sharing->address : "Not connected");
  lv_obj_set_style_text_font(address_label, connected ? ui_fonts.title : ui_fonts.section, 0);
  char now[UI_LONG_TEXT + sizeof "In use now: "];
  snprintf(now, sizeof now, "In use now: %s", sharing->watching);
  ui_set_wrapped_text(in_use, now);
  ui_set_wrapped_text(note, on ? on_note : off_note);
  int y = on ? on_top : off_top;
  if (connected) y = place_below(prompt, y, LINE_GAP);
  if (on) {
    y = place_below(address_label, y, NOTE_GAP);
    lv_obj_align_to(type_label, address_label, LV_ALIGN_OUT_RIGHT_BOTTOM, TYPE_GAP,
      ui_fonts.meta->base_line - ui_fonts.title->base_line);
  }
  place_below(used ? in_use : note, y, 0);
}

static lv_obj_t *build_line(lv_obj_t *page, const lv_font_t *font, uint32_t colour) {
  lv_obj_t *label = ui_text(page, font, colour, "");
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(label, TEXT_WIDTH);
  return label;
}

static int place_below(lv_obj_t *line, int y, int gap) {
  lv_obj_set_pos(line, TEXT_X, y);
  lv_obj_update_layout(line);
  return y + lv_obj_get_height(line) + gap;
}

static void set_shown(lv_obj_t *object, int shown) {
  if (shown) lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
}
