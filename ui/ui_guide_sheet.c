#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_guide_internal.h"

#define CHOICE_LIMIT 4
#define PILL_HEIGHT ui_px(52)
#define PILL_GAP ui_px(12)
#define TITLE_MAX_HEIGHT ui_px(84)
#define DESCRIPTION_MAX_HEIGHT ui_px(150)
#define DOT_SIZE ui_px(12)
#define SYNOPSIS_LEAD ui_px(8)
#define LOGO_GAP ui_px(12)
#define BACKDROP_TEXT_TOP ui_px(196)
#define SHEET_PAD ui_px(4)
#define TEXT_INSET ui_px(32)
#define SCRIM_BOTTOM_PERCENT 60
#define SCRIM_BOTTOM_OPA LV_OPA_80
#define SCRIM_LEFT_PERCENT 55
#define SCRIM_LEFT_OPA LV_OPA_60
#define FADE_START 40
#define FADE_END 200
#define ACTIONS_CLEARANCE ui_px(16)
#define BACK_HINT_HEIGHT ui_px(26)
#define BACK_HINT_CLEARANCE (BACK_HINT_HEIGHT + ui_px(12))
#define AREA_COLOUR COLOUR_SURFACE_1
#define FALLBACK_CENTRE_Y ui_px(98)
#define FALLBACK_OPA 132
#define FALLBACK_NAME_OPA 220
#define PICTURE_WIDTH ui_px(UI_PICTURE_WIDTH)
#define PICTURE_HEIGHT ui_px(UI_PICTURE_HEIGHT)
#define LARGE_LOGO_WIDTH ui_px(UI_LOGO_LARGE_WIDTH)
#define LARGE_LOGO_HEIGHT ui_px(UI_LOGO_LARGE_HEIGHT)
#define SHEET_LOGO_WIDTH ui_px(UI_LOGO_SHEET_WIDTH)
#define SHEET_LOGO_HEIGHT ui_px(UI_LOGO_SHEET_HEIGHT)
#define INSTANT_PICTURE_MS 150

struct choice {
  enum ui_guide_choice value;
  const char *label;
};

static lv_obj_t *sheet;
static lv_obj_t *channel_line;
static lv_obj_t *title;
static lv_obj_t *when;
static lv_obj_t *when_line;
static lv_obj_t *when_chip;
static lv_obj_t *when_advice;
static lv_obj_t *episode;
static lv_obj_t *area;
static lv_obj_t *picture;
static lv_obj_t *fallback_logo;
static lv_obj_t *fallback_name;
static lv_obj_t *logo;
static lv_obj_t *status_row;
static lv_obj_t *status_dot;
static lv_obj_t *status_label;
static lv_obj_t *subtitle;
static lv_obj_t *description;
static lv_obj_t *actions;
static lv_obj_t *pills[CHOICE_LIMIT];
static lv_obj_t *back_hint;
static struct choice choices[CHOICE_LIMIT];
static char find_label[UI_TEXT];
static int choice_count;
static int chosen;
static uint32_t shown_event;
static int shown_channel;
static char shown_channel_name[UI_TEXT];
static uint32_t opened_at;
static uint32_t picture_event;
static int pictures_enabled;
static int layer_x;
static int layer_y;
static struct ui_programme_details details;
static lv_image_dsc_t picture_image;
static uint32_t *soft_picture;
static lv_image_dsc_t fallback_image;

