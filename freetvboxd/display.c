#define _GNU_SOURCE
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/vfs.h>
#include <time.h>
#include <unistd.h>
#include "lvgl.h"
#include "maker_codecs.h"
#include "maker_library.h"
#include "media_screen.h"
#include "monotonic.h"
#include "ui.h"
#include "agent_api.h"
#include "agent_standby.h"
#include "ad_breaks.h"
#include "ad_scan.h"
#include "bluetooth.h"
#include "box_control.h"
#include "box_requests.h"
#include "box_restart.h"
#include "reset_now.h"
#include "channel_heights.h"
#include "favourites.h"
#include "hidden_channels.h"
#include "disk_notice.h"
#include "display.h"
#include "display_output.h"
#include "durable_save.h"
#include "games.h"
#include "game_art.h"
#include "game_notice.h"
#include "game_picture.h"
#include "game_screen.h"
#include "guide.h"
#include "guide_icons.h"
#include "imagery.h"
#include "keep_newest.h"
#include "private_page.h"
#include "auto_delete.h"
#include "low_space.h"
#include "channel_scan.h"
#include "bt_keymap.h"
#include "infrared_hold.h"
#include "key_dedupe.h"
#include "input_shape.h"
#include "fetch_keymap.h"
#include "raw_button.h"
#include "library.h"
#include "live_clash_notice.h"
#include "live_takeback.h"
#include "fixed_address.h"
#include "network.h"
#include "no_use.h"
#include "own_stream_logos.h"
#include "own_streams.h"
#include "nexus_experiment.h"
#include "next_airing_search.h"
#include "outside_stream.h"
#include "player.h"
#include "player_on_screen.h"
#include "playback_tempo.h"
#include "player_stopped_message.h"
#include "power_plan.h"
#include "process_health.h"
#include "recorded_length.h"
#include "recorder_question.h"
#include "pending_follow.h"
#include "recording_light.h"
#include "recording_pictures.h"
#include "recording_state.h"
#include "reminders.h"
#include "remote.h"
#include "remote_buttons.h"
#include "install_hold.h"
#include "sound_output.h"
#include "standby_entry.h"
#include "saved_clock.h"
#include "schedule.h"
#include "sensors.h"
#include "signal_check.h"
#include "speed_test.h"
#include "sleep_timer.h"
#include "frame_times.h"
#include "volume.h"
#include "box_name.h"
#include "settings.h"
#include "settings_screen.h"
#include "captions.h"
#include "chip_watchdog.h"
#include "text_field.h"
#include "timeshift.h"
#include "tv_cec.h"
#include "update_standby.h"
#include "updates.h"
#include "video_capture.h"
#include "voice_actions.h"
#include "panel_frames.h"
#include "present_timing.h"
#include "vsync.h"
#include "welcome_video.h"
#include "welcome_video_rules.h"
#include "parental.h"
#include "kids_gate.h"
#include "kids_menu.h"
#include "kids_intro_sound.h"
#include "kids_intro_speed.h"
#include "kids_intro_turn.h"
#include "kids_menu_api.h"
#include "kids_cards.h"
#include "kids_pictures.h"
#include "release_abilities.h"
#include "ui_agent.h"
#include "ui_kids.h"
#include "ui_kids_intro.h"
#include "ui_kids_screens.h"
#include "ui_layer_rows.h"
#include "recording_sharing.h"
#include "settings_lock.h"

typedef uint32_t word;

int yhw_board_init(void);
int yhw_board_setInitSettingsCallback(void (*callback)(uint8_t *settings));
int ygp_layer_getScreenSize(int *width, int *height);
int ygp_layer_setScreenSize(int width, int height);
int ygp_layer_recreate_framebuffer(void);
int ys_graphic_create(int mode, int first, int second);
int ygp_layer_createGraphics(int width, int height, int flags, word *layer);
int ygp_layer_getCreateSize(word layer, int *width, int *height);
int ygp_layer_destroyGraphics(word layer);
int ygp_layer_setShow(word layer, int show);
int ygp_layer_drawFilledRect(word layer, int x, int y, int width, int height, word argb);
int ygp_layer_updateScreen(void);
int ygp_layer_getMemory(word layer, void **buffer, word *pitch);
int yhw_input_getEvent(word *event, int timeout_ms);
int yhw_board_enterFakeStandby(void);
int yhw_board_exitFakeStandby(void);

#define BACKGROUND 0xff0b1117U
#define DRAW_LINES 80
#define STATUS_INTERVAL_MS 1000
#define LIVE_CLASH_LEAD_SECONDS 90
#define LIVE_CLASH_FOLLOW_SECONDS 180
#define LIVE_TAKEBACK_HOLD_OFF_MS 15000
#define LOOP_SLEEP_MS 30
#define GAME_LOOP_SLEEP_MS 4
#define GAME_SHOWN_SLEEP_MS 1
#define REFRESH_WAIT_MS 40
#define EXPECTED_BLIT_US 5000
#define PRESENT_PHASE_US 12000
#define FRAME_REPORT_MS 1000
#define BOARD_WAIT_US 10000
#define BOARD_LAYER_HOLD_MS 100
#define UI_ALIVE_MS 10000
#define LAN_ADDRESS_FILE "/tmp/freetvbox-lan-address"
#define DATA_MOUNT "/tmp/sda1"
#define EVENT_RELEASE 1
#define DATA_FOLDER "/tmp/sda1/freetvbox"
#define EVENT_REPEAT 2
#define ODD_EVENTS_LOGGED 6
#define MAKER_KEYMAPS "/home/hybroad/share/keymap"
#define OWN_FETCH_KEYMAP "/tmp/freetvbox-fetch-keymap"
#define EVENT_HOTPLUG_CODE 0x2f
#define EVENT_HOTPLUG_RAW 0x10000
#define REMOTE_KEYS_FILE "/tmp/sda1/freetvbox/remote-keys.txt"
#define RECORDINGS_ROOT "/tmp/sda1/freetvbox/alpine"
#define VOLUME_FILE "/tmp/sda1/freetvbox/volume.txt"
#define SETTINGS_FILE "/tmp/sda1/freetvbox/settings.conf"
#define GUIDE_CACHE_FILE "/tmp/sda1/freetvbox/guide.cache"
#define FAVOURITES_FILE "/tmp/sda1/freetvbox/favourites.txt"
#define OWN_STREAMS_FILE "/tmp/sda1/freetvbox/streams.json"
#define STREAM_LOGOS_FOLDER "/tmp/sda1/freetvbox/stream-logos"
#define HIDDEN_CHANNELS_FILE "/tmp/sda1/freetvbox/hidden-channels.txt"
#define REMINDERS_FILE "/tmp/sda1/freetvbox/reminders.txt"
#define DISK_NOTICE_FILE "/tmp/sda1/freetvbox/disk-notice.txt"
#define LOW_SPACE_FILE "/tmp/sda1/freetvbox/low-space.txt"
#define KIDS_MENU_FILE "/tmp/sda1/freetvbox/kids-menu"
#define KIDS_OPEN_FILE "/tmp/sda1/freetvbox/kids-menu-open"
#define KIDS_INTRO_FILE "/tmp/sda1/freetvbox/kids-intro"
#define KIDS_PREVIEW_FILE "/tmp/sda1/freetvbox/kids-menu.preview"
#define KIDS_PICTURES_FOLDER "/tmp/sda1/freetvbox/kids-pictures"
#define KIDS_ASK_INPUT_SECONDS 10
#define KIDS_PICTURE_GAP_SECONDS 30
#define PICTURE_SETTLE_SECONDS 3
#define STANDBY_REPEAT_IGNORE_MS 2000
#define STANDBY_LOOP_SLEEP_MS 200
#define HARDWARE_WAIT_MS 50
#define STANDBY_CAUSE_FILE "/tmp/sda1/freetvbox/standby-cause"
#define CAPTION_POLL_MS 100
#define CAPTION_TEXT 256
#define FLIP_WAIT_US 25000
#define FLIP_POLL_US 250
#define BLIT_WAIT_SECONDS 8
#define SHARP_WIDTH UI_SHARP_PX(UI_DESIGN_WIDTH)
#define SHARP_HEIGHT UI_SHARP_PX(UI_DESIGN_HEIGHT)
#define INSTALL_DISMISS_MS 700

struct layer_picture {
  const uint8_t *pixels;
  size_t pitch;
  int hidden;
};

struct blit_request {
  struct spike_state state;
  char *out;
  size_t size;
  int done;
};

static word layer;
static struct game_rect shown_by_cpu;
static int game_by_hardware;
static int layer_written;
static pthread_mutex_t blit_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t blit_done = PTHREAD_COND_INITIALIZER;
static struct blit_request blit_request;
static uint8_t *layer_memory;
static word layer_pitch;
static int screen_width = UI_DESIGN_WIDTH;
static int screen_height = UI_DESIGN_HEIGHT;
static display_read_tuners_fn read_tuners;
static char version_text[UI_TEXT];
static uint32_t draw_buffer[SHARP_WIDTH * DRAW_LINES];
static struct library_snapshot library_view;
static char playing_stream[UI_CHANNEL_UUID_SIZE];
static volatile int overlay_hides_layer;
static int layer_hidden;
static unsigned player_request;
static unsigned pip_sent_id;
static unsigned pip_tune_id;
static unsigned pip_notices_seen;
static enum ui_player_state player_state_shown;
static struct ui_recording shown_recordings[LIBRARY_LIMIT];
static int shown_recording_count;
static struct ui_recording deleted_recordings[LIBRARY_LIMIT];
static int deleted_recording_count;
static unsigned refusals_seen;
static unsigned recording_state_applied;
static unsigned recording_request;
static unsigned welcome_request;
static volatile int welcome_wanted;
static struct welcome_turn welcome_turn;
static enum ui_welcome_answer welcome_answer;
static volatile int welcome_page_visible;
static uint32_t welcome_pts;
static int welcome_picture_started;
static uint32_t welcome_still_since_ms;
static unsigned position_samples_seen;
static char recording_key[UI_LONG_TEXT * 2];
static int recording_duration_seconds;
static int progress_records_shown;
static int progress_position_shown = -1;
static struct ad_break ad_breaks[AD_BREAK_LIMIT];
static int ad_break_count;
static uint64_t ad_breaks_skipped;
static int ad_break_end_shown = -1;
static int progress_length_shown = -1;
static struct ui_guide *shown_guide;
static struct ui_channel shown_channels[LIBRARY_LIMIT];
static int64_t programmes_change_at = INT64_MAX;
static struct ui_guide_mark guide_marks[GUIDE_MARK_LIMIT];
static struct schedule_snapshot schedule_view;
static struct keep_newest_seen keep_seen;
static struct schedule_live_clash live_clash;
static char live_clash_answered[UI_TEXT];
static struct pending_follow pending_follow;
static struct guide_live_clash held_live_record;
static pthread_mutex_t tuner_view_lock = PTHREAD_MUTEX_INITIALIZER;
static struct ui_tuner tuner_view[UI_TUNERS];
static volatile int standing_by;
static volatile uint32_t last_ui_loop_ms;
static volatile int hardware_ready;
static int key_pressed_since_start;
static uint32_t last_input_ms;
static uint32_t last_list_release_ms;
static int lists_held_now;
static unsigned library_applied;
static struct key_dedupe last_key;
static struct infrared_hold infrared_hold;
static int restarting_box;
static int64_t keys_read_since_ms;
static volatile int wake_requested;
static volatile int tv_off_standby_requested;
static volatile int tv_wake_requested;
static volatile int use_noted;
static struct no_use no_use;
static volatile uint32_t last_use_seconds;
static int no_use_countdown_seconds;
static struct player_stopped_state player_stopped;
static struct standby_entry standby_entry;
static struct ui_notice player_stopped_notice;
static struct agent_standby agent_standby;
static char agent_standby_caller[AGENT_CALLER_SIZE];
static int64_t remote_pressed_at;
static int remote_was_pressed;
static volatile int intro_requested;
static volatile int kids_intro_requested;
static volatile int kids_intro_wanted;
static volatile int still_there_requested;
static volatile struct ui_still_there_times still_there_wanted;
static uint32_t pad_buttons_held;
static struct kids_intro_speed kids_intro_speed;
static int kids_intro_frames_wanted;
static uint32_t frame_step_us;
static struct install_hold install_hold;
static int install_hold_allowed;
static volatile int install_holding;
static enum install_hold_state install_hold_logged;
static int64_t install_dismissed_ms;
static uint64_t render_started_us;
static uint32_t frame_render_us;
static uint32_t frame_copy_us;
static uint32_t frame_blit_us;
static struct frame_times frame_times;
static int frame_waiting;
static uint32_t blit_us_total;
static uint32_t blits_timed;
static uint32_t late_blits;
static int framebuffers = 1;
static int presented_once;
static uint32_t last_present_refresh;
static uint32_t last_blit_us = EXPECTED_BLIT_US;
static struct present_health present_health;
static int32_t last_present_index = -1;
static uint32_t stale_buffers;
static int layer_waiting_for_game;
static uint32_t board_refresh_tried;
static int board_owns_layer;
static int64_t board_presented_ms;
static uint32_t shown_refresh;
static uint32_t render_ms_total;
static uint32_t render_ms_longest;
static uint64_t dirty_px_total;
static uint32_t standby_changed_ms;
static unsigned picture_request;
static char picture_service[UI_TEXT];
static int picture_playing_seconds;
static int picture_measured;
static struct sleep_timer sleep_timer;
static struct ui_kids_state kids_now;
static struct kids_picture_turns kids_picture_turns;
static struct kids_picture_turns kids_airing_turns;
static int64_t kids_stepped_at;
static int64_t kids_picture_asked_at;
static int kids_stop_wanted;
static enum ui_kids_refusal kids_start_refusal;
static int kids_step_wanted;
static int key_repeated;
static int kids_input_asked;
static int kids_clock_known;
static int sleep_countdown_seconds;
static struct ui_sensors disk_notice_sensors;
static struct auto_delete_state auto_delete_state;
static enum low_space_level low_space_logged;
static struct ui_reminder shown_reminder;

static int ui_wanted(void);
static int open_layer(int sharp);
static int open_layer_sized(int width, int height);
static int resize_screen(int width, int height);
static void restore_screen(void);
static void *ui_thread(void *argument);
static void prepare_infrared(void);
static void *input_thread(void *argument);
static void note_odd_event(const word *event, word kind, word code);
static void note_odd_result(int result, word raw);
static int under_game_picture(const lv_area_t *area, const uint8_t *pixels);
static void keep_kids_warning(const lv_area_t *area, const uint8_t *pixels);
static void show_kids_warning_over_game(void);
static void copy_flush_rows(const lv_area_t *area, const uint8_t *pixels,
  const struct ui_board_place *board);
static int game_frame_showing(void);
static int board_frame_due(void);
static void wait_for_board_refresh(void);
static void copy_board_frame(const struct game_board_frame *frame,
  const struct ui_board_place *place);
static void note_board_frame(uint32_t render_us, uint32_t copy_us, uint32_t blit_us);
static void finish_flush(lv_display_t *display);
static void flush_to_layer(lv_display_t *display, const lv_area_t *area, uint8_t *pixels);
static void log_health_when_due(void);
static void count_frame(void);
static void note_frame_shown(uint64_t started_us);
static void note_render_done(uint64_t started_us);
static void log_frame_times(const char *scene);
static void log_panel_frames(const char *scene);
static void show_layer(void);
static int presents_on_refresh(void);
static int game_refresh(uint32_t *count);
static void present_on_refresh(void);
static int present_waiting_frame(void);
static void wait_for_present_phase(void);
static void update_screen(void);
static uint32_t present_layer(void);
static void wait_for_back_buffer(void);
static void refresh_framebuffers(void);
static struct framebuffer_set read_framebuffers(void);
static int32_t framebuffer_index(void);
static int wait_for_flip(void);
static int flipped_since_last_present(void);
static void note_present_result(int result);
static void present_layer_left_by_game(void);
static int intro_showing(void);
static int lists_held(void);
static void decide_list_hold(void);
static void release_lists_for_watching(void);
static void note_render_start(lv_event_t *event);
static void apply_intro_request(void);
static void apply_kids_intro_request(void);
static void apply_still_there_request(void);
static void log_still_there(enum ui_still_there_step step, const char *game, int seconds);
static void note_pad_use(void);
static void step_animations(void);
static void draw_panel_each_refresh(void);
static void note_kids_intro_frame(void);
static void report_kids_intro(void);
static void start_install_hold(int remote_learnt);
static void apply_install_hold(void);
static int leaves_install_stopped(void);
static void log_install_hold(enum install_hold_state state);
static void release_install_hold(void);
static void apply_blit_experiment(void);
enum game_display { GAME_HIDDEN, GAME_WAITING, GAME_SHOWN };

static enum game_display present_game_frame(void);
static enum game_display present_board_frame(void);
static int send_layer(int fd, int shared);
static uint32_t loop_sleep_ms(enum game_display game);
static int show_game_by_hardware(const struct game_frame *frame, struct game_rect *shown);
static void show_game_by_cpu(const struct game_frame *frame, const struct game_rect *rect);
static void clear_layer_when_game_moves(const struct game_rect *rect);
static void collect_status(struct ui_status *status);
static int recordings_in_progress(void);
static int recording_due(void);
static void load_ad_breaks(const char *recording_path);
static void show_ad_marks(void);
static void allow_tempo(const struct player_view *view, const struct playback_place *place);
static enum ui_seek_picture_state read_seek_picture(int64_t time_ms, int width, int height,
  uint32_t *pixels, int64_t *shown_ms);
static void prepare_seek_picture(int64_t time_ms, int width, int height);
static void apply_ad_break(int position);
static void update_guide(void);
static void restart_box(void);
static int check_status(void);
static void handle_codes(void);
static enum ui_key key_of_signal(const struct remote_signal *signal);
static int other_remote_wanted(uint32_t code);
static void log_bluetooth_key(enum ui_key key, enum key_source source,
  const struct remote_signal *signal, int accepted);
static void log_extra_button(enum ui_key key, uint32_t code);
static void take_captured_button(const struct remote_signal *signal);
static int pad_key_goes_to_game(uint32_t code);
static void handle_key(enum ui_key key);
static int switches_tv_to_box(uint32_t code, enum ui_key key);
static enum key_source key_source_of(uint32_t code);
static int show_updating_on_key(void);
static void apply_update_notices(void);
static void show_update_notice(enum update_notice notice, const char *version);
static void answer_update(enum ui_update_answer answer);
static void toggle_standby(void);
static void apply_wake_request(void);
static int wakes_from_standby(enum ui_key key);
static void enter_standby(void);
static void show_standby(enum standby_cause cause, int turns_tv_off);
static void enter_standby_when_stopped(void);
static void wait_for_hardware(void);
static void resume_standby(void);
static void leave_standby(int woken_by_tv);
static void wake_screen(void);
static void apply_box_requests(void);
static int run_box_request(const struct box_request *request);
static int apply_power(const struct power_request *request);
static enum box_control_answer restart_now(void);
static enum box_control_answer apply_sleep_request(const struct sleep_request *request,
  struct sleep_state *state);
static enum box_control_answer apply_reminder_request(struct reminder_request *request);
static enum box_control_answer cancel_reminder_by_event(uint32_t event_id);
static int copy_reminders(struct ui_reminder *list);
static enum box_control_answer apply_favourites_request(struct favourites_request *request);
static enum box_control_answer replace_favourites(const struct favourite_pick *picks, int count);
static const struct ui_channel *channel_picked(const struct favourite_pick *pick);
static int already_chosen(const struct ui_channel *chosen, int count, const char *uuid);
static int list_favourites(struct favourite_channel *list);
static const struct ui_channel *channel_numbered(int number);
static enum box_control_answer apply_watch(const struct watch_request *request, int *woke);
static int watch_target(const struct watch_request *request);
static void switch_tv_for_watching(int tv_wanted);
static void apply_tv_requests(void);
static void follow_tv_into_standby(void);
static void save_standby_cause(enum standby_cause cause);
static void start_kids(void);
static void refresh_kids(void);
static void apply_kids(void);
static void change_kids_phase(enum ui_kids_phase before);
static int kids_usable(void);
static int kids_control(void);
static int kids_locked(void);
static int kids_make_way(enum ui_kids_refusal refusal);
static int kids_request_needs_pin(const struct kids_request *request);
static void find_for_kids(void);
static void saved_kids_rules(struct ui_kids_rules *rules);
static struct ui_kids_moment kids_moment(void);
static int seconds_left_playing(void);
static void stop_for_kids(void);
static void peek_kids(struct ui_kids_state *state);
static int open_kids(void);
static int leave_kids(void);
static int add_kids_time(int minutes);
static int save_kids_rules(const struct ui_kids_rules *wanted);
static void stop_refused_picture(void);
static void stop_refused_for_kids(enum ui_kids_refusal refusal);
static void refuse_picture_for_kids(enum ui_kids_refusal refusal);
static enum ui_kids_refusal kids_channel_refusal(int index);
static enum ui_kids_refusal kids_recording_refusal(int index);
static int channel_index_numbered(int number);
static const struct kids_gate kids_gate = {kids_channel_refusal, kids_recording_refusal};
static enum kids_answer kids_lock_refusal(const struct ui_kids_rules *wanted);
static int kids_locked_in_trial(const struct ui_kids_rules *wanted);
static int kids_pin_set(void);
static int rating_now(int channel_number, enum ui_rating *rating);
static int kids_refuse_media(enum ui_media media, int index);
static int hold_back_old_release(void);
static int kids_allow_game(const char *game);
static int kids_take_key(enum ui_key key);
static void standby_at_bedtime(int64_t now);
static enum kids_answer apply_kids_request(struct kids_request *request);
static enum kids_answer change_kids(const struct kids_patch *patch);
static int kids_leave_needs_pin(void);
static int kids_pause_sharing(void);
static void forget_blocked_kids_channels(void);
static void want_kids_pictures(void);
static int request_kids_picture(const char *title);
static int request_airing_picture(const struct ui_kids_rules *rules, int64_t now);
static const struct ui_channel *channel_of_uuid(const char *uuid);
static enum standby_cause saved_standby_cause(void);
static void note_use(void);
static void note_screensaver_start(void);
static void apply_no_use(void);
static void show_no_use_countdown(int seconds);
static void hide_no_use_countdown(void);
static void standby_after_screensaver(void);
static void stay_on(void);
static void standby_after_no_use(void);
static void apply_library(unsigned *applied);
static void show_library(unsigned *applied);
static void show_saved_lists(void);
static void stop_deleted_stream(void);
static void end_stream_trial(const char *kept_id);
static void apply_guide(unsigned *marks_applied);
static void show_channels(void);
static void set_favourite(int channel_number, int favourite);
static void set_favourite_order(const int *numbers, int count);
static void sort_favourites_once(void);
static void refresh_programmes_when_due(void);
static void fill_programmes(struct ui_channel *channel, int64_t moment);
static int channel_recording_now(const struct ui_channel *channel);
static int recording_marks_changed(void);
static void show_now(struct ui_channel *channel, const struct ui_guide_event *event);
static const struct ui_guide_channel *guide_channel_of(int number);
static const char *title_of(const struct ui_guide_event *event);
static void note_programme_change(int64_t moment);
static void apply_schedule(unsigned *applied);
static void apply_voice(void);
static void apply_text_field(void);
static void set_sleep_timer(int minutes);
static void apply_sleep_timer(void);
static void show_sleep_countdown(int seconds);
static void keep_watching(void);
static void clear_sleep_timer(void);
static void publish_sleep_timer(void);
static int64_t monotonic_seconds(void);
static void change_reminder(enum ui_reminder_action action, const struct ui_reminder *reminder);
static void add_reminder(const struct ui_reminder *reminder);
static void apply_reminders(unsigned *applied);
static void check_reminders(void);
static void check_live_clash(void);
static void apply_live_takeback(void);
static void give_tuner_to_recording(const char *channel_name);
static int stop_live_for_recording(void);
static const struct ui_channel *channel_named(const char *name);
static void show_live_clash(const struct schedule_live_clash *clash);
static void answer_live_clash(int change_channel);
static void follow_switched_recording(void);
static void wait_for_recording_on(const struct ui_channel *channel);
static void request_guide_action(enum ui_guide_action action, uint32_t event_id);
static void record_live_manual(int channel_number, int minutes);
static void answer_live_record_clash(enum ui_live_clash_answer answer, const char *other_uuid);
static void retry_live_record(const struct guide_live_clash *held);
static void follow_live_record(const struct guide_live_clash *held);
static void show_live_record_clash(const struct guide_live_clash *clash);
static void describe_live_record_clash(const struct guide_live_clash *clash,
  struct ui_live_record_clash *out);
