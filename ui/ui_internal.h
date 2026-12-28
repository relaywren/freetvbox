#ifndef FREETVBOX_UI_INTERNAL_H
#define FREETVBOX_UI_INTERNAL_H

#include "lvgl.h"
#include "src/misc/cache/instance/lv_image_cache.h"
#include "ui.h"
#include "ui_agent_rules.h"
#include "ui_pip_rules.h"
#include "ui_wrap_rules.h"
#include "ui_radio_rules.h"
#include "ui_start_over_rules.h"

#define SCREEN_WIDTH ui_px(UI_DESIGN_WIDTH)
#define SCREEN_HEIGHT ui_px(UI_DESIGN_HEIGHT)
#define SCREEN_PAD ui_px(60)
#define CONTENT_X ui_px(310)
#define CONTENT_Y ui_px(130)
#define CONTENT_WIDTH (SCREEN_WIDTH - CONTENT_X - SCREEN_PAD)
#define CONTENT_HEIGHT (SCREEN_HEIGHT - CONTENT_Y - SCREEN_PAD)
#define GAP ui_px(16)
#define CARD_RADIUS ui_px(16)
#define MODAL_TINT_OPA LV_OPA_80
#define UI_PICTURE_FADE_MS 250
#define UI_MODAL_FLAG LV_OBJ_FLAG_USER_3
#define UI_KEYBOARD_FLAG LV_OBJ_FLAG_USER_4
#ifndef UI_WATCHLIST_NAME
#define UI_WATCHLIST_NAME "Watchlist"
#endif
#define ROW_INSET ui_px(4)
#define RING_ROOM ui_px(8)
#define ROW_SPAN (CONTENT_WIDTH - 2 * ROW_INSET)
#define ROW_RADIUS ui_px(12)
#define RECORDINGS_RAISE ui_px(18)
#define TAB_HEIGHT ui_px(40)
#define TAB_PAD ui_px(16)
#define TAB_GAP ui_px(8)
#define TAB_RADIUS ui_px(9)
#define TAB_BAR_TOP ui_px(6)
#define RECORDINGS_ROWS 6
#define RECORDINGS_ROW_HEIGHT ui_px(68)
#define RECORDINGS_ROW_GAP ui_px(8)
#define RECORDINGS_HINT_HEIGHT ui_px(26)
#define RECORDINGS_HINT_GAP ui_px(12)
#define RECORDINGS_NAME_TOP ui_px(8)
#define RECORDINGS_NOW_TOP ui_px(35)
#define RECORDINGS_BAR_TOP ui_px(57)
#define RECORDINGS_PANEL_HEIGHT (CONTENT_HEIGHT + RECORDINGS_RAISE)
#define RECORDINGS_FOOTER_Y (RECORDINGS_PANEL_HEIGHT - RECORDINGS_HINT_HEIGHT)
#define RECORDINGS_LIST_Y (RECORDINGS_FOOTER_Y - RECORDINGS_HINT_GAP - \
  RECORDINGS_ROWS * RECORDINGS_ROW_HEIGHT - (RECORDINGS_ROWS - 1) * RECORDINGS_ROW_GAP)
#define UI_RAIL_HINT_STEP ui_px(42)
#define ALL_CHANNELS_HINT "To see every channel, go to Settings › Channels"
#define ALL_HIDDEN_HINT "To show them, go to Settings › Channels"
#define ALL_STATIONS_HIDDEN_HINT "To show them, go to Settings › Channels › Hide channels"

#define COLOUR_BG 0x0b1117
#define COLOUR_SURFACE_1 0x141c24
#define COLOUR_SURFACE_2 0x1c2630
#define COLOUR_SURFACE_3 0x26323e
#define COLOUR_TEXT_1 0xf2f5f7
#define COLOUR_TEXT_2 0xa9b4be
#define COLOUR_TEXT_3 0x8d9aa7
#define COLOUR_TAB_INACTIVE 0x78838e
#define COLOUR_TEXT_4 0x6a7682
#define COLOUR_PRIMARY 0x5ce1c6
#define COLOUR_ON_PRIMARY 0x04201a
#define COLOUR_WARNING 0xffb547
#define COLOUR_RECORD 0xff5a5f
#define RECORD_DOT_SIZE ui_px(10)
#define RECORD_DOT_GAP ui_px(8)
#define LIVE_DOT_GAP ui_px(11)
#define COLOUR_HAIRLINE 0x26323e
#define COLOUR_BRAND_BLUE 0x3ba4ff
#define COLOUR_BRAND_ORANGE 0xf28c28
#define COLOUR_BRAND_YELLOW 0xf5c542
#define COLOUR_KEY_RED 0xff453a
#define COLOUR_KEY_GREEN 0x34c759
#define COLOUR_KEY_YELLOW 0xffcc00
#define COLOUR_KEY_BLUE 0x0a84ff

struct ui_fonts {
  lv_font_t *display;
  lv_font_t *title;
  lv_font_t *section;
  lv_font_t *body;
  lv_font_t *meta;
};

extern struct ui_fonts ui_fonts;

struct runner_game;
struct bricks_game;
struct snake_game;
struct racer_game;
struct golf_game;
struct golf_hole;

enum ui_game_icon {
  UI_GAME_ICON_SNAKE, UI_GAME_ICON_TENNIS, UI_GAME_ICON_BRICKS, UI_GAME_ICON_RUNNER,
  UI_GAME_ICON_NES, UI_GAME_ICON_GAME_BOY, UI_GAME_ICON_GOLF, UI_GAME_ICON_RACER,
};

enum ui_games_view { UI_GAMES_ALL, UI_GAMES_YOURS };

enum ui_glyph {
  UI_GLYPH_NONE,
  UI_GLYPH_PLAY,
  UI_GLYPH_PAUSE,
  UI_GLYPH_REWIND,
  UI_GLYPH_FAST_FORWARD,
  UI_GLYPH_SKIP_BACK,
  UI_GLYPH_SKIP_FORWARD,
  UI_GLYPH_LIVE,
  UI_GLYPH_TICK,
  UI_GLYPH_WARNING,
  UI_GLYPH_DANGER,
  UI_GLYPH_STAR,
  UI_GLYPH_UP,
  UI_GLYPH_DOWN,
  UI_GLYPH_GRIP,
  UI_GLYPH_MIC,
  UI_GLYPH_LOCK,
  UI_GLYPH_SOUND,
  UI_GLYPH_SOUND_OFF,
  UI_GLYPH_PIP,
  UI_GLYPH_PIN,
  UI_GLYPH_GLOBE,
};

