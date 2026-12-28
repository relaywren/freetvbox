#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_clock.h"
#include "ui_guide_internal.h"
#include "ui_internal.h"
#include "ui_kids_screens.h"
#include "ui_media_internal.h"
#include "ui_remote_buttons.h"
#include "ui_ad_marks.h"
#include "ui_banner_motion.h"
#include "ui_backtrack_rules.h"
#include "ui_seek_picture.h"
#include "ui_tempo.h"
#include "ui_wrap_rules.h"
#include "ui_pip_rules.h"
#include "ui_playback.h"
#include "ui_playback_rules.h"
#include "ui_radio_rules.h"
#include "own_stream_rules.h"
#include "recording_rules.h"
#include "ui_reset.h"
#include "ui_agent.h"
#include "ui_kids.h"
#include "ui_kids_intro.h"
#include "fonts.h"
#include "ui_clash_internal.h"

#define BANNER_CHIP_GAP ui_px(12)
#define RAIL_WIDTH ui_px(220)
#define RAIL_ITEM_HEIGHT ui_px(56)
#define RAIL_ITEM_GAP ui_px(8)
#define COMPACT_RAIL_ITEM_HEIGHT ui_px(52)
#define COMPACT_RAIL_ITEM_GAP ui_px(6)
#define TIGHT_RAIL_ITEM_HEIGHT ui_px(46)
#define TIGHT_RAIL_ITEM_GAP ui_px(4)
#define RAIL_HINT_ROWS 4
#define RAIL_HINT_CLEARANCE ui_px(24)
#define MAX_ROWS 1000
#define BANNER_WIDTH ui_px(720)
#define BANNER_HEIGHT ui_px(140)
#define BANNER_HINT_MARGIN ui_px(15)
#define BANNER_BAR_ROOM ui_px(31)
#define BANNER_BAR_GAP ui_px(10)
#define LIVE_LINE_STEP ui_px(56)
#define ON_DEMAND_LINE_STEP ui_px(34)
#define ON_DEMAND_HEADER (BANNER_HEIGHT - 2 * BANNER_PAD_Y - PROGRESS_ROOM)
#define BANNER_INNER_WIDTH (BANNER_WIDTH - 2 * BANNER_PAD_X)
#define BANNER_PAD_X ui_px(28)
#define GLYPH_SIZE ui_px(24)
#define GLYPH_GAP ui_px(12)
#define TIME_WIDTH ui_px(170)
#define PROGRESS_HEIGHT ui_px(4)
#define PROGRESS_STEPS 1000
#define BANNER_SHOW_MS 5000
#define SLOW_START_MS 5000
#define SLOW_PICTURE_MS 2000
#define BANNER_TEXT_X ui_px(80)
#define WORDMARK_MUTE_DELAY_MS 3000
#define NUMBER_ENTRY_MS 1500
#define NUMBER_ENTRY_DIGITS 3
#define MAX_SPEED 16
#define WORDMARK_MUTE_MS 1000
#define WELCOME_SKIP_BACK_SECONDS 10
#define WELCOME_SKIP_FORWARD_SECONDS 30
#define VOLUME_SHOW_MS 2500
#define VOLUME_WIDTH ui_px(360)
#define VOLUME_HEIGHT ui_px(96)
#define SCANNING_TEXT "Scanning for channels"
#define RADIO_NO_PAUSE_TEXT "Radio can't be paused"
#define DISK_FULL_NO_PAUSE_TEXT "Live TV can't be paused. The disk is full."
#define PIP_NO_PAUSE_TEXT "Close picture in picture to pause"
#define PIP_NO_RADIO_TEXT "Radio can't play in picture in picture"
#define PIP_LOCKED_TEXT "Locked channels can't play in picture in picture"
#define PIP_OFFER_TEXT "Picture in picture"
#define RADIO_NO_RECORD_TEXT "Radio can't be recorded"
#define STREAM_NO_RECORD_TEXT "Internet streams can't be recorded"
#define RECORDING_NO_SIGNAL_TEXT "No signal for this recording"
#define STREAM_NO_PAUSE_TEXT "Internet streams can't be paused"
#define PIP_NO_STREAM_TEXT "This channel can't play in picture in picture"
#define STREAM_DETAIL_TEXT "Internet stream"
#define BANNER_GLOBE_SIZE ui_px(19)
#define BANNER_GLOBE_GAP ui_px(10)
#define NO_PROGRAMME_TEXT "No programme information for this channel"
#define NOW_PREFIX "Now: "
#define TOAST_Y ui_px(36)
#define TV_WAIT_LIMIT_MS 90000
#define TOAST_TEXT_WIDTH ui_px(640)
#define TOAST_LINE_WIDTH ui_px(920)
#define TOAST_GAP ui_px(12)
#define CAPTION_GAP ui_px(16)
#define SEEK_PICTURE_GAP ui_px(12)
#define CAPTION_LIFT (SCREEN_HEIGHT * 5 / 100)
#define HINT_STACK_GAP ui_px(2)
#define HINT_SIDE_GAP ui_px(20)
#define HINT_ROW_HEIGHT ui_px(26)
#define BANNER_PAD_Y ui_px(20)
#define PROGRESS_ROOM ui_px(16)
#define RECORD_DISK_FLOOR_GB 4.0
#define RECORD_PRESS_GAP_MS 800
#define LAST_MINUTE_SECONDS 60
#define NEXT_SHOW_SOON_SECONDS 300
#define AD_PILL_HEIGHT ui_px(56)
#define AD_PILL_PAD_X ui_px(24)
#define AD_PILL_TEXT "Ad break · OK to skip"
#define LIVE_MENU_DIM_PERCENT 94
#define SETTINGS_UNLOCK_IDLE_MS (10 * 60 * 1000)
#define LIVE_INFO_WIDTH ui_px(1000)
#define LIVE_INFO_SYNOPSIS_LINES 4
#define NARROW_SYNOPSIS_LINES 6
#define LIVE_INFO_GAP ui_px(16)
#define LIVE_INFO_BOTTOM_PAD ui_px(8)
#define LIVE_INFO_SHOW_MS 30000
#define LIVE_INFO_MOTION_MS 280
#define LIVE_DETAILS_SETTLE_MS 2000
#define LIVE_DETAILS_POLL_MS 250
#define LIVE_DETAILS_HOLD_MS 500

enum section {
  SECTION_LIVE,
  SECTION_GUIDE,
  SECTION_RECORDINGS,
  SECTION_GAMES,
  SECTION_KIDS,
  SECTION_SETTINGS,
  SECTION_COUNT
};
enum area { AREA_RAIL, AREA_CONTENT };
enum live_sheet { LIVE_SHEET_NONE, LIVE_SHEET_STOP, LIVE_SHEET_LENGTH, LIVE_SHEET_FINISHED,
  LIVE_SHEET_CLASH };

struct ui_fonts ui_fonts;

struct rail_entry {
  enum section section;
  int radio;
  const char *name;
};

static const struct rail_entry rail_entries[] = {
  {SECTION_LIVE, 0, "Live TV"}, {SECTION_GUIDE, 0, "Guide"},
  {SECTION_RECORDINGS, 0, "Recordings"}, {SECTION_LIVE, 1, "Radio"},
  {SECTION_GAMES, 0, "Games"}, {SECTION_KIDS, 0, "Kids"},
  {SECTION_SETTINGS, 0, "Settings"},
};
#define HEADER_STATUS_PARTS 4
#define RAIL_COUNT ((int)(sizeof rail_entries / sizeof rail_entries[0]))
static const char *const key_names[UI_KEY_COUNT] = {
  [UI_KEY_UP] = "Up", [UI_KEY_DOWN] = "Down", [UI_KEY_LEFT] = "Left", [UI_KEY_RIGHT] = "Right",
  [UI_KEY_OK] = "OK", [UI_KEY_BACK] = "Back", [UI_KEY_VOLUME_UP] = "Volume up",
  [UI_KEY_VOLUME_DOWN] = "Volume down", [UI_KEY_MUTE] = "Mute", [UI_KEY_TEXT] = "Text",
  [UI_KEY_EXIT] = "Exit",
};

static lv_obj_t *menu;
static lv_obj_t *wordmark;
static int title_fades = 1;
static lv_obj_t *live_menu_hint;
static lv_obj_t *pip_list_hint;
static const char *pip_list_offer;
static int pip_marked_number = -1;
static int pip_open;
static int pip_other = -1;
static int pip_focus_window;
static int pip_corner = UI_PIP_DEFAULT_CORNER;
static int pip_unavailable;
static struct ui_pip_handlers pip_handlers;
static int live_behind_menu;
static int live_menu_dim_percent = LIVE_MENU_DIM_PERCENT;
static const char *live_menu_hint_key = "Stop";
static const char *live_menu_hint_text = "Stop TV";
static lv_obj_t *volume_box;
static lv_obj_t *volume_label;
static lv_obj_t *volume_value;
static lv_obj_t *volume_bar;
static lv_timer_t *volume_timer;
static lv_obj_t *banner;
static lv_obj_t *banner_number;
static lv_obj_t *banner_name;
static lv_obj_t *banner_detail;
static lv_obj_t *banner_glyph;
static enum ui_glyph banner_mark;
static lv_obj_t *banner_time;
static lv_obj_t *banner_progress;
enum banner_hint { BANNER_HINT_SUBTITLES, BANNER_HINT_RECORD, BANNER_HINT_STOP, BANNER_HINT_INFO };
struct banner_hint_slot {
  lv_obj_t *box;
  char text[UI_TEXT];
  int wanted;
};
static struct banner_hint_slot banner_hints[UI_BANNER_HINTS];
static lv_obj_t *banner_spinner;
static lv_obj_t *banner_recording;
static lv_timer_t *slow_start_timer;
static lv_timer_t *slow_picture_timer;
static int picture_waits;
static int banner_header_height;
static char banner_name_full[UI_LONG_TEXT * 2];
static char banner_detail_full[UI_LONG_TEXT * 2];
static int player_paused;
static lv_obj_t *ad_pill;
static int ad_break_end = -1;
static int progress_position;
static int progress_length;
static int recording_no_signal;
static lv_timer_t *banner_timer;
static ui_play_fn play_handler;
static ui_stop_fn stop_handler;
static ui_pause_fn pause_handler;
static ui_speed_fn speed_handler;
static struct ui_timeshift timeshift;
static uint32_t tv_asked_at;
static char started_over_title[UI_LONG_TEXT];
static int started_over_behind;
static int64_t recording_starts[MAX_ROWS];
static int64_t recording_begans[MAX_ROWS];
static ui_skip_fn skip_handler;
static void (*welcome_video_handler)(void);
static int welcome_playing;
static int welcome_paused;
static ui_recording_fn recording_handler;
static ui_live_record_fn live_record_handler;
static ui_live_record_clash_fn live_record_clash_handler;
static int record_hint_names_state;
static int record_flash_feedback;
static uint32_t live_clash_shown_at;
static uint32_t last_record_press_ms;
static uint32_t last_recording_stop_ms;
static int disk_known;
static double disk_free_gb;
static double disk_total_gb;
static int disk_failing;
static enum live_sheet live_sheet;
static struct ui_live_show sheet_show;
static char sheet_recording_uuid[UI_TEXT];
static int sheet_channel_number;
static struct ui_live_record_clash shown_clash;
static int manual_channel_number = -1;
static int64_t manual_stop;
static int asked_channel_number = -1;
static int chosen_recording;
static enum ui_recording_action chosen_action;
static int playback_speed = 1;
static int last_channel = -1;
static char number_entry[NUMBER_ENTRY_DIGITS + 1];
static lv_obj_t *number_label;
static lv_timer_t *number_timer;
static enum ui_media watched_media;
static char watched_file_key[UI_UNLOCK_KEY_SIZE];
static int recording_count;
static ui_recording_fn deleted_handler;
static char recording_titles[MAX_ROWS][UI_LONG_TEXT];
static char recording_details[MAX_ROWS][UI_LONG_TEXT];
static char recording_uuids[MAX_ROWS][UI_TEXT];
static char recording_channels[MAX_ROWS][UI_TEXT];
static int recording_ratings[MAX_ROWS];
static int recording_blocked[MAX_ROWS];
static int playback_locked;
static char watched_recording_uuid[UI_TEXT];
static char watched_recording_title[UI_LONG_TEXT];
static char watched_recording_channel[UI_TEXT];
static int watched_recording_rating;
static int watched_recording_blocked;
static int banner_programme;
static int live_info_open;
static int live_info_closing;
static int live_info_replaced;
static int live_info_full_height;
static struct ui_live_info_view live_info_view;
static uint32_t live_info_event;
static char live_info_when[UI_LONG_TEXT];
static char live_info_next[UI_LONG_TEXT * 2];
static char live_info_title[UI_LONG_TEXT];
static char live_info_subtitle[UI_LONG_TEXT * 2];
static char live_info_synopsis[UI_LONG_TEXT * 4];
static lv_timer_t *live_info_hold_timer;
static uint32_t live_info_held_event;
static int prefetch_channel = -1;
static uint32_t prefetch_event;
static uint32_t prefetch_seen_at;
static int prefetch_sent;
static lv_obj_t *banner_chip;
static int watching;
static int watched_channel;
static char watched_now[UI_LONG_TEXT];
static int channel_count;
static char channel_numbers[MAX_ROWS][UI_TEXT];
static char channel_names[MAX_ROWS][UI_TEXT * 2];
static char channel_now[MAX_ROWS][UI_LONG_TEXT];
static char channel_next[MAX_ROWS][UI_LONG_TEXT];
static int64_t channel_now_start[MAX_ROWS];
static int64_t channel_now_stop[MAX_ROWS];
static int64_t live_now;
static enum ui_definition channel_definitions[MAX_ROWS];
static int channel_favourites[MAX_ROWS];
static int channel_recording[MAX_ROWS];
static char channel_uuids[MAX_ROWS][UI_CHANNEL_UUID_SIZE];
static int channel_ratings[MAX_ROWS];
static int channel_blocked[MAX_ROWS];
static int channel_hidden[MAX_ROWS];
static int channel_subtitles[MAX_ROWS];
static int channel_radio[MAX_ROWS];
static int radio_list;
static int radio_count;
static int list_focus_numbers[2] = {-1, -1};
static int guide_radio;
struct favourites_return {
  enum section section;
  int radio_list;
  int guide_radio;
};
static struct favourites_return favourites_return;
static int favourites_return_pending;
static int radio_tab_on_guide;
static int radio_tabs_focused;
static lv_obj_t *radio_tab_bar;
static lv_obj_t *radio_tab_boxes[2];
static lv_obj_t *radio_tab_labels[2];
static int ranks_before_lift[MAX_ROWS];
static int lifted_channel = -1;
static ui_favourite_fn favourite_handler;
static ui_favourite_order_fn favourite_order_handler;
static enum ui_channel_filter channel_filter;
static int shown_channels[MAX_ROWS];
static int shown_count;
static int chosen_channel;
static lv_obj_t *rail_items[RAIL_COUNT];
static lv_obj_t *panels[SECTION_COUNT];
static lv_obj_t *clock_label;
static lv_obj_t *date_label;
static lv_obj_t *network_icon;
static lv_obj_t *learning_overlay;
static int capture_showing;
static int capture_seconds;
static enum ui_key capture_key;
static ui_update_answer_fn update_answer_handler;
static lv_obj_t *toast;
static lv_obj_t *toast_label;
static lv_timer_t *toast_timer;
static int toast_of_agent;
static enum section section;
static enum area area;
static int settings_unlocked;
static int64_t settings_used_at;
static enum ui_place settings_wanted = UI_PLACE_SETTINGS;
static int rows[SECTION_COUNT];
static int games_menu;
static int radio_menu = 1;
static int kids_row;

static void load_fonts(void);
static void build_header(lv_obj_t *screen);
static void header_status_parts(lv_obj_t *parts[HEADER_STATUS_PARTS]);
static lv_obj_t *build_wordmark(lv_obj_t *parent);
static void mute_wordmark(void *row, int32_t amount);
static void start_wordmark_mute(int delay_ms);
static void cancel_wordmark_mute(void);
static void build_rail(lv_obj_t *screen);
static void build_help_hint(lv_obj_t *screen);
static int live_details_open(void);
static int handle_live_details_key(enum ui_key key);
static void open_live_details(void);
static enum ui_help_page help_page(void);
static void show_section(void);
static void end_welcome(void);
static void handle_welcome_key(enum ui_key key);
static void restyle_rail(void);
static void move_row(int delta);
static void page_live_list(int step);
static void activate_row(void);
static void build_toast(lv_obj_t *screen);
static void place_toast(void);
static void show_toast(const char *message);
static void show_toast_within(const char *message, int width);
static void answer_resolution_confirm(enum ui_key key);
static void clear_for_full_page(void);
static void answer_update_prompt(enum ui_key key);
static int notice_has_room(void);
static int menu_is_free(void);
static int something_plays(void);
static void hide_toast(lv_timer_t *timer);
static void fit_toast_to_menu(void);
static lv_obj_t *build_menu(lv_obj_t *screen);
static void build_banner(lv_obj_t *screen);
static void open_live_info(void);
static void request_live_info(void);
static void end_live_info_hold(lv_timer_t *timer);
static void cancel_live_info_hold(void);
static void release_live_info_hold(void);
static void prefetch_live_details(lv_timer_t *timer);
static int live_details_prefetchable(void);
static uint32_t watched_event_id(void);
static int handle_live_info_key(enum ui_key key);
static void close_live_info(void);
static void collapse_live_info(void);
static void collapse_on_timer(lv_timer_t *timer);
static void apply_banner_pose(const struct ui_banner_pose *pose);
static void banner_pose_arrived(void);
static int details_wanted(void);
static void replace_live_info(void);
static int hint_stack_height(int count);
static int wanted_hint_count(void);
static int wanted_hint_width(void);
static void describe_banner_goal(struct ui_banner_pose *goal);
static int banner_hint_top(int height);
static void place_banner_hints(const struct ui_banner_pose *pose);
static void show_banner_bar(const struct ui_banner_pose *pose);
static void place_banner_bar(int details);
static void shift_banner_header(const struct ui_banner_pose *pose);
static void want_hint(enum banner_hint hint, const char *key, const char *text);
static void shift_object(lv_obj_t *object, int across, int down);
static int banner_inset(void);
static int banner_line_step(void);
static int eased(int from, int to, int amount);
static void restart_live_info_timer(lv_timer_cb_t callback, int ms);
static void expand_banner(int progress);
static void fill_live_info_view(void);
static int live_info_rest_hinted(void);
static int live_info_view_possible(void);
static int banner_text_x(void);
static int banner_inner_width(void);
static void build_ad_pill(lv_obj_t *screen);
static void refresh_ad_pill(void);
static int ad_pill_showing(void);
static void skip_ad_break(void);
static void show_ads_skipped(int seconds);
static void build_volume(lv_obj_t *screen);
static void hide_volume(lv_timer_t *timer);
static void start_watching(enum ui_media media);
static void stop_watching(void);
static void show_menu_over_live(void);
static int guide_focused(void);
static void return_to_live_list(void);
static void jump_to_watched_row(void);
static void resume_live(void);
static void stop_live_behind_menu(void);
static void style_menu_backdrop(void);
static void build_live_menu_hint(lv_obj_t *screen);
static void relabel_live_menu_hint(void);
static int sleep_key_acts(void);
static const char *menu_sound_for(enum ui_key key);
static int handle_live_behind_menu_key(enum ui_key key);
static void show_banner(enum ui_glyph glyph, const char *detail, int auto_hide);
static void hide_banner(lv_timer_t *timer);
static void cancel_banner_timer(void);
static void show_slow_start(lv_timer_t *timer);
static void clear_start_activity(void);
static void await_picture(void);
static void show_slow_picture(lv_timer_t *timer);
static void hide_banner_later(void);
static void layout_banner(void);
static void fit_banner_label(lv_obj_t *label, const char *full);
static void fit_banner_label_to(lv_obj_t *label, const char *full, int width);
static void place_banner_chip(int detail_x, int detail_y, int body_line);
static enum ui_rating banner_rating(void);
static void refresh_progress(void);
static void refresh_on_demand_progress(void);
static void show_banner_hint(int shown);
static void place_caption(void);
static void place_caption_text(void);
static void refresh_seek_picture(void);
static int banner_showing(void);
static int stop_hinted(void);
static int open_subtitles_sheet(void);
static int progress_shown(void);
static enum ui_glyph current_glyph(void);
static enum ui_glyph speed_glyph(int speed);
static void format_clock(int seconds, char *out, size_t size);
static void refresh_live_progress(void);
static void mark_recording_rows(void);
static void press_record(int channel_number, int64_t moment, int from_list);
static void record_from_menu(void);
static int handle_live_sheet_key(enum ui_key key);
static int64_t watched_moment(void);
static int watched_channel_number(void);
static int recording_of_programme(int channel_number, int64_t start);
static void start_over_live(int channel_number, int64_t start);
static int take_started_over(const struct ui_timeshift *next, char *out, size_t size);
static int live_show_of(int channel_number, int64_t moment, struct ui_live_show *show);
static int manual_recording_on(int channel_number);
static const char *record_hint_text(void);
static const char *live_banner_detail(void);
static void begin_playback(int was_playing);
static void expect_progress(enum ui_media media);
static int recording_start_place(const struct ui_recording *recording);
static void play_watched(void);
static enum ui_lock_reason watched_lock_reason(void);
static void watched_lock_key(char *out, size_t size);
static void describe_watched_lock(enum ui_lock_reason reason, struct ui_lock_view *view,
  char *title, char *detail, size_t size);
static void lock_watched(enum ui_lock_reason reason);
static void ask_watched_pin(void);
static int tv_waits(void);
static void give_up_waiting_tv(const char *message);
static void end_long_wait_for_tv(void);
static void watched_pin_answered(int passed);
static int handle_locked_key(enum ui_key key);
static void note_watched_recording(int index);
static void refresh_watched_recording(void);
static void describe_live_lock_detail(int index, char *out, size_t size);
static int lock_view_stale(enum ui_lock_reason reason);
static void end_watched_lock(void);
static void recheck_watched_lock(void);
static void record_now(const struct ui_live_show *show, int from_list);
static void record_series(const struct ui_live_show *show, int from_list);
static void record_next(const struct ui_live_show *show, int from_list);
static void confirm_live_stop(const struct ui_live_show *show, int channel_number);
static void ask_record_length(int channel_number);
static void explain_finished(const struct ui_live_show *show, int channel_number);
static void answer_live_sheet(int choice);
static void answer_stop(int choice);
static void answer_clash(int choice);
static void stop_manual_recording(int channel_number);
static void stop_live_recording(const struct ui_live_show *show, int channel_number,
  int cancel_series);
static int press_stop_on_recording(void);
static int stop_repeated(enum ui_key key);
static const char *recording_disk_refusal(void);
static void answer_length(int choice);
static void answer_finished(int choice);
static void record_feedback(const char *state, const char *title, int from_list);
static void format_until(int64_t moment, const char *before, char *out, size_t size);
static const char *channel_name_of_number(int number);
static void mark_channel_recording(int number, int recording);
static int watched_recording_in_progress(void);
static int watched_channel_recording(void);
static int watched_show_records(void);
static int booked_show_records(int channel_number, int64_t moment, struct ui_live_show *show);
static int next_show_records(int channel_number);
static const struct ui_recording *other_recording_on(int channel_number);
static void confirm_other_stop(const struct ui_recording *recording, int channel_number);
static void stop_other_recording(void);
static void place_banner_recording(int recording, int text_x, int name_y);
static void handle_watching_key(enum ui_key key);
static int has_exit_target(void);
static void handle_menu_shortcut(enum ui_key key);
static void handle_recording_key(enum ui_key key);
static int leaves_watching(enum ui_key key);
static void handle_live_key(enum ui_key key);
static void zap(int delta);
static int handle_pip_key(enum ui_key key);
static void log_pip_key(enum ui_key key);
static int tune_pip(int index);
static void open_pip_from_row(void);
static void move_pip_focus(void);
static void swap_pip(void);
static void turn_pip_corner(int step);
static void close_pip_window(void);
static void forget_pip(void);
static int pip_window_channel(void);
static int pip_big_channel(void);
static int channel_locked(int index);
static void refresh_pip_view(void);
static void refresh_pip_offer(void);
static void label_watched_channel(void);
static void tune_channel(int index);
static void type_digit(int digit);
static void finish_number(lv_timer_t *timer);
static void close_live_overlays(void);
static void cancel_number_entry(void);
static void build_number_entry(lv_obj_t *screen);
static int channel_index_of(const char *number);
static int focused_channel_number(void);
static void show_filtered_channels(int focused_number);
static void fill_filtered_channels(int focused_number);
static int channel_shown(int index);
static int nearest_shown_row(int number);
static int favourites_key(enum ui_key key);
static void rank_favourites(void);
static int lift_survives(const struct ui_channel *channels, int count);
static int step_channel(int from, int delta);
static int index_of_rank(int rank);
static void set_favourites_only(int radio, int only);
static void open_favourites_page(int radio);
static void place_rail_hints(void);
static int pip_offered_on_row(void);
static void mark_window_row(void);
static void place_volume(void);
static void place_banner_side(void);
static int live_info_width(void);
static int synopsis_lines(void);
static int open_text_x(void);
static void refresh_pip_label(void);
static int favourites_key_acts(void);
static int same_kind_neighbour(int rank, int delta);
static void set_guide_radio(int radio);
static void open_guide(int radio);
static int guide_key_radio(void);
static void build_radio_tabs(lv_obj_t *menu);
static int radio_tabs_shown(void);
static void render_radio_tabs(void);
static int radio_tabs_take_key(enum ui_key key, int in_rail);
static int radio_content_at_top(void);
static void show_radio_tab(int guide);
static int favourites_kind(void);
static int shown_row_of(int index);
static void show_empty_channels(void);
static int digit_of(enum ui_key key);
static void change_speed(int direction);
static void resume_normal_speed(void);
static const char *no_pause_text(void);
static void pause_live(void);
static void rewind_live(void);
static void fast_forward_live(void);
static int live_shifted(void);
static void describe_pause(char *out, size_t size);
static void skip(int seconds);
static int owns_focus(enum section page);
static int page_handle_key(enum section page, enum ui_key key);
static int games_shortcut(enum ui_key key);
static int recordings_shortcut(enum ui_key key);
static int guide_shortcut(enum ui_key key);
static int list_page_shortcut(enum ui_key key);
static int search_key_acts(enum ui_key key);
static int typing_in_settings(void);
static int typing_address(void);
static int typing_in_scheduled(void);
static void submit_text_field(enum ui_text_kind kind);
static void page_focus(enum section page, int focused);
static enum section section_of_place(enum ui_place place);
static int settings_locked(void);
static int on_game_cover(void);
static void play_over_current_screen(enum ui_place place);
static void open_kids_screen(void);
static int in_settings_content(void);
static int settings_page_locked(void);
static void open_place(enum ui_place place);
static void handle_key(enum ui_key key);
static void ask_for_settings_pin(enum ui_place place);
static void open_unlocked_settings(int passed);
static void open_inside_section(enum ui_place place);
static int game_place(enum ui_place place);
static int screensaver_allowed(void);
static void cover_menu(int covered);
static int rail_entry_shown(int index);
static int current_rail_entry(void);
static void move_rail(int step);
static void show_radio_list(int radio);
static void place_rail(void);
static int rail_clears_hints(int count, int height, int gap);
static int channel_listed(int index, int radio);
static int watching_radio(void);
static int listening_to_file(void);
static void fill_music_view(struct ui_radio_view *view);
static int on_demand(void);
static int file_allowed(void);
static void handle_file_key(enum ui_key key);
static int radio_index(int number);
static void refresh_radio_screen(void);
static void fill_radio_view(struct ui_radio_view *view);
static int handle_game_key(enum ui_key key);

static struct ui_stream_now stream_now;
static lv_obj_t *banner_globe;

static void follow_moved_channels(const struct ui_channel *channels, int count);
static int moved_index(int from, const struct ui_channel *channels, int count, int missing);
static int watched_stream_deleted(const struct ui_channel *channels, int count);
static int is_stream(int index);
static enum ui_lock_reason stream_lock_reason(int index);
static void forget_stream_unlock(int next_channel);
static int stream_silent_now(void);
static void refresh_stream_screen(void);
static void count_own_streams(void);
static void fill_stream_title(int index);
static void mark_stream_rows(void);
static int place_banner_globe(int name_x, int name_y, int room);
static int index_of_number(int number);
static const char *stream_title_of(int index);
static int focused_number_after(const struct ui_channel *channels, int count);

static enum ui_agent_screen watched_page(void);
static enum ui_agent_screen rail_page(void);
static enum ui_agent_screen guide_page(void);
static enum ui_agent_screen recordings_page(void);
static void ask_pause(int paused);
static void show_playback(void);
static void ask_speed(int speed);
static void ask_skip(int seconds);
static void describe_file(struct ui_now_playing *out);
static void describe_recording(struct ui_now_playing *out);
static void describe_channel(struct ui_now_playing *out);

void ui_create(void) {
  load_fonts();
  lv_obj_t *screen = lv_screen_active();
  lv_obj_set_style_bg_color(screen, lv_color_hex(COLOUR_BG), 0);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
  lv_obj_set_scrollbar_mode(screen, LV_SCROLLBAR_MODE_OFF);
  lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
  ui_radio_create(screen);
  ui_stream_silent_build(screen);
  ui_parental_build(screen);
  menu = build_menu(screen);
  build_header(menu);
  build_rail(menu);
  build_help_hint(menu);
  build_live_menu_hint(menu);
  panels[SECTION_LIVE] = ui_list_create(menu, SCANNING_TEXT);
  ui_favourites_create(menu);
  panels[SECTION_GUIDE] = ui_guide_create(menu);
  build_radio_tabs(menu);
  panels[SECTION_RECORDINGS] = ui_recordings_create(menu);
  panels[SECTION_GAMES] = ui_games_create(menu);
  panels[SECTION_SETTINGS] = ui_settings_create(menu);
  panels[SECTION_KIDS] = ui_kids_create(menu);
  build_banner(screen);
  ui_live_info_create(banner);
  lv_timer_create(prefetch_live_details, LIVE_DETAILS_POLL_MS, NULL);
  build_ad_pill(screen);
  ui_seek_picture_create(screen);
  ui_subtitles_create(screen);
  ui_up_next_create(screen);
  ui_slideshow_create(screen);
  ui_media_sheet_create(screen);
  ui_welcome_page_create(screen);
  build_volume(screen);
  build_number_entry(screen);
  build_toast(screen);
  learning_overlay = ui_learning_create(screen);
  ui_games_create_stage(screen);
  ui_help_create(screen);
  ui_sleep_create(screen);
  ui_confirm_create(screen);
  ui_extra_time_create(screen);
  ui_live_record_create(screen);
  ui_update_create(screen);
  ui_notice_create(screen);
  ui_still_there_create();
  ui_resolution_confirm_create(screen);
  ui_screensaver_create(screensaver_allowed, cover_menu);
  show_section();
}

