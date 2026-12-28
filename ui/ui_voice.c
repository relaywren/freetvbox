#include <stdio.h>
#include <string.h>
#include "ui_internal.h"

#define PILL_WIDTH ui_px(640)
#define LISTENING_WIDTH ui_px(404)
#define LET_GO_WIDTH ui_px(470)
#define LET_GO_AFTER_MS 2500
#define PILL_HEIGHT ui_px(104)
#define PILL_BOTTOM ui_px(40)
#define PILL_INSET ui_px(24)
#define PILL_END_GAP ui_px(40)
#define BADGE_SIZE ui_px(56)
#define TEXT_X (BADGE_SIZE + ui_px(24))
#define PERCENT_WIDTH ui_px(64)
#define CONFIRM_WIDTH ui_px(740)
#define PLACE_CONFIRM_WIDTH ui_px(620)
#define CONFIRM_PAD ui_px(32)
#define CONFIRM_WIDEST (SCREEN_WIDTH - 2 * SCREEN_PAD)
#define BUTTON_HEIGHT ui_px(56)
#define BUTTON_GAP ui_px(16)
#define RESULTS_ROW_HEIGHT ui_px(68)
#define RESULTS_ROW_GAP ui_px(8)
#define RESULTS_TOP ui_px(60)
#define RESULTS_X ui_px(130)
#ifndef RESULTS_TITLE_OFFSET
#define RESULTS_TITLE_OFFSET ui_px(29)
#endif
#ifndef RESULTS_MIC_HEIGHT
#define RESULTS_MIC_HEIGHT ui_px(17)
#endif
#ifndef RESULTS_MIC_NUDGE
#define RESULTS_MIC_NUDGE ui_px(0)
#endif
#define RESULTS_MIC_GAP ui_px(6)
#define WORKING_WIDTH (BADGE_SIZE + 2 * PILL_INSET)
#define PILL_SHRINK_MS 260
#define RESULTS_WIDTH (SCREEN_WIDTH - 2 * RESULTS_X)
#define RESULTS_GROUP_GAP ui_px(16)
#define RESULTS_HEADING_HEIGHT ui_px(40)
#define RESULTS_LIST_TOP (RESULTS_TOP + RESULTS_TITLE_OFFSET + ui_px(76))
#define RESULTS_LIST_HEIGHT (SCREEN_HEIGHT - ui_px(86) - RESULTS_LIST_TOP)
#define RESULTS_ROW_STEP (RESULTS_ROW_HEIGHT + RESULTS_ROW_GAP)
#define RESULTS_ROW_PAD ui_px(20)
#define RESULT_HIDE_MS 3500
#define WAITING_HIDE_MS 20000
#define CONFIRM_CHOICES 3
#define PLACE_CHOICES 2

enum mode { MODE_NONE, MODE_PILL, MODE_CONFIRM, MODE_RESULTS };
enum confirm_choice { CONFIRM_RECORD, CONFIRM_SERIES, CONFIRM_CANCEL };
enum place_choice { PLACE_OPEN, PLACE_CANCEL };

struct place_name {
  const char *title;
  const char *path;
};