enum ui_help_page {
  UI_HELP_MENU,
  UI_HELP_MENU_RECORDINGS,
  UI_HELP_MENU_CHANNELS,
  UI_HELP_CHANNELS,
  UI_HELP_WATCHING_LIVE,
  UI_HELP_WATCHING_RECORDING,
  UI_HELP_GUIDE,
  UI_HELP_GUIDE_DETAILS,
  UI_HELP_GUIDE_CHANNEL,
  UI_HELP_RECORDINGS,
  UI_HELP_SCHEDULED,
  UI_HELP_DELETED,
  UI_HELP_CHOICES,
  UI_HELP_SERIES_OPTIONS,
  UI_HELP_SETTINGS,
  UI_HELP_STATUS,
  UI_HELP_KEYBOARD,
  UI_HELP_SEARCH,
  UI_HELP_BLUETOOTH,
  UI_HELP_REMOTE_BUTTONS,
  UI_HELP_MENU_TITLE,
  UI_HELP_VOICE,
  UI_HELP_GAMES,
  UI_HELP_PLAYING_GAME,
  UI_HELP_AWAY,
  UI_HELP_RADIO,
  UI_HELP_RADIO_GUIDE,
  UI_HELP_LISTENING,
  UI_HELP_WATCHING_STREAM,
  UI_HELP_GAME_PAD,
  UI_HELP_SET_HOURS,
  UI_HELP_DISK_SPACE,
  UI_HELP_YOUR_MEDIA,
  UI_HELP_WATCHING_FILE,
  UI_HELP_MUSIC,
  UI_HELP_PHOTOS,
  UI_HELP_KIDS_ROW,
  UI_HELP_KIDS_SETTINGS,
  UI_HELP_KIDS_BEDTIME,
  UI_HELP_KIDS_INTRO,
  UI_HELP_MCP_KEYS,
  UI_HELP_PAGE_COUNT,
};

enum ui_logo_size {
  UI_LOGO_GUIDE,
  UI_LOGO_ROW,
  UI_LOGO_SHEET,
  UI_LOGO_SIZE_COUNT,
};

const lv_image_dsc_t *ui_logo_of(int number, enum ui_logo_size size);


struct ui_radio_view {
  char number[UI_TEXT];
  char name[UI_LONG_TEXT * 2];
  char title[UI_LONG_TEXT * 2];
  char next[UI_LONG_TEXT * 2];
  int64_t start;
  int64_t stop;
  const lv_image_dsc_t *logo;
  int music;
  int position_seconds;
  int length_seconds;
};

void ui_radio_create(lv_obj_t *screen);
void ui_radio_show(const struct ui_radio_view *view, int details);
void ui_radio_hide(void);
int ui_radio_showing(void);
int ui_radio_take_key(void);
enum ui_radio_look ui_radio_look(void);
lv_obj_t *ui_radio_name_label(void);
lv_obj_t *ui_radio_block(void);
lv_obj_t *ui_radio_mark(void);
enum ui_radio_place ui_radio_place_now(void);
struct ui_radio_timing ui_radio_timing_now(void);
void ui_settings_show_radio_timing(struct ui_radio_timing timing);
int ui_channel_number_radio(int number);
int ui_channel_number_recordable(int number, int channels);

lv_obj_t *ui_radio_icon_create(lv_obj_t *parent);
int ui_radio_icon_body_offset(void);
void ui_radio_icon_colour(lv_obj_t *icon, uint32_t colour);
int ui_logos_shown(void);
void ui_describe_argb(lv_image_dsc_t *image, const uint32_t *pixels, int width, int height);
void ui_describe_xrgb(lv_image_dsc_t *image, const uint32_t *pixels, int width, int height);

#define UI_FENCE_KINDS 3
#define UI_FENCE_LIVE_FRAMES 4
#define UI_FENCE_WARNING_FRAMES 2
#define UI_FENCE_HUD 0
#define UI_FENCE_HUD_WARN 1
#define UI_FENCE_POST_LIVE 2
#define UI_FENCE_POST_WARN 3
#define UI_FENCE_LIVE 4
#define UI_FENCE_LIVE_UPRIGHT (UI_FENCE_LIVE + UI_FENCE_LIVE_FRAMES)
#define UI_FENCE_WARN (UI_FENCE_LIVE_UPRIGHT + UI_FENCE_LIVE_FRAMES)
#define UI_FENCE_WARN_UPRIGHT (UI_FENCE_WARN + UI_FENCE_WARNING_FRAMES)
#define UI_FENCE_MARKS_PER_KIND (UI_FENCE_WARN_UPRIGHT + UI_FENCE_WARNING_FRAMES)
#define UI_FENCE_MARK(kind, part) \
  ((enum ui_game_mark)(UI_MARK_FENCE_FIRST + (kind) * UI_FENCE_MARKS_PER_KIND + (part)))

enum ui_game_mark {
  UI_MARK_LIFE,
  UI_MARK_LIFE_LOST,
  UI_MARK_SHIELD,
  UI_MARK_CHIP,
  UI_MARK_STAR,
  UI_MARK_STAR_EMPTY,
  UI_MARK_GAUGE_FRAME,
  UI_MARK_GAUGE_FILL,
  UI_MARK_GAUGE_MARKER,
  UI_MARK_BUMPER,
  UI_MARK_BUMPER_USED,
  UI_MARK_FENCE_FIRST,
  UI_MARK_FENCE_LAST = UI_MARK_FENCE_FIRST + UI_FENCE_KINDS * UI_FENCE_MARKS_PER_KIND - 1,
  UI_MARK_UNLIMITED,
  UI_MARKS,
};

void ui_game_marks_keep(int game, const struct ui_game_cover *sprites);
void ui_game_marks_forget(void);
const lv_image_dsc_t *ui_game_mark(enum ui_game_mark mark);
const lv_image_dsc_t *ui_game_mark_unlimited(int height);
void ui_live_logos_changed(void);
void ui_guide_logos_changed(void);
void ui_guide_sheet_set_pictures_enabled(int enabled);
int ui_guide_sheet_picture_opa(void);
int ui_guide_sheet_description_top(void);

lv_obj_t *ui_card(lv_obj_t *parent, int width, int height);
void ui_welcome_show_hint(int paused);
void ui_welcome_hide_hint(void);
int ui_welcome_hint_showing(void);
void ui_open_welcome_video(void);
lv_obj_t *ui_splash_page(lv_obj_t *parent);
void ui_splash_chips(lv_obj_t *page);
void ui_splash_words(lv_obj_t *page, const lv_font_t *title_font, uint32_t title_colour,
  const char *title, const char *text);
lv_font_t *ui_splash_title_font(void);
void ui_welcome_page_create(lv_obj_t *screen);
void ui_welcome_page_cover(int covered);
int ui_welcome_page_handle_key(enum ui_key key);
lv_obj_t *ui_modal_tint(lv_obj_t *parent);
lv_obj_t *ui_text(lv_obj_t *parent, const lv_font_t *font, uint32_t colour, const char *value);
void ui_set_wrapped_text(lv_obj_t *label, const char *text);
void ui_set_balanced_text(lv_obj_t *label, const char *text, int max_width);
void ui_text_fit(char *out, size_t size, const lv_obj_t *label, const char *text, int width,
  int max_lines);
lv_obj_t *ui_panel(lv_obj_t *screen);
void ui_widen_for_rings(lv_obj_t *panel);
lv_obj_t *ui_hint_bar(lv_obj_t *parent, int width, int y);
void ui_wayfinding_hints(lv_obj_t *bar, const char *parent_name, int exit_leaves_menu);
int ui_exit_leaves_menu(void);
lv_obj_t *ui_colour_hint(lv_obj_t *bar, uint32_t colour, const char *text);
lv_obj_t *ui_record_dot(lv_obj_t *parent);
lv_obj_t *ui_record_hint(lv_obj_t *bar, const char *text);
struct ui_colour_key_text {
  lv_obj_t *parent;
  const lv_font_t *font;
  uint32_t text_colour;
  const char *before;
  uint32_t key_colour;
  const char *after;
};
lv_obj_t *ui_colour_key_line(const struct ui_colour_key_text *line);
lv_obj_t *ui_key_hint(lv_obj_t *bar, const char *key, const char *text);
lv_obj_t *ui_inline_chip(lv_obj_t *parent, const char *text);
lv_obj_t *ui_marked_text(lv_obj_t *parent, uint32_t colour, const char *text, int width);
const lv_font_t *ui_body_bold_font(void);
lv_obj_t *ui_glyph_hint(lv_obj_t *bar, enum ui_glyph first, enum ui_glyph second,
  const char *text);