void ui_update(const struct ui_status *status) {
  ui_clock_catch_up();
  ui_screensaver_set_tv_off(status->sensors.cec_reply == UI_CEC_TV_STANDBY);
  lv_label_set_text(clock_label, status->clock);
  lv_label_set_text(date_label, status->date);
  const int clock_known = strcmp(status->clock, "--:--") != 0;
  ui_menu_title_set_clock(status->now, clock_known);
  ui_network_update(&status->network, clock_label);
  ui_parental_set_clock(status->now, clock_known);
  ui_status_update(status);
  ui_settings_refresh_status();
  ui_settings_show_version(status->version);
  ui_settings_update_network(&status->network);
  ui_settings_update_tuner_app(status->outside_app_stream);
  ui_recordings_set_disk(status->disk_free_gb);
  disk_known = 1;
  disk_free_gb = status->disk_free_gb;
  disk_total_gb = status->disk_total_gb;
  disk_failing = ui_disk_concern(&status->sensors) == UI_DISK_CONCERN_FAILING;
  ui_recordings_set_clock(status->now);
  ui_guide_set_clock(status->now, status->clock_24_hour);
  ui_scheduled_set_clock(status->now, status->clock_24_hour);
  live_now = status->now;
  refresh_live_progress();
  recheck_watched_lock();
  end_long_wait_for_tv();
}

void ui_show_message(const char *message) {
  show_toast(message);
}

void ui_show_message_for(const char *message, int milliseconds) {
  show_toast(message);
  lv_timer_set_period(toast_timer, (uint32_t)milliseconds);
}

void ui_show_agent_message(const char *message, int milliseconds) {
  ui_show_message_for(message, milliseconds);
  toast_of_agent = 1;
}

int ui_box_message_showing(void) {
  return !toast_of_agent && !lv_obj_has_flag(toast, LV_OBJ_FLAG_HIDDEN);
}

void ui_show_refusal(const char *message) {
  ui_play_menu_sound("error");
  show_toast(message);
}

void ui_show_line_refusal(const char *message) {
  ui_play_menu_sound("error");
  show_toast_within(message, pip_open || !watching ? TOAST_TEXT_WIDTH : TOAST_LINE_WIDTH);
}

void ui_set_update_answer_handler(ui_update_answer_fn handler) {
  update_answer_handler = handler;
}

static int menu_typing(void) {
  return ui_settings_typing() || ui_scheduled_typing();
}

int ui_on_menu_screen(void) {
  return menu_is_free() && !ui_welcome_page_showing();
}

int ui_welcome_page_has_room(void) {
  if (ui_welcome_page_showing()) return !something_plays();
  return menu_is_free() && !something_plays() && !ui_pair_showing() && !ui_uninstall_showing() &&
    !ui_reset_running() && !ui_search_showing() && !ui_clash_open() && !ui_voice_busy() &&
    !ui_voice_showing_results();
}

static int something_plays(void) {
  return ui_shows_video() || ui_game_playing() || ui_slideshow_showing() ||
    ui_kids_intro_showing() || ui_install_hold_showing() ||
    !lv_obj_has_flag(learning_overlay, LV_OBJ_FLAG_HIDDEN);
}

static int menu_is_free(void) {
  return !watching && !ui_kids_intro_showing() && !ui_slideshow_showing() && !welcome_playing && !ui_game_playing() && !ui_intro_playing() && !ui_help_showing() &&
    !ui_install_hold_showing() && !menu_typing() && !ui_pin_showing() &&
    lv_obj_has_flag(learning_overlay, LV_OBJ_FLAG_HIDDEN) && !ui_update_prompt_showing() &&
    !ui_updating_showing() && !ui_resolution_confirm_showing() &&
    ui_notice_shown() == UI_NOTICE_NONE && !ui_sleep_sheet_open() && !ui_confirm_open();
}

int ui_notice_allowed(void) {
  return !welcome_playing && notice_has_room();
}

int ui_player_stopped_can_show(void) {
  return notice_has_room() && !ui_pair_showing() && !ui_uninstall_showing() &&
    !ui_reset_running() && !ui_kids_intro_showing();
}

static int notice_has_room(void) {
  const int learning = !lv_obj_has_flag(learning_overlay, LV_OBJ_FLAG_HIDDEN);
  const int typing = !watching && menu_typing();
  return !ui_install_hold_showing() && !ui_intro_playing() && !learning && !typing &&
    !ui_update_prompt_showing() && !ui_pin_showing() && !ui_updating_showing() &&
    !ui_resolution_confirm_showing();
}

int ui_page_over_game(void) {
  return watching || ui_notice_shown() != UI_NOTICE_NONE || ui_page_over_notice();
}

int ui_page_over_notice(void) {
  return ui_pin_showing() || ui_pair_showing() || ui_kids_sheet_showing() || ui_clash_open() ||
    ui_live_record_open() || ui_resolution_confirm_showing() || ui_updating_showing() ||
    ui_install_hold_showing();
}

void ui_leave_stopped_player(void) {
  if (ui_kids_in_use()) {
    ui_kids_stop();
    return;
  }
  if (welcome_playing) end_welcome();
  ui_subtitles_close_sheet();
  close_live_overlays();
  ui_voice_hide();
  ui_stop_playing();
}

void ui_offer_update(void) {
  if (!ui_on_menu_screen()) return;
  ui_screensaver_stop();
  ui_update_prompt_show();
}

int ui_update_offered(void) {
  return ui_update_prompt_showing();
}

void ui_show_updating(void) {
  clear_for_full_page();
  ui_updating_show();
}

void ui_show_restarting(void) {
  clear_for_full_page();
  ui_stop_playing();
  ui_restarting_show();
}

void ui_restart_failed(void) {
  ui_updating_hide();
  ui_show_message("Freetvbox could not restart");
}

static void clear_for_full_page(void) {
  ui_screensaver_stop();
  ui_pin_cancel();
  ui_game_interrupt();
  if (ui_help_showing()) ui_help_hide();
}

static void answer_resolution_confirm(enum ui_key key) {
  const int for_address = ui_address_confirm_showing();
  const int answer = ui_resolution_confirm_handle_key(key);
  if (answer < 0) return;
  if (for_address) ui_address_answer(answer);
  else ui_settings_answer_resolution(answer);
}

static void answer_update_prompt(enum ui_key key) {
  const int going_back = ui_update_prompt_going_back();
  const enum ui_update_answer answer = ui_update_prompt_handle_key(key);
  if (going_back) {
    if (answer == UI_UPDATE_ANSWER_INSTALL) ui_settings_go_back();
    return;
  }
  if (answer != UI_UPDATE_ANSWER_PENDING && update_answer_handler) update_answer_handler(answer);
}

void ui_open_place(enum ui_place place) {
  open_place(place);
  ui_scroll_hint_view();
}

static void open_place(enum ui_place place) {
  if (place <= UI_PLACE_NONE || place >= UI_PLACE_COUNT) return;
  if (place == UI_PLACE_GAMES && !games_menu) place = UI_PLACE_GAMES_SETTINGS;
  if (place == UI_PLACE_KIDS && !kids_row) place = UI_PLACE_KIDS_SETTINGS;
  ui_close_overlays();
  if (place == UI_PLACE_KIDS) {
    open_kids_screen();
    return;
  }
  if (game_place(place) && !games_menu) {
    play_over_current_screen(place);
    return;
  }
  if (place == UI_PLACE_HELP) {
    ui_help_show(help_page(), live_behind_menu);
    return;
  }
  if (section_of_place(place) == SECTION_SETTINGS && ui_settings_pin_asked(place)) return;
  if (place == UI_PLACE_LIVE_TV && (watching || live_behind_menu) &&
    watched_media == UI_MEDIA_CHANNEL) {
    if (live_behind_menu) resume_live();
    else show_banner(current_glyph(), watched_now, 1);
    return;
  }
  if (watching) handle_watching_key(UI_KEY_MENU);
  section = section_of_place(place);
  if (section == SECTION_GUIDE) set_guide_radio(place == UI_PLACE_RADIO_GUIDE);
  radio_tabs_focused = 0;
  if (place == UI_PLACE_RADIO) radio_tab_on_guide = 0;
  if (place == UI_PLACE_RADIO_GUIDE) radio_tab_on_guide = 1;
  if (place == UI_PLACE_LIVE_TV || place == UI_PLACE_RADIO) {
    show_radio_list(place == UI_PLACE_RADIO);
  }
  area = AREA_CONTENT;
  show_section();
  open_inside_section(place);
  show_section();
  if (place == UI_PLACE_SCREENSAVER_PREVIEW) ui_screensaver_start();
}

void ui_close_overlays(void) {
  ui_confirm_hide();
  ui_screensaver_stop();
  ui_help_hide();
  ui_voice_hide();
  ui_search_hide();
  ui_media_cancel_waiting_start();
  ui_slideshow_close();
}

static void open_kids_screen(void) {
  if (watching) handle_watching_key(UI_KEY_MENU);
  ui_show_kids_row();
  ui_kids_open();
}

static void play_over_current_screen(enum ui_place place) {
  if (watching) handle_watching_key(UI_KEY_MENU);
  ui_games_play_built_in((int)(place - UI_PLACE_SNAKE));
}

void ui_settings_mark_unlocked(void) {
  settings_unlocked = 1;
  settings_used_at = ui_clock_ms();
}

void ui_settings_lock_again(void) {
  settings_unlocked = 0;
  ui_reset_forget();
  ui_uninstall_close();
  ui_confirm_hide();
}

int ui_settings_pin_asked(enum ui_place place) {
  if (!ui_settings_place_needs_pin(place) || !settings_locked()) return 0;
  ask_for_settings_pin(place);
  return 1;
}

static int settings_locked(void) {
  if (!ui_settings_lock_on()) return 0;
  const int idle = ui_clock_ms() - settings_used_at > SETTINGS_UNLOCK_IDLE_MS;
  if (settings_unlocked && idle) ui_settings_lock_again();
  return !settings_unlocked;
}

static int in_settings_content(void) {
  return !watching && !ui_game_playing() && section == SECTION_SETTINGS && area == AREA_CONTENT;
}

static int settings_page_locked(void) {
  return in_settings_content() && ui_settings_page_needs_pin() && settings_locked();
}

static void ask_for_settings_pin(enum ui_place place) {
  settings_unlocked = 0;
  ui_uninstall_close();
  settings_wanted = place;
  ui_pin_open(UI_PIN_OPEN_SETTINGS, open_unlocked_settings);
}

static void open_unlocked_settings(int passed) {
  if (!passed) return;
  ui_settings_mark_unlocked();
  ui_open_place(settings_wanted);
}

int ui_show_favourites_only(int only) {
  const int radio = favourites_kind();
  if (!ui_kind_favourites_count(radio)) return 0;
  ui_choose_favourites_only(radio, only);
  return 1;
}

enum ui_place ui_favourites_place(void) {
  return favourites_kind() ? UI_PLACE_FAVOURITE_STATIONS : UI_PLACE_FAVOURITES;
}

int ui_favourites_kind(void) {
  return favourites_kind();
}

int ui_open_programme(uint32_t event_id) {
  ui_open_place(UI_PLACE_GUIDE);
  return ui_guide_show_event(event_id);
}

int ui_watch_channel(int number) {
  char wanted[UI_TEXT];
  snprintf(wanted, sizeof wanted, "%d", number);
  const int index = channel_index_of(wanted);
  if (index < 0 || channel_hidden[index] || !play_handler) return 0;
  ui_close_overlays();
  tune_channel(index);
  return 1;
}

enum ui_start_over ui_start_over_offer(int channel_number, int64_t start, int64_t stop) {
  const int recording = recording_of_programme(channel_number, start);
  const struct ui_start_over_facts facts = {
    .start = start,
    .stop = stop,
    .now = ui_guide_now(),
    .playable = !ui_channel_number_radio(channel_number) && !playback_locked &&
      !ui_channel_number_blocked(channel_number),
    .channel_watched = (watching || live_behind_menu) && channel_number == watched_channel_number(),
    .kept_since = timeshift.kept_since,
    .recording_start = recording < 0 ? 0 : recording_starts[recording],
    .recording_began = recording < 0 ? 0 : recording_begans[recording],
  };
  return ui_start_over_choice(&facts);
}

int64_t ui_live_kept_since(void) {
  return timeshift.kept_since;
}

int ui_start_over(int channel_number, int64_t start, int64_t stop) {
  const enum ui_start_over offer = ui_start_over_offer(channel_number, start, stop);
  if (offer == UI_START_OVER_FROM_LIVE) start_over_live(channel_number, start);
  if (offer == UI_START_OVER_FROM_RECORDING) {
    ui_watch_recording(recording_of_programme(channel_number, start), UI_RECORDING_START_OVER);
  }
  return offer == UI_START_OVER_FROM_LIVE || offer == UI_START_OVER_FROM_RECORDING;
}

static int recording_of_programme(int channel_number, int64_t start) {
  char number[UI_TEXT];
  snprintf(number, sizeof number, "%d", channel_number);
  const int channel = channel_index_of(number);
  for (int i = 0; channel >= 0 && i < recording_count; i++) {
    if (!recording_begans[i] || strcmp(recording_channels[i], channel_names[channel])) continue;
    if (ui_start_over_records(recording_starts[i], recording_begans[i], start)) return i;
  }
  return -1;
}

static void start_over_live(int channel_number, int64_t start) {
  struct ui_live_show show;
  const int found = live_show_of(channel_number, start, &show) > 0;
  const int behind = timeshift.shifted ? timeshift.behind_seconds : 0;
  snprintf(started_over_title, sizeof started_over_title, "%s", found ? show.title : "");
  started_over_behind = (int)(ui_guide_now() - start);
  if (live_behind_menu) resume_live();
  if (playback_speed != 1) ask_speed(1);
  ask_skip(ui_start_over_skip_seconds(start, ui_guide_now(), behind));
}

static int take_started_over(const struct ui_timeshift *next, char *out, size_t size) {
  out[0] = 0;
  if (!started_over_behind) return 0;
  const int apart = abs(next->behind_seconds - started_over_behind);
  if (apart > UI_START_OVER_GRACE_SECONDS) return 0;
  if (started_over_title[0]) snprintf(out, size, "%s · ", started_over_title);
  started_over_behind = 0;
  return 1;
}

void ui_set_channels(const struct ui_channel *channels, int count) {
  if (count > MAX_ROWS) count = MAX_ROWS;
  if (watched_stream_deleted(channels, count)) ui_stop_live();
  const int focused_number = focused_number_after(channels, count);
  follow_moved_channels(channels, count);
  const int lift_kept = lift_survives(channels, count);
  int lifted_ranks[MAX_ROWS];
  memcpy(lifted_ranks, channel_favourites, sizeof lifted_ranks);
  for (int i = 0; i < count; i++) {
    snprintf(channel_numbers[i], sizeof channel_numbers[i], "%d", channels[i].number);
    snprintf(channel_names[i], sizeof channel_names[i], "%s", channels[i].name);
    snprintf(channel_now[i], sizeof channel_now[i], "%s", channels[i].now);
    snprintf(channel_next[i], sizeof channel_next[i], "%s", channels[i].next);
    channel_now_start[i] = channels[i].now_start;
    channel_now_stop[i] = channels[i].now_stop;
    channel_definitions[i] = (enum ui_definition)channels[i].definition;
    channel_favourites[i] = channels[i].favourite;
    channel_recording[i] = channels[i].recording_now;
    if (channels[i].recording_now && channels[i].number == asked_channel_number) {
      asked_channel_number = -1;
    }
    snprintf(channel_uuids[i], sizeof channel_uuids[i], "%s", channels[i].uuid);
    channel_ratings[i] = channels[i].now_rating;
    channel_blocked[i] = channels[i].blocked;
    channel_hidden[i] = channels[i].hidden;
    channel_subtitles[i] = channels[i].subtitles_offered;
    channel_radio[i] = channels[i].radio != 0;
  }
  channel_count = count;
  for (int i = 0; i < count; i++) fill_stream_title(i);
  radio_count = 0;
  for (int i = 0; i < count; i++) radio_count += channel_radio[i];
  if (!radio_count) radio_list = 0;
  if (!radio_count) guide_radio = 0;
  place_rail();
  if (lift_kept) memcpy(channel_favourites, lifted_ranks, sizeof lifted_ranks);
  else lifted_channel = -1;
  rank_favourites();
  show_filtered_channels(focused_number);
  count_own_streams();
  ui_settings_refresh_channels();
  if (watching && watched_media == UI_MEDIA_CHANNEL && is_stream(watched_channel)) {
    label_watched_channel();
  }
  refresh_radio_screen();
  ui_kids_content_changed();
  if (watching && banner_showing()) layout_banner();
  ui_scroll_refit();
  recheck_watched_lock();
}

void ui_live_logos_changed(void) {
  show_filtered_channels(focused_channel_number());
}

void ui_set_channel_filter(enum ui_channel_filter filter) {
  if (filter < UI_CHANNEL_FILTER_ALL || filter >= UI_CHANNEL_FILTER_COUNT) {
    filter = UI_CHANNEL_FILTER_ALL;
  }
  const int focused_number = focused_channel_number();
  channel_filter = filter;
  ui_settings_show_channel_filter(filter);
  show_filtered_channels(focused_number);
}

int ui_channel_number_shown(int number) {
  for (int i = 0; i < channel_count; i++) {
    if (atoi(channel_numbers[i]) != number) continue;
    if (channel_radio[i] != guide_radio) return 0;
    return channel_listed(i, guide_radio);
  }
  return !ui_favourites_only_for(guide_radio);
}

int ui_channel_number_hidden(int number) {
  for (int i = 0; i < channel_count; i++) {
    if (atoi(channel_numbers[i]) == number) return channel_hidden[i];
  }
  return 0;
}

int ui_channel_hidden_at(int index) {
  return index >= 0 && index < channel_count && channel_hidden[index];
}

int ui_channels_hidden_count(void) {
  int hidden = 0;
  for (int i = 0; i < channel_count; i++) hidden += channel_hidden[i] != 0;
  return hidden;
}

int ui_visible_favourites_count(void) {
  int count = 0;
  for (int i = 0; i < channel_count; i++) count += channel_favourites[i] > 0 && !channel_hidden[i];
  return count;
}

int ui_kind_favourites_count(int radio) {
  int count = 0;
  for (int i = 0; i < channel_count; i++) {
    count += channel_favourites[i] > 0 && !channel_hidden[i] && channel_radio[i] == radio;
  }
  return count;
}

int ui_channel_radio_at(int index) {
  return index >= 0 && index < channel_count && channel_radio[index];
}

static int every_channel_hidden(void) {
  return channel_count > 0 && ui_channels_hidden_count() == channel_count;
}

const char *ui_hidden_channels_hint(void) {
  return every_channel_hidden() ? ALL_HIDDEN_HINT : ALL_CHANNELS_HINT;
}

const char *ui_hidden_channels_title(void) {
  if (every_channel_hidden()) return "All channels are hidden";
  return channel_filter == UI_CHANNEL_FILTER_SD ? "No SD channels found" : "No HD channels found";
}

void ui_set_skip_handler(ui_skip_fn skip) {
  skip_handler = skip;
}

void ui_set_speed_handler(ui_speed_fn speed) {
  speed_handler = speed;
}

void ui_player_set_timeshift(const struct ui_timeshift *next) {
  if (!memcmp(next, &timeshift, sizeof timeshift)) return;
  const struct ui_timeshift previous = timeshift;
  timeshift = *next;
  if (!watching || watched_media != UI_MEDIA_CHANNEL) return;
  layout_banner();
  if (!next->shifted) {
    if (!previous.shifted) return;
    player_paused = 0;
    playback_speed = 1;
    show_banner(UI_GLYPH_LIVE, "Live", 1);
    return;
  }
  player_paused = next->paused;
  playback_speed = next->speed;
  char detail[UI_LONG_TEXT + 64];
  if (next->paused) {
    describe_pause(detail, sizeof detail);
    show_banner(UI_GLYPH_PAUSE, detail, 0);
    return;
  }
  char title[UI_LONG_TEXT + 8];
  const int started_over = take_started_over(next, title, sizeof title);
  const int changed = started_over || !previous.shifted || previous.paused ||
    previous.speed != next->speed;
  if (!changed) return;
  if (next->speed != 1) {
    snprintf(detail, sizeof detail, "%s %d×", next->speed > 0 ? "Fast-forward" : "Rewind",
      abs(next->speed));
    show_banner(speed_glyph(next->speed), detail, 0);
    return;
  }
  char behind[24];
  format_clock(next->behind_seconds, behind, sizeof behind);
  snprintf(detail, sizeof detail, "%s%s behind live", title, behind);
  show_banner(UI_GLYPH_PLAY, detail, 1);
}

void ui_player_set_wishes(int paused, int speed) {
  if (paused == player_paused && speed == playback_speed) return;
  player_paused = paused;
  playback_speed = speed;
  show_playback();
}

static void show_playback(void) {
  if (!watching || playback_locked) return;
  if (!player_paused) {
    show_banner(current_glyph(), watched_now, playback_speed == 1);
    return;
  }
  char detail[64];
  describe_pause(detail, sizeof detail);
  show_banner(UI_GLYPH_PAUSE, detail, 0);
}

void ui_player_set_progress(int position_seconds, int length_seconds) {
  progress_position = position_seconds;
  if (length_seconds > 0) progress_length = length_seconds;
  if (watching && on_demand()) {
    layout_banner();
    if (watched_media == UI_MEDIA_FILE) refresh_radio_screen();
  }
  refresh_ad_pill();
  const int offered = watching && watched_media == UI_MEDIA_RECORDING && !playback_locked &&
    ui_up_next_progress(position_seconds, length_seconds);
  if (offered) hide_banner(NULL);
}

void ui_player_set_ad_break(int end_seconds, int skip_now) {
  ad_break_end = end_seconds;
  refresh_ad_pill();
  const int playing_normally = playback_speed == 1 && !player_paused;
  if (skip_now && playing_normally && ad_pill_showing()) skip_ad_break();
}

void ui_set_recording_handler(ui_recording_fn recording) {
  recording_handler = recording;
}

void ui_set_deleted_handler(ui_recording_fn deleted) {
  deleted_handler = deleted;
}

void ui_request_deleted(int index, enum ui_recording_action action) {
  if (deleted_handler) deleted_handler(action, index);
}

void ui_watch_recording(int index, enum ui_recording_action action) {
  if (index < 0 || index >= recording_count || !recording_handler) return;
  if (live_behind_menu) stop_live_behind_menu();
  chosen_recording = index;
  chosen_action = action;
  start_watching(UI_MEDIA_RECORDING);
}

int ui_follow_recording(int index) {
  if (watching || ui_game_playing()) return 1;
  ui_watch_recording(index, UI_RECORDING_PLAY);
  return 0;
}

void ui_watch_recording_from_web(int index) {
  if (index < 0 || index >= recording_count || !recording_handler) return;
  open_place(UI_PLACE_RECORDINGS);
  ui_watch_recording(index, UI_RECORDING_PLAY);
}

void ui_request_recording(int index, enum ui_recording_action action) {
  if (index >= 0 && index < recording_count && recording_handler) recording_handler(action, index);
}

void ui_set_player_handlers(ui_play_fn play, ui_stop_fn stop, ui_pause_fn pause) {
  play_handler = play;
  stop_handler = stop;
  pause_handler = pause;
}

void ui_set_welcome_video_handler(void (*open)(void)) {
  welcome_video_handler = open;
}

void ui_open_welcome_video(void) {
  if (welcome_video_handler) welcome_video_handler();
}