static const struct place_name place_names[UI_PLACE_COUNT] = {
  [UI_PLACE_LIVE_TV] = {"Live TV", ""},
  [UI_PLACE_RADIO] = {"Radio", ""},
  [UI_PLACE_RADIO_SCREEN] = {"Radio screen", "Settings › Channels › Radio"},
  [UI_PLACE_GUIDE] = {"Guide", ""},
  [UI_PLACE_GUIDE_TONIGHT] = {"Tonight", "Guide"},
  [UI_PLACE_RECORDINGS] = {"Recordings", ""},
  [UI_PLACE_SCHEDULED] = {"Scheduled", "Recordings"},
  [UI_PLACE_STATUS] = {"Status", "Settings › System"},
  [UI_PLACE_SETTINGS] = {"Settings", ""},
  [UI_PLACE_HELP] = {"Help", ""},
  [UI_PLACE_NETWORK] = {"Network", "Settings"},
  [UI_PLACE_WIFI] = {"Wi-Fi", "Settings › Network"},
  [UI_PLACE_IP_ADDRESS] = {"IP address", "Settings › Network"},
  [UI_PLACE_NETWORK_SYMBOL] = {"Always show network symbol", "Settings › Network"},
  [UI_PLACE_POWER_AND_REMOTE] = {"Power and remote", "Settings"},
  [UI_PLACE_POWER] = {"Power", "Settings › Power and remote"},
  [UI_PLACE_TV_POWER] = {"TV power", "Settings › Power and remote › Power"},
  [UI_PLACE_REMOTE_SETUP] = {"Use another remote", "Settings › Power and remote"},
  [UI_PLACE_TV_REMOTE] = {"Use the TV remote", "Settings › Power and remote"},
  [UI_PLACE_BLUETOOTH] = {"Fetch Bluetooth remote", "Settings › Power and remote"},
  [UI_PLACE_REMOTE_BUTTONS] = {"Remote buttons", "Settings › Power and remote"},
  [UI_PLACE_VOICE_SEARCH] = {"Voice search", "Settings › Power and remote"},
  [UI_PLACE_CHANNELS] = {"Channels", "Settings"},
  [UI_PLACE_PICTURE_AND_SOUND] = {"Picture and sound", "Settings"},
  [UI_PLACE_LOGOS] = {"Logos and pictures", "Settings › Channels"},
  [UI_PLACE_SUBTITLES] = {"Subtitles and audio", "Settings › Picture and sound"},
  [UI_PLACE_SUBTITLE_STYLE] = {"Subtitle style", "Settings › Picture and sound"},
  [UI_PLACE_SYSTEM] = {"System", "Settings"},
  [UI_PLACE_ABOUT] = {"About", "Settings › System"},
  [UI_PLACE_UPDATES] = {"Updates", "Settings › System"},
  [UI_PLACE_CLOCK] = {"Clock", "Settings › System"},
  [UI_PLACE_RESOLUTION] = {"Resolution", "Settings › Picture and sound › Picture"},
  [UI_PLACE_DEVELOPER] = {"Developer", "Settings › System"},
  [UI_PLACE_SSH_ACCESS] = {"SSH access", "Settings › System › Developer"},
  [UI_PLACE_MCP_SERVER] = {"MCP server", "Settings › System › Developer"},
  [UI_PLACE_HTTP_API] = {"HTTP API", "Settings › System › Developer"},
  [UI_PLACE_WEB_APP] = {"Web app", "Settings › Network"},
  [UI_PLACE_FAVOURITES] = {"Favourite channels", "Settings › Channels"},
  [UI_PLACE_FAVOURITE_STATIONS] = {"Favourite radio stations", "Settings › Channels › Radio"},
  [UI_PLACE_RADIO_GUIDE] = {"Guide", "Radio"},
  [UI_PLACE_SHOWN_STATIONS] = {"Shown in Radio", "Settings › Channels › Radio"},
  [UI_PLACE_SHOWN_CHANNELS] = {"Shown in Live TV and Guide", "Settings › Channels"},
  [UI_PLACE_HD_AND_SD] = {"HD and SD", "Settings › Channels"},
  [UI_PLACE_SHARING] = {"Share with other devices",
    "Settings › Recordings › Share recordings and live TV"},
  [UI_PLACE_SCREENSAVER] = {"Screensaver", "Settings › Picture and sound"},
  [UI_PLACE_SCREENSAVER_START] = {"Start after", "Settings › Picture and sound › Screensaver"},
  [UI_PLACE_SCREENSAVER_PREVIEW] = {"Preview screensaver", "Settings › Picture and sound"},
  [UI_PLACE_CORNER_GOALS] = {"Corner goals", "Settings › Picture and sound › Screensaver"},
  [UI_PLACE_SLEEP_TIMER] = {"Sleep timer", "Settings › Power and remote › Power"},
  [UI_PLACE_STANDBY_WITH_TV] = {"Standby with the TV", "Settings › Power and remote › Power"},
  [UI_PLACE_STANDBY_AFTER] = {"Standby after no use", "Settings › Power and remote › Power"},
  [UI_PLACE_RECORDING_SETTINGS] = {"Recordings", "Settings"},
  [UI_PLACE_AD_BREAKS] = {"Ad break detection", "Settings › Recordings › Playback"},
  [UI_PLACE_GAMES_MENU] = {"Show games in the menu", "Settings › Games"},
  [UI_PLACE_GAMES_SETTINGS] = {"Games", "Settings"},
  [UI_PLACE_KIDS] = {"Kids", ""},
  [UI_PLACE_KIDS_SETTINGS] = {"Kids", "Settings"},
  [UI_PLACE_GAMES] = {"Games", ""},
  [UI_PLACE_SNAKE] = {"Snake", "Games"},
  [UI_PLACE_TENNIS] = {"Tennis", "Games"},
  [UI_PLACE_BRICKS] = {"Bricks", "Games"},
  [UI_PLACE_RUNNER] = {"Runner", "Games"},
  [UI_PLACE_GOLF] = {"Mini golf", "Games"},
  [UI_PLACE_RACER] = {"Racer", "Games"},
  [UI_PLACE_SIGNAL] = {"Signal", "Settings › System › Status"},
  [UI_PLACE_DISK_SPACE] = {"Disk space", "Settings › System › Status"},
  [UI_PLACE_DISK_HEALTH] = {"Disk health", "Settings › System › Status"},
  [UI_PLACE_TEMPERATURE] = {"Temperature", "Settings › System › Status"},
  [UI_PLACE_GUIDE_STATUS] = {"Guide", "Settings › System › Status"},
  [UI_PLACE_TV_STATUS] = {"TV", "Settings › System › Status"},
  [UI_PLACE_BOX] = {"Box", "Settings › System › Status"},
  [UI_PLACE_NETWORK_STATUS] = {"Network", "Settings › System › Status"},
  [UI_PLACE_EXTRA_TIME] = {"Extra recording time", "Settings › Recordings"},
  [UI_PLACE_KEEP_EPISODES] = {"Episodes to keep", "Settings › Recordings"},
  [UI_PLACE_RECORD_WHEN_SHOWN] = {UI_WATCHLIST_NAME, "Recordings › Scheduled"},
  [UI_PLACE_PLAY_GAME] = {"Play a game", "Settings › Games"},
  [UI_PLACE_YOUR_GAMES] = {"Your games", "Settings › Games"},
  [UI_PLACE_ADD_GAMES] = {"Add your own games", "Settings › Games"},
  [UI_PLACE_GAME_PAD] = {"Game pad", "Settings › Games"},
  [UI_PLACE_GAMES_FREE_PLAY] = {"Allow free play", "Settings › Games"},
  [UI_PLACE_MENU_SOUNDS] = {"Play menu sounds", "Settings › Picture and sound"},
  [UI_PLACE_SURROUND_SOUND] = {"Surround sound", "Settings › Picture and sound › Sound"},
  [UI_PLACE_WATCH_CHANNELS] = {UI_WATCHLIST_NAME " channels", "Settings › Recordings"},
  [UI_PLACE_RESTART] = {"Restart and reset", "Settings › System"},
  [UI_PLACE_UPDATE_GUIDE] = {"Update guide", "Settings › Channels"},
  [UI_PLACE_GAME_PICTURE_SIZE] = {"Picture size", "Settings › Games"},
  [UI_PLACE_GAME_BACKDROP] = {"Show background effects", "Settings › Games"},
  [UI_PLACE_MENU_TITLE] = {"Menu title", "Settings › Picture and sound"},
  [UI_PLACE_MENU_TITLE_FADE] = {"Fade to grey", "Settings › Picture and sound › Menu title"},
  [UI_PLACE_RADIO_SETTINGS] = {"Radio", "Settings › Channels"},
  [UI_PLACE_PICTURE] = {"Picture", "Settings › Picture and sound"},
  [UI_PLACE_SOUND] = {"Sound", "Settings › Picture and sound"},
  [UI_PLACE_RECORDING_SPACE] = {"Disk space", "Settings › Recordings"},
  [UI_PLACE_PLAYBACK] = {"Playback", "Settings › Recordings"},
  [UI_PLACE_SKIP_LENGTH] = {"Skip length", "Settings › Recordings › Playback"},
  [UI_PLACE_LIVE_PAUSE] = {"Pause and rewind live TV", "Settings › Recordings › Playback"},
};

static lv_obj_t *layer;
static lv_timer_t *hide_timer;
static enum mode mode;
static struct ui_voice_handlers handlers;
static struct ui_voice_view shown_view;
static int shrink_on_render;
static uint32_t listening_since;
static char confirm_title[UI_LONG_TEXT];
static char confirm_when[UI_LONG_TEXT];
static uint32_t confirm_event;
static int confirm_is_one_off;
static enum ui_place confirm_place;
static int confirm_focus;
static char results_heard[UI_TEXT];
static struct ui_voice_result results[UI_VOICE_RESULT_LIMIT];
static int result_count;
enum result_group {
  RESULT_GROUP_MENU,
  RESULT_GROUP_LIVE,
  RESULT_GROUP_GUIDE,
  RESULT_GROUP_RECORDINGS,
  RESULT_GROUP_SCHEDULED,
  RESULT_GROUP_GAMES,
  RESULT_GROUP_SETTINGS,
  RESULT_GROUPS,
};

static const char *const result_group_names[RESULT_GROUPS] = {
  "Menu", "Live TV", "Guide", "Recordings", "Scheduled", "Games", "Settings",
};
static lv_obj_t *results_list;
static int results_scroll_y;
static int results_scroll_target_y;
static int results_focus;