static void add_recordings_now(struct ui_live_record_clash *out);
static void set_live_manual_recording(void);
static void copy_tuner_view(struct ui_tuner *tuners, int count);
static void keep_tuner_view(const struct ui_tuner *tuners);
static const struct ui_guide_event *guide_event_of(uint32_t event_id);
static int channel_number_of_event(uint32_t event_id);
static const char *service_of_channel(int number);
static void hide_late_reminder(void);
static void show_reminder(const struct ui_reminder *reminder);
static void watch_reminder(void);
static int channel_number_now(const struct ui_reminder *reminder);
static void fill_channel_uuid(struct ui_reminder *reminder);
static void check_disk_notice(const struct ui_sensors *sensors);
static void set_live_pause_limits(const struct ui_status *status);
static void make_room_for_recordings(const struct ui_status *status, int64_t live_pause_bytes);
static struct auto_delete_inputs auto_delete_inputs_of(const struct ui_status *status,
  int64_t live_pause_bytes);
static void delete_to_make_room(const char *uuid, const struct auto_delete_inputs *inputs);
static void note_low_space(const struct auto_delete_inputs *inputs);
static void answer_notice(enum ui_notice_kind kind, enum ui_notice_answer answer);
static void play_media(enum ui_media media, int index);
static void act_on_recording(enum ui_recording_action action, int index);
static unsigned programme_start_ms(const struct ui_recording *recording);
static void act_on_deleted(enum ui_recording_action action, int index);
static void note_recording_position(const struct player_view *view);
static int playing_still_records(void);
static void ask_the_recorder(const struct player_view *view);
static void show_recording_progress(const struct player_view *view);
static void stop_media(void);
static void start_media_screen(void);
static int file_refused(void);
static int no_stick_notices(void);
static void show_pip_window(int index, int corner);
static void swap_pip(void);
static void move_pip(int corner);
static void focus_pip(int window);
static void close_pip(void);
static void apply_pip(const struct player_pip_view *pip);
static int channel_index_of_service(const char *service);
static int close_pip_for_recording(void);
static void mark_blocked_recordings(void);
static void apply_player(void);
static void show_wishes(struct player_view *view);
static void apply_player_stopped(void);
static void show_player_stopped(const struct player_rescue_view *view, int seconds_left);
static struct player_stopped_words player_stopped_words(const struct player_rescue_view *view,
  int seconds_left);
static void hide_player_stopped(void);
static void answer_player_stopped(enum ui_notice_answer answer);
static void want_welcome_video(void);
static void apply_welcome(void);
static void answer_welcome_page(enum ui_welcome_answer answer);
static void apply_welcome_page(void);
static struct welcome_facts welcome_facts_now(void);
static void show_welcome_availability(void);
static void start_welcome(void);
static void watch_welcome(void);
static void measure_picture(void);
static void apply_overlay(void);
static void start_subtitles(void);
static void set_subtitles(int enabled);
static void apply_captions(void);
static void read_lan_address(char *out, size_t size);
static void read_clock(struct ui_status *status);
static void format_clock(const struct tm *local, char *out, size_t size);
static void read_disk(struct ui_status *status);
static int write_all(int fd, const void *data, size_t size);
static void bmp_header(uint8_t header[54], int width, int height);
static int send_bmp_start(int fd, const char *video_state);
static int send_composed_rows(int fd, const struct layer_picture *layer_shown,
  const struct video_capture *video);
static int send_with_video(int fd, const struct layer_picture *layer_shown);
static void compose_row(uint32_t *row, const uint32_t *graphics, int y,
  const struct video_capture *video);
static int apply_agent(struct agent_request *request);
static struct ui_agent_box agent_box(void);
static enum ui_agent_answer agent_play(struct agent_request *request);
static int agent_play_target(const struct agent_play_order *order);
static int stand_by_for_agent(const struct agent_request *request);
static struct agent_standby_facts agent_standby_facts_now(void);
static int count_down_for_agent(void);
static void forget_agent_standby(void);
static enum ui_agent_answer copy_screen(struct agent_screen_copy *copy);
static void describe_for_agent(struct agent_state *state);
static uint32_t video_pixel(const struct video_capture *video, int x, int y);
static uint32_t blend_over(uint32_t top, uint32_t bottom);

#define WELCOME_CANNOT_PLAY "The welcome video can't be played"
#define COPY_PROTECTION_OFF 0
#define WANTED_FRAMEBUFFERS 2

static volatile int hdcp_disabled;

static int put_init_setting(uint8_t *settings, enum maker_place place, int32_t wanted);

static void apply_init_settings(uint8_t *settings) {
  hdcp_disabled = !put_init_setting(settings, MAKER_HDCP_MODE, COPY_PROTECTION_OFF);
  if (maker_can(MAKER_TWO_FRAMEBUFFERS)) {
    put_init_setting(settings, MAKER_BUFFER_COUNT, WANTED_FRAMEBUFFERS);
  }
}

static int put_init_setting(uint8_t *settings, enum maker_place place, int32_t wanted) {
  const int offset = maker_settings_offset(place);
  uint32_t held = 0;
  if (offset >= 0) memcpy(&held, settings + offset, sizeof held);
  if (offset < 0 || !maker_place_holds(&maker_library_read()->places, place, held)) {
    printf("FREETVBOXD START_SETTING NAME=%s NOT_WRITTEN\n", maker_place_name(place));
    return -1;
  }
  memcpy(settings + offset, &wanted, sizeof wanted);
  return 0;
}

int display_hdcp_disabled(void) {
  return hdcp_disabled;
}

int display_board_init(void) {
  const char *zone = getenv("TZ");
  char saved_zone[UI_TEXT] = {0};
  if (zone) snprintf(saved_zone, sizeof saved_zone, "%s", zone);
  maker_library_report(0);
  yhw_board_setInitSettingsCallback(apply_init_settings);
  const int rc = yhw_board_init();
  maker_library_check_running();
  maker_codecs_report();
  if (saved_zone[0]) setenv("TZ", saved_zone, 1);
  tzset();
  return rc;
}

int display_start(const char *version, display_read_tuners_fn tuners) {
  snprintf(version_text, sizeof version_text, "%s", version);
  read_tuners = tuners;
  const int wanted = ui_wanted();
  if (wanted) {
    settings_load(SETTINGS_FILE);
    box_name_publish();
    display_output_choose(settings_resolution(), settings_picture_rate());
    player_set_surround_sound(settings_surround_sound());
  }
  if (open_layer(wanted && display_output_wants_sharp_ui())) return 1;
  framebuffers = 0;
  refresh_framebuffers();
  printf("FREETVBOXD VSYNC START=%d\n", vsync_start());
  ygp_layer_setShow(layer, 1);
  ygp_layer_drawFilledRect(layer, 0, 0, screen_width, screen_height, BACKGROUND);
  ygp_layer_updateScreen();
  prepare_infrared();
  pthread_t thread;
  if (pthread_create(&thread, NULL, input_thread, NULL)) return 3;
  pthread_detach(thread);
  if (!wanted) return 0;
  sound_output_hold(SOUND_HOLD_START, 1);
  if (pthread_create(&thread, NULL, ui_thread, NULL)) return 4;
  pthread_detach(thread);
  return 0;
}

static void refresh_framebuffers(void) {
  const struct framebuffer_set set = read_framebuffers();
  const int in_use = framebuffers_in_use(&set);
  if (in_use == framebuffers) return;
  framebuffers = in_use;
  last_present_index = -1;
  printf("FREETVBOXD UI FRAMEBUFFERS COUNT=%d RAW=%d HD=%p,%p SD=%p,%p SD_DISPLAY=%p\n",
    framebuffers, (int)set.count, set.hd[0], set.hd[1], set.sd[0], set.sd[1], set.sd_display);
}

static struct framebuffer_set read_framebuffers(void) {
  struct framebuffer_set set = {0};
  if (!maker_can(MAKER_TWO_FRAMEBUFFERS)) return set;
  set.count = (int32_t)maker_word(MAKER_BUFFER_COUNT);
  for (int i = 0; i < WANTED_FRAMEBUFFERS; i++) {
    set.hd[i] = (void *)(uintptr_t)maker_word_at(MAKER_HD_FRAMEBUFFERS, i);
    set.sd[i] = (void *)(uintptr_t)maker_word_at(MAKER_SD_FRAMEBUFFERS, i);
  }
  set.sd_display = maker_handle(MAKER_SD_DISPLAY);
  return set;
}

static int open_layer(int sharp) {
  if (sharp) {
    const int failed = open_layer_sized(SHARP_WIDTH, SHARP_HEIGHT);
    printf("FREETVBOXD UI LAYER WANTED=%dx%d FAILED=%d\n", SHARP_WIDTH, SHARP_HEIGHT, failed);
    if (!failed) {
      ui_set_sharp(1);
      return 0;
    }
    restore_screen();
  }
  int width = 0;
  int height = 0;
  const int reported = ygp_layer_getScreenSize(&width, &height) == 0;
  const int failed = open_layer_sized(UI_DESIGN_WIDTH,
    reported && width == UI_DESIGN_WIDTH && height > 0 ? height : UI_DESIGN_HEIGHT);
  printf("FREETVBOXD UI LAYER %dx%d FAILED=%d\n", screen_width, screen_height, failed);
  return failed;
}

static int open_layer_sized(int width, int height) {
  if (resize_screen(width, height)) return 1;
  word created = 0;
  if (ygp_layer_createGraphics(width, height, 0, &created) != 0 || !created) return 2;
  int made_width = 0;
  int made_height = 0;
  void *memory = 0;
  word pitch = 0;
  const int usable = ygp_layer_getCreateSize(created, &made_width, &made_height) == 0 &&
    made_width == width && made_height == height &&
    ygp_layer_getMemory(created, &memory, &pitch) == 0 && memory && pitch >= (word)width * 4;
  if (!usable) {
    printf("FREETVBOXD UI LAYER MADE=%dx%d PITCH=%u MEMORY=%d\n", made_width, made_height,
      (unsigned)pitch, memory != 0);
    ygp_layer_destroyGraphics(created);
    return 3;
  }
  layer = created;
  layer_memory = memory;
  layer_pitch = pitch;
  screen_width = width;
  screen_height = height;
  return 0;
}

static int resize_screen(int width, int height) {
  int now_width = 0;
  int now_height = 0;
  ygp_layer_getScreenSize(&now_width, &now_height);
  if (now_width == width && now_height == height) return 0;
  ygp_layer_setScreenSize(width, height);
  const int framebuffer = ygp_layer_recreate_framebuffer();
  printf("FREETVBOXD UI SCREEN FROM=%dx%d TO=%dx%d FRAMEBUFFER_RC=%d\n", now_width, now_height,
    width, height, framebuffer);
  return framebuffer != 0;
}

static void restore_screen(void) {
  if (!resize_screen(UI_DESIGN_WIDTH, UI_DESIGN_HEIGHT)) return;
  const int mode = (int)maker_word(MAKER_GRAPHIC_MODE);
  const int created = ys_graphic_create(mode, 0, 0);
  printf("FREETVBOXD UI FRAMEBUFFER RECREATED MODE=%d RC=%d FRAMEBUFFER_RC=%d\n", mode, created,
    ygp_layer_recreate_framebuffer());
}

int display_set_overlay_mode(const char *mode) {
  if (!strcmp(mode, "alpha")) overlay_hides_layer = 0;
  else if (!strcmp(mode, "hide")) overlay_hides_layer = 1;
  else return 1;
  return 0;
}

int display_send_shared_screenshot(int fd) {
  if (private_page_hides(monotonic_ms())) return DISPLAY_PRIVATE_PAGE;
  return send_layer(fd, 1);
}

int display_send_screenshot(int fd) {
  return send_layer(fd, 0);
}

static int send_layer(int fd, int shared) {
  if (!layer_memory) return 1;
  if (send_bmp_start(fd, NULL)) return 2;
  for (int row = 0; row < screen_height; row++) {
    if (shared && private_page_hides(monotonic_ms())) return 3;
    if (write_all(fd, layer_memory + (size_t)row * layer_pitch, (size_t)screen_width * 4)) return 3;
  }
  return 0;
}

int display_send_video_screenshot(int fd) {
  if (!layer_memory) return 1;
  const struct layer_picture live = {layer_memory, layer_pitch, layer_hidden};
  return send_with_video(fd, &live);
}

int display_send_agent_screen(int fd, const struct agent_screen_copy *copy) {
  if (copy->width != screen_width || copy->height != screen_height) return 1;
  const struct layer_picture kept = {(const uint8_t *)copy->pixels, (size_t)copy->width * 4,
    copy->hidden};
  return send_with_video(fd, &kept);
}

static int send_with_video(int fd, const struct layer_picture *layer_shown) {
  struct video_capture video;
  if (video_capture_take((void *)(uintptr_t)layer, screen_width, screen_height, &video)) {
    if (send_bmp_start(fd, "none")) return 2;
    return send_composed_rows(fd, layer_shown, NULL);
  }
  const int sent = send_bmp_start(fd, "captured") || send_composed_rows(fd, layer_shown, &video);
  video_capture_release();
  return sent;
}

static int send_bmp_start(int fd, const char *video_state) {
  uint8_t header[54];
  bmp_header(header, screen_width, screen_height);
  char video_header[64] = "";
  if (video_state) {
    snprintf(video_header, sizeof video_header, "X-Video-Picture: %s\r\n", video_state);
  }
  char http[224];
  const int http_size = snprintf(http, sizeof http, "HTTP/1.1 200 OK\r\nContent-Type: image/bmp\r\n"
    "%sContent-Length: %u\r\nConnection: close\r\n\r\n", video_header,
    54 + (unsigned)(screen_width * screen_height * 4));
  return write_all(fd, http, (size_t)http_size) || write_all(fd, header, sizeof header);
}

static int send_composed_rows(int fd, const struct layer_picture *layer_shown,
  const struct video_capture *video) {
  uint32_t row[SHARP_WIDTH];
  for (int y = 0; y < screen_height; y++) {
    const uint32_t *graphics =
      (const uint32_t *)(layer_shown->pixels + (size_t)y * layer_shown->pitch);
    compose_row(row, layer_shown->hidden ? NULL : graphics, y, video);
    if (write_all(fd, row, (size_t)screen_width * 4)) return 3;
  }
  return 0;
}

static void compose_row(uint32_t *row, const uint32_t *graphics, int y,
  const struct video_capture *video) {
  for (int x = 0; x < screen_width; x++) {
    const uint32_t under = video_pixel(video, x, y);
    row[x] = graphics ? blend_over(graphics[x], under) : under;
  }
}

static uint32_t video_pixel(const struct video_capture *video, int x, int y) {
  const uint32_t black = 0xff000000U;
  if (!video) return black;
  const int inside = x >= video->x && x < video->x + video->width && y >= video->y &&
    y < video->y + video->height;
  if (!inside) return black;
  const uint32_t *line = (const uint32_t *)(video->pixels + (size_t)y * video->pitch);
  return line[x] | black;
}

static uint32_t blend_over(uint32_t top, uint32_t bottom) {
  const uint32_t alpha = top >> 24;
  uint32_t blended = 0xff000000U;
  for (int shift = 0; shift < 24; shift += 8) {
    const uint32_t over = (top >> shift) & 0xff;
    const uint32_t under = (bottom >> shift) & 0xff;
    blended |= ((over * alpha + under * (255 - alpha) + 127) / 255) << shift;
  }
  return blended;
}

static int ui_wanted(void) {
  const char *flag = getenv("FREETVBOX_UI");
  return !flag || *flag != '0';
}

static void *ui_thread(void *argument) {
  (void)argument;
  lv_init();
  lv_tick_set_cb(monotonic_lvgl_tick);
  lv_display_t *display = lv_display_create(screen_width, screen_height);
  lv_display_set_color_format(display, LV_COLOR_FORMAT_ARGB8888);
  lv_display_set_buffers(display, draw_buffer, NULL,
    (uint32_t)(screen_width * DRAW_LINES * (int)sizeof draw_buffer[0]),
    LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, flush_to_layer);
  lv_display_add_event_cb(display, note_render_start, LV_EVENT_RENDER_START, NULL);
  ui_set_kids_available(ui_kids_ready() || !access(KIDS_PREVIEW_FILE, F_OK));
  ui_create();
  ui_set_game_refresh(game_refresh);
  ui_set_player_handlers(play_media, stop_media, player_set_paused);
  const struct ui_pip_handlers pip_handlers = {show_pip_window, swap_pip, move_pip, focus_pip,
    close_pip};
  ui_set_pip_handlers(&pip_handlers);
  ui_set_pip_corner(settings_pip_corner());
  ui_set_speed_handler(player_set_speed);
  ui_set_skip_handler(player_skip);
  if (PLAYBACK_TEMPO_SWITCHED_ON) ui_set_tempo_handler(player_set_tempo);
  ui_set_seek_picture_source(&(struct ui_seek_picture_source){read_seek_picture,
    prepare_seek_picture});
  ui_set_recording_handler(act_on_recording);
  ui_set_deleted_handler(act_on_deleted);
  start_kids();
  settings_screen_start();
  start_media_screen();
  hold_back_old_release();
  games_start();
  display_output_start();
  imagery_start(settings_channel_logos(), settings_programme_pictures());
  ui_set_programme_handler(imagery_request_programme);
  const int remote_learnt = remote_load(REMOTE_KEYS_FILE);
  start_install_hold(remote_learnt);
  welcome_video_start();
  welcome_turn.waits = welcome_video_first_start_pending();
  const int welcome_page_first = welcome_turn.waits && remote_learnt &&
    install_hold.state != INSTALL_HOLD_ON;
  if (!install_holding && !welcome_page_first) ui_start_intro(settings_intro_hold_ms());
  volume_load(VOLUME_FILE);
  start_subtitles();
  if (!remote_learnt) {
    remote_learning_start();
    settings_screen_show_learning(0);
  }
  channel_heights_load(CHANNEL_HEIGHTS_FILE);
  favourites_load(FAVOURITES_FILE);
  hidden_channels_load(HIDDEN_CHANNELS_FILE);
  own_streams_load(OWN_STREAMS_FILE);
  own_stream_logos_use(STREAM_LOGOS_FOLDER);
  sort_favourites_once();
  ui_set_favourite_handler(set_favourite);
  ui_set_favourite_order_handler(set_favourite_order);
  reminders_load(REMINDERS_FILE);
  ui_set_reminder_handler(change_reminder);
  disk_notice_load(DISK_NOTICE_FILE);
  low_space_load(LOW_SPACE_FILE);
  ui_set_sleep_handler(set_sleep_timer);
  no_use_start(&no_use, settings_standby_after_minutes(), monotonic_seconds());
  remote_pressed_at = monotonic_seconds();
  ui_set_notice_handler(answer_notice);
  ui_set_still_there_handler(log_still_there);
  library_start();
  ui_set_guide_handler(request_guide_action);
  ui_set_live_record_handlers(record_live_manual, answer_live_record_clash);
  guide_set_tuner_view(copy_tuner_view);
  ui_set_record_handler(guide_record);
  ui_set_watch_words_handler(guide_watch_words);
  ui_set_series_rules_handler(guide_set_series_rules);
  ui_set_recording_padding_handler(guide_set_recording_padding);
  if (update_standby_resume_wanted()) tv_cec_note_standby(saved_standby_cause());
  tv_cec_start();
  guide_icons_load_list();
  guide_start(GUIDE_CACHE_FILE);
  ui_set_schedule_handler(schedule_request);
  ui_set_priority_handler(schedule_set_priority);
  const struct ui_settings_actions settings_actions = {update_guide, restart_box, check_status,
    speed_test_start};
  ui_set_settings_actions(&settings_actions);
  reset_now_configure(DATA_FOLDER, version_text, recordings_in_progress, games_close);
  ui_set_reset_handlers(&(struct ui_reset_handlers){reset_now, reset_now_answer});
  ui_set_welcome_video_handler(want_welcome_video);
  ui_set_welcome_answer_handler(answer_welcome_page);
  schedule_start();
  ad_scan_start(display_standing_by);
  const struct voice_action_handlers voice_handlers = {
    set_subtitles, guide_request, set_sleep_timer, add_reminder,
  };
  voice_actions_start(&voice_handlers);
  show_saved_lists();
  resume_standby();
  ui_set_update_answer_handler(answer_update);
  unsigned guide_marks_applied = 0;
  unsigned schedule_applied = 0;
  unsigned reminders_applied = 0;
  int64_t next_status = 0;
  keys_read_since_ms = monotonic_ms();
  for (;;) {
    last_ui_loop_ms = monotonic_ms();
    if (hardware_ready) chip_watchdog_pet();
    apply_kids();
    handle_codes();
    note_pad_use();
    apply_wake_request();
    apply_box_requests();
    apply_tv_requests();
    apply_intro_request();
    apply_kids_intro_request();
    apply_still_there_request();
    apply_install_hold();
    apply_blit_experiment();
    apply_library(&library_applied);
    apply_guide(&guide_marks_applied);
    apply_schedule(&schedule_applied);
    apply_live_takeback();
    apply_reminders(&reminders_applied);
    apply_voice();
    apply_sleep_timer();
    apply_no_use();
    media_screen_apply();
    apply_player();
    apply_welcome();
    apply_player_stopped();
    enter_standby_when_stopped();
    apply_captions();
    apply_update_notices();
    settings_screen_poll();
    display_output_poll();
    fixed_address_poll();
    imagery_apply();
    game_art_apply();
    ui_pair_apply();
    apply_text_field();
    const int64_t now = monotonic_ms();
    if (now >= next_status) {
      decide_list_hold();
      struct ui_status status;
      const int64_t live_pause_bytes = timeshift_held_bytes();
      collect_status(&status);
      set_live_pause_limits(&status);
      keep_tuner_view(status.tuners);
      ui_update(&status);
      recording_light_update(status.recordings_in_progress, standing_by);
      check_reminders();
      check_live_clash();
      check_disk_notice(&status.sensors);
      make_room_for_recordings(&status, live_pause_bytes);
      want_kids_pictures();
      measure_picture();
      refresh_programmes_when_due();
      next_status = now + STATUS_INTERVAL_MS;
    }
    log_health_when_due();
    if (standing_by) {
      usleep(STANDBY_LOOP_SLEEP_MS * 1000);
      continue;
    }
    step_animations();
    draw_panel_each_refresh();
    private_page_note(ui_pin_showing() || ui_pair_showing(), monotonic_ms());
    const uint32_t idle_ms = lv_timer_handler();
    private_page_note(ui_pin_showing() || ui_pair_showing(), monotonic_ms());
    apply_overlay();
    games_poll();
    const enum game_display game = present_game_frame();
    private_page_note_game(game_frame_showing(), game == GAME_WAITING);
    const uint32_t longest_sleep_ms = loop_sleep_ms(game);
    present_layer_left_by_game();
    if (ui_game_board_showing()) {
      wait_for_board_refresh();
      continue;
    }
    if (presents_on_refresh()) {
      present_on_refresh();
      continue;
    }
    present_waiting_frame();
    usleep((idle_ms < longest_sleep_ms ? idle_ms : longest_sleep_ms) * 1000);
  }
  return NULL;
}