lv_obj_t *ui_page_hint(lv_obj_t *bar, int row_count, int rows_per_page);
lv_obj_t *ui_page_hint_slot(lv_obj_t *bar);
lv_obj_t *ui_channel_page_hint(lv_obj_t *bar);
lv_obj_t *ui_channel_change_hint(lv_obj_t *bar);
void ui_page_hint_fit(lv_obj_t *hint, int row_count, int rows_per_page);
lv_obj_t *ui_spinner(lv_obj_t *parent);
void ui_weak_channels_create(lv_obj_t *page, int top);
void ui_weak_channels_refresh(int focused);
void ui_weak_channels_update(int in_settings);
int ui_weak_channels_count(void);
int ui_weak_channels_page_rows(void);
int ui_weak_channels_handle_key(enum ui_key key);
void ui_weak_channels_hints(lv_obj_t *bar);
void ui_spinner_show(lv_obj_t *spinner, int visible);
void ui_style_row(lv_obj_t *row, int focused);
int ui_capital_top(const lv_font_t *font);
int ui_capital_centre_offset(const lv_font_t *font);
int ui_tab_label_pad_top(void);
lv_obj_t *ui_tab_track(lv_obj_t *parent, int count, lv_obj_t **boxes, lv_obj_t **labels);
void ui_tab_style(lv_obj_t *box, lv_obj_t *label, int active, int lit);
#define RADIO_TABS_ROOM (RECORDINGS_LIST_Y - RECORDINGS_RAISE)
int ui_top_on_baseline(const lv_font_t *font, const lv_font_t *reference, int reference_top);
lv_obj_t *ui_glyph_create(lv_obj_t *parent, int size);
void ui_glyph_set(lv_obj_t *glyph, enum ui_glyph kind, int number);

lv_obj_t *ui_breadcrumb_create(lv_obj_t *parent, int width);
void ui_breadcrumb_set(lv_obj_t *crumb, const char *section, const char *item);

void ui_game_modal_dress(lv_obj_t *card);
lv_obj_t *ui_game_modal_title(lv_obj_t *parent, enum ui_end_title title, int scale_percent);
int ui_game_modal_title_is_art(const lv_obj_t *title);
void ui_game_modal_set_titles(int game, const struct ui_game_cover *titles);
void ui_game_modal_forget_titles(void);
#define UI_GAME_OVER_STATS 3
struct ui_game_over {
  enum ui_end_title end_title;
  int won;
  int score;
  void (*format_score)(int value, char *text, size_t size);
  const char *best;
  int new_best;
  const char *stats[UI_GAME_OVER_STATS];
  void (*build_extra)(lv_obj_t *block);
  int extra_width;
  int extra_height;
  const char *level;
  int free_play;
  int lowest_wins;
};
lv_obj_t *ui_game_over_show(lv_obj_t *parent, const struct ui_game_over *over);
void ui_game_over_advance(int elapsed);
int ui_game_over_animating(void);
void ui_game_over_skip(void);
void ui_game_over_forget(void);
void ui_game_intro_build(lv_obj_t *screen);
int ui_game_intro_open(int game, const struct ui_game_cover *cover);
void ui_game_intro_open_plain(enum ui_game_icon icon, const char *name);
int ui_game_intro_plain(void);
void ui_game_intro_hold_ok(void);
void ui_game_options_build(lv_obj_t *screen);
void ui_game_options_show(const char *title, const struct ui_game_choices *choices,
  const struct ui_game_thumbs *game_thumbs, int free_play_offered);
void ui_game_options_show_in_game(const char *title, const struct ui_game_choices *choices,
  const struct ui_game_thumbs *game_thumbs, int free_play_offered);
int ui_game_options_needs_restart(void);
void ui_game_options_hide(void);
int ui_game_options_showing(void);
int ui_game_options_handle_key(enum ui_key key);
struct ui_game_choices ui_game_options_chosen(void);
int ui_game_options_row(void);
const char *ui_game_options_graphics(void);
void ui_game_tip_build(lv_obj_t *screen);
void ui_game_tip_show(const struct ui_game_thumbs *thumbs, int simple_in_use);
void ui_game_tip_hide(void);
int ui_game_tip_showing(void);
int ui_game_tip_takes_keys(void);
void ui_game_tip_hold_keys(void);
void ui_game_intro_hide(void);
int ui_game_intro_showing(void);
int ui_game_intro_art_opa(void);
int ui_game_intro_takes_ok(void);
int ui_game_intro_try_ok(void);
int ui_game_intro_animating(void);
int ui_game_intro_sprite_opa(int sprite);
int ui_game_intro_prompt_opa(void);
int ui_games_intro_open(void);
int ui_games_tile_shown(void);
int ui_games_tennis_stand_shown(void);
int ui_games_play_hints_shown(void);
int ui_games_golf_field_shown(void);
int ui_games_runner_art_shown(void);
int ui_games_runner_hero_shown(void);
int ui_games_runner_shown(void);
int ui_games_runner_beam_shown(void);
int ui_games_card_hint_opa(void);
uint32_t ui_games_runner_pit_colour(void);
void ui_games_runner_hold_skyline(int held);
void ui_games_runner_space_skyline(int step_ms);
lv_obj_t *ui_games_stage(void);