struct result_frame {
  lv_obj_t *list;
  const struct ui_voice_result *items;
  int count;
  int focus;
  int x;
  int width;
};

static struct result_frame frame;

static int voice_in_field;
static const char not_paired_title[] = "Pair the remote to use voice search";
static const char not_connected_title[] = "Hold the mic button again";
static const char no_bluetooth_title[] = "Voice search isn't available on this box";
static const char offer_action[] = "Open Fetch Bluetooth remote";
static int offer_has_no_place(void);
static int width_around(const char *title);
static void render_pill(void);
static int show_in_field(const struct ui_voice_view *view);
static int text_field_active(void);
static void render_confirm(void);
static void render_results(void);
static void open_results(void);
static void draw_results_mic(lv_obj_t *page, int label_y, int label_height);
static void shrink_pill(lv_obj_t *box);
static void answer_confirm(void);
static int confirm_choices(void);
static void confirm_labels(const char **labels);
static int place_starts_game(enum ui_place place);
static int confirm_width(const char *heading);
static void open_result(void);
static void open_recording_result(const struct ui_voice_result *result);
static void open_place_result(const struct ui_voice_result *result);
static void hide_later(int ms);
static void hide_now(lv_timer_t *timer);
static void clear(void);
static lv_obj_t *pill(void);
static lv_obj_t *badge(lv_obj_t *parent, int lit);
static void draw_mic(lv_obj_t *parent, uint32_t colour);
static lv_obj_t *line_text(lv_obj_t *parent, const lv_font_t *font, uint32_t colour,
  const char *text, int y);
static int pill_width(enum ui_voice_state state);
static int listening_long(void);
static int text_width(void);
static lv_obj_t *level_bar(lv_obj_t *parent, int percent, int width, int y);
static lv_obj_t *button(lv_obj_t *parent, const char *label, int focused);
static void move_results_focus(int step);
static void page_results(int direction);
static int page_frame(int step);
static int frame_row_top(int index);
static void remember_results_scroll(void);
static lv_obj_t *build_results_list(lv_obj_t *page);
static void fill_results_list(int *focus_top, int *focus_bottom);
static void use_voice_frame(void);
static void fill_frame(int *focus_top, int *focus_bottom);
static int window_height(int first, int last);
static int starts_group(int index);
static int results_paged(void);
static enum result_group group_of(int index);
static lv_obj_t *result_row(lv_obj_t *page, const struct ui_voice_result *result, int focused,
  int y);
static const char *open_verb(const struct ui_voice_result *result);
static void render_no_results(lv_obj_t *page, int y);

static int show_in_field(const struct ui_voice_view *view) {
  if (view->state == UI_VOICE_LISTENING) {
    ui_help_hide();
    voice_in_field = text_field_active();
    if (voice_in_field && mode == MODE_PILL) ui_voice_hide();
  }
  if (!voice_in_field) return 0;
  if (view->state == UI_VOICE_LISTENING || view->state == UI_VOICE_WORKING) {
    const int listening = view->state == UI_VOICE_LISTENING;
    ui_keyboard_voice(listening ? UI_KEYBOARD_VOICE_LISTENING : UI_KEYBOARD_VOICE_WORKING,
      view->level);
    return 1;
  }
  if (view->state == UI_VOICE_HIDDEN) {
    ui_keyboard_voice(UI_KEYBOARD_VOICE_OFF, 0);
    return 1;
  }
  voice_in_field = 0;
  if (view->state == UI_VOICE_NO_SPEECH) {
    ui_keyboard_voice_note("No words heard. Hold the mic and speak again");
    return 1;
  }
  ui_keyboard_voice(UI_KEYBOARD_VOICE_OFF, 0);
  return 0;
}

static int offer_has_no_place(void) {
  return ui_settings_on_bluetooth() || ui_uninstall_showing();
}

static int text_field_active(void) {
  struct ui_text_field field;
  ui_text_field_current(&field);
  return field.active;
}

void ui_set_voice_handlers(const struct ui_voice_handlers *fresh) {
  handlers = *fresh;
}

void ui_voice_show(const struct ui_voice_view *view) {
  if (view->state != UI_VOICE_HIDDEN) ui_screensaver_stop();
  if (view->state == UI_VOICE_NOT_PAIRED && offer_has_no_place()) return;
  if (view->state == UI_VOICE_NOT_PAIRED && text_field_active()) {
    ui_keyboard_voice_note("Pair the remote in Settings to use the mic");
    return;
  }
  if (show_in_field(view)) return;
  if (mode == MODE_CONFIRM || mode == MODE_RESULTS) {
    if (view->state != UI_VOICE_LISTENING) return;
  }
  if (view->state == UI_VOICE_LISTENING || view->state == UI_VOICE_NOT_PAIRED) ui_help_hide();
  const int was_listening = mode == MODE_PILL && shown_view.state == UI_VOICE_LISTENING;
  shrink_on_render = was_listening && view->state == UI_VOICE_WORKING;
  if (view->state == UI_VOICE_LISTENING && !was_listening) listening_since = lv_tick_get();
  shown_view = *view;
  mode = view->state == UI_VOICE_HIDDEN ? MODE_NONE : MODE_PILL;
  render_pill();
  const int waiting = view->state == UI_VOICE_LISTENING || view->state == UI_VOICE_WORKING ||
    view->state == UI_VOICE_HEARD;
  if (mode == MODE_PILL) hide_later(waiting ? WAITING_HIDE_MS : RESULT_HIDE_MS);
}

void ui_voice_set_level(int level) {
  if (voice_in_field) {
    ui_keyboard_voice(UI_KEYBOARD_VOICE_LISTENING, level);
    return;
  }
  if (mode != MODE_PILL || shown_view.state != UI_VOICE_LISTENING) return;
  shown_view.level = level;
  render_pill();
}

void ui_voice_confirm_record(const char *title, const char *when, uint32_t event_id) {
  snprintf(confirm_title, sizeof confirm_title, "%s", title);
  snprintf(confirm_when, sizeof confirm_when, "%s", when);
  confirm_event = event_id;
  confirm_is_one_off = ui_guide_is_one_off(event_id);
  confirm_place = UI_PLACE_NONE;
  confirm_focus = CONFIRM_RECORD;
  mode = MODE_CONFIRM;
  hide_later(0);
  render_confirm();
}

void ui_place_name(enum ui_place place, const char **title, const char **path) {
  const int named = place > UI_PLACE_NONE && place < UI_PLACE_COUNT && place_names[place].title;
  *title = named ? place_names[place].title : "";
  *path = named ? place_names[place].path : "";
}