static lv_obj_t *wrapped_text(const lv_font_t *font, uint32_t colour, int max_height);
static void build_status_row(void);
static void build_actions(void);
static void build_back_hint(void);
static void add_choice(enum ui_guide_choice value, const char *label);
static void collect_choices(const struct ui_guide_sheet_view *view);
static void set_optional_text(lv_obj_t *label, const char *text);
static const char *status_text(const struct ui_guide_sheet_view *view);
static int reminder_choice(enum ui_guide_choice choice);
static enum ui_guide_choice reminder_partner(enum ui_guide_choice choice);
static void style_pills(void);
static void build_backdrop(void);
static lv_obj_t *build_layer(lv_obj_t *object);
static void apply_imagery(int may_fade);
static void place_logo(void);
static void place_area(void);
static void place_picture(int shown, int may_fade);
static void soften_picture(const uint32_t *pixels);
static int ramp(int at, int from, int to, int low, int high);
static void place_layers(void);
static void fit_text_widths(void);
static void build_when_line(void);
static void show_rating(const struct ui_guide_sheet_view *view);
static void limit_line(lv_obj_t *label, int max_width);
static void place_fallback(int shown);
static void fade_picture_in(void);
static void stop_picture_fade(void);
static void set_picture_opa(void *object, int32_t opa);
static void fit_description(void);
static void show_object(lv_obj_t *object, int visible);