static void prepare_infrared(void) {
  const struct fetch_keymap_paths paths = {MAKER_KEYMAPS, OWN_FETCH_KEYMAP};
  const char *keymap = fetch_keymap_add(&paths,
    (int (*)(const char *))(uintptr_t)maker_function("yhw_input_setKeymap"));
  printf("FREETVBOXD INPUT FETCH_KEYMAP=%s RAW_BUTTON=%s\n", keymap,
    raw_button_found() ? "found" : "missing");
}

static void take_no_event(int result, int interrupted) {
  static struct input_notes notes;
  const int in_use = button_capture_active() || remote_buttons_use_other_remote();
  const word raw = input_wants_raw_button(&notes, result, interrupted, in_use) ? raw_button_read()
    : 0;
  if (raw && in_use) remote_push_other_remote(raw);
  if (input_result_is_new(&notes, result, interrupted)) note_odd_result(result, raw);
}

static void note_odd_event(const word *event, word kind, word code) {
  static int noted;
  static int layout_noted;
  if (input_shape_of_tv(kind, code)) {
    if (!layout_noted++) printf("FREETVBOXD INPUT LAYOUT=proven\n");
    return;
  }
  if (input_shape_known(kind, code) || noted >= ODD_EVENTS_LOGGED) return;
  noted++;
  char text[INPUT_SHAPE_TEXT];
  input_shape_text(event, text, sizeof text);
  printf("FREETVBOXD INPUT ODD_EVENT WORDS=%s\n", text);
}

static void note_odd_result(int result, word raw) {
  if (result != INPUT_NOT_TRANSLATED) {
    printf("FREETVBOXD INPUT RESULT=%d\n", result);
    return;
  }
  char remote[INPUT_REMOTE_TEXT];
  input_remote_text(raw, remote, sizeof remote);
  printf("FREETVBOXD INPUT NOT_TRANSLATED REMOTE=%s\n", remote);
}

static void *input_thread(void *argument) {
  (void)argument;
  struct maker_event_layout layout = maker_library_read()->places.event;
  for (;;) {
    word event[MAKER_EVENT_ROOM] = {0};
    errno = 0;
    const int result = yhw_input_getEvent(event, 1000);
    if (result) {
      take_no_event(result, errno == EINTR);
      continue;
    }
    if (input_shape_correct_layout(event, &layout)) {
      printf("FREETVBOXD INPUT LAYOUT=corrected KIND=%d CODE=%d RAW=%d\n", layout.kind, layout.code,
        layout.raw);
    }
    const word kind = event[layout.kind];
    const word code = event[layout.code];
    const word raw = event[layout.raw];
    note_odd_event(event, kind, code);
    char input[REMOTE_INPUT_TEXT];
    remote_input_text(code, raw, input, sizeof input);
    printf("FREETVBOXD KEY %s KIND=%u AT_MS=%lld\n", input, (unsigned)kind,
      (long long)monotonic_ms());
    if (kind == EVENT_RELEASE) continue;
    if (code == EVENT_HOTPLUG_CODE && raw == EVENT_HOTPLUG_RAW) {
      tv_cec_note_hotplug();
      display_output_note_hotplug();
    }
    if (input_shape_of_tv(kind, code)) continue;
    remote_push_input(code, raw, kind == EVENT_REPEAT);
  }
  return NULL;
}

static void flush_to_layer(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
  keep_kids_warning(area, pixels);
  if (under_game_picture(area, pixels)) {
    game_picture_repaint_edges();
    finish_flush(display);
    return;
  }
  layer_written = 1;
  const uint64_t copy_started_us = monotonic_us();
  struct ui_board_place board;
  if (board_owns_layer && ui_game_board_showing() && games_board_playing(&board)) {
    copy_flush_rows(area, pixels, &board);
  } else {
    copy_flush_rows(area, pixels, NULL);
  }
  frame_copy_us += (uint32_t)(monotonic_us() - copy_started_us);
  if (!game_frame_showing()) dirty_px_total += (uint64_t)lv_area_get_size(area);
  finish_flush(display);
}

static void keep_kids_warning(const lv_area_t *area, const uint8_t *pixels) {
  struct ui_board_place warning;
  int corner = 0;
  if (!kids_control() || !ui_kids_warning_place(&warning, &corner)) return;
  const struct ui_board_place drawn = {area->x1, area->y1, lv_area_get_width(area),
    lv_area_get_height(area)};
  game_notice_take(&warning, &drawn, (const uint32_t *)pixels);
}

static void show_kids_warning_over_game(void) {
  struct ui_board_place warning;
  int corner = 0;
  if (!kids_control() || !ui_kids_warning_place(&warning, &corner)) {
    game_notice_forget();
    game_picture_drop_notice();
    return;
  }
  unsigned version = 0;
  const uint32_t *pixels = game_notice_pixels(&warning, &version);
  if (!pixels) return;
  const int by_hardware = game_by_hardware && ui_game_file_showing();
  if (by_hardware &&
    !game_picture_show_notice(layer, &warning, pixels, version, corner)) return;
  game_notice_paint(layer_memory, layer_pitch, screen_width, screen_height, corner);
}

static int under_game_picture(const lv_area_t *area, const uint8_t *pixels) {
  if (!game_by_hardware || !ui_game_file_showing()) return 0;
  const uint32_t *colours = (const uint32_t *)pixels;
  const size_t count = (size_t)lv_area_get_size(area);
  for (size_t i = 1; i < count; i++) {
    if (colours[i] != colours[0]) return 0;
  }
  return 1;
}

static void copy_flush_rows(const lv_area_t *area, const uint8_t *pixels,
  const struct ui_board_place *board) {
  const struct ui_layer target = {layer_memory, layer_pitch};
  const size_t row_bytes = (size_t)lv_area_get_width(area) * 4;
  const lv_area_t skipped = board ? (lv_area_t){board->x, board->y, board->x + board->width - 1,
    board->y + board->height - 1} : (lv_area_t){0};
  ui_layer_copy_rows(&target, area, pixels, row_bytes, board ? &skipped : NULL);
}

static int game_frame_showing(void) {
  return ui_game_file_showing() || ui_game_board_showing();
}

static void finish_flush(lv_display_t *display) {
  if (lv_display_flush_is_last(display) && layer_written) show_layer();
  lv_display_flush_ready(display);
}

static void show_layer(void) {
  layer_written = 0;
  const int counted = !game_frame_showing();
  if (counted) note_render_done(render_started_us);
  if (presents_on_refresh()) {
    frame_waiting = 1;
    return;
  }
  if (!counted) {
    layer_waiting_for_game = 1;
    return;
  }
  update_screen();
  if (counted) count_frame();
}

static int presents_on_refresh(void) {
  if (ui_game_board_showing() || !vsync_steady_50hz()) return 0;
  return scene_follows_refresh(ui_animation_scene(), frame_render_us + last_blit_us,
    vsync_period_us());
}

static int game_refresh(uint32_t *count) {
  if (!presents_on_refresh()) return 0;
  *count = shown_refresh;
  return 1;
}

static void present_on_refresh(void) {
  if (framebuffers < WANTED_FRAMEBUFFERS) wait_for_present_phase();
  const uint32_t seen = present_waiting_frame() ? last_present_refresh : vsync_count();
  shown_refresh = vsync_wait_after(seen, REFRESH_WAIT_MS);
}

static void wait_for_present_phase(void) {
  if (!frame_waiting) return;
  const uint32_t since_us = vsync_since_us();
  if (since_us < PRESENT_PHASE_US) usleep(PRESENT_PHASE_US - since_us);
}

static int present_waiting_frame(void) {
  if (!frame_waiting) return 0;
  frame_waiting = 0;
  update_screen();
  count_frame();
  return 1;
}

static void update_screen(void) {
  frame_blit_us = present_layer();
  blit_us_total += frame_blit_us;
  blits_timed++;
}

static uint32_t present_layer(void) {
  wait_for_back_buffer();
  last_present_refresh = vsync_count();
  presented_once = 1;
  layer_waiting_for_game = 0;
  last_present_index = framebuffer_index();
  const uint64_t started_us = monotonic_us();
  const int result = ygp_layer_updateScreen();
  last_blit_us = (uint32_t)(monotonic_us() - started_us);
  if (vsync_count() != last_present_refresh) late_blits++;
  note_present_result(result);
  return last_blit_us;
}

static void note_present_result(int result) {
  static int was_failing;
  const int failed = present_failed(result, last_blit_us);
  if (failed != was_failing) {
    printf("FREETVBOXD UI PRESENT %s RC=%d BLIT_US=%u\n", failed ? "FAILING" : "RECOVERED", result,
      last_blit_us);
  }
  was_failing = failed;
  present_health_note(&present_health, failed, (uint32_t)monotonic_ms());
}

static void wait_for_back_buffer(void) {
  refresh_framebuffers();
  const struct present_clock clock = {
    .framebuffers = framebuffers,
    .period_us = vsync_period_us(),
    .since_vsync_us = vsync_since_us(),
    .refresh = vsync_count(),
    .presented = presented_once,
    .last_present_refresh = last_present_refresh,
    .blit_us = last_blit_us,
  };
  if (present_waits_for_refresh(&clock)) vsync_wait_after(clock.refresh, REFRESH_WAIT_MS);
  if (framebuffers < WANTED_FRAMEBUFFERS || last_present_index < 0) return;
  if (!wait_for_flip()) stale_buffers++;
}

static int wait_for_flip(void) {
  const int64_t give_up_us = monotonic_us() + FLIP_WAIT_US;
  while (!flipped_since_last_present()) {
    if (monotonic_us() >= give_up_us) return 0;
    usleep(FLIP_POLL_US);
  }
  return 1;
}

static int flipped_since_last_present(void) {
  const int32_t count = read_framebuffers().count;
  return framebuffer_index_moved(framebuffer_index(), last_present_index, count);
}

static int32_t framebuffer_index(void) {
  return (int32_t)maker_word(MAKER_HD_FRAMEBUFFER_INDEX);
}

static void present_layer_left_by_game(void) {
  if (!layer_waiting_for_game) return;
  const int board_carries_layer = ui_game_board_showing() &&
    monotonic_ms() - board_presented_ms < BOARD_LAYER_HOLD_MS;
  if (!board_carries_layer) present_layer();
}

static void note_frame_shown(uint64_t started_us) {
  frame_copy_us = 0;
  frame_blit_us = 0;
  note_render_done(started_us);
  count_frame();
}

static void note_render_done(uint64_t started_us) {
  frame_render_us = (uint32_t)(monotonic_us() - started_us);
  const uint32_t render_ms = frame_render_us / 1000;
  render_ms_total += render_ms;
  if (render_ms > render_ms_longest) render_ms_longest = render_ms;
}

static void log_health_when_due(void) {
  static uint32_t next_health_ms;
  const uint32_t now = monotonic_ms();
  if (!next_health_ms) next_health_ms = now + PROCESS_HEALTH_FIRST_MS;
  if ((int32_t)(now - next_health_ms) < 0) return;
  next_health_ms = now + PROCESS_HEALTH_INTERVAL_MS;
  struct process_health health;
  if (process_health_read(&health)) return;
  lv_mem_monitor_t memory;
  lv_mem_monitor(&memory);
  char line[160];
  if (process_health_format(&health, (unsigned long)(memory.total_size - memory.free_size), line,
    sizeof line)) return;
  printf("%s\n", line);
}

static void collect_status(struct ui_status *status) {
  memset(status, 0, sizeof *status);
  if (read_tuners) read_tuners(status->tuners, UI_TUNERS);
  snprintf(status->version, sizeof status->version, "%s", version_text);
  read_lan_address(status->address, sizeof status->address);
  network_copy(&status->network);
  if (status->network.address[0]) {
    snprintf(status->address, sizeof status->address, "%s", status->network.address);
  }
  read_clock(status);
  read_disk(status);
  sensors_copy(&status->sensors);
  tv_cec_copy_reply(&status->sensors.cec_reply, status->sensors.cec_name,
    sizeof status->sensors.cec_name);
  guide_copy_status(&status->guide);
  channel_scan_copy(&status->channel_scan);
  signal_check_copy(&status->signal);
  status->checking = sensors_checking();
  speed_test_copy(&status->speed);
  status->recordings_in_progress = recordings_in_progress();
  status->recording_due = recording_due();
  outside_stream_channels(0, status->outside_stream, sizeof status->outside_stream);
  outside_stream_channels(1, status->outside_app_stream, sizeof status->outside_app_stream);
}

static int recordings_in_progress(void) {
  return library_recordings_now();
}

static int recording_due(void) {
  return schedule_recording_due((int64_t)time(NULL), RESTART_DUE_SECONDS);
}

static void update_guide(void) {
  guide_update_now();
}

static int check_status(void) {
  return signal_check_start();
}

static void restart_box(void) {
  restart_now();
}

static enum box_control_answer restart_now(void) {
  const struct restart_facts facts = {recordings_in_progress(), recording_due(),
    channel_scan_running()};
  const enum box_control_answer answer = box_control_restart(&facts);
  if (answer != BOX_CONTROL_OK) {
    ui_show_message(box_control_restart_refusal(answer));
    return answer;
  }
  if (standing_by) return box_restart() ? BOX_CONTROL_FAILED : BOX_CONTROL_OK;
  restarting_box = 1;
  ui_show_restarting();
  lv_refr_now(NULL);
  apply_overlay();
  present_layer();
  if (!box_restart()) return BOX_CONTROL_OK;
  restarting_box = 0;
  ui_restart_failed();
  return BOX_CONTROL_FAILED;
}

static void handle_codes(void) {
  struct remote_signal signal;
  while (remote_pop_button(&signal, settings_screen_capturing_button)) {
    const uint32_t code = signal.code;
    if (remote_code_is_other_remote(code) && !other_remote_wanted(code)) continue;
    last_input_ms = (uint32_t)monotonic_ms();
    if (remote_code_is_release(code)) {
      if (!standing_by) ui_games_handle_play_release(remote_translate(code));
      continue;
    }
    if (remote_code_is_pad(code) && (standing_by || pad_key_goes_to_game(code))) continue;
    if (!ui_message_holds_key(key_of_signal(&signal))) note_use();
    remote_pressed_at = monotonic_seconds();
    remote_was_pressed = 1;
    if (leaves_install_stopped()) continue;
    if (settings_screen_capturing_button()) {
      take_captured_button(&signal);
      continue;
    }
    if (standing_by && remote_learning()) {
      if (!remote_signal_is_no_button(&signal)) toggle_standby();
      continue;
    }
    if (!remote_learning()) {
      const enum key_source source = key_source_of(code);
      const enum ui_key key = key_of_signal(&signal);
      if (signal.infrared && remote_button_held(key, signal.repeated, signal.at_ms)) continue;
      const int accepted = key_dedupe_accept(&last_key, key, source, &signal);
      log_bluetooth_key(key, source, &signal, accepted);
      if (!accepted) continue;
      if (signal.infrared && !infrared_hold_accept(&infrared_hold, key, &signal)) continue;
      log_extra_button(key, code);
      if (switches_tv_to_box(code, key)) tv_cec_note_own_key();
      ui_games_note_press_source(source == KEY_SOURCE_BLUETOOTH);
      key_repeated = signal.repeated || (signal.infrared && infrared_hold.held);
      handle_key(key);
      continue;
    }
    if (remote_learning_cancels(code)) {
      key_dedupe_accept(&last_key, remote_translate(code), key_source_of(code), &signal);
      settings_screen_cancel_remote_setup("key");
      continue;
    }
    const int finished = remote_learn_code(code);
    if (finished) {
      settings_screen_forget_reused_buttons();
      ui_show_home();
      apply_welcome();
    }
    else settings_screen_show_learning(remote_code_is_key(code));
  }
  const enum ui_key late = infrared_hold_late_press(&infrared_hold, monotonic_ms());
  if (late == UI_KEY_NONE) return;
  key_repeated = 0;
  handle_key(late);
}

static enum ui_key key_of_signal(const struct remote_signal *signal) {
  const enum ui_key key = remote_translate(signal->code);
  if (key != UI_KEY_NONE || !signal->infrared) return key;
  return remote_button_extra_key(signal->code);
}

static int other_remote_wanted(uint32_t code) {
  if (settings_screen_capturing_button()) return 1;
  return !remote_learning() && remote_button_extra_key(code) != UI_KEY_NONE;
}

static void log_bluetooth_key(enum ui_key key, enum key_source source,
  const struct remote_signal *signal, int accepted) {
  if (accepted && (source != KEY_SOURCE_BLUETOOTH || signal->repeated)) return;
  printf("FREETVBOXD KEY %s=%s AT_MS=%lld USED=%d\n", source == KEY_SOURCE_BLUETOOTH ? "BLUETOOTH"
    : source == KEY_SOURCE_INFRARED ? "INFRARED" : "TV_REMOTE", bt_keymap_log_name(key),
    (long long)signal->at_ms, accepted);
}

static void log_extra_button(enum ui_key key, uint32_t code) {
  if (key < UI_KEY_EXTRA_1 || key > UI_KEY_EXTRA_8) return;
  printf("FREETVBOXD REMOTE EXTRA_BUTTON=%d CODE=%x\n", (int)(key - UI_KEY_EXTRA_1) + 1, code);
}

static void take_captured_button(const struct remote_signal *signal) {
  const enum ui_key key = key_of_signal(signal);
  key_dedupe_accept(&last_key, key, key_source_of(signal->code), signal);
  settings_screen_capture_button(&(struct button_press){
    .code = signal->code, .key = key, .infrared = signal->infrared, .repeated = signal->repeated,
    .at_ms = signal->at_ms,
  });
}

static void note_pad_use(void) {
  if (!game_pad_newly_pressed(bluetooth_pad_buttons(), &pad_buttons_held)) return;
  if (!standing_by && ui_game_playing()) display_note_use();
}

static int pad_key_goes_to_game(uint32_t code) {
  return ui_game_file_showing() && remote_translate(code) != UI_KEY_MENU;
}

static int switches_tv_to_box(uint32_t code, enum ui_key key) {
  const int bluetooth = remote_code_is_key(code) && !remote_code_is_tv_key(code);
  const int own_remote = bluetooth || code == remote_fetch_code(key);
  return own_remote && key != UI_KEY_NONE && key != UI_KEY_POWER && !volume_handles(key);
}

static enum key_source key_source_of(uint32_t code) {
  if (remote_code_is_tv_key(code)) return KEY_SOURCE_TV_REMOTE;
  return remote_code_is_key(code) ? KEY_SOURCE_BLUETOOTH : KEY_SOURCE_INFRARED;
}

static void handle_key(enum ui_key key) {
  key_pressed_since_start = 1;
  if (restarting_box || show_updating_on_key()) return;
  if (key == UI_KEY_POWER) {
    if (power_key_counts(standing_by, monotonic_ms() - keys_read_since_ms)) toggle_standby();
    else printf("FREETVBOXD POWER IGNORED CAUSE=just-started\n");
    return;
  }
  if (standing_by) {
    if (wakes_from_standby(key)) toggle_standby();
    return;
  }
  if (ui_message_holds_key(key)) return;
  if (ui_still_there_take_key(key, key_repeated)) {
    kids_menu_note_key(monotonic_seconds());
    return;
  }
  if (sleep_countdown_seconds) {
    keep_watching();
    return;
  }
  if (no_use_countdown_seconds) {
    stay_on();
    return;
  }
  if (ui_screensaver_take_key(key)) return;
  if (!volume_handles(key) && ui_player_stopped_take_key(key)) return;
  if (!volume_handles(key) && kids_take_key(key)) return;
  if (key == UI_KEY_MIC) {
    voice_actions_mic_pressed();
    return;
  }
  if (!volume_handles(key)) {
    if (key_repeated && ui_welcome_page_showing()) return;
    ui_apply_key(key);
    return;
  }
  int level = 0;
  int muted = 0;
  volume_press(key, &level, &muted);
  ui_show_volume(level, muted);
}

static int wakes_from_standby(enum ui_key key) {
  return key != UI_KEY_NONE && key != UI_KEY_VOLUME_UP && key != UI_KEY_VOLUME_DOWN &&
    key != UI_KEY_MUTE;
}

void display_refresh_schedule(void) {
  guide_refresh_marks();
  schedule_refresh();
}

void display_request_wake(void) {
  wake_requested = 1;
}

void display_request_tv_off_standby(void) {
  tv_off_standby_requested = 1;
}

void display_request_tv_wake(void) {
  tv_wake_requested = 1;
}

void display_note_use(void) {
  use_noted = 1;
}

void display_set_standby_after(int minutes) {
  settings_set_standby_after_minutes(minutes);
  no_use_start(&no_use, settings_standby_after_minutes(), monotonic_seconds());
  hide_no_use_countdown();
}

void display_request_intro(void) {
  intro_requested = 1;
}

void display_request_kids_intro(int animation) {
  kids_intro_wanted = animation;
  kids_intro_requested = 1;
}

void display_request_still_there_times(const struct ui_still_there_times *times) {
  still_there_wanted.quiet_seconds = times->quiet_seconds;
  still_there_wanted.wait_seconds = times->wait_seconds;
  still_there_requested = 1;
}

static enum game_display present_game_frame(void) {
  if (!ui_game_file_showing()) {
    game_picture_release();
    game_by_hardware = 0;
    if (ui_game_board_showing()) return present_board_frame();
    board_owns_layer = 0;
    return GAME_HIDDEN;
  }
  struct game_frame frame;
  if (!layer_memory || !games_frame(&frame)) return GAME_WAITING;
  const uint64_t started_us = monotonic_us();
  struct game_rect shown = game_screen_rect(screen_width, screen_height, frame.width,
    frame.height, frame.pixel_width, frame.pixel_height);
  game_by_hardware = show_game_by_hardware(&frame, &shown);
  if (!game_by_hardware) show_game_by_cpu(&frame, &shown);
  show_kids_warning_over_game();
  present_layer();
  dirty_px_total += (uint64_t)shown.width * (uint64_t)shown.height;
  note_frame_shown(started_us);
  return GAME_SHOWN;
}

