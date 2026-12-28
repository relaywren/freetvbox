#include "ui_internal.h"

#define DOT_SIZE ui_px(14)
#define DOT_GAP ui_px(12)
#define HINT_Y ui_px(40)
#define DOTS_Y ui_px(110)
#define PARAGRAPH_GAP ui_px(12)
#define DOTS_FADE_MS 300
#define PHONE_HINT_Y ui_px(220)
#define PHONE_HINT_WAIT_MS 20000
#define PHONE_HINT_CHECK_MS 1000
#define PHONE_HINT_FADE_MS 400
#define PHONE_HINT "Buttons not working?\nOpen {address} on your phone to pair it and use it as the remote"

static lv_obj_t *heading_label;
static lv_obj_t *prompt_label;
static lv_obj_t *hint_label;
static lv_obj_t *colour_line;
static lv_obj_t *cancel_label;
static lv_obj_t *key_hints;
static lv_obj_t *phone_hint;
static lv_timer_t *phone_hint_timer;
static uint32_t phone_hint_wait_from;
static lv_obj_t *dots[UI_KEY_COUNT];
static int cancel_seconds;
static enum ui_key cancel_key = UI_KEY_EXIT;
static int working_remote_pressed;
static int dots_visible;
static int first_press;

static void show_if(lv_obj_t *object, int shown);
static lv_obj_t *place_below(lv_obj_t *object, lv_obj_t *above, int shown);
static int fill_key_hints(int skippable);
static void fade_in_dots(void);
static void show_colour_line(lv_obj_t *overlay, uint32_t colour);
static void hide_dots(void);
static void set_dot_opacity(void *dot, int32_t opacity);
static void show_hint(enum ui_key key, int skippable);
static void show_cancel_line(enum ui_key key, int skippable);
static lv_obj_t *build_phone_hint(lv_obj_t *overlay);
static void restart_phone_hint(int wanted);
static void stop_phone_hint(void);
static void check_phone_hint(lv_timer_t *timer);

static const char *learning_hint(enum ui_key key, int skippable) {
  if (key == UI_KEY_TEXT) return "Text opens Search. Skip if the remote has no Text button.";
  if (skippable) return "These buttons often control the TV. Skip if the box gets no signal.";
  if (first_press) return "Press the button on your remote";
  return "Press each button once when its name appears";
}

lv_obj_t *ui_learning_create(lv_obj_t *screen) {
  lv_obj_t *overlay = lv_obj_create(screen);
  lv_obj_remove_style_all(overlay);
  lv_obj_set_size(overlay, SCREEN_WIDTH, SCREEN_HEIGHT);
  lv_obj_set_style_bg_color(overlay, lv_color_hex(COLOUR_BG), 0);
  lv_obj_set_style_bg_opa(overlay, LV_OPA_COVER, 0);
  lv_obj_remove_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);
  heading_label = ui_text(overlay, ui_fonts.title, COLOUR_TEXT_1, "");
  lv_obj_align(heading_label, LV_ALIGN_CENTER, 0, ui_px(-120));
  prompt_label = ui_text(overlay, ui_fonts.display, COLOUR_PRIMARY, "");
  lv_obj_align(prompt_label, LV_ALIGN_CENTER, 0, ui_px(-30));
  hint_label = ui_text(overlay, ui_fonts.body, COLOUR_TEXT_2, "");
  lv_obj_set_style_text_align(hint_label, LV_TEXT_ALIGN_CENTER, 0);
  cancel_label = ui_text(overlay, ui_fonts.body, COLOUR_TEXT_2, "");
  key_hints = ui_hint_bar(overlay, LV_SIZE_CONTENT, 0);
  phone_hint = build_phone_hint(overlay);
  for (int i = 0; i < UI_KEY_COUNT; i++) {
    dots[i] = lv_obj_create(overlay);
    lv_obj_remove_style_all(dots[i]);
    lv_obj_set_size(dots[i], DOT_SIZE, DOT_SIZE);
    lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dots[i], LV_OPA_COVER, 0);
    lv_obj_add_flag(dots[i], LV_OBJ_FLAG_HIDDEN);
  }
  lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);
  return overlay;
}