void ui_guide_sheet_create(lv_obj_t *parent) {
  sheet = lv_obj_create(parent);
  lv_obj_remove_style_all(sheet);
  lv_obj_set_size(sheet, CONTENT_WIDTH, CONTENT_HEIGHT);
  lv_obj_remove_flag(sheet, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_radius(sheet, CARD_RADIUS, 0);
  lv_obj_set_style_clip_corner(sheet, true, 0);
  lv_obj_set_flex_flow(sheet, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_all(sheet, SHEET_PAD, 0);
  lv_obj_set_style_pad_row(sheet, ui_px(10), 0);
  channel_line = ui_text(sheet, ui_fonts.meta, COLOUR_PRIMARY, "");
  title = wrapped_text(ui_fonts.title, COLOUR_TEXT_1, TITLE_MAX_HEIGHT);
  lv_obj_set_style_text_line_space(title, ui_px(4), 0);
  build_when_line();
  episode = ui_text(sheet, ui_fonts.body, COLOUR_TEXT_1, "");
  build_status_row();
  subtitle = wrapped_text(ui_fonts.body, COLOUR_TEXT_1, DESCRIPTION_MAX_HEIGHT / 2);
  lv_obj_set_style_margin_top(subtitle, SYNOPSIS_LEAD, 0);
  description = wrapped_text(ui_fonts.body, COLOUR_TEXT_2, DESCRIPTION_MAX_HEIGHT);
  build_actions();
  build_back_hint();
  build_backdrop();
  lv_obj_add_flag(sheet, LV_OBJ_FLAG_HIDDEN);
}

void ui_guide_sheet_show(const struct ui_guide_sheet_view *view, int keep_choice) {
  char channel[UI_TEXT * 2];
  snprintf(channel, sizeof channel, "%d  %s", view->channel_number, view->channel_name);
  lv_label_set_text(channel_line, channel);
  ui_set_wrapped_text(title, view->title);
  lv_label_set_text(when, view->when);
  show_rating(view);
  set_optional_text(status_label, status_text(view));
  if (status_text(view)[0]) lv_obj_remove_flag(status_row, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(status_row, LV_OBJ_FLAG_HIDDEN);
  const int reminder_only = view->reminder && !view->mark_state;
  const uint32_t dot_colour = reminder_only ? COLOUR_PRIMARY : COLOUR_RECORD;
  lv_obj_set_style_bg_color(status_dot, lv_color_hex(dot_colour), 0);
  show_object(status_dot, !view->aired && (view->mark_state || view->reminder));
  const int repeated = !strcmp(view->subtitle, view->description);
  set_optional_text(subtitle, view->subtitle);
  set_optional_text(description, repeated ? "" : view->description);
  const int leads = !view->subtitle[0];
  lv_obj_set_style_text_color(description, lv_color_hex(leads ? COLOUR_TEXT_1 : COLOUR_TEXT_2), 0);
  lv_obj_set_style_margin_top(description, leads ? SYNOPSIS_LEAD : 0, 0);
  const enum ui_guide_choice previous = keep_choice && chosen < choice_count
    ? choices[chosen].value : UI_GUIDE_CHOICE_NONE;
  collect_choices(view);
  chosen = 0;
  for (int i = 0; i < choice_count; i++) if (choices[i].value == previous) chosen = i;
  if (keep_choice && previous > UI_GUIDE_CHOICE_WATCH && choices[chosen].value != previous) {
    for (int i = 0; i < choice_count; i++) {
      const int swapped = reminder_choice(previous)
        ? choices[i].value == reminder_partner(previous)
        : choices[i].value == UI_GUIDE_CHOICE_CANCEL || choices[i].value == UI_GUIDE_CHOICE_RECORD;
      if (swapped) chosen = i;
    }
  }
  style_pills();
  const int same_event = view->event_id == shown_event &&
    !lv_obj_has_flag(sheet, LV_OBJ_FLAG_HIDDEN);
  if (!same_event) opened_at = lv_tick_get();
  shown_event = view->event_id;
  shown_channel = view->channel_number;
  snprintf(shown_channel_name, sizeof shown_channel_name, "%s", view->channel_name);
  lv_obj_remove_flag(sheet, LV_OBJ_FLAG_HIDDEN);
  apply_imagery(0);
}

void ui_guide_sheet_set_details(const struct ui_programme_details *fresh) {
  details = *fresh;
  if (details.picture) {
    soften_picture(details.picture);
  }
  if (details.fallback_logo) {
    ui_describe_argb(&fallback_image, details.fallback_logo, LARGE_LOGO_WIDTH,
      LARGE_LOGO_HEIGHT);
  }
  if (lv_obj_has_flag(sheet, LV_OBJ_FLAG_HIDDEN)) return;
  apply_imagery(lv_tick_elaps(opened_at) > INSTANT_PICTURE_MS);
}

void ui_guide_sheet_set_pictures_enabled(int enabled) {
  pictures_enabled = enabled != 0;
  if (sheet && !lv_obj_has_flag(sheet, LV_OBJ_FLAG_HIDDEN)) apply_imagery(0);
}

void ui_guide_sheet_hide(void) {
  lv_obj_add_flag(sheet, LV_OBJ_FLAG_HIDDEN);
  stop_picture_fade();
}

int ui_guide_sheet_description_top(void) {
  lv_area_t place;
  lv_obj_update_layout(description);
  lv_obj_get_coords(description, &place);
  return place.y1;
}

int ui_guide_sheet_picture_opa(void) {
  return lv_obj_get_style_opa(picture, 0);
}

enum ui_guide_choice ui_guide_sheet_handle_key(enum ui_key key) {
  if (key == UI_KEY_LEFT && chosen > 0) chosen--;
  if (key == UI_KEY_RIGHT && chosen + 1 < choice_count) chosen++;
  style_pills();
  if (key == UI_KEY_OK && chosen < choice_count) return choices[chosen].value;
  return UI_GUIDE_CHOICE_NONE;
}

int ui_guide_sheet_on_first_choice(void) {
  return chosen == 0;
}

void ui_guide_sheet_set_back_hint(const char *parent_name) {
  const int shown = parent_name != NULL;
  if (shown) ui_wayfinding_hints(back_hint, parent_name, 0);
  show_object(back_hint, shown);
  lv_obj_align(actions, LV_ALIGN_BOTTOM_LEFT, 0, shown ? -BACK_HINT_CLEARANCE : 0);
  if (!lv_obj_has_flag(sheet, LV_OBJ_FLAG_HIDDEN)) fit_description();
}

static lv_obj_t *wrapped_text(const lv_font_t *font, uint32_t colour, int max_height) {
  lv_obj_t *label = ui_text(sheet, font, colour, "");
  lv_obj_set_width(label, CONTENT_WIDTH - ui_px(8));
  lv_obj_set_style_max_height(label, max_height, 0);
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
  return label;
}

static void build_backdrop(void) {
  area = lv_obj_create(sheet);
  lv_obj_remove_style_all(area);
  build_layer(area);
  lv_obj_set_size(area, PICTURE_WIDTH, PICTURE_HEIGHT);
  lv_obj_set_style_bg_color(area, lv_color_hex(AREA_COLOUR), 0);
  lv_obj_set_style_bg_grad_color(area, lv_color_hex(AREA_COLOUR), 0);
  lv_obj_set_style_bg_grad_dir(area, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(area, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_main_opa(area, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_grad_opa(area, LV_OPA_TRANSP, 0);
  lv_obj_set_style_bg_main_stop(area, FADE_START, 0);
  lv_obj_set_style_bg_grad_stop(area, FADE_END, 0);
  picture = build_layer(lv_image_create(sheet));
  lv_obj_set_size(picture, PICTURE_WIDTH, PICTURE_HEIGHT);
  fallback_logo = build_layer(lv_image_create(sheet));
  lv_obj_set_size(fallback_logo, LARGE_LOGO_WIDTH, LARGE_LOGO_HEIGHT);
  lv_obj_set_pos(fallback_logo, (PICTURE_WIDTH - LARGE_LOGO_WIDTH) / 2,
    FALLBACK_CENTRE_Y - LARGE_LOGO_HEIGHT / 2);
  lv_obj_set_style_image_opa(fallback_logo, FALLBACK_OPA, 0);
  fallback_name = build_layer(ui_text(sheet, ui_fonts.display, COLOUR_TEXT_3, ""));
  lv_obj_set_width(fallback_name, PICTURE_WIDTH);
  lv_obj_set_style_opa(fallback_name, FALLBACK_NAME_OPA, 0);
  lv_obj_set_style_text_align(fallback_name, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(fallback_name, LV_LABEL_LONG_MODE_DOTS);
  logo = build_layer(lv_image_create(sheet));
  lv_obj_set_size(logo, SHEET_LOGO_WIDTH, SHEET_LOGO_HEIGHT);
  lv_obj_t *const layers[] = {fallback_name, fallback_logo, picture, area};
  for (size_t i = 0; i < sizeof layers / sizeof layers[0]; i++) lv_obj_move_to_index(layers[i], 0);
}

static void soften_picture(const uint32_t *pixels) {
  if (!soft_picture) {
    soft_picture = malloc(sizeof *soft_picture * (size_t)PICTURE_WIDTH * (size_t)PICTURE_HEIGHT);
  }
  if (!soft_picture) return;
  const int width = PICTURE_WIDTH;
  const int height = PICTURE_HEIGHT;
  const int left_end = width * SCRIM_LEFT_PERCENT / 100;
  const int bottom_start = height * (100 - SCRIM_BOTTOM_PERCENT) / 100;
  for (int y = 0; y < height; y++) {
    const uint32_t alpha = (uint32_t)ramp(y, height * FADE_START / 255, height * FADE_END / 255,
      LV_OPA_COVER, LV_OPA_TRANSP);
    const int below = LV_OPA_COVER - ramp(y, bottom_start, height, 0, SCRIM_BOTTOM_OPA);
    for (int x = 0; x < width; x++) {
      const int beside = LV_OPA_COVER - ramp(x, 0, left_end, SCRIM_LEFT_OPA, 0);
      const uint32_t light = (uint32_t)(below * beside) / LV_OPA_COVER;
      const uint32_t pixel = pixels[y * width + x];
      const uint32_t red_blue = ((pixel & 0xff00ff) * light >> 8) & 0xff00ff;
      const uint32_t green = ((pixel & 0x00ff00) * light >> 8) & 0x00ff00;
      soft_picture[y * width + x] = alpha << 24 | red_blue | green;
    }
  }
  ui_describe_argb(&picture_image, soft_picture, width, height);
}

static int ramp(int at, int from, int to, int low, int high) {
  if (at <= from) return low;
  if (at >= to) return high;
  return low + (high - low) * (at - from) / (to - from);
}

static lv_obj_t *build_layer(lv_obj_t *object) {
  lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(object, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_set_pos(object, 0, 0);
  show_object(object, 0);
  return object;
}

static void apply_imagery(int may_fade) {
  const int current = details.event_id && details.event_id == shown_event;
  const int has_picture = pictures_enabled && current && details.picture && soft_picture;
  const int finished_without = pictures_enabled && current && details.finished && !details.picture;
  set_optional_text(episode, pictures_enabled && current ? details.episode : "");
  if (pictures_enabled) show_object(episode, 1);
  place_area();
  place_picture(has_picture, may_fade);
  place_fallback(finished_without);
  place_logo();
  fit_description();
}

static void place_area(void) {
  const int inset = pictures_enabled ? TEXT_INSET : 0;
  lv_obj_set_style_pad_hor(sheet, SHEET_PAD + inset, 0);
  layer_x = -SHEET_PAD - inset;
  layer_y = -SHEET_PAD;
  place_layers();
  fit_text_widths();
  show_object(area, pictures_enabled);
  lv_obj_set_style_margin_top(channel_line, pictures_enabled ? BACKDROP_TEXT_TOP : 0, 0);
}

static void place_layers(void) {
  lv_obj_set_pos(area, layer_x, layer_y);
  lv_obj_set_pos(picture, layer_x, layer_y);
  lv_obj_set_x(fallback_logo, layer_x + (PICTURE_WIDTH - LARGE_LOGO_WIDTH) / 2);
  lv_obj_set_x(fallback_name, layer_x);
}

static void build_when_line(void) {
  when_line = lv_obj_create(sheet);
  lv_obj_remove_style_all(when_line);
  lv_obj_set_size(when_line, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(when_line, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(when_line, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
    LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(when_line, ui_px(12), 0);
  lv_obj_remove_flag(when_line, LV_OBJ_FLAG_SCROLLABLE);
  when = ui_text(when_line, ui_fonts.body, COLOUR_TEXT_2, "");
  when_chip = ui_rating_chip_create(when_line, 0);
  when_advice = ui_text(when_line, ui_fonts.body, COLOUR_TEXT_2, "");
}

static void show_rating(const struct ui_guide_sheet_view *view) {
  ui_rating_chip_set(when_chip, view->rating);
  char advice[UI_LONG_TEXT];
  ui_advice_describe(view->rating ? view->advice : 0, advice, sizeof advice);
  lv_label_set_text(when_advice, advice);
  show_object(when_advice, advice[0] != 0);
}

static void fit_text_widths(void) {
  const int width = CONTENT_WIDTH - 2 * lv_obj_get_style_pad_left(sheet, LV_PART_MAIN);
  lv_obj_set_width(title, width);
  lv_obj_set_width(subtitle, width);
  lv_obj_set_width(description, width);
  limit_line(channel_line, width);
  limit_line(when, width);
  limit_line(episode, width);
}

static void limit_line(lv_obj_t *label, int max_width) {
  lv_obj_set_style_max_width(label, max_width, 0);
  lv_obj_set_style_max_height(label, lv_font_get_line_height(lv_obj_get_style_text_font(label, 0)), 0);
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
}

static void place_picture(int shown, int may_fade) {
  const int newly_shown = shown && picture_event != shown_event;
  show_object(picture, shown);
  if (!shown) {
    stop_picture_fade();
    picture_event = 0;
  }
  if (!shown) return;
  if (lv_image_get_src(picture) != &picture_image) lv_image_set_src(picture, &picture_image);
  lv_obj_invalidate(picture);
  picture_event = shown_event;
  if (newly_shown) stop_picture_fade();
  if (newly_shown && may_fade) fade_picture_in();
}

static void stop_picture_fade(void) {
  lv_anim_delete(NULL, set_picture_opa);
  set_picture_opa(NULL, LV_OPA_COVER);
}

static void place_fallback(int shown) {
  const int has_logo = shown && details.fallback_logo;
  show_object(fallback_logo, has_logo);
  show_object(fallback_name, shown && !has_logo);
  if (has_logo) {
    if (lv_image_get_src(fallback_logo) != &fallback_image) {
      lv_image_set_src(fallback_logo, &fallback_image);
    }
    lv_obj_invalidate(fallback_logo);
    return;
  }
  if (!shown) return;
  lv_label_set_text(fallback_name, shown_channel_name);
  const int height = lv_font_get_line_height(ui_fonts.display);
  lv_obj_set_height(fallback_name, height);
  lv_obj_set_pos(fallback_name, layer_x, FALLBACK_CENTRE_Y - height / 2);
}

static void fade_picture_in(void) {
  set_picture_opa(NULL, LV_OPA_TRANSP);
  lv_anim_t animation;
  lv_anim_init(&animation);
  lv_anim_set_var(&animation, NULL);
  lv_anim_set_values(&animation, LV_OPA_TRANSP, LV_OPA_COVER);
  lv_anim_set_duration(&animation, UI_PICTURE_FADE_MS);
  lv_anim_set_path_cb(&animation, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&animation, set_picture_opa);
  lv_anim_start(&animation);
}

static void set_picture_opa(void *unused, int32_t opa) {
  (void)unused;
  const int covered = !lv_obj_has_flag(picture, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_opa(picture, (lv_opa_t)opa, 0);
  lv_obj_set_style_opa(area, (lv_opa_t)(covered ? LV_OPA_COVER - opa : LV_OPA_COVER), 0);
}

static void place_logo(void) {
  const lv_image_dsc_t *image = ui_logo_of(shown_channel, UI_LOGO_SHEET);
  show_object(logo, image != NULL);
  lv_obj_set_style_margin_left(channel_line, image ? SHEET_LOGO_WIDTH + LOGO_GAP : 0, 0);
  if (!image) return;
  if (lv_image_get_src(logo) != image) lv_image_set_src(logo, image);
  lv_obj_update_layout(sheet);
  lv_obj_align_to(logo, channel_line, LV_ALIGN_OUT_LEFT_MID, -LOGO_GAP, 0);
}

static void fit_description(void) {
  lv_obj_set_style_max_height(description, DESCRIPTION_MAX_HEIGHT, 0);
  lv_obj_update_layout(sheet);
  const int room = lv_obj_get_y(actions) - ACTIONS_CLEARANCE - lv_obj_get_y(description);
  const int line = lv_font_get_line_height(ui_fonts.body);
  const int lines = room > 0 ? room / line : 0;
  if (lines * line >= DESCRIPTION_MAX_HEIGHT) return;
  lv_obj_set_style_max_height(description, lines * line, 0);
}

static void show_object(lv_obj_t *object, int visible) {
  if (visible) lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
}

static void build_status_row(void) {
  status_row = lv_obj_create(sheet);
  lv_obj_remove_style_all(status_row);
  lv_obj_set_size(status_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(status_row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(status_row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
    LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(status_row, ui_px(10), 0);
  lv_obj_remove_flag(status_row, LV_OBJ_FLAG_SCROLLABLE);
  status_dot = lv_obj_create(status_row);
  lv_obj_remove_style_all(status_dot);
  lv_obj_set_size(status_dot, DOT_SIZE, DOT_SIZE);
  lv_obj_set_style_radius(status_dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(status_dot, lv_color_hex(COLOUR_RECORD), 0);
  lv_obj_set_style_bg_opa(status_dot, LV_OPA_COVER, 0);
  status_label = ui_text(status_row, ui_fonts.body, COLOUR_TEXT_1, "");
}

static void build_actions(void) {
  actions = lv_obj_create(sheet);
  lv_obj_remove_style_all(actions);
  lv_obj_add_flag(actions, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_set_size(actions, CONTENT_WIDTH, PILL_HEIGHT + ui_px(8));
  lv_obj_align(actions, LV_ALIGN_BOTTOM_LEFT, 0, 0);
  lv_obj_set_flex_flow(actions, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(actions, PILL_GAP, 0);
  lv_obj_set_style_pad_all(actions, ui_px(4), 0);
  lv_obj_remove_flag(actions, LV_OBJ_FLAG_SCROLLABLE);
  for (int i = 0; i < CHOICE_LIMIT; i++) {
    lv_obj_t *pill = lv_obj_create(actions);
    lv_obj_remove_style_all(pill);
    lv_obj_set_size(pill, LV_SIZE_CONTENT, PILL_HEIGHT);
    lv_obj_set_style_pad_hor(pill, ui_px(28), 0);
    lv_obj_set_style_radius(pill, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
    lv_obj_remove_flag(pill, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *label = ui_text(pill, ui_fonts.section, COLOUR_TEXT_1, "");
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);
    pills[i] = pill;
  }
}

static void build_back_hint(void) {
  back_hint = ui_hint_bar(sheet, CONTENT_WIDTH, 0);
  lv_obj_add_flag(back_hint, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_align(back_hint, LV_ALIGN_BOTTOM_LEFT, ui_px(4), SHEET_PAD);
  show_object(back_hint, 0);
}

static void add_choice(enum ui_guide_choice value, const char *label) {
  if (choice_count == CHOICE_LIMIT) return;
  choices[choice_count].value = value;
  choices[choice_count].label = label;
  choice_count++;
}

static void collect_choices(const struct ui_guide_sheet_view *view) {
  choice_count = 0;
  if (view->aired && view->catch_up) {
    snprintf(find_label, sizeof find_label, "Find on %s", view->catch_up);
    add_choice(UI_GUIDE_CHOICE_FIND, find_label);
  }
  if (view->aired) return;
  if (view->start_over) add_choice(UI_GUIDE_CHOICE_START_OVER, "Start over");
  if (view->on_now) add_choice(UI_GUIDE_CHOICE_WATCH, "Watch");
  const int recording = view->mark_state == UI_GUIDE_RECORDING;
  if (view->mark_state) {
    add_choice(UI_GUIDE_CHOICE_CANCEL, recording ? "End recording" : "Cancel recording");
  }
  if (view->mark_state && view->series_mark) {
    add_choice(UI_GUIDE_CHOICE_CANCEL_SERIES, "Cancel series");
  }
  if (!view->mark_state) add_choice(UI_GUIDE_CHOICE_RECORD, "Record");
  if (!view->mark_state && !view->is_one_off) {
    add_choice(UI_GUIDE_CHOICE_RECORD_SERIES, "Record series");
  }
  if (view->on_now) return;
  if (view->reminder) add_choice(UI_GUIDE_CHOICE_CANCEL_REMINDER, "Cancel reminder");
  else add_choice(UI_GUIDE_CHOICE_REMIND, "Remind me");
}

static int reminder_choice(enum ui_guide_choice choice) {
  return choice == UI_GUIDE_CHOICE_REMIND || choice == UI_GUIDE_CHOICE_CANCEL_REMINDER;
}

static enum ui_guide_choice reminder_partner(enum ui_guide_choice choice) {
  return choice == UI_GUIDE_CHOICE_REMIND
    ? UI_GUIDE_CHOICE_CANCEL_REMINDER
    : UI_GUIDE_CHOICE_REMIND;
}

static void set_optional_text(lv_obj_t *label, const char *text) {
  ui_set_wrapped_text(label, text);
  if (text[0]) lv_obj_remove_flag(label, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
}

static const char *status_text(const struct ui_guide_sheet_view *view) {
  if (view->aired) return "Already aired";
  if (view->mark_state == UI_GUIDE_RECORDING) return "Recording now";
  if (view->mark_state && view->series_mark) return "Series recording scheduled";
  if (view->mark_state) return "Recording scheduled";
  if (view->reminder) return "Reminder set";
  return view->start_over_note;
}

static void style_pills(void) {
  for (int i = 0; i < CHOICE_LIMIT; i++) {
    lv_obj_t *pill = pills[i];
    if (i >= choice_count) {
      lv_obj_add_flag(pill, LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_remove_flag(pill, LV_OBJ_FLAG_HIDDEN);
    const int focus = i == chosen;
    lv_obj_set_style_bg_color(pill, lv_color_hex(focus ? COLOUR_PRIMARY : COLOUR_SURFACE_2), 0);
    lv_obj_t *label = lv_obj_get_child(pill, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(focus ? COLOUR_ON_PRIMARY : COLOUR_TEXT_1), 0);
    lv_label_set_text(label, choices[i].label);
  }
}