void ui_welcome_play(void) {
  ui_media_cancel_waiting_start();
  ui_slideshow_close();
  ui_screensaver_stop();
  ui_help_hide();
  ui_search_hide();
  ui_voice_hide();
  if (watching) stop_watching();
  live_behind_menu = 0;
  welcome_playing = 1;
  welcome_paused = 0;
  ui_set_welcome_page(UI_WELCOME_PAGE_NONE);
  lv_obj_add_flag(menu, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(toast, LV_OBJ_FLAG_HIDDEN);
  lv_obj_t *screen = lv_screen_active();
  lv_obj_set_style_bg_opa(screen, LV_OPA_TRANSP, 0);
  lv_obj_invalidate(screen);
  ui_welcome_show_hint(0);
}

int ui_welcome_playing(void) {
  return welcome_playing;
}

void ui_welcome_finish(void) {
  if (welcome_playing) end_welcome();
}

static void end_welcome(void) {
  welcome_playing = 0;
  ui_welcome_hide_hint();
  if (stop_handler) stop_handler();
  style_menu_backdrop();
  lv_obj_remove_flag(menu, LV_OBJ_FLAG_HIDDEN);
  show_section();
}

static void handle_welcome_key(enum ui_key key) {
  if (key == UI_KEY_BACK || key == UI_KEY_EXIT || key == UI_KEY_STOP) {
    end_welcome();
    return;
  }
  if (key == UI_KEY_PLAY_PAUSE && pause_handler) {
    welcome_paused = !welcome_paused;
    pause_handler(welcome_paused);
  }
  if (key == UI_KEY_LEFT || key == UI_KEY_RIGHT) welcome_paused = 0;
  if (key == UI_KEY_LEFT && skip_handler) skip_handler(-WELCOME_SKIP_BACK_SECONDS);
  if (key == UI_KEY_RIGHT && skip_handler) skip_handler(WELCOME_SKIP_FORWARD_SECONDS);
  ui_welcome_show_hint(welcome_paused);
}

int ui_watching(void) {
  return watching;
}

int ui_watching_recording(void) {
  return watching && watched_media == UI_MEDIA_RECORDING;
}

const char *ui_animation_scene(void) {
  if (ui_intro_playing()) return "intro";
  if (ui_kids_intro_showing()) return "kids-intro";
  if (ui_screensaver_showing()) return "screensaver";
  if (ui_game_cover_open()) return "cover";
  if (ui_game_scene()) return ui_game_scene();
  return ui_banner_motion_running() ? "panel" : NULL;
}

int ui_shows_video(void) {
  return watching || live_behind_menu || welcome_playing;
}

int ui_live_behind_menu(void) {
  return live_behind_menu;
}

int ui_exit_leaves_menu(void) {
  return live_behind_menu || has_exit_target();
}

void ui_set_live_menu_style(int dim_percent, const char *key, const char *text) {
  live_menu_dim_percent = dim_percent;
  live_menu_hint_key = key;
  live_menu_hint_text = text;
  lv_obj_clean(live_menu_hint);
  ui_key_hint(live_menu_hint, key, text);
  style_menu_backdrop();
}

void ui_set_pip_list_offer(const char *text) {
  pip_list_offer = text;
  lv_obj_clean(pip_list_hint);
  if (text) ui_colour_hint(pip_list_hint, COLOUR_KEY_GREEN, text);
  place_rail_hints();
}

void ui_pip_changed(void) {
  place_volume();
  place_toast();
  if (banner_showing()) layout_banner();
  else place_caption();
  refresh_radio_screen();
  ui_live_record_place();
  if (ui_pip_window_number() == pip_marked_number) return;
  show_filtered_channels(focused_channel_number());
}

void ui_player_update(enum ui_player_state state, const char *message) {
  if (playback_locked) return;
  if (live_behind_menu && state == UI_PLAYER_FAILED) {
    stop_live_behind_menu();
    show_toast(message);
    return;
  }
  if (!watching) return;
  if (state == UI_PLAYER_FAILED) {
    stop_watching();
    jump_to_watched_row();
    show_section();
    show_toast(message);
    return;
  }
  if (state == UI_PLAYER_PLAYING || state == UI_PLAYER_PAUSED) {
    if (tv_waits() && stream_silent_now()) {
      give_up_waiting_tv(channel_radio[watched_channel] ? UI_STATION_SILENT_TEXT
        : UI_CHANNEL_SILENT_TEXT);
      return;
    }
    ui_game_quit();
  }
  player_paused = state == UI_PLAYER_PAUSED;
  if (state == UI_PLAYER_PAUSED) {
    char detail[64];
    describe_pause(detail, sizeof detail);
    show_banner(UI_GLYPH_PAUSE, detail, 0);
  }
  if (state == UI_PLAYER_PLAYING) show_banner(current_glyph(), watched_now, 1);
  if (state == UI_PLAYER_PLAYING || state == UI_PLAYER_PAUSED) clear_start_activity();
  if (state == UI_PLAYER_PLAYING && picture_waits) await_picture();
}

void ui_set_recordings(const struct ui_recording *recordings, int count) {
  if (count > MAX_ROWS) count = MAX_ROWS;
  for (int i = 0; i < count; i++) {
    snprintf(recording_titles[i], sizeof recording_titles[i], "%s", recordings[i].title);
    snprintf(recording_details[i], sizeof recording_details[i], "%s", recordings[i].detail);
    snprintf(recording_uuids[i], sizeof recording_uuids[i], "%s", recordings[i].uuid);
    snprintf(recording_channels[i], sizeof recording_channels[i], "%s", recordings[i].channel);
    recording_starts[i] = recordings[i].start_time;
    recording_begans[i] = recordings[i].recording_now ? recordings[i].began_at : 0;
    recording_ratings[i] = recordings[i].rating;
    recording_blocked[i] = recordings[i].blocked;
  }
  recording_count = count;
  ui_recordings_set(recordings, count);
  ui_kids_content_changed();
  ui_up_next_recordings_changed();
  show_section();
  ui_scroll_refit();
  recheck_watched_lock();
}

void ui_set_deleted_recordings(const struct ui_recording *recordings, int count) {
  ui_recordings_set_deleted(recordings, count);
}

void ui_set_next_airing(const char *recording_uuid, int64_t start) {
  ui_recordings_set_next_airing(recording_uuid, start);
  ui_scroll_refit();
}

void ui_show_learning(enum ui_key wanted, int step, int steps, int skippable) {
  ui_screensaver_stop();
  ui_learning_show(learning_overlay, wanted, step, steps, skippable);
}

void ui_show_button_capture(int seconds, enum ui_key key_in_use) {
  if (capture_showing && seconds == capture_seconds && key_in_use == capture_key) return;
  char problem[UI_LONG_TEXT];
  ui_remote_button_in_use_text(key_in_use, problem, sizeof problem);
  capture_showing = 1;
  capture_seconds = seconds;
  capture_key = key_in_use;
  ui_screensaver_stop();
  ui_learning_show_capture(learning_overlay, seconds, key_in_use == UI_KEY_NONE ? NULL : problem,
    ui_remote_button_colour(key_in_use));
}

void ui_hide_button_capture(void) {
  if (!capture_showing) return;
  capture_showing = 0;
  lv_obj_add_flag(learning_overlay, LV_OBJ_FLAG_HIDDEN);
}

int ui_button_capture_showing(void) {
  return capture_showing;
}

void ui_open_learnt_button(int button) {
  if (section != SECTION_SETTINGS || area != AREA_CONTENT || watching) return;
  ui_settings_open_learnt_button(button);
  show_section();
  ui_scroll_hint_view();
}

void ui_show_volume(int level, int muted) {
  if (ui_game_file_showing()) return;
  ui_radio_take_key();
  lv_label_set_text(volume_label, muted ? "Muted" : "Volume");
  lv_bar_set_value(volume_bar, muted ? 0 : level, LV_ANIM_OFF);
  lv_label_set_text_fmt(volume_value, "%d", muted ? 0 : level);
  lv_obj_remove_flag(volume_box, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(volume_box);
  place_volume();
  place_toast();
  if (volume_timer) lv_timer_delete(volume_timer);
  volume_timer = lv_timer_create(hide_volume, VOLUME_SHOW_MS, NULL);
  lv_timer_set_repeat_count(volume_timer, 1);
}

void ui_show_home(void) {
  ui_media_cancel_waiting_start();
  ui_slideshow_close();
  ui_reset_forget();
  if (welcome_playing) end_welcome();
  ui_screensaver_stop();
  ui_pin_cancel();
  ui_uninstall_close();
  close_live_overlays();
  ui_voice_hide();
  ui_search_hide();
  ui_notice_hide_all();
  ui_still_there_drop();
  ui_sleep_close();
  ui_confirm_hide();
  ui_hide_button_capture();
  lv_obj_add_flag(learning_overlay, LV_OBJ_FLAG_HIDDEN);
  ui_set_learning_cancel_seconds(0);
  ui_set_learning_cancel_key(UI_KEY_EXIT);
  ui_set_learning_working_remote(0);
  show_section();
}

int ui_zap_channel(int delta) {
  const int on_channel = (watching || live_behind_menu) && watched_media == UI_MEDIA_CHANNEL;
  const int from = on_channel ? watched_channel : last_channel;
  if (shown_count == 0 || !play_handler || from < 0 || from >= channel_count) return 0;
  ui_help_hide();
  tune_channel(step_channel(from, delta));
  return 1;
}

int ui_playback(enum ui_playback command) {
  if (!watching && !live_behind_menu) return 0;
  ui_help_hide();
  if (command == UI_PLAYBACK_STOP) {
    ui_stop_playing();
    return 1;
  }
  if (live_behind_menu) resume_live();
  if (playback_locked) return 1;
  if (ui_set_paused(command == UI_PLAYBACK_PAUSE) == UI_AGENT_CANNOT_PAUSE) pause_live();
  return 1;
}

int ui_stop_playing(void) {
  return ui_stop_live() || ui_stop_watching();
}

void ui_leave_for_standby(void) {
  ui_intro_skip();
  if (ui_game_load_showing()) ui_game_quit();
  ui_game_interrupt();
  ui_game_close_cover();
  ui_show_home();
  ui_settings_lock_again();
  ui_stop_playing();
  ui_parental_relock();
}

static int tv_waits(void) {
  return watching && ui_game_playing();
}

void ui_end_waiting_tv(void) {
  if (tv_waits()) ui_stop_watching();
}

static void give_up_waiting_tv(const char *message) {
  ui_end_waiting_tv();
  show_toast(message);
}

static void end_long_wait_for_tv(void) {
  if (!tv_waits() || playback_locked || lv_tick_elaps(tv_asked_at) < TV_WAIT_LIMIT_MS) return;
  give_up_waiting_tv("That didn't start. Try again");
}

int ui_stop_live(void) {
  if (watched_media != UI_MEDIA_CHANNEL || !(watching || live_behind_menu)) return 0;
  close_live_overlays();
  if (live_behind_menu) {
    stop_live_behind_menu();
    show_section();
    return 1;
  }
  return ui_stop_watching();
}

int ui_stop_watching(void) {
  if (!watching) return 0;
  ui_pin_drop(UI_PIN_WATCH);
  end_watched_lock();
  forget_pip();
  stop_watching();
  if (stop_handler) stop_handler();
  playback_speed = 1;
  show_section();
  return 1;
}

static void close_live_overlays(void) {
  cancel_number_entry();
  if (ui_live_record_open()) {
    ui_live_record_hide();
    live_sheet = LIVE_SHEET_NONE;
  }
  if (ui_extra_time_showing()) ui_extra_time_handle_key(UI_KEY_BACK);
  ui_help_hide();
}

void ui_close_questions(void) {
  if (ui_update_prompt_showing()) answer_update_prompt(UI_KEY_BACK);
  if (ui_resolution_confirm_showing()) answer_resolution_confirm(UI_KEY_BACK);
  ui_clash_hide();
  ui_subtitles_close_sheet();
  ui_recordings_focus(0);
  close_live_overlays();
}

static void cancel_number_entry(void) {
  if (number_timer) lv_timer_delete(number_timer);
  number_timer = NULL;
  number_entry[0] = 0;
  if (number_label) lv_obj_add_flag(number_label, LV_OBJ_FLAG_HIDDEN);
}

int ui_show_now_playing(void) {
  if (watched_media != UI_MEDIA_CHANNEL || !(watching || live_behind_menu)) return 0;
  ui_help_hide();
  if (live_behind_menu) resume_live();
  else show_banner(current_glyph(), watched_now, 1);
  return 1;
}

int ui_watched_channel_number(void) {
  const int on_channel = (watching || live_behind_menu) && watched_media == UI_MEDIA_CHANNEL;
  if (!on_channel || watched_channel < 0 || watched_channel >= channel_count) return -1;
  return atoi(channel_numbers[watched_channel]);
}

enum ui_voice_block ui_voice_blocked(void) {
  const int learning = !lv_obj_has_flag(learning_overlay, LV_OBJ_FLAG_HIDDEN);
  const int busy = ui_updating_showing() || ui_intro_playing() || learning || ui_game_playing() ||
    ui_pair_showing() || welcome_playing || ui_welcome_page_showing() ||
    ui_install_hold_showing();
  if (busy) {
    return UI_VOICE_BLOCK_BUSY;
  }
  const int notice = ui_notice_shown() != UI_NOTICE_NONE;
  if (ui_update_prompt_showing() || ui_resolution_confirm_showing() || notice || ui_pin_showing()) {
    return UI_VOICE_BLOCK_QUESTION;
  }
  return UI_VOICE_BLOCK_NONE;
}

void ui_text_field_current(struct ui_text_field *field) {
  memset(field, 0, sizeof *field);
  if (ui_kids_in_use()) return;
  const int search = ui_search_typing();
  const int show_name = typing_in_scheduled();
  if (!search && !show_name && !typing_in_settings()) return;
  if (settings_page_locked()) return;
  if (ui_help_showing() || ui_pair_showing() || ui_screensaver_showing()) return;
  if (ui_watch_words_showing()) return;
  if (ui_pin_showing()) return;
  if (ui_voice_showing_results() || ui_voice_blocked() != UI_VOICE_BLOCK_NONE) return;
  if (ui_clash_open() || ui_sleep_sheet_open()) return;
  field->active = 1;
  ui_keyboard_describe(field);
  field->kind = search ? UI_TEXT_SEARCH : ui_keyboard_secret() ? UI_TEXT_PASSWORD : UI_TEXT_PLAIN;
  const char *label = search ? ui_search_games_only() ? "Search games"
    : "Search programmes and recordings"
    : show_name ? UI_WATCHLIST_NAME ": word or name" : ui_settings_typing_label();
  snprintf(field->label, sizeof field->label, "%s", label);
}

int ui_text_field_fill(const struct ui_text_fill *fill) {
  struct ui_text_field field;
  ui_text_field_current(&field);
  if (!field.active || field.session != fill->session) return 0;
  ui_screensaver_stop();
  ui_keyboard_set_text(fill->text);
  if (fill->submit) submit_text_field(field.kind);
  show_section();
  return 1;
}

void ui_text_field_add_words(const char *words) {
  struct ui_text_field field;
  ui_text_field_current(&field);
  if (!field.active) return;
  ui_screensaver_stop();
  if (field.kind == UI_TEXT_SEARCH || typing_in_scheduled()) ui_keyboard_set_text(words);
  else ui_keyboard_add_words(words);
  show_section();
}

const char *ui_key_name(enum ui_key key) {
  const int named = key > UI_KEY_NONE && key < UI_KEY_COUNT && key_names[key];
  return named ? key_names[key] : "";
}

void ui_start_intro(int resync_hold_ms) {
  ui_intro_play(ui_menu_title_shown(), resync_hold_ms);
  start_wordmark_mute(ui_intro_duration_ms() + WORDMARK_MUTE_DELAY_MS);
}

void ui_handle_key(enum ui_key key) {
  if (ui_message_holds_key(key)) return;
  if (ui_still_there_take_key(key, 0)) return;
  ui_apply_key(key);
}

void ui_apply_key(enum ui_key key) {
  if (ui_install_hold_showing() || ui_reset_running()) return;
  ui_up_next_note_key();
  handle_key(key);
  if (!ui_game_playing()) ui_scroll_hint_view();
}

static void handle_key(enum ui_key key) {
  log_pip_key(key);
  if (ui_screensaver_take_key(key)) return;
  if (ui_pin_handle_key(key)) return;
  if (settings_page_locked() && !ui_welcome_page_showing()) {
    show_section();
    return;
  }
  if (in_settings_content() && !settings_locked()) settings_used_at = ui_clock_ms();
  if (ui_pair_handle_key(key)) return;
  if (ui_uninstall_handle_key(key)) return;
  if (ui_updating_showing()) return;
  if (ui_resolution_confirm_showing()) {
    answer_resolution_confirm(key);
    return;
  }
  if (ui_intro_playing()) {
    ui_intro_skip();
    return;
  }
  if (ui_update_prompt_showing()) {
    answer_update_prompt(key);
    return;
  }
  if (welcome_playing) {
    handle_welcome_key(key);
    return;
  }
  if (ui_voice_take_offer(key)) return;
  if (ui_notice_handle_key(key)) return;
  if (ui_clash_handle_key(key)) return;
  if (ui_welcome_page_handle_key(key)) return;
  if (handle_live_sheet_key(key)) {
    if (!watching) show_section();
    return;
  }
  if (ui_help_showing()) {
    ui_help_hide();
    ui_slideshow_cover(0);
    if (!ui_remote_button_key(key)) return;
  }
  if (ui_sleep_handle_key(key)) {
    show_section();
    return;
  }
  if (ui_confirm_handle_key(key)) {
    show_section();
    return;
  }
  if (ui_extra_time_handle_key(key)) {
    show_section();
    return;
  }
  if (key == UI_KEY_RED && sleep_key_acts()) {
    if (watching) hide_banner(NULL);
    ui_open_sleep_timer();
    return;
  }
  if (ui_remote_button_key(key) && !ui_game_playing()) {
    if (!menu_typing() || watching) ui_remote_button_press(key);
    return;
  }
  if (ui_voice_handle_key(key)) return;
  if (ui_search_handle_key(key)) return;
  if (ui_game_playing()) {
    handle_game_key(key);
    return;
  }
  if (key == UI_KEY_BLUE) {
    ui_slideshow_cover(1);
    ui_help_show(help_page(), live_behind_menu);
    return;
  }
  if (live_behind_menu && key == UI_KEY_STOP) {
    stop_live_behind_menu();
    show_section();
    return;
  }
  if (ui_slideshow_showing() && ui_slideshow_handle_key(key)) return;
  if (typing_in_settings() && key != UI_KEY_MENU) {
    if (!ui_settings_handle_key(key)) area = AREA_RAIL;
    show_section();
    return;
  }
  if (!watching && section == SECTION_RECORDINGS && ui_scheduled_typing() &&
    key != UI_KEY_MENU) {
    area = AREA_CONTENT;
    if (!ui_recordings_handle_key(key)) area = AREA_RAIL;
    show_section();
    return;
  }
  if (!watching && live_details_open() && handle_live_details_key(key)) {
    show_section();
    return;
  }
  if (digit_of(key) >= 0 && !typing_address()) {
    type_digit(digit_of(key));
    return;
  }
  if (watching) {
    handle_watching_key(key);
    return;
  }
  ui_play_menu_sound(menu_sound_for(key));
  if (live_behind_menu && handle_live_behind_menu_key(key)) return;
  if (key == UI_KEY_EXIT && !has_exit_target()) key = UI_KEY_BACK;
  handle_menu_shortcut(key);
  const int in_rail = area == AREA_RAIL;
  if (search_key_acts(key)) {
    if (section == SECTION_GAMES) ui_open_games_search();
    else ui_open_search();
    return;
  }
  if ((section == SECTION_LIVE || section == SECTION_GUIDE) && favourites_key(key)) {
    show_section();
    return;
  }
  if (radio_tabs_take_key(key, in_rail)) {
    show_section();
    return;
  }
  if (in_rail && games_shortcut(key)) {
    area = AREA_CONTENT;
    page_handle_key(section, key);
    show_section();
    return;
  }
  if (in_rail && guide_shortcut(key)) {
    area = AREA_CONTENT;
    page_focus(section, 1);
    page_handle_key(section, key);
    show_section();
    return;
  }
  if (in_rail && list_page_shortcut(key)) {
    area = AREA_CONTENT;
    page_focus(section, 1);
    if (section == SECTION_LIVE) page_live_list(1);
    else page_handle_key(section, key);
    show_section();
    return;
  }
  if (in_rail && recordings_shortcut(key)) {
    page_handle_key(section, key);
    if (ui_scheduled_typing()) area = AREA_CONTENT;
    show_section();
    return;
  }
  if (!in_rail && owns_focus(section)) {
    if (!page_handle_key(section, key)) area = AREA_RAIL;
    show_section();
    return;
  }
  if (section == SECTION_KIDS && key == UI_KEY_OK) {
    ui_kids_open();
    return;
  }
  if (key == UI_KEY_UP && in_rail) move_rail(-1);
  if (key == UI_KEY_DOWN && in_rail) move_rail(1);
  if (key == UI_KEY_UP && !in_rail) move_row(-1);
  if (key == UI_KEY_DOWN && !in_rail) move_row(1);
  if ((key == UI_KEY_RIGHT || key == UI_KEY_OK) && in_rail &&
    (owns_focus(section) || ui_list_count(panels[section]) > 0)) area = AREA_CONTENT;
  if ((key == UI_KEY_LEFT || key == UI_KEY_BACK) && !in_rail) area = AREA_RAIL;
  if (key == UI_KEY_OK && !in_rail) activate_row();
  if (key == UI_KEY_INFO && !in_rail && section == SECTION_LIVE) open_live_details();
  show_section();
}

static const char *menu_sound_for(enum ui_key key) {
  if (key == UI_KEY_OK) return "select";
  if (key == UI_KEY_BACK) return "back";
  const int moves = key == UI_KEY_UP || key == UI_KEY_DOWN || key == UI_KEY_LEFT ||
    key == UI_KEY_RIGHT || key == UI_KEY_CHANNEL_UP || key == UI_KEY_CHANNEL_DOWN;
  return moves ? "focus" : NULL;
}

static int handle_live_behind_menu_key(enum ui_key key) {
  if (key == UI_KEY_GREEN && pip_offered_on_row()) {
    open_pip_from_row();
    return 1;
  }
  const int guide_returns_to_now =
    section == SECTION_GUIDE && area == AREA_CONTENT && ui_guide_away_from_now();
  const int back_from_rail = key == UI_KEY_BACK && area == AREA_RAIL;
  if (back_from_rail || (key == UI_KEY_EXIT && !guide_returns_to_now)) {
    resume_live();
    return 1;
  }
  return 0;
}

static int live_details_open(void) {
  return section == SECTION_LIVE && area == AREA_CONTENT && ui_guide_details_open();
}

static int handle_live_details_key(enum ui_key key) {
  const int exiting = key == UI_KEY_EXIT && has_exit_target();
  if (key == UI_KEY_MENU || key == UI_KEY_GUIDE || exiting) {
    ui_guide_close_details();
    return 0;
  }
  ui_guide_handle_key(key == UI_KEY_EXIT ? UI_KEY_BACK : key);
  return 1;
}

void ui_programme_details_changed(void) {
  lv_obj_set_flag(panels[SECTION_LIVE], LV_OBJ_FLAG_HIDDEN,
    section != SECTION_LIVE || live_details_open());
  render_radio_tabs();
}

static void open_live_details(void) {
  const int number = focused_channel_number();
  if (number < 0) return;
  if (!ui_guide_open_now(number)) show_toast(NO_PROGRAMME_TEXT);
}

static int games_shortcut(enum ui_key key) {
  return section == SECTION_GAMES && (key == UI_KEY_GREEN || key == UI_KEY_YELLOW);
}

static int recordings_shortcut(enum ui_key key) {
  const int unwatched_key = key == UI_KEY_YELLOW && !ui_recordings_on_scheduled();
  return section == SECTION_RECORDINGS && (key == UI_KEY_GREEN || unwatched_key);
}

static int guide_shortcut(enum ui_key key) {
  const int guide_key = key == UI_KEY_RED || key == UI_KEY_GREEN || key == UI_KEY_REWIND ||
    key == UI_KEY_FAST_FORWARD || ui_page_step_channel_keys(key);
  return section == SECTION_GUIDE && guide_key && ui_guide_takes_page_keys();
}

static int list_page_shortcut(enum ui_key key) {
  if (ui_page_step(key) <= 0) return 0;
  if (section == SECTION_LIVE) return ui_list_paged(panels[section]);
  if (section == SECTION_RECORDINGS) return ui_recordings_paged();
  return section == SECTION_GAMES && ui_games_row_count() > ui_games_page_rows();
}

static int search_key_acts(enum ui_key key) {
  if (key != UI_KEY_TEXT) return 0;
  if (section == SECTION_GUIDE) return ui_guide_takes_page_keys();
  if (area != AREA_CONTENT) return 0;
  if (section == SECTION_GAMES) return ui_games_search_offered();
  const int recordings_list = !ui_recordings_on_scheduled() && !ui_recordings_on_deleted() &&
    !ui_recordings_on_media() &&
    !ui_recordings_choices_open();
  return section == SECTION_RECORDINGS && recordings_list;
}

static int typing_in_scheduled(void) {
  return !watching && section == SECTION_RECORDINGS && ui_scheduled_typing();
}

static int typing_in_settings(void) {
  return in_settings_content() && ui_settings_typing();
}

static int typing_address(void) {
  return in_settings_content() && ui_settings_on_address_edit();
}

static void submit_text_field(enum ui_text_kind kind) {
  if (kind == UI_TEXT_SEARCH) {
    ui_search_submit();
    return;
  }
  ui_keyboard_focus_done();
  ui_apply_key(UI_KEY_OK);
}

static void load_fonts(void) {
  ui_fonts.display = lv_tiny_ttf_create_data(figtree_extrabold, figtree_extrabold_size, ui_px(44));
  ui_fonts.title = lv_tiny_ttf_create_data(figtree_bold, figtree_bold_size, ui_px(32));
  ui_fonts.section = lv_tiny_ttf_create_data(figtree_semibold, figtree_semibold_size, ui_px(24));
  ui_fonts.body = lv_tiny_ttf_create_data(figtree_medium, figtree_medium_size, ui_px(22));
  ui_fonts.meta = lv_tiny_ttf_create_data(figtree_medium, figtree_medium_size, ui_px(18));
}

static void build_header(lv_obj_t *screen) {
  wordmark = build_wordmark(screen);
  lv_obj_align(wordmark, LV_ALIGN_TOP_LEFT, SCREEN_PAD, ui_px(36));
  lv_obj_t *menu_title = ui_menu_title_create(screen, wordmark);
  lv_obj_align(menu_title, LV_ALIGN_TOP_LEFT, SCREEN_PAD, ui_px(36));
  clock_label = ui_text(screen, ui_fonts.title, COLOUR_TEXT_1, "");
  lv_obj_align(clock_label, LV_ALIGN_TOP_RIGHT, -SCREEN_PAD, ui_px(38));
  date_label = ui_text(screen, ui_fonts.meta, COLOUR_TEXT_2, "");
  lv_obj_align(date_label, LV_ALIGN_TOP_RIGHT, -SCREEN_PAD, ui_px(76));
  network_icon = ui_network_create(screen);
}

void ui_header_status_lift(int lifted) {
  static int places[HEADER_STATUS_PARTS];
  static int is_lifted;
  lv_obj_t *parts[HEADER_STATUS_PARTS];
  if (lifted == is_lifted) return;
  is_lifted = lifted;
  header_status_parts(parts);
  for (int i = 0; lifted && i < HEADER_STATUS_PARTS; i++) places[i] = lv_obj_get_index(parts[i]);
  for (int i = 0; i < HEADER_STATUS_PARTS; i++) {
    if (lifted) lv_obj_move_foreground(parts[i]);
    else lv_obj_move_to_index(parts[i], places[i]);
  }
}

void ui_header_status_area(lv_area_t *area) {
  lv_obj_t *parts[HEADER_STATUS_PARTS];
  header_status_parts(parts);
  lv_obj_update_layout(menu);
  lv_obj_get_coords(parts[0], area);
  for (int i = 1; i < HEADER_STATUS_PARTS - 1; i++) {
    lv_area_t part;
    lv_obj_get_coords(parts[i], &part);
    area->x1 = LV_MIN(area->x1, part.x1);
    area->y1 = LV_MIN(area->y1, part.y1);
    area->x2 = LV_MAX(area->x2, part.x2);
    area->y2 = LV_MAX(area->y2, part.y2);
  }
}

static void header_status_parts(lv_obj_t *parts[HEADER_STATUS_PARTS]) {
  parts[0] = clock_label;
  parts[1] = date_label;
  parts[2] = network_icon;
  parts[3] = ui_network_address_label();
}

static void build_help_hint(lv_obj_t *screen) {
  lv_obj_t *bar = ui_hint_bar(screen, RAIL_WIDTH, 0);
  ui_colour_hint(bar, COLOUR_KEY_BLUE, "Help");
  lv_obj_align(bar, LV_ALIGN_BOTTOM_LEFT, SCREEN_PAD + ui_px(20), -SCREEN_PAD);
}

static void build_live_menu_hint(lv_obj_t *screen) {
  live_menu_hint = ui_hint_bar(screen, RAIL_WIDTH, 0);
  relabel_live_menu_hint();
  lv_obj_align(live_menu_hint, LV_ALIGN_BOTTOM_LEFT, SCREEN_PAD + ui_px(20),
    -SCREEN_PAD - UI_RAIL_HINT_STEP);
  lv_obj_add_flag(live_menu_hint, LV_OBJ_FLAG_HIDDEN);
  pip_list_hint = ui_hint_bar(screen, RAIL_WIDTH, 0);
  lv_obj_add_flag(pip_list_hint, LV_OBJ_FLAG_HIDDEN);
}

static void relabel_live_menu_hint(void) {
  const int stock_text = !strcmp(live_menu_hint_text, "Stop TV");
  lv_obj_clean(live_menu_hint);
  ui_key_hint(live_menu_hint, live_menu_hint_key,
    stock_text && watching_radio() ? "Stop radio" : live_menu_hint_text);
}

static enum ui_help_page help_page(void) {
  if (ui_game_playing()) return UI_HELP_PLAYING_GAME;
  if (ui_search_showing()) return UI_HELP_SEARCH;
  if (ui_slideshow_showing()) return UI_HELP_PHOTOS;
  if (watching && watched_media == UI_MEDIA_FILE) {
    return ui_media_now()->kind == UI_MEDIA_KIND_MUSIC ? UI_HELP_MUSIC : UI_HELP_WATCHING_FILE;
  }
  if (watching && watched_media == UI_MEDIA_RECORDING) return UI_HELP_WATCHING_RECORDING;
  if (watching && watching_radio()) return UI_HELP_LISTENING;
  if (watching && is_stream(watched_channel)) return UI_HELP_WATCHING_STREAM;
  if (watching) return UI_HELP_WATCHING_LIVE;
  if (area == AREA_RAIL) {
    if (section == SECTION_KIDS) return UI_HELP_KIDS_ROW;
    if (section == SECTION_RECORDINGS) return UI_HELP_MENU_RECORDINGS;
    const int channel_page = section == SECTION_LIVE || section == SECTION_GUIDE;
    return channel_page ? UI_HELP_MENU_CHANNELS : UI_HELP_MENU;
  }
  if (section == SECTION_GUIDE) {
    if (ui_guide_details_open()) return UI_HELP_GUIDE_DETAILS;
    if (ui_guide_channel_open()) return UI_HELP_GUIDE_CHANNEL;
    return guide_radio ? UI_HELP_RADIO_GUIDE : UI_HELP_GUIDE;
  }
  if (section == SECTION_RECORDINGS) {
    if (ui_watch_words_showing()) return UI_HELP_CHOICES;
    if (ui_scheduled_typing()) return UI_HELP_KEYBOARD;
    if (ui_scheduled_options_open()) return UI_HELP_SERIES_OPTIONS;
    if (ui_recordings_choices_open()) return UI_HELP_CHOICES;
    if (ui_recordings_on_deleted()) return UI_HELP_DELETED;
    if (ui_recordings_on_media()) return UI_HELP_YOUR_MEDIA;
    return ui_recordings_on_scheduled() ? UI_HELP_SCHEDULED : UI_HELP_RECORDINGS;
  }
  if (section == SECTION_SETTINGS) {
    if (ui_settings_typing()) return UI_HELP_KEYBOARD;
    if (ui_settings_on_voice()) return UI_HELP_VOICE;
    if (ui_settings_on_remote_buttons()) return UI_HELP_REMOTE_BUTTONS;
    if (ui_settings_on_away()) return UI_HELP_AWAY;
    if (ui_settings_on_game_pad()) return UI_HELP_GAME_PAD;
    if (ui_settings_on_status()) return UI_HELP_STATUS;
    if (ui_settings_on_menu_title()) return UI_HELP_MENU_TITLE;
    if (ui_settings_on_pin_hours()) return UI_HELP_SET_HOURS;
    if (ui_settings_on_disk_space()) return UI_HELP_DISK_SPACE;
    if (ui_settings_on_kids_bedtime()) return UI_HELP_KIDS_BEDTIME;
    if (ui_settings_on_kids_intro()) return UI_HELP_KIDS_INTRO;
    if (ui_settings_on_mcp_keys()) return UI_HELP_MCP_KEYS;
    if (ui_settings_on_kids_menu()) return UI_HELP_KIDS_SETTINGS;
    return ui_settings_on_bluetooth() ? UI_HELP_BLUETOOTH : UI_HELP_SETTINGS;
  }
  if (section == SECTION_GAMES) return UI_HELP_GAMES;
  if (ui_guide_details_open()) return UI_HELP_GUIDE_DETAILS;
  return radio_list ? UI_HELP_RADIO : UI_HELP_CHANNELS;
}

static void build_rail(lv_obj_t *screen) {
  for (int i = 0; i < RAIL_COUNT; i++) {
    lv_obj_t *item = lv_obj_create(screen);
    lv_obj_remove_style_all(item);
    lv_obj_set_size(item, RAIL_WIDTH, RAIL_ITEM_HEIGHT);
    lv_obj_set_style_radius(item, ROW_RADIUS, 0);
    lv_obj_set_style_bg_opa(item, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_left(item, ui_px(20), 0);
    lv_obj_t *label = ui_text(item, ui_fonts.section, COLOUR_TEXT_2, rail_entries[i].name);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);
    rail_items[i] = item;
  }
  place_rail();
}

static void show_section(void) {
  if (section != SECTION_SETTINGS) settings_unlocked = 0;
  if (settings_page_locked()) {
    area = AREA_RAIL;
    ask_for_settings_pin(ui_settings_place());
  }
  if (section == SECTION_KIDS) ui_kids_finish_still();
  for (int i = 0; i < SECTION_COUNT; i++) {
    const int covered = i == SECTION_LIVE && live_details_open();
    lv_obj_set_flag(panels[i], LV_OBJ_FLAG_HIDDEN, i != (int)section || covered);
  }
  if (area == AREA_CONTENT && !owns_focus(section) && ui_list_count(panels[section]) == 0) {
    area = AREA_RAIL;
  }
  if (area == AREA_CONTENT && section == SECTION_RECORDINGS && !ui_recordings_focusable()) {
    area = AREA_RAIL;
  }
  if (section != SECTION_GUIDE && !live_details_open()) ui_guide_close_details();
  if (section != SECTION_GUIDE) ui_guide_end_visit();
  if (area != AREA_CONTENT || !radio_tabs_shown()) radio_tabs_focused = 0;
  if (section != SECTION_SETTINGS) favourites_return_pending = 0;
  const int content_focused = area == AREA_CONTENT && !radio_tabs_focused;
  page_focus(SECTION_GUIDE, section == SECTION_GUIDE && content_focused);
  page_focus(SECTION_SETTINGS, section == SECTION_SETTINGS && area == AREA_CONTENT);
  page_focus(SECTION_RECORDINGS, section == SECTION_RECORDINGS && area == AREA_CONTENT);
  page_focus(SECTION_GAMES, section == SECTION_GAMES && area == AREA_CONTENT);
  if (!owns_focus(section)) {
    ui_list_focus(panels[section], rows[section], content_focused);
  }
  render_radio_tabs();
  place_rail_hints();
  restyle_rail();
}

static void restyle_rail(void) {
  const int current = current_rail_entry();
  for (int i = 0; i < RAIL_COUNT; i++) {
    lv_obj_t *item = rail_items[i];
    lv_obj_t *label = lv_obj_get_child(item, 0);
    const int selected = i == current;
    const int focused = selected && area == AREA_RAIL;
    const uint32_t background = focused ? COLOUR_PRIMARY : selected ? COLOUR_SURFACE_2 : COLOUR_BG;
    const uint32_t foreground = focused ? COLOUR_ON_PRIMARY : selected ? COLOUR_TEXT_1 : COLOUR_TEXT_2;
    lv_obj_set_style_bg_color(item, lv_color_hex(background), 0);
    lv_obj_set_style_bg_opa(item, selected ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(foreground), 0);
  }
}

static void page_live_list(int step) {
  rows[SECTION_LIVE] = ui_list_page(panels[SECTION_LIVE], rows[SECTION_LIVE], step);
}

static void move_row(int delta) {
  const int count = ui_list_count(panels[section]);
  if (count == 0) return;
  rows[section] = ui_wrap_row(rows[section], count, delta);
}

static void activate_row(void) {
  if (!play_handler) return;
  if (section == SECTION_LIVE && rows[section] < shown_count) {
    tune_channel(shown_channels[rows[section]]);
  }
}

static void build_toast(lv_obj_t *screen) {
  toast = ui_card(screen, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_style_bg_color(toast, lv_color_hex(COLOUR_SURFACE_3), 0);
  lv_obj_set_style_border_color(toast, lv_color_hex(COLOUR_TEXT_3), 0);
  lv_obj_set_style_border_opa(toast, LV_OPA_40, 0);
  lv_obj_set_style_pad_hor(toast, ui_px(28), 0);
  lv_obj_set_style_pad_ver(toast, ui_px(14), 0);
  toast_label = ui_text(toast, ui_fonts.body, COLOUR_TEXT_1, "");
  lv_obj_set_style_max_width(toast_label, TOAST_TEXT_WIDTH, 0);
  lv_label_set_long_mode(toast_label, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_add_flag(toast, LV_OBJ_FLAG_HIDDEN);
}

static void place_toast(void) {
  if (lv_obj_has_flag(volume_box, LV_OBJ_FLAG_HIDDEN)) {
    lv_obj_align(toast, LV_ALIGN_TOP_MID, ui_pip_span_shift(0), TOAST_Y);
    return;
  }
  const int under_volume = TOAST_Y + VOLUME_HEIGHT + TOAST_GAP;
  if (ui_pip_side(0) > 0) lv_obj_align(toast, LV_ALIGN_TOP_LEFT, SCREEN_PAD, under_volume);
  else lv_obj_align(toast, LV_ALIGN_TOP_RIGHT, -SCREEN_PAD, under_volume);
}

static void place_volume(void) {
  if (ui_pip_side(0) > 0) lv_obj_align(volume_box, LV_ALIGN_TOP_LEFT, SCREEN_PAD, TOAST_Y);
  else lv_obj_align(volume_box, LV_ALIGN_TOP_RIGHT, -SCREEN_PAD, TOAST_Y);
}

static void show_toast(const char *message) {
  show_toast_within(message, TOAST_TEXT_WIDTH);
}

static void show_toast_within(const char *message, int width) {
  toast_of_agent = 0;
  ui_set_balanced_text(toast_label, message, width);
  place_toast();
  lv_obj_remove_flag(toast, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(toast);
  ui_menu_title_avoid(toast);
  refresh_radio_screen();
  if (toast_timer) lv_timer_delete(toast_timer);
  toast_timer = lv_timer_create(hide_toast, 2500, NULL);
  lv_timer_set_repeat_count(toast_timer, 1);
}

static void fit_toast_to_menu(void) {
  if (lv_obj_has_flag(toast, LV_OBJ_FLAG_HIDDEN)) return;
  char message[UI_LONG_TEXT * 2];
  snprintf(message, sizeof message, "%s", lv_label_get_text(toast_label));
  ui_set_balanced_text(toast_label, message, TOAST_TEXT_WIDTH);
  place_toast();
  ui_menu_title_avoid(toast);
}

static void hide_toast(lv_timer_t *timer) {
  (void)timer;
  toast_timer = NULL;
  lv_obj_add_flag(toast, LV_OBJ_FLAG_HIDDEN);
  ui_menu_title_avoid(NULL);
  refresh_radio_screen();
}

static lv_obj_t *build_menu(lv_obj_t *screen) {
  lv_obj_t *container = lv_obj_create(screen);
  lv_obj_remove_style_all(container);
  lv_obj_set_size(container, SCREEN_WIDTH, SCREEN_HEIGHT);
  lv_obj_set_style_bg_color(container, lv_color_hex(COLOUR_BG), 0);
  lv_obj_set_style_bg_opa(container, LV_OPA_COVER, 0);
  lv_obj_remove_flag(container, LV_OBJ_FLAG_SCROLLABLE);
  return container;
}

static void build_banner(lv_obj_t *screen) {
  banner = ui_card(screen, BANNER_WIDTH, BANNER_HEIGHT);
  lv_obj_set_style_pad_hor(banner, BANNER_PAD_X, 0);
  lv_obj_align(banner, LV_ALIGN_BOTTOM_MID, 0, -SCREEN_PAD);
  banner_number = ui_text(banner, ui_fonts.title, COLOUR_PRIMARY, "");
  lv_obj_align(banner_number, LV_ALIGN_LEFT_MID, 0, 0);
  banner_name = ui_text(banner, ui_fonts.section, COLOUR_TEXT_1, "");
  lv_label_set_long_mode(banner_name, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_height(banner_name, lv_font_get_line_height(lv_obj_get_style_text_font(banner_name, 0)));
  banner_detail = ui_text(banner, ui_fonts.body, COLOUR_TEXT_2, "");
  banner_chip = ui_rating_chip_create(banner, 0);
  lv_label_set_long_mode(banner_detail, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_height(banner_detail, lv_font_get_line_height(lv_obj_get_style_text_font(banner_detail, 0)));
  banner_glyph = ui_glyph_create(banner, GLYPH_SIZE);
  banner_globe = ui_glyph_create(banner, BANNER_GLOBE_SIZE);
  lv_obj_set_style_text_color(banner_globe, lv_color_hex(COLOUR_TEXT_3), 0);
  banner_time = ui_text(banner, ui_fonts.meta, COLOUR_TEXT_2, "");
  lv_obj_set_width(banner_time, TIME_WIDTH);
  lv_obj_set_style_text_align(banner_time, LV_TEXT_ALIGN_RIGHT, 0);
  banner_progress = lv_bar_create(banner);
  lv_obj_set_height(banner_progress, PROGRESS_HEIGHT);
  lv_bar_set_range(banner_progress, 0, PROGRESS_STEPS);
  lv_obj_set_style_bg_color(banner_progress, lv_color_hex(COLOUR_SURFACE_3), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(banner_progress, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(banner_progress, lv_color_hex(COLOUR_PRIMARY), LV_PART_INDICATOR);
  lv_obj_set_style_radius(banner_progress, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_radius(banner_progress, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_align(banner_progress, LV_ALIGN_BOTTOM_LEFT, 0, ui_px(-6));
  ui_ad_marks_create(banner_progress);
  for (int i = 0; i < UI_BANNER_HINTS; i++) {
    banner_hints[i].box = lv_obj_create(banner);
    lv_obj_remove_style_all(banner_hints[i].box);
    lv_obj_set_size(banner_hints[i].box, LV_SIZE_CONTENT, HINT_ROW_HEIGHT);
    lv_obj_align(banner_hints[i].box, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_remove_flag(banner_hints[i].box, LV_OBJ_FLAG_SCROLLABLE);
  }
  ui_banner_motion_start(&(struct ui_banner_motion_handlers){apply_banner_pose,
    banner_pose_arrived});
  banner_recording = ui_record_dot(banner);
  lv_obj_add_flag(banner_recording, LV_OBJ_FLAG_HIDDEN);
  banner_spinner = ui_spinner(banner);
  lv_obj_align(banner_spinner, LV_ALIGN_RIGHT_MID, 0, 0);
  lv_obj_add_flag(banner, LV_OBJ_FLAG_HIDDEN);
}

static void show_slow_start(lv_timer_t *timer) {
  (void)timer;
  slow_start_timer = NULL;
  ui_spinner_show(banner_spinner, 1);
  if (banner_showing()) layout_banner();
}

static void clear_start_activity(void) {
  if (slow_start_timer) lv_timer_delete(slow_start_timer);
  slow_start_timer = NULL;
  if (slow_picture_timer) lv_timer_delete(slow_picture_timer);
  slow_picture_timer = NULL;
  ui_spinner_show(banner_spinner, 0);
  if (banner_showing()) layout_banner();
}

void ui_player_set_picture_waits(int waits) {
  if (picture_waits == waits) return;
  picture_waits = waits;
  if (waits) {
    await_picture();
    return;
  }
  const int held = ui_banner_spinner_shown() || !banner_timer;
  clear_start_activity();
  if (held && banner_showing() && !player_paused) hide_banner_later();
}

static void await_picture(void) {
  if (!watching || playback_locked || slow_picture_timer || ui_banner_spinner_shown()) return;
  slow_picture_timer = lv_timer_create(show_slow_picture, SLOW_PICTURE_MS, NULL);
  lv_timer_set_repeat_count(slow_picture_timer, 1);
}

static void show_slow_picture(lv_timer_t *timer) {
  (void)timer;
  slow_picture_timer = NULL;
  ui_spinner_show(banner_spinner, 1);
  if (banner_showing()) layout_banner();
}

static void start_watching(enum ui_media media) {
  if (welcome_playing) end_welcome();
  const int was_playing = (watching || live_behind_menu) && !playback_locked;
  forget_stream_unlock(media == UI_MEDIA_CHANNEL ? chosen_channel : -1);
  if (media != UI_MEDIA_CHANNEL) forget_pip();
  const int next_file = media == UI_MEDIA_FILE && watched_media == UI_MEDIA_FILE;
  if ((watching || live_behind_menu) && on_demand()) end_watched_lock();
  if (watching && watched_media == UI_MEDIA_FILE && !next_file) ui_media_stopped();
  ui_media_cancel_waiting_start();
  ui_pin_drop(UI_PIN_WATCH);
  cancel_number_entry();
  ui_game_close_cover();
  ui_still_there_answer();
  ui_game_interrupt();
  ui_screensaver_stop();
  ui_help_hide();
  ui_search_hide();
  ui_guide_close_details();
  ui_guide_end_visit();
  ui_recordings_focus(0);
  live_behind_menu = 0;
  watching = 1;
  picture_waits = 0;
  settings_unlocked = 0;
  ui_reset_forget();
  watched_media = media;
  if (media == UI_MEDIA_FILE) ui_media_lock_key(watched_file_key, sizeof watched_file_key);
  watched_channel = media == UI_MEDIA_RECORDING ? chosen_recording
    : media == UI_MEDIA_FILE ? -1 : chosen_channel;
  prefetch_channel = -1;
  playback_speed = 1;
  player_paused = 0;
  recording_no_signal = 0;
  expect_progress(media);
  memset(&timeshift, 0, sizeof timeshift);
  started_over_behind = 0;
  if (media == UI_MEDIA_CHANNEL) last_channel = watched_channel;
  if (media == UI_MEDIA_RECORDING) note_watched_recording(watched_channel);
  ui_up_next_watch(media == UI_MEDIA_RECORDING ? watched_recording_uuid : "");
  ui_tempo_start_recording();
  label_watched_channel();
  if (pip_open) refresh_pip_view();
  lv_obj_t *screen = lv_screen_active();
  lv_obj_add_flag(menu, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(toast, LV_OBJ_FLAG_HIDDEN);
  ui_menu_title_avoid(NULL);
  lv_obj_set_style_bg_opa(screen, LV_OPA_TRANSP, 0);
  style_menu_backdrop();
  ui_subtitles_close_sheet();
  ui_subtitles_expect(media == UI_MEDIA_CHANNEL && channel_subtitles[watched_channel]);
  show_banner(UI_GLYPH_NONE, watched_now, 0);
  clear_start_activity();
  slow_start_timer = lv_timer_create(show_slow_start, SLOW_START_MS, NULL);
  lv_timer_set_repeat_count(slow_start_timer, 1);
  begin_playback(was_playing);
}

static void begin_playback(int was_playing) {
  const enum ui_lock_reason reason = watched_lock_reason();
  if (reason == UI_LOCK_NONE) {
    playback_locked = 0;
    ui_lock_screen_hide();
    play_watched();
    return;
  }
  forget_pip();
  if (was_playing && stop_handler) stop_handler();
  lock_watched(reason);
}

static void play_watched(void) {
  tv_asked_at = lv_tick_get();
  ui_tempo_start_recording();
  if (watched_media == UI_MEDIA_RECORDING) recording_handler(chosen_action, watched_channel);
  else if (watched_media == UI_MEDIA_FILE) ui_media_begin(ui_parental_media_allowed(UI_MEDIA_KIND_VIDEO,
    watched_file_key));
  else play_handler(UI_MEDIA_CHANNEL, watched_channel);
}

static void expect_progress(enum ui_media media) {
  progress_position = 0;
  progress_length = 0;
  if (media == UI_MEDIA_FILE) {
    ui_media_expected_progress(&progress_position, &progress_length);
    return;
  }
  const struct ui_recording *recording = media == UI_MEDIA_RECORDING
    ? ui_recordings_find(recording_uuids[chosen_recording])
    : NULL;
  if (!recording) return;
  progress_position = recording_start_place(recording);
  progress_length = recording->duration_seconds;
}

static int recording_start_place(const struct ui_recording *recording) {
  if (chosen_action == UI_RECORDING_CONTINUE) return recording->position_seconds;
  if (chosen_action != UI_RECORDING_START_OVER || !recording->began_at) return 0;
  const int64_t before = recording->start_time - recording->began_at;
  return before > 0 && before < recording->duration_seconds ? (int)before : 0;
}

static void note_watched_recording(int index) {
  snprintf(watched_recording_uuid, sizeof watched_recording_uuid, "%s", recording_uuids[index]);
  snprintf(watched_recording_title, sizeof watched_recording_title, "%s",
    recording_titles[index]);
  snprintf(watched_recording_channel, sizeof watched_recording_channel, "%s",
    recording_channels[index]);
  watched_recording_rating = recording_ratings[index];
  watched_recording_blocked = recording_blocked[index];
}

static void refresh_watched_recording(void) {
  if (watched_media != UI_MEDIA_RECORDING || !watched_recording_uuid[0]) return;
  for (int i = 0; i < recording_count; i++) {
    if (strcmp(recording_uuids[i], watched_recording_uuid)) continue;
    watched_channel = i;
    watched_recording_rating = recording_ratings[i];
    watched_recording_blocked = recording_blocked[i];
    return;
  }
  if (watching && playback_locked) ui_stop_watching();
}

static enum ui_lock_reason watched_lock_reason(void) {
  if (watched_media == UI_MEDIA_FILE) return file_allowed() ? UI_LOCK_NONE : UI_LOCK_UNRATED;
  const int recording = watched_media == UI_MEDIA_RECORDING;
  if (!recording && (watched_channel < 0 || watched_channel >= channel_count)) return UI_LOCK_NONE;
  if (!recording && is_stream(watched_channel)) return stream_lock_reason(watched_channel);
  const struct ui_watch_subject subject = {
    recording ? watched_recording_blocked : channel_blocked[watched_channel],
    ui_rating_checked(recording ? watched_recording_rating : channel_ratings[watched_channel]),
    !recording && channel_radio[watched_channel],
  };
  char key[UI_UNLOCK_KEY_SIZE];
  watched_lock_key(key, sizeof key);
  return ui_parental_lock_reason(subject, key);
}

static int file_allowed(void) {
  return ui_parental_media_allowed(ui_media_now()->kind, watched_file_key);
}

static void watched_lock_key(char *out, size_t size) {
  if (watched_media == UI_MEDIA_FILE) {
    snprintf(out, size, "%s", watched_file_key);
    return;
  }
  if (watched_media == UI_MEDIA_RECORDING) {
    snprintf(out, size, "recording:%.*s", (int)(size > 11 ? size - 11 : 0),
      watched_recording_uuid);
    return;
  }
  snprintf(out, size, "%s", channel_uuids[watched_channel]);
}

static void describe_watched_lock(enum ui_lock_reason reason, struct ui_lock_view *view,
  char *title, char *detail, size_t size) {
  const int recording = watched_media == UI_MEDIA_RECORDING;
  const int index = watched_channel;
  if (watched_media == UI_MEDIA_FILE) {
    ui_text_fit(title, size, banner_name, ui_media_now()->title, BANNER_WIDTH, 1);
    ui_text_fit(detail, size, banner_detail, ui_media_now()->line, BANNER_WIDTH, 1);
    *view = (struct ui_lock_view){.title = title, .detail = detail, .reason = reason, .file = 1};
    return;
  }
  if (recording) {
    snprintf(title, size, "%s", watched_recording_title);
    snprintf(detail, size, "%s", watched_recording_channel);
  } else {
    const char *now = channel_now[index];
    const char *programme = strncmp(now, "Now: ", 5) ? now : now + 5;
    snprintf(title, size, "%s", programme[0] && !is_stream(index) ? programme : channel_names[index]);
    describe_live_lock_detail(index, detail, size);
  }
  view->title = title;
  view->detail = detail;
  view->reason = reason;
  view->live = !recording;
  view->rating = ui_rating_checked(recording ? watched_recording_rating : channel_ratings[index]);
}

static void describe_live_lock_detail(int index, char *out, size_t size) {
  if (is_stream(index)) {
    snprintf(out, size, "%s", STREAM_DETAIL_TEXT);
    return;
  }
  if (!channel_now_start[index] || channel_now_stop[index] <= channel_now_start[index]) {
    snprintf(out, size, "%s", channel_names[index]);
    return;
  }
  char span[48];
  ui_guide_format_span(channel_now_start[index], channel_now_stop[index],
    ui_guide_clock_24_hour(), span, sizeof span);
  snprintf(out, size, "%s \xc2\xb7 %s", channel_names[index], span);
}

static void lock_watched(enum ui_lock_reason reason) {
  static char title[UI_LONG_TEXT];
  static char detail[UI_LONG_TEXT];
  struct ui_lock_view view;
  describe_watched_lock(reason, &view, title, detail, sizeof title);
  playback_locked = 1;
  clear_start_activity();
  cancel_banner_timer();
  hide_banner(NULL);
  ui_lock_screen_show(&view);
  if (!ui_game_playing()) return;
  if (ui_kids_in_use()) ui_end_waiting_tv();
  else if (!ui_pin_asking_for(UI_PIN_WATCH)) ask_watched_pin();
}

static void ask_watched_pin(void) {
  static char title[UI_LONG_TEXT];
  static char detail[UI_LONG_TEXT];
  struct ui_lock_view view;
  describe_watched_lock(watched_lock_reason(), &view, title, detail, sizeof title);
  ui_lock_screen_ask_pin(&view, watched_pin_answered);
}

static void watched_pin_answered(int passed) {
  if (!passed) ui_end_waiting_tv();
  if (!passed || !playback_locked || !(watching || live_behind_menu)) return;
  char key[UI_UNLOCK_KEY_SIZE];
  watched_lock_key(key, sizeof key);
  const int live = watched_media == UI_MEDIA_CHANNEL;
  ui_parental_unlock(key, live ? channel_now_stop[watched_channel] : 0);
  playback_locked = 0;
  ui_lock_screen_hide();
  if (watching) show_banner(UI_GLYPH_NONE, watched_now, 0);
  clear_start_activity();
  slow_start_timer = lv_timer_create(show_slow_start, SLOW_START_MS, NULL);
  lv_timer_set_repeat_count(slow_start_timer, 1);
  play_watched();
}

static int handle_locked_key(enum ui_key key) {
  if (key == UI_KEY_OK) {
    ask_watched_pin();
    return 1;
  }
  const int leaving = key == UI_KEY_BACK || key == UI_KEY_EXIT || key == UI_KEY_MENU ||
    key == UI_KEY_STOP || key == UI_KEY_GUIDE;
  const int zapping = watched_media == UI_MEDIA_CHANNEL && (key == UI_KEY_UP ||
    key == UI_KEY_DOWN || key == UI_KEY_CHANNEL_UP || key == UI_KEY_CHANNEL_DOWN);
  return !leaving && !zapping;
}

static void end_watched_lock(void) {
  forget_stream_unlock(-1);
  const int keyed = watched_media == UI_MEDIA_FILE ||
    (watched_media == UI_MEDIA_RECORDING && watched_recording_uuid[0]);
  if (keyed) {
    char key[UI_UNLOCK_KEY_SIZE];
    watched_lock_key(key, sizeof key);
    ui_parental_forget(key);
  }
  playback_locked = 0;
  ui_lock_screen_hide();
}

static void recheck_watched_lock(void) {
  if (!(watching || live_behind_menu)) return;
  const int pip_locked = pip_open &&
    (channel_locked(pip_window_channel()) || channel_locked(pip_big_channel()));
  if (pip_locked) close_pip_window();
  refresh_watched_recording();
  if (!watching && !live_behind_menu) return;
  const enum ui_lock_reason reason = watched_lock_reason();
  if (reason == UI_LOCK_NONE && playback_locked) {
    playback_locked = 0;
    ui_pin_drop(UI_PIN_WATCH);
    ui_lock_screen_hide();
    if (watching) show_banner(UI_GLYPH_NONE, watched_now, 1);
    play_watched();
    return;
  }
  if (reason == UI_LOCK_NONE || (playback_locked && !lock_view_stale(reason))) return;
  forget_pip();
  if (watched_media == UI_MEDIA_FILE && !playback_locked) ui_media_resume_here(progress_position);
  const int resumes = !playback_locked && watched_media == UI_MEDIA_RECORDING && progress_position > 0;
  if (resumes) chosen_action = UI_RECORDING_CONTINUE;
  if (!playback_locked && stop_handler) stop_handler();
  lock_watched(reason);
}

static int lock_view_stale(enum ui_lock_reason reason) {
  static char shown[UI_LONG_TEXT * 2];
  char now[UI_LONG_TEXT * 2];
  const int index = watched_channel;
  const int live = watched_media == UI_MEDIA_CHANNEL && index >= 0 && index < channel_count;
  snprintf(now, sizeof now, "%d|%s|%d", (int)reason, live ? channel_now[index] : "",
    live ? channel_ratings[index] : watched_recording_rating);
  if (!strcmp(now, shown)) return 0;
  snprintf(shown, sizeof shown, "%s", now);
  return 1;
}

void ui_parental_changed(void) {
  recheck_watched_lock();
}

static void stop_watching(void) {
  if (on_demand()) end_watched_lock();
  ui_up_next_watch("");
  ui_help_hide();
  ui_subtitles_close_sheet();
  watching = 0;
  picture_waits = 0;
  ad_break_end = -1;
  refresh_ad_pill();
  clear_start_activity();
  hide_banner(NULL);
  style_menu_backdrop();
  lv_obj_remove_flag(menu, LV_OBJ_FLAG_HIDDEN);
  fit_toast_to_menu();
  if (watched_media == UI_MEDIA_FILE) ui_media_stopped();
}

static int on_demand(void) {
  return watched_media != UI_MEDIA_CHANNEL;
}

void ui_watch_media(void) {
  if (live_behind_menu) stop_live_behind_menu();
  start_watching(UI_MEDIA_FILE);
}

void ui_leave_media(void) {
  if (!watching || watched_media != UI_MEDIA_FILE) return;
  stop_watching();
  if (stop_handler) stop_handler();
  show_section();
}

void ui_media_now_changed(void) {
  if (!watching || watched_media != UI_MEDIA_FILE) return;
  label_watched_channel();
  if (banner_programme) snprintf(banner_detail_full, sizeof banner_detail_full, "%s", watched_now);
  if (banner_showing()) layout_banner();
  refresh_radio_screen();
}

void ui_stop_for_photos(void) {
  if (live_behind_menu) stop_live_behind_menu();
}

static void show_menu_over_live(void) {
  live_behind_menu = 1;
  stop_watching();
  jump_to_watched_row();
}

static int guide_focused(void) {
  return section == SECTION_GUIDE && area == AREA_CONTENT;
}

static void return_to_live_list(void) {
  section = SECTION_LIVE;
  area = AREA_CONTENT;
}

static void jump_to_watched_row(void) {
  const int row = shown_row_of(watched_channel);
  if (watched_media != UI_MEDIA_CHANNEL || row < 0) return;
  rows[SECTION_LIVE] = row;
  ui_list_jump_to_row(panels[SECTION_LIVE], row);
}

static void resume_live(void) {
  ui_media_cancel_waiting_start();
  prefetch_channel = -1;
  ui_search_hide();
  ui_guide_end_visit();
  live_behind_menu = 0;
  watching = 1;
  settings_unlocked = 0;
  lv_obj_add_flag(menu, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(toast, LV_OBJ_FLAG_HIDDEN);
  ui_menu_title_avoid(NULL);
  style_menu_backdrop();
  if (!playback_locked) show_banner(current_glyph(), watched_now, 1);
}

void ui_prepare_for_game(void) {
  ui_media_cancel_waiting_start();
  ui_scroll_thumb_hide();
  if (live_behind_menu) stop_live_behind_menu();
  ui_settings_lock_again();
}

static void stop_live_behind_menu(void) {
  end_watched_lock();
  forget_pip();
  live_behind_menu = 0;
  if (stop_handler) stop_handler();
  playback_speed = 1;
  style_menu_backdrop();
}

static void style_menu_backdrop(void) {
  lv_obj_t *screen = lv_screen_active();
  const int see_through = watching || live_behind_menu;
  const lv_opa_t menu_opacity = live_behind_menu
    ? (lv_opa_t)(live_menu_dim_percent * LV_OPA_COVER / 100)
    : LV_OPA_COVER;
  lv_obj_set_style_bg_opa(screen, see_through ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
  lv_obj_set_style_bg_opa(menu, menu_opacity, 0);
  refresh_radio_screen();
  if (live_behind_menu) relabel_live_menu_hint();
  if (live_behind_menu) lv_obj_remove_flag(live_menu_hint, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(live_menu_hint, LV_OBJ_FLAG_HIDDEN);
  if (!live_behind_menu) lv_obj_add_flag(pip_list_hint, LV_OBJ_FLAG_HIDDEN);
  refresh_pip_label();
  lv_obj_invalidate(screen);
}

static void show_banner(enum ui_glyph glyph, const char *detail, int auto_hide) {
  if (ui_up_next_showing()) return;
  const int skipped = glyph == UI_GLYPH_SKIP_BACK
    ? ui_skip_back_seconds()
    : ui_skip_forward_seconds();
  banner_mark = glyph;
  ui_glyph_set(banner_glyph, glyph == UI_GLYPH_PLAY ? UI_GLYPH_NONE : glyph,
    ui_skip_ring_number(skipped));
  cancel_live_info_hold();
  if (live_info_open && banner_showing()) replace_live_info();
  else if (live_info_open) close_live_info();
  banner_programme = detail == watched_now;
  const int no_signal = banner_programme && recording_no_signal &&
    watched_media == UI_MEDIA_RECORDING;
  char with_tempo[UI_LONG_TEXT * 2];
  if (detail == watched_now) {
    detail = watched_media == UI_MEDIA_CHANNEL ? live_banner_detail()
      : ui_tempo_banner_detail(watched_now, with_tempo, sizeof with_tempo);
    if (no_signal) detail = RECORDING_NO_SIGNAL_TEXT;
  }
  snprintf(banner_detail_full, sizeof banner_detail_full, "%s", detail[0] ? detail : "Live");
  layout_banner();
  lv_obj_remove_flag(banner, LV_OBJ_FLAG_HIDDEN);
  place_caption();
  refresh_radio_screen();
  cancel_banner_timer();
  if (auto_hide && !no_signal) hide_banner_later();
}

static void hide_banner_later(void) {
  cancel_banner_timer();
  banner_timer = lv_timer_create(hide_banner, BANNER_SHOW_MS, NULL);
  lv_timer_set_repeat_count(banner_timer, 1);
}

static void layout_banner(void) {
  const int text_x = banner_text_x();
  const int inner_width = banner_inner_width();
  const int progress = progress_shown();
  const int glyph = !lv_obj_has_flag(banner_glyph, LV_OBJ_FLAG_HIDDEN);
  const int live = glyph && banner_mark == UI_GLYPH_LIVE;
  const int mark_x = text_x - (live ? (GLYPH_SIZE - RECORD_DOT_SIZE) / 2 : 0);
  const int mark_room = live ? RECORD_DOT_SIZE + LIVE_DOT_GAP : GLYPH_SIZE + GLYPH_GAP;
  const int detail_x = text_x + (glyph ? mark_room : 0);
  const int name_line = lv_font_get_line_height(ui_fonts.section);
  const int body_line = lv_font_get_line_height(ui_fonts.body);
  const int timed = progress && on_demand();
  const int recording = watched_channel_recording();
  const int name_x = text_x + (recording ? RECORD_DOT_SIZE + RECORD_DOT_GAP : 0);
  show_banner_hint(watching && ui_subtitles_offered() && !(pip_open && pip_focus_window));
  if (progress) refresh_progress();
  if (details_wanted()) expand_banner(progress);
  struct ui_banner_pose goal;
  describe_banner_goal(&goal);
  const int name_y = goal.height - goal.text_place - banner_inset();
  const int detail_y = name_y + banner_line_step();
  const int centre = name_y + (banner_line_step() + body_line) / 2;
  const int stack_bottom = banner_hint_top(goal.height) + hint_stack_height(wanted_hint_count()) -
    banner_inset();
  banner_header_height = on_demand() ? ON_DEMAND_HEADER : BANNER_HEIGHT - 2 * banner_inset();
  const int spinner_on = !lv_obj_has_flag(banner_spinner, LV_OBJ_FLAG_HIDDEN);
  const int spinner_size = lv_obj_get_style_width(banner_spinner, 0);
  const int hint_cut = wanted_hint_count() ? wanted_hint_width() + HINT_SIDE_GAP : 0;
  const int time_cut = timed ? TIME_WIDTH : 0;
  const int spinner_right = timed ? time_cut : hint_cut;
  const int spinner_cut = spinner_right + spinner_size + HINT_SIDE_GAP;
  const int spinner_centre = timed ? detail_y + body_line / 2 : centre;
  lv_obj_align(banner_spinner, LV_ALIGN_TOP_RIGHT, -spinner_right,
    spinner_centre - spinner_size / 2);
  lv_obj_align(banner_number, LV_ALIGN_TOP_LEFT, 0,
    centre - lv_font_get_line_height(ui_fonts.title) / 2);
  const int name_room = inner_width - name_x - (spinner_on && !timed ? spinner_cut : hint_cut);
  lv_obj_set_size(banner_name, place_banner_globe(name_x, name_y, name_room), name_line);
  fit_banner_label(banner_name, banner_name_full);
  place_banner_recording(recording, text_x, name_y);
  lv_obj_align(banner_name, LV_ALIGN_TOP_LEFT, name_x, name_y);
  lv_obj_align(banner_glyph, LV_ALIGN_TOP_LEFT, mark_x, detail_y + (body_line - GLYPH_SIZE) / 2);
  const int stacked_cut = hint_cut && stack_bottom > detail_y ? hint_cut : 0;
  const int resting_cut = stacked_cut > time_cut ? stacked_cut : time_cut;
  const int detail_cut = spinner_on || timed ? spinner_cut : resting_cut;
  lv_obj_set_size(banner_detail, inner_width - detail_x - detail_cut, body_line);
  fit_banner_label(banner_detail, banner_detail_full);
  lv_obj_align(banner_detail, LV_ALIGN_TOP_LEFT, detail_x, detail_y);
  place_banner_chip(detail_x, detail_y, body_line);
  lv_obj_align(banner_time, LV_ALIGN_TOP_RIGHT, 0,
    detail_y + body_line - lv_font_get_line_height(ui_fonts.meta) - ui_px(1));
  if (timed) lv_obj_remove_flag(banner_time, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(banner_time, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_bg_color(banner_progress,
    lv_color_hex(recording ? COLOUR_RECORD : COLOUR_PRIMARY), LV_PART_INDICATOR);
  place_banner_side();
  ui_banner_motion_to(&goal, !banner_showing());
}

static void describe_banner_goal(struct ui_banner_pose *goal) {
  const int bar = progress_shown();
  const int stack = hint_stack_height(wanted_hint_count());
  const int barred = BANNER_HINT_MARGIN + stack + BANNER_BAR_GAP + BANNER_BAR_ROOM;
  const int resting = bar && !on_demand() ? LV_MAX(BANNER_HEIGHT, barred) : BANNER_HEIGHT;
  const int group = banner_line_step() + lv_font_get_line_height(ui_fonts.body);
  const int text_top = on_demand() ? banner_inset() + (ON_DEMAND_HEADER - group) / 2
    : (BANNER_HEIGHT - group) / 2;
  *goal = *ui_banner_motion_goal();
  goal->height = details_wanted() ? live_info_full_height : resting;
  goal->details = details_wanted() ? UI_BANNER_OPEN : 0;
  goal->text_place = (details_wanted() ? goal->height : BANNER_HEIGHT) - text_top;
  goal->bar_opa = bar ? LV_OPA_COVER : LV_OPA_TRANSP;
  int top = banner_hint_top(goal->height);
  for (int i = 0; i < UI_BANNER_HINTS; i++) {
    goal->hint_opa[i] = banner_hints[i].wanted ? LV_OPA_COVER : LV_OPA_TRANSP;
    if (!banner_hints[i].wanted) continue;
    goal->hint_place[i] = goal->height - top;
    top += HINT_ROW_HEIGHT + HINT_STACK_GAP;
  }
}

static int banner_hint_top(int height) {
  const int stack = hint_stack_height(wanted_hint_count());
  if (on_demand()) {
    const int group = banner_line_step() + lv_font_get_line_height(ui_fonts.body);
    const int name_line = lv_font_get_line_height(ui_fonts.section);
    return banner_inset() + (ON_DEMAND_HEADER - group) / 2 + (name_line - stack) / 2;
  }
  if (details_wanted()) return (BANNER_HEIGHT - stack) / 2;
  const int centred = (height - stack) / 2;
  const int over_bar = height - BANNER_BAR_ROOM - BANNER_BAR_GAP - stack;
  return progress_shown() && over_bar < centred ? over_bar : centred;
}

static int banner_line_step(void) {
  if (on_demand()) return ON_DEMAND_LINE_STEP;
  return LIVE_LINE_STEP - lv_font_get_line_height(ui_fonts.body);
}

static int banner_inset(void) {
  return lv_obj_get_style_space_top(banner, LV_PART_MAIN);
}

static int hint_stack_height(int count) {
  return count ? count * HINT_ROW_HEIGHT + (count - 1) * HINT_STACK_GAP : 0;
}

static int wanted_hint_count(void) {
  int count = 0;
  for (int i = 0; i < UI_BANNER_HINTS; i++) count += banner_hints[i].wanted;
  return count;
}

static int wanted_hint_width(void) {
  int widest = 0;
  for (int i = 0; i < UI_BANNER_HINTS; i++) {
    if (!banner_hints[i].wanted) continue;
    lv_obj_update_layout(banner_hints[i].box);
    widest = LV_MAX(widest, lv_obj_get_width(banner_hints[i].box));
  }
  return widest;
}

static void apply_banner_pose(const struct ui_banner_pose *pose) {
  const int width = eased(BANNER_WIDTH / 2, live_info_width() / 2, pose->details) * 2;
  lv_obj_set_size(banner, width, pose->height);
  ui_live_info_clip(width - 2 * BANNER_PAD_X);
  shift_banner_header(pose);
  place_banner_hints(pose);
  show_banner_bar(pose);
  place_caption();
}

static void shift_banner_header(const struct ui_banner_pose *pose) {
  const struct ui_banner_pose *goal = ui_banner_motion_goal();
  const int down = pose->height - pose->text_place - goal->height + goal->text_place;
  const int across = live_info_open ? eased(BANNER_TEXT_X - open_text_x(), 0, pose->details) : 0;
  lv_obj_t *const header[] = {banner_name, banner_detail, banner_chip, banner_glyph,
    banner_recording, banner_globe};
  lv_obj_t *const sides[] = {banner_number, banner_spinner, banner_time};
  for (size_t i = 0; i < sizeof header / sizeof header[0]; i++) {
    shift_object(header[i], across, down);
  }
  for (size_t i = 0; i < sizeof sides / sizeof sides[0]; i++) {
    shift_object(sides[i], 0, down);
  }
}

static void shift_object(lv_obj_t *object, int across, int down) {
  if (lv_obj_get_style_translate_x(object, 0) != across) {
    lv_obj_set_style_translate_x(object, across, 0);
  }
  if (lv_obj_get_style_translate_y(object, 0) != down) {
    lv_obj_set_style_translate_y(object, down, 0);
  }
}

static void place_banner_hints(const struct ui_banner_pose *pose) {
  for (int i = 0; i < UI_BANNER_HINTS; i++) {
    lv_obj_t *box = banner_hints[i].box;
    const lv_opa_t opa = (lv_opa_t)pose->hint_opa[i];
    lv_obj_set_y(box, pose->height - pose->hint_place[i] - banner_inset());
    if (lv_obj_get_style_opa(box, 0) != opa) lv_obj_set_style_opa(box, opa, 0);
    if (opa) lv_obj_remove_flag(box, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(box, LV_OBJ_FLAG_HIDDEN);
  }
}

static void show_banner_bar(const struct ui_banner_pose *pose) {
  const lv_opa_t opa = (lv_opa_t)pose->bar_opa;
  place_banner_bar(pose->details);
  if (lv_obj_get_style_opa(banner_progress, 0) != opa) {
    lv_obj_set_style_opa(banner_progress, opa, 0);
  }
  if (opa) lv_obj_remove_flag(banner_progress, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(banner_progress, LV_OBJ_FLAG_HIDDEN);
}

static void place_banner_bar(int details) {
  const int rest_x = on_demand() ? 0 : BANNER_TEXT_X;
  const int left = eased(rest_x, open_text_x(), details);
  const int right = eased(BANNER_INNER_WIDTH, live_info_width() - 2 * BANNER_PAD_X, details);
  lv_obj_set_width(banner_progress, right - left);
  lv_obj_set_x(banner_progress, left);
}

static int eased(int from, int to, int amount) {
  return from + (to - from) * amount / UI_BANNER_OPEN;
}

static int details_wanted(void) {
  return live_info_open && !live_info_closing;
}

static int banner_text_x(void) {
  if (on_demand()) return 0;
  return live_info_open ? open_text_x() : BANNER_TEXT_X;
}

static int banner_inner_width(void) {
  return live_info_open ? live_info_width() - 2 * BANNER_PAD_X : BANNER_INNER_WIDTH;
}

static int synopsis_lines(void) {
  return ui_pip_side(1) ? NARROW_SYNOPSIS_LINES : LIVE_INFO_SYNOPSIS_LINES;
}

static int open_text_x(void) {
  return ui_pip_side(1) ? BANNER_TEXT_X : ui_live_info_text_x();
}

static int live_info_width(void) {
  return ui_pip_side(1) ? BANNER_WIDTH : LIVE_INFO_WIDTH;
}

static void place_banner_side(void) {
  const int side = ui_pip_side(1);
  if (side < 0) lv_obj_align(banner, LV_ALIGN_BOTTOM_RIGHT, -SCREEN_PAD, -SCREEN_PAD);
  else if (side > 0) lv_obj_align(banner, LV_ALIGN_BOTTOM_LEFT, SCREEN_PAD, -SCREEN_PAD);
  else lv_obj_align(banner, LV_ALIGN_BOTTOM_MID, 0, -SCREEN_PAD);
}

static void expand_banner(int progress) {
  const int top = BANNER_HINT_MARGIN + hint_stack_height(UI_BANNER_HINTS) + LIVE_INFO_GAP -
    banner_inset();
  live_info_view.synopsis_lines = synopsis_lines();
  const int body = ui_live_info_fill(&live_info_view, top, live_info_width() - 2 * BANNER_PAD_X);
  live_info_full_height = top + body + 2 * BANNER_PAD_Y + LIVE_INFO_BOTTOM_PAD +
    (progress ? PROGRESS_ROOM : 0);
}

static void request_live_info(void) {
  if (live_info_hold_timer) return;
  const uint32_t event = watched_event_id();
  const int waiting = !ui_live_info_has_details(event) && ui_live_info_pictures_enabled() &&
    ui_guide_request_live_details(watched_channel_number(), event);
  if (!waiting) {
    open_live_info();
    return;
  }
  cancel_banner_timer();
  live_info_held_event = event;
  live_info_hold_timer = lv_timer_create(end_live_info_hold, LIVE_DETAILS_HOLD_MS, NULL);
  lv_timer_set_repeat_count(live_info_hold_timer, 1);
}

static void end_live_info_hold(lv_timer_t *timer) {
  if (timer) live_info_hold_timer = NULL;
  else cancel_live_info_hold();
  if (watching && banner_showing()) open_live_info();
}

static void cancel_live_info_hold(void) {
  if (live_info_hold_timer) lv_timer_delete(live_info_hold_timer);
  live_info_hold_timer = NULL;
}

static void release_live_info_hold(void) {
  cancel_live_info_hold();
  restart_live_info_timer(hide_banner, BANNER_SHOW_MS);
}

static void prefetch_live_details(lv_timer_t *timer) {
  (void)timer;
  if (!live_details_prefetchable()) return;
  const int number = watched_channel_number();
  const uint32_t event = watched_event_id();
  if (number != prefetch_channel || event != prefetch_event) {
    prefetch_channel = number;
    prefetch_event = event;
    prefetch_seen_at = lv_tick_get();
    prefetch_sent = 0;
    return;
  }
  if (prefetch_sent || !event || lv_tick_elaps(prefetch_seen_at) < LIVE_DETAILS_SETTLE_MS) return;
  prefetch_sent = 1;
  if (!ui_live_info_has_details(event)) ui_guide_request_live_details(number, event);
}

static int live_details_prefetchable(void) {
  return watching && watched_media == UI_MEDIA_CHANNEL && !playback_locked && !live_info_open &&
    !live_info_hold_timer && ui_live_info_pictures_enabled();
}

static uint32_t watched_event_id(void) {
  struct ui_live_show show;
  const int found = live_show_of(watched_channel_number(), watched_moment(), &show) > 0;
  return found ? show.event_id : 0;
}

static void open_live_info(void) {
  if (!live_info_open) fill_live_info_view();
  live_info_open = 1;
  live_info_closing = 0;
  live_info_replaced = 0;
  layout_banner();
  restart_live_info_timer(collapse_on_timer, LIVE_INFO_SHOW_MS);
}

static void replace_live_info(void) {
  live_info_closing = 1;
  live_info_replaced = 1;
}

static void collapse_live_info(void) {
  if (!details_wanted()) return;
  live_info_closing = 1;
  layout_banner();
  restart_live_info_timer(hide_banner, LIVE_INFO_MOTION_MS + BANNER_SHOW_MS);
}

static void collapse_on_timer(lv_timer_t *timer) {
  (void)timer;
  banner_timer = NULL;
  collapse_live_info();
}

static void banner_pose_arrived(void) {
  if (!live_info_closing || ui_banner_motion_now()->details) return;
  close_live_info();
  layout_banner();
}

static void restart_live_info_timer(lv_timer_cb_t callback, int ms) {
  cancel_banner_timer();
  banner_timer = lv_timer_create(callback, (uint32_t)ms, NULL);
  lv_timer_set_repeat_count(banner_timer, 1);
}

void ui_live_info_details_arrived(void) {
  if (live_info_hold_timer && ui_live_info_has_details(live_info_held_event)) {
    end_live_info_hold(NULL);
    return;
  }
  if (details_wanted()) layout_banner();
}

static void close_live_info(void) {
  live_info_open = 0;
  live_info_closing = 0;
  live_info_replaced = 0;
  ui_live_info_hide();
}

int ui_banner_area(lv_area_t *area) {
  return ui_object_area(banner, area);
}

int ui_toast_area(lv_area_t *area) {
  return ui_object_area(toast, area);
}

int ui_volume_area(lv_area_t *area) {
  return ui_object_area(volume_box, area);
}

int ui_banner_parts(struct ui_banner_parts *out) {
  memset(out, 0, sizeof *out);
  if (!banner_showing() || !ui_object_area(banner, &out->panel)) return 0;
  out->bar_shown = !lv_obj_has_flag(banner_progress, LV_OBJ_FLAG_HIDDEN);
  out->bar_steps = lv_bar_get_value(banner_progress);
  lv_obj_get_coords(banner_progress, &out->bar);
  lv_obj_get_coords(banner_time, &out->time);
  lv_obj_get_coords(banner_name, &out->name);
  lv_obj_get_coords(banner_detail, &out->detail);
  snprintf(out->time_text, sizeof out->time_text, "%s", lv_label_get_text(banner_time));
  return 1;
}

int ui_banner_top(void) {
  lv_obj_update_layout(banner);
  return lv_obj_get_y(banner);
}

void ui_banner_hints_changed(void) {
  if (watching && banner_showing()) layout_banner();
}

int ui_banner_hint_offset(void) {
  const int stack = hint_stack_height(wanted_hint_count());
  return ui_banner_hint_top() + stack / 2 - banner_header_height / 2;
}

int ui_banner_text_offset(void) {
  lv_obj_update_layout(banner);
  const int top = lv_obj_get_y(banner_name);
  const int bottom = lv_obj_get_y(banner_detail) + lv_obj_get_height(banner_detail);
  return (top + bottom) / 2 - banner_header_height / 2;
}

int ui_banner_hint_count(void) {
  return wanted_hint_count();
}

int ui_banner_hint_top(void) {
  lv_obj_update_layout(banner);
  for (int i = 0; i < UI_BANNER_HINTS; i++) {
    if (banner_hints[i].wanted) return lv_obj_get_y(banner_hints[i].box);
  }
  return 0;
}

int ui_banner_hint_time_gap(void) {
  lv_obj_update_layout(banner);
  return lv_obj_get_y(banner_time) - ui_banner_hint_top() - hint_stack_height(wanted_hint_count());
}

int ui_banner_spinner_shown(void) {
  return !lv_obj_has_flag(banner_spinner, LV_OBJ_FLAG_HIDDEN);
}

int ui_banner_spinner_clear(void) {
  lv_obj_t *const others[] = {banner_hints[0].box, banner_hints[1].box, banner_hints[2].box,
    banner_hints[3].box, banner_name, banner_detail, banner_progress, banner_time};
  lv_area_t spinner;
  if (lv_obj_has_flag(banner_spinner, LV_OBJ_FLAG_HIDDEN)) return 1;
  lv_obj_update_layout(banner);
  lv_obj_get_coords(banner_spinner, &spinner);
  for (size_t i = 0; i < sizeof others / sizeof others[0]; i++) {
    lv_area_t other;
    if (lv_obj_has_flag(others[i], LV_OBJ_FLAG_HIDDEN)) continue;
    lv_obj_get_coords(others[i], &other);
    const int apart = other.x2 < spinner.x1 || spinner.x2 < other.x1 ||
      other.y2 < spinner.y1 || spinner.y2 < other.y1;
    if (!apart) return 0;
  }
  return 1;
}

int ui_live_details_showing(void) {
  return details_wanted();
}

static int live_info_rest_hinted(void) {
  return !details_wanted() && banner_programme && watched_media == UI_MEDIA_CHANNEL &&
    watching && live_info_view_possible();
}

static void fit_banner_label_to(lv_obj_t *label, const char *full, int width) {
  char fitted[UI_LONG_TEXT * 2];
  ui_text_fit(fitted, sizeof fitted, label, full, width, 1);
  lv_label_set_text(label, fitted);
}

static void fit_banner_label(lv_obj_t *label, const char *full) {
  fit_banner_label_to(label, full, lv_obj_get_style_width(label, 0));
}

static void place_banner_chip(int detail_x, int detail_y, int body_line) {
  const enum ui_rating rating = banner_rating();
  ui_rating_chip_set(banner_chip, rating);
  if (rating == UI_RATING_NONE) return;
  lv_obj_update_layout(banner_chip);
  const int chip_room = lv_obj_get_width(banner_chip) + BANNER_CHIP_GAP;
  const int detail_room = lv_obj_get_style_width(banner_detail, 0) - chip_room;
  lv_point_t size;
  fit_banner_label_to(banner_detail, banner_detail_full, detail_room);
  lv_text_get_size(&size, lv_label_get_text(banner_detail), ui_fonts.body, 0, 0, LV_COORD_MAX,
    LV_TEXT_FLAG_NONE);
  const int detail_width = size.x < detail_room ? size.x : detail_room;
  lv_obj_set_width(banner_detail, detail_width);
  lv_obj_align(banner_chip, LV_ALIGN_TOP_LEFT, detail_x + detail_width + BANNER_CHIP_GAP,
    detail_y + (body_line - lv_obj_get_height(banner_chip)) / 2);
}

static enum ui_rating banner_rating(void) {
  if (!banner_programme || playback_locked || watched_media == UI_MEDIA_FILE) return UI_RATING_NONE;
  if (watched_media == UI_MEDIA_RECORDING) return ui_rating_checked(watched_recording_rating);
  if (watched_channel < 0 || watched_channel >= channel_count) return UI_RATING_NONE;
  return ui_rating_checked(channel_ratings[watched_channel]);
}

static int watched_recording_in_progress(void) {
  const struct ui_recording *recording = ui_recordings_find(watched_recording_uuid);
  return recording && recording->recording_now;
}

static int watched_channel_recording(void) {
  if (watched_media == UI_MEDIA_RECORDING) return watched_recording_in_progress();
  if (watched_media != UI_MEDIA_CHANNEL || watched_channel >= channel_count) return 0;
  if (channel_recording[watched_channel]) return 1;
  return watched_show_records();
}

static int watched_show_records(void) {
  const int number = watched_channel_number();
  if (manual_recording_on(number)) return 1;
  struct ui_live_show show;
  if (live_show_of(number, watched_moment(), &show) > 0 && show.mark_state) return 1;
  return show.next_recording || other_recording_on(number) != NULL;
}

static void place_banner_recording(int recording, int text_x, int name_y) {
  if (!recording) {
    lv_obj_add_flag(banner_recording, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  const int line_height = lv_font_get_line_height(ui_fonts.section);
  lv_obj_align(banner_recording, LV_ALIGN_TOP_LEFT, text_x,
    name_y + (line_height - RECORD_DOT_SIZE) / 2);
  lv_obj_remove_flag(banner_recording, LV_OBJ_FLAG_HIDDEN);
}

static void show_banner_hint(int subtitles) {
  for (int i = 0; i < UI_BANNER_HINTS; i++) banner_hints[i].wanted = 0;
  if (!watching || ui_kids_in_use()) return;
  if (subtitles) want_hint(BANNER_HINT_SUBTITLES, "", "Subtitles");
  const char *record_text = watched_media == UI_MEDIA_CHANNEL ? record_hint_text() : NULL;
  if (record_text) want_hint(BANNER_HINT_RECORD, "", record_text);
  if (stop_hinted()) want_hint(BANNER_HINT_STOP, "Stop", "End recording");
  if (live_info_rest_hinted()) want_hint(BANNER_HINT_INFO, "Info", "More");
  if (details_wanted()) want_hint(BANNER_HINT_INFO, "Back", "Close");
}

static void want_hint(enum banner_hint hint, const char *key, const char *text) {
  struct banner_hint_slot *slot = &banner_hints[hint];
  slot->wanted = 1;
  if (!strcmp(slot->text, text)) return;
  snprintf(slot->text, sizeof slot->text, "%s", text);
  lv_obj_clean(slot->box);
  if (hint == BANNER_HINT_SUBTITLES) ui_colour_hint(slot->box, COLOUR_KEY_YELLOW, text);
  else if (hint == BANNER_HINT_RECORD) ui_record_hint(slot->box, text);
  else ui_key_hint(slot->box, key, text);
  lv_obj_set_height(lv_obj_get_child(slot->box, 0), HINT_ROW_HEIGHT);
}

static void fill_live_info_view(void) {
  const int number = watched_channel_number();
  struct ui_live_show show;
  const int found = live_show_of(number, watched_moment(), &show) > 0;
  const int clock_24 = ui_guide_clock_24_hour();
  live_info_event = found ? show.event_id : 0;
  live_info_when[0] = 0;
  live_info_next[0] = 0;
  if (found) {
    char span[UI_LONG_TEXT];
    ui_guide_format_span(show.start, show.stop, clock_24, span, sizeof span);
    char left[UI_TEXT];
    ui_guide_format_length((show.stop - ui_guide_now() + 59) / 60 * 60, left, sizeof left);
    snprintf(live_info_when, sizeof live_info_when, "%s · %s left", span, left);
  }
  if (show.next_title[0]) {
    char at[32];
    ui_guide_format_time(show.next_start, clock_24, 0, at, sizeof at);
    snprintf(live_info_next, sizeof live_info_next, "Next: %s · %s", show.next_title, at);
  }
  snprintf(live_info_title, sizeof live_info_title, "%s", found ? show.title : "");
  const int booked = !show.mark_state && !manual_recording_on(number) && show.next_recording;
  snprintf(live_info_subtitle, sizeof live_info_subtitle, "%s%s%s",
    found && booked ? show.title : "", found && booked && show.subtitle[0] ? " · " : "",
    found ? show.subtitle : "");
  snprintf(live_info_synopsis, sizeof live_info_synopsis, "%s", found ? show.description : "");
  const int64_t length = show.stop - show.start;
  live_info_view = (struct ui_live_info_view){
    .event_id = live_info_event,
    .channel_number = number,
    .channel_name = channel_names[watched_channel],
    .title = live_info_title,
    .episode = live_info_subtitle,
    .when = live_info_when,
    .rating = banner_rating(),
    .advice = show.advice,
    .synopsis = live_info_synopsis,
    .next = live_info_next,
    .progress_per_mille = found && length > 0
      ? (int)((ui_guide_now() - show.start) * 1000 / length)
      : 0,
    .recording = found && (show.mark_state || watched_channel_recording()),
    .series_mark = show.series_mark,
  };
}

static int stop_hinted(void) {
  return watching && watched_media == UI_MEDIA_CHANNEL && watched_show_records();
}

static int banner_showing(void) {
  return !lv_obj_has_flag(banner, LV_OBJ_FLAG_HIDDEN);
}

static void place_caption(void) {
  refresh_seek_picture();
  place_caption_text();
}

static void refresh_seek_picture(void) {
  const int seeking = watching && watched_media == UI_MEDIA_RECORDING && playback_speed != 1 &&
    banner_showing() && progress_length > 0;
  if (!seeking) {
    ui_seek_picture_hide();
    return;
  }
  lv_area_t bar;
  lv_obj_update_layout(banner);
  lv_obj_get_coords(banner_progress, &bar);
  struct ui_seek_moment moment = {
    .position = progress_position > progress_length ? progress_length : progress_position,
    .length = progress_length,
    .speed = playback_speed,
    .bar_left = bar.x1,
    .bar_width = lv_area_get_width(&bar),
    .bottom = SCREEN_HEIGHT - SCREEN_PAD - BANNER_HEIGHT - SEEK_PICTURE_GAP,
  };
  format_clock(moment.position, moment.time, sizeof moment.time);
  ui_seek_picture_show(&moment);
}

void ui_seek_picture_changed(void) {
  place_caption_text();
}

static void place_caption_text(void) {
  const int height = ui_banner_motion_now()->height;
  const int clear_bottom = SCREEN_HEIGHT - SCREEN_PAD;
  const int above_banner = clear_bottom - height - CAPTION_GAP;
  const int lifted = clear_bottom - CAPTION_LIFT;
  const int bottom = banner_showing() && above_banner < lifted ? above_banner : lifted;
  ui_subtitles_place(bottom, watching && !ui_seek_picture_showing());
  refresh_pip_label();
}

static void refresh_pip_label(void) {
  ui_pip_refresh(watching && banner_showing() && !live_info_open);
}

static int open_subtitles_sheet(void) {
  if (ui_subtitles_open_sheet(watched_media)) hide_banner(NULL);
  return 1;
}

static void refresh_progress(void) {
  if (on_demand()) {
    refresh_on_demand_progress();
    return;
  }
  ui_ad_marks_place(0, 0);
  const int span = timeshift.buffered_seconds;
  const int behind = timeshift.behind_seconds > span ? span : timeshift.behind_seconds;
  lv_bar_set_value(banner_progress, (span - behind) * PROGRESS_STEPS / span, LV_ANIM_OFF);
}

static void refresh_on_demand_progress(void) {
  const int marked = watched_media == UI_MEDIA_RECORDING && progress_length > 0;
  const int position = progress_position > progress_length ? progress_length : progress_position;
  ui_ad_marks_place(marked ? position : 0, marked ? progress_length : 0);
  if (progress_length <= 0) {
    lv_bar_set_value(banner_progress, 0, LV_ANIM_OFF);
    lv_label_set_text(banner_time, "");
    return;
  }
  char at[16];
  char length[16];
  lv_bar_set_value(banner_progress, position * PROGRESS_STEPS / progress_length, LV_ANIM_OFF);
  format_clock(position, at, sizeof at);
  format_clock(progress_length, length, sizeof length);
  lv_label_set_text_fmt(banner_time, "%s / %s", at, length);
}

static int progress_shown(void) {
  if (!watching) return 0;
  if (on_demand()) return 1;
  return timeshift.shifted && timeshift.buffered_seconds > 0;
}

static enum ui_glyph current_glyph(void) {
  if (!on_demand() && !timeshift.shifted) return UI_GLYPH_NONE;
  if (player_paused) return UI_GLYPH_PAUSE;
  return speed_glyph(playback_speed);
}

static enum ui_glyph speed_glyph(int speed) {
  if (speed > 1) return UI_GLYPH_FAST_FORWARD;
  return speed < 0 ? UI_GLYPH_REWIND : UI_GLYPH_PLAY;
}

static void format_clock(int seconds, char *out, size_t size) {
  if (seconds >= 3600) {
    snprintf(out, size, "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
    return;
  }
  snprintf(out, size, "%d:%02d", seconds / 60, seconds % 60);
}

static void cancel_banner_timer(void) {
  if (banner_timer) lv_timer_delete(banner_timer);
  banner_timer = NULL;
}

static void hide_banner(lv_timer_t *timer) {
  if (timer) banner_timer = NULL;
  else cancel_banner_timer();
  if (timer && picture_waits && watching) return;
  cancel_live_info_hold();
  if (live_info_open) close_live_info();
  ui_banner_motion_stop();
  lv_obj_add_flag(banner, LV_OBJ_FLAG_HIDDEN);
  place_caption();
  refresh_radio_screen();
}

static void handle_watching_key(enum ui_key key) {
  if (live_info_hold_timer && key != UI_KEY_INFO) release_live_info_hold();
  if (playback_locked && handle_locked_key(key)) return;
  if (ui_up_next_handle_key(key)) {
    if (key == UI_KEY_BACK) show_banner(current_glyph(), watched_now, 1);
    return;
  }
  if (ui_radio_take_key() && !leaves_watching(key)) return;
  if (ui_subtitles_handle_key(key, watched_media)) return;
  if (stop_repeated(key)) return;
  if (live_info_open && handle_live_info_key(key)) return;
  const int live = watched_media == UI_MEDIA_CHANNEL;
  if (live && pip_open && handle_pip_key(key)) return;
  if (key == UI_KEY_STOP && live && press_stop_on_recording()) return;
  const int leaving = key == UI_KEY_BACK || key == UI_KEY_EXIT || key == UI_KEY_MENU ||
    key == UI_KEY_STOP || key == UI_KEY_GUIDE;
  const int keeps_playing = key != UI_KEY_STOP && watched_media == UI_MEDIA_CHANNEL;
  if (leaving && keeps_playing) {
    show_menu_over_live();
    if (key == UI_KEY_MENU) {
      area = AREA_RAIL;
      section = SECTION_LIVE;
      show_radio_list(watching_radio());
    }
    if (key == UI_KEY_GUIDE) open_guide(watching_radio());
    show_section();
    return;
  }
  if (leaving) {
    const int was_radio = watching_radio();
    end_watched_lock();
    forget_pip();
    stop_watching();
    jump_to_watched_row();
    if (stop_handler) stop_handler();
    playback_speed = 1;
    if (key == UI_KEY_MENU) {
      area = AREA_RAIL;
      section = SECTION_LIVE;
    }
    if (key == UI_KEY_GUIDE) open_guide(was_radio);
    show_section();
    return;
  }
  if (watched_media == UI_MEDIA_FILE) handle_file_key(key);
  else if (watched_media == UI_MEDIA_RECORDING) handle_recording_key(key);
  else handle_live_key(key);
}

static int leaves_watching(enum ui_key key) {
  return key == UI_KEY_BACK || key == UI_KEY_EXIT || key == UI_KEY_MENU ||
    key == UI_KEY_STOP || key == UI_KEY_GUIDE;
}

static void handle_file_key(enum ui_key key) {
  const int music = ui_media_now()->kind == UI_MEDIA_KIND_MUSIC;
  if (key == UI_KEY_REWIND || key == UI_KEY_FAST_FORWARD) {
    const int changed = music && ui_media_change_track(key == UI_KEY_REWIND ? -1 : 1);
    if (music && !changed) show_banner(current_glyph(), watched_now, 1);
    return;
  }
  if (key == UI_KEY_GREEN || (music && key == UI_KEY_YELLOW)) return;
  handle_recording_key(key);
}

static void press_tempo(void) {
  if (playback_speed != 1 || player_paused) return;
  const char *text = ui_tempo_press();
  if (text) show_banner(UI_GLYPH_PLAY, text, 1);
}

void ui_player_set_recording_no_signal(int no_signal) {
  if (recording_no_signal == no_signal) return;
  recording_no_signal = no_signal;
  const int shows = watching && watched_media == UI_MEDIA_RECORDING && !player_paused &&
    !playback_locked;
  if (shows) show_banner(current_glyph(), watched_now, 1);
}

void ui_tempo_ended(const char *text) {
  const int playing = watching && watched_media == UI_MEDIA_RECORDING && playback_speed == 1 &&
    !player_paused && !playback_locked;
  if (playing) show_banner(UI_GLYPH_PLAY, text, 1);
}

static void handle_recording_key(enum ui_key key) {
  if (key == UI_KEY_YELLOW && open_subtitles_sheet()) return;
  if (key == UI_KEY_OK && ad_pill_showing()) {
    skip_ad_break();
    return;
  }
  if (key == UI_KEY_GREEN) press_tempo();
  if (key == UI_KEY_INFO) show_banner(current_glyph(), watched_now, 1);
  if (key == UI_KEY_FAST_FORWARD) change_speed(1);
  if (key == UI_KEY_REWIND) change_speed(-1);
  if (key == UI_KEY_LEFT) skip(-ui_skip_back_seconds());
  if (key == UI_KEY_RIGHT) skip(ui_skip_forward_seconds());
  if (key != UI_KEY_OK && key != UI_KEY_PLAY_PAUSE) return;
  if (playback_speed != 1 && speed_handler) {
    resume_normal_speed();
    show_banner(UI_GLYPH_PLAY, "Playing", 1);
    return;
  }
  ask_pause(!player_paused);
}

static int handle_live_info_key(enum ui_key key) {
  const int closes = key == UI_KEY_BACK || key == UI_KEY_EXIT || key == UI_KEY_INFO;
  if (!closes || (live_info_replaced && key != UI_KEY_INFO)) return 0;
  if (live_info_closing && key == UI_KEY_INFO) open_live_info();
  else collapse_live_info();
  return 1;
}

static int live_info_view_possible(void) {
  struct ui_live_show show;
  return live_show_of(watched_channel_number(), watched_moment(), &show) > 0;
}

static void handle_live_key(enum ui_key key) {
  if (key == UI_KEY_YELLOW && open_subtitles_sheet()) return;
  const int expands = key == UI_KEY_INFO && banner_showing() && banner_programme &&
    live_info_view_possible();
  if (expands) {
    request_live_info();
    return;
  }
  if (key == UI_KEY_OK || key == UI_KEY_INFO) show_banner(current_glyph(), watched_now, 1);
  if (key == UI_KEY_UP || key == UI_KEY_CHANNEL_UP) zap(1);
  if (key == UI_KEY_DOWN || key == UI_KEY_CHANNEL_DOWN) zap(-1);
  if (key == UI_KEY_LEFT && (timeshift.ready || timeshift.shifted)) {
    skip(-ui_skip_back_seconds());
  }
  if (key == UI_KEY_RIGHT && timeshift.shifted) skip(ui_skip_forward_seconds());
  if (key == UI_KEY_PLAY_PAUSE) pause_live();
  if (key == UI_KEY_REWIND) rewind_live();
  if (key == UI_KEY_FAST_FORWARD) fast_forward_live();
  if (key == UI_KEY_RECORD) press_record(watched_channel_number(), watched_moment(), 0);
}

int ui_recordings_page_showing(void) {
  return section == SECTION_RECORDINGS && !watching && !live_behind_menu;
}

int ui_focus_in_content(void) {
  return area == AREA_CONTENT;
}

static int has_exit_target(void) {
  const int in_guide = section == SECTION_GUIDE && area == AREA_CONTENT;
  if (in_guide && ui_guide_away_from_now()) return 1;
  return last_channel >= 0 && last_channel < channel_count;
}

static void handle_menu_shortcut(enum ui_key key) {
  if (key == UI_KEY_MENU) {
    area = AREA_RAIL;
    section = SECTION_LIVE;
    show_radio_list(watching_radio());
  }
  const int in_guide = section == SECTION_GUIDE && area == AREA_CONTENT;
  const int guide_returns_to_now = in_guide && ui_guide_away_from_now();
  const int has_last_channel = last_channel >= 0 && last_channel < channel_count;
  if (key == UI_KEY_EXIT && !guide_returns_to_now && has_last_channel) {
    tune_channel(last_channel);
  }
  const int page = section == SECTION_LIVE ? ui_page_step(key) : 0;
  if (page && area == AREA_CONTENT) page_live_list(page);
  if (key == UI_KEY_GUIDE) open_guide(guide_key_radio());
  if (key == UI_KEY_RECORD && !in_guide) record_from_menu();
}

static void change_speed(int direction) {
  if (!speed_handler) return;
  const int magnitude = playback_speed * direction > 1 ? abs(playback_speed) * 2 : 2;
  ask_speed(direction * (magnitude > MAX_SPEED ? 2 : magnitude));
  char detail[48];
  snprintf(detail, sizeof detail, "%s %d×", direction > 0 ? "Fast-forward" : "Rewind",
    abs(playback_speed));
  show_banner(speed_glyph(playback_speed), detail, 0);
}

static void resume_normal_speed(void) {
  const int backtrack = ui_backtrack_seconds(playback_speed);
  ask_speed(1);
  if (backtrack) ask_skip(-backtrack);
}

static const char *no_pause_text(void) {
  return timeshift.disk_full ? DISK_FULL_NO_PAUSE_TEXT : "Pausing is not available yet";
}

static void pause_live(void) {
  if (watching_radio()) {
    show_banner(UI_GLYPH_NONE, RADIO_NO_PAUSE_TEXT, 1);
    return;
  }
  if (is_stream(watched_channel)) {
    show_banner(UI_GLYPH_NONE, STREAM_NO_PAUSE_TEXT, 1);
    return;
  }
  if (!timeshift.ready && !timeshift.shifted) {
    show_banner(UI_GLYPH_NONE, no_pause_text(), 1);
    return;
  }
  if (playback_speed != 1 && speed_handler) {
    resume_normal_speed();
    return;
  }
  ask_pause(!player_paused);
}

static void rewind_live(void) {
  if (watching_radio()) {
    show_banner(UI_GLYPH_NONE, RADIO_NO_PAUSE_TEXT, 1);
    return;
  }
  if (is_stream(watched_channel)) {
    show_banner(UI_GLYPH_NONE, STREAM_NO_PAUSE_TEXT, 1);
    return;
  }
  if (!timeshift.ready && !timeshift.shifted) {
    show_banner(UI_GLYPH_NONE, no_pause_text(), 1);
    return;
  }
  change_speed(-1);
}

static void fast_forward_live(void) {
  if (!timeshift.shifted) {
    show_banner(UI_GLYPH_LIVE, "Live", 1);
    return;
  }
  change_speed(1);
}

static int live_shifted(void) {
  return watched_media == UI_MEDIA_CHANNEL && timeshift.shifted;
}

static void describe_pause(char *out, size_t size) {
  if (!live_shifted()) {
    snprintf(out, size, "Paused");
    return;
  }
  char behind[24];
  format_clock(timeshift.behind_seconds, behind, sizeof behind);
  snprintf(out, size, "Paused · %s behind live", behind);
}

static void zap(int delta) {
  if (shown_count == 0) return;
  const int next = step_channel(watched_channel, delta);
  const int past = pip_open && ui_pip_step_past(next, pip_other, watched_channel);
  tune_channel(past ? step_channel(next, delta) : next);
}

static int step_channel(int from, int delta) {
  show_radio_list(channel_radio[from]);
  if (shown_count == 0) return from;
  const int row = shown_row_of(from);
  if (row >= 0) return shown_channels[(row + delta + shown_count) % shown_count];
  int next = from;
  do next = (next + delta + channel_count) % channel_count; while (!channel_shown(next));
  return next;
}

static void tune_channel(int index) {
  if (pip_open && tune_pip(index)) return;
  chosen_channel = index;
  show_radio_list(channel_radio[index]);
  const int row = shown_row_of(index);
  if (row >= 0) rows[SECTION_LIVE] = row;
  if (!guide_focused()) return_to_live_list();
  if (live_behind_menu && index == watched_channel) {
    resume_live();
    return;
  }
  if (watching && on_demand() && stop_handler) stop_handler();
  start_watching(UI_MEDIA_CHANNEL);
}

void ui_set_pip_handlers(const struct ui_pip_handlers *handlers) {
  pip_handlers = *handlers;
  refresh_pip_offer();
}

void ui_set_pip_corner(int corner) {
  pip_corner = ui_pip_corner_checked(corner);
  if (pip_open) refresh_pip_view();
}

int ui_pip_open(void) {
  return pip_open;
}

int ui_pip_sync(const struct ui_pip_truth *truth) {
  if (truth->unavailable != pip_unavailable) {
    pip_unavailable = truth->unavailable;
    refresh_pip_offer();
  }
  if (!truth->open) {
    forget_pip();
    return 1;
  }
  if (!pip_open || truth->big_index < 0 || truth->window_index < 0) return 0;
  const int agrees = pip_window_channel() == truth->window_index &&
    pip_big_channel() == truth->big_index && pip_focus_window == truth->window_focused;
  if (agrees) return 1;
  pip_focus_window = truth->window_focused != 0;
  watched_channel = pip_focus_window ? truth->window_index : truth->big_index;
  pip_other = pip_focus_window ? truth->big_index : truth->window_index;
  chosen_channel = watched_channel;
  last_channel = watched_channel;
  label_watched_channel();
  clear_start_activity();
  if (watching) show_banner(current_glyph(), watched_now, 1);
  refresh_pip_view();
  return 0;
}

static void log_pip_key(enum ui_key key) {
  if (key != UI_KEY_GREEN && key != UI_KEY_BACK && key != UI_KEY_EXIT) return;
  const int row = rows[SECTION_LIVE];
  const int channel = row < shown_count ? shown_channels[row] : -1;
  printf("FREETVBOXD UI KEY=%d WATCHING=%d LIVE_BEHIND_MENU=%d PIP_OPEN=%d AREA=%d SECTION=%d "
    "ROW_CHANNEL=%s OFFERED=%d\n", (int)key, watching, live_behind_menu, pip_open, (int)area,
    (int)section, channel >= 0 ? channel_numbers[channel] : "-", pip_offered_on_row());
  fflush(stdout);
}

static int handle_pip_key(enum ui_key key) {
  const enum ui_pip_action action = ui_pip_key_action(key, live_info_open);
  if (action == UI_PIP_ACTION_NONE) return 0;
  if (action == UI_PIP_ACTION_FOCUS) move_pip_focus();
  if (action == UI_PIP_ACTION_SWAP) swap_pip();
  if (action == UI_PIP_ACTION_CORNER_CLOCKWISE) turn_pip_corner(1);
  if (action == UI_PIP_ACTION_CORNER_ANTICLOCKWISE) turn_pip_corner(-1);
  if (action == UI_PIP_ACTION_CLOSE) close_pip_window();
  if (action == UI_PIP_ACTION_PAUSE_MESSAGE) show_banner(UI_GLYPH_NONE, PIP_NO_PAUSE_TEXT, 1);
  return 1;
}

static int tune_pip(int index) {
  if (index == watched_channel) return 0;
  if (index == pip_other) {
    move_pip_focus();
    if (live_behind_menu) resume_live();
    return 1;
  }
  const int radio = channel_radio[index];
  const int stream = is_stream(index);
  if (!radio && !stream && !channel_locked(index)) return 0;
  if (!pip_focus_window) {
    close_pip_window();
    return 0;
  }
  show_toast(radio ? PIP_NO_RADIO_TEXT : stream ? PIP_NO_STREAM_TEXT : PIP_LOCKED_TEXT);
  return 1;
}

static void open_pip_from_row(void) {
  const int index = shown_channels[rows[SECTION_LIVE]];
  if (is_stream(index) || is_stream(watched_channel)) {
    show_toast(PIP_NO_STREAM_TEXT);
    return;
  }
  if (channel_locked(index)) {
    show_toast(PIP_LOCKED_TEXT);
    return;
  }
  if (!pip_open) {
    pip_open = 1;
    pip_focus_window = 0;
    pip_other = index;
  } else if (pip_focus_window) {
    watched_channel = index;
    chosen_channel = index;
    last_channel = index;
    label_watched_channel();
  } else {
    pip_other = index;
  }
  pip_handlers.show(index, pip_corner);
  refresh_pip_view();
  resume_live();
}

static void move_pip_focus(void) {
  const int previous = watched_channel;
  watched_channel = pip_other;
  pip_other = previous;
  pip_focus_window = !pip_focus_window;
  chosen_channel = watched_channel;
  last_channel = watched_channel;
  label_watched_channel();
  if (pip_handlers.focus) pip_handlers.focus(pip_focus_window);
  refresh_pip_view();
  if (watching) show_banner(current_glyph(), watched_now, 1);
}

static void swap_pip(void) {
  ui_play_menu_sound("swap");
  pip_focus_window = !pip_focus_window;
  if (pip_handlers.swap) pip_handlers.swap();
  ui_subtitles_expect(channel_subtitles[pip_big_channel()]);
  refresh_pip_view();
}

static void turn_pip_corner(int step) {
  pip_corner = ui_pip_corner_turn(pip_corner, step);
  if (pip_handlers.corner) pip_handlers.corner(pip_corner);
  refresh_pip_view();
}

static void close_pip_window(void) {
  if (!pip_open) return;
  forget_pip();
  if (pip_handlers.close) pip_handlers.close();
  if (watching) show_banner(current_glyph(), watched_now, 1);
}

static void forget_pip(void) {
  if (!pip_open) return;
  if (pip_focus_window && pip_other >= 0) {
    watched_channel = pip_other;
    chosen_channel = watched_channel;
    last_channel = watched_channel;
    label_watched_channel();
  }
  pip_open = 0;
  pip_other = -1;
  pip_focus_window = 0;
  ui_subtitles_expect(watched_channel >= 0 && channel_subtitles[watched_channel]);
  refresh_pip_view();
}

static int pip_window_channel(void) {
  return pip_focus_window ? watched_channel : pip_other;
}

static int pip_big_channel(void) {
  return pip_focus_window ? pip_other : watched_channel;
}

static int channel_locked(int index) {
  if (is_stream(index)) return stream_lock_reason(index) != UI_LOCK_NONE;
  const struct ui_watch_subject subject = {
    channel_blocked[index], ui_rating_checked(channel_ratings[index]), channel_radio[index],
  };
  return ui_parental_lock_reason(subject, channel_uuids[index]) != UI_LOCK_NONE;
}

static void refresh_pip_view(void) {
  struct ui_pip_view view;
  memset(&view, 0, sizeof view);
  const int window = pip_window_channel();
  view.open = pip_open && window >= 0 && window < channel_count;
  view.corner = (enum ui_pip_corner)pip_corner;
  view.focused = pip_focus_window;
  if (view.open) view.channel_number = atoi(channel_numbers[window]);
  ui_pip_show(&view);
}

static void refresh_pip_offer(void) {
  if (!pip_list_hint) return;
  ui_set_pip_list_offer(pip_handlers.show && !pip_unavailable ? PIP_OFFER_TEXT : NULL);
}

static void label_watched_channel(void) {
  if (watched_media == UI_MEDIA_FILE) {
    snprintf(watched_now, sizeof watched_now, "%s", ui_media_now()->line);
    snprintf(banner_name_full, sizeof banner_name_full, "%s", ui_media_now()->title);
    lv_label_set_text(banner_number, "");
    return;
  }
  const int recording = watched_media == UI_MEDIA_RECORDING;
  snprintf(watched_now, sizeof watched_now, "%s",
    recording ? recording_details[watched_channel] : channel_now[watched_channel]);
  lv_label_set_text(banner_number, recording ? "" : channel_numbers[watched_channel]);
  snprintf(banner_name_full, sizeof banner_name_full, "%s",
    recording ? recording_titles[watched_channel] : channel_names[watched_channel]);
}

static void build_number_entry(lv_obj_t *screen) {
  number_label = ui_text(screen, ui_fonts.display, COLOUR_TEXT_1, "");
  lv_obj_set_style_bg_color(number_label, lv_color_hex(COLOUR_SURFACE_3), 0);
  lv_obj_set_style_border_color(number_label, lv_color_hex(COLOUR_TEXT_3), 0);
  lv_obj_set_style_border_opa(number_label, LV_OPA_40, 0);
  lv_obj_set_style_border_width(number_label, ui_px(1), 0);
  lv_obj_set_style_bg_opa(number_label, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(number_label, CARD_RADIUS, 0);
  lv_obj_set_style_pad_hor(number_label, ui_px(28), 0);
  lv_obj_set_style_pad_ver(number_label, ui_px(12), 0);
  lv_obj_align(number_label, LV_ALIGN_TOP_RIGHT, -SCREEN_PAD, ui_px(120));
  lv_obj_add_flag(number_label, LV_OBJ_FLAG_HIDDEN);
}

static void type_digit(int digit) {
  const size_t length = strlen(number_entry);
  if (length >= NUMBER_ENTRY_DIGITS) return;
  number_entry[length] = (char)('0' + digit);
  number_entry[length + 1] = 0;
  lv_label_set_text(number_label, number_entry);
  lv_obj_remove_flag(number_label, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(number_label);
  if (number_timer) lv_timer_delete(number_timer);
  number_timer = NULL;
  if (length + 1 == NUMBER_ENTRY_DIGITS) {
    finish_number(NULL);
    return;
  }
  number_timer = lv_timer_create(finish_number, NUMBER_ENTRY_MS, NULL);
  lv_timer_set_repeat_count(number_timer, 1);
}

static void finish_number(lv_timer_t *timer) {
  if (timer) number_timer = NULL;
  lv_obj_add_flag(number_label, LV_OBJ_FLAG_HIDDEN);
  const int index = channel_index_of(number_entry);
  char missing[48];
  snprintf(missing, sizeof missing, index >= 0 && channel_hidden[index]
    ? "Channel %s is hidden" : "There is no channel %s", number_entry);
  number_entry[0] = 0;
  if (index >= 0 && !channel_hidden[index]) {
    tune_channel(index);
    return;
  }
  if (ui_kids_in_use()) return;
  if (watching) show_banner(UI_GLYPH_NONE, missing, 1);
  else show_toast(missing);
}

static int channel_index_of(const char *number) {
  for (int i = 0; i < channel_count; i++) if (!strcmp(channel_numbers[i], number)) return i;
  return -1;
}

static int focused_channel_number(void) {
  const int row = rows[SECTION_LIVE];
  return row < shown_count ? atoi(channel_numbers[shown_channels[row]]) : -1;
}

static void show_filtered_channels(int focused_number) {
  fill_filtered_channels(focused_number);
  show_section();
}

static void fill_filtered_channels(int focused_number) {
  const char *title_ptrs[MAX_ROWS];
  const char *detail_ptrs[MAX_ROWS];
  const char *badge_ptrs[MAX_ROWS];
  const char *next_ptrs[MAX_ROWS];
  int order[MAX_ROWS];
  const int filtered = ui_favourites_only_for(radio_list);
  const int listed = filtered ? ui_favourite_order(order) : channel_count;
  shown_count = 0;
  for (int at = 0; at < listed; at++) {
    const int i = filtered ? order[at] : at;
    if (!channel_shown(i)) continue;
    title_ptrs[shown_count] = channel_names[i];
    detail_ptrs[shown_count] = channel_now[i];
    badge_ptrs[shown_count] = channel_numbers[i];
    next_ptrs[shown_count] = channel_next[i];
    shown_channels[shown_count++] = i;
  }
  rows[SECTION_LIVE] = nearest_shown_row(focused_number);
  ui_list_set_room(panels[SECTION_LIVE], radio_list ? RADIO_TABS_ROOM : 0);
  show_empty_channels();
  ui_list_set_rows(panels[SECTION_LIVE], shown_count, title_ptrs, detail_ptrs, badge_ptrs,
    next_ptrs);
  refresh_live_progress();
  mark_window_row();
  mark_recording_rows();
  mark_stream_rows();
  ui_guide_refilter();
}

static void mark_window_row(void) {
  pip_marked_number = ui_pip_window_number();
  for (int row = 0; row < shown_count; row++) {
    const int number = atoi(channel_numbers[shown_channels[row]]);
    if (number == pip_marked_number) ui_list_mark_window(panels[SECTION_LIVE], row);
  }
}

static void mark_recording_rows(void) {
  for (int row = 0; row < shown_count; row++) {
    if (channel_recording[shown_channels[row]]) ui_list_mark_recording(panels[SECTION_LIVE], row);
  }
}

static void refresh_live_progress(void) {
  for (int row = 0; row < shown_count; row++) {
    const int channel = shown_channels[row];
    const int64_t start = channel_now_start[channel];
    const int64_t length = channel_now_stop[channel] - start;
    const int airing = start > 0 && length > 0 && live_now >= start;
    ui_list_set_progress(panels[SECTION_LIVE], row, airing ? live_now - start : -1, length);
  }
}

static int channel_shown(int index) {
  return channel_listed(index, radio_list);
}

static int channel_listed(int index, int radio) {
  if (channel_hidden[index]) return 0;
  if (!ui_radio_listed(channel_radio[index], radio)) return 0;
  if (ui_favourites_only_for(radio)) return channel_favourites[index];
  if (channel_favourites[index] || channel_radio[index]) return 1;
  const enum ui_definition definition = channel_definitions[index];
  if (channel_filter == UI_CHANNEL_FILTER_ALL || definition == UI_DEFINITION_UNKNOWN) return 1;
  if (channel_filter == UI_CHANNEL_FILTER_HD) return definition == UI_DEFINITION_HD;
  return definition == UI_DEFINITION_SD;
}

static int nearest_shown_row(int number) {
  if (number < 0) return rows[SECTION_LIVE] < shown_count ? rows[SECTION_LIVE] : 0;
  for (int row = 0; row < shown_count; row++) {
    if (atoi(channel_numbers[shown_channels[row]]) == number) return row;
  }
  for (int row = 0; row < shown_count; row++) {
    if (atoi(channel_numbers[shown_channels[row]]) >= number) return row;
  }
  return shown_count > 0 ? shown_count - 1 : 0;
}

static int shown_row_of(int index) {
  for (int row = 0; row < shown_count; row++) if (shown_channels[row] == index) return row;
  return -1;
}

static void show_empty_channels(void) {
  lv_obj_t *list = panels[SECTION_LIVE];
  if (channel_count == 0 || (!radio_list && channel_count == radio_count)) {
    ui_list_set_empty_text(list, SCANNING_TEXT, "");
  } else if (radio_list) {
    ui_list_set_empty_text(list, "All radio stations are hidden", ALL_STATIONS_HIDDEN_HINT);
  } else ui_list_set_empty_text(list, ui_hidden_channels_title(), ui_hidden_channels_hint());
}

static int digit_of(enum ui_key key) {
  return key >= UI_KEY_DIGIT_0 && key <= UI_KEY_DIGIT_9 ? (int)(key - UI_KEY_DIGIT_0) : -1;
}

static void build_volume(lv_obj_t *screen) {
  volume_box = ui_card(screen, VOLUME_WIDTH, VOLUME_HEIGHT);
  place_volume();
  volume_label = ui_text(volume_box, ui_fonts.section, COLOUR_TEXT_1, "Volume");
  lv_obj_align(volume_label, LV_ALIGN_TOP_LEFT, 0, ui_px(-4));
  volume_value = ui_text(volume_box, ui_fonts.section, COLOUR_PRIMARY, "");
  lv_obj_align(volume_value, LV_ALIGN_TOP_RIGHT, 0, ui_px(-4));
  volume_bar = lv_bar_create(volume_box);
  lv_obj_set_size(volume_bar, VOLUME_WIDTH - ui_px(40), ui_px(8));
  lv_obj_align(volume_bar, LV_ALIGN_BOTTOM_LEFT, 0, ui_px(-2));
  lv_bar_set_range(volume_bar, 0, 100);
  lv_obj_set_style_bg_color(volume_bar, lv_color_hex(COLOUR_SURFACE_3), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(volume_bar, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(volume_bar, lv_color_hex(COLOUR_PRIMARY), LV_PART_INDICATOR);
  lv_obj_set_style_radius(volume_bar, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_radius(volume_bar, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_add_flag(volume_box, LV_OBJ_FLAG_HIDDEN);
}

static void hide_volume(lv_timer_t *timer) {
  (void)timer;
  volume_timer = NULL;
  lv_obj_add_flag(volume_box, LV_OBJ_FLAG_HIDDEN);
  place_toast();
}

static const uint32_t wordmark_colours[] = {COLOUR_BRAND_BLUE, COLOUR_BRAND_ORANGE,
  COLOUR_BRAND_YELLOW};
static const uint32_t wordmark_muted[] = {COLOUR_TEXT_1, COLOUR_TEXT_3, COLOUR_TEXT_4};

static void mute_wordmark(void *row, int32_t amount) {
  for (int i = 0; i < 3; i++) {
    const lv_color_t colour = lv_color_mix(lv_color_hex(wordmark_muted[i]),
      lv_color_hex(wordmark_colours[i]), (uint8_t)amount);
    lv_obj_set_style_text_color(lv_obj_get_child(row, i), colour, 0);
  }
  ui_menu_title_mute(amount);
}

static void start_wordmark_mute(int delay_ms) {
  cancel_wordmark_mute();
  mute_wordmark(wordmark, 0);
  if (!title_fades) return;
  lv_anim_t animation;
  lv_anim_init(&animation);
  lv_anim_set_var(&animation, wordmark);
  lv_anim_set_values(&animation, 0, LV_OPA_COVER);
  lv_anim_set_duration(&animation, WORDMARK_MUTE_MS);
  lv_anim_set_delay(&animation, delay_ms);
  lv_anim_set_path_cb(&animation, lv_anim_path_ease_in_out);
  lv_anim_set_exec_cb(&animation, mute_wordmark);
  lv_anim_start(&animation);
}

static void cancel_wordmark_mute(void) {
  lv_anim_delete(wordmark, mute_wordmark);
}

void ui_set_menu_title_fade(int enabled) {
  title_fades = enabled != 0;
  if (!title_fades) {
    cancel_wordmark_mute();
    mute_wordmark(wordmark, 0);
    return;
  }
  mute_wordmark(wordmark, LV_OPA_COVER);
}

int ui_menu_title_fades(void) {
  return title_fades;
}

uint32_t ui_wordmark_first_colour(void) {
  return lv_color_to_u32(lv_obj_get_style_text_color(lv_obj_get_child(wordmark, 0), 0)) & 0xffffff;
}

static lv_obj_t *build_wordmark(lv_obj_t *parent) {
  static const char *const parts[] = {"Free", "tv", "box"};
  const uint32_t *colours = wordmark_colours;
  lv_obj_t *row = lv_obj_create(parent);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  for (int i = 0; i < 3; i++) {
    lv_obj_t *part = ui_text(row, ui_fonts.display, colours[i], parts[i]);
    lv_obj_set_style_text_letter_space(part, ui_px(-1), 0);
  }
  return row;
}

static int owns_focus(enum section page) {
  return page == SECTION_GUIDE || page == SECTION_SETTINGS || page == SECTION_RECORDINGS ||
    page == SECTION_GAMES;
}

static int page_handle_key(enum section page, enum ui_key key) {
  if (page == SECTION_GUIDE) return ui_guide_handle_key(key);
  if (page == SECTION_SETTINGS) return ui_settings_handle_key(key);
  if (page == SECTION_RECORDINGS) return ui_recordings_handle_key(key);
  if (page == SECTION_GAMES) return ui_games_handle_key(key);
  return 0;
}

static enum section section_of_place(enum ui_place place) {
  if (place == UI_PLACE_LIVE_TV || place == UI_PLACE_RADIO) return SECTION_LIVE;
  if (place == UI_PLACE_GUIDE || place == UI_PLACE_GUIDE_TONIGHT) return SECTION_GUIDE;
  if (place == UI_PLACE_RADIO_GUIDE) return SECTION_GUIDE;
  if (place == UI_PLACE_RECORDINGS || place == UI_PLACE_SCHEDULED ||
    place == UI_PLACE_RECORD_WHEN_SHOWN) return SECTION_RECORDINGS;
  if (game_place(place)) return SECTION_GAMES;
  return SECTION_SETTINGS;
}

static int game_place(enum ui_place place) {
  return place == UI_PLACE_GAMES || place == UI_PLACE_SNAKE || place == UI_PLACE_TENNIS ||
    place == UI_PLACE_BRICKS || place == UI_PLACE_RUNNER ||
    place == UI_PLACE_GOLF || place == UI_PLACE_RACER;
}

static void open_inside_section(enum ui_place place) {
  if (place == UI_PLACE_GUIDE_TONIGHT) ui_guide_show_tonight();
  if (place == UI_PLACE_RECORDINGS || place == UI_PLACE_SCHEDULED ||
    place == UI_PLACE_RECORD_WHEN_SHOWN) {
    ui_recordings_show_tab(place != UI_PLACE_RECORDINGS);
  }
  if (place == UI_PLACE_RECORD_WHEN_SHOWN) ui_scheduled_start_typing();
  if (section_of_place(place) == SECTION_SETTINGS) ui_settings_open_place(place);
  if (section_of_place(place) == SECTION_GAMES) {
    ui_games_open_place(place == UI_PLACE_GAMES ? -1 : (int)(place - UI_PLACE_SNAKE));
  }
}

static void page_focus(enum section page, int focused) {
  if (page == SECTION_GUIDE) ui_guide_focus(focused);
  if (page == SECTION_SETTINGS) ui_settings_focus(focused);
  if (page == SECTION_RECORDINGS) ui_recordings_focus(focused);
  if (page == SECTION_GAMES) ui_games_focus(focused);
}

static void build_ad_pill(lv_obj_t *screen) {
  ad_pill = ui_card(screen, LV_SIZE_CONTENT, AD_PILL_HEIGHT);
  lv_obj_set_style_pad_ver(ad_pill, 0, 0);
  lv_obj_set_style_pad_hor(ad_pill, AD_PILL_PAD_X, 0);
  lv_obj_set_style_radius(ad_pill, AD_PILL_HEIGHT / 2, 0);
  lv_obj_t *text = ui_text(ad_pill, ui_fonts.body, COLOUR_TEXT_1, AD_PILL_TEXT);
  lv_obj_align(text, LV_ALIGN_LEFT_MID, 0, 0);
  lv_obj_align(ad_pill, LV_ALIGN_TOP_RIGHT, -SCREEN_PAD, SCREEN_PAD);
  lv_obj_add_flag(ad_pill, LV_OBJ_FLAG_HIDDEN);
}

static void refresh_ad_pill(void) {
  if (!ad_pill) return;
  const int shown = watching && watched_media == UI_MEDIA_RECORDING &&
    ad_break_end > progress_position;
  if (shown) lv_obj_remove_flag(ad_pill, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(ad_pill, LV_OBJ_FLAG_HIDDEN);
}

static int ad_pill_showing(void) {
  return !lv_obj_has_flag(ad_pill, LV_OBJ_FLAG_HIDDEN);
}

static void skip_ad_break(void) {
  const int seconds = ad_break_end - progress_position;
  if (seconds <= 0 || !skip_handler) return;
  if (playback_speed != 1) ask_speed(1);
  ask_skip(seconds);
  ad_break_end = -1;
  refresh_ad_pill();
  show_ads_skipped(seconds);
}

static void show_ads_skipped(int seconds) {
  char length[16];
  char detail[48];
  format_clock(seconds, length, sizeof length);
  snprintf(detail, sizeof detail, "Skipped %s of ads", length);
  show_banner(UI_GLYPH_PLAY, detail, 1);
}

static void skip(int seconds) {
  if (!skip_handler) return;
  if (playback_speed != 1) ask_speed(1);
  ask_skip(seconds);
  char label[UI_TEXT];
  ui_skip_banner_text(seconds, label, sizeof label);
  show_banner(seconds < 0 ? UI_GLYPH_SKIP_BACK : UI_GLYPH_SKIP_FORWARD, label, 1);
}

static int screensaver_allowed(void) {
  const int on_screen = menu_is_free() || on_game_cover();
  return on_screen && !live_behind_menu && !ui_voice_busy();
}

static int on_game_cover(void) {
  return ui_game_cover_open() && !watching && !ui_help_showing() && !ui_pin_showing() &&
    ui_notice_shown() == UI_NOTICE_NONE && !ui_update_prompt_showing() && !ui_updating_showing();
}

void ui_set_games_menu(int enabled) {
  games_menu = enabled != 0;
  ui_settings_set_games_menu(games_menu);
  if (!games_menu && section == SECTION_GAMES) {
    section = SECTION_RECORDINGS;
    area = AREA_RAIL;
  }
  place_rail();
  show_section();
}

void ui_set_kids_row(int shown) {
  if (kids_row == (shown != 0)) return;
  kids_row = shown != 0;
  if (!kids_row && section == SECTION_KIDS) {
    section = SECTION_SETTINGS;
    area = AREA_RAIL;
  }
  place_rail();
  show_section();
}

void ui_show_kids_row(void) {
  if (!kids_row) return;
  section = SECTION_KIDS;
  area = AREA_RAIL;
  show_section();
}

int ui_kids_in_menu(void) {
  return kids_row;
}

static int rail_entry_shown(int index) {
  const struct rail_entry *entry = &rail_entries[index];
  if (entry->radio) return radio_count > 0 && radio_menu;
  if (entry->section == SECTION_KIDS) return kids_row;
  return entry->section != SECTION_GAMES || games_menu;
}

static int current_rail_entry(void) {
  const int radio_guide = section == SECTION_GUIDE && guide_radio;
  const enum section shown = radio_guide ? SECTION_LIVE : section;
  const int radio = (section == SECTION_LIVE && radio_list) || radio_guide;
  for (int i = 0; i < RAIL_COUNT; i++) {
    if (rail_entries[i].section == shown && rail_entries[i].radio == radio) return i;
  }
  return 0;
}

static void move_rail(int step) {
  int next = current_rail_entry();
  do next = (next + step + RAIL_COUNT) % RAIL_COUNT;
  while (!rail_entry_shown(next));
  section = rail_entries[next].section;
  if (section == SECTION_LIVE) show_radio_list(rail_entries[next].radio);
  if (section == SECTION_GUIDE) set_guide_radio(0);
  if (rail_entries[next].radio && radio_tab_on_guide) {
    section = SECTION_GUIDE;
    set_guide_radio(1);
  }
}

static void show_radio_list(int radio) {
  radio = radio && radio_count > 0 && radio_menu;
  if (radio == radio_list) return;
  list_focus_numbers[radio_list] = focused_channel_number();
  radio_list = radio;
  const int remembered = list_focus_numbers[radio_list];
  fill_filtered_channels(remembered >= 0 ? remembered : 0);
  ui_list_jump_to_row(panels[SECTION_LIVE], rows[SECTION_LIVE]);
  show_section();
}

static int watching_radio(void) {
  const int on_channel = (watching || live_behind_menu) && watched_media == UI_MEDIA_CHANNEL;
  return on_channel && watched_channel >= 0 && watched_channel < channel_count &&
    channel_radio[watched_channel];
}

static void set_guide_radio(int radio) {
  radio = radio && radio_count > 0 && radio_menu;
  if (radio == guide_radio) return;
  guide_radio = radio;
  ui_guide_refilter();
}

static void open_guide(int radio) {
  set_guide_radio(radio);
  if (guide_radio) radio_tab_on_guide = 1;
  area = AREA_CONTENT;
  section = SECTION_GUIDE;
  radio_tabs_focused = 0;
}

static void build_radio_tabs(lv_obj_t *menu) {
  static const char *const names[2] = {"Live radio", "Guide"};
  radio_tab_bar = ui_panel(menu);
  lv_obj_set_y(radio_tab_bar, CONTENT_Y - RECORDINGS_RAISE);
  lv_obj_set_height(radio_tab_bar, TAB_BAR_TOP + TAB_HEIGHT);
  ui_tab_track(radio_tab_bar, 2, radio_tab_boxes, radio_tab_labels);
  for (int i = 0; i < 2; i++) lv_label_set_text(radio_tab_labels[i], names[i]);
}

static int radio_tabs_shown(void) {
  const int guide_tab = section == SECTION_GUIDE && guide_radio && !ui_guide_channel_open();
  return (section == SECTION_LIVE && radio_list) || guide_tab;
}

int ui_guide_key_opens_radio(void) {
  return watching ? watching_radio() : radio_tabs_shown();
}

static void render_radio_tabs(void) {
  if (!radio_tabs_shown() || ui_guide_details_open()) {
    lv_obj_add_flag(radio_tab_bar, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  lv_obj_remove_flag(radio_tab_bar, LV_OBJ_FLAG_HIDDEN);
  const int active = section == SECTION_GUIDE;
  const int lit = radio_tabs_focused && area == AREA_CONTENT;
  for (int i = 0; i < 2; i++) {
    ui_tab_style(radio_tab_boxes[i], radio_tab_labels[i], i == active, lit && i == active);
  }
}

static int radio_tabs_take_key(enum ui_key key, int in_rail) {
  if (in_rail || !radio_tabs_shown()) return 0;
  if (!radio_tabs_focused) {
    if (key != UI_KEY_UP || !radio_content_at_top()) return 0;
    radio_tabs_focused = 1;
    return 1;
  }
  const int on_guide = section == SECTION_GUIDE;
  if (key == UI_KEY_RIGHT && !on_guide) show_radio_tab(1);
  if (key == UI_KEY_LEFT && on_guide) show_radio_tab(0);
  else if (key == UI_KEY_LEFT || key == UI_KEY_BACK) area = AREA_RAIL;
  if (key == UI_KEY_DOWN || key == UI_KEY_OK) radio_tabs_focused = 0;
  return 1;
}

static int radio_content_at_top(void) {
  if (section == SECTION_GUIDE) return ui_guide_at_top();
  return rows[SECTION_LIVE] == 0;
}

static void show_radio_tab(int guide) {
  radio_tab_on_guide = guide;
  if (guide) {
    set_guide_radio(1);
    section = SECTION_GUIDE;
    return;
  }
  section = SECTION_LIVE;
  show_radio_list(1);
}

static int guide_key_radio(void) {
  const int on_radio_list = section == SECTION_LIVE && radio_list;
  return on_radio_list || (section == SECTION_GUIDE && guide_radio);
}

int ui_guide_radio(void) {
  return guide_radio;
}

void ui_set_radio_menu(int shown) {
  radio_menu = shown != 0;
  if (!radio_menu) set_guide_radio(0);
  ui_settings_show_radio_menu(radio_menu);
  show_radio_list(radio_list);
  place_rail();
  show_section();
}

int ui_radio_station_count(void) {
  return radio_count;
}

int ui_games_menu_shown(void) {
  return games_menu;
}

int ui_radio_menu(void) {
  return radio_menu;
}

int ui_channel_number_radio(int number) {
  return radio_index(number);
}

int ui_channel_number_recordable(int number, int channels) {
  for (int i = 0; i < channel_count; i++) {
    if (atoi(channel_numbers[i]) != number) continue;
    return !channel_radio[i] && !is_stream(i) && recording_rules_channels_allow(channels,
      channel_definitions[i] == UI_DEFINITION_HD, channel_definitions[i] == UI_DEFINITION_SD);
  }
  return 0;
}

static int radio_index(int number) {
  for (int i = 0; i < channel_count; i++) {
    if (atoi(channel_numbers[i]) == number) return channel_radio[i];
  }
  return 0;
}

void ui_player_set_stream(const struct ui_stream_now *stream) {
  const int retitled = strcmp(stream_now.id, stream->id) || strcmp(stream_now.title, stream->title);
  stream_now = *stream;
  if (retitled) {
    for (int i = 0; i < channel_count; i++) fill_stream_title(i);
    show_filtered_channels(focused_channel_number());
  }
  if (watching && watched_media == UI_MEDIA_CHANNEL && is_stream(watched_channel)) {
    label_watched_channel();
    if (banner_showing() && banner_programme) {
      snprintf(banner_detail_full, sizeof banner_detail_full, "%s", live_banner_detail());
      layout_banner();
    }
  }
  refresh_radio_screen();
}

static int is_stream(int index) {
  return index >= 0 && index < channel_count && own_stream_is_id(channel_uuids[index]);
}

static enum ui_lock_reason stream_lock_reason(int index) {
  return ui_parental_stream_lock_reason(channel_blocked[index], channel_radio[index],
    channel_uuids[index]);
}

static void forget_stream_unlock(int next_channel) {
  const int streaming = (watching || live_behind_menu) && watched_media == UI_MEDIA_CHANNEL &&
    is_stream(watched_channel);
  if (streaming && next_channel != watched_channel) ui_parental_forget(channel_uuids[watched_channel]);
}

static int index_of_number(int number) {
  for (int i = 0; i < channel_count; i++) if (atoi(channel_numbers[i]) == number) return i;
  return -1;
}

static const char *stream_title_of(int index) {
  return is_stream(index) && !strcmp(stream_now.id, channel_uuids[index]) ? stream_now.title : "";
}

static int stream_silent_now(void) {
  return watched_media == UI_MEDIA_CHANNEL && is_stream(watched_channel) &&
    stream_now.state == UI_STREAM_SILENT && !strcmp(stream_now.id, channel_uuids[watched_channel]);
}

static void refresh_stream_screen(void) {
  const int shown = (watching || live_behind_menu) && !playback_locked && stream_silent_now() &&
    !channel_radio[watched_channel];
  ui_stream_silent_show(shown ? channel_names[watched_channel] : NULL, watching);
}

static void fill_stream_title(int index) {
  if (!is_stream(index)) return;
  const char *title = stream_title_of(index);
  if (title[0]) snprintf(channel_now[index], sizeof channel_now[index], "Now: %s", title);
  else channel_now[index][0] = 0;
}

static void mark_stream_rows(void) {
  for (int row = 0; row < shown_count; row++) {
    const int channel = shown_channels[row];
    if (!is_stream(channel)) continue;
    ui_list_mark_stream(panels[SECTION_LIVE], row, channel_names[channel]);
  }
}

static void count_own_streams(void) {
  int radio = 0;
  int tv = 0;
  for (int i = 0; i < channel_count; i++) {
    if (!is_stream(i)) continue;
    radio += channel_radio[i];
    tv += !channel_radio[i];
  }
  ui_own_streams_set_totals(radio, tv);
}

static int focused_number_after(const struct ui_channel *channels, int count) {
  const int row = rows[SECTION_LIVE];
  const int index = row < shown_count ? shown_channels[row] : -1;
  if (!is_stream(index)) return focused_channel_number();
  const int moved = moved_index(index, channels, count, -1);
  return moved >= 0 ? channels[moved].number : focused_channel_number();
}

static void follow_moved_channels(const struct ui_channel *channels, int count) {
  if (watched_media == UI_MEDIA_CHANNEL) {
    watched_channel = moved_index(watched_channel, channels, count, 0);
  }
  chosen_channel = moved_index(chosen_channel, channels, count, 0);
  last_channel = moved_index(last_channel, channels, count, -1);
  pip_other = moved_index(pip_other, channels, count, -1);
}

static int watched_stream_deleted(const struct ui_channel *channels, int count) {
  return (watching || live_behind_menu) && watched_media == UI_MEDIA_CHANNEL &&
    is_stream(watched_channel) && moved_index(watched_channel, channels, count, -1) < 0;
}

static int moved_index(int from, const struct ui_channel *channels, int count, int missing) {
  if (from < 0 || from >= channel_count || !channel_uuids[from][0]) return from;
  if (from < count && !strcmp(channels[from].uuid, channel_uuids[from])) return from;
  for (int i = 0; i < count; i++) if (!strcmp(channels[i].uuid, channel_uuids[from])) return i;
  return is_stream(from) ? missing : from;
}

static int place_banner_globe(int name_x, int name_y, int room) {
  const int shown = watched_media == UI_MEDIA_CHANNEL && is_stream(watched_channel);
  ui_glyph_set(banner_globe, shown ? UI_GLYPH_GLOBE : UI_GLYPH_NONE, 0);
  if (!shown) return room;
  const int left = room - BANNER_GLOBE_SIZE - BANNER_GLOBE_GAP;
  char fitted[UI_LONG_TEXT * 2];
  lv_point_t size;
  ui_text_fit(fitted, sizeof fitted, banner_name, banner_name_full, left, 1);
  lv_text_get_size(&size, fitted, ui_fonts.section, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  const int line = lv_font_get_line_height(ui_fonts.section);
  lv_obj_align(banner_globe, LV_ALIGN_TOP_LEFT, name_x + size.x + BANNER_GLOBE_GAP,
    name_y + line / 2 + ui_capital_centre_offset(ui_fonts.section) - BANNER_GLOBE_SIZE / 2);
  return left;
}

static void refresh_radio_screen(void) {
  refresh_stream_screen();
  if (!watching_radio() && !listening_to_file()) {
    ui_radio_hide();
    return;
  }
  struct ui_radio_view view;
  fill_radio_view(&view);
  const int covered = banner_showing() || !lv_obj_has_flag(toast, LV_OBJ_FLAG_HIDDEN);
  ui_radio_show(&view, watching && !playback_locked && !covered);
}

static int listening_to_file(void) {
  return watching && watched_media == UI_MEDIA_FILE &&
    ui_media_now()->kind == UI_MEDIA_KIND_MUSIC;
}

static void fill_music_view(struct ui_radio_view *view) {
  const struct ui_media_now *now = ui_media_now();
  view->music = 1;
  snprintf(view->name, sizeof view->name, "%s", now->title);
  snprintf(view->title, sizeof view->title, "%s", now->line);
  snprintf(view->next, sizeof view->next, "%s", now->next);
  view->position_seconds = progress_position;
  view->length_seconds = progress_length;
}

static void fill_radio_view(struct ui_radio_view *view) {
  memset(view, 0, sizeof *view);
  if (watched_media == UI_MEDIA_FILE) {
    fill_music_view(view);
    return;
  }
  const int index = watched_channel;
  const int number = atoi(channel_numbers[index]);
  snprintf(view->number, sizeof view->number, "%s", channel_numbers[index]);
  snprintf(view->name, sizeof view->name, "%s", channel_names[index]);
  view->logo = ui_logos_shown() ? ui_logo_of(number, UI_LOGO_ROW) : NULL;
  if (is_stream(index)) {
    const int silent = stream_silent_now();
    snprintf(view->title, sizeof view->title, "%s",
      silent ? UI_STATION_SILENT_TEXT : stream_title_of(index));
    snprintf(view->next, sizeof view->next, "%s", silent ? UI_STREAM_CHECK_TEXT : "");
    return;
  }
  struct ui_live_show show;
  if (live_show_of(number, ui_guide_now(), &show) > 0) {
    snprintf(view->title, sizeof view->title, "%s", show.title);
    view->start = show.start;
    view->stop = show.stop;
  }
  if (show.next_title[0]) {
    char at[32];
    ui_guide_format_time(show.next_start, ui_guide_clock_24_hour(), 0, at, sizeof at);
    snprintf(view->next, sizeof view->next, "Next: %s · %s", show.next_title, at);
  }
}

static void place_rail(void) {
  int shown = 0;
  for (int i = 0; i < RAIL_COUNT; i++) shown += rail_entry_shown(i);
  const int roomy = rail_clears_hints(shown, RAIL_ITEM_HEIGHT, RAIL_ITEM_GAP);
  const int compact = rail_clears_hints(shown, COMPACT_RAIL_ITEM_HEIGHT, COMPACT_RAIL_ITEM_GAP);
  const int height = roomy ? RAIL_ITEM_HEIGHT
    : compact ? COMPACT_RAIL_ITEM_HEIGHT : TIGHT_RAIL_ITEM_HEIGHT;
  const int gap = roomy ? RAIL_ITEM_GAP : compact ? COMPACT_RAIL_ITEM_GAP : TIGHT_RAIL_ITEM_GAP;
  int slot = 0;
  for (int i = 0; i < RAIL_COUNT; i++) {
    if (!rail_entry_shown(i)) {
      lv_obj_add_flag(rail_items[i], LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_remove_flag(rail_items[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(rail_items[i], RAIL_WIDTH, height);
    lv_obj_set_pos(rail_items[i], SCREEN_PAD, CONTENT_Y + slot * (height + gap));
    slot++;
  }
}

static int rail_clears_hints(int count, int height, int gap) {
  const int rail_bottom = CONTENT_Y + count * height + (count - 1) * gap;
  const int hints_top = SCREEN_HEIGHT - SCREEN_PAD - HINT_ROW_HEIGHT -
    (RAIL_HINT_ROWS - 1) * UI_RAIL_HINT_STEP;
  return rail_bottom + RAIL_HINT_CLEARANCE <= hints_top;
}

static int handle_game_key(enum ui_key key) {
  if (key == UI_KEY_STOP && tv_waits()) {
    ui_end_waiting_tv();
    return 1;
  }
  if (key == UI_KEY_BLUE && !ui_games_intro_open()) {
    ui_game_interrupt();
    ui_help_show(help_page(), 0);
    return 1;
  }
  return ui_games_handle_play_key(key);
}

static void cover_menu(int covered) {
  ui_welcome_page_cover(covered);
  if (covered) {
    lv_obj_add_flag(menu, LV_OBJ_FLAG_HIDDEN);
    cancel_wordmark_mute();
    return;
  }
  lv_obj_remove_flag(menu, LV_OBJ_FLAG_HIDDEN);
  if (ui_on_menu_screen() && !live_behind_menu) start_wordmark_mute(WORDMARK_MUTE_DELAY_MS);
}

void ui_set_favourites_only(int enabled) {
  set_favourites_only(0, enabled);
}

void ui_set_radio_favourites_only(int enabled) {
  set_favourites_only(1, enabled);
}

void ui_set_favourite_handler(ui_favourite_fn handler) {
  favourite_handler = handler;
}

void ui_set_favourite_order_handler(ui_favourite_order_fn handler) {
  favourite_order_handler = handler;
}

int ui_favourites_count(void) {
  int count = 0;
  for (int i = 0; i < channel_count; i++) count += channel_favourites[i] > 0;
  return count;
}

int ui_kind_favourites_total(int radio) {
  int count = 0;
  for (int i = 0; i < channel_count; i++) {
    count += channel_favourites[i] > 0 && channel_radio[i] == radio;
  }
  return count;
}

int ui_favourite_order(int *indices) {
  const int count = ui_favourites_count();
  for (int rank = 1; rank <= count; rank++) indices[rank - 1] = index_of_rank(rank);
  return count;
}

void ui_favourite_lift(int number) {
  char wanted[UI_TEXT];
  snprintf(wanted, sizeof wanted, "%d", number);
  const int index = channel_index_of(wanted);
  if (index < 0 || !channel_favourites[index] || ui_favourites_count() < 2) return;
  memcpy(ranks_before_lift, channel_favourites, sizeof channel_favourites);
  lifted_channel = index;
}

int ui_favourite_lifted(void) {
  return lifted_channel >= 0 ? atoi(channel_numbers[lifted_channel]) : -1;
}

void ui_favourite_shift(int delta) {
  if (lifted_channel < 0) return;
  const int rank = channel_favourites[lifted_channel];
  const int neighbour = same_kind_neighbour(rank, delta);
  if (neighbour < 0) return;
  channel_favourites[lifted_channel] = channel_favourites[neighbour];
  channel_favourites[neighbour] = rank;
  show_filtered_channels(focused_channel_number());
}

static int same_kind_neighbour(int rank, int delta) {
  for (int next = rank + delta;; next += delta) {
    const int index = index_of_rank(next);
    if (index < 0 || channel_radio[index] == channel_radio[lifted_channel]) return index;
  }
}

void ui_favourite_place(void) {
  if (lifted_channel < 0) return;
  lifted_channel = -1;
  int order[MAX_ROWS];
  int numbers[MAX_ROWS];
  const int count = ui_favourite_order(order);
  for (int i = 0; i < count; i++) numbers[i] = atoi(channel_numbers[order[i]]);
  if (favourite_order_handler) favourite_order_handler(numbers, count);
}

void ui_favourite_cancel(void) {
  if (lifted_channel < 0) return;
  lifted_channel = -1;
  memcpy(channel_favourites, ranks_before_lift, sizeof channel_favourites);
  show_filtered_channels(focused_channel_number());
}

int ui_favourite_number(int number) {
  for (int i = 0; i < channel_count; i++) {
    if (atoi(channel_numbers[i]) == number) return channel_favourites[i];
  }
  return 0;
}

void ui_choose_favourites_only(int radio, int only) {
  set_favourites_only(radio, only);
  ui_settings_save_favourites_only(radio, ui_favourites_only_for(radio));
}

void ui_toggle_favourite(int number) {
  char wanted[UI_TEXT];
  snprintf(wanted, sizeof wanted, "%d", number);
  const int index = channel_index_of(wanted);
  if (index < 0) return;
  const int radio = channel_radio[index];
  const int filtered = ui_favourites_only_for(radio);
  const int rank = channel_favourites[index];
  for (int i = 0; i < channel_count; i++) {
    if (rank && channel_favourites[i] > rank) channel_favourites[i]--;
  }
  channel_favourites[index] = rank ? 0 : ui_favourites_count() + 1;
  if (favourite_handler) favourite_handler(number, channel_favourites[index]);
  if (filtered && !ui_kind_favourites_count(radio)) ui_choose_favourites_only(radio, 0);
  show_filtered_channels(focused_channel_number());
}

int ui_channel_total(void) {
  return channel_count;
}

const char *ui_channel_label(int index) {
  return index >= 0 && index < channel_count ? channel_names[index] : "";
}

const char *ui_channel_uuid_at(int index) {
  return index >= 0 && index < channel_count ? channel_uuids[index] : "";
}

int ui_channel_number_blocked(int number) {
  for (int i = 0; i < channel_count; i++) {
    if (atoi(channel_numbers[i]) == number) return channel_blocked[i];
  }
  return 0;
}

int ui_channel_rating_at(int index) {
  return index >= 0 && index < channel_count ? channel_ratings[index] : UI_RATING_NONE;
}

int ui_channel_programme_known_at(int index) {
  return index >= 0 && index < channel_count && channel_now_start[index] > 0;
}

const char *ui_channel_now_title_at(int index) {
  if (index < 0 || index >= channel_count) return "";
  const char *text = channel_now[index];
  const size_t length = strlen(NOW_PREFIX);
  return strncmp(text, NOW_PREFIX, length) ? "" : text + length;
}

int ui_learning_showing(void) {
  return !lv_obj_has_flag(learning_overlay, LV_OBJ_FLAG_HIDDEN);
}

int ui_channel_blocked_at(int index) {
  return index >= 0 && index < channel_count && channel_blocked[index];
}

int ui_channel_number_at(int index) {
  return index >= 0 && index < channel_count ? atoi(channel_numbers[index]) : -1;
}

static void rank_favourites(void) {
  int ranked[MAX_ROWS];
  int count = 0;
  for (int i = 0; i < channel_count; i++) {
    if (!channel_favourites[i]) continue;
    int at = count++;
    while (at > 0 && channel_favourites[ranked[at - 1]] > channel_favourites[i]) {
      ranked[at] = ranked[at - 1];
      at--;
    }
    ranked[at] = i;
  }
  for (int rank = 0; rank < count; rank++) channel_favourites[ranked[rank]] = rank + 1;
}

static int lift_survives(const struct ui_channel *channels, int count) {
  if (lifted_channel < 0 || count != channel_count) return 0;
  for (int i = 0; i < count; i++) {
    const int same_channel = channels[i].number == atoi(channel_numbers[i]);
    if (!same_channel || !channels[i].favourite != !ranks_before_lift[i]) return 0;
  }
  return 1;
}

static int index_of_rank(int rank) {
  for (int i = 0; i < channel_count; i++) if (rank > 0 && channel_favourites[i] == rank) return i;
  return -1;
}

static int favourites_key(enum ui_key key) {
  if (key != UI_KEY_YELLOW || !favourites_key_acts()) return 0;
  const int radio = favourites_kind();
  if (!ui_kind_favourites_count(radio)) {
    open_favourites_page(radio);
    return 1;
  }
  ui_choose_favourites_only(radio, !ui_favourites_only_for(radio));
  return 1;
}

static int favourites_kind(void) {
  return (section == SECTION_LIVE && radio_list) || (section == SECTION_GUIDE && guide_radio);
}

static void open_favourites_page(int radio) {
  const struct favourites_return from = {section, radio_list, guide_radio};
  ui_open_place(radio ? UI_PLACE_FAVOURITE_STATIONS : UI_PLACE_FAVOURITES);
  favourites_return = from;
  favourites_return_pending = section == SECTION_SETTINGS;
}

int ui_return_from_favourites(void) {
  if (!favourites_return_pending) return 0;
  favourites_return_pending = 0;
  section = favourites_return.section;
  area = AREA_CONTENT;
  if (section == SECTION_LIVE) show_radio_list(favourites_return.radio_list);
  else set_guide_radio(favourites_return.guide_radio);
  show_section();
  return 1;
}

static void set_favourites_only(int radio, int only) {
  const int focused_number = focused_channel_number();
  ui_favourites_set_only(radio, only);
  show_filtered_channels(focused_number);
}

static int favourites_key_acts(void) {
  const int on_page = section == SECTION_LIVE || section == SECTION_GUIDE;
  const int dialog_open = ui_guide_details_open() || ui_guide_confirm_open() ||
    ui_guide_channel_open();
  return on_page && channel_count > 0 && !dialog_open;
}

static void place_rail_hints(void) {
  const int favourites_hinted = ui_favourites_render(favourites_key_acts(), favourites_kind());
  const int pip_step = favourites_hinted ? 2 : 1;
  const int pip_hinted = pip_offered_on_row();
  const int stop_step = pip_step + pip_hinted;
  lv_obj_align(live_menu_hint, LV_ALIGN_BOTTOM_LEFT, SCREEN_PAD + ui_px(20),
    -SCREEN_PAD - UI_RAIL_HINT_STEP * stop_step);
  lv_obj_align(pip_list_hint, LV_ALIGN_BOTTOM_LEFT, SCREEN_PAD + ui_px(20),
    -SCREEN_PAD - UI_RAIL_HINT_STEP * pip_step);
  if (pip_hinted) lv_obj_remove_flag(pip_list_hint, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(pip_list_hint, LV_OBJ_FLAG_HIDDEN);
}

static int pip_offered_on_row(void) {
  const int on_row = live_behind_menu && section == SECTION_LIVE && area == AREA_CONTENT;
  if (!pip_list_offer || !on_row || rows[SECTION_LIVE] >= shown_count) return 0;
  const int channel = shown_channels[rows[SECTION_LIVE]];
  const int in_window = atoi(channel_numbers[channel]) == ui_pip_window_number();
  const int other = pip_open && channel == pip_other;
  if (is_stream(channel) || is_stream(watched_channel)) return 0;
  return !channel_radio[channel] && channel != watched_channel && !in_window && !other &&
    watched_media == UI_MEDIA_CHANNEL && !channel_radio[watched_channel];
}

static int sleep_key_acts(void) {
  const int watching_live = watching && watched_media == UI_MEDIA_CHANNEL &&
    !ui_subtitles_sheet_open();
  const int live_list = live_behind_menu && section == SECTION_LIVE && !ui_guide_details_open();
  return watching_live || live_list;
}

static ui_sort_fn sort_handler;

void ui_set_sort_handler(ui_sort_fn handler) {
  sort_handler = handler;
}

void ui_set_sort_orders(int recordings_sort, int games_sort) {
  ui_recordings_set_sort(recordings_sort);
  ui_games_set_sort(games_sort);
}

void ui_sort_changed(void) {
  if (sort_handler) sort_handler(ui_recordings_sort(), ui_games_sort());
}

void ui_set_live_record_handlers(ui_live_record_fn manual, ui_live_record_clash_fn clash) {
  live_record_handler = manual;
  live_record_clash_handler = clash;
}

void ui_set_live_manual_recording(int channel_number, int64_t stop) {
  manual_channel_number = channel_number;
  manual_stop = stop;
}

void ui_set_live_record_style(int hint_names_state, int flash_feedback) {
  record_hint_names_state = hint_names_state;
  record_flash_feedback = flash_feedback;
}

void ui_show_live_record_clash(const struct ui_live_record_clash *clash) {
  static char detail[UI_LONG_TEXT * 2];
  static char note[UI_LONG_TEXT];
  static char skips[UI_LIVE_CLASH_LIMIT][UI_LONG_TEXT + 8];
  shown_clash = *clash;
  snprintf(detail, sizeof detail, "%s · %s", clash->title, clash->channel);
  snprintf(note, sizeof note,
    "Live TV and other recordings use all %d tuners. Live TV can play from the new recording "
    "instead, a few seconds behind.", clash->tuners);
  struct ui_live_record_sheet sheet = {
    .title = "No tuner free",
    .detail = detail,
    .note = note,
    .rows = {"Record and keep watching"},
    .row_count = 1,
    .back = "Don't record",
  };
  const int skip_count = clash->count < UI_LIVE_RECORD_ROWS - 2 ? clash->count
    : UI_LIVE_RECORD_ROWS - 2;
  for (int i = 0; i < skip_count; i++) {
    snprintf(skips[i], sizeof skips[i], "Skip %s", clash->other_titles[i]);
    sheet.rows[sheet.row_count] = skips[i];
    sheet.ends[sheet.row_count++] = clash->other_channels[i];
  }
  sheet.rows[sheet.row_count++] = "Don't record";
  live_sheet = LIVE_SHEET_CLASH;
  if (watching) hide_banner(NULL);
  ui_live_record_show(&sheet);
  live_clash_shown_at = lv_tick_get();
}

int ui_live_clash_holds_keys(void) {
  return ui_live_record_open() && live_sheet == LIVE_SHEET_CLASH &&
    ui_key_guard_running(live_clash_shown_at);
}

static void press_record(int channel_number, int64_t moment, int from_list) {
  const uint32_t pressed_at = lv_tick_get();
  const uint32_t previous = last_record_press_ms;
  last_record_press_ms = pressed_at;
  if (previous && pressed_at - previous < RECORD_PRESS_GAP_MS) return;
  if (is_stream(index_of_number(channel_number))) {
    ui_show_refusal(STREAM_NO_RECORD_TEXT);
    return;
  }
  if (radio_index(channel_number)) {
    ui_show_refusal(RADIO_NO_RECORD_TEXT);
    return;
  }
  if (manual_recording_on(channel_number)) {
    record_feedback("Recording", channel_name_of_number(channel_number), from_list);
    return;
  }
  struct ui_live_show show;
  const int found = live_show_of(channel_number, moment, &show);
  const int64_t now = ui_guide_now();
  const int series_now = found > 0 && show.stop > now && show.series_mark;
  if (series_now) {
    record_feedback("Series recording", show.title, from_list);
    return;
  }
  const char *disk_refusal = recording_disk_refusal();
  if (disk_refusal) {
    ui_show_refusal(disk_refusal);
    return;
  }
  const int next_soon = show.next_event_id && show.next_start - now <= NEXT_SHOW_SOON_SECONDS;
  if (found <= 0 && (next_soon || show.next_recording)) {
    record_next(&show, from_list);
    return;
  }
  if (found <= 0 || !show.title[0]) {
    ask_record_length(channel_number);
    return;
  }
  if (show.stop <= now) {
    explain_finished(&show, channel_number);
    return;
  }
  const int last_minute = show.stop - now < LAST_MINUTE_SECONDS;
  if (!show.mark_state && last_minute && show.next_event_id) {
    record_next(&show, from_list);
    return;
  }
  if (!show.mark_state) record_now(&show, from_list);
  else if (show.is_one_off) record_feedback("Recording", show.title, from_list);
  else record_series(&show, from_list);
}

static int64_t watched_moment(void) {
  const int behind = timeshift.shifted ? timeshift.behind_seconds : 0;
  return ui_guide_now() - behind;
}

static int watched_channel_number(void) {
  if (watched_media != UI_MEDIA_CHANNEL || watched_channel >= channel_count) return -1;
  return atoi(channel_numbers[watched_channel]);
}

static int live_show_of(int channel_number, int64_t moment, struct ui_live_show *show) {
  const int found = ui_guide_show_at(channel_number, moment, show);
  show->channel_number = channel_number;
  return found;
}

static int booked_show_records(int channel_number, int64_t moment, struct ui_live_show *show) {
  const int found = live_show_of(channel_number, moment, show) > 0;
  if ((found && show->mark_state) || !show->next_recording) return 0;
  show->event_id = show->next_event_id;
  show->title = show->next_title;
  show->series_mark = show->next_series_mark;
  return 1;
}

static int next_show_records(int channel_number) {
  struct ui_live_show show;
  live_show_of(channel_number, ui_guide_now(), &show);
  return show.next_recording;
}

static const struct ui_recording *other_recording_on(int channel_number) {
  const int index = index_of_number(channel_number);
  if (index < 0 || !channel_recording[index] || !channel_uuids[index][0]) return NULL;
  struct ui_live_show show;
  const int found = live_show_of(channel_number, watched_moment(), &show) > 0;
  if (manual_recording_on(channel_number) || (found && show.mark_state) || show.next_recording) {
    return NULL;
  }
  int count = 0;
  const struct ui_recording *all = ui_recordings_all(&count);
  for (int i = 0; i < count; i++) {
    if (all[i].recording_now && !strcmp(all[i].channel_uuid, channel_uuids[index])) return &all[i];
  }
  return NULL;
}

static int manual_recording_on(int channel_number) {
  return channel_number == manual_channel_number && manual_stop > ui_guide_now();
}

static const char *record_hint_text(void) {
  const int number = watched_channel_number();
  if (radio_index(number) || is_stream(watched_channel)) return NULL;
  if (manual_recording_on(number)) return record_hint_names_state ? "Recording" : NULL;
  struct ui_live_show show;
  const int found = live_show_of(number, watched_moment(), &show) > 0;
  const int next_records = !(found && show.mark_state) && show.next_recording;
  if (next_records) return record_hint_names_state ? "Recording" : NULL;
  if (record_hint_names_state) {
    if (found && show.series_mark) return "Series";
    return found && show.mark_state ? "Recording" : "Record";
  }
  if (!found || !show.mark_state) return "Record";
  return show.series_mark || show.is_one_off ? NULL : "Record series";
}

static const char *live_banner_detail(void) {
  static char detail[UI_LONG_TEXT * 2];
  if (is_stream(watched_channel)) {
    return watched_now[0] ? watched_now : STREAM_DETAIL_TEXT;
  }
  const int number = watched_channel_number();
  if (manual_recording_on(number)) {
    format_until(manual_stop, "Recording until", detail, sizeof detail);
    return detail;
  }
  struct ui_live_show show;
  if (booked_show_records(number, watched_moment(), &show)) {
    snprintf(detail, sizeof detail, "Recording · %s", show.title);
    return detail;
  }
  const struct ui_recording *other = other_recording_on(number);
  if (other) {
    snprintf(detail, sizeof detail, "Recording \xc2\xb7 %s", other->title);
    return detail;
  }
  if (!show.event_id || !show.title[0]) return channel_now[watched_channel];
  if (!show.mark_state) {
    snprintf(detail, sizeof detail, "Now: %s", show.title);
    return detail;
  }
  snprintf(detail, sizeof detail, "%s · %s", show.series_mark ? "Series recording" : "Recording",
    show.title);
  return detail;
}

static void record_now(const struct ui_live_show *show, int from_list) {
  if (!ui_guide_live_action(UI_GUIDE_RECORD_LIVE, show->event_id)) return;
  mark_channel_recording(show->channel_number, 1);
  asked_channel_number = show->channel_number;
  record_feedback("Recording", show->title, from_list);
}

void ui_recording_marks_changed(void) {
  if (asked_channel_number < 0) return;
  const int number = asked_channel_number;
  struct ui_live_show show;
  if (manual_recording_on(number)) return;
  if (live_show_of(number, ui_guide_now(), &show) > 0 && show.mark_state) return;
  asked_channel_number = -1;
  mark_channel_recording(number, next_show_records(number));
  mark_recording_rows();
  if (!watching || !banner_showing()) return;
  if (details_wanted()) {
    fill_live_info_view();
    layout_banner();
    return;
  }
  show_banner(current_glyph(), watched_now, 1);
}

static void record_series(const struct ui_live_show *show, int from_list) {
  if (!ui_guide_live_action(UI_GUIDE_RECORD_SERIES, show->event_id)) return;
  record_feedback("Series recording", show->title, from_list);
}

static void record_next(const struct ui_live_show *show, int from_list) {
  static char state[64];
  if (show->next_recording) {
    record_feedback("Recording", show->next_title, from_list);
    return;
  }
  if (!ui_guide_live_action(UI_GUIDE_RECORD_LIVE, show->next_event_id)) return;
  format_until(show->next_start, "Records from", state, sizeof state);
  record_feedback(state, show->next_title, from_list || !record_flash_feedback);
}

static void confirm_live_stop(const struct ui_live_show *show, int channel_number) {
  sheet_show = *show;
  sheet_channel_number = channel_number;
  sheet_recording_uuid[0] = 0;
  struct ui_live_record_sheet sheet = {
    .title = "End recording?",
    .detail = show->title,
    .note = "The part already recorded is kept",
    .rows = {"Keep recording", "End recording"},
    .row_count = 2,
    .danger_from = 1,
    .back = "Keep recording",
  };
  if (show->series_mark) {
    sheet.rows[1] = "End this episode";
    sheet.ends[1] = "Series stays";
    sheet.rows[2] = "End and cancel the series";
    sheet.row_count = 3;
  }
  live_sheet = LIVE_SHEET_STOP;
  if (watching) hide_banner(NULL);
  ui_live_record_show(&sheet);
}

static void confirm_other_stop(const struct ui_recording *recording, int channel_number) {
  static char title[UI_LONG_TEXT];
  snprintf(title, sizeof title, "%s", recording->title);
  confirm_live_stop(&(struct ui_live_show){.title = title}, channel_number);
  snprintf(sheet_recording_uuid, sizeof sheet_recording_uuid, "%s", recording->uuid);
}

static void ask_record_length(int channel_number) {
  static char detail[UI_LONG_TEXT];
  static char ends[3][32];
  static const int minutes[] = {30, 60, 120};
  sheet_channel_number = channel_number;
  snprintf(detail, sizeof detail, "No guide information for %s right now",
    channel_name_of_number(channel_number));
  struct ui_live_record_sheet sheet = {
    .title = "Record for how long?",
    .detail = detail,
    .rows = {"30 minutes", "1 hour", "2 hours"},
    .row_count = 3,
    .back = "Don't record",
  };
  for (int i = 0; i < 3; i++) {
    format_until(ui_guide_now() + minutes[i] * 60, "until", ends[i], sizeof ends[i]);
    sheet.ends[i] = ends[i];
  }
  live_sheet = LIVE_SHEET_LENGTH;
  if (watching) hide_banner(NULL);
  ui_live_record_show(&sheet);
}

static void explain_finished(const struct ui_live_show *show, int channel_number) {
  static char detail[UI_LONG_TEXT + 32];
  static char now_row[UI_LONG_TEXT + 16];
  sheet_show = *show;
  sheet_channel_number = channel_number;
  char ended[24];
  ui_guide_format_time(show->stop, ui_guide_clock_24_hour(), 0, ended, sizeof ended);
  snprintf(detail, sizeof detail, "%s ended at %s", show->title, ended);
  struct ui_live_show live;
  const int live_found = live_show_of(channel_number, ui_guide_now(), &live) > 0 && live.title[0];
  snprintf(now_row, sizeof now_row, "Record %s", live_found ? live.title : "what is on now");
  struct ui_live_record_sheet sheet = {
    .title = "That show has finished",
    .detail = detail,
    .note = "A recording can only start from now",
    .rows = {"Record the series", now_row},
    .ends = {"", "On now"},
    .row_count = 2,
    .back = "Don't record",
  };
  live_sheet = LIVE_SHEET_FINISHED;
  if (watching) hide_banner(NULL);
  ui_live_record_show(&sheet);
}

static int handle_live_sheet_key(enum ui_key key) {
  if (!ui_live_record_open()) return 0;
  const int choice = key == UI_KEY_RECORD ? UI_LIVE_RECORD_PENDING : ui_live_record_handle_key(key);
  if (choice == UI_LIVE_RECORD_PENDING) return 1;
  ui_live_record_hide();
  answer_live_sheet(choice);
  if (watching) show_banner(current_glyph(), watched_now, 1);
  return 1;
}

static void answer_live_sheet(int choice) {
  const enum live_sheet answered = live_sheet;
  live_sheet = LIVE_SHEET_NONE;
  if (answered == LIVE_SHEET_CLASH) answer_clash(choice);
  if (choice < 0) return;
  if (answered == LIVE_SHEET_STOP) answer_stop(choice);
  if (answered == LIVE_SHEET_LENGTH) answer_length(choice);
  if (answered == LIVE_SHEET_FINISHED) answer_finished(choice);
}

static void answer_clash(int choice) {
  const int last = shown_clash.count < UI_LIVE_RECORD_ROWS - 2 ? shown_clash.count + 1
    : UI_LIVE_RECORD_ROWS - 1;
  const int dont_record = choice < 0 || choice == last;
  if (dont_record && shown_clash.channel_number == manual_channel_number) {
    manual_channel_number = -1;
  }
  if (!live_record_clash_handler) return;
  if (dont_record) live_record_clash_handler(UI_LIVE_CLASH_DONT_RECORD, "");
  else if (choice == 0) live_record_clash_handler(UI_LIVE_CLASH_WATCH_RECORDING, "");
  else live_record_clash_handler(UI_LIVE_CLASH_SKIP_OTHER, shown_clash.other_uuids[choice - 1]);
}

static void answer_stop(int choice) {
  if (choice == 0) return;
  if (sheet_recording_uuid[0]) {
    stop_other_recording();
    return;
  }
  if (sheet_channel_number == manual_channel_number) {
    stop_manual_recording(sheet_channel_number);
    return;
  }
  stop_live_recording(&sheet_show, sheet_channel_number, choice == 2);
}

static void stop_other_recording(void) {
  ui_request_recording(ui_recordings_index_of(sheet_recording_uuid), UI_RECORDING_STOP);
  mark_channel_recording(sheet_channel_number, 0);
  show_toast("Recording stopped");
}

static void stop_manual_recording(int channel_number) {
  manual_channel_number = -1;
  if (live_record_handler) live_record_handler(channel_number, 0);
  show_toast("Recording stopped");
}

static void stop_live_recording(const struct ui_live_show *show, int channel_number,
  int cancel_series) {
  const enum ui_guide_action action = cancel_series ? UI_GUIDE_STOP_AND_CANCEL_SERIES
    : UI_GUIDE_CANCEL;
  if (!ui_guide_live_action(action, show->event_id)) return;
  asked_channel_number = -1;
  mark_channel_recording(channel_number, next_show_records(channel_number));
  show_toast(cancel_series ? "Recording stopped and series cancelled" : "Recording stopped");
}

static int press_stop_on_recording(void) {
  const int number = watched_channel_number();
  struct ui_live_show show = {0};
  const int manual = manual_recording_on(number);
  const int booked = !manual && booked_show_records(number, watched_moment(), &show);
  const int marked = show.event_id && show.mark_state;
  const struct ui_recording *other = other_recording_on(number);
  if (!manual && !booked && !marked && !other) return 0;
  last_recording_stop_ms = lv_tick_get();
  if (manual) stop_manual_recording(number);
  else if (other) confirm_other_stop(other, number);
  else if (booked || show.series_mark) confirm_live_stop(&show, number);
  else stop_live_recording(&show, number, 0);
  if (!ui_live_record_open()) show_banner(current_glyph(), watched_now, 1);
  return 1;
}

static const char *recording_disk_refusal(void) {
  if (!disk_known) return NULL;
  if (disk_total_gb <= 0) return "The disk is not working. Check the recordings disk";
  if (disk_failing) return "The disk is failing. Check the recordings disk";
  if (disk_free_gb < RECORD_DISK_FLOOR_GB) {
    return "The recordings disk is full. Delete recordings to make room";
  }
  return NULL;
}

static int stop_repeated(enum ui_key key) {
  return key == UI_KEY_STOP && last_recording_stop_ms &&
    lv_tick_elaps(last_recording_stop_ms) < RECORD_PRESS_GAP_MS;
}

static void answer_length(int choice) {
  static const int minutes[] = {30, 60, 120};
  if (choice > 2) return;
  manual_channel_number = sheet_channel_number;
  manual_stop = ui_guide_now() + minutes[choice] * 60;
  if (live_record_handler) live_record_handler(sheet_channel_number, minutes[choice]);
  record_feedback("Recording", channel_name_of_number(sheet_channel_number), 0);
}

static void answer_finished(int choice) {
  if (choice == 0) {
    ui_guide_live_action(UI_GUIDE_RECORD_SERIES, sheet_show.event_id);
    record_feedback("Series recording", sheet_show.title, 0);
    return;
  }
  press_record(sheet_channel_number, ui_guide_now(), 0);
}

static void record_feedback(const char *state, const char *title, int from_list) {
  char message[UI_LONG_TEXT * 2];
  if (from_list || !watching) {
    snprintf(message, sizeof message, "%s · %s", state, title);
    show_toast(message);
    mark_recording_rows();
    return;
  }
  if (record_flash_feedback) {
    ui_live_record_flash(state, title, record_hint_text());
    return;
  }
  if (details_wanted()) {
    fill_live_info_view();
    layout_banner();
    return;
  }
  show_banner(current_glyph(), watched_now, 1);
}

static void format_until(int64_t moment, const char *before, char *out, size_t size) {
  char clock[24];
  ui_guide_format_time(moment, ui_guide_clock_24_hour(), 0, clock, sizeof clock);
  snprintf(out, size, "%s %s", before, clock);
}

static void mark_channel_recording(int number, int recording) {
  for (int i = 0; i < channel_count; i++) {
    if (atoi(channel_numbers[i]) == number) channel_recording[i] = recording;
  }
}

int ui_shows_channel_recording(int number) {
  const int index = index_of_number(number);
  return index >= 0 && channel_recording[index];
}

static const char *channel_name_of_number(int number) {
  for (int i = 0; i < channel_count; i++) {
    if (atoi(channel_numbers[i]) == number) return channel_names[i];
  }
  return "this channel";
}

static void record_from_menu(void) {
  const int live_list = section == SECTION_LIVE && area == AREA_CONTENT;
  if (live_list && focused_channel_number() >= 0) {
    press_record(focused_channel_number(), ui_guide_now(), 1);
    return;
  }
  if (live_behind_menu && watched_channel_number() >= 0) {
    press_record(watched_channel_number(), watched_moment(), 1);
    return;
  }
  show_toast("Press Record on a channel, or on a programme in the guide");
}

const char *ui_channel_name_numbered(int number) {
  return channel_name_of_number(number);
}

enum ui_agent_screen ui_agent_page(void) {
  if (watching) return watched_page();
  if (area == AREA_RAIL) return rail_page();
  if (section == SECTION_GUIDE) return guide_page();
  if (section == SECTION_RECORDINGS) return recordings_page();
  if (section == SECTION_GAMES) return UI_AGENT_SCREEN_GAMES;
  if (section == SECTION_SETTINGS) {
    return ui_settings_typing() ? UI_AGENT_SCREEN_KEYBOARD : UI_AGENT_SCREEN_SETTINGS;
  }
  if (section != SECTION_LIVE) return UI_AGENT_SCREEN_UNKNOWN;
  if (live_details_open()) return UI_AGENT_SCREEN_PROGRAMME;
  return radio_list ? UI_AGENT_SCREEN_RADIO_LIST : UI_AGENT_SCREEN_CHANNEL_LIST;
}

static enum ui_agent_screen watched_page(void) {
  if (playback_locked) return UI_AGENT_SCREEN_LOCK_PAGE;
  if (watched_media == UI_MEDIA_FILE) return UI_AGENT_SCREEN_WATCHING_FILE;
  if (watched_media == UI_MEDIA_RECORDING) {
    return ui_up_next_showing() ? UI_AGENT_SCREEN_NEXT_EPISODE
      : UI_AGENT_SCREEN_WATCHING_RECORDING;
  }
  return watching_radio() ? UI_AGENT_SCREEN_LISTENING : UI_AGENT_SCREEN_LIVE_TV;
}

static enum ui_agent_screen rail_page(void) {
  static const enum ui_agent_screen pages[SECTION_COUNT] = {
    [SECTION_LIVE] = UI_AGENT_SCREEN_MENU_LIVE_TV, [SECTION_GUIDE] = UI_AGENT_SCREEN_MENU_GUIDE,
    [SECTION_RECORDINGS] = UI_AGENT_SCREEN_MENU_RECORDINGS,
    [SECTION_GAMES] = UI_AGENT_SCREEN_MENU_GAMES, [SECTION_KIDS] = UI_AGENT_SCREEN_MENU_KIDS,
    [SECTION_SETTINGS] = UI_AGENT_SCREEN_MENU_SETTINGS,
  };
  return section == SECTION_LIVE && radio_list ? UI_AGENT_SCREEN_MENU_RADIO : pages[section];
}

static enum ui_agent_screen guide_page(void) {
  if (ui_guide_catch_up_showing()) return UI_AGENT_SCREEN_CATCH_UP_CODE;
  if (ui_guide_details_open()) return UI_AGENT_SCREEN_PROGRAMME;
  if (ui_guide_channel_open()) return UI_AGENT_SCREEN_GUIDE_CHANNEL;
  return guide_radio ? UI_AGENT_SCREEN_RADIO_GUIDE : UI_AGENT_SCREEN_GUIDE;
}

static enum ui_agent_screen recordings_page(void) {
  if (ui_scheduled_typing()) return UI_AGENT_SCREEN_KEYBOARD;
  if (ui_watch_words_showing() || ui_scheduled_sheet_open() || ui_recordings_choices_open()) {
    return UI_AGENT_SCREEN_CHOICES;
  }
  if (ui_recordings_on_media()) return UI_AGENT_SCREEN_YOUR_MEDIA;
  if (ui_recordings_on_deleted()) return UI_AGENT_SCREEN_DELETED;
  return ui_recordings_on_scheduled() ? UI_AGENT_SCREEN_SCHEDULED : UI_AGENT_SCREEN_RECORDINGS;
}

enum ui_agent_answer ui_agent_channel_refusal(int number) {
  const int index = index_of_number(number);
  const int hidden = index >= 0 && channel_hidden[index] && !ui_kids_in_use();
  if (index < 0 || hidden) return UI_AGENT_NO_CHANNEL;
  if (is_stream(index)) {
    return ui_parental_strict_stream(channel_blocked[index], channel_radio[index])
      ? UI_AGENT_BLOCKED : UI_AGENT_OK;
  }
  const struct ui_watch_subject subject = {
    channel_blocked[index], ui_rating_checked(channel_ratings[index]), channel_radio[index],
  };
  const int rating_known = ui_channel_programme_known_at(index) && ui_parental_clock_known();
  return ui_parental_strict(subject, rating_known) ? UI_AGENT_BLOCKED : UI_AGENT_OK;
}

enum ui_agent_answer ui_agent_recording_refusal(int index) {
  if (index < 0 || index >= recording_count) return UI_AGENT_NO_RECORDING;
  const struct ui_watch_subject subject = {
    recording_blocked[index], ui_rating_checked(recording_ratings[index]), 0,
  };
  return ui_parental_strict(subject, 1) ? UI_AGENT_BLOCKED : UI_AGENT_OK;
}

enum ui_agent_answer ui_set_paused(int paused) {
  const int live = watched_media == UI_MEDIA_CHANNEL;
  const int never_pauses = live && (watching_radio() || is_stream(watched_channel));
  const int not_stored = live && !timeshift.ready && !timeshift.shifted;
  if (paused && (never_pauses || not_stored)) return UI_AGENT_CANNOT_PAUSE;
  const int changes = paused != player_paused || playback_speed != 1;
  if (!changes) return UI_AGENT_OK;
  if (live_behind_menu) resume_live();
  ui_radio_take_key();
  if (ui_up_next_showing()) ui_up_next_handle_key(UI_KEY_BACK);
  if (playback_speed != 1 && speed_handler) {
    resume_normal_speed();
    if (on_demand()) show_banner(UI_GLYPH_PLAY, "Playing", 1);
  }
  if (paused != player_paused) ask_pause(paused);
  return UI_AGENT_OK;
}

static void ask_pause(int paused) {
  if (!pause_handler) return;
  player_paused = paused;
  if (paused) playback_speed = 1;
  pause_handler(paused);
  show_playback();
}

static void ask_speed(int speed) {
  if (!speed_handler) return;
  playback_speed = speed;
  player_paused = 0;
  speed_handler(speed);
}

static void ask_skip(int seconds) {
  if (!skip_handler) return;
  player_paused = 0;
  skip_handler(seconds);
}

void ui_agent_leave_settings(void) {
  if (watching && section == SECTION_SETTINGS) return_to_live_list();
}

enum ui_agent_answer ui_agent_skip(int seconds) {
  const int live = watched_media == UI_MEDIA_CHANNEL;
  const int can_go_back = timeshift.ready || timeshift.shifted;
  const int refused = live && (watching_radio() || is_stream(watched_channel) ||
    (seconds < 0 ? !can_go_back : !timeshift.shifted));
  if (refused || !skip_handler) return UI_AGENT_CANNOT_SKIP;
  if (live_behind_menu) resume_live();
  ui_radio_take_key();
  skip(seconds);
  return UI_AGENT_OK;
}

void ui_now_playing(struct ui_now_playing *out) {
  memset(out, 0, sizeof *out);
  if (!watching && !live_behind_menu) return;
  out->paused = player_paused;
  out->state = playback_locked ? UI_PLAYING_BLOCKED
    : slow_start_timer || ui_banner_spinner_shown() ? UI_PLAYING_STARTING
    : out->paused ? UI_PLAYING_PAUSED : UI_PLAYING_PLAYS;
  if (on_demand()) {
    out->position_seconds = progress_position;
    out->length_seconds = progress_length;
  }
  if (watched_media == UI_MEDIA_FILE) describe_file(out);
  else if (watched_media == UI_MEDIA_RECORDING) describe_recording(out);
  else describe_channel(out);
}

static void describe_file(struct ui_now_playing *out) {
  out->kind = UI_PLAYING_MEDIA;
  snprintf(out->title, sizeof out->title, "%s", ui_media_now()->title);
}

static void describe_recording(struct ui_now_playing *out) {
  out->kind = UI_PLAYING_RECORDING;
  snprintf(out->title, sizeof out->title, "%s", watched_recording_title);
  snprintf(out->channel_name, sizeof out->channel_name, "%s", watched_recording_channel);
  snprintf(out->recording_uuid, sizeof out->recording_uuid, "%s", watched_recording_uuid);
}

static void describe_channel(struct ui_now_playing *out) {
  const int index = watched_channel;
  if (index < 0 || index >= channel_count) return;
  const int stream = is_stream(index);
  out->kind = stream ? UI_PLAYING_STREAM : UI_PLAYING_CHANNEL;
  out->radio = channel_radio[index];
  out->number = atoi(channel_numbers[index]);
  out->behind_live_seconds = timeshift.shifted ? timeshift.behind_seconds : 0;
  snprintf(out->channel_uuid, sizeof out->channel_uuid, "%s", channel_uuids[index]);
  snprintf(out->channel_name, sizeof out->channel_name, "%s", channel_names[index]);
  const char *title = stream ? stream_title_of(index) : ui_channel_now_title_at(index);
  snprintf(out->title, sizeof out->title, "%s", title[0] ? title : channel_names[index]);
  if (!stream || playback_locked) return;
  const int known = !strcmp(stream_now.id, channel_uuids[index]);
  if (!known || stream_now.state == UI_STREAM_CONNECTING) out->state = UI_PLAYING_STARTING;
  if (known && stream_now.state == UI_STREAM_PLAYING) out->state = UI_PLAYING_PLAYS;
  if (!stream_silent_now()) return;
  out->state = UI_PLAYING_SILENT;
  snprintf(out->message, sizeof out->message, "%s. %s.",
    out->radio ? UI_STATION_SILENT_TEXT : UI_CHANNEL_SILENT_TEXT, UI_STREAM_CHECK_TEXT);
}