static enum game_display present_board_frame(void) {
  struct ui_board_place place;
  if (!layer_memory || !games_board_playing(&place)) return GAME_WAITING;
  const uint32_t refresh = vsync_count();
  games_board_refresh(refresh);
  if (refresh == board_refresh_tried) return GAME_WAITING;
  board_refresh_tried = refresh;
  struct game_board_frame frame;
  if (!games_board_frame(&frame, refresh, board_frame_due)) return GAME_WAITING;
  const uint64_t copy_started_us = monotonic_us();
  copy_board_frame(&frame, &place);
  show_kids_warning_over_game();
  games_board_frame_done();
  board_owns_layer = 1;
  const uint32_t copy_us = (uint32_t)(monotonic_us() - copy_started_us);
  const uint32_t blit_us = present_layer();
  board_presented_ms = monotonic_ms();
  dirty_px_total += (uint64_t)frame.width * (uint64_t)frame.height;
  note_board_frame(frame.render_us, copy_us, blit_us);
  return GAME_SHOWN;
}

static int board_frame_due(void) {
  return vsync_count() == board_refresh_tried && vsync_since_us() < BOARD_WAIT_US;
}

static void wait_for_board_refresh(void) {
  const uint32_t refresh = vsync_wait_after(board_refresh_tried, REFRESH_WAIT_MS);
  handle_codes();
  games_board_refresh(refresh);
}

static void copy_board_frame(const struct game_board_frame *frame,
  const struct ui_board_place *place) {
  const int rows = frame->height < place->height ? frame->height : place->height;
  const int columns = frame->width < place->width ? frame->width : place->width;
  const int fits = place->x >= 0 && place->y >= 0 && place->x + columns <= screen_width &&
    place->y + rows <= screen_height;
  if (!fits) return;
  const size_t row_bytes = (size_t)columns * sizeof frame->pixels[0];
  for (int y = 0; y < rows; y++) {
    uint32_t *target = (uint32_t *)(layer_memory + (size_t)(place->y + y) * layer_pitch) +
      place->x;
    memcpy(target, frame->pixels + (size_t)y * (size_t)frame->width, row_bytes);
  }
}

static void note_board_frame(uint32_t render_us, uint32_t copy_us, uint32_t blit_us) {
  frame_render_us = render_us;
  frame_copy_us = copy_us;
  frame_blit_us = blit_us;
  blit_us_total += blit_us;
  blits_timed++;
  const uint32_t render_ms = render_us / 1000;
  render_ms_total += render_ms;
  if (render_ms > render_ms_longest) render_ms_longest = render_ms;
  count_frame();
  frame_copy_us = 0;
}

static uint32_t loop_sleep_ms(enum game_display game) {
  if (game == GAME_SHOWN) return GAME_SHOWN_SLEEP_MS;
  return game == GAME_WAITING ? GAME_LOOP_SLEEP_MS : LOOP_SLEEP_MS;
}

static int show_game_by_hardware(const struct game_frame *frame, struct game_rect *shown) {
  const enum game_system system = games_playing_system();
  const int fill = settings_game_fill() && game_system_fills(system);
  const int backdrop = settings_game_backdrop() && game_system_has_backdrop(system);
  if (!fill && !backdrop) return 0;
  const struct game_rect placed = fill ? game_screen_fill_rect(screen_width, screen_height,
    frame->width, frame->height, frame->pixel_width, frame->pixel_height) : *shown;
  const struct game_picture_target target = {layer, screen_width, screen_height};
  if (game_picture_show(&target, frame, &placed, backdrop)) return 0;
  *shown = placed;
  shown_by_cpu = (struct game_rect){0};
  return 1;
}

static void show_game_by_cpu(const struct game_frame *frame, const struct game_rect *rect) {
  clear_layer_when_game_moves(rect);
  game_screen_scale(layer_memory, layer_pitch, rect, frame->pixels, frame->width, frame->height);
}

static void clear_layer_when_game_moves(const struct game_rect *rect) {
  if (!memcmp(&shown_by_cpu, rect, sizeof shown_by_cpu)) return;
  shown_by_cpu = *rect;
  for (int y = 0; y < screen_height; y++) {
    uint32_t *row = (uint32_t *)(layer_memory + (size_t)y * layer_pitch);
    for (int x = 0; x < screen_width; x++) row[x] = 0xff000000U;
  }
}

static void apply_intro_request(void) {
  if (!intro_requested) return;
  intro_requested = 0;
  ui_start_intro(0);
}

static void apply_kids_intro_request(void) {
  if (!kids_intro_requested) return;
  kids_intro_requested = 0;
  const int refused = standing_by || ui_kids_try_intro(kids_intro_wanted);
  kids_intro_frames_wanted = !refused;
  if (refused) printf("FREETVBOXD KIDS INTRO SPEED REFUSED\n");
}

static void apply_still_there_request(void) {
  if (!still_there_requested) return;
  still_there_requested = 0;
  const struct ui_still_there_times times = {still_there_wanted.quiet_seconds,
    still_there_wanted.wait_seconds};
  ui_still_there_set_test_times(&times);
  printf("FREETVBOXD STILL_THERE TEST QUIET_S=%d WAIT_S=%d\n", times.quiet_seconds,
    times.wait_seconds);
}

static void log_still_there(enum ui_still_there_step step, const char *game, int seconds) {
  static const char *const steps[] = {"SHOWN", "ANSWERED", "CLOSED"};
  static const char *const measures[] = {"QUIET_S", "AFTER_S", "WAITED_S"};
  printf("FREETVBOXD STILL_THERE %s GAME=%s %s=%d\n", steps[step], game, measures[step], seconds);
}

static void step_animations(void) {
  const uint64_t started_us = monotonic_us();
  lv_anim_refr_now();
  frame_step_us += (uint32_t)(monotonic_us() - started_us);
  if (!ui_kids_intro_moving()) frame_step_us = 0;
  if (!ui_kids_intro_showing()) report_kids_intro();
}

static void draw_panel_each_refresh(void) {
  if (!scene_is_panel(ui_animation_scene()) || !presents_on_refresh()) return;
  lv_timer_ready(lv_display_get_refr_timer(lv_display_get_default()));
}

static void note_kids_intro_frame(void) {
  if (!ui_kids_intro_moving()) return;
  kids_intro_sound_note_frame(ui_kids_intro_drawn_ms());
  const struct kids_intro_cost cost = {frame_step_us, frame_render_us, frame_blit_us};
  frame_step_us = 0;
  kids_intro_speed_note(&kids_intro_speed, ui_kids_intro_playing_name(), ui_kids_intro_at_ms(),
    cost);
}

static void report_kids_intro(void) {
  static char line[1024];
  if (!kids_intro_speed.count) return;
  if (kids_intro_speed_summary(&kids_intro_speed, line, sizeof line)) printf("%s\n", line);
  for (int i = 0; kids_intro_frames_wanted && i < kids_intro_speed.count;) {
    i = kids_intro_speed_frames(&kids_intro_speed, i, line, sizeof line);
    printf("%s\n", line);
  }
  kids_intro_frames_wanted = 0;
  kids_intro_speed.count = 0;
}

void display_run_blit_experiment(const struct spike_state *state, char *out, size_t size) {
  pthread_mutex_lock(&blit_lock);
  if (blit_request.out) {
    pthread_mutex_unlock(&blit_lock);
    snprintf(out, size, "BLIT REFUSED reason=experiment_running\n");
    return;
  }
  blit_request = (struct blit_request){*state, out, size, 0};
  struct timespec deadline;
  clock_gettime(CLOCK_REALTIME, &deadline);
  deadline.tv_sec += BLIT_WAIT_SECONDS;
  int waited = 0;
  while (!blit_request.done && waited != ETIMEDOUT) {
    waited = pthread_cond_timedwait(&blit_done, &blit_lock, &deadline);
  }
  if (!blit_request.done) snprintf(out, size, "BLIT TIMEOUT waiting_for_ui_thread=1\n");
  blit_request = (struct blit_request){0};
  pthread_mutex_unlock(&blit_lock);
}

static void apply_blit_experiment(void) {
  pthread_mutex_lock(&blit_lock);
  if (!blit_request.out || blit_request.done) {
    pthread_mutex_unlock(&blit_lock);
    return;
  }
  struct spike_state state = blit_request.state;
  state.standing_by = state.standing_by || standing_by;
  state.layer_hidden = layer_hidden;
  const struct nexus_layer target = {layer, layer_memory, layer_pitch, screen_width, screen_height};
  nexus_experiment_blit(&state, &target, blit_request.out, blit_request.size);
  lv_obj_invalidate(lv_screen_active());
  lv_obj_invalidate(lv_layer_top());
  lv_obj_invalidate(lv_layer_sys());
  blit_request.done = 1;
  pthread_cond_signal(&blit_done);
  pthread_mutex_unlock(&blit_lock);
}

static void note_render_start(lv_event_t *event) {
  (void)event;
  render_started_us = monotonic_us();
  frame_copy_us = 0;
}

static void apply_wake_request(void) {
  if (!wake_requested) return;
  wake_requested = 0;
  if (standing_by) leave_standby(0);
}

static void apply_tv_requests(void) {
  if (tv_off_standby_requested) {
    tv_off_standby_requested = 0;
    if (!standing_by) follow_tv_into_standby();
  }
  if (!tv_wake_requested) return;
  tv_wake_requested = 0;
  if (!standing_by) return;
  standby_changed_ms = monotonic_ms();
  leave_standby(1);
  printf("FREETVBOXD STANDBY EXIT CAUSE=tv-chose-freetvbox\n");
}

static void follow_tv_into_standby(void) {
  standby_changed_ms = monotonic_ms();
  show_standby(STANDBY_CAUSE_TV_OFF, 0);
  printf("FREETVBOXD STANDBY CAUSE=tv-off\n");
}

static int show_updating_on_key(void) {
  if (!updates_installing()) return 0;
  if (standing_by) leave_standby(0);
  ui_show_updating();
  return 1;
}

static void apply_update_notices(void) {
  if (standing_by) return;
  if (kids_control() && !updates_installing()) return;
  if (updates_installing()) {
    display_output_cancel_trial();
    fixed_address_cancel_trial();
    ui_show_updating();
    return;
  }
  if (!ui_on_menu_screen()) return;
  char version[UI_TEXT];
  enum update_notice notice;
  if (key_pressed_since_start && updates_take_notice(&notice, version, sizeof version)) {
    show_update_notice(notice, version);
    return;
  }
  if (updates_prompt_due()) ui_offer_update();
}

static void show_update_notice(enum update_notice notice, const char *version) {
  char message[UI_LONG_TEXT];
  if (notice == UPDATE_NOTICE_ROLLED_BACK) {
    snprintf(message, sizeof message, "Update failed. Freetvbox restored to version %s.", version);
  }
  else if (notice == UPDATE_NOTICE_REVERTED) {
    snprintf(message, sizeof message, "Freetvbox restored to version %s.", version);
  }
  else snprintf(message, sizeof message, "Freetvbox updated to %s", version);
  ui_show_message(message);
}

static void answer_update(enum ui_update_answer answer) {
  if (answer == UI_UPDATE_ANSWER_INSTALL) updates_install_now();
  else updates_snooze_prompt();
}

static void toggle_standby(void) {
  const uint32_t now = monotonic_ms();
  if (standby_changed_ms && now - standby_changed_ms < STANDBY_REPEAT_IGNORE_MS) return;
  standby_changed_ms = now;
  if (standing_by) leave_standby(0);
  else enter_standby();
}

static void enter_standby(void) {
  show_standby(STANDBY_CAUSE_BOX, settings_tv_control());
}

static void show_standby(enum standby_cause cause, int turns_tv_off) {
  clear_sleep_timer();
  pending_follow_forget(&pending_follow);
  forget_agent_standby();
  hide_no_use_countdown();
  display_output_cancel_trial();
  fixed_address_cancel_trial();
  ui_leave_for_standby();
  ui_kids_close_questions();
  ui_kids_set_standby(1);
  if (kids_menu_note_standby()) printf("FREETVBOXD KIDS SAVE_FAILED\n");
  kids_step_wanted = 1;
  standing_by = 1;
  ui_set_screensaver_held(1);
  tv_cec_note_standby(cause);
  save_standby_cause(cause);
  durable_save_soon();
  apply_overlay();
  if (turns_tv_off) tv_cec_turn_off(TV_CEC_OFF_BEFORE_MUTE);
  sound_output_hold(SOUND_HOLD_STANDBY, 1);
  standby_entry = (struct standby_entry){.waits = 1, .entered = standby_entry.entered,
    .turns_tv_off = turns_tv_off, .since_ms = monotonic_ms()};
  enter_standby_when_stopped();
  update_standby_sync();
}

static void enter_standby_when_stopped(void) {
  const int stopped = player_is_stopped();
  const int64_t now = monotonic_ms();
  if (!standby_entry_due(&standby_entry, stopped, now)) return;
  const int vendor = yhw_board_enterFakeStandby();
  printf("FREETVBOXD STANDBY ENTER VENDOR_RC=%d PLAYER_STOPPED=%d WAITED_MS=%lld\n", vendor,
    stopped, (long long)(now - standby_entry.since_ms));
  display_output_rest(1);
  if (standby_entry.turns_tv_off) tv_cec_turn_off(TV_CEC_OFF_AFTER_MUTE);
}

static void resume_standby(void) {
  if (!update_standby_resume_wanted()) {
    update_standby_boot_done();
    return;
  }
  wait_for_hardware();
  standby_changed_ms = monotonic_ms();
  const enum standby_cause cause = saved_standby_cause();
  show_standby(cause, 0);
  update_standby_boot_done();
  printf("FREETVBOXD STANDBY RESUMED AFTER UPDATE CAUSE=%s\n",
    cause == STANDBY_CAUSE_TV_OFF ? "tv-off" : "box");
}

static void leave_standby(int woken_by_tv) {
  wake_screen();
  if (woken_by_tv) tv_cec_answer_tv_wake();
  else if (settings_tv_control()) tv_cec_turn_on();
}

static void wake_screen(void) {
  const int entered = standby_entry_end(&standby_entry);
  if (entered) display_output_rest(0);
  const int vendor = entered ? yhw_board_exitFakeStandby() : 0;
  sound_output_hold(SOUND_HOLD_STANDBY, 0);
  standing_by = 0;
  ui_set_screensaver_held(0);
  tv_cec_note_awake();
  save_standby_cause(STANDBY_CAUSE_NONE);
  note_use();
  kids_menu_note_key(monotonic_seconds());
  ui_show_home();
  if (remote_learning()) settings_screen_show_learning(0);
  ui_kids_set_standby(0);
  refresh_kids();
  apply_welcome();
  ui_welcome_page_guard_keys();
  lv_refr_now(NULL);
  apply_overlay();
  update_standby_sync();
  printf("FREETVBOXD STANDBY EXIT VENDOR_RC=%d ENTERED=%d\n", vendor, entered);
}

enum box_request_outcome display_run_request(enum box_request_kind kind, const void *input,
  void *output, int *result) {
  struct box_request request = {kind, input, output, 0, BOX_REQUEST_QUEUED};
  const enum box_request_outcome outcome = box_requests_run(&request, BOX_REQUEST_WAIT_MS);
  *result = request.result;
  return outcome;
}

static void apply_box_requests(void) {
  struct box_request *request;
  while ((request = box_requests_take())) box_requests_finish(request, run_box_request(request));
}

static int run_box_request(const struct box_request *request) {
  if (request->kind == BOX_REQUEST_POWER) return apply_power(request->input);
  if (request->kind == BOX_REQUEST_SETTINGS) return settings_screen_apply(request->input);
  if (request->kind == BOX_REQUEST_RESTART) return restart_now();
  if (request->kind == BOX_REQUEST_SLEEP_TIMER) {
    return apply_sleep_request(request->input, request->output);
  }
  if (request->kind == BOX_REQUEST_REMINDERS) return apply_reminder_request(request->output);
  if (request->kind == BOX_REQUEST_FAVOURITES) return apply_favourites_request(request->output);
  if (request->kind == BOX_REQUEST_WATCH) return apply_watch(request->input, request->output);
  if (request->kind == BOX_REQUEST_PARENTAL) return settings_screen_apply_parental(request->input);
  if (request->kind == BOX_REQUEST_KIDS) return apply_kids_request(request->output);
  if (request->kind == BOX_REQUEST_AGENT) return apply_agent(request->output);
  return -1;
}

static int apply_power(const struct power_request *request) {
  const struct power_plan plan = power_plan_for(standing_by, request, settings_tv_control());
  if (plan.step == POWER_STAY) return 0;
  standby_changed_ms = monotonic_ms();
  if (plan.step == POWER_GO_TO_STANDBY) {
    show_standby(STANDBY_CAUSE_BOX, plan.switch_tv);
    printf("FREETVBOXD STANDBY CAUSE=api TV=%d\n", plan.switch_tv);
    return 1;
  }
  wake_screen();
  if (plan.switch_tv) tv_cec_turn_on();
  printf("FREETVBOXD STANDBY EXIT CAUSE=api TV=%d\n", plan.switch_tv);
  return 1;
}

static enum box_control_answer apply_sleep_request(const struct sleep_request *request,
  struct sleep_state *state) {
  if (request->action == BOX_CONTROL_SET && standing_by) return BOX_CONTROL_STANDING_BY;
  if (request->action == BOX_CONTROL_SET) set_sleep_timer(request->minutes);
  if (request->action == BOX_CONTROL_CLEAR) clear_sleep_timer();
  state->minutes = sleep_timer.minutes;
  state->minutes_left = sleep_timer_minutes_left(&sleep_timer, monotonic_seconds());
  return BOX_CONTROL_OK;
}

static enum box_control_answer apply_reminder_request(struct reminder_request *request) {
  enum box_control_answer answer = BOX_CONTROL_OK;
  if (request->action == BOX_CONTROL_SET) {
    struct ui_reminder added = request->reminder;
    fill_channel_uuid(&added);
    const int problem = reminders_add(&added);
    answer = problem == 1 ? BOX_CONTROL_FULL : problem ? BOX_CONTROL_FAILED : BOX_CONTROL_OK;
    printf("FREETVBOXD REMINDER ADD START=%lld CHANNEL=%d RESULT=%d BY=api\n",
      (long long)added.start, added.channel_number, problem);
  }
  if (request->action == BOX_CONTROL_CLEAR) {
    answer = cancel_reminder_by_event(request->reminder.event_id);
  }
  request->count = copy_reminders(request->list);
  return answer;
}

static enum box_control_answer cancel_reminder_by_event(uint32_t event_id) {
  struct ui_reminder copied[UI_REMINDER_LIMIT];
  const int count = reminders_copy(copied, UI_REMINDER_LIMIT);
  for (int i = 0; i < count; i++) {
    if (copied[i].event_id != event_id) continue;
    return reminders_cancel(&copied[i]) ? BOX_CONTROL_FAILED : BOX_CONTROL_OK;
  }
  return BOX_CONTROL_NOT_FOUND;
}

static int copy_reminders(struct ui_reminder *list) {
  const int count = reminders_copy(list, UI_REMINDER_LIMIT);
  for (int i = 0; i < count; i++) {
    const int number = channel_number_now(&list[i]);
    if (number >= 0) list[i].channel_number = number;
  }
  return count;
}

static enum box_control_answer apply_favourites_request(struct favourites_request *request) {
  const enum box_control_answer answer = request->action == BOX_CONTROL_SET
    ? replace_favourites(request->picks, request->count)
    : BOX_CONTROL_OK;
  request->listed = list_favourites(request->list);
  return answer;
}

static void drop_empty_favourite_filters(void);
static int favourites_of_kind(int radio);

static enum box_control_answer replace_favourites(const struct favourite_pick *picks, int count) {
  static struct ui_channel chosen[FAVOURITES_LIMIT];
  int chosen_count = 0;
  for (int i = 0; i < count; i++) {
    const struct ui_channel *channel = channel_picked(&picks[i]);
    if (!channel) return BOX_CONTROL_NOT_FOUND;
    if (!already_chosen(chosen, chosen_count, channel->uuid)) chosen[chosen_count++] = *channel;
  }
  const int failed = favourites_replace(chosen, chosen_count);
  printf("FREETVBOXD FAVOURITES REPLACED COUNT=%d FAILED=%d BY=api\n", count, failed);
  favourites_apply(library_view.channels, library_view.channel_count);
  drop_empty_favourite_filters();
  show_channels();
  return failed ? BOX_CONTROL_FAILED : BOX_CONTROL_OK;
}

static int list_favourites(struct favourite_channel *list) {
  int listed = 0;
  for (int i = 0; i < library_view.channel_count; i++) {
    const struct ui_channel *channel = &library_view.channels[i];
    const int rank = channel->favourite;
    if (rank <= 0 || rank > FAVOURITES_LIMIT) continue;
    struct favourite_channel *entry = &list[rank - 1];
    entry->number = channel->number;
    snprintf(entry->name, sizeof entry->name, "%s", channel->name);
    snprintf(entry->uuid, sizeof entry->uuid, "%s", channel->uuid);
    entry->radio = channel->radio;
    if (rank > listed) listed = rank;
  }
  return listed;
}

static int already_chosen(const struct ui_channel *chosen, int count, const char *uuid) {
  for (int i = 0; i < count; i++) if (uuid[0] && !strcmp(chosen[i].uuid, uuid)) return 1;
  return 0;
}

static const struct ui_channel *channel_picked(const struct favourite_pick *pick) {
  if (!pick->uuid[0]) return channel_numbered(pick->number);
  for (int i = 0; i < library_view.channel_count; i++) {
    if (!strcmp(library_view.channels[i].uuid, pick->uuid)) return &library_view.channels[i];
  }
  return NULL;
}

static const struct ui_channel *channel_numbered(int number) {
  for (int i = 0; i < library_view.channel_count; i++) {
    if (library_view.channels[i].number == number) return &library_view.channels[i];
  }
  return NULL;
}

static enum box_control_answer apply_watch(const struct watch_request *request, int *woke) {
  if (install_holding) return BOX_CONTROL_INSTALLING;
  if (lists_held()) release_lists_for_watching();
  const int target = watch_target(request);
  if (target < 0) return BOX_CONTROL_NOT_FOUND;
  refresh_kids();
  const enum ui_kids_refusal refusal = !kids_control() ? UI_KIDS_ALLOWED
    : kids_gate_watch(&kids_gate, request->kind,
      request->kind == WATCH_CHANNEL ? channel_index_numbered(target) : target);
  if (kids_make_way(refusal)) {
    printf("FREETVBOXD KIDS WATCH_REFUSED REASON=%d BY=api\n", (int)refusal);
    return BOX_CONTROL_KIDS_MENU;
  }
  const struct power_request wake = {POWER_WANTED_ON, request->tv_wanted};
  *woke = standing_by && apply_power(&wake);
  if (!*woke) switch_tv_for_watching(request->tv_wanted);
  forget_agent_standby();
  note_use();
  if (request->kind == WATCH_RECORDING) {
    ui_watch_recording_from_web(target);
    return BOX_CONTROL_OK;
  }
  return ui_watch_channel(target) ? BOX_CONTROL_OK : BOX_CONTROL_NOT_FOUND;
}

static int watch_target(const struct watch_request *request) {
  if (request->kind == WATCH_RECORDING) {
    for (int i = 0; i < shown_recording_count; i++) {
      if (!strcmp(shown_recordings[i].uuid, request->uuid)) return i;
    }
    return -1;
  }
  for (int i = 0; i < library_view.channel_count; i++) {
    const struct ui_channel *channel = &library_view.channels[i];
    const int same = request->uuid[0] ? !strcmp(channel->uuid, request->uuid)
      : channel->number == request->number;
    if (same) return channel->number;
  }
  return -1;
}