lv_obj_t *ui_games_create(lv_obj_t *screen);
void ui_games_create_stage(lv_obj_t *screen);
const struct runner_game *ui_games_runner(void);
void ui_games_runner_settle_score(void);
void ui_games_runner_portal_colour(uint32_t colour);
int ui_games_board_objects(void);
void ui_games_runner_header_room(int *title_right, int *score_left);
struct snake_game *ui_games_snake(void);
struct tennis_game *ui_games_tennis(void);
void ui_games_jump_to_stage(int stage, int at_card);
const struct racer_game *ui_games_racer(void);
void ui_games_set_racer_seed(uint32_t seed);
void ui_games_set_snake_seed(uint32_t seed);
const struct bricks_game *ui_games_bricks(void);
void ui_racer_build(lv_obj_t *board);
void ui_racer_draw(const struct racer_game *game, int elapsed_ms);
void ui_racer_take_chip(int points);
void ui_racer_hide_hud(void);
void ui_racer_forget(void);
int ui_racer_shift_hint_seen(void);
void ui_racer_note_shift_hint_seen(void);
void ui_racer_metres(int metres, char *out, size_t size);
void ui_prepare_for_game(void);
void ui_settings_set_games_menu(int enabled);
void ui_settings_show_radio_menu(int shown);
void ui_settings_refresh_kids(void);
void ui_settings_set_menu_sounds(int enabled);
void ui_settings_set_network_symbol_always(int always);
void ui_settings_set_play_next_episode(int enabled);
void ui_settings_set_hide_scroll_bars(int hide);
void ui_settings_set_scroll_bar_inset(int design_px);
struct ui_game_choices ui_settings_game_choices(int game);
int ui_settings_free_play_allowed(void);
void ui_settings_save_game_choices(int game, const struct ui_game_choices *choices);
void ui_settings_play_game(int game);
int ui_settings_game_tip_seen(int game);
void ui_settings_note_game_tip_seen(int game);
void ui_play_menu_sound(const char *event);
void ui_games_focus(int focused);
void ui_games_set_sort(int order);
int ui_games_sort(void);
void ui_recordings_set_sort(int order);
int ui_recordings_sort(void);
void ui_sort_changed(void);
int ui_games_handle_key(enum ui_key key);
int ui_games_handle_play_key(enum ui_key key);
int ui_games_row_count(void);
int ui_games_row(void);
int ui_games_page_rows(void);
int ui_games_search_offered(void);
void ui_games_open_place(int game);
void ui_games_play_path(const char *path);
void ui_games_play_built_in(int game);
void ui_games_host_in(lv_obj_t *host, enum ui_games_view view);
int ui_games_file_count(void);
const struct ui_game_file *ui_games_file_at(int index);
const char *ui_games_file_name(const char *path);
const char *ui_games_built_in_name(int game);
const struct ui_game_file *ui_games_focused_file(void);
void ui_games_delete_file(const struct ui_game_file *file);
void ui_games_clear_progress(const struct ui_game_file *file);
void ui_games_build_add_steps(lv_obj_t *parent);
void ui_settings_refresh_games(void);
void ui_settings_refresh_status(void);
lv_obj_t *ui_game_icon_create(lv_obj_t *parent, int size);
void ui_game_icon_set(lv_obj_t *icon, enum ui_game_icon kind, int lit);

void ui_status_create(lv_obj_t *page);
void ui_status_update(const struct ui_status *status);
const struct ui_status *ui_status_latest(void);
void ui_status_update_guide(void);
void ui_status_restart(void);
void ui_status_focus(int focused);
int ui_status_handle_key(enum ui_key key);
int ui_status_row(void);
int ui_status_detail_open(void);
void ui_status_open_place(enum ui_place place);
const char *ui_status_summary(void);
const char *ui_status_warning(void);
lv_obj_t *ui_signal_create(lv_obj_t *parent, int y);
void ui_signal_show(const struct ui_status *status);
void ui_signal_scroll(int step);
void ui_signal_to_top(void);

void ui_about_create(lv_obj_t *page, int top);
void ui_about_set_version(const char *version);

void ui_web_app_create(lv_obj_t *page, int top);
void ui_away_create(lv_obj_t *away_page, int note_y, lv_obj_t *sign_in_page, int top);
void ui_away_show(const struct ui_away *away);
const char *ui_away_summary(const struct ui_away *away);
struct ui_tuner_sharing {
  int on;
  const char *address;
  const char *watching;
};

void ui_tuner_sharing_create(lv_obj_t *page, int off_y, int on_y);
void ui_tuner_sharing_show(const struct ui_tuner_sharing *sharing);
void ui_settings_update_tuner_app(const char *channel);
void ui_app_login_create(lv_obj_t *page, int note_y);
void ui_app_login_show(const struct ui_app_login *login);
const char *ui_app_login_summary(const struct ui_app_login *login);
void ui_web_app_set_address(const char *address);
void ui_own_streams_create(lv_obj_t *page, int top);
void ui_own_streams_set_address(const char *address);
void ui_own_streams_set_totals(int radio, int tv);
const char *ui_own_streams_summary(void);
const char *ui_own_streams_group_summary(void);
void ui_stream_silent_build(lv_obj_t *screen);
void ui_stream_silent_show(const char *name, int details);
int ui_stream_silent_showing(void);
const lv_image_dsc_t *ui_globe_mask(int size);
const char *ui_web_app_address(void);
lv_obj_t *ui_web_text_create(lv_obj_t *parent, const lv_font_t *font, uint32_t colour, int width);
void ui_web_text_set(lv_obj_t *flow, const char *text);
void ui_web_text_refresh(void);
int ui_qr_modules(size_t length);

lv_obj_t *ui_list_create(lv_obj_t *screen, const char *empty_title);
void ui_programme_details_changed(void);
lv_obj_t *ui_empty_text_create(lv_obj_t *parent);
void ui_empty_text_set(lv_obj_t *empty, const char *title, const char *detail);
void ui_list_set_room(lv_obj_t *list, int room);
int ui_guide_at_top(void);
int ui_guide_key_opens_radio(void);
void ui_list_set_rows(lv_obj_t *list, int count, const char *const *titles,
  const char *const *details, const char *const *badges, const char *const *detail_ends);
int ui_list_count(lv_obj_t *list);
int ui_page_step(enum ui_key key);
int ui_page_step_channel_keys(enum ui_key key);

struct ui_page_spot {
  int row;
  int top;
};

struct ui_page_spot ui_page_turn(struct ui_page_spot at, int count, int shown, int step);
int ui_list_page(lv_obj_t *list, int row, int step);
int ui_list_paged(lv_obj_t *list);
void ui_list_set_empty_text(lv_obj_t *list, const char *title, const char *detail);
void ui_list_focus(lv_obj_t *list, int row, int focused);
void ui_list_jump_to_row(lv_obj_t *list, int row);
void ui_list_set_progress(lv_obj_t *list, int row, int64_t elapsed, int64_t length);
void ui_list_mark_recording(lv_obj_t *list, int row);
void ui_list_mark_window(lv_obj_t *list, int row);
void ui_list_mark_stream(lv_obj_t *list, int row, const char *title);
int ui_object_area(lv_obj_t *object, lv_area_t *area);
int ui_banner_area(lv_area_t *area);
struct ui_banner_parts {
  lv_area_t panel;
  lv_area_t bar;
  lv_area_t time;
  lv_area_t name;
  lv_area_t detail;
  int bar_shown;
  int bar_steps;
  char time_text[40];
};
int ui_banner_parts(struct ui_banner_parts *out);
int ui_toast_area(lv_area_t *area);
int ui_volume_area(lv_area_t *area);
int ui_subtitles_area(lv_area_t *area);
int ui_voice_pill_area(lv_area_t *area);
int ui_live_record_flash_area(lv_area_t *area);
int ui_radio_block_area(lv_area_t *area);

void ui_intro_play(lv_obj_t *header_word, int resync_hold_ms);
int ui_intro_playing(void);
int ui_intro_hold_left_ms(void);
int ui_intro_duration_ms(void);

#define BRAND_CHIP_COUNT 3
#define BRAND_CHIP_STAGGER_MS 40
#define BRAND_CHIP_POP_MS 404
#define BRAND_CHIP_GROW_MS 160

struct ui_brand_chips {
  float width;
  float height;
  float gap;
  float radius;
};

struct ui_chip_pop {
  float lift;
  float scale_x;
  float scale_y;
};