void ui_voice_confirm_place(enum ui_place place, const char *note) {
  if (place <= UI_PLACE_NONE || place >= UI_PLACE_COUNT) return;
  const struct place_name *name = &place_names[place];
  ui_screensaver_stop();
  snprintf(confirm_title, sizeof confirm_title, "Did you mean %s?", name->title);
  const char *detail = note && *note ? note : name->path;
  snprintf(confirm_when, sizeof confirm_when, "%s", detail);
  confirm_event = 0;
  confirm_place = place;
  confirm_focus = PLACE_OPEN;
  mode = MODE_CONFIRM;
  hide_later(0);
  render_confirm();
}

void ui_voice_show_results(const char *heard, const struct ui_voice_result *found, int count) {
  snprintf(results_heard, sizeof results_heard, "%s", heard);
  result_count = count < UI_VOICE_RESULT_LIMIT ? count : UI_VOICE_RESULT_LIMIT;
  ui_voice_keep_results(results, found, result_count);
  results_focus = 0;
  clear();
  results_scroll_y = 0;
  results_scroll_target_y = 0;
  mode = MODE_RESULTS;
  hide_later(0);
  open_results();
}

void ui_voice_open_winner(const char *heard, const struct ui_voice_result *found, int count,
  int winner) {
  ui_voice_show_results(heard, found, count);
  results_focus = winner < result_count ? winner : 0;
  open_result();
}

void ui_voice_show_help(void) {
  ui_help_show(UI_HELP_VOICE, 0);
}

void ui_voice_reopen_results(void) {
  mode = MODE_RESULTS;
  hide_later(0);
  open_results();
}

int ui_voice_busy(void) {
  return mode == MODE_PILL || mode == MODE_CONFIRM;
}

int ui_voice_showing_results(void) {
  return mode == MODE_RESULTS;
}

void ui_voice_hide(void) {
  hide_later(0);
  mode = MODE_NONE;
  clear();
}

int ui_voice_take_offer(enum ui_key key) {
  if (key != UI_KEY_OK || mode != MODE_PILL || shown_view.state != UI_VOICE_NOT_PAIRED) return 0;
  ui_open_place(UI_PLACE_BLUETOOTH);
  return 1;
}

int ui_voice_handle_key(enum ui_key key) {
  if (mode == MODE_NONE) return 0;
  if (mode == MODE_PILL) {
    if (key != UI_KEY_BACK && key != UI_KEY_EXIT) {
      ui_voice_hide();
      return 0;
    }
    ui_voice_hide();
    return 1;
  }
  if (key == UI_KEY_BACK || key == UI_KEY_EXIT) {
    ui_voice_hide();
    return 1;
  }
  if (mode == MODE_CONFIRM) {
    if (key == UI_KEY_LEFT && confirm_focus > 0) confirm_focus--;
    if (key == UI_KEY_RIGHT && confirm_focus < confirm_choices() - 1) confirm_focus++;
    if (key == UI_KEY_OK) answer_confirm();
    else render_confirm();
    return 1;
  }
  if (key == UI_KEY_UP) move_results_focus(-1);
  if (key == UI_KEY_DOWN) move_results_focus(1);
  if (ui_page_step(key)) page_results(ui_page_step(key));
  if (key == UI_KEY_OK && !result_count) {
    ui_voice_hide();
    return 1;
  }
  const int opens_page = result_count && ui_voice_result_opens_page(&results[results_focus]);
  if (key == UI_KEY_OK || (key == UI_KEY_RIGHT && opens_page)) open_result();
  else render_results();
  return 1;
}

static void render_pill(void) {
  clear();
  const struct ui_voice_view *view = &shown_view;
  if (view->state == UI_VOICE_HIDDEN) return;
  lv_obj_t *box = pill();
  const int lit = view->state == UI_VOICE_LISTENING;
  lv_obj_t *circle = badge(box, lit);
  char quoted[UI_LONG_TEXT];
  snprintf(quoted, sizeof quoted, "\xe2\x80\x9c%s\xe2\x80\x9d", view->heard);
  switch (view->state) {
    case UI_VOICE_LISTENING:
      draw_mic(circle, COLOUR_ON_PRIMARY);
      line_text(box, ui_fonts.title, COLOUR_TEXT_1, listening_long() ? "Let go when done" :
        "Speak now", -4);
      level_bar(box, view->level, text_width(), 46);
      return;
    case UI_VOICE_WORKING: {
      lv_obj_t *spinner = ui_spinner(circle);
      lv_obj_center(spinner);
      ui_spinner_show(spinner, 1);
      if (shrink_on_render) shrink_pill(box);
      shrink_on_render = 0;
      return;
    }
    case UI_VOICE_HEARD:
      draw_mic(circle, COLOUR_TEXT_2);
      line_text(box, ui_fonts.title, COLOUR_TEXT_1, quoted, 12);
      return;
    case UI_VOICE_DONE:
      draw_mic(circle, COLOUR_TEXT_2);
      line_text(box, ui_fonts.meta, COLOUR_TEXT_2, quoted, -2);
      line_text(box, ui_fonts.title, COLOUR_TEXT_1, view->detail, 26);
      return;
    case UI_VOICE_NO_SPEECH:
      draw_mic(circle, COLOUR_TEXT_2);
      line_text(box, ui_fonts.title, COLOUR_TEXT_1, "No speech", -2);
      line_text(box, ui_fonts.body, COLOUR_TEXT_2, "Hold the mic button, speak, then let go", 34);
      return;
    case UI_VOICE_NO_MATCH: {
      draw_mic(circle, COLOUR_TEXT_2);
      char title[UI_LONG_TEXT];
      snprintf(title, sizeof title, "No match for %s", quoted);
      line_text(box, ui_fonts.title, COLOUR_TEXT_1, title, -2);
      line_text(box, ui_fonts.body, COLOUR_TEXT_2, "Hold the mic button and say a channel or show",
        34);
      return;
    }
    case UI_VOICE_DOWNLOADING: {
      draw_mic(circle, COLOUR_TEXT_2);
      line_text(box, ui_fonts.title, COLOUR_TEXT_1, "Setting up voice search", -4);
      level_bar(box, view->level, text_width() - PERCENT_WIDTH, 46);
      char percent[16];
      snprintf(percent, sizeof percent, "%d%%", view->level);
      lv_obj_t *value = ui_text(box, ui_fonts.body, COLOUR_TEXT_2, percent);
      lv_obj_set_width(value, PERCENT_WIDTH - ui_px(12));
      lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_RIGHT, 0);
      lv_obj_set_pos(value, TEXT_X + text_width() - PERCENT_WIDTH + ui_px(12), ui_px(34));
      return;
    }
    case UI_VOICE_PROBLEM:
      draw_mic(circle, COLOUR_TEXT_2);
      line_text(box, ui_fonts.title, COLOUR_TEXT_1, view->heard, -2);
      line_text(box, ui_fonts.body, COLOUR_TEXT_2, view->detail, 34);
      return;
    case UI_VOICE_NOT_PAIRED: {
      draw_mic(circle, COLOUR_TEXT_2);
      line_text(box, ui_fonts.title, COLOUR_TEXT_1, not_paired_title, -2);
      lv_obj_t *chip = ui_inline_chip(box, "OK");
      lv_obj_set_pos(chip, TEXT_X, ui_px(36));
      lv_obj_t *action = ui_text(box, ui_fonts.body, COLOUR_TEXT_2, offer_action);
      lv_obj_align_to(action, chip, LV_ALIGN_OUT_RIGHT_MID, ui_px(8), 0);
      return;
    }
    case UI_VOICE_NOT_CONNECTED:
      draw_mic(circle, COLOUR_TEXT_2);
      line_text(box, ui_fonts.title, COLOUR_TEXT_1, not_connected_title, -2);
      line_text(box, ui_fonts.body, COLOUR_TEXT_2, "The remote wasn't connected yet", 34);
      return;
    case UI_VOICE_NO_BLUETOOTH:
      draw_mic(circle, COLOUR_TEXT_2);
      line_text(box, ui_fonts.title, COLOUR_TEXT_1, no_bluetooth_title, 12);
      return;
    case UI_VOICE_HIDDEN:
      return;
  }
}