static void switch_tv_for_watching(int tv_wanted) {
  if (tv_wanted && settings_tv_control()) tv_cec_turn_on();
}

static int apply_agent(struct agent_request *request) {
  const enum ui_agent_answer admission = agent_api_admission(request->caller);
  if (admission != UI_AGENT_OK) {
    printf("FREETVBOXD AGENT ACTION=%d ANSWER=%d\n", (int)request->action, (int)admission);
    return (int)admission;
  }
  refresh_kids();
  const struct ui_agent_box box = agent_box();
  enum ui_agent_answer answer = UI_AGENT_OK;
  if (request->action == AGENT_PLAY) answer = agent_play(request);
  if (request->action == AGENT_PLAYBACK) answer = ui_agent_control(&request->playback, &box);
  if (request->action == AGENT_PRESS_KEY) answer = ui_agent_press(request->key, &box);
  if (request->action == AGENT_SHOW_MESSAGE) {
    answer = ui_agent_message(request->by, request->text, request->seconds, &box);
  }
  if (request->action == AGENT_COPY_SCREEN) answer = ui_agent_may(UI_AGENT_PICTURE, &box);
  if (request->action == AGENT_COPY_SCREEN && answer == UI_AGENT_OK) {
    answer = copy_screen(&request->copy);
  }
  if (request->action == AGENT_STANDBY && box.installing) answer = UI_AGENT_IS_UPDATING;
  else if (request->action == AGENT_STANDBY) {
    request->standby_seconds = stand_by_for_agent(request);
  }
  const int uses_box = request->action == AGENT_PLAY || request->action == AGENT_PLAYBACK ||
    request->action == AGENT_PRESS_KEY;
  if (uses_box && answer == UI_AGENT_OK) note_use();
  describe_for_agent(&request->state);
  if (request->action != AGENT_READ_STATE) {
    printf("FREETVBOXD AGENT ACTION=%d ANSWER=%d\n", (int)request->action, (int)answer);
  }
  return (int)answer;
}

static struct ui_agent_box agent_box(void) {
  return (struct ui_agent_box){
    .standing_by = standing_by, .kids_menu = kids_control(), .kids_unlocked = !kids_locked(),
    .installing = install_holding || updates_installing(),
  };
}

static enum ui_agent_answer agent_play(struct agent_request *request) {
  const struct agent_play_order *order = &request->play;
  const struct ui_agent_box box = agent_box();
  const enum ui_agent_answer refusal = ui_agent_may(UI_AGENT_PLAY, &box);
  if (refusal != UI_AGENT_OK) return refusal;
  if (lists_held()) release_lists_for_watching();
  const struct ui_agent_play wanted = {.kind = order->kind, .target = agent_play_target(order),
    .file = &order->file, .from_start = order->from_start, .by = request->by};
  const enum ui_agent_answer blocked = ui_agent_play_refusal(&wanted, &box);
  if (blocked != UI_AGENT_OK) return blocked;
  if (kids_make_way(UI_KIDS_NOT_CHOSEN)) return UI_AGENT_KIDS_MENU;
  const struct ui_agent_box cleared = agent_box();
  const enum ui_agent_answer still_blocked = ui_agent_play_refusal(&wanted, &cleared);
  if (still_blocked != UI_AGENT_OK) return still_blocked;
  const struct power_request wake = {POWER_WANTED_ON, order->tv_wanted};
  request->woke = standing_by && apply_power(&wake);
  if (!request->woke) switch_tv_for_watching(order->tv_wanted);
  if (kids_make_way(UI_KIDS_NOT_CHOSEN)) return UI_AGENT_KIDS_MENU;
  forget_agent_standby();
  return ui_agent_play(&wanted, request->woke, request->replaced, sizeof request->replaced);
}

static int agent_play_target(const struct agent_play_order *order) {
  if (order->kind == UI_AGENT_PLAY_GAME) return order->game;
  if (order->kind == UI_AGENT_PLAY_FILE) return 0;
  struct watch_request wanted = {
    .kind = order->kind == UI_AGENT_PLAY_CHANNEL ? WATCH_CHANNEL : WATCH_RECORDING,
  };
  snprintf(wanted.uuid, sizeof wanted.uuid, "%s", order->uuid);
  return watch_target(&wanted);
}

static int stand_by_for_agent(const struct agent_request *request) {
  if (standing_by) return 0;
  const int tv_wanted = request->play.tv_wanted;
  if (!agent_standby.ends_at) {
    snprintf(agent_standby_caller, sizeof agent_standby_caller, "%s", request->caller);
  }
  const struct agent_standby_facts facts = agent_standby_facts_now();
  const int seconds = agent_standby_ask(&agent_standby, &facts, tv_wanted);
  if (seconds) {
    count_down_for_agent();
    return seconds;
  }
  const struct power_request standby = {POWER_WANTED_STANDBY, tv_wanted};
  apply_power(&standby);
  return 0;
}

static struct agent_standby_facts agent_standby_facts_now(void) {
  return (struct agent_standby_facts){
    .now = monotonic_seconds(), .remote_pressed_at = remote_pressed_at,
    .plays = ui_shows_video() || ui_game_playing() ||
      ui_agent_screen_now() == UI_AGENT_SCREEN_PHOTOS,
    .sleep_countdown = sleep_countdown_seconds,
    .allowed = agent_api_admission(agent_standby_caller) == UI_AGENT_OK,
  };
}

static int count_down_for_agent(void) {
  if (!agent_standby.ends_at) return 0;
  const struct agent_standby_facts facts = agent_standby_facts_now();
  const enum agent_standby_step step = agent_standby_step(&agent_standby, &facts);
  if (step == AGENT_STANDBY_COUNTS) {
    show_no_use_countdown(agent_standby_seconds_left(&agent_standby, facts.now));
  }
  if (step != AGENT_STANDBY_DUE) return step == AGENT_STANDBY_COUNTS;
  const struct power_request standby = {POWER_WANTED_STANDBY, agent_standby.tv_wanted};
  forget_agent_standby();
  apply_power(&standby);
  return 1;
}

static void forget_agent_standby(void) {
  if (agent_standby_cancel(&agent_standby)) hide_no_use_countdown();
}

static enum ui_agent_answer copy_screen(struct agent_screen_copy *copy) {
  if (!layer_memory || (private_page_in_layer() && game_frame_showing())) return UI_AGENT_BUSY;
  if (!game_frame_showing()) lv_refr_now(NULL);
  const size_t row_bytes = (size_t)screen_width * 4;
  copy->pixels = malloc(row_bytes * (size_t)screen_height);
  if (!copy->pixels) return UI_AGENT_BUSY;
  for (int y = 0; y < screen_height; y++) {
    memcpy((uint8_t *)copy->pixels + (size_t)y * row_bytes,
      layer_memory + (size_t)y * layer_pitch, row_bytes);
  }
  copy->width = screen_width;
  copy->height = screen_height;
  copy->hidden = layer_hidden;
  return UI_AGENT_OK;
}

static void describe_for_agent(struct agent_state *state) {
  state->standing_by = standing_by;
  state->kids_menu = kids_control();
  state->kids_unlocked = !kids_locked();
  state->game_open = ui_game_playing() && !ui_game_cover_open();
  state->screen = kids_control() || standing_by ? "menu"
    : ui_agent_rule(ui_agent_screen_now())->place;
  state->sleep_minutes_left = sleep_timer_minutes_left(&sleep_timer, monotonic_seconds());
  state->pressed_seconds_ago = remote_was_pressed ? (int)(monotonic_seconds() - remote_pressed_at) : -1;
  ui_now_playing(&state->playing);
}

static void start_kids(void) {
  kids_menu_load(KIDS_MENU_FILE, KIDS_OPEN_FILE);
  kids_intro_turn_load(KIDS_INTRO_FILE);
  kids_pictures_use(KIDS_PICTURES_FOLDER);
  ui_set_game_gate(kids_allow_game);
  const struct ui_kids_handlers handlers = {
    .read_rules = kids_menu_copy, .read_saved = saved_kids_rules,
    .save_rules = save_kids_rules, .peek = peek_kids, .open = open_kids,
    .leave = leave_kids, .add_time = add_kids_time, .leave_needs_pin = kids_leave_needs_pin,
    .load_picture = kids_card_load, .next_intro = kids_intro_turn_next,
    .save_intro = settings_set_kids_intro, .intro_sound = &kids_intro_sound,
  };
  ui_set_kids_handlers(&handlers);
  if (release_abilities_write(&release_paths_on_box, version_text, ui_kids_available())) {
    printf("FREETVBOXD KIDS ABILITIES_SAVE_FAILED\n");
  }
}

static void peek_kids(struct ui_kids_state *state) {
  const struct ui_kids_moment moment = kids_moment();
  kids_menu_peek(&moment, state);
}

static int open_kids(void) {
  const int failed = !kids_usable() || kids_menu_open();
  refresh_kids();
  return failed;
}

static int leave_kids(void) {
  const int failed = kids_menu_leave();
  if (failed) printf("FREETVBOXD KIDS SAVE_FAILED\n");
  refresh_kids();
  return failed;
}

static int add_kids_time(int minutes) {
  const struct ui_kids_moment moment = kids_moment();
  const int refused = kids_menu_add_time(&moment, minutes);
  refresh_kids();
  return refused;
}

static void refresh_kids(void) {
  kids_step_wanted = 1;
  apply_kids();
}

static void apply_kids(void) {
  const int64_t now = monotonic_seconds();
  if (now == kids_stepped_at && !kids_step_wanted) return;
  kids_stepped_at = now;
  kids_step_wanted = 0;
  const enum ui_kids_phase before = kids_now.phase;
  const struct ui_kids_moment moment = kids_moment();
  kids_menu_step(kids_usable(), &moment, &kids_now);
  if (kids_now.phase != before) change_kids_phase(before);
  if (!kids_control()) return;
  if (moment.clock_known != kids_clock_known) {
    kids_clock_known = moment.clock_known;
    show_channels();
  }
  stop_refused_picture();
  ui_kids_show(&kids_now);
  if (standing_by) return;
  standby_at_bedtime(now);
}

static void change_kids_phase(enum ui_kids_phase before) {
  printf("FREETVBOXD KIDS PHASE=%d BEFORE=%d\n", (int)kids_now.phase, (int)before);
  const int controls = kids_control();
  ui_parental_leave_to_kids(controls);
  if (controls && (before == UI_KIDS_FULL_MENU || kids_now.phase != UI_KIDS_OPEN)) stop_for_kids();
  if (!controls) ui_kids_hide();
  show_channels();
}

static int kids_usable(void) {
  return ui_kids_available();
}

static int kids_locked(void) {
  return kids_usable() && kids_menu_locked();
}

static int kids_make_way(enum ui_kids_refusal refusal) {
  const enum kids_way way = kids_gate_from_outside(&kids_now, refusal);
  if (way == KIDS_LEAVES_FIRST) {
    stop_for_kids();
    leave_kids();
  }
  return way == KIDS_REFUSES;
}

static int kids_control(void) {
  return ui_kids_controls(kids_now.phase);
}

static struct ui_kids_moment kids_moment(void) {
  return (struct ui_kids_moment){
    .clock = (int64_t)time(NULL), .clock_known = saved_clock_showable(),
    .monotonic = monotonic_seconds(), .playing_seconds_left = seconds_left_playing(),
  };
}

static int seconds_left_playing(void) {
  if (ui_watching_recording()) {
    const int left = progress_length_shown - progress_position_shown;
    return progress_position_shown >= 0 && left > 0 ? left : 0;
  }
  const int index = channel_index_numbered(ui_watched_channel_number());
  if (index < 0) return 0;
  const int64_t left = shown_channels[index].now_stop - (int64_t)time(NULL);
  return left > 0 && left < INT32_MAX ? (int)left : 0;
}

static void stop_for_kids(void) {
  kids_stop_wanted = 0;
  ui_kids_stop();
  if (player_play_wanted()) stop_media();
}

static void stop_refused_for_kids(enum ui_kids_refusal refusal) {
  kids_stop_wanted = 0;
  ui_kids_stop_refused(refusal);
  if (player_play_wanted()) stop_media();
}

static void stop_refused_picture(void) {
  if (kids_stop_wanted) {
    stop_refused_for_kids(kids_start_refusal);
    return;
  }
  enum ui_kids_refusal refusal = UI_KIDS_ALLOWED;
  if (ui_watching_recording()) {
    for (int i = 0; i < shown_recording_count; i++) {
      char key[UI_LONG_TEXT * 2];
      recording_state_key(&shown_recordings[i], key, sizeof key);
      if (!strcmp(key, recording_key)) refusal = kids_recording_refusal(i);
    }
  }
  else if (ui_watching() || ui_live_behind_menu()) {
    refusal = kids_channel_refusal(channel_index_numbered(ui_watched_channel_number()));
  }
  if (refusal == UI_KIDS_ALLOWED) return;
  printf("FREETVBOXD KIDS PICTURE_STOPPED REASON=%d\n", (int)refusal);
  stop_refused_for_kids(refusal);
}

static void refuse_picture_for_kids(enum ui_kids_refusal refusal) {
  kids_start_refusal = refusal;
  player_request = player_stop();
  kids_stop_wanted = 1;
  kids_step_wanted = 1;
}

static enum ui_kids_refusal kids_channel_refusal(int index) {
  if (kids_now.phase != UI_KIDS_OPEN) return UI_KIDS_CLOSED;
  if (index < 0 || index >= library_view.channel_count) return UI_KIDS_NOT_CHOSEN;
  static struct ui_kids_rules rules;
  kids_menu_copy(&rules);
  struct ui_parental parental;
  parental_describe(1, &parental);
  const struct ui_channel *channel = &library_view.channels[index];
  enum ui_rating rating;
  const int programme_known = rating_now(channel->number, &rating);
  const struct ui_watch_subject subject = {parental_channel_blocked(channel->uuid), rating,
    channel->radio};
  return ui_kids_live_refusal(&rules, &parental, channel->uuid, subject, programme_known);
}

static enum ui_kids_refusal kids_recording_refusal(int index) {
  if (kids_now.phase != UI_KIDS_OPEN) return UI_KIDS_CLOSED;
  if (index < 0 || index >= shown_recording_count) return UI_KIDS_NOT_CHOSEN;
  static struct ui_kids_rules rules;
  kids_menu_copy(&rules);
  struct ui_parental parental;
  parental_describe(1, &parental);
  const struct ui_recording *recording = &shown_recordings[index];
  const struct ui_watch_subject subject = {parental_channel_blocked(recording->channel_uuid),
    ui_rating_checked(recording->rating), 0};
  return ui_kids_recording_refusal(&rules, &parental, recording->title, subject);
}

static int channel_index_numbered(int number) {
  for (int i = 0; number >= 0 && i < library_view.channel_count; i++) {
    if (library_view.channels[i].number == number) return i;
  }
  return -1;
}

static int rating_now(int channel_number, enum ui_rating *rating) {
  *rating = UI_RATING_NONE;
  const struct ui_guide_channel *listing = guide_channel_of(channel_number);
  if (!listing || !saved_clock_showable()) return 0;
  return ui_kids_programme_rating(&shown_guide->events[listing->first_event],
    listing->event_count, (int64_t)time(NULL), rating);
}

static int kids_refuse_media(enum ui_media media, int index) {
  if (!kids_control()) return 0;
  const enum ui_kids_refusal refusal = kids_gate_media(&kids_gate, media, index);
  if (refusal == UI_KIDS_ALLOWED) return 0;
  refuse_picture_for_kids(refusal);
  return 1;
}

static int hold_back_old_release(void) {
  if (!kids_locked() || !release_previous_lacks(&release_paths_on_box, RELEASE_ABILITY_KIDS_MENU)) {
    return 0;
  }
  const int dropped = release_drop_short_boots(&release_paths_on_box);
  printf("FREETVBOXD KIDS PREVIOUS_RELEASE_HELD SHORT_BOOTS_DROPPED=%d\n", dropped);
  return 1;
}

static int kids_allow_game(const char *game) {
  if (!kids_control()) return 1;
  static struct ui_kids_rules rules;
  kids_menu_copy(&rules);
  return kids_now.phase == UI_KIDS_OPEN && !kids_now.finishing &&
    ui_kids_game_refusal(&rules, game) == UI_KIDS_ALLOWED;
}

static int kids_take_key(enum ui_key key) {
  if (!kids_control()) return 0;
  kids_menu_note_key(monotonic_seconds());
  return ui_kids_take_key(key, monotonic_ms(), key_repeated);
}

static void standby_at_bedtime(int64_t now) {
  if (!kids_menu_standby_due(now + KIDS_ASK_INPUT_SECONDS)) {
    kids_input_asked = 0;
    return;
  }
  if (!kids_input_asked) tv_cec_ask_input();
  kids_input_asked = 1;
  if (!kids_menu_standby_due(now)) return;
  const int turns_tv_off = settings_tv_control() && tv_cec_shows_box();
  printf("FREETVBOXD KIDS BEDTIME_STANDBY TV=%d\n", turns_tv_off);
  standby_changed_ms = monotonic_ms();
  show_standby(STANDBY_CAUSE_BOX, turns_tv_off);
}

static enum kids_answer apply_kids_request(struct kids_request *request) {
  refresh_kids();
  enum kids_answer answer = kids_request_needs_pin(request) ? KIDS_PIN_NEEDED : KIDS_DONE;
  const struct ui_kids_moment moment = kids_moment();
  if (answer == KIDS_PIN_NEEDED) return answer;
  if (request->action == KIDS_MAKE_WAY && kids_make_way(UI_KIDS_NOT_CHOSEN)) {
    answer = KIDS_LOCKED;
  }
  if (request->action == KIDS_CHANGE) answer = change_kids(&request->patch);
  if (request->action == KIDS_OPEN) {
    answer = !kids_usable() || kids_menu_open() ? KIDS_NOT_NOW : KIDS_DONE;
  }
  if (request->action == KIDS_LEAVE && kids_menu_leave()) answer = KIDS_SAVE_FAILED;
  if (request->action == KIDS_ADD_TIME && kids_menu_add_time(&moment, request->minutes)) {
    answer = KIDS_NOT_NOW;
  }
  refresh_kids();
  saved_kids_rules(&request->rules);
  request->locked_now = kids_locked();
  request->state = kids_now;
  request->pin_needed = kids_leave_needs_pin();
  request->available = ui_kids_available();
  if (request->action != KIDS_READ) {
    printf("FREETVBOXD KIDS ACTION=%d ANSWER=%d BY=api\n", (int)request->action, (int)answer);
  }
  return answer;
}

static int kids_request_needs_pin(const struct kids_request *request) {
  if (request->pin_right) return 0;
  if (request->action == KIDS_LEAVE || request->action == KIDS_ADD_TIME) {
    return kids_leave_needs_pin();
  }
  return request->action == KIDS_CHANGE && kids_pin_set();
}

static enum kids_answer change_kids(const struct kids_patch *patch) {
  static struct ui_kids_rules rules;
  const int turns_on = patch->has_opens && patch->values.opens != UI_KIDS_OFF;
  if (turns_on && !ui_kids_available()) return KIDS_NOT_READY;
  saved_kids_rules(&rules);
  const enum kids_answer answer = kids_patch_apply(patch,
    patch->has_channel && parental_channel_blocked(patch->target), kids_pin_set(), &rules);
  if (answer != KIDS_DONE) return answer;
  const enum kids_answer refusal = kids_lock_refusal(&rules);
  if (refusal != KIDS_DONE) return refusal;
  return save_kids_rules(&rules) ? KIDS_SAVE_FAILED : KIDS_DONE;
}

static enum kids_answer kids_lock_refusal(const struct ui_kids_rules *wanted) {
  if (kids_locked_in_trial(wanted)) return KIDS_CHECKING_UPDATE;
  const int too_soon = kids_menu_locks_too_soon(wanted, library_view.lists_read);
  return too_soon ? KIDS_LISTS_LOADING : KIDS_DONE;
}

static int kids_locked_in_trial(const struct ui_kids_rules *wanted) {
  const int locks = wanted->locked && wanted->opens != UI_KIDS_OFF && kids_pin_set();
  return locks && !kids_menu_locked() && release_trial_holds_kids_menu(&release_paths_on_box);
}

static int save_kids_rules(const struct ui_kids_rules *wanted) {
  const enum kids_answer refusal = kids_lock_refusal(wanted);
  if (refusal != KIDS_DONE) {
    ui_show_message(kids_answer_text(refusal));
    return 1;
  }
  const int turns_on = wanted->opens != UI_KIDS_OFF;
  if (turns_on && !ui_kids_available()) return 1;
  if (kids_menu_replace(wanted)) return 1;
  kids_pictures_trim(wanted, KIDS_PICTURES_LIMIT);
  display_parental_changed();
  return 0;
}

static void saved_kids_rules(struct ui_kids_rules *rules) {
  kids_menu_saved_copy(rules);
  if (kids_menu_chosen()) return;
  const struct ui_pin_hours hours = parental_hours();
  ui_kids_copy_hours(&rules->bedtime, &hours);
}

static int kids_pin_set(void) {
  struct settings_lock_state lock;
  settings_lock_state(settings_lock_clock(), &lock);
  return lock.on;
}

static void find_for_kids(void) {
  for (int i = 0; i < library_view.channel_count; i++) {
    library_view.channels[i].blocked = parental_channel_blocked(library_view.channels[i].uuid);
  }
  if (kids_menu_find(library_view.channels, library_view.channel_count, shown_recordings,
    shown_recording_count)) ui_kids_rules_changed();
}

static int kids_leave_needs_pin(void) {
  static struct ui_kids_rules rules;
  kids_menu_copy(&rules);
  const struct ui_pin_hours hours = parental_hours();
  const int minute = saved_clock_showable()
    ? ui_minute_of_day((int64_t)time(NULL)) : UI_MINUTE_UNKNOWN;
  return ui_kids_leave_needs_pin(&rules, &hours, minute);
}

static int kids_pause_sharing(void) {
  static struct ui_kids_rules rules;
  kids_menu_copy(&rules);
  return kids_locked() && rules.sharing == UI_KIDS_SHARING_PAUSED;
}

static void forget_blocked_kids_channels(void) {
  static struct ui_kids_rules rules;
  kids_menu_copy(&rules);
  for (int i = 0; i < rules.channel_count; i++) {
    if (!parental_channel_blocked(rules.channels[i])) continue;
    if (kids_menu_forget_channel(rules.channels[i])) printf("FREETVBOXD KIDS SAVE_FAILED\n");
  }
}

static void want_kids_pictures(void) {
  const int64_t now = monotonic_seconds();
  if (now - kids_picture_asked_at < KIDS_PICTURE_GAP_SECONDS) return;
  static struct ui_kids_rules rules;
  kids_menu_copy(&rules);
  if (!kids_usable() || rules.opens == UI_KIDS_OFF) return;
  if (!shown_guide || !saved_clock_confirmed()) return;
  kids_picture_asked_at = now;
  if (request_airing_picture(&rules, now)) return;
  const int series = kids_picture_wanted(&kids_picture_turns, &rules, now);
  if (series >= 0) request_kids_picture(rules.series[series]);
}