extern const uint32_t ui_brand_chip_colours[BRAND_CHIP_COUNT];
struct ui_brand_chips ui_intro_chips(void);
struct ui_chip_pop ui_intro_chip_pop(int local_ms);
void ui_game_load_show(int (*done)(void), void (*ended)(void));
void ui_game_load_drop(void);
int ui_game_load_showing(void);
int ui_page_over_game(void);
void ui_end_waiting_tv(void);
int ui_page_over_notice(void);
int ui_game_is_file(void);
enum ui_game_place ui_game_place(void);
const char *ui_game_log_name(void);
void ui_game_show_pause_menu(int shown);
void ui_still_there_create(void);
int ui_still_there_on_top(void);
void ui_still_there_answer(void);
void ui_still_there_drop(void);
void ui_still_there_game_closed(void);
int ui_game_load_chips_shown(void);
void ui_screensaver_create(int (*allowed)(void), void (*cover_menu)(int covered));
void ui_screensaver_start(void);
void ui_screensaver_stop(void);
uint32_t ui_wordmark_first_colour(void);
lv_obj_t *ui_menu_title_create(lv_obj_t *parent, lv_obj_t *wordmark);
void ui_menu_title_set_clock(int64_t now, int clock_set);
lv_obj_t *ui_menu_title_shown(void);
void ui_menu_title_avoid(lv_obj_t *cover);
void ui_menu_title_mute(int32_t amount);
uint32_t ui_menu_title_colour(void);
const char *ui_game_scene(void);
const struct golf_game *ui_games_golf(void);
void ui_games_golf_show(const struct golf_hole *hole);
int ui_games_golf_line_overflow(void);
lv_obj_t *ui_games_golf_power_fill(void);
lv_obj_t *ui_games_board(void);
lv_obj_t *ui_games_golf_meta(void);
int ui_games_snake_pieces_shown(void);
lv_obj_t *ui_games_golf_power_mark(void);
int ui_games_golf_marks_shown(void);
void ui_screensaver_seed(uint32_t seed);
int ui_screensaver_corner_bounces(void);
void ui_screensaver_set_tv_off(int is_off);
int ui_screensaver_drift_collisions(void);
int ui_screensaver_goals(void);
void ui_screensaver_clear_scores(void);
int ui_screensaver_celebrating(void);
int ui_screensaver_score_showing(void);
void ui_goal_begin(lv_obj_t *overlay, int scoring_chip, int corner, const int *scores);
int ui_goal_draw(int elapsed_ms);
int ui_goal_duration_ms(void);
int ui_goal_ching_ms(void);
void ui_goal_end(void);
void ui_goal_forget(void);
void ui_score_build(lv_obj_t *overlay, const int *scores);
void ui_score_set_opacity(float opacity);
void ui_score_remove(void);
int ui_screensaver_enabled(void);
int ui_screensaver_minutes(void);
enum ui_corner_goals ui_screensaver_corner_goals(void);
int ui_screensaver_count_goals(uint32_t seed, int seconds);
lv_obj_t *ui_network_create(lv_obj_t *parent);
void ui_network_update(const struct ui_network *network, lv_obj_t *clock);
lv_obj_t *ui_network_address_label(void);
void ui_header_status_lift(int lifted);
void ui_header_status_area(lv_area_t *area);
int ui_longest_word(const lv_font_t *font, const char *text);

lv_obj_t *ui_guide_create(lv_obj_t *screen);
int ui_guide_handle_key(enum ui_key key);
int ui_guide_details_open(void);
int ui_guide_confirm_open(void);
int ui_guide_summary_shown(void);
int ui_guide_focused_number(void);
int ui_guide_takes_page_keys(void);
int ui_guide_channel_open(void);
int ui_guide_open_now(int channel_number);
struct ui_live_show {
  int channel_number;
  uint32_t event_id;
  const char *title;
  int64_t start;
  int64_t stop;
  int mark_state;
  int series_mark;
  int is_one_off;
  uint32_t next_event_id;
  const char *next_title;
  int64_t next_start;
  int next_recording;
  int next_series_mark;
  const char *subtitle;
  const char *description;
  unsigned advice;
};
int ui_guide_show_at(int channel_number, int64_t moment, struct ui_live_show *out);
int ui_guide_live_action(enum ui_guide_action action, uint32_t event_id);
int64_t ui_guide_now(void);
void ui_recording_marks_changed(void);
int ui_guide_is_one_off(uint32_t event_id);
int ui_shows_channel_recording(int number);
int ui_guide_clock_24_hour(void);
void ui_guide_format_time(int64_t moment, int clock_24_hour, int compact, char *out, size_t size);

#define UI_LIVE_RECORD_ROWS 4
#define UI_LIVE_RECORD_PENDING -2
#define UI_LIVE_RECORD_CLOSED -1

struct ui_live_record_sheet {
  const char *title;
  const char *detail;
  const char *note;
  const char *rows[UI_LIVE_RECORD_ROWS];
  const char *ends[UI_LIVE_RECORD_ROWS];
  int row_count;
  int danger_from;
  const char *back;
};

void ui_live_record_create(lv_obj_t *screen);
void ui_live_record_show(const struct ui_live_record_sheet *sheet);
void ui_live_record_hide(void);
int ui_live_record_open(void);
int ui_live_record_handle_key(enum ui_key key);
void ui_live_record_flash(const char *state, const char *title, const char *next);
void ui_live_record_place(void);
void ui_set_live_record_style(int hint_names_state, int flash_feedback);
int ui_guide_request_live_details(int channel_number, uint32_t event_id);
void ui_guide_forget_programme_request(void);

struct ui_live_info_view {
  uint32_t event_id;
  int channel_number;
  const char *channel_name;
  const char *title;
  const char *episode;
  const char *when;
  enum ui_rating rating;
  unsigned advice;
  const char *synopsis;
  const char *next;
  int progress_per_mille;
  int recording;
  int series_mark;
  int synopsis_lines;
};

void ui_live_info_create(lv_obj_t *banner);
int ui_live_info_text_x(void);
int ui_live_info_fill(const struct ui_live_info_view *view, int top, int width);
void ui_live_info_hide(void);
void ui_live_info_clip(int width);
int ui_live_info_picture_shown(void);
void ui_live_info_set_pictures_enabled(int enabled);
int ui_live_info_pictures_enabled(void);
int ui_live_info_has_details(uint32_t event_id);
int ui_live_info_picture_opa(void);
void ui_live_info_set_details(const struct ui_programme_details *details);
void ui_live_info_details_arrived(void);
int ui_live_details_showing(void);
int ui_banner_top(void);
int ui_banner_hint_offset(void);
void ui_banner_hints_changed(void);
void ui_seek_picture_changed(void);
void ui_tempo_ended(const char *text);
int ui_banner_hint_count(void);
int ui_banner_hint_top(void);
int ui_banner_hint_time_gap(void);
int ui_banner_text_offset(void);
int ui_banner_spinner_shown(void);
int ui_banner_spinner_clear(void);
int ui_subtitles_bottom(void);
void ui_guide_close_details(void);
void ui_guide_show_tonight(void);
int ui_guide_show_event(uint32_t event_id);
void ui_guide_close_to_results(void (*reopen)(void));
void ui_voice_reopen_results(void);
struct ui_voice_list {
  lv_obj_t *list;
  const struct ui_voice_result *results;
  int count;
  int focus;
  int x;
  int width;
};
void ui_voice_fill_list(const struct ui_voice_list *list, int *focus_top, int *focus_bottom);
int ui_voice_page_list(const struct ui_voice_list *list, int step);
void ui_voice_keep_results(struct ui_voice_result *kept, const struct ui_voice_result *found,
  int count);