static void render_confirm(void) {
  clear();
  lv_obj_t *dim = lv_obj_create(layer);
  lv_obj_remove_style_all(dim);
  lv_obj_set_size(dim, SCREEN_WIDTH, SCREEN_HEIGHT);
  lv_obj_set_style_bg_color(dim, lv_color_hex(COLOUR_BG), 0);
  lv_obj_set_style_bg_opa(dim, MODAL_TINT_OPA, 0);
  char question[UI_LONG_TEXT + 16];
  if (confirm_place == UI_PLACE_NONE) {
    snprintf(question, sizeof question, "Record %s?", confirm_title);
  }
  else snprintf(question, sizeof question, "%s", confirm_title);
  const int width = confirm_width(question);
  lv_obj_t *box = ui_card(layer, width, LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(box, CONFIRM_PAD, 0);
  lv_obj_set_style_bg_color(box, lv_color_hex(COLOUR_SURFACE_2), 0);
  lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(box, ui_px(12), 0);
  lv_obj_center(box);
  lv_obj_t *heading = ui_text(box, ui_fonts.title, COLOUR_TEXT_1, question);
  lv_obj_set_size(heading, width - 2 * CONFIRM_PAD, lv_font_get_line_height(ui_fonts.title));
  lv_label_set_long_mode(heading, LV_LABEL_LONG_DOT);
  lv_obj_t *detail = ui_text(box, ui_fonts.body, COLOUR_TEXT_2, confirm_when);
  lv_obj_set_style_pad_bottom(detail, ui_px(12), 0);
  lv_obj_t *row = lv_obj_create(box);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, width - 2 * CONFIRM_PAD, BUTTON_HEIGHT);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(row, BUTTON_GAP, 0);
  const char *labels[CONFIRM_CHOICES];
  confirm_labels(labels);
  for (int i = 0; i < confirm_choices(); i++) button(row, labels[i], i == confirm_focus);
}