static int request_airing_picture(const struct ui_kids_rules *rules, int64_t now) {
  const int64_t moment = (int64_t)time(NULL);
  int turn = 0;
  for (int c = 0; c < library_view.channel_count; c++) {
    const struct ui_channel *channel = &library_view.channels[c];
    if (!ui_kids_channel_chosen(rules, channel->uuid) || turn == UI_KIDS_CHANNEL_LIMIT) continue;
    const int mine = turn++;
    const struct ui_guide_channel *listing = guide_channel_of(channel->number);
    for (int i = 0; listing && i < listing->event_count; i++) {
      const struct ui_guide_event *event = &shown_guide->events[listing->first_event + i];
      if (event->start > moment || event->stop <= moment || !title_of(event)[0]) continue;
      if (!kids_picture_due(&kids_airing_turns, mine, title_of(event), now)) continue;
      imagery_request_series_picture(channel->number, event->start, event->stop, title_of(event));
      kids_pictures_trim(rules, KIDS_PICTURES_LIMIT);
      return 1;
    }
  }
  return 0;
}

static int request_kids_picture(const char *title) {
  const int64_t now = (int64_t)time(NULL);
  for (int c = 0; c < shown_guide->channel_count; c++) {
    const struct ui_guide_channel *listing = &shown_guide->channels[c];
    for (int i = 0; i < listing->event_count; i++) {
      const struct ui_guide_event *event = &shown_guide->events[listing->first_event + i];
      if (event->stop <= now || strcasecmp(title_of(event), title)) continue;
      imagery_request_series_picture(listing->number, event->start, event->stop, title);
      return 1;
    }
  }
  for (int i = 0; i < shown_recording_count; i++) {
    const struct ui_recording *recording = &shown_recordings[i];
    const struct ui_channel *channel = channel_of_uuid(recording->channel_uuid);
    if (!channel || strcasecmp(recording->title, title)) continue;
    imagery_request_series_picture(channel->number, recording->start_time, recording->stop_time,
      title);
    return 1;
  }
  return 0;
}

static const struct ui_channel *channel_of_uuid(const char *uuid) {
  for (int i = 0; uuid[0] && i < library_view.channel_count; i++) {
    if (!strcmp(library_view.channels[i].uuid, uuid)) return &library_view.channels[i];
  }
  return NULL;
}

static void save_standby_cause(enum standby_cause cause) {
  if (cause != STANDBY_CAUSE_TV_OFF) {
    unlink(STANDBY_CAUSE_FILE);
    return;
  }
  FILE *file = fopen(STANDBY_CAUSE_FILE, "w");
  if (!file) return;
  fputs("tv-off\n", file);
  fclose(file);
}

static enum standby_cause saved_standby_cause(void) {
  return access(STANDBY_CAUSE_FILE, F_OK) == 0 ? STANDBY_CAUSE_TV_OFF : STANDBY_CAUSE_BOX;
}

int display_standing_by(void) {
  return standing_by;
}

int display_idle_seconds(void) {
  return ui_game_playing() ? 0 : (int)((uint32_t)monotonic_seconds() - last_use_seconds);
}

int display_install_holding(void) {
  return install_holding;
}

static void start_install_hold(int remote_learnt) {
  install_hold_start(&install_hold, INSTALL_HOLD_FILE);
  install_hold_allowed = !remote_learnt;
  install_hold_logged = INSTALL_HOLD_OFF;
  apply_install_hold();
}

static void apply_install_hold(void) {
  const enum install_hold_state state = install_hold_poll(&install_hold, monotonic_ms());
  log_install_hold(state);
  const int can_cover = install_hold_allowed && !ui_pair_showing() && !ui_uninstall_showing();
  if (can_cover && state == INSTALL_HOLD_ON) {
    ui_intro_skip();
    ui_set_install_hold(UI_INSTALL_RUNNING);
    if (!install_holding) remote_hold_keys(1);
    install_holding = 1;
    return;
  }
  if (install_holding) release_install_hold();
  const int stopped = can_cover && state == INSTALL_HOLD_STOPPED;
  if (stopped) ui_intro_skip();
  ui_set_install_hold(stopped ? UI_INSTALL_STOPPED : UI_INSTALL_NONE);
}

static int leaves_install_stopped(void) {
  const int covered = ui_install_hold_showing();
  if (install_hold_dismiss(&install_hold) && covered) {
    install_dismissed_ms = monotonic_ms();
    ui_set_install_hold(UI_INSTALL_NONE);
  }
  return install_dismissed_ms && monotonic_ms() - install_dismissed_ms < INSTALL_DISMISS_MS;
}

static void log_install_hold(enum install_hold_state state) {
  if (state == install_hold_logged) return;
  install_hold_logged = state;
  const char *const names[] = {"OFF", "ON", "STOPPED"};
  printf("FREETVBOXD INSTALL HOLD %s ALLOWED=%d\n", names[state], install_hold_allowed);
}

static void release_install_hold(void) {
  install_holding = 0;
  remote_hold_keys(0);
  ui_set_install_hold(UI_INSTALL_NONE);
  if (remote_learning()) settings_screen_show_learning(0);
}

void display_note_hardware_ready(void) {
  hardware_ready = 1;
  sound_output_hold(SOUND_HOLD_START, 0);
}

static void wait_for_hardware(void) {
  while (!hardware_ready) usleep(HARDWARE_WAIT_MS * 1000);
}

int display_ui_alive(void) {
  const uint32_t seen = last_ui_loop_ms;
  const uint32_t now = (uint32_t)monotonic_ms();
  return seen && now - seen < UI_ALIVE_MS && present_health_ok(&present_health, now);
}

const char *display_ui_loop_state(void) {
  return ui_loop_state(ui_wanted(), last_ui_loop_ms, (uint32_t)monotonic_ms());
}

static void keep_newest_episodes(void) {
  static char doomed[LIBRARY_LIMIT][UI_TEXT];
  const struct keep_newest_inputs inputs = {
    shown_recordings, shown_recording_count, schedule_view.series, schedule_view.series_count,
    settings_keep_episodes(), recording_request ? recording_key : "",
  };
  const int count = keep_newest_plan(&keep_seen, &inputs, doomed, LIBRARY_LIMIT);
  for (int i = 0; i < count; i++) {
    for (int at = 0; at < shown_recording_count; at++) {
      if (strcmp(shown_recordings[at].uuid, doomed[i])) continue;
      printf("FREETVBOXD KEEP NEWEST DELETE UUID=%s SERIES=%s\n", doomed[i],
        shown_recordings[at].series);
      recording_state_drop_old_episode(doomed[i], shown_recordings[at].path,
        settings_keep_deleted());
    }
  }
}

static void show_saved_lists(void) {
  const int64_t started_us = monotonic_us();
  show_library(&library_applied);
  refresh_kids();
  printf("FREETVBOXD UI SAVED_LISTS CHANNELS=%d MS=%lld\n", library_view.channel_count,
    (long long)((monotonic_us() - started_us) / 1000));
}

static void apply_library(unsigned *applied) {
  if (!intro_showing()) show_library(applied);
}

static void show_library(unsigned *applied) {
  char problem[UI_LONG_TEXT];
  if (recording_state_take_problem(problem, sizeof problem)) ui_show_message(problem);
  if (lists_held()) return;
  const int library_changed = library_generation() != *applied;
  const unsigned state = recording_state_generation();
  if (!library_changed && state == recording_state_applied) return;
  int blocks_changed = 0;
  if (library_changed) {
    library_copy(&library_view);
    channel_heights_apply(library_view.channels, library_view.channel_count);
    schedule_set_channel_definitions(library_view.channels, library_view.channel_count);
    favourites_forget_streams(own_streams_gone);
    favourites_apply(library_view.channels, library_view.channel_count);
    hidden_channels_forget_streams(own_streams_gone);
    blocks_changed = parental_forget_streams(own_streams_gone);
    hidden_channels_apply(library_view.channels, library_view.channel_count);
    *applied = library_view.generation;
    stop_deleted_stream();
    own_stream_logos_show(library_view.channels, library_view.channel_count);
  }
  recording_state_applied = state;
  memcpy(shown_recordings, library_view.recordings,
    sizeof shown_recordings[0] * (size_t)library_view.recording_count);
  shown_recording_count = recording_state_apply(shown_recordings, library_view.recording_count,
    deleted_recordings, &deleted_recording_count);
  if (library_changed && schedule_view.series_count) keep_newest_episodes();
  mark_blocked_recordings();
  find_for_kids();
  ui_set_deleted_recordings(deleted_recordings, deleted_recording_count);
  ui_set_recordings(shown_recordings, shown_recording_count);
  if (library_changed || recording_marks_changed()) show_channels();
  if (blocks_changed) display_parental_changed();
}

static void stop_deleted_stream(void) {
  struct player_view view;
  player_read(&view);
  const int playing = playing_stream[0] && !strcmp(view.stream.id, playing_stream);
  if (!playing || !own_streams_gone(playing_stream)) return;
  printf("FREETVBOXD OWN_STREAM DELETED WHILE PLAYING\n");
  if (!ui_stop_live()) stop_media();
}

static void end_stream_trial(const char *kept_id) {
  if (own_streams_end_trial(kept_id)) library_streams_changed();
}

static void apply_guide(unsigned *marks_applied) {
  struct ui_guide *fresh = lists_held() ? NULL : guide_take();
  if (fresh) {
    ui_set_guide(fresh);
    guide_free(shown_guide);
    shown_guide = fresh;
    show_channels();
  }
  if (guide_marks_generation() != *marks_applied) {
    const int count = guide_copy_marks(guide_marks, GUIDE_MARK_LIMIT, marks_applied);
    if (count >= 0) ui_set_guide_marks(guide_marks, count);
    if (count >= 0) set_live_manual_recording();
    if (count >= 0) schedule_refresh();
    if (count >= 0) recorder_question_look_now();
  }
  char message[UI_LONG_TEXT];
  if (guide_take_message(message, sizeof message)) ui_show_message(message);
  struct guide_live_clash live_record_clash;
  if (guide_take_live_clash(&live_record_clash)) show_live_record_clash(&live_record_clash);
  char recording_uuid[UI_TEXT];
  int64_t next_start = 0;
  if (next_airing_search_take(recording_uuid, sizeof recording_uuid, &next_start)) {
    ui_set_next_airing(recording_uuid, next_start);
  }
  guide_icons_apply();
}

static void apply_schedule(unsigned *applied) {
  const unsigned generation = schedule_generation();
  if (generation != *applied) {
    schedule_copy(&schedule_view);
    ui_set_clashes(schedule_view.clashes, schedule_view.clash_count);
    ui_set_recording_priority((const char (*)[UI_TEXT])schedule_view.order,
      schedule_view.order_count);
    ui_set_schedule(schedule_view.recordings, schedule_view.recording_count, schedule_view.series,
      schedule_view.series_count);
    *applied = generation;
  }
  struct ui_clash_prompt prompt;
  if (!kids_control() && schedule_take_clash_prompt(&prompt)) ui_show_clash_prompt(&prompt);
  char message[UI_LONG_TEXT];
  if (schedule_take_message(message, sizeof message)) ui_show_message(message);
  if (outside_stream_take_message(message, sizeof message)) ui_show_message(message);
}

static void apply_voice(void) {
  const struct ui_game_file *game_files;
  const int game_file_count = games_files(&game_files);
  const struct voice_sources sources = {
    shown_channels, library_view.channel_count, shown_guide, shown_recordings,
    shown_recording_count, settings_prefer_audio_description(), settings_clock_24_hour(),
    recordings_in_progress(), schedule_view.recordings, schedule_view.recording_count,
    schedule_view.series, schedule_view.series_count, game_files, game_file_count,
  };
  voice_actions_apply(&sources, standing_by || kids_control());
}

static void apply_text_field(void) {
  struct ui_text_fill fill;
  if (text_field_take(&fill) && ui_text_field_fill(&fill)) display_note_use();
  memset(&fill, 0, sizeof fill);
  struct ui_text_field field;
  ui_text_field_current(&field);
  text_field_publish(&field);
  memset(&field, 0, sizeof field);
}

static void play_media(enum ui_media media, int index) {
  if (kids_refuse_media(media, index)) return;
  if (media == UI_MEDIA_FILE) return;
  if (media == UI_MEDIA_RECORDING) {
    act_on_recording(UI_RECORDING_PLAY, index);
    return;
  }
  if (index < 0 || index >= library_view.channel_count) return;
  media_screen_stop();
  recording_pictures_leave();
  const struct ui_channel *channel = &library_view.channels[index];
  playing_stream[0] = 0;
  end_stream_trial(channel->uuid);
  if (own_stream_is_id(channel->uuid)) {
    snprintf(playing_stream, sizeof playing_stream, "%s", channel->uuid);
    player_request = player_play(PLAYER_OWN_STREAM, channel->uuid);
    player_state_shown = UI_PLAYER_IDLE;
    picture_request = 0;
    return;
  }
  if (ui_pip_open()) {
    pip_tune_id = player_pip_tune(library_view.channels[index].service);
    pip_sent_id = pip_tune_id;
    return;
  }
  player_request = player_play(PLAYER_LIVE, library_view.channels[index].service);
  player_state_shown = UI_PLAYER_IDLE;
  picture_request = player_request;
  snprintf(picture_service, sizeof picture_service, "%s", library_view.channels[index].service);
  picture_playing_seconds = 0;
  picture_measured = 0;
}

static void act_on_recording(enum ui_recording_action action, int index) {
  if (index < 0 || index >= shown_recording_count) return;
  const int plays = action == UI_RECORDING_PLAY || action == UI_RECORDING_CONTINUE ||
    action == UI_RECORDING_START_OVER;
  if (kids_control() && !plays) return;
  const enum ui_kids_refusal refusal = kids_control() ? kids_recording_refusal(index)
    : UI_KIDS_ALLOWED;
  if (refusal != UI_KIDS_ALLOWED) {
    refuse_picture_for_kids(refusal);
    return;
  }
  const struct ui_recording *recording = &shown_recordings[index];
  char key[UI_LONG_TEXT * 2];
  recording_state_key(recording, key, sizeof key);
  if (action == UI_RECORDING_DELETE) {
    recording_state_move_to_deleted(recording->uuid, recording->path);
  }
  if (action == UI_RECORDING_DELETE_NOW) {
    recording_state_delete_now(recording->uuid, recording->path);
  }
  if (action == UI_RECORDING_STOP) recording_state_stop(recording->uuid);
  if (action == UI_RECORDING_FIND_NEXT_AIRING) next_airing_search(recording->uuid);
  if (action == UI_RECORDING_RECORD_NEXT_AIRING) next_airing_search_record(recording->uuid);
  if (action == UI_RECORDING_MARK_WATCHED) recording_state_mark(key, 1);
  if (action == UI_RECORDING_MARK_UNWATCHED) recording_state_mark(key, 0);
  if (action == UI_RECORDING_PROTECT) recording_state_protect(recording->uuid, 1);
  if (action == UI_RECORDING_UNPROTECT) recording_state_protect(recording->uuid, 0);
  if (action == UI_RECORDING_PIN) recording_state_pin(recording->uuid, 1);
  if (action == UI_RECORDING_UNPIN) recording_state_pin(recording->uuid, 0);
  if (action == UI_RECORDING_PIN_SERIES) recording_state_pin_series(recording->title, 1);
  if (action == UI_RECORDING_UNPIN_SERIES) recording_state_pin_series(recording->title, 0);
  if (!plays) return;
  const unsigned start_ms = action == UI_RECORDING_START_OVER ? programme_start_ms(recording)
    : action == UI_RECORDING_CONTINUE ? (unsigned)recording->position_seconds * 1000
    : 0;
  snprintf(recording_key, sizeof recording_key, "%s", key);
  recording_duration_seconds = recording->duration_seconds;
  progress_position_shown = -1;
  progress_length_shown = -1;
  media_screen_stop();
  load_ad_breaks(recording->path);
  recording_pictures_watch(recording, start_ms);
  playing_stream[0] = 0;
  end_stream_trial("");
  recording_request = player_play_recording(recording->path, start_ms);
  player_request = recording_request;
  player_state_shown = UI_PLAYER_IDLE;
}

static unsigned programme_start_ms(const struct ui_recording *recording) {
  char path[UI_LONG_TEXT * 3];
  snprintf(path, sizeof path, "%s%s", RECORDINGS_ROOT, recording->path);
  const int recorded = recorded_length_of_file(path, 0);
  const int64_t before = recording->start_time - ((int64_t)time(NULL) - recorded);
  printf("FREETVBOXD START_OVER RECORDED_S=%d BEFORE_S=%lld\n", recorded, (long long)before);
  return recorded > 0 && before > 0 && before < recorded ? (unsigned)before * 1000 : 0;
}

static void act_on_deleted(enum ui_recording_action action, int index) {
  if (kids_control() || index < 0 || index >= deleted_recording_count) return;
  const struct ui_recording *recording = &deleted_recordings[index];
  if (action == UI_RECORDING_RESTORE) recording_state_restore(recording->uuid);
  if (action == UI_RECORDING_DELETE_NOW) {
    recording_state_delete_now(recording->uuid, recording->path);
  }
}

static void note_recording_position(const struct player_view *view) {
  if (!recording_request || view->position_request != recording_request) return;
  if (view->position_samples == position_samples_seen) return;
  position_samples_seen = view->position_samples;
  const unsigned total_ms = view->total_ms
    ? view->total_ms
    : (unsigned)recording_duration_seconds * 1000;
  recording_state_note(recording_key, view->position_ms, total_ms, playing_still_records());
}

static int playing_still_records(void) {
  for (int i = 0; i < shown_recording_count; i++) {
    const struct ui_recording *recording = &shown_recordings[i];
    char key[UI_LONG_TEXT * 2];
    recording_state_key(recording, key, sizeof key);
    if (!strcmp(key, recording_key)) return recording->recording_now;
  }
  return 0;
}

static void ask_the_recorder(const struct player_view *view) {
  static unsigned questions_asked;
  if (view->recorder_questions == questions_asked) return;
  questions_asked = view->recorder_questions;
  if (recording_request && recording_key[0] != '/') recorder_question_ask(recording_key);
}

static void show_recording_progress(const struct player_view *view) {
  if (!recording_request || view->position_request != recording_request) return;
  const unsigned total_ms = view->total_ms
    ? view->total_ms
    : (unsigned)recording_duration_seconds * 1000;
  const int position = (int)(view->position_ms / 1000);
  const int length = (int)(total_ms / 1000);
  const int records = playing_still_records();
  const struct playback_place place = {records, position, length};
  allow_tempo(view, &place);
  const int same = position == progress_position_shown && length == progress_length_shown;
  if (same && records == progress_records_shown) return;
  progress_records_shown = records;
  progress_position_shown = position;
  progress_length_shown = length;
  ui_player_set_progress(position, length);
  apply_ad_break(position);
}

static void allow_tempo(const struct player_view *view, const struct playback_place *place) {
  if (!PLAYBACK_TEMPO_SWITCHED_ON) return;
  static unsigned falls_seen;
  if (view->tempo_falls != falls_seen) ui_player_end_tempo();
  falls_seen = view->tempo_falls;
  ui_player_set_tempo_allowed(view->tempo_allowed && playback_tempo_fits_place(place));
}

static void load_ad_breaks(const char *recording_path) {
  ad_break_count = settings_ad_break_detection()
    ? ad_scan_read_breaks(recording_path, ad_breaks, AD_BREAK_LIMIT)
    : 0;
  ad_breaks_skipped = 0;
  ad_break_end_shown = -1;
  ui_player_set_ad_break(-1, 0);
  show_ad_marks();
}

static void show_ad_marks(void) {
  struct ui_ad_mark marks[AD_BREAK_LIMIT];
  for (int i = 0; i < ad_break_count; i++) {
    marks[i] = (struct ui_ad_mark){(int)ad_breaks[i].start, (int)ceil(ad_breaks[i].end)};
  }
  ui_player_set_ad_marks(marks, ad_break_count);
}

static enum ui_seek_picture_state read_seek_picture(int64_t time_ms, int width, int height,
  uint32_t *pixels, int64_t *shown_ms) {
  static const enum ui_seek_picture_state states[] = {
    [RECORDING_PICTURE_NONE] = UI_SEEK_PICTURE_NONE,
    [RECORDING_PICTURE_OUTSIDE] = UI_SEEK_PICTURE_NONE,
    [RECORDING_PICTURE_WAITING] = UI_SEEK_PICTURE_NOT_MADE,
    [RECORDING_PICTURE_LOADING] = UI_SEEK_PICTURE_LOADING,
    [RECORDING_PICTURE_READY] = UI_SEEK_PICTURE_READY,
  };
  const struct recording_picture_request request = {time_ms, width, height};
  return states[recording_pictures_read(&request, pixels, shown_ms)];
}

static void prepare_seek_picture(int64_t time_ms, int width, int height) {
  const struct recording_picture_request request = {time_ms, width, height};
  recording_pictures_prepare(&request);
}

static void apply_ad_break(int position) {
  const int index = settings_ad_break_detection() && ad_break_count
    ? ad_breaks_index_at(ad_breaks, ad_break_count, position)
    : -1;
  const int end = index >= 0 ? (int)ceil(ad_breaks[index].end) : -1;
  if (end == ad_break_end_shown) return;
  ad_break_end_shown = end;
  const uint64_t bit = index >= 0 ? (uint64_t)1 << index : 0;
  const int skip_now = index >= 0 && settings_skip_ad_breaks() && !(ad_breaks_skipped & bit);
  ad_breaks_skipped |= skip_now ? bit : 0;
  ui_player_set_ad_break(end, skip_now);
}

static void show_media_request(unsigned request) {
  recording_pictures_leave();
  recording_request = 0;
  player_request = request;
  player_state_shown = UI_PLAYER_IDLE;
}

static void save_slideshow(const struct ui_slideshow_choices *choices) {
  settings_set_photo_choices((struct photo_choices){choices->seconds, (int)choices->order,
    choices->repeats});
}

static void start_media_screen(void) {
  const struct photo_choices photos = settings_photo_choices();
  ui_set_slideshow_choices(&(struct ui_slideshow_choices){photos.seconds,
    (enum ui_slide_order)photos.order, photos.repeats});
  media_screen_start(&(struct media_screen_hooks){show_media_request, save_slideshow,
    file_refused, no_stick_notices, read_lan_address});
}

static int file_refused(void) {
  return kids_refuse_media(UI_MEDIA_FILE, -1);
}

static int no_stick_notices(void) {
  return display_standing_by() || kids_menu_controls();
}

static void stop_media(void) {
  media_screen_stop();
  recording_pictures_leave();
  playing_stream[0] = 0;
  end_stream_trial("");
  player_request = player_stop();
}

static void show_pip_window(int index, int corner) {
  if (kids_control() || index < 0 || index >= library_view.channel_count) return;
  pip_sent_id = player_pip_show(library_view.channels[index].service, corner);
}

static void swap_pip(void) {
  pip_sent_id = player_pip_swap();
}

static void move_pip(int corner) {
  settings_set_pip_corner(corner);
  pip_sent_id = player_pip_corner(corner);
}

static void focus_pip(int window) {
  pip_sent_id = player_pip_focus(window);
}

static void close_pip(void) {
  pip_sent_id = player_pip_close("");
}