void ui_voice_open_result(const struct ui_voice_result *result, void (*reopen)(void));
int ui_voice_result_opens_page(const struct ui_voice_result *result);
const char *ui_voice_open_verb(const struct ui_voice_result *result);
int ui_search_handle_key(enum ui_key key);
void ui_search_hide(void);
int ui_search_typing(void);
void ui_search_submit(void);
int ui_voice_busy(void);
lv_obj_t *ui_mic_badge(lv_obj_t *parent);
int ui_guide_away_from_now(void);
void ui_guide_end_visit(void);
int ui_focus_in_content(void);
int ui_recordings_page_showing(void);
void ui_set_live_menu_style(int dim_percent, const char *key, const char *text);
void ui_set_pip_list_offer(const char *text);

#define UI_PIP_WIDTH 384
#define UI_PIP_HEIGHT 216
#define UI_PIP_SPAN_WIDTH 750

enum ui_pip_corner { UI_PIP_TOP_LEFT, UI_PIP_TOP_RIGHT, UI_PIP_BOTTOM_RIGHT, UI_PIP_BOTTOM_LEFT };
enum ui_pip_frame { UI_PIP_FRAME_BARE, UI_PIP_FRAME_SHADOW, UI_PIP_FRAME_LIGHT, UI_PIP_FRAME_DARK };
enum ui_pip_mark { UI_PIP_MARK_OUTLINE_SPEAKER, UI_PIP_MARK_OUTLINE, UI_PIP_MARK_SPEAKER_ALWAYS };

struct ui_pip_view {
  int open;
  enum ui_pip_corner corner;
  int focused;
  enum ui_pip_frame frame;
  enum ui_pip_mark mark;
  int channel_number;
};

struct ui_pip_edge {
  uint32_t colour;
  int opacity;
  int width;
};

void ui_pip_show(const struct ui_pip_view *view);
struct ui_pip_edge ui_pip_big_edge(void);
struct ui_pip_edge ui_pip_window_edge(void);
void ui_pip_refresh(int labelled);
void ui_pip_set_hint_words(const char *swap, const char *focus);
void ui_pip_changed(void);
int ui_pip_video_area(lv_area_t *area);
int ui_pip_label_area(lv_area_t *area);
int ui_pip_side(int bottom);
int ui_pip_span_shift(int bottom);
int ui_pip_span_width(void);
int ui_pip_window_number(void);
void ui_pip_draw_around(lv_layer_t *layer, const lv_draw_rect_dsc_t *dsc, const lv_area_t *area);
void ui_guide_focus(int focused);
void ui_guide_set_clock(int64_t now, int clock_24_hour);
void ui_guide_refilter(void);
int ui_watch_channel(int number);
enum ui_start_over ui_start_over_offer(int channel_number, int64_t start, int64_t stop);
int64_t ui_live_kept_since(void);
int ui_start_over(int channel_number, int64_t start, int64_t stop);
int ui_channel_number_shown(int number);
const char *ui_hidden_channels_title(void);
const char *ui_hidden_channels_hint(void);

void ui_favourites_create(lv_obj_t *menu);
int ui_favourites_render(int on_page, int radio);
int ui_favourites_only_for(int radio);
void ui_favourites_set_only(int radio, int only);
int ui_favourite_number(int number);
void ui_choose_favourites_only(int radio, int only);
int ui_favourites_kind(void);
int ui_return_from_favourites(void);
void ui_toggle_favourite(int number);
int ui_favourite_order(int *indices);
void ui_favourite_lift(int number);
int ui_favourite_lifted(void);
void ui_favourite_shift(int delta);
void ui_favourite_place(void);
void ui_favourite_cancel(void);
int ui_channel_total(void);
int ui_radio_station_count(void);
int ui_games_menu_shown(void);
void ui_close_overlays(void);
void ui_close_questions(void);
void ui_show_line_refusal(const char *message);
const char *ui_channel_label(int index);
int ui_channel_number_at(int index);

#define UI_PIN_CHECK_MS 1000

enum ui_pin_purpose {
  UI_PIN_OPEN_SETTINGS, UI_PIN_SHOW_PAIRING_CODE, UI_PIN_PAIR_COMPUTER, UI_PIN_CHOOSE, UI_PIN_WATCH,
  UI_PIN_DELETE_RECORDINGS, UI_PIN_DELETE_FOR_GOOD, UI_PIN_RESET_SETTINGS, UI_PIN_LEAVE_KIDS,
};
#define UI_FORGOT_PIN_BYTES 200
void ui_forgot_pin_words(char *words, size_t size);
typedef void (*ui_pin_done_fn)(int passed);
void ui_pin_open(enum ui_pin_purpose purpose, ui_pin_done_fn done);
int ui_pin_checking(void);
int ui_pin_focused_key(void);
int ui_pin_handle_key(enum ui_key key);
int ui_pin_asking_for(enum ui_pin_purpose purpose);
void ui_pin_drop(enum ui_pin_purpose wanted);
void ui_pin_set_watch_lead(const char *lead);

struct ui_lock_view {
  const char *title;
  enum ui_rating rating;
  const char *detail;
  enum ui_lock_reason reason;
  int live;
  int file;
};

const struct ui_parental *ui_parental_current(void);
enum ui_lock_reason ui_parental_lock_reason(struct ui_watch_subject subject, const char *key);
enum ui_lock_reason ui_parental_stream_lock_reason(int blocked, int radio, const char *key);
void ui_parental_unlock(const char *key, int64_t programme_stop);
void ui_parental_forget(const char *key);
void ui_parental_changed(void);
void ui_parental_set_clock(int64_t now, int known);
int ui_parental_clock_known(void);
void ui_parental_build(lv_obj_t *screen);
lv_obj_t *ui_rating_chip_create(lv_obj_t *parent, int small);
void ui_rating_chip_set(lv_obj_t *chip, enum ui_rating rating);
void ui_lock_screen_show(const struct ui_lock_view *view);
void ui_lock_screen_hide(void);
int ui_lock_screen_showing(void);
void ui_lock_screen_ask_pin(const struct ui_lock_view *view, ui_pin_done_fn done);
void ui_settings_refresh_parental(void);
void ui_settings_refresh_channels(void);
const char *ui_channel_uuid_at(int index);
int ui_channel_blocked_at(int index);
int ui_channel_rating_at(int index);
const char *ui_channel_now_title_at(int index);
int ui_channel_programme_known_at(int index);
void ui_agent_leave_settings(void);
const char *ui_channel_name_numbered(int number);
enum ui_agent_screen ui_agent_page(void);
enum ui_agent_answer ui_agent_channel_refusal(int number);
enum ui_agent_answer ui_agent_recording_refusal(int index);
enum ui_agent_answer ui_set_paused(int paused);
int ui_stop_playing(void);
enum ui_agent_answer ui_agent_skip(int seconds);
int ui_parental_strict(struct ui_watch_subject subject, int rating_known);
int ui_parental_strict_stream(int blocked, int radio);
int ui_stop_watching(void);
int ui_learning_showing(void);
int ui_channel_hidden_at(int index);
int ui_channels_hidden_count(void);
int ui_visible_favourites_count(void);
int ui_kind_favourites_count(int radio);
int ui_channel_radio_at(int index);
int ui_channel_number_blocked(int number);
void ui_pin_cancel(void);
int ui_settings_lock_on(void);
int ui_settings_lock_turn_off(void);
void ui_uninstall_close(void);
void ui_settings_mark_unlocked(void);
int ui_settings_pin_asked(enum ui_place place);
void ui_settings_refresh_lock(void);