static int confirm_width(const char *heading) {
  lv_point_t size;
  lv_text_get_size(&size, heading, ui_fonts.title, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  const int wanted = size.x + 2 * CONFIRM_PAD + ui_px(4);
  const int narrowest = confirm_place == UI_PLACE_NONE ? CONFIRM_WIDTH : PLACE_CONFIRM_WIDTH;
  if (wanted < narrowest) return narrowest;
  return wanted < CONFIRM_WIDEST ? wanted : CONFIRM_WIDEST;
}

static int confirm_choices(void) {
  if (confirm_place != UI_PLACE_NONE) return PLACE_CHOICES;
  return confirm_is_one_off ? CONFIRM_CHOICES - 1 : CONFIRM_CHOICES;
}

static void confirm_labels(const char **labels) {
  if (confirm_place == UI_PLACE_NONE) {
    labels[CONFIRM_RECORD] = "Record";
    labels[CONFIRM_SERIES] = confirm_is_one_off ? "Cancel" : "Record series";
    labels[CONFIRM_CANCEL] = "Cancel";
    return;
  }
  labels[PLACE_OPEN] = place_starts_game(confirm_place) ? "Play" : "Open";
  labels[PLACE_CANCEL] = "Cancel";
}

static int place_starts_game(enum ui_place place) {
  return place == UI_PLACE_SNAKE || place == UI_PLACE_TENNIS || place == UI_PLACE_BRICKS ||
    place == UI_PLACE_RUNNER || place == UI_PLACE_GOLF || place == UI_PLACE_RACER;
}

static void open_results(void) {
  ui_scroll_hint_adopt(NULL);
  render_results();
  ui_scroll_hint_view();
}

static void render_results(void) {
  const int keeps_hint = ui_scroll_hinted(results_list);
  clear();
  lv_obj_t *page = lv_obj_create(layer);
  lv_obj_remove_style_all(page);
  lv_obj_set_size(page, SCREEN_WIDTH, SCREEN_HEIGHT);
  lv_obj_set_style_bg_color(page, lv_color_hex(COLOUR_BG), 0);
  lv_obj_set_style_bg_opa(page, LV_OPA_COVER, 0);
  lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *label = ui_text(page, ui_fonts.meta, COLOUR_PRIMARY, "Voice search");
  lv_obj_set_pos(label, RESULTS_X + RESULTS_MIC_HEIGHT + RESULTS_MIC_GAP, RESULTS_TOP);
  draw_results_mic(page, RESULTS_TOP, lv_font_get_line_height(ui_fonts.meta));
  char quoted[UI_LONG_TEXT];
  snprintf(quoted, sizeof quoted, "\xe2\x80\x9c%s\xe2\x80\x9d", results_heard);
  lv_obj_t *title = ui_text(page, ui_fonts.display, COLOUR_TEXT_1, quoted);
  lv_obj_set_width(title, RESULTS_WIDTH);
  lv_obj_set_height(title, lv_font_get_line_height(ui_fonts.display));
  lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
  lv_obj_set_pos(title, RESULTS_X, RESULTS_TOP + RESULTS_TITLE_OFFSET);
  lv_obj_t *bar = ui_hint_bar(page, RESULTS_WIDTH, SCREEN_HEIGHT - ui_px(70));
  lv_obj_set_x(bar, RESULTS_X);
  if (!result_count) {
    render_no_results(page, RESULTS_LIST_TOP);
    ui_key_hint(bar, "Back", "Close");
    return;
  }
  results_list = build_results_list(page);
  if (keeps_hint) ui_scroll_hint_adopt(results_list);
  int focus_top = 0;
  int focus_bottom = 0;
  fill_results_list(&focus_top, &focus_bottom);
  lv_obj_update_layout(results_list);
  lv_obj_scroll_to_y(results_list, results_scroll_y, LV_ANIM_OFF);
  ui_scroll_to_y(results_list, results_scroll_target_y);
  ui_scroll_span_into_view(results_list, focus_top, focus_bottom);
  ui_key_hint(bar, "OK", open_verb(&results[results_focus]));
  if (results_paged()) ui_page_hint(bar, 1, 0);
  ui_key_hint(bar, "Back", "Close");
}

static void remember_results_scroll(void) {
  lv_point_t end;
  lv_obj_get_scroll_end(results_list, &end);
  results_scroll_y = lv_obj_get_scroll_y(results_list);
  results_scroll_target_y = end.y;
}

static lv_obj_t *build_results_list(lv_obj_t *page) {
  lv_obj_t *list = lv_obj_create(page);
  lv_obj_remove_style_all(list);
  lv_obj_set_pos(list, 0, RESULTS_LIST_TOP);
  lv_obj_set_size(list, SCREEN_WIDTH, RESULTS_LIST_HEIGHT);
  lv_obj_set_style_pad_right(list, RESULTS_X, 0);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
  lv_obj_remove_flag(list, LV_OBJ_FLAG_SCROLL_ELASTIC | LV_OBJ_FLAG_SCROLL_MOMENTUM);
  return list;
}

static void fill_results_list(int *focus_top, int *focus_bottom) {
  use_voice_frame();
  fill_frame(focus_top, focus_bottom);
}

void ui_voice_fill_list(const struct ui_voice_list *list, int *focus_top, int *focus_bottom) {
  frame = (struct result_frame){list->list, list->results, list->count, list->focus, list->x,
    list->width};
  fill_frame(focus_top, focus_bottom);
  use_voice_frame();
}

static void use_voice_frame(void) {
  frame = (struct result_frame){results_list, results, result_count, results_focus, RESULTS_X,
    RESULTS_WIDTH};
}

static void fill_frame(int *focus_top, int *focus_bottom) {
  int y = 0;
  for (int index = 0; index < frame.count; index++) {
    if (index > 0 && starts_group(index)) y += RESULTS_GROUP_GAP;
    const int block_top = y;
    if (starts_group(index)) {
      lv_obj_t *heading = ui_text(frame.list, ui_fonts.section, COLOUR_TEXT_2,
        result_group_names[group_of(index)]);
      lv_obj_set_pos(heading, frame.x, y);
      y += RESULTS_HEADING_HEIGHT;
    }
    result_row(frame.list, &frame.items[index], index == frame.focus, y);
    if (index == frame.focus) {
      *focus_top = block_top;
      *focus_bottom = y + RESULTS_ROW_HEIGHT;
    }
    y += RESULTS_ROW_STEP;
  }
}

const char *ui_voice_open_verb(const struct ui_voice_result *result) {
  return open_verb(result);
}

static const char *open_verb(const struct ui_voice_result *result) {
  if (result->kind == UI_VOICE_RESULT_GAME) return "Play";
  if (result->kind != UI_VOICE_RESULT_PROGRAMME) return "Open";
  if (result->live_channel > 0) return "Watch";
  return result->recording >= 0 ? "Play" : "Open";
}

static void render_no_results(lv_obj_t *page, int y) {
  lv_obj_t *message = ui_text(page, ui_fonts.title, COLOUR_TEXT_1,
    "No matches");
  lv_obj_set_pos(message, RESULTS_X, y);
  lv_obj_t *lead = ui_text(page, ui_fonts.body, COLOUR_TEXT_2, "Hold the mic button and try:");
  lv_obj_set_pos(lead, RESULTS_X, y + ui_px(64));
  static const char *const examples[] = {
    "\xe2\x80\x9c" "ABC" "\xe2\x80\x9d or \xe2\x80\x9c" "channel seven" "\xe2\x80\x9d",
    "\xe2\x80\x9c" "Bluey" "\xe2\x80\x9d or \xe2\x80\x9c" "record MasterChef" "\xe2\x80\x9d",
    "\xe2\x80\x9c" "Settings" "\xe2\x80\x9d, \xe2\x80\x9c" "Wi-Fi" "\xe2\x80\x9d or "
      "\xe2\x80\x9c" "disk space" "\xe2\x80\x9d",
  };
  for (size_t i = 0; i < sizeof examples / sizeof *examples; i++) {
    lv_obj_t *line = ui_text(page, ui_fonts.section, COLOUR_TEXT_1, examples[i]);
    lv_obj_set_pos(line, RESULTS_X + RESULTS_ROW_PAD, y + ui_px(108 + (int)i * 44));
  }
}

static void answer_confirm(void) {
  const int choice = confirm_focus;
  const uint32_t event_id = confirm_event;
  const enum ui_place place = confirm_place;
  ui_voice_hide();
  if (place != UI_PLACE_NONE) {
    if (choice == PLACE_OPEN) ui_open_place(place);
    return;
  }
  if (choice == confirm_choices() - 1 || !handlers.record) return;
  handlers.record(event_id, choice == CONFIRM_SERIES);
}

static void open_result(void) {
  const struct ui_voice_result chosen = results[results_focus];
  ui_voice_hide();
  ui_voice_open_result(&chosen, ui_voice_reopen_results);
}

int ui_voice_result_opens_page(const struct ui_voice_result *result) {
  if (result->kind == UI_VOICE_RESULT_PROGRAMME) {
    return result->live_channel <= 0 && result->recording < 0;
  }
  return result->kind != UI_VOICE_RESULT_GAME || result->place != UI_PLACE_NONE;
}

void ui_voice_open_result(const struct ui_voice_result *result, void (*reopen)(void)) {
  if (result->kind != UI_VOICE_RESULT_PROGRAMME) {
    open_place_result(result);
    return;
  }
  if (result->live_channel > 0) {
    ui_watch_channel(result->live_channel);
    return;
  }
  if (result->recording >= 0) {
    open_recording_result(result);
    return;
  }
  if (ui_open_programme(result->event_id)) ui_guide_close_to_results(reopen);
}

void ui_voice_keep_results(struct ui_voice_result *kept, const struct ui_voice_result *found,
  int count) {
  for (int i = 0; i < count; i++) {
    kept[i] = found[i];
    if (kept[i].kind == UI_VOICE_RESULT_PROGRAMME) ui_recordings_name_result(&kept[i]);
  }
}

static void open_recording_result(const struct ui_voice_result *result) {
  const int index = ui_recordings_index_of_result(result);
  if (index < 0) ui_show_refusal("That recording is no longer in Recordings");
  else ui_recordings_open_recording(index);
}

static void open_place_result(const struct ui_voice_result *result) {
  if (result->kind == UI_VOICE_RESULT_RECORDING_FOLDER) {
    ui_recordings_open_folder(result->target);
    return;
  }
  if (result->kind == UI_VOICE_RESULT_SCHEDULED) {
    ui_open_place(UI_PLACE_SCHEDULED);
    ui_scheduled_select(result->target);
    return;
  }
  if (result->kind == UI_VOICE_RESULT_GAME && result->place == UI_PLACE_NONE) {
    ui_games_play_path(result->target);
    return;
  }
  ui_open_place(result->place);
}

static void hide_later(int ms) {
  if (hide_timer) {
    lv_timer_delete(hide_timer);
    hide_timer = NULL;
  }
  if (ms <= 0) return;
  hide_timer = lv_timer_create(hide_now, (uint32_t)ms, NULL);
  lv_timer_set_repeat_count(hide_timer, 1);
}

static void hide_now(lv_timer_t *timer) {
  (void)timer;
  hide_timer = NULL;
  if (mode != MODE_PILL) return;
  mode = MODE_NONE;
  clear();
}

static void move_results_focus(int step) {
  results_focus = ui_step_row(results_focus, result_count, step);
}

static void page_results(int direction) {
  use_voice_frame();
  results_focus = page_frame(direction);
}

int ui_voice_page_list(const struct ui_voice_list *list, int step) {
  frame = (struct result_frame){list->list, list->results, list->count, list->focus, list->x,
    list->width};
  const int focus = page_frame(step);
  use_voice_frame();
  return focus;
}

static int page_frame(int step) {
  const struct ui_scroll_rows rows = {.container = frame.list, .count = frame.count,
    .row_height = RESULTS_ROW_HEIGHT, .top_of = frame_row_top};
  return ui_scroll_page(&rows, frame.focus, step);
}

static int frame_row_top(int index) {
  int y = 0;
  for (int at = 0; at <= index; at++) {
    if (at > 0 && starts_group(at)) y += RESULTS_GROUP_GAP;
    if (starts_group(at)) y += RESULTS_HEADING_HEIGHT;
    if (at < index) y += RESULTS_ROW_STEP;
  }
  return y;
}

static int window_height(int first, int last) {
  int height = RESULTS_HEADING_HEIGHT + RESULTS_ROW_HEIGHT;
  for (int index = first + 1; index <= last; index++) {
    height += RESULTS_ROW_STEP;
    if (starts_group(index)) height += RESULTS_GROUP_GAP + RESULTS_HEADING_HEIGHT;
  }
  return height;
}

static int starts_group(int index) {
  return index == 0 || group_of(index) != group_of(index - 1);
}

static int results_paged(void) {
  use_voice_frame();
  return result_count > 0 && window_height(0, result_count - 1) > RESULTS_LIST_HEIGHT;
}

static enum result_group group_of(int index) {
  const struct ui_voice_result *result = &frame.items[index];
  if (result->kind == UI_VOICE_RESULT_RECORDING_FOLDER) return RESULT_GROUP_RECORDINGS;
  if (result->kind == UI_VOICE_RESULT_SCHEDULED) return RESULT_GROUP_SCHEDULED;
  if (result->kind == UI_VOICE_RESULT_GAME) return RESULT_GROUP_GAMES;
  if (result->kind == UI_VOICE_RESULT_SETTING) return RESULT_GROUP_SETTINGS;
  if (result->kind == UI_VOICE_RESULT_MENU) return RESULT_GROUP_MENU;
  if (result->live_channel > 0) return RESULT_GROUP_LIVE;
  return result->recording >= 0 ? RESULT_GROUP_RECORDINGS : RESULT_GROUP_GUIDE;
}

static lv_obj_t *result_row(lv_obj_t *page, const struct ui_voice_result *result, int focused,
  int y) {
  lv_obj_t *row = lv_obj_create(page);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, frame.width, RESULTS_ROW_HEIGHT);
  lv_obj_set_pos(row, frame.x, y);
  lv_obj_set_style_radius(row, ROW_RADIUS, 0);
  lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
  lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *name = ui_text(row, ui_fonts.section, COLOUR_TEXT_1, result->title);
  lv_obj_set_width(name, frame.width - 2 * RESULTS_ROW_PAD);
  lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
  lv_obj_set_pos(name, RESULTS_ROW_PAD, ui_px(8));
  lv_obj_t *detail = ui_text(row, ui_fonts.meta, COLOUR_TEXT_2, result->detail);
  lv_obj_set_width(detail, frame.width - 2 * RESULTS_ROW_PAD);
  lv_label_set_long_mode(detail, LV_LABEL_LONG_DOT);
  lv_obj_set_pos(detail, RESULTS_ROW_PAD, ui_px(38));
  ui_style_row(row, focused);
  return row;
}