static void apply_pip(const struct player_pip_view *pip) {
  if (pip->notices != pip_notices_seen) {
    pip_notices_seen = pip->notices;
    if (pip->message[0]) ui_show_message(pip->message);
  }
  ui_pip_set_window_bars(pip->window_bars);
  if (pip->settled < pip_sent_id) return;
  pip_sent_id = pip->settled;
  const struct ui_pip_truth truth = {
    pip->open, channel_index_of_service(pip->big_service),
    channel_index_of_service(pip->window_service), pip->window_focused, pip->unavailable,
  };
  const int agrees = ui_pip_sync(&truth);
  if (!pip_tune_id) return;
  pip_tune_id = 0;
  if (agrees) ui_player_update(UI_PLAYER_PLAYING, "");
}

static int channel_index_of_service(const char *service) {
  if (!service[0]) return -1;
  for (int i = 0; i < library_view.channel_count; i++) {
    if (!strcmp(library_view.channels[i].service, service)) return i;
  }
  return -1;
}

static int close_pip_for_recording(void) {
  struct player_view view;
  player_read(&view);
  if (!view.pip.open || !view.pip.window_owns_tuner) return 0;
  printf("FREETVBOXD PIP CLOSE FOR_RECORDING\n");
  pip_sent_id = player_pip_close("Picture in picture closed for a recording");
  return 1;
}

static void apply_player(void) {
  struct player_view view;
  player_read(&view);
  note_recording_position(&view);
  apply_pip(&view.pip);
  if (view.request != player_request) return;
  ask_the_recorder(&view);
  show_recording_progress(&view);
  player_on_screen_tell_choices(&view);
  if (media_screen_follow(&view)) return;
  show_wishes(&view);
  if (view.state != player_state_shown) {
    player_state_shown = view.state;
    ui_player_update(view.state, view.message);
  }
  player_on_screen_tell_live_pause(&view);
}

static void show_wishes(struct player_view *view) {
  const int plays = view->state == UI_PLAYER_PLAYING || view->state == UI_PLAYER_PAUSED;
  if (plays) view->state = view->wanted_paused ? UI_PLAYER_PAUSED : UI_PLAYER_PLAYING;
  view->timeshift.paused = view->wanted_paused;
  view->timeshift.speed = view->wanted_speed;
}

static void apply_player_stopped(void) {
  struct player_rescue_view view;
  player_rescue_copy(&view);
  const struct player_stopped_facts facts = {.plan = view.plan, .now_ms = monotonic_ms(),
    .standing_by = standing_by, .can_show = ui_player_stopped_can_show(),
    .game_open = ui_game_playing() && !ui_game_cover_open(), .plays = ui_shows_video()};
  const struct player_stopped_step step = player_stopped_step(&player_stopped, &facts);
  if (step.leave_player) ui_leave_stopped_player();
  if (step.restart) player_rescue_ask_restart();
  if (step.show) show_player_stopped(&view, step.seconds_left);
  else hide_player_stopped();
}

static void show_player_stopped(const struct player_rescue_view *view, int seconds_left) {
  const struct player_stopped_words words = player_stopped_words(view, seconds_left);
  struct ui_notice notice;
  player_stopped_describe(&words, &notice);
  const int showing = ui_notice_shown() == UI_NOTICE_PLAYER_STOPPED;
  if (showing && !memcmp(&notice, &player_stopped_notice, sizeof notice)) return;
  if (strcmp(notice.detail, player_stopped_notice.detail)) {
    printf("FREETVBOXD PLAYER STOPPED MESSAGE=%s\n", notice.detail);
  }
  player_stopped_notice = notice;
  ui_show_notice(&notice);
}

static struct player_stopped_words player_stopped_words(const struct player_rescue_view *view,
  int seconds_left) {
  return (struct player_stopped_words){.view = *view, .now = (int64_t)time(NULL),
    .clock_24_hour = settings_clock_24_hour(), .child = kids_control() && kids_locked(),
    .restarting = player_stopped.restarting, .seconds_left = seconds_left};
}

static void hide_player_stopped(void) {
  if (ui_notice_shown() == UI_NOTICE_PLAYER_STOPPED) ui_hide_notice(UI_NOTICE_PLAYER_STOPPED);
}

static void answer_player_stopped(enum ui_notice_answer answer) {
  if (answer != UI_NOTICE_ACCEPT) {
    player_stopped.put_away = 1;
    return;
  }
  player_stopped.restarting = 1;
  player_rescue_restart_now();
}

static void want_welcome_video(void) {
  welcome_wanted = 1;
}

static void apply_welcome(void) {
  if (welcome_request) {
    watch_welcome();
    return;
  }
  show_welcome_availability();
  if (welcome_wanted) {
    welcome_wanted = 0;
    if (welcome_video_state() == WELCOME_VIDEO_READY) start_welcome();
    return;
  }
  apply_welcome_page();
}

static void answer_welcome_page(enum ui_welcome_answer answer) {
  welcome_answer = answer;
}

static void apply_welcome_page(void) {
  struct welcome_facts facts = welcome_facts_now();
  const enum ui_welcome_answer answer = welcome_answer;
  welcome_answer = UI_WELCOME_ANSWER_NONE;
  const enum welcome_step step = welcome_turn_step(&welcome_turn, &facts, answer);
  const enum ui_welcome_page page = welcome_turn_page(&welcome_turn, &facts);
  const int opens = page != UI_WELCOME_PAGE_NONE && !ui_welcome_page_showing();
  ui_set_welcome_page(page);
  if (opens) printf("FREETVBOXD WELCOME PAGE SHOWN VIDEO=%d\n", page == UI_WELCOME_PAGE_VIDEO);
  welcome_page_visible = page != UI_WELCOME_PAGE_NONE && !standing_by;
  if (step == WELCOME_STEP_NONE) return;
  welcome_video_take_first_start();
  printf("FREETVBOXD WELCOME PAGE ANSWERED PLAY=%d\n", step == WELCOME_STEP_PLAY);
  if (step == WELCOME_STEP_PLAY) start_welcome();
  if (step == WELCOME_STEP_CANNOT_PLAY) ui_show_message(WELCOME_CANNOT_PLAY);
}

static struct welcome_facts welcome_facts_now(void) {
  return (struct welcome_facts){
    .video = welcome_video_state(), .standing_by = standing_by,
    .installing = install_hold.state == INSTALL_HOLD_ON, .learning_remote = remote_learning(),
    .kids_menu = kids_control(), .has_room = ui_welcome_page_has_room(),
  };
}

int display_welcome_page_showing(void) {
  return welcome_page_visible;
}

static void show_welcome_availability(void) {
  static int shown = -1;
  const int available = welcome_video_state() == WELCOME_VIDEO_READY;
  if (available == shown) return;
  shown = available;
  ui_set_welcome_video_available(available);
}

static void start_welcome(void) {
  media_screen_stop();
  recording_pictures_leave();
  recording_request = 0;
  welcome_request = player_play_recording(WELCOME_VIDEO_CHROOT_PATH, 0);
  player_request = welcome_request;
  player_state_shown = UI_PLAYER_IDLE;
  welcome_pts = 0;
  welcome_picture_started = 0;
  welcome_still_since_ms = monotonic_ms();
  printf("FREETVBOXD WELCOME VIDEO PLAY REQUEST=%u\n", welcome_request);
  ui_welcome_play();
}

static void watch_welcome(void) {
  if (!ui_welcome_playing()) {
    printf("FREETVBOXD WELCOME VIDEO CLOSED\n");
    welcome_request = 0;
    return;
  }
  struct player_view view;
  player_read(&view);
  if (view.request != welcome_request) return;
  if (view.state == UI_PLAYER_FAILED) {
    welcome_request = 0;
    ui_welcome_finish();
    ui_show_message(WELCOME_CANNOT_PLAY);
    return;
  }
  const uint32_t now = monotonic_ms();
  const uint32_t pts = player_video_pts();
  const int paused = view.state != UI_PLAYER_PLAYING;
  if (pts != welcome_pts || paused) {
    welcome_picture_started = welcome_picture_started || (pts && welcome_pts);
    welcome_pts = pts;
    welcome_still_since_ms = now;
  }
  if (!welcome_video_finished(welcome_picture_started, now - welcome_still_since_ms, paused)) {
    return;
  }
  printf("FREETVBOXD WELCOME VIDEO ENDED MS=%u TOTAL_MS=%u\n", view.position_ms, view.total_ms);
  welcome_request = 0;
  ui_welcome_finish();
}

static void start_subtitles(void) {
  const struct ui_subtitle_handlers handlers = {
    player_set_audio_track, set_subtitles, settings_set_prefer_audio_description,
    settings_set_subtitle_style, player_choose_subtitles,
  };
  const struct ui_subtitle_style style = settings_subtitle_style();
  ui_set_subtitle_handlers(&handlers);
  ui_set_subtitle_settings(settings_subtitles(), settings_prefer_audio_description());
  ui_set_subtitle_style(&style);
  captions_set_wanted(settings_subtitles());
}

static void set_subtitles(int enabled) {
  settings_set_subtitles(enabled);
  captions_set_wanted(enabled);
}

static void apply_captions(void) {
  static int64_t next_ms;
  const int64_t now = monotonic_ms();
  if (now < next_ms) return;
  next_ms = now + CAPTION_POLL_MS;
  char text[CAPTION_TEXT] = "";
  const uint32_t pts = ui_captions_wanted() ? player_video_pts() : 0;
  if (pts) captions_text_at(pts, text, sizeof text);
  ui_show_caption(text);
  captions_log_stats(pts);
}

static void measure_picture(void) {
  if (picture_measured || !picture_request || picture_request != player_request) return;
  if (player_state_shown != UI_PLAYER_PLAYING) {
    picture_playing_seconds = 0;
    return;
  }
  if (++picture_playing_seconds < PICTURE_SETTLE_SECONDS) return;
  const unsigned height = player_live_picture_height(picture_request);
  if (!height) return;
  picture_measured = 1;
  if (!channel_heights_note(picture_service, height)) return;
  channel_heights_apply(library_view.channels, library_view.channel_count);
  schedule_set_channel_definitions(library_view.channels, library_view.channel_count);
  show_channels();
}

static void set_favourite(int channel_number, int favourite) {
  for (int i = 0; i < library_view.channel_count; i++) {
    const struct ui_channel *channel = &library_view.channels[i];
    if (channel->number != channel_number) continue;
    const int failed = favourites_set(channel, favourite);
    printf("FREETVBOXD FAVOURITE NUMBER=%d ON=%d FAILED=%d\n", channel_number, favourite, failed);
    break;
  }
  favourites_apply(library_view.channels, library_view.channel_count);
  drop_empty_favourite_filters();
  show_channels();
}

static void drop_empty_favourite_filters(void) {
  const int tv_on = settings_favourites_only();
  if (tv_on != favourites_keep_filter(tv_on, favourites_of_kind(0))) {
    settings_set_favourites_only(0);
    ui_set_favourites_only(0);
  }
  const int radio_on = settings_radio_favourites_only();
  if (radio_on != favourites_keep_filter(radio_on, favourites_of_kind(1))) {
    settings_set_radio_favourites_only(0);
    ui_set_radio_favourites_only(0);
  }
}

static int favourites_of_kind(int radio) {
  int count = 0;
  for (int i = 0; i < library_view.channel_count; i++) {
    const struct ui_channel *channel = &library_view.channels[i];
    count += channel->favourite > 0 && (channel->radio != 0) == radio;
  }
  return count;
}

static void sort_favourites_once(void) {
  if (settings_favourites_ordered()) return;
  const int failed = favourites_sort_by_number();
  printf("FREETVBOXD FAVOURITES SORTED FAILED=%d\n", failed);
  if (!failed) settings_set_favourites_ordered(1);
}

static void set_favourite_order(const int *numbers, int count) {
  const int failed = favourites_order(numbers, count);
  printf("FREETVBOXD FAVOURITE ORDER COUNT=%d FAILED=%d\n", count, failed);
  favourites_apply(library_view.channels, library_view.channel_count);
  show_channels();
}

void display_set_channel_hidden(const char *uuid, int hidden) {
  const enum hidden_channels_result result = hidden_channels_set(library_view.channels,
    library_view.channel_count, uuid, hidden);
  printf("FREETVBOXD HIDE UUID=%s HIDDEN=%d RESULT=%d\n", uuid, hidden != 0, (int)result);
  if (result == HIDDEN_CHANNELS_SAVE_FAILED) ui_show_message("The hidden channels could not be saved");
  show_channels();
}

void display_parental_changed(void) {
  struct ui_parental parental;
  struct settings_lock_state lock;
  settings_lock_state(settings_lock_clock(), &lock);
  parental_describe(lock.on, &parental);
  ui_set_parental(&parental);
  forget_blocked_kids_channels();
  if (recording_sharing_pause(ui_parental_active(&parental) || kids_pause_sharing())) {
    printf("FREETVBOXD PARENTAL SHARING_PAUSE_FAILED\n");
  }
  mark_blocked_recordings();
  ui_set_recordings(shown_recordings, shown_recording_count);
  show_channels();
  ui_kids_rules_changed();
  hold_back_old_release();
  kids_step_wanted = 1;
}

static void mark_blocked_recordings(void) {
  for (int i = 0; i < shown_recording_count; i++) {
    shown_recordings[i].blocked = parental_channel_blocked(shown_recordings[i].channel_uuid);
  }
}

static void show_channels(void) {
  find_for_kids();
  const int64_t moment = time(NULL);
  const int count = library_view.channel_count;
  programmes_change_at = INT64_MAX;
  for (int i = 0; i < count; i++) {
    shown_channels[i] = library_view.channels[i];
    fill_programmes(&shown_channels[i], moment);
    shown_channels[i].recording_now = channel_recording_now(&shown_channels[i]);
    shown_channels[i].blocked = parental_channel_blocked(shown_channels[i].uuid);
    if (!kids_control()) continue;
    if (!saved_clock_showable()) shown_channels[i].now_start = 0;
    shown_channels[i].hidden = kids_channel_refusal(i) != UI_KIDS_ALLOWED;
  }
  ui_set_channels(shown_channels, count);
}

static int channel_recording_now(const struct ui_channel *channel) {
  if (!channel->uuid[0]) return 0;
  for (int i = 0; i < shown_recording_count; i++) {
    const struct ui_recording *recording = &shown_recordings[i];
    if (recording->recording_now && !strcmp(recording->channel_uuid, channel->uuid)) return 1;
  }
  return 0;
}

static int recording_marks_changed(void) {
  for (int i = 0; i < library_view.channel_count; i++) {
    const int marked = channel_recording_now(&library_view.channels[i]);
    if (shown_channels[i].recording_now != marked) return 1;
  }
  return 0;
}

static void refresh_programmes_when_due(void) {
  if (!lists_held() && time(NULL) >= programmes_change_at) show_channels();
}

static void fill_programmes(struct ui_channel *channel, int64_t moment) {
  channel->next[0] = 0;
  channel->now_start = 0;
  channel->now_stop = 0;
  const struct ui_guide_channel *listing = guide_channel_of(channel->number);
  if (!listing) return;
  const struct ui_guide_event *events = &shown_guide->events[listing->first_event];
  for (int i = 0; i < listing->event_count; i++) {
    const struct ui_guide_event *event = &events[i];
    if (event->stop <= moment) continue;
    const int airing = event->start <= moment;
    if (airing && title_of(event)[0]) show_now(channel, event);
    note_programme_change(airing ? event->stop : event->start);
    if (airing || !title_of(event)[0]) continue;
    snprintf(channel->next, sizeof channel->next, "Next: %s", title_of(event));
    return;
  }
}

static void show_now(struct ui_channel *channel, const struct ui_guide_event *event) {
  snprintf(channel->now, sizeof channel->now, "Now: %s", title_of(event));
  channel->now_start = event->start;
  channel->now_stop = event->stop;
  channel->now_rating = event->rating;
}

static const struct ui_guide_channel *guide_channel_of(int number) {
  for (int i = 0; shown_guide && i < shown_guide->channel_count; i++) {
    if (shown_guide->channels[i].number == number) return &shown_guide->channels[i];
  }
  return NULL;
}

static const char *title_of(const struct ui_guide_event *event) {
  const int titled = event->title && event->title < shown_guide->text_size;
  return titled ? shown_guide->text + event->title : "";
}

static void note_programme_change(int64_t moment) {
  if (moment < programmes_change_at) programmes_change_at = moment;
}

static void apply_overlay(void) {
  const int watching = ui_watching();
  const int hide = standing_by || (watching && overlay_hides_layer);
  if (hide == layer_hidden) return;
  layer_hidden = hide;
  ygp_layer_setShow(layer, !hide);
  present_layer();
}

static void read_lan_address(char *out, size_t size) {
  snprintf(out, size, "No network connection yet");
  FILE *file = fopen(LAN_ADDRESS_FILE, "r");
  if (!file) return;
  char line[UI_TEXT] = {0};
  if (fgets(line, sizeof line, file)) {
    line[strcspn(line, "/\r\n")] = 0;
    if (line[0]) snprintf(out, size, "%s", line);
  }
  fclose(file);
}

static void read_clock(struct ui_status *status) {
  const time_t now = time(NULL);
  struct tm local;
  localtime_r(&now, &local);
  status->now = (int64_t)now;
  status->clock_24_hour = settings_clock_24_hour();
  if (!saved_clock_showable()) {
    snprintf(status->clock, sizeof status->clock, "--:--");
    snprintf(status->date, sizeof status->date, "Clock not set yet");
    return;
  }
  format_clock(&local, status->clock, sizeof status->clock);
  strftime(status->date, sizeof status->date, "%A %-d %B", &local);
}

static void format_clock(const struct tm *local, char *out, size_t size) {
  if (settings_clock_24_hour()) {
    strftime(out, size, "%H:%M", local);
    return;
  }
  const int hour = local->tm_hour % 12 ? local->tm_hour % 12 : 12;
  snprintf(out, size, "%d:%02d%s", hour, local->tm_min, local->tm_hour < 12 ? "am" : "pm");
}

static void read_disk(struct ui_status *status) {
  struct statfs disk;
  if (statfs(DATA_MOUNT, &disk) != 0) return;
  const double block = (double)disk.f_bsize;
  status->disk_free_gb = disk.f_bavail * block / 1e9;
  status->disk_total_gb = disk.f_blocks * block / 1e9;
}

static int write_all(int fd, const void *data, size_t size) {
  const uint8_t *cursor = data;
  while (size > 0) {
    const ssize_t written = write(fd, cursor, size);
    if (written <= 0) return 1;
    cursor += written;
    size -= (size_t)written;
  }
  return 0;
}

static void put_le(uint8_t *at, uint32_t value, int bytes) {
  for (int i = 0; i < bytes; i++) at[i] = (uint8_t)(value >> (8 * i));
}

static void bmp_header(uint8_t header[54], int width, int height) {
  const uint32_t pixel_bytes = (uint32_t)width * (uint32_t)height * 4;
  memset(header, 0, 54);
  header[0] = 'B';
  header[1] = 'M';
  put_le(header + 2, 54 + pixel_bytes, 4);
  put_le(header + 10, 54, 4);
  put_le(header + 14, 40, 4);
  put_le(header + 18, (uint32_t)width, 4);
  put_le(header + 22, (uint32_t)-height, 4);
  put_le(header + 26, 1, 2);
  put_le(header + 28, 32, 2);
  put_le(header + 34, pixel_bytes, 4);
}

static void count_frame(void) {
  static uint32_t window_start;
  static uint32_t last_frame;
  static uint32_t frames;
  static uint32_t longest_gap;
  static uint32_t last_refresh;
  static uint32_t window_refresh;
  static uint32_t same_refresh;
  static uint32_t held;
  const char *scene = ui_animation_scene();
  const uint32_t now = monotonic_ms();
  note_kids_intro_frame();
  log_frame_times(scene);
  log_panel_frames(scene);
  if (!scene) {
    render_ms_total = 0;
    render_ms_longest = 0;
    dirty_px_total = 0;
    frames = 0;
    window_start = now;
    last_frame = now;
    window_refresh = vsync_count();
    same_refresh = 0;
    held = 0;
    late_blits = 0;
    stale_buffers = 0;
    blit_us_total = 0;
    blits_timed = 0;
    return;
  }
  const uint32_t gap = now - last_frame;
  if (frames && gap > longest_gap) longest_gap = gap;
  last_frame = now;
  const uint32_t refresh = vsync_count();
  const uint32_t refreshes = refresh - last_refresh;
  if (frames && refreshes == 0) same_refresh++;
  if (frames && refreshes > 1) held += refreshes - 1;
  last_refresh = refresh;
  frames++;
  if (now - window_start < FRAME_REPORT_MS) return;
  printf("FREETVBOXD UI FRAMES SCENE=%s FPS=%u LONGEST_GAP_MS=%u RENDER_MS_MEAN=%u "
    "RENDER_MS_LONGEST=%u DIRTY_PX_MEAN=%llu REFRESHES=%u SAME_REFRESH=%u HELD=%u "
    "BLIT_US_MEAN=%u LATE_BLITS=%u STALE_BUFFERS=%u\n", scene, frames * 1000 / (now - window_start), longest_gap,
    render_ms_total / frames, render_ms_longest, (unsigned long long)(dirty_px_total / frames),
    refresh - window_refresh, same_refresh, held, blits_timed ? blit_us_total / blits_timed : 0,
    late_blits, stale_buffers);
  late_blits = 0;
  stale_buffers = 0;
  blit_us_total = 0;
  blits_timed = 0;
  window_refresh = refresh;
  same_refresh = 0;
  held = 0;
  frames = 0;
  render_ms_total = 0;
  dirty_px_total = 0;
  render_ms_longest = 0;
  longest_gap = 0;
  window_start = now;
}

static void log_frame_times(const char *scene) {
  static char line[512];
  const struct frame_sample sample = {frame_render_us, frame_copy_us, frame_blit_us};
  frame_blit_us = 0;
  if (frame_times_add(&frame_times, scene, screen_height, sample, monotonic_ms(), line,
    sizeof line)) printf("%s\n", line);
}

static void log_panel_frames(const char *scene) {
  static struct panel_frames panel_frames;
  static char line[256];
  const struct panel_frame frame = {.moving = scene_is_panel(scene), .ui_height = screen_height,
    .now_ms = monotonic_ms(), .refresh = vsync_count(), .late_blits = late_blits,
    .stale_buffers = stale_buffers};
  if (panel_frames_add(&panel_frames, &frame, line, sizeof line)) printf("%s\n", line);
}

static int intro_showing(void) {
  const char *scene = ui_animation_scene();
  return scene && !strcmp(scene, "intro");
}

static int lists_held(void) {
  return lists_held_now;
}

static void decide_list_hold(void) {
  const struct list_hold_clock clock = {
    (uint32_t)monotonic_ms(), last_input_ms, last_list_release_ms,
  };
  lists_held_now = list_refresh_held(ui_animation_scene(), &clock);
  if (!lists_held_now) last_list_release_ms = clock.now_ms;
}

static void release_lists_for_watching(void) {
  ui_game_interrupt();
  lists_held_now = 0;
  last_list_release_ms = (uint32_t)monotonic_ms();
  apply_library(&library_applied);
}

static void set_sleep_timer(int minutes) {
  sleep_timer_set(&sleep_timer, minutes, monotonic_seconds());
  ui_hide_notice(UI_NOTICE_SLEEP);
  sleep_countdown_seconds = 0;
  publish_sleep_timer();
  printf("FREETVBOXD SLEEP TIMER MINUTES=%d\n", sleep_timer.minutes);
}