lv_obj_t *ui_settings_create(lv_obj_t *screen);
void ui_settings_open_place(enum ui_place place);
int ui_settings_handle_key(enum ui_key key);
void ui_settings_focus(int focused);
int ui_settings_page_needs_pin(void);
int ui_settings_place_needs_pin(enum ui_place place);
enum ui_place ui_settings_place(void);
void ui_settings_update_network(const struct ui_network *network);
int ui_settings_typing(void);
const char *ui_settings_typing_label(void);
int ui_settings_on_bluetooth(void);
int ui_settings_on_remote_buttons(void);
int ui_settings_on_game_pad(void);
int ui_settings_on_menu_title(void);
int ui_settings_on_pin_hours(void);
int ui_settings_on_address_edit(void);
int ui_settings_on_disk_space(void);
int ui_settings_on_kids_menu(void);
int ui_settings_on_mcp_keys(void);
int ui_settings_on_kids_bedtime(void);
int ui_settings_on_kids_intro(void);
int ui_settings_on_voice(void);
int ui_settings_on_away(void);
int ui_settings_row(void);
void ui_settings_refresh_buttons(void);
void ui_settings_save_pin_hours(const struct ui_pin_hours *hours);
void ui_settings_save_unlock_minutes(int minutes);
int ui_settings_clock_24_hour(void);
void ui_settings_save_button(int button, const struct ui_button_choice *choice);
void ui_settings_remove_button(int button);
void ui_settings_open_learnt_button(int button);
int ui_settings_on_status(void);
const struct ui_updates *ui_settings_updates(void);
void ui_settings_check_updates(void);
void ui_settings_go_back(void);
void ui_update_confirm_go_back(const char *version);
int ui_update_prompt_going_back(void);
int ui_settings_tv_control(void);
void ui_settings_show_channel_filter(enum ui_channel_filter filter);
void ui_settings_save_favourites_only(int radio, int only);
void ui_settings_show_version(const char *version);

enum ui_keyboard_voice {
  UI_KEYBOARD_VOICE_OFF,
  UI_KEYBOARD_VOICE_LISTENING,
  UI_KEYBOARD_VOICE_WORKING,
};

enum ui_keyboard_result {
  UI_KEYBOARD_EDITING,
  UI_KEYBOARD_DONE,
  UI_KEYBOARD_CANCELLED,
};

lv_obj_t *ui_keyboard_create(lv_obj_t *parent);
lv_obj_t *ui_voice_input_hint(lv_obj_t *bar);
void ui_keyboard_voice(enum ui_keyboard_voice state, int level);
void ui_keyboard_voice_note(const char *note);
lv_obj_t *ui_keyboard_create_sized(lv_obj_t *parent, int width);
void ui_keyboard_show_in(lv_obj_t *keyboard);
void ui_keyboard_set_text(const char *value);
void ui_keyboard_add_words(const char *words);
void ui_keyboard_focus_done(void);
void ui_keyboard_describe(struct ui_text_field *field);
int ui_keyboard_secret(void);
void ui_keyboard_show_focus(int shown);
void ui_keyboard_open(const char *done_label, int min_length, int max_length, int secret);
void ui_keyboard_resume(const char *done_label, int min_length, int max_length, int secret);
enum ui_keyboard_result ui_keyboard_handle_key(enum ui_key key);
const char *ui_keyboard_text(void);
const char *ui_keyboard_focused_label(void);
void ui_keyboard_wipe(void);
void ui_keyboard_allow_unicode(void);

lv_obj_t *ui_recordings_create(lv_obj_t *screen);
void ui_recordings_set(const struct ui_recording *recordings, int count);
void ui_recordings_set_deleted(const struct ui_recording *recordings, int count);
void ui_recordings_set_keep_deleted(int keep);
int ui_recordings_keep_deleted(void);
void ui_recordings_set_next_airing(const char *recording_uuid, int64_t start);
int ui_recordings_deletable_count(void);
void ui_recordings_delete_all(void);

struct ui_confirm {
  const char *title;
  const char *detail;
  const char *action;
  void (*confirmed)(void);
};

void ui_confirm_create(lv_obj_t *screen);
void ui_confirm_show(const struct ui_confirm *question);
int ui_confirm_open(void);
void ui_confirm_hide(void);
int ui_confirm_handle_key(enum ui_key key);
void ui_recordings_set_disk(double free_gb);
void ui_recordings_set_clock(int64_t now);
int ui_recordings_focusable(void);
int ui_recordings_paged(void);
int ui_recordings_handle_key(enum ui_key key);
int ui_recordings_choices_open(void);
void ui_recordings_focus(int focused);
void ui_recordings_show_tab(int scheduled);
void ui_recordings_open_recording(int index);
void ui_recordings_open_folder(const char *title);
void ui_watch_recording(int index, enum ui_recording_action action);
void ui_request_recording(int index, enum ui_recording_action action);
void ui_request_deleted(int index, enum ui_recording_action action);
void ui_recordings_schedule_changed(void);
struct ui_episode_text {
  char episode[UI_LONG_TEXT];
  char detail[UI_LONG_TEXT * 2];
};
int ui_recordings_index_of(const char *uuid);
void ui_recordings_name_result(struct ui_voice_result *result);
int ui_recordings_index_of_result(const struct ui_voice_result *result);
const struct ui_recording *ui_recordings_all(int *count);
const struct ui_recording *ui_recordings_find(const char *uuid);
const struct ui_recording *ui_recordings_next_episode(const char *uuid, int include_watched);
void ui_recordings_describe_episode(const struct ui_recording *recording,
  struct ui_episode_text *text);
void ui_up_next_create(lv_obj_t *screen);
void ui_up_next_watch(const char *uuid);
void ui_up_next_play_all(const char *uuid, int include_watched);
int ui_up_next_progress(int position_seconds, int length_seconds);
int ui_up_next_handle_key(enum ui_key key);
void ui_up_next_note_key(void);
void ui_up_next_recordings_changed(void);
int ui_up_next_showing(void);
int ui_up_next_counting(void);

struct ui_recording_rules *ui_recording_rules_defaults(void);
void ui_minutes_text(int minutes, char *out, size_t size);
void ui_keep_text(int keep, char *out, size_t size);
const char *ui_channels_text(int channels);

typedef void (*ui_extra_time_fn)(const struct ui_recording_rules *values);

struct ui_extra_time_request {
  const char *detail;
  const char *confirm;
  int started;
  struct ui_recording_rules values;
  ui_extra_time_fn done;
};

void ui_extra_time_create(lv_obj_t *screen);
void ui_extra_time_open(const struct ui_extra_time_request *request);
int ui_extra_time_showing(void);
int ui_extra_time_handle_key(enum ui_key key);
void ui_extra_time_close_for(ui_extra_time_fn done);
int ui_scheduled_typing(void);
void ui_scheduled_start_typing(void);
void ui_scheduled_stop_typing(void);
int ui_recordings_on_scheduled(void);
int ui_recordings_on_deleted(void);
int ui_recordings_on_media(void);
int ui_recordings_in_folder(void);

enum ui_watch_words_answer { UI_WATCH_WORDS_PENDING, UI_WATCH_WORDS_ADD };