static void clear(void) {
  if (!layer) {
    layer = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(layer);
    lv_obj_set_size(layer, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_remove_flag(layer, LV_OBJ_FLAG_SCROLLABLE);
  }
  if (results_list) remember_results_scroll();
  results_list = NULL;
  lv_obj_clean(layer);
}

int ui_voice_pill_area(lv_area_t *area) {
  return layer && lv_obj_get_child_count(layer) && ui_object_area(lv_obj_get_child(layer, 0), area);
}

static lv_obj_t *pill(void) {
  lv_obj_t *box = ui_card(layer, pill_width(shown_view.state), PILL_HEIGHT);
  lv_obj_set_style_radius(box, PILL_HEIGHT / 2, 0);
  lv_obj_set_style_pad_left(box, PILL_INSET, 0);
  lv_obj_align(box, LV_ALIGN_BOTTOM_MID, ui_pip_span_shift(1), -PILL_BOTTOM);
  return box;
}

static lv_obj_t *badge(lv_obj_t *parent, int lit) {
  lv_obj_t *circle = lv_obj_create(parent);
  lv_obj_remove_style_all(circle);
  lv_obj_set_size(circle, BADGE_SIZE, BADGE_SIZE);
  lv_obj_set_style_radius(circle, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(circle, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(circle, lv_color_hex(lit ? COLOUR_PRIMARY : COLOUR_SURFACE_3), 0);
  lv_obj_align(circle, LV_ALIGN_LEFT_MID, 0, 0);
  lv_obj_remove_flag(circle, LV_OBJ_FLAG_SCROLLABLE);
  return circle;
}

#define MIC_GLYPH_HEIGHT 32
#define MIC_STROKE_MIN ui_px(2)

static int mic_scaled(int value, int height) {
  const int scaled = (value * height + MIC_GLYPH_HEIGHT / 2) / MIC_GLYPH_HEIGHT;
  return scaled > 0 ? scaled : 1;
}

static int mic_stroke(int value, int height) {
  const int scaled = mic_scaled(value, height);
  return height < ui_px(MIC_GLYPH_HEIGHT) && scaled < MIC_STROKE_MIN ? MIC_STROKE_MIN : scaled;
}

static void draw_mic_sized(lv_obj_t *parent, uint32_t colour, int height) {
  lv_obj_t *capsule = lv_obj_create(parent);
  lv_obj_remove_style_all(capsule);
  lv_obj_set_size(capsule, mic_scaled(12, height), mic_scaled(20, height));
  lv_obj_set_style_radius(capsule, mic_scaled(6, height), 0);
  lv_obj_set_style_bg_opa(capsule, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(capsule, lv_color_hex(colour), 0);
  lv_obj_align(capsule, LV_ALIGN_CENTER, 0, -mic_scaled(6, height));
  lv_obj_t *cup = lv_arc_create(parent);
  lv_obj_remove_style_all(cup);
  lv_obj_set_size(cup, mic_scaled(22, height), mic_scaled(22, height));
  lv_arc_set_bg_angles(cup, 0, 180);
  lv_obj_set_style_arc_width(cup, mic_stroke(3, height), LV_PART_MAIN);
  lv_obj_set_style_arc_color(cup, lv_color_hex(colour), LV_PART_MAIN);
  lv_obj_set_style_arc_opa(cup, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(cup, 1, LV_PART_MAIN);
  lv_obj_set_style_opa(cup, LV_OPA_TRANSP, LV_PART_INDICATOR);
  lv_obj_set_style_opa(cup, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_align(cup, LV_ALIGN_CENTER, 0, -mic_scaled(4, height));
  lv_obj_t *stem = lv_obj_create(parent);
  lv_obj_remove_style_all(stem);
  lv_obj_set_size(stem, mic_stroke(3, height), mic_scaled(6, height));
  lv_obj_set_style_bg_opa(stem, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(stem, lv_color_hex(colour), 0);
  lv_obj_align(stem, LV_ALIGN_CENTER, 0, mic_scaled(10, height));
  lv_obj_t *base = lv_obj_create(parent);
  lv_obj_remove_style_all(base);
  lv_obj_set_size(base, mic_scaled(12, height), mic_stroke(3, height));
  lv_obj_set_style_radius(base, mic_scaled(2, height), 0);
  lv_obj_set_style_bg_opa(base, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(base, lv_color_hex(colour), 0);
  lv_obj_align(base, LV_ALIGN_CENTER, 0, mic_scaled(14, height));
}

static void draw_mic(lv_obj_t *parent, uint32_t colour) {
  draw_mic_sized(parent, colour, ui_px(MIC_GLYPH_HEIGHT));
}

lv_obj_t *ui_mic_badge(lv_obj_t *parent) {
  lv_obj_t *circle = badge(parent, 0);
  draw_mic(circle, COLOUR_TEXT_1);
  return circle;
}

static void draw_results_mic(lv_obj_t *page, int label_y, int label_height) {
  lv_obj_t *holder = lv_obj_create(page);
  lv_obj_remove_style_all(holder);
  lv_obj_set_size(holder, RESULTS_MIC_HEIGHT, RESULTS_MIC_HEIGHT);
  lv_obj_set_pos(holder, RESULTS_X, label_y + (label_height - RESULTS_MIC_HEIGHT) / 2
    + RESULTS_MIC_NUDGE);
  lv_obj_remove_flag(holder, LV_OBJ_FLAG_SCROLLABLE);
  draw_mic_sized(holder, COLOUR_PRIMARY, RESULTS_MIC_HEIGHT);
}

static void set_pill_width(void *box, int32_t width) {
  lv_obj_set_width(box, width);
}

static void shrink_pill(lv_obj_t *box) {
  lv_anim_t animation;
  lv_anim_init(&animation);
  lv_anim_set_var(&animation, box);
  lv_anim_set_exec_cb(&animation, set_pill_width);
  lv_anim_set_values(&animation, LISTENING_WIDTH, WORKING_WIDTH);
  lv_anim_set_duration(&animation, PILL_SHRINK_MS);
  lv_anim_set_path_cb(&animation, lv_anim_path_ease_out);
  lv_anim_start(&animation);
}

static int pill_width(enum ui_voice_state state) {
  if (state == UI_VOICE_LISTENING) return listening_long() ? LET_GO_WIDTH : LISTENING_WIDTH;
  if (state == UI_VOICE_NOT_PAIRED) return width_around(not_paired_title);
  if (state == UI_VOICE_NOT_CONNECTED) return width_around(not_connected_title);
  if (state == UI_VOICE_NO_BLUETOOTH) return width_around(no_bluetooth_title);
  return state == UI_VOICE_WORKING ? WORKING_WIDTH : PILL_WIDTH;
}

static int width_around(const char *title) {
  lv_point_t size;
  lv_text_get_size(&size, title, ui_fonts.title, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  return PILL_INSET + TEXT_X + size.x + ui_px(4) + PILL_END_GAP;
}

static int listening_long(void) {
  return lv_tick_elaps(listening_since) >= LET_GO_AFTER_MS;
}

static int text_width(void) {
  return pill_width(shown_view.state) - PILL_INSET - TEXT_X - PILL_END_GAP;
}

static lv_obj_t *line_text(lv_obj_t *parent, const lv_font_t *font, uint32_t colour,
  const char *text, int y) {
  lv_obj_t *label = ui_text(parent, font, colour, text);
  lv_obj_set_size(label, text_width(), lv_font_get_line_height(font));
  lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
  lv_obj_set_pos(label, TEXT_X, ui_px(y));
  return label;
}

static lv_obj_t *level_bar(lv_obj_t *parent, int percent, int width, int y) {
  lv_obj_t *bar = lv_bar_create(parent);
  lv_obj_set_size(bar, width, ui_px(8));
  lv_obj_set_pos(bar, TEXT_X, ui_px(y));
  lv_bar_set_range(bar, 0, 100);
  lv_bar_set_value(bar, percent, LV_ANIM_OFF);
  lv_obj_set_style_bg_color(bar, lv_color_hex(COLOUR_SURFACE_3), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(bar, lv_color_hex(COLOUR_PRIMARY), LV_PART_INDICATOR);
  lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  return bar;
}

static lv_obj_t *button(lv_obj_t *parent, const char *label, int focused) {
  lv_obj_t *box = lv_obj_create(parent);
  lv_obj_remove_style_all(box);
  lv_obj_set_height(box, BUTTON_HEIGHT);
  lv_obj_set_flex_grow(box, 1);
  lv_obj_set_style_radius(box, ROW_RADIUS, 0);
  lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(box, lv_color_hex(focused ? COLOUR_PRIMARY : COLOUR_SURFACE_3), 0);
  lv_obj_t *text = ui_text(box, ui_fonts.section, focused ? COLOUR_ON_PRIMARY : COLOUR_TEXT_1,
    label);
  lv_obj_center(text);
  return box;
}