void ui_learning_show(lv_obj_t *overlay, enum ui_key key, int step, int steps,
  int skippable) {
  show_colour_line(overlay, 0);
  first_press = step == 0 && cancel_seconds == 0;
  lv_label_set_text(heading_label, cancel_seconds ? "Set up another remote" : "Set up your remote");
  lv_label_set_text_fmt(prompt_label, "Press %s", ui_key_name(key));
  show_hint(key, skippable);
  show_cancel_line(key, skippable);
  lv_obj_align(hint_label, LV_ALIGN_CENTER, 0, HINT_Y);
  lv_obj_update_layout(overlay);
  lv_obj_t *last = place_below(key_hints, hint_label, fill_key_hints(skippable));
  last = place_below(cancel_label, last, cancel_seconds != 0);
  const int shift = lv_obj_get_y(last) + lv_obj_get_height(last) - lv_obj_get_y(hint_label) -
    lv_obj_get_height(hint_label);
  const int width = steps * DOT_SIZE + (steps - 1) * DOT_GAP;
  const int dots_wanted = !first_press;
  const int dots_appear = dots_wanted && !dots_visible && cancel_seconds == 0;
  for (int i = 0; i < UI_KEY_COUNT; i++) {
    lv_anim_delete(dots[i], set_dot_opacity);
    if (i >= steps || !dots_wanted) {
      lv_obj_add_flag(dots[i], LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_remove_flag(dots[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_opa(dots[i], dots_appear ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(dots[i], lv_color_hex(i < step ? COLOUR_PRIMARY : COLOUR_SURFACE_3), 0);
    lv_obj_align(dots[i], LV_ALIGN_CENTER, -width / 2 + DOT_SIZE / 2 + i * (DOT_SIZE + DOT_GAP),
      DOTS_Y + shift);
  }
  if (dots_appear) fade_in_dots();
  dots_visible = dots_wanted;
  restart_phone_hint(!cancel_seconds);
  lv_obj_remove_flag(overlay, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(overlay);
}

void ui_learning_show_capture(lv_obj_t *overlay, int seconds, const char *problem,
  uint32_t colour_in_use) {
  lv_label_set_text(heading_label, "Add a button");
  lv_label_set_text(prompt_label, "Press a spare button");
  if (colour_in_use) problem = "";
  lv_label_set_text(hint_label, problem ? problem : "Use a button that does nothing on this box yet");
  lv_obj_set_style_text_font(hint_label, ui_fonts.body, 0);
  lv_obj_set_style_text_color(hint_label,
    lv_color_hex(problem ? COLOUR_WARNING : COLOUR_TEXT_2), 0);
  show_colour_line(overlay, colour_in_use);
  lv_label_set_text_fmt(cancel_label, "Wait %ds to cancel", seconds);
  lv_obj_clean(key_hints);
  ui_key_hint(key_hints, "Exit", "Cancel");
  lv_obj_align(hint_label, LV_ALIGN_CENTER, 0, HINT_Y);
  lv_obj_update_layout(overlay);
  place_below(cancel_label, place_below(key_hints, hint_label, 1), 1);
  hide_dots();
  stop_phone_hint();
  lv_obj_remove_flag(overlay, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(overlay);
}

static void show_colour_line(lv_obj_t *overlay, uint32_t colour) {
  if (colour_line) lv_obj_delete(colour_line);
  colour_line = NULL;
  if (!colour) return;
  colour_line = ui_colour_key_line(&(struct ui_colour_key_text){
    .parent = overlay, .font = ui_fonts.body, .text_colour = COLOUR_WARNING,
    .before = "That button already works as the", .key_colour = colour,
    .after = "button. Press a different button"});
  lv_obj_align(colour_line, LV_ALIGN_CENTER, 0, HINT_Y);
}

void ui_set_learning_cancel_seconds(int seconds) {
  cancel_seconds = seconds;
}

void ui_set_learning_cancel_key(enum ui_key key) {
  cancel_key = key;
}

void ui_set_learning_working_remote(int pressed) {
  working_remote_pressed = pressed;
}

static int fill_key_hints(int skippable) {
  lv_obj_clean(key_hints);
  if (skippable) ui_key_hint(key_hints, "OK", "Skip");
  if (cancel_seconds) ui_key_hint(key_hints, ui_key_name(cancel_key), "Cancel");
  return skippable || cancel_seconds;
}

static void style_hint(int emphasised);

static void show_hint(enum ui_key key, int skippable) {
  style_hint(working_remote_pressed);
  if (!working_remote_pressed) {
    lv_label_set_text(hint_label, learning_hint(key, skippable));
    return;
  }
  lv_label_set_text_fmt(hint_label,
    "The remote you pressed is already set up.\nPress %s on the other remote.", ui_key_name(key));
}

static void style_hint(int emphasised) {
  lv_obj_set_style_text_font(hint_label, emphasised ? ui_fonts.section : ui_fonts.body, 0);
  lv_obj_set_style_text_color(hint_label,
    lv_color_hex(emphasised ? COLOUR_TEXT_1 : COLOUR_TEXT_2), 0);
}

static void show_cancel_line(enum ui_key key, int skippable) {
  if (key == UI_KEY_TEXT) lv_label_set_text_fmt(cancel_label, "Wait %ds to skip", cancel_seconds);
  else if (skippable) lv_label_set_text_fmt(cancel_label, "Wait %ds to skip the volume buttons",
    cancel_seconds);
  else lv_label_set_text_fmt(cancel_label, "Wait %ds to cancel and keep your old buttons",
    cancel_seconds);
}

static lv_obj_t *build_phone_hint(lv_obj_t *overlay) {
  lv_obj_t *hint = ui_web_text_create(overlay, ui_fonts.body, COLOUR_TEXT_2,
    SCREEN_WIDTH - 2 * SCREEN_PAD);
  lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
  ui_web_text_set(hint, PHONE_HINT);
  lv_obj_align(hint, LV_ALIGN_CENTER, 0, PHONE_HINT_Y);
  lv_obj_add_flag(hint, LV_OBJ_FLAG_HIDDEN);
  return hint;
}

static void restart_phone_hint(int wanted) {
  stop_phone_hint();
  if (!wanted) return;
  phone_hint_wait_from = lv_tick_get();
  phone_hint_timer = lv_timer_create(check_phone_hint, PHONE_HINT_CHECK_MS, NULL);
}

static void stop_phone_hint(void) {
  if (phone_hint_timer) lv_timer_delete(phone_hint_timer);
  phone_hint_timer = NULL;
  lv_obj_add_flag(phone_hint, LV_OBJ_FLAG_HIDDEN);
}

static void check_phone_hint(lv_timer_t *timer) {
  (void)timer;
  if (!ui_learning_showing()) {
    stop_phone_hint();
    return;
  }
  const int wanted = lv_tick_elaps(phone_hint_wait_from) >= PHONE_HINT_WAIT_MS &&
    ui_web_app_address()[0];
  const int appears = wanted && lv_obj_has_flag(phone_hint, LV_OBJ_FLAG_HIDDEN);
  show_if(phone_hint, wanted);
  if (appears) lv_obj_fade_in(phone_hint, PHONE_HINT_FADE_MS, 0);
}

static void show_if(lv_obj_t *object, int shown) {
  if (shown) lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *place_below(lv_obj_t *object, lv_obj_t *above, int shown) {
  show_if(object, shown);
  if (!shown) return above;
  lv_obj_align_to(object, above, LV_ALIGN_OUT_BOTTOM_MID, 0, PARAGRAPH_GAP);
  lv_obj_update_layout(object);
  return object;
}

static void set_dot_opacity(void *dot, int32_t opacity) {
  lv_obj_set_style_opa(dot, (lv_opa_t)opacity, 0);
}

static void hide_dots(void) {
  for (int i = 0; i < UI_KEY_COUNT; i++) {
    lv_anim_delete(dots[i], set_dot_opacity);
    lv_obj_add_flag(dots[i], LV_OBJ_FLAG_HIDDEN);
  }
  dots_visible = 0;
}

static void fade_in_dots(void) {
  for (int i = 0; i < UI_KEY_COUNT; i++) {
    if (lv_obj_has_flag(dots[i], LV_OBJ_FLAG_HIDDEN)) continue;
    lv_anim_t animation;
    lv_anim_init(&animation);
    lv_anim_set_var(&animation, dots[i]);
    lv_anim_set_values(&animation, LV_OPA_TRANSP, LV_OPA_COVER);
    lv_anim_set_duration(&animation, DOTS_FADE_MS);
    lv_anim_set_path_cb(&animation, lv_anim_path_ease_in_out);
    lv_anim_set_exec_cb(&animation, set_dot_opacity);
    lv_anim_start(&animation);
  }
}