void ui_watch_words_create(lv_obj_t *view);
int ui_watch_words_open(const char *typed);
void ui_watch_words_close(void);
int ui_watch_words_showing(void);
int ui_watch_words_listing(void);
const char *ui_watch_words_text(void);
int ui_watch_words_descriptions(void);
enum ui_watch_words_answer ui_watch_words_handle_key(enum ui_key key);

lv_obj_t *ui_scheduled_create(lv_obj_t *parent);
void ui_scheduled_set_clock(int64_t now, int clock_24_hour);
void ui_scheduled_open(void);
void ui_scheduled_select(const char *key);
void ui_scheduled_select_last(void);
void ui_scheduled_close(void);
int ui_scheduled_at_root(void);
int ui_scheduled_at_top(void);
int ui_scheduled_options_open(void);
int ui_scheduled_sheet_open(void);
int ui_scheduled_in_folder(void);
int ui_scheduled_count(void);
int ui_scheduled_items(void);
int ui_scheduled_handle_key(enum ui_key key);
void ui_scheduled_focus(int focused);
void ui_scheduled_page_focus(int focused_page);

lv_obj_t *ui_learning_create(lv_obj_t *screen);
void ui_learning_show_capture(lv_obj_t *overlay, int seconds, const char *problem,
  uint32_t colour_in_use);
void ui_learning_show(lv_obj_t *overlay, enum ui_key key, int step, int steps,
  int skippable);

void ui_subtitles_create(lv_obj_t *screen);
int ui_subtitles_handle_key(enum ui_key key, enum ui_media media);
int ui_subtitles_offered(void);
void ui_subtitles_expect(int offered);
int ui_subtitles_open_sheet(enum ui_media media);
void ui_subtitles_close_sheet(void);
int ui_subtitles_sheet_open(void);
void ui_subtitles_place(int bottom, int allowed);
int ui_subtitles_on(void);
int ui_subtitles_prefer_description(void);
void ui_subtitles_set_on(int enabled);
void ui_subtitles_set_prefer_description(int enabled);
void ui_settings_show_subtitles(void);
const struct ui_subtitle_style *ui_subtitles_style(void);
void ui_subtitles_set_style(const struct ui_subtitle_style *style);
const char *ui_subtitles_sheet_title(void);
lv_obj_t *ui_subtitles_preview_create(lv_obj_t *parent, int width);

lv_obj_t *ui_help_create(lv_obj_t *screen);
void ui_update_create(lv_obj_t *screen);
void ui_resolution_confirm_create(lv_obj_t *screen);
int ui_resolution_confirm_handle_key(enum ui_key key);
int ui_address_confirm_showing(void);
void ui_address_answer(int keep);
void ui_settings_answer_resolution(int keep);
void ui_picture_rate_create(lv_obj_t *page);
void ui_picture_rate_refresh(int focused_row);
void ui_picture_rate_choose(int row);
int ui_picture_rate_row(void);
const char *ui_picture_rate_summary(void);
const char *ui_picture_rate_name(enum ui_picture_rate rate);
void ui_four_three_create(lv_obj_t *page);
void ui_four_three_refresh(int focused_row);
void ui_four_three_choose(int row);
int ui_four_three_row(void);
const char *ui_four_three_summary(void);
void ui_update_prompt_show(void);
int ui_update_prompt_showing(void);
enum ui_update_answer ui_update_prompt_handle_key(enum ui_key key);
void ui_updating_show(void);
void ui_restarting_show(void);
void ui_updating_hide(void);
int ui_updating_showing(void);
int ui_reminder_count(void);
const struct ui_reminder *ui_reminder_at(int index);
void ui_request_reminder(enum ui_reminder_action action, const struct ui_reminder *reminder);
void ui_guide_reminders_changed(void);
void ui_scheduled_reminders_changed(void);

int ui_key_guard_running(uint32_t shown_at);
int ui_notice_holds_keys(void);
int ui_clash_prompt_holds_keys(void);
int ui_live_clash_holds_keys(void);
int ui_update_prompt_holds_keys(void);
int ui_pair_holds_keys(void);
int ui_up_next_holds_keys(void);
void ui_notice_create(lv_obj_t *screen);
int ui_notice_handle_key(enum ui_key key);
int ui_clash_handle_key(enum ui_key key);
void ui_notice_hide_all(void);
int ui_notice_holds(enum ui_notice_kind kind);
const char *ui_notice_title(void);

lv_obj_t *ui_sleep_create(lv_obj_t *screen);
int ui_sleep_sheet_open(void);
int ui_sleep_handle_key(enum ui_key key);
void ui_sleep_close(void);
int ui_sleep_minutes(void);
const char *ui_sleep_summary(void);
const char *ui_sleep_choice_title(int index);
int ui_sleep_choice_minutes(int index);
void ui_sleep_choose(int minutes);
void ui_settings_show_sleep_timer(void);

void ui_help_show(enum ui_help_page page, int tv_behind_menu);
void ui_help_hide(void);
int ui_help_fits(void);
int ui_help_showing(void);

#define UI_ROW_POOL_SPARE 2

struct ui_row_pool {
  lv_obj_t *holder;
  lv_obj_t *spacer;
  int pitch;
  int gap;
  int rows;
  int top;
  int glide;
  int shown;
  int count;
};

struct ui_scroll_span {
  int from;
  int to;
  int view;
  int total;
};

void ui_scroll_set_animated(int on);
void ui_scroll_to_y(lv_obj_t *container, int y);
void ui_scroll_span_into_view(lv_obj_t *container, int top, int bottom);
void ui_scroll_row_into_view(lv_obj_t *container, lv_obj_t *row);
void ui_scroll_row_into_view_now(lv_obj_t *container, lv_obj_t *row);

struct ui_scroll_rows {
  lv_obj_t *container;
  int first_child;
  int count;
  int row_height;
  int (*top_of)(int index);
};

int ui_scroll_page(const struct ui_scroll_rows *rows, int row, int step);
void ui_scroll_hint_view(void);
void ui_scroll_refit(void);
int ui_scroll_hinted(lv_obj_t *scroller);
void ui_scroll_hint_adopt(lv_obj_t *scroller);
void ui_row_pool_create(struct ui_row_pool *pool, lv_obj_t *parent, int rows, int row_height,
  int gap);
void ui_row_pool_place(struct ui_row_pool *pool, int x, int y, int width, int shown_rows);
int ui_row_pool_slots(const struct ui_row_pool *pool);
int ui_row_pool_slot_y(const struct ui_row_pool *pool, int slot);
int ui_row_pool_index(const struct ui_row_pool *pool, int slot);
void ui_row_pool_glide(struct ui_row_pool *pool);
void ui_row_pool_show(struct ui_row_pool *pool, int top);
void ui_row_pool_show_list(struct ui_row_pool *pool, int top, int count);
void ui_scroll_thumb_follow(lv_obj_t *scroller, struct ui_scroll_span span, int animated);
void ui_scroll_thumb_adopt(lv_obj_t *scroller);
int ui_scroll_thumb_shown(void);
lv_obj_t *ui_scroll_thumb_track(void);
void ui_scroll_thumb_set_hides(int hides);
int ui_scroll_thumb_hides(void);
void ui_scroll_thumb_set_inset(int design_px);
void ui_scroll_thumb_hide(void);

#endif