static void apply_sleep_timer(void) {
  const int64_t now = monotonic_seconds();
  const enum sleep_timer_phase phase = sleep_timer_phase(&sleep_timer, now);
  if (phase == SLEEP_TIMER_OFF) return;
  if (phase == SLEEP_TIMER_DUE) {
    clear_sleep_timer();
    printf("FREETVBOXD SLEEP TIMER STANDBY\n");
    if (standing_by) return;
    standby_changed_ms = monotonic_ms();
    enter_standby();
    return;
  }
  if (phase == SLEEP_TIMER_WARNING) {
    show_sleep_countdown(sleep_timer_seconds_left(&sleep_timer, now));
  }
  publish_sleep_timer();
}

static void show_sleep_countdown(int seconds) {
  if (seconds == sleep_countdown_seconds) return;
  sleep_countdown_seconds = seconds;
  struct ui_notice notice = {.kind = UI_NOTICE_SLEEP};
  snprintf(notice.title, sizeof notice.title, "Going to standby in %d second%s", seconds,
    seconds == 1 ? "" : "s");
  snprintf(notice.detail, sizeof notice.detail, "Press any button to keep watching.");
  ui_show_notice(&notice);
}

static void note_use(void) {
  no_use_note(&no_use, monotonic_seconds());
  last_use_seconds = (uint32_t)monotonic_seconds();
  tv_cec_note_use();
}

static void note_screensaver_start(void) {
  static int was_showing;
  const int showing = ui_screensaver_showing();
  if (showing && !was_showing) tv_cec_note_screensaver();
  was_showing = showing;
}

static void apply_no_use(void) {
  if (use_noted) {
    use_noted = 0;
    note_use();
    ui_still_there_note_use();
  }
  if (standing_by) return;
  note_screensaver_start();
  if (ui_screensaver_resting()) {
    standby_after_screensaver();
    return;
  }
  const int64_t now = monotonic_seconds();
  if (count_down_for_agent()) return;
  const int game_runs = ui_game_runs_alone();
  no_use_hold(&no_use, game_runs, now);
  const enum no_use_phase phase = no_use_phase(&no_use, now);
  if (phase == NO_USE_DUE && !game_runs) {
    standby_after_no_use();
    return;
  }
  if (phase != NO_USE_WARNING || game_runs || sleep_countdown_seconds) {
    hide_no_use_countdown();
    return;
  }
  show_no_use_countdown(no_use_seconds_left(&no_use, now));
}

static void show_no_use_countdown(int seconds) {
  if (seconds == no_use_countdown_seconds) return;
  no_use_countdown_seconds = seconds;
  struct ui_notice notice = {.kind = UI_NOTICE_SLEEP};
  snprintf(notice.title, sizeof notice.title, "Going to standby in %d second%s", seconds,
    seconds == 1 ? "" : "s");
  snprintf(notice.detail, sizeof notice.detail, "Press any button to stay on.");
  ui_show_notice(&notice);
}

static void hide_no_use_countdown(void) {
  if (!no_use_countdown_seconds) return;
  no_use_countdown_seconds = 0;
  if (!sleep_countdown_seconds) ui_hide_notice(UI_NOTICE_SLEEP);
}

static void stay_on(void) {
  forget_agent_standby();
  hide_no_use_countdown();
  printf("FREETVBOXD NO_USE STANDBY CANCELLED\n");
}

static void standby_after_no_use(void) {
  hide_no_use_countdown();
  printf("FREETVBOXD NO_USE STANDBY MINUTES=%d\n", no_use.minutes);
  standby_changed_ms = monotonic_ms();
  enter_standby();
}

static void standby_after_screensaver(void) {
  hide_no_use_countdown();
  printf("FREETVBOXD SCREENSAVER STANDBY\n");
  standby_changed_ms = monotonic_ms();
  show_standby(STANDBY_CAUSE_TV_OFF, settings_tv_control());
}

static void keep_watching(void) {
  clear_sleep_timer();
  ui_show_message("Sleep timer off");
}

static void clear_sleep_timer(void) {
  sleep_timer_clear(&sleep_timer);
  sleep_countdown_seconds = 0;
  ui_hide_notice(UI_NOTICE_SLEEP);
  publish_sleep_timer();
}

static void publish_sleep_timer(void) {
  ui_set_sleep_timer(sleep_timer.minutes,
    sleep_timer_minutes_left(&sleep_timer, monotonic_seconds()));
}

static int64_t monotonic_seconds(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (int64_t)now.tv_sec;
}

static void change_reminder(enum ui_reminder_action action, const struct ui_reminder *reminder) {
  if (action == UI_REMINDER_ADD) {
    add_reminder(reminder);
    return;
  }
  struct ui_reminder cancelled = *reminder;
  fill_channel_uuid(&cancelled);
  reminders_cancel(&cancelled);
}

static void add_reminder(const struct ui_reminder *reminder) {
  struct ui_reminder added = *reminder;
  fill_channel_uuid(&added);
  const int problem = reminders_add(&added);
  if (problem == 1) ui_show_message("The reminder list is full. Cancel a reminder first.");
  else if (problem) ui_show_message("The reminder could not be saved");
  printf("FREETVBOXD REMINDER ADD START=%lld CHANNEL=%d RESULT=%d\n", (long long)added.start,
    added.channel_number, problem);
}

static void apply_reminders(unsigned *applied) {
  if (reminders_generation() == *applied) return;
  *applied = reminders_generation();
  struct ui_reminder copied[UI_REMINDER_LIMIT];
  const int count = reminders_copy(copied, UI_REMINDER_LIMIT);
  for (int i = 0; i < count; i++) {
    const int number = channel_number_now(&copied[i]);
    if (number >= 0) copied[i].channel_number = number;
  }
  ui_set_reminders(copied, count);
}

static void check_reminders(void) {
  if (!saved_clock_confirmed()) return;
  hide_late_reminder();
  const int can_show = !standing_by && !kids_control() && ui_notice_allowed() &&
    ui_notice_shown() != UI_NOTICE_REMINDER;
  struct ui_reminder due;
  if (reminders_take_due((int64_t)time(NULL), can_show, &due)) show_reminder(&due);
}

static void hide_late_reminder(void) {
  const int64_t now = (int64_t)time(NULL);
  const int late = now >= shown_reminder.stop ||
    now >= shown_reminder.start + REMINDER_GRACE_SECONDS;
  if (late) ui_hide_notice(UI_NOTICE_REMINDER);
}

static void show_reminder(const struct ui_reminder *reminder) {
  shown_reminder = *reminder;
  struct ui_notice notice = {.kind = UI_NOTICE_REMINDER};
  snprintf(notice.title, sizeof notice.title, "%s is starting", reminder->title);
  snprintf(notice.detail, sizeof notice.detail, "Now on %s", reminder->channel);
  snprintf(notice.accept, sizeof notice.accept, "Watch");
  snprintf(notice.dismiss, sizeof notice.dismiss, "Not now");
  ui_show_notice(&notice);
  printf("FREETVBOXD REMINDER SHOWN START=%lld CHANNEL=%d\n", (long long)reminder->start,
    reminder->channel_number);
}

static void watch_reminder(void) {
  const int number = channel_number_now(&shown_reminder);
  const int wanted = number >= 0 ? number : shown_reminder.channel_number;
  if (ui_watch_channel(wanted)) return;
  ui_show_message(ui_channel_number_hidden(wanted) ? "That channel is hidden"
    : "That channel is not available");
}

static int channel_number_now(const struct ui_reminder *reminder) {
  if (!reminder->channel_uuid[0]) return -1;
  for (int i = 0; i < library_view.channel_count; i++) {
    const struct ui_channel *channel = &library_view.channels[i];
    if (!strcmp(channel->uuid, reminder->channel_uuid)) return channel->number;
  }
  return -1;
}

static void fill_channel_uuid(struct ui_reminder *reminder) {
  if (reminder->channel_uuid[0]) return;
  for (int i = 0; i < library_view.channel_count; i++) {
    const struct ui_channel *channel = &library_view.channels[i];
    if (channel->number != reminder->channel_number) continue;
    snprintf(reminder->channel_uuid, sizeof reminder->channel_uuid, "%s", channel->uuid);
    if (!reminder->channel[0]) {
      snprintf(reminder->channel, sizeof reminder->channel, "%s", channel->name);
    }
    return;
  }
}

static void check_disk_notice(const struct ui_sensors *sensors) {
  const int quiet_moment = !standing_by && !kids_control() && key_pressed_since_start &&
    ui_on_menu_screen();
  if (!quiet_moment || ui_notice_shown() != UI_NOTICE_NONE) return;
  if (disk_notice_due(sensors) == UI_DISK_CONCERN_NONE) return;
  disk_notice_sensors = *sensors;
  struct ui_notice notice;
  disk_notice_describe(sensors, &notice);
  ui_show_notice(&notice);
  printf("FREETVBOXD DISK NOTICE CONCERN=%d WORN=%ld HOURS=%ld\n", ui_disk_concern(sensors),
    sensors->disk_worn_sectors, sensors->disk_hours);
}

static void set_live_pause_limits(const struct ui_status *status) {
  const int64_t bytes_per_hour = (int64_t)(ui_hd_gb_per_hour(&status->sensors) * 1e9);
  timeshift_set_limits(settings_live_pause_hours(), bytes_per_hour,
    AUTO_DELETE_START_HOURS * bytes_per_hour);
  ui_set_live_pause_hours_kept(timeshift_hours_now());
}

static void make_room_for_recordings(const struct ui_status *status, int64_t live_pause_bytes) {
  if (lists_held()) return;
  if (recording_state_deleting()) return;
  const unsigned refusals = recording_state_refusals();
  if (refusals != refusals_seen) auto_delete_refused(&auto_delete_state, (int64_t)time(NULL));
  refusals_seen = refusals;
  const struct auto_delete_inputs inputs = auto_delete_inputs_of(status, live_pause_bytes);
  static char doomed[LIBRARY_LIMIT][UI_TEXT];
  const int was_stalled = auto_delete_state.stalled;
  const int count = auto_delete_plan(&auto_delete_state, &inputs, doomed, LIBRARY_LIMIT);
  for (int i = 0; i < count; i++) delete_to_make_room(doomed[i], &inputs);
  const int expired = settings_auto_delete_watched()
    ? auto_delete_expired(&inputs, doomed, LIBRARY_LIMIT)
    : 0;
  for (int i = 0; i < expired; i++) delete_to_make_room(doomed[i], &inputs);
  if (auto_delete_state.stalled != was_stalled) {
    printf("FREETVBOXD AUTO DELETE STALLED=%d FREE_MB=%lld\n", auto_delete_state.stalled,
      (long long)(inputs.free_bytes / 1000000));
  }
  note_low_space(&inputs);
}

static struct auto_delete_inputs auto_delete_inputs_of(const struct ui_status *status,
  int64_t live_pause_bytes) {
  const struct auto_delete_inputs inputs = {
    shown_recordings, shown_recording_count, deleted_recordings, deleted_recording_count,
    recording_request ? recording_key : "", settings_make_room(), saved_clock_synced(),
    (int64_t)(status->disk_free_gb * 1e9) + live_pause_bytes,
    (int64_t)(status->disk_total_gb * 1e9),
    (int64_t)(ui_hd_gb_per_hour(&status->sensors) * 1e9), (int64_t)time(NULL),
  };
  return inputs;
}

static void delete_to_make_room(const char *uuid, const struct auto_delete_inputs *inputs) {
  for (int at = 0; at < inputs->recording_count + inputs->deleted_count; at++) {
    const struct ui_recording *recording = at < inputs->recording_count
      ? &inputs->recordings[at]
      : &inputs->deleted[at - inputs->recording_count];
    if (strcmp(recording->uuid, uuid)) continue;
    printf("FREETVBOXD AUTO DELETE UUID=%s BYTES=%lld FREE_MB=%lld\n", uuid,
      (long long)recording->size_bytes, (long long)(inputs->free_bytes / 1000000));
    recording_state_auto_delete(uuid, recording->path);
    return;
  }
}

static void note_low_space(const struct auto_delete_inputs *inputs) {
  const int64_t room = auto_delete_room_bytes(inputs);
  const enum low_space_level level = low_space_level(room, inputs->bytes_per_hour);
  if (level != low_space_logged) {
    low_space_logged = level;
    printf("FREETVBOXD LOW SPACE LEVEL=%d FREE_MB=%lld\n", (int)level,
      (long long)(inputs->free_bytes / 1000000));
  }
  const int quiet_moment = !standing_by && key_pressed_since_start && ui_on_menu_screen();
  if (!quiet_moment || ui_notice_shown() != UI_NOTICE_NONE) return;
  const enum low_space_level due = low_space_due(room, inputs->bytes_per_hour);
  if (due == LOW_SPACE_NONE) return;
  char message[UI_LONG_TEXT];
  low_space_message(due, room, inputs->bytes_per_hour, message, sizeof message);
  ui_show_message(message);
  low_space_seen(due);
}

static void check_live_clash(void) {
  follow_switched_recording();
  const int64_t now = (int64_t)time(NULL);
  if (ui_notice_shown() == UI_NOTICE_RECORDING) {
    if (now < live_clash.start) return;
    ui_hide_notice(UI_NOTICE_RECORDING);
    answer_live_clash(1);
    return;
  }
  const int tv_tuners = live_takeback_tv_tuners();
  const int notice_possible = !standing_by && !kids_control() && ui_notice_allowed();
  if (!notice_possible || !saved_clock_confirmed() || !tv_tuners) return;
  const int tuners_for_recordings = live_takeback_tuners_for_recordings(UI_TUNERS, tv_tuners);
  struct schedule_live_clash found;
  if (!schedule_find_live_clash(now, LIVE_CLASH_LEAD_SECONDS, tuners_for_recordings, &found)) {
    return;
  }
  if (!strcmp(found.uuids[0], live_clash_answered)) return;
  if (close_pip_for_recording()) return;
  show_live_clash(&found);
}

static void apply_live_takeback(void) {
  char channel[LIVE_TAKEBACK_CHANNEL_LIMIT];
  if (!live_takeback_take(channel, sizeof channel)) return;
  printf("FREETVBOXD LIVE_TAKEBACK CHANNEL=%s NOTICE=%d\n", channel,
    ui_notice_shown() == UI_NOTICE_RECORDING);
  if (close_pip_for_recording()) {
    if (ui_notice_shown() == UI_NOTICE_RECORDING) ui_hide_notice(UI_NOTICE_RECORDING);
    return;
  }
  if (ui_notice_shown() == UI_NOTICE_RECORDING) {
    ui_hide_notice(UI_NOTICE_RECORDING);
    answer_live_clash(1);
    return;
  }
  if (live_takeback_tv_tuners()) give_tuner_to_recording(channel);
}

static void give_tuner_to_recording(const char *channel_name) {
  const struct ui_channel *channel = channel_named(channel_name);
  if (!stop_live_for_recording()) return;
  wait_for_recording_on(channel);
  ui_show_message(channel
    ? "Live TV stopped. The recording plays once it starts"
    : "Live TV stopped for a recording");
}

static int stop_live_for_recording(void) {
  return ui_stop_live();
}

static const struct ui_channel *channel_named(const char *name) {
  if (!name[0]) return NULL;
  for (int i = 0; i < library_view.channel_count; i++) {
    if (!strcmp(library_view.channels[i].name, name)) return &library_view.channels[i];
  }
  return NULL;
}

static void show_live_clash(const struct schedule_live_clash *clash) {
  live_clash = *clash;
  struct ui_notice notice;
  live_clash_notice_describe(clash, settings_clock_24_hour(), &notice);
  ui_show_notice(&notice);
  printf("FREETVBOXD LIVE_CLASH SHOWN UUID=%s START=%lld\n", clash->uuids[0],
    (long long)clash->start);
}

static void answer_live_clash(int change_channel) {
  snprintf(live_clash_answered, sizeof live_clash_answered, "%s", live_clash.uuids[0]);
  printf("FREETVBOXD LIVE_CLASH ANSWER UUID=%s CHANGE=%d\n", live_clash.uuids[0], change_channel);
  if (change_channel && close_pip_for_recording()) return;
  if (!change_channel) {
    for (int i = 0; i < live_clash.uuid_count; i++) {
      schedule_request(UI_SCHEDULE_CANCEL, live_clash.uuids[i]);
    }
    return;
  }
  stop_live_for_recording();
  pending_follow_recording(&pending_follow, live_clash.uuids[0], live_clash.start,
    live_clash.start + LIVE_CLASH_FOLLOW_SECONDS);
  ui_show_message("Live TV stopped. The recording plays once it starts");
}

static void follow_switched_recording(void) {
  const int has_other_use = standing_by || kids_control() || ui_watching() || ui_game_playing();
  const enum pending_follow_step step = pending_follow_step(&pending_follow, has_other_use,
    (int64_t)time(NULL));
  if (step == PENDING_FOLLOW_NONE) return;
  if (step == PENDING_FOLLOW_GIVE_UP) {
    ui_show_message("Find the recording in Recordings once it starts");
    return;
  }
  if (step == PENDING_FOLLOW_LOOK) recorder_question_look_now();
  for (int i = 0; i < shown_recording_count; i++) {
    if (!pending_follow_matches(&pending_follow, &shown_recordings[i])) continue;
    pending_follow_forget(&pending_follow);
    ui_follow_recording(i);
    return;
  }
}

static void wait_for_recording_on(const struct ui_channel *channel) {
  const int64_t now = (int64_t)time(NULL);
  pending_follow_channel(&pending_follow, channel ? channel->uuid : "", now,
    now + LIVE_CLASH_FOLLOW_SECONDS);
}

static void request_guide_action(enum ui_guide_action action, uint32_t event_id) {
  if (kids_control()) return;
  if (action != UI_GUIDE_RECORD_LIVE) {
    guide_request(action, event_id);
    return;
  }
  guide_record_live(event_id, service_of_channel(channel_number_of_event(event_id)), 0);
}

static void record_live_manual(int channel_number, int minutes) {
  if (kids_control()) return;
  guide_record_manual(channel_number, minutes, service_of_channel(channel_number), 0);
}

static void answer_live_record_clash(enum ui_live_clash_answer answer, const char *other_uuid) {
  const struct guide_live_clash held = held_live_record;
  printf("FREETVBOXD LIVE_RECORD_CLASH ANSWER=%d EVENT=%u CHANNEL=%d OTHER=%s\n", (int)answer,
    held.event_id, held.channel_number, other_uuid);
  if (answer == UI_LIVE_CLASH_DONT_RECORD) {
    guide_refresh_marks();
    return;
  }
  if (answer == UI_LIVE_CLASH_SKIP_OTHER) {
    live_takeback_hold_off(monotonic_ms() + LIVE_TAKEBACK_HOLD_OFF_MS);
    schedule_request(UI_SCHEDULE_STOP, other_uuid);
  }
  if (answer == UI_LIVE_CLASH_WATCH_RECORDING) follow_live_record(&held);
  retry_live_record(&held);
}

static void retry_live_record(const struct guide_live_clash *held) {
  if (held->event_id) guide_record_live(held->event_id, held->service, 1);
  else guide_record_manual(held->channel_number, held->minutes, held->service, 1);
}

static void follow_live_record(const struct guide_live_clash *held) {
  const int number = held->event_id ? channel_number_of_event(held->event_id)
    : held->channel_number;
  const struct ui_channel *channel = channel_numbered(number);
  stop_live_for_recording();
  wait_for_recording_on(channel);
  ui_show_message("Live TV stopped. The recording plays once it starts");
}

static void show_live_record_clash(const struct guide_live_clash *clash) {
  held_live_record = *clash;
  struct ui_live_record_clash shown;
  describe_live_record_clash(clash, &shown);
  ui_show_live_record_clash(&shown);
  printf("FREETVBOXD LIVE_RECORD_CLASH SHOWN EVENT=%u CHANNEL=%d OTHERS=%d\n", clash->event_id,
    shown.channel_number, shown.count);
}

static void describe_live_record_clash(const struct guide_live_clash *clash,
  struct ui_live_record_clash *out) {
  memset(out, 0, sizeof *out);
  const struct ui_guide_event *event = clash->event_id ? guide_event_of(clash->event_id) : NULL;
  out->channel_number = event ? channel_number_of_event(clash->event_id) : clash->channel_number;
  out->tuners = UI_TUNERS;
  const struct ui_channel *channel = channel_numbered(out->channel_number);
  snprintf(out->channel, sizeof out->channel, "%s", channel ? channel->name : "");
  if (event) snprintf(out->title, sizeof out->title, "%s", title_of(event));
  else snprintf(out->title, sizeof out->title, "The next %d minutes", clash->minutes);
  add_recordings_now(out);
}

static void set_live_manual_recording(void) {
  const struct guide_manual_recording manual = guide_manual_recording();
  ui_set_live_manual_recording(manual.channel_number, manual.stop);
}

static void add_recordings_now(struct ui_live_record_clash *out) {
  for (int i = 0; i < schedule_view.recording_count && out->count < UI_LIVE_CLASH_LIMIT; i++) {
    const struct ui_scheduled *recording = &schedule_view.recordings[i];
    if (!recording->recording_now) continue;
    snprintf(out->other_titles[out->count], sizeof out->other_titles[0], "%s", recording->title);
    snprintf(out->other_channels[out->count], sizeof out->other_channels[0], "%s",
      recording->channel);
    snprintf(out->other_uuids[out->count], sizeof out->other_uuids[0], "%s", recording->uuid);
    out->count++;
  }
}

static void copy_tuner_view(struct ui_tuner *tuners, int count) {
  const int copied = count < UI_TUNERS ? count : UI_TUNERS;
  pthread_mutex_lock(&tuner_view_lock);
  memcpy(tuners, tuner_view, sizeof tuner_view[0] * (size_t)copied);
  pthread_mutex_unlock(&tuner_view_lock);
}

static void keep_tuner_view(const struct ui_tuner *tuners) {
  pthread_mutex_lock(&tuner_view_lock);
  memcpy(tuner_view, tuners, sizeof tuner_view);
  pthread_mutex_unlock(&tuner_view_lock);
}

static const struct ui_guide_event *guide_event_of(uint32_t event_id) {
  for (int i = 0; shown_guide && i < shown_guide->event_count; i++) {
    if (shown_guide->events[i].id == event_id) return &shown_guide->events[i];
  }
  return NULL;
}

static int channel_number_of_event(uint32_t event_id) {
  const struct ui_guide_event *event = guide_event_of(event_id);
  if (!event || event->channel >= shown_guide->channel_count) return -1;
  return shown_guide->channels[event->channel].number;
}

static const char *service_of_channel(int number) {
  const struct ui_channel *channel = channel_numbered(number);
  return channel ? channel->service : "";
}

static void answer_notice(enum ui_notice_kind kind, enum ui_notice_answer answer) {
  if (kind == UI_NOTICE_RECORDING) answer_live_clash(answer == UI_NOTICE_ACCEPT);
  if (kind == UI_NOTICE_PLAYER_STOPPED) answer_player_stopped(answer);
  if (kind == UI_NOTICE_SLEEP) keep_watching();
  if (kind == UI_NOTICE_REMINDER && answer == UI_NOTICE_ACCEPT) watch_reminder();
  if (kind == UI_NOTICE_CHANNEL_SCAN && answer == UI_NOTICE_ACCEPT) channel_scan_start();
  if (kind != UI_NOTICE_DISK) return;
  disk_notice_seen(&disk_notice_sensors);
  if (answer == UI_NOTICE_ACCEPT) ui_open_place(UI_PLACE_DISK_HEALTH);
}
