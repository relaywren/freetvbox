#ifndef FREETVBOX_UI_H
#define FREETVBOX_UI_H

#include <stddef.h>
#include <stdint.h>
#include "ui_address_rules.h"
#include "ui_game_difficulty.h"
#include "ui_parental_rules.h"
#include "ui_ratings.h"

#define UI_TUNERS 4
#define UI_LEARNABLE_LAST UI_KEY_MUTE
#define UI_TEXT 64
#define UI_LONG_TEXT 128
#define UI_CHANNEL_UUID_SIZE 40
#define UI_VERSION_TEXT 16
#define UI_WIFI_LIMIT 32

enum ui_key {
  UI_KEY_NONE,
  UI_KEY_UP,
  UI_KEY_DOWN,
  UI_KEY_LEFT,
  UI_KEY_RIGHT,
  UI_KEY_OK,
  UI_KEY_BACK,
  UI_KEY_VOLUME_UP,
  UI_KEY_VOLUME_DOWN,
  UI_KEY_MUTE,
  UI_KEY_MENU,
  UI_KEY_EXIT,
  UI_KEY_GUIDE,
  UI_KEY_INFO,
  UI_KEY_CHANNEL_UP,
  UI_KEY_CHANNEL_DOWN,
  UI_KEY_PLAY_PAUSE,
  UI_KEY_STOP,
  UI_KEY_REWIND,
  UI_KEY_FAST_FORWARD,
  UI_KEY_RECORD,
  UI_KEY_RED,
  UI_KEY_GREEN,
  UI_KEY_YELLOW,
  UI_KEY_BLUE,
  UI_KEY_DIGIT_0,
  UI_KEY_DIGIT_1,
  UI_KEY_DIGIT_2,
  UI_KEY_DIGIT_3,
  UI_KEY_DIGIT_4,
  UI_KEY_DIGIT_5,
  UI_KEY_DIGIT_6,
  UI_KEY_DIGIT_7,
  UI_KEY_DIGIT_8,
  UI_KEY_DIGIT_9,
  UI_KEY_CLEAR,
  UI_KEY_POWER,
  UI_KEY_APPS,
  UI_KEY_NETFLIX,
  UI_KEY_MIC,
  UI_KEY_NUMBER_MODE,
  UI_KEY_TEXT,
  UI_KEY_EXTRA_1,
  UI_KEY_EXTRA_2,
  UI_KEY_EXTRA_3,
  UI_KEY_EXTRA_4,
  UI_KEY_EXTRA_5,
  UI_KEY_EXTRA_6,
  UI_KEY_EXTRA_7,
  UI_KEY_EXTRA_8,
  UI_KEY_COUNT,
};

struct ui_tuner {
  char state[16];
  uint32_t frequency_hz;
  double megabits_per_second;
};

enum ui_network_kind {
  UI_NETWORK_NONE,
  UI_NETWORK_ETHERNET,
  UI_NETWORK_WIFI,
};

struct ui_network {
  enum ui_network_kind kind;
  char ssid[UI_TEXT];
  int rssi_dbm;
  int bars;
  char address[UI_TEXT];
  char wifi_ssid[UI_TEXT];
};

enum ui_address_link { UI_ADDRESS_ETHERNET, UI_ADDRESS_WIFI, UI_ADDRESS_LINKS };
enum ui_address_choice {
  UI_ADDRESS_AUTOMATIC, UI_ADDRESS_FIXED, UI_ADDRESS_OUTSIDE, UI_ADDRESS_TAKEN,
  UI_ADDRESS_REFUSED, UI_ADDRESS_CHOICES
};
enum ui_address_outcome {
  UI_ADDRESS_KEPT, UI_ADDRESS_RETURNED, UI_ADDRESS_NOW_AUTOMATIC, UI_ADDRESS_IN_USE,
  UI_ADDRESS_NO_ROUTER, UI_ADDRESS_WAIT_FOR_UPDATE, UI_ADDRESS_NOT_SAVED,
};

struct ui_address_state {
  struct ui_address_network network;
  uint32_t current;
  uint32_t fixed;
  enum ui_address_choice choice;
};

struct ui_address_handlers {
  void (*try_address)(enum ui_address_link link, uint32_t address);
  void (*use_automatic)(enum ui_address_link link);
  void (*answer)(int keep);
};

#define UI_TEMPERATURE_HOURS 24

struct ui_temperature_range {
  int low;
  int high;
};

struct ui_temperature_history {
  int disk_hourly[UI_TEMPERATURE_HOURS];
  int box_hourly[UI_TEMPERATURE_HOURS];
  int hours_with_data;
  struct ui_temperature_range disk_today;
  struct ui_temperature_range box_today;
  int disk_week_change;
};

enum ui_cec_reply {
  UI_CEC_NOT_CHECKED,
  UI_CEC_NO_REPLY,
  UI_CEC_TV_ON,
  UI_CEC_TV_STANDBY,
  UI_CEC_TV_TURNING_ON,
  UI_CEC_TV_TURNING_OFF,
};

struct ui_sensors {
  int signal_read;
  int signal_percent[UI_TUNERS];
  int quality_percent[UI_TUNERS];
  double recording_gb_per_hour;
  int recording_count;
  int disk_checked;
  int disk_passed;
  long disk_hours;
  long disk_starts;
  long disk_worn_sectors;
  long disk_new_link_errors;
  int disk_celsius;
  char disk_model[UI_TEXT];
  int box_celsius;
  int guide_programmes;
  double guide_days;
  int tv_connected;
  int tv_lines;
  int tv_hertz;
  char tv_name[UI_TEXT];
  char tv_model[UI_TEXT];
  enum ui_cec_reply cec_reply;
  char cec_name[UI_TEXT];
  long uptime_seconds;
  int restarted_after_freezing;
  struct ui_temperature_history temperatures;
  long disk_link_resets;
};

#define UI_HEALTH_ROWS 8
#define UI_HEALTH_DETAIL_ROWS 7
#define UI_HEALTH_NO_METER -1

struct ui_health_row {
  char label[UI_TEXT];
  char value[UI_LONG_TEXT];
  char note[UI_TEXT];
  int muted;
  int needs_attention;
  int failing;
  int busy;
  int meter_percent;
};

enum ui_disk_verdict {
  UI_DISK_UNKNOWN,
  UI_DISK_GOOD,
  UI_DISK_WATCH,
  UI_DISK_FAILING,
};

struct ui_health_detail {
  int shows_signal;
  int shows_speed;
  char footnote[UI_LONG_TEXT];
  int shows_temperature_chart;
  int shows_space_chart;
  enum ui_disk_verdict disk_verdict;
  int used_percent;
  int space_low;
  char title[UI_TEXT];
  int count;
  struct ui_health_row rows[UI_HEALTH_DETAIL_ROWS];
};

struct ui_health {
  int count;
  struct ui_health_row rows[UI_HEALTH_ROWS];
  struct ui_health_detail details[UI_HEALTH_ROWS];
};

struct ui_guide_status {
  int64_t updated_at;
  int updating;
  int channels;
  int channels_with_programmes;
};

enum ui_channel_scan_stage {
  UI_CHANNEL_SCAN_IDLE,
  UI_CHANNEL_SCAN_CHECKING_FREQUENCIES,
  UI_CHANNEL_SCAN_SCANNING,
  UI_CHANNEL_SCAN_ADDING_CHANNELS,
  UI_CHANNEL_SCAN_DONE,
  UI_CHANNEL_SCAN_FAILED,
};

enum ui_channel_scan_refusal {
  UI_CHANNEL_SCAN_ALLOWED,
  UI_CHANNEL_SCAN_RECORDING_NOW,
  UI_CHANNEL_SCAN_RECORDING_SOON,
  UI_CHANNEL_SCAN_ALREADY_RUNNING,
  UI_CHANNEL_SCAN_NOT_WEAK,
};

#define UI_WEAK_GROUPS 16
#define UI_WEAK_UNREADABLE -1

struct ui_weak_group {
  uint32_t frequency_hz;
  char name[UI_TEXT];
  char names[UI_LONG_TEXT];
  int channels;
  int strength_percent;
  int errors;
  int64_t checked_at;
  int checked_again;
};

enum ui_weak_outcome {
  UI_WEAK_NOTHING,
  UI_WEAK_STRONG_NOW,
  UI_WEAK_ADDED_ANYWAY,
  UI_WEAK_STILL_WEAK,
  UI_WEAK_RECORDING_NOW,
  UI_WEAK_RECORDING_SOON,
  UI_WEAK_TUNERS_BUSY,
  UI_WEAK_FAILED,
};

struct ui_weak_result {
  int number;
  enum ui_weak_outcome outcome;
  char name[UI_TEXT];
  int channels_added;
};

struct ui_channel_scan_status {
  enum ui_channel_scan_stage stage;
  enum ui_channel_scan_refusal refusal;
  int frequencies_checked;
  int frequencies_total;
  int frequencies_found;
  int muxes_scanned;
  int muxes_total;
  int channels_before;
  int channels_after;
  char problem[UI_TEXT];
  int weak_count;
  struct ui_weak_group weak[UI_WEAK_GROUPS];
  uint32_t weak_checking_hz;
  struct ui_weak_result weak_result;
};

#define UI_SIGNAL_GROUPS 24
#define UI_SIGNAL_WEAK_PERCENT 50
#define UI_SIGNAL_WEAK_DAMAGED_MINUTES 2

struct ui_signal_group {
  uint32_t frequency_hz;
  char names[UI_LONG_TEXT];
  char name[UI_TEXT];
  int channels;
  int checked;
  int checked_seconds_ago;
  int locked;
  int strength_percent;
  int errors;
  int damaged_minutes;
};

struct ui_signal {
  int count;
  int checking;
  int tuner_free;
  struct ui_signal_group groups[UI_SIGNAL_GROUPS];
};

enum ui_speed_state {
  UI_SPEED_IDLE,
  UI_SPEED_TESTING,
  UI_SPEED_DONE,
  UI_SPEED_NO_INTERNET,
  UI_SPEED_UNAVAILABLE,
};

struct ui_speed {
  enum ui_speed_state state;
  int seconds_left;
  double megabits_per_second;
  int64_t tested_at;
};

int ui_signal_weak(const struct ui_signal_group *group);

struct ui_status {
  struct ui_tuner tuners[UI_TUNERS];
  char version[UI_TEXT];
  char address[UI_TEXT];
  char clock[UI_TEXT];
  char date[UI_TEXT];
  double disk_free_gb;
  double disk_total_gb;
  struct ui_network network;
  int64_t now;
  int clock_24_hour;
  struct ui_sensors sensors;
  struct ui_guide_status guide;
  struct ui_channel_scan_status channel_scan;
  int recordings_in_progress;
  int recording_due;
  char outside_stream[UI_LONG_TEXT];
  char outside_app_stream[UI_LONG_TEXT];
  struct ui_signal signal;
  int checking;
  struct ui_speed speed;
};

void ui_health_describe(const struct ui_status *status, int tv_power_control,
  struct ui_health *health);
void ui_health_describe_since(int64_t now, int64_t then, char *out, size_t size);

#define UI_OLD_DISK_HOURS 70000
#define UI_LOW_SPACE_HOURS 20

enum ui_disk_concern {
  UI_DISK_CONCERN_NONE,
  UI_DISK_CONCERN_OLD,
  UI_DISK_CONCERN_WORN,
  UI_DISK_CONCERN_FAILING,
};

enum ui_disk_concern ui_disk_concern(const struct ui_sensors *sensors);
double ui_hd_gb_per_hour(const struct ui_sensors *sensors);

enum ui_definition {
  UI_DEFINITION_UNKNOWN,
  UI_DEFINITION_SD,
  UI_DEFINITION_HD,
};

enum ui_channel_filter {
  UI_CHANNEL_FILTER_ALL,
  UI_CHANNEL_FILTER_HD,
  UI_CHANNEL_FILTER_SD,
  UI_CHANNEL_FILTER_COUNT,
};

enum ui_resolution {
  UI_RESOLUTION_AUTOMATIC,
  UI_RESOLUTION_1080P,
  UI_RESOLUTION_1080I,
  UI_RESOLUTION_720P,
  UI_RESOLUTION_COUNT,
};

enum ui_picture_rate {
  UI_PICTURE_RATE_50,
  UI_PICTURE_RATE_60,
  UI_PICTURE_RATE_COUNT,
};

enum ui_four_three {
  UI_FOUR_THREE_BARS,
  UI_FOUR_THREE_FILL,
  UI_FOUR_THREE_STRETCH,
  UI_FOUR_THREE_COUNT,
};

enum ui_surround_sound {
  UI_SURROUND_AUTOMATIC,
  UI_SURROUND_STEREO_ONLY,
  UI_SURROUND_COUNT,
};

struct ui_channel {
  int number;
  char name[UI_TEXT];
  char now[UI_LONG_TEXT];
  char next[UI_LONG_TEXT];
  char service[UI_TEXT];
  int definition;
  int64_t now_start;
  int64_t now_stop;
  int favourite;
  char uuid[UI_CHANNEL_UUID_SIZE];
  int recording_now;
  int now_rating;
  int blocked;
  int hidden;
  int subtitles_offered;
  int radio;
};

struct ui_recording {
  char title[UI_LONG_TEXT];
  char detail[UI_LONG_TEXT];
  char path[UI_LONG_TEXT * 2];
  char uuid[UI_TEXT];
  char subtitle[UI_LONG_TEXT];
  char channel[UI_TEXT];
  int64_t start_time;
  int64_t stop_time;
  int duration_seconds;
  int64_t size_bytes;
  int position_seconds;
  int watched;
  int recording_now;
  char channel_uuid[UI_CHANNEL_UUID_SIZE];
  char series[UI_TEXT];
  int protected;
  int64_t watched_at;
  int rating;
  int blocked;
  int season;
  int episode;
  int64_t deleted_at;
  int64_t played_at;
  int pinned;
  int series_pinned;
  int damaged;
  int childrens;
  int64_t began_at;
};

enum ui_recording_action {
  UI_RECORDING_PLAY,
  UI_RECORDING_CONTINUE,
  UI_RECORDING_DELETE,
  UI_RECORDING_STOP,
  UI_RECORDING_MARK_WATCHED,
  UI_RECORDING_MARK_UNWATCHED,
  UI_RECORDING_PROTECT,
  UI_RECORDING_UNPROTECT,
  UI_RECORDING_DELETE_NOW,
  UI_RECORDING_RESTORE,
  UI_RECORDING_PIN,
  UI_RECORDING_UNPIN,
  UI_RECORDING_PIN_SERIES,
  UI_RECORDING_UNPIN_SERIES,
  UI_RECORDING_FIND_NEXT_AIRING,
  UI_RECORDING_RECORD_NEXT_AIRING,
  UI_RECORDING_START_OVER,
};

#define UI_GUIDE_CHANNELS 200

enum ui_guide_event_flag {
  UI_GUIDE_HAS_SERIES = 1,
  UI_GUIDE_ONE_OFF = 2,
};

struct ui_guide_event {
  int64_t start;
  int64_t stop;
  uint32_t id;
  uint32_t title;
  uint32_t subtitle;
  uint32_t description;
  uint16_t channel;
  uint16_t flags;
  uint8_t rating;
  uint8_t advice;
};

struct ui_guide_channel {
  int number;
  char name[UI_TEXT];
  int first_event;
  int event_count;
};

struct ui_guide {
  int live;
  int channel_count;
  struct ui_guide_channel channels[UI_GUIDE_CHANNELS];
  int event_count;
  struct ui_guide_event *events;
  char *text;
  uint32_t text_size;
};

enum ui_guide_mark_state {
  UI_GUIDE_SCHEDULED = 1,
  UI_GUIDE_RECORDING,
};

struct ui_guide_mark {
  uint32_t event_id;
  uint8_t state;
  uint8_t series;
};

enum ui_guide_action {
  UI_GUIDE_RECORD,
  UI_GUIDE_RECORD_SERIES,
  UI_GUIDE_CANCEL,
  UI_GUIDE_CANCEL_SERIES,
  UI_GUIDE_RECORD_LIVE,
  UI_GUIDE_STOP_AND_CANCEL_SERIES,
};

#define UI_SCHEDULE_LIMIT 128
#define UI_SERIES_LIMIT 64

struct ui_scheduled {
  char uuid[UI_TEXT];
  char series[UI_TEXT];
  char title[UI_LONG_TEXT];
  char subtitle[UI_LONG_TEXT];
  char channel[UI_TEXT];
  int64_t start;
  int64_t stop;
  int recording_now;
  int clash;
  int clash_skipped;
  int start_early;
  int finish_late;
  int by_time;
};

struct ui_series_rule {
  char uuid[UI_TEXT];
  char title[UI_LONG_TEXT];
  char channel[UI_TEXT];
  int upcoming;
  int64_t next_start;
  int start_early;
  int finish_late;
  int keep;
  int watch;
  int channels;
  int record_repeats;
  int paused;
  int words;
};

#define UI_KEEP_DEFAULT -1

struct ui_recording_rules {
  int start_early;
  int finish_late;
  int keep;
  int channels;
  int record_repeats;
};

enum ui_schedule_action {
  UI_SCHEDULE_CANCEL,
  UI_SCHEDULE_STOP,
  UI_SCHEDULE_CANCEL_SERIES,
  UI_SCHEDULE_SKIP_NETWORK,
  UI_SCHEDULE_PAUSE_SERIES,
  UI_SCHEDULE_RESUME_SERIES,
};

#define UI_CLASH_LIMIT 8
#define UI_CLASH_NETWORKS 6
#define UI_PRIORITY_ONE_OFFS "one-offs"

struct ui_clash_network {
  char name[UI_TEXT];
  char shows[UI_LONG_TEXT];
  char uuid[UI_TEXT];
  int skipped;
};

struct ui_clash {
  int64_t start;
  int64_t stop;
  int tuners;
  struct ui_clash_network networks[UI_CLASH_NETWORKS];
  int network_count;
};

struct ui_clash_prompt {
  struct ui_clash clash;
  char title[UI_LONG_TEXT];
  char channel[UI_TEXT];
  char uuid[UI_TEXT];
  char series[UI_TEXT];
  char skip_name[UI_TEXT];
  char skip_uuid[UI_TEXT];
};

struct ui_channel_icon {
  int number;
  int width;
  int height;
  const uint32_t *pixels;
};

#define UI_LOGO_GUIDE_WIDTH 64
#define UI_LOGO_GUIDE_HEIGHT 36
#define UI_LOGO_ROW_WIDTH 88
#define UI_LOGO_ROW_HEIGHT 44
#define UI_LOGO_SHEET_WIDTH 80
#define UI_LOGO_SHEET_HEIGHT 24
#define UI_LOGO_LARGE_WIDTH 240
#define UI_LOGO_LARGE_HEIGHT 120
#define UI_PICTURE_WIDTH 910
#define UI_PICTURE_HEIGHT 404
#define UI_DESIGN_WIDTH 1280
#define UI_DESIGN_HEIGHT 720
#define UI_SHARP_PX(design_px) (((design_px) * 3 + 1) / 2)
#define UI_SHARP_PIXELS(width, height) (UI_SHARP_PX(width) * UI_SHARP_PX(height))

struct ui_channel_logo {
  int number;
  const uint32_t *guide;
  const uint32_t *row;
  const uint32_t *sheet;
};

struct ui_programme_details {
  uint32_t event_id;
  char episode[UI_TEXT];
  const uint32_t *picture;
  const uint32_t *fallback_logo;
  int finished;
};

enum ui_player_state {
  UI_PLAYER_IDLE,
  UI_PLAYER_TUNING,
  UI_PLAYER_PLAYING,
  UI_PLAYER_FAILED,
  UI_PLAYER_PAUSED,
  UI_PLAYER_STARTING,
};

enum ui_stream_state {
  UI_STREAM_NONE,
  UI_STREAM_CONNECTING,
  UI_STREAM_PLAYING,
  UI_STREAM_SILENT,
};

struct ui_stream_now {
  char id[UI_CHANNEL_UUID_SIZE];
  enum ui_stream_state state;
  char title[UI_LONG_TEXT];
};

#define UI_STATION_SILENT_TEXT "This station isn't playing right now"
#define UI_CHANNEL_SILENT_TEXT "This channel isn't playing right now"
#define UI_STREAM_CHECK_TEXT "Checked again every minute"

struct ui_playback_handlers {
  void (*set_skip_back)(int seconds);
  void (*set_skip_forward)(int seconds);
  void (*set_live_pause_hours)(int hours);
};

struct ui_timeshift {
  int ready;
  int shifted;
  int paused;
  int speed;
  int behind_seconds;
  int buffered_seconds;
  int64_t kept_since;
  int disk_full;
};

enum ui_media {
  UI_MEDIA_CHANNEL,
  UI_MEDIA_RECORDING,
  UI_MEDIA_FILE,
};

struct ui_wifi_network {
  char ssid[UI_TEXT];
  char band[8];
  int bars;
  int secured;
  int saved;
};

enum ui_wifi_join {
  UI_WIFI_JOIN_IDLE,
  UI_WIFI_JOIN_WORKING,
  UI_WIFI_JOIN_CONNECTED,
  UI_WIFI_JOIN_FAILED,
  UI_WIFI_JOIN_SAVE_FAILED,
};

enum ui_bluetooth_result {
  UI_BLUETOOTH_RESULT_NONE,
  UI_BLUETOOTH_RESULT_PAIRED,
  UI_BLUETOOTH_RESULT_NOT_FOUND,
  UI_BLUETOOTH_RESULT_FAILED,
};

struct ui_bluetooth {
  int running;
  int available;
  int pairing;
  int connecting;
  enum ui_bluetooth_result result;
  int paired;
  int connected;
  int battery;
  int voice;
  char name[UI_TEXT];
};

#define UI_GAME_PAD_FOUND_LIMIT 4
#define UI_ADDRESS_TEXT 18

enum ui_game_pad_result {
  UI_GAME_PAD_RESULT_NONE,
  UI_GAME_PAD_RESULT_PAIRED,
  UI_GAME_PAD_RESULT_FAILED,
  UI_GAME_PAD_RESULT_NOT_FOUND,
  UI_GAME_PAD_RESULT_REMOTE_BUSY,
};

struct ui_game_pad_found {
  char address[UI_ADDRESS_TEXT];
  char name[UI_TEXT];
};

struct ui_game_pad {
  int searching;
  int pairing;
  int saved;
  int connected;
  enum ui_game_pad_result result;
  char name[UI_TEXT];
  int found_count;
  struct ui_game_pad_found found[UI_GAME_PAD_FOUND_LIMIT];
};

enum ui_game_voice {
  UI_GAME_VOICE_AUSTRALIAN, UI_GAME_VOICE_AMERICAN, UI_GAME_VOICE_OFF, UI_GAME_VOICE_COUNT
};

#define UI_BUILT_IN_GAMES 6
#define UI_GOLF_GAME 4

struct ui_game_choices {
  enum game_difficulty difficulty;
  int simple;
  enum ui_game_voice voice;
  int music;
};

#define UI_EXTRA_BUTTON_LIMIT 8

enum ui_remote_button {
  UI_BUTTON_NETFLIX, UI_BUTTON_APPS, UI_BUTTON_EXTRA,
  UI_BUTTON_COUNT = UI_BUTTON_EXTRA + UI_EXTRA_BUTTON_LIMIT
};

enum ui_button_place {
  UI_BUTTON_NOTHING, UI_BUTTON_LIVE_TV, UI_BUTTON_GUIDE, UI_BUTTON_RECORDINGS, UI_BUTTON_RADIO,
  UI_BUTTON_GAMES, UI_BUTTON_SEARCH, UI_BUTTON_CHANNEL, UI_BUTTON_PLACE_COUNT
};

struct ui_button_choice {
  enum ui_button_place place;
  char channel[UI_CHANNEL_UUID_SIZE];
};

struct ui_settings_handlers {
  void (*scan_wifi)(void);
  void (*join_wifi)(const char *ssid, const char *password);
  void (*set_clock_24_hour)(int enabled);
  void (*set_up_remote)(void);
  void (*set_tv_control)(int enabled);
  void (*set_channel_filter)(enum ui_channel_filter filter);
  void (*set_developer_mode)(int enabled);
  void (*remove_developer_keys)(void);
  void (*set_channel_logos)(int enabled);
  void (*set_programme_pictures)(int enabled);
  void (*set_auto_update)(int enabled);
  void (*check_updates)(void);
  void (*install_update)(void);
  void (*revert_update)(void);
  void (*pair_remote)(void);
  void (*cancel_pairing)(void);
  void (*forget_remote)(void);
  void (*set_resolution)(enum ui_resolution resolution);
  void (*answer_resolution)(int keep);
  void (*set_tv_remote)(int enabled);
  void (*set_voice_search)(int enabled);
  void (*set_screensaver)(int enabled);
  void (*set_screensaver_minutes)(int minutes);
  void (*set_favourites_only)(int radio, int enabled);
  void (*set_recording_sharing)(int enabled);
  void (*set_games_menu)(int enabled);
  void (*set_ad_break_detection)(int enabled);
  void (*set_skip_ad_breaks)(int enabled);
  void (*set_follow_tv)(int enabled);
  void (*set_standby_after)(int minutes);
  void (*set_menu_sounds)(int enabled);
  void (*set_start_early)(int minutes);
  void (*set_finish_late)(int minutes);
  void (*set_keep_episodes)(int keep);
  void (*set_watch_channels)(int channels);
  void (*set_game_fill)(int enabled);
  void (*set_game_backdrop)(int enabled);
  void (*set_corner_goals)(int choice);
  void (*set_menu_title)(int choice, const char *name);
  void (*set_menu_title_fade)(int enabled);
  void (*set_away_from_home)(int enabled);
  void (*sign_out_of_tailscale)(void);
  void (*set_app_login)(int enabled);
  void (*reset_app_login)(void);
  void (*remove_computer)(const char *id);
  void (*set_hide_scroll_bars)(int hide);
  void (*set_scroll_bar_inset)(int design_px);
  void (*set_make_room)(int enabled);
  void (*set_auto_delete_watched)(int enabled);
  void (*set_surround_sound)(enum ui_surround_sound choice);
  void (*set_rating_limit)(enum ui_rating_limit limit);
  void (*set_unrated_needs_pin)(int needs_pin);
  void (*set_channel_blocked)(const char *uuid, int blocked);
  void (*set_channel_hidden)(const char *uuid, int hidden);
  void (*set_play_next_episode)(int enabled);
  void (*set_radio_move)(int choice);
  void (*set_radio_dim)(int choice);
  void (*set_radio_black)(int choice);
  void (*set_radio_menu)(int shown);
  void (*search_game_pads)(void);
  void (*pair_game_pad)(const char *address);
  void (*cancel_game_pad_search)(void);
  void (*forget_game_pad)(void);
  void (*set_game_tips_seen)(int seen);
  void (*set_game_choices)(int game, const struct ui_game_choices *choices);
  void (*play_game)(int game);
  void (*set_games_free_play)(int allowed);
  void (*set_button_choice)(int button, const struct ui_button_choice *choice);
  void (*set_pin_hours)(const struct ui_pin_hours *hours);
  void (*set_unlock_minutes)(int minutes);
  void (*set_keep_deleted)(int keep);
  void (*add_button)(void);
  void (*remove_button)(int button);
  void (*set_follow_late_programmes)(int enabled);
  void (*set_network_symbol_always)(int always);
};

struct ui_game_picture {
  int fill;
  int backdrop;
  char fill_note[UI_TEXT];
  char backdrop_note[UI_TEXT];
};

#define UI_GAME_FILE_LIMIT 64
#define UI_RECORDINGS_SORT_COUNT 4
#define UI_GAMES_SORT_COUNT 6
#define UI_GAME_PATH_TEXT 256

enum ui_game_system {
  UI_GAME_NES, UI_GAME_GAME_BOY, UI_GAME_GAME_BOY_COLOR, UI_GAME_SUPER_NINTENDO,
  UI_GAME_GAME_BOY_ADVANCE, UI_GAME_MEGA_DRIVE, UI_GAME_MASTER_SYSTEM, UI_GAME_GAME_GEAR,
  UI_GAME_PLAYSTATION, UI_GAME_ATARI_2600, UI_GAME_SYSTEM_COUNT,
};

struct ui_game_file {
  char name[UI_TEXT];
  char path[UI_GAME_PATH_TEXT];
  enum ui_game_system system;
  int on_usb;
  int saved;
  int progress;
  int64_t last_played;
  int64_t added;
};

enum ui_game_art {
  UI_GAME_ART_COVER, UI_GAME_ART_TILE, UI_GAME_ART_FIELD, UI_GAME_ART_SPRITES, UI_GAME_ART_TITLES,
  UI_GAME_ART_COUNT,
};

enum ui_end_title {
  UI_END_GAME_OVER, UI_END_YOU_WIN, UI_END_ROUND_OVER, UI_END_NEW_BEST, UI_END_HOLE_IN_ONE,
  UI_END_EAGLE, UI_END_BIRDIE, UI_END_PAR, UI_END_BOGEY, UI_END_WELL_PLAYED, UI_END_TITLE_COUNT,
};

struct ui_game_art_request {
  int game;
  int cover_width;
  int cover_height;
  int tile_percent;
  int backdrop;
};

enum ui_cover_cell {
  UI_COVER_HERO, UI_COVER_LOGO, UI_COVER_SPRITE1, UI_COVER_SPRITE2, UI_COVER_SPRITE3,
  UI_COVER_CELLS,
};

#define UI_COVER_IMAGES 160

struct ui_cover_need {
  enum ui_cover_cell cell;
  int scale_percent;
};

struct ui_cover_picture {
  uint32_t *pixels;
  int width;
  int height;
};

struct ui_game_cover {
  struct ui_cover_picture plate;
  struct ui_cover_picture images[UI_COVER_IMAGES];
  int image_count;
  struct ui_cover_picture band;
  uint8_t *logo_mask;
};

#define UI_BOARD_EVENTS 64
#define UI_BOARD_HINT_SHIFT 0x1U
#define UI_BOARD_ANNOUNCER 0x2U

struct ui_board_place {
  int x;
  int y;
  int width;
  int height;
};

struct ui_engine_sound {
  float rev;
  float load;
  float squeal;
};

struct ui_game_thumbs {
  struct ui_cover_picture detailed;
  struct ui_cover_picture simple;
};

struct ui_games_handlers {
  void (*play_file)(const struct ui_game_file *file);
  void (*pause_file)(int paused);
  void (*restart_file)(void);
  void (*quit_file)(void);
  void (*press_file_key)(enum ui_key key);
  void (*save_best)(const char *game, int best);
  void (*sound)(const char *event);
  void (*delete_file)(const struct ui_game_file *file);
  void (*clear_progress)(const struct ui_game_file *file);
  void (*music)(const char *song);
  void (*pause_music)(int paused);
  int (*load_art)(const struct ui_game_art_request *request);
  void (*drop_art)(enum ui_game_art kind);
  void (*engine_sound)(const struct ui_engine_sound *sound);
  int (*cue)(const char *name, int big);
  void (*game_sounds)(const char *game);
};

struct ui_board_handlers {
  int (*start_board)(const char *game, const struct ui_board_place *place, int best,
    unsigned hints_seen);
  void (*key_board)(enum ui_key key, int released, int sends_release);
  int (*board_state)(void *out, size_t size);
  int (*board_event)(uint32_t *events);
  void (*pause_board)(int paused);
  void (*quit_board)(void);
  int (*board_snapshot)(const uint32_t **pixels, int *width, int *height);
  void (*next_stage_board)(void);
  int (*load_backdrop)(const struct ui_game_art_request *request);
  void (*voice_skipped_board)(void);
};

enum ui_update_state {
  UI_UPDATE_IDLE,
  UI_UPDATE_CHECKING,
  UI_UPDATE_DOWNLOADING,
  UI_UPDATE_READY,
  UI_UPDATE_INSTALLING,
};

enum ui_update_note {
  UI_UPDATE_NOTE_NONE,
  UI_UPDATE_NOTE_CURRENT,
  UI_UPDATE_NOTE_UNREACHABLE,
  UI_UPDATE_NOTE_REJECTED,
  UI_UPDATE_NOTE_NO_KEY,
  UI_UPDATE_NOTE_NO_CLOCK,
  UI_UPDATE_NOTE_DISK,
  UI_UPDATE_NOTE_INSTALL_FAILED,
};

struct ui_updates {
  int automatic;
  int install_requested;
  int waiting_for_recording;
  int rolled_back;
  int reverting;
  enum ui_update_state state;
  enum ui_update_note note;
  char current[UI_VERSION_TEXT];
  char available[UI_VERSION_TEXT];
  char failed[UI_VERSION_TEXT];
  char previous[UI_VERSION_TEXT];
  int64_t last_check;
};

struct ui_settings_actions {
  void (*update_guide)(void);
  void (*restart)(void);
  int (*check_status)(void);
  int (*test_speed)(void);
};

struct ui_developer {
  int enabled;
  int ready;
  int applied;
  int key_count;
};

#define UI_MCP_KEY_LIMIT 16
#define UI_MCP_KEYS_SHOWN 4
#define UI_MCP_KEY_ID 17
#define UI_MCP_KEY_NAME 161

struct ui_mcp_key {
  char id[UI_MCP_KEY_ID];
  char name[UI_MCP_KEY_NAME];
  char detail[UI_LONG_TEXT];
};

struct ui_mcp {
  int enabled;
  int delete_allowed;
  int count;
  struct ui_mcp_key keys[UI_MCP_KEY_LIMIT];
};

struct ui_mcp_handlers {
  void (*set_enabled)(int enabled);
  void (*set_delete)(int allowed);
  void (*remove_key)(const char *id);
};

struct ui_mcp_key_times {
  int64_t added_at;
  int64_t used_at;
  int64_t now;
  int clock_24_hour;
};

enum ui_away_state {
  UI_AWAY_OFF,
  UI_AWAY_SETTING_UP,
  UI_AWAY_SETUP_FAILED,
  UI_AWAY_STARTING,
  UI_AWAY_SIGN_IN,
  UI_AWAY_ON,
};

struct ui_away {
  enum ui_away_state state;
  int percent;
  char sign_in_link[256];
  char account[128];
  char name[128];
};

enum ui_app_login_state {
  UI_APP_LOGIN_OFF,
  UI_APP_LOGIN_WORKING,
  UI_APP_LOGIN_ON,
  UI_APP_LOGIN_CHANGED,
  UI_APP_LOGIN_FAILED,
};

#define UI_COMPUTERS_LIMIT 16

struct ui_computer {
  char id[17];
  char name[UI_TEXT];
  char detail[UI_TEXT];
};

struct ui_app_login {
  enum ui_app_login_state state;
  char address[64];
  char username[16];
  char password[64];
};

enum ui_update_answer {
  UI_UPDATE_ANSWER_PENDING,
  UI_UPDATE_ANSWER_INSTALL,
  UI_UPDATE_ANSWER_LATER,
};

typedef void (*ui_favourite_fn)(int channel_number, int favourite);
typedef void (*ui_sort_fn)(int recordings_sort, int games_sort);
typedef void (*ui_favourite_order_fn)(const int *channel_numbers, int count);
typedef void (*ui_update_answer_fn)(enum ui_update_answer answer);
typedef void (*ui_play_fn)(enum ui_media media, int index);

struct ui_pip_handlers {
  void (*show)(int index, int corner);
  void (*swap)(void);
  void (*corner)(int corner);
  void (*focus)(int window);
  void (*close)(void);
};

struct ui_pip_truth {
  int open;
  int big_index;
  int window_index;
  int window_focused;
  int unavailable;
};
typedef void (*ui_stop_fn)(void);
typedef void (*ui_pause_fn)(int paused);
typedef void (*ui_speed_fn)(int speed);
typedef void (*ui_skip_fn)(int seconds);
typedef int (*ui_refresh_fn)(uint32_t *count);
typedef void (*ui_recording_fn)(enum ui_recording_action action, int index);
typedef void (*ui_guide_action_fn)(enum ui_guide_action action, uint32_t event_id);
typedef void (*ui_schedule_fn)(enum ui_schedule_action action, const char *uuid);
typedef void (*ui_priority_fn)(const char (*order)[UI_TEXT], int count);
typedef void (*ui_record_fn)(enum ui_guide_action action, uint32_t event_id,
  const struct ui_recording_rules *padding);
#define UI_AD_MARK_LIMIT 64

struct ui_ad_mark {
  int start_seconds;
  int end_seconds;
};

enum ui_seek_picture_state {
  UI_SEEK_PICTURE_NONE,
  UI_SEEK_PICTURE_NOT_MADE,
  UI_SEEK_PICTURE_LOADING,
  UI_SEEK_PICTURE_READY,
};

struct ui_seek_picture_source {
  enum ui_seek_picture_state (*read)(int64_t time_ms, int width, int height, uint32_t *pixels,
    int64_t *shown_ms);
  void (*prepare)(int64_t time_ms, int width, int height);
};

#define UI_LIVE_CLASH_LIMIT 3

struct ui_live_record_clash {
  int channel_number;
  char title[UI_LONG_TEXT];
  char channel[UI_TEXT];
  int tuners;
  int count;
  char other_titles[UI_LIVE_CLASH_LIMIT][UI_LONG_TEXT];
  char other_channels[UI_LIVE_CLASH_LIMIT][UI_TEXT];
  char other_uuids[UI_LIVE_CLASH_LIMIT][UI_TEXT];
};

enum ui_live_clash_answer {
  UI_LIVE_CLASH_WATCH_RECORDING,
  UI_LIVE_CLASH_SKIP_OTHER,
  UI_LIVE_CLASH_DONT_RECORD,
};

typedef void (*ui_live_record_fn)(int channel_number, int minutes);
typedef void (*ui_live_record_clash_fn)(enum ui_live_clash_answer answer, const char *other_uuid);
typedef void (*ui_series_rules_fn)(const char *uuid, const struct ui_recording_rules *rules);
typedef void (*ui_recording_padding_fn)(const char *uuid, const struct ui_recording_rules *padding);
typedef void (*ui_watch_words_fn)(const char *words, int descriptions);
typedef void (*ui_programme_fn)(uint32_t event_id, int channel_number, int64_t start, int64_t stop,
  const char *title);

void ui_set_sharp(int sharp);
int ui_sharp(void);
int ui_px(int design_px);
void ui_create(void);
void ui_start_intro(int resync_hold_ms);
void ui_intro_skip(void);
enum ui_install_cover { UI_INSTALL_NONE, UI_INSTALL_RUNNING, UI_INSTALL_STOPPED };
void ui_set_install_hold(enum ui_install_cover wanted);
int ui_install_hold_showing(void);
void ui_set_player_handlers(ui_play_fn play, ui_stop_fn stop, ui_pause_fn pause);
void ui_set_pip_handlers(const struct ui_pip_handlers *handlers);
void ui_set_pip_corner(int corner);
int ui_pip_open(void);
int ui_pip_sync(const struct ui_pip_truth *truth);
void ui_pip_set_window_bars(int narrow_picture);
void ui_set_speed_handler(ui_speed_fn speed);
void ui_player_set_stream(const struct ui_stream_now *stream);
void ui_player_set_timeshift(const struct ui_timeshift *timeshift);
void ui_player_set_wishes(int paused, int speed);
void ui_player_set_picture_waits(int waits);
void ui_player_set_progress(int position_seconds, int length_seconds);
void ui_player_set_ad_break(int end_seconds, int skip_now);
void ui_player_set_ad_marks(const struct ui_ad_mark *marks, int count);
void ui_set_tempo_handler(void (*set)(int percent));
void ui_player_set_recording_no_signal(int no_signal);
void ui_player_set_tempo_allowed(int allowed);
void ui_player_end_tempo(void);
void ui_set_seek_picture_source(const struct ui_seek_picture_source *source);
void ui_set_skip_handler(ui_skip_fn skip);
void ui_set_recording_handler(ui_recording_fn recording);
void ui_set_deleted_handler(ui_recording_fn deleted);
void ui_player_update(enum ui_player_state state, const char *message);
int ui_watching(void);
const char *ui_animation_scene(void);
void ui_set_game_refresh(ui_refresh_fn refresh);
int ui_live_behind_menu(void);
void ui_update(const struct ui_status *status);
void ui_set_channels(const struct ui_channel *channels, int count);
void ui_set_recordings(const struct ui_recording *recordings, int count);
void ui_set_deleted_recordings(const struct ui_recording *recordings, int count);
void ui_set_next_airing(const char *recording_uuid, int64_t start);
void ui_set_guide(const struct ui_guide *guide);
void ui_set_guide_marks(const struct ui_guide_mark *marks, int count);
void ui_set_guide_handler(ui_guide_action_fn handler);
void ui_set_record_handler(ui_record_fn handler);
void ui_set_live_record_handlers(ui_live_record_fn manual, ui_live_record_clash_fn clash);
void ui_show_live_record_clash(const struct ui_live_record_clash *clash);
void ui_set_live_manual_recording(int channel_number, int64_t stop);
void ui_set_recording_rules(const struct ui_recording_rules *rules);
void ui_set_series_rules_handler(ui_series_rules_fn handler);
void ui_set_recording_padding_handler(ui_recording_padding_fn handler);
void ui_set_watch_words_handler(ui_watch_words_fn handler);
void ui_set_schedule(const struct ui_scheduled *recordings, int count,
  const struct ui_series_rule *series, int series_count);
void ui_set_schedule_handler(ui_schedule_fn handler);
void ui_set_clashes(const struct ui_clash *clashes, int count);
void ui_set_recording_priority(const char (*order)[UI_TEXT], int count);
void ui_set_priority_handler(ui_priority_fn handler);
void ui_show_clash_prompt(const struct ui_clash_prompt *prompt);
void ui_set_channel_icons(const struct ui_channel_icon *icons, int count);
void ui_set_channel_logos(const struct ui_channel_logo *logos, int count);
void ui_set_stream_logos(const struct ui_channel_logo *logos, int count);
void ui_set_programme_handler(ui_programme_fn handler);
void ui_set_programme_details(const struct ui_programme_details *details);
void ui_show_message(const char *message);
void ui_show_message_for(const char *message, int milliseconds);
void ui_show_agent_message(const char *message, int milliseconds);
int ui_box_message_showing(void);
void ui_show_refusal(const char *message);
void ui_show_learning(enum ui_key wanted, int step, int steps, int skippable);
void ui_show_volume(int level, int muted);
void ui_show_home(void);
enum ui_welcome_page { UI_WELCOME_PAGE_NONE, UI_WELCOME_PAGE_VIDEO, UI_WELCOME_PAGE_NO_VIDEO };
enum ui_welcome_answer { UI_WELCOME_ANSWER_NONE, UI_WELCOME_ANSWER_START, UI_WELCOME_ANSWER_SKIP };
typedef void (*ui_welcome_answer_fn)(enum ui_welcome_answer answer);
void ui_set_welcome_answer_handler(ui_welcome_answer_fn handler);
void ui_set_welcome_page(enum ui_welcome_page wanted);
int ui_welcome_page_showing(void);
int ui_welcome_page_has_room(void);
void ui_welcome_page_guard_keys(void);
void ui_welcome_play(void);
int ui_welcome_playing(void);
int ui_shows_video(void);
void ui_welcome_finish(void);
void ui_set_welcome_video_handler(void (*open)(void));
void ui_set_welcome_video_available(int available);

enum ui_place {
  UI_PLACE_NONE,
  UI_PLACE_LIVE_TV,
  UI_PLACE_GUIDE,
  UI_PLACE_GUIDE_TONIGHT,
  UI_PLACE_RECORDINGS,
  UI_PLACE_SCHEDULED,
  UI_PLACE_STATUS,
  UI_PLACE_SETTINGS,
  UI_PLACE_HELP,
  UI_PLACE_NETWORK,
  UI_PLACE_WIFI,
  UI_PLACE_POWER_AND_REMOTE,
  UI_PLACE_POWER,
  UI_PLACE_TV_POWER,
  UI_PLACE_REMOTE_SETUP,
  UI_PLACE_TV_REMOTE,
  UI_PLACE_BLUETOOTH,
  UI_PLACE_VOICE_SEARCH,
  UI_PLACE_CHANNELS,
  UI_PLACE_PICTURE_AND_SOUND,
  UI_PLACE_LOGOS,
  UI_PLACE_SUBTITLES,
  UI_PLACE_SUBTITLE_STYLE,
  UI_PLACE_SYSTEM,
  UI_PLACE_ABOUT,
  UI_PLACE_UPDATES,
  UI_PLACE_CLOCK,
  UI_PLACE_RESOLUTION,
  UI_PLACE_DEVELOPER,
  UI_PLACE_WEB_APP,
  UI_PLACE_FAVOURITES,
  UI_PLACE_SHOWN_CHANNELS,
  UI_PLACE_HD_AND_SD,
  UI_PLACE_SHARING,
  UI_PLACE_SCREENSAVER,
  UI_PLACE_SCREENSAVER_START,
  UI_PLACE_SCREENSAVER_PREVIEW,
  UI_PLACE_SLEEP_TIMER,
  UI_PLACE_STANDBY_WITH_TV,
  UI_PLACE_STANDBY_AFTER,
  UI_PLACE_RECORDING_SETTINGS,
  UI_PLACE_AD_BREAKS,
  UI_PLACE_GAMES_SETTINGS,
  UI_PLACE_GAMES_MENU,
  UI_PLACE_GAMES,
  UI_PLACE_SNAKE,
  UI_PLACE_TENNIS,
  UI_PLACE_BRICKS,
  UI_PLACE_RUNNER,
  UI_PLACE_GOLF,
  UI_PLACE_RACER,
  UI_PLACE_SIGNAL,
  UI_PLACE_DISK_SPACE,
  UI_PLACE_DISK_HEALTH,
  UI_PLACE_TEMPERATURE,
  UI_PLACE_GUIDE_STATUS,
  UI_PLACE_TV_STATUS,
  UI_PLACE_BOX,
  UI_PLACE_NETWORK_STATUS,
  UI_PLACE_EXTRA_TIME,
  UI_PLACE_KEEP_EPISODES,
  UI_PLACE_RECORD_WHEN_SHOWN,
  UI_PLACE_PLAY_GAME,
  UI_PLACE_YOUR_GAMES,
  UI_PLACE_ADD_GAMES,
  UI_PLACE_MENU_SOUNDS,
  UI_PLACE_WATCH_CHANNELS,
  UI_PLACE_RESTART,
  UI_PLACE_UPDATE_GUIDE,
  UI_PLACE_GAME_PICTURE_SIZE,
  UI_PLACE_GAME_BACKDROP,
  UI_PLACE_CORNER_GOALS,
  UI_PLACE_MENU_TITLE,
  UI_PLACE_MENU_TITLE_FADE,
  UI_PLACE_SURROUND_SOUND,
  UI_PLACE_RADIO,
  UI_PLACE_RADIO_SCREEN,
  UI_PLACE_FAVOURITE_STATIONS,
  UI_PLACE_RADIO_GUIDE,
  UI_PLACE_SHOWN_STATIONS,
  UI_PLACE_GAME_PAD,
  UI_PLACE_GAMES_FREE_PLAY,
  UI_PLACE_REMOTE_BUTTONS,
  UI_PLACE_RADIO_SETTINGS,
  UI_PLACE_PICTURE,
  UI_PLACE_SOUND,
  UI_PLACE_RECORDING_SPACE,
  UI_PLACE_PLAYBACK,
  UI_PLACE_SKIP_LENGTH,
  UI_PLACE_LIVE_PAUSE,
  UI_PLACE_SSH_ACCESS,
  UI_PLACE_MCP_SERVER,
  UI_PLACE_HTTP_API,
  UI_PLACE_KIDS,
  UI_PLACE_KIDS_SETTINGS,
  UI_PLACE_NETWORK_SYMBOL,
  UI_PLACE_IP_ADDRESS,
  UI_PLACE_COUNT,
};

enum ui_corner_goals {
  UI_CORNER_GOALS_OFF, UI_CORNER_GOALS_RARELY, UI_CORNER_GOALS_SOMETIMES, UI_CORNER_GOALS_OFTEN,
  UI_CORNER_GOALS_COUNT
};

enum ui_menu_title {
  UI_MENU_TITLE_FREETVBOX, UI_MENU_TITLE_GREETING, UI_MENU_TITLE_CUSTOM, UI_MENU_TITLE_COUNT
};

#define UI_MENU_TITLE_NAME_LIMIT 20
#define UI_SCREENSAVER_MINUTE_CHOICES {5, 10, 15, 30}
#define UI_SCROLL_BAR_INSET_CHOICES {0, 1, 2, 3, 4, 5, 6, 8, 12}
#define UI_SCROLL_BAR_INSET_CHOICE_COUNT 9
#define UI_SCROLL_BAR_INSET_DEFAULT 2

enum ui_playback { UI_PLAYBACK_PAUSE, UI_PLAYBACK_PLAY, UI_PLAYBACK_STOP };

enum ui_voice_block {
  UI_VOICE_BLOCK_NONE,
  UI_VOICE_BLOCK_BUSY,
  UI_VOICE_BLOCK_QUESTION,
};

void ui_open_place(enum ui_place place);
int ui_open_programme(uint32_t event_id);
int ui_zap_channel(int delta);
int ui_playback(enum ui_playback command);
int ui_stop_live(void);
int ui_show_now_playing(void);
int ui_watched_channel_number(void);
enum ui_voice_block ui_voice_blocked(void);
int ui_watch_channel(int number);
int ui_channel_number_hidden(int number);
void ui_watch_recording(int index, enum ui_recording_action action);
void ui_watch_recording_from_web(int index);
int ui_follow_recording(int index);
void ui_leave_for_standby(void);
int ui_watching_recording(void);
void ui_handle_key(enum ui_key key);
void ui_apply_key(enum ui_key key);
const char *ui_key_name(enum ui_key key);
void ui_set_settings_handlers(const struct ui_settings_handlers *handlers);
#define UI_UNINSTALL_TEXT 320

enum ui_uninstall_stage {
  UI_UNINSTALL_CLOSED,
  UI_UNINSTALL_READING,
  UI_UNINSTALL_NEEDS_COMPUTER,
  UI_UNINSTALL_BLOCKED,
  UI_UNINSTALL_READY,
  UI_UNINSTALL_REQUESTING,
  UI_UNINSTALL_REFUSED,
  UI_UNINSTALL_RESTARTING,
  UI_UNINSTALL_CANCELLED_NOTE,
};

struct ui_uninstall {
  enum ui_uninstall_stage stage;
  long fetch_recordings;
  long set_aside;
  long kept_recordings;
  long freetvbox_recordings;
  double freetvbox_bytes;
  char message[UI_UNINSTALL_TEXT];
};

struct ui_uninstall_handlers {
  void (*open)(void);
  void (*confirm)(int keep);
  void (*close)(void);
};

void ui_set_uninstall_handlers(const struct ui_uninstall_handlers *handlers);
void ui_set_uninstall(const struct ui_uninstall *facts);
void ui_uninstall_open(void);
int ui_uninstall_showing(void);
int ui_uninstall_handle_key(enum ui_key key);
void ui_set_settings_actions(const struct ui_settings_actions *handlers);
void ui_set_wifi_networks(const struct ui_wifi_network *networks, int count, int scanning);

struct ui_weak_channels_handlers {
  void (*check_again)(uint32_t frequency_hz);
  void (*add_anyway)(uint32_t frequency_hz);
};

void ui_set_weak_channels_handlers(const struct ui_weak_channels_handlers *handlers);
void ui_set_wifi_join(enum ui_wifi_join state);
void ui_set_clock_24_hour(int enabled);
void ui_set_menu_title(enum ui_menu_title choice, const char *name);
enum ui_menu_title ui_menu_title(void);
const char *ui_menu_title_name(void);
const char *ui_menu_greeting(void);
void ui_set_menu_title_fade(int enabled);
int ui_menu_title_fades(void);
void ui_set_screensaver(int enabled, int start_after_minutes);
void ui_set_screensaver_held(int held);
void ui_set_corner_goals(enum ui_corner_goals choice);
int ui_screensaver_take_key(enum ui_key key);
int ui_screensaver_resting(void);
int ui_screensaver_showing(void);
void ui_set_games_menu(int enabled);
void ui_set_games_free_play(int allowed);
void ui_set_menu_sounds(int enabled);
void ui_set_network_symbol_always(int always);
void ui_set_address_handlers(const struct ui_address_handlers *handlers);
void ui_set_addresses(const struct ui_address_state *links);
void ui_address_outcome(enum ui_address_link link, enum ui_address_outcome outcome,
  uint32_t address);
void ui_address_confirm_show(enum ui_address_link link, uint32_t address, uint32_t previous,
  int seconds_left);

void ui_set_hide_scroll_bars(int hide);
void ui_set_radio_move(int choice);
void ui_set_radio_dim(int choice);
void ui_set_radio_black(int choice);
int ui_guide_radio(void);
void ui_set_radio_menu(int shown);
void ui_set_kids_row(int shown);
void ui_show_kids_row(void);
int ui_kids_in_menu(void);
int ui_radio_menu(void);
void ui_set_scroll_bar_inset(int design_px);
void ui_set_game_tips_seen(int seen);
void ui_set_game_choices(int game, const struct ui_game_choices *choices);
void ui_set_game_picture(const struct ui_game_picture *picture);
void ui_set_games_handlers(const struct ui_games_handlers *handlers);
void ui_set_game_thumbs_loader(int (*load)(int game, struct ui_game_thumbs *out));
void ui_set_board_handlers(const struct ui_board_handlers *handlers);
void ui_games_board_frame_ready(void);
int ui_game_cover_open(void);
void ui_game_close_cover(void);
void ui_games_art_ready(enum ui_game_art kind, const uint32_t *pixels, int width, int height);
void ui_games_cover_ready(const struct ui_game_cover *cover);
void ui_games_cover_failed(void);
void ui_games_titles_ready(const struct ui_game_cover *titles);
void ui_games_sprites_ready(const struct ui_game_cover *sprites);
int ui_game_cover_needs(int game, struct ui_cover_need *needs);
int ui_game_end_titles(int game, enum ui_end_title *titles);
int ui_game_cover_band_width(int logo_height, float scale);
void ui_game_cover_draw_band(uint32_t *pixels, int width, int height, float scale);
void ui_set_game_files(const struct ui_game_file *files, int count);
const char *ui_game_system_name(enum ui_game_system system);
void ui_set_game_best(const char *game, int best);
int ui_game_playing(void);
int ui_game_file_showing(void);
int ui_game_board_showing(void);
void ui_game_interrupt(void);
int ui_game_runs_alone(void);

enum ui_game_place { UI_GAME_PLACE_UNKNOWN, UI_GAME_PLACE_SAVED, UI_GAME_PLACE_LOST };
#define UI_PLACE_LOST_TEXT "Your place could not be saved"
void ui_game_set_place(enum ui_game_place place);

enum ui_still_there_step {
  UI_STILL_THERE_SHOWN,
  UI_STILL_THERE_ANSWERED,
  UI_STILL_THERE_CLOSED,
};

struct ui_still_there_times {
  int quiet_seconds;
  int wait_seconds;
};

typedef void (*ui_still_there_fn)(enum ui_still_there_step step, const char *game, int seconds);

void ui_set_still_there_handler(ui_still_there_fn handler);
void ui_still_there_set_test_times(const struct ui_still_there_times *times);
void ui_still_there_note_use(void);
int ui_still_there_take_key(enum ui_key key, int repeated);
int ui_still_there_asking(void);
void ui_game_quit(void);
void ui_set_game_gate(int (*allowed)(const char *game));
void ui_games_note_press_source(int sends_release);
void ui_games_handle_play_release(enum ui_key key);
void ui_game_file_failed(const char *message);
void ui_set_resolution(enum ui_resolution setting, const char *automatic_format);
void ui_set_surround_sound(enum ui_surround_sound choice);
void ui_set_picture_rate(enum ui_picture_rate rate);
void ui_set_picture_rate_handler(void (*choose)(enum ui_picture_rate rate));
void ui_set_four_three(enum ui_four_three choice);
void ui_set_four_three_handler(void (*choose)(enum ui_four_three choice));
void ui_resolution_confirm_show(const char *previous_format, int seconds_left);
void ui_picture_rate_confirm_show(enum ui_picture_rate tried, int seconds_left);
void ui_resolution_confirm_hide(void);
int ui_resolution_confirm_showing(void);
void ui_set_tv_control(int enabled);
void ui_set_tv_remote(int enabled);
void ui_set_follow_tv(int enabled);
void ui_set_make_room(int enabled);
void ui_set_keep_deleted(int keep);
void ui_set_button_choice(int button, const struct ui_button_choice *choice);
void ui_set_button_learnt(int button, int learnt);
void ui_show_button_capture(int seconds, enum ui_key key_in_use);
void ui_hide_button_capture(void);
int ui_button_capture_showing(void);
void ui_open_learnt_button(int button);
void ui_set_follow_late_programmes(int enabled);
void ui_set_auto_delete_watched(int enabled);
void ui_set_play_next_episode(int enabled);
void ui_set_playback_handlers(const struct ui_playback_handlers *handlers);
void ui_set_skip_lengths(int back, int forward);
void ui_set_live_pause_hours(int hours);
void ui_set_live_pause_hours_kept(int hours);
void ui_set_standby_after(int minutes);
void ui_set_recording_sharing(int enabled);
void ui_set_channel_filter(enum ui_channel_filter filter);
void ui_set_favourites_only(int enabled);
void ui_set_radio_favourites_only(int enabled);
enum ui_place ui_favourites_place(void);
int ui_show_favourites_only(int only);
int ui_favourites_count(void);
int ui_kind_favourites_total(int radio);
void ui_set_favourite_handler(ui_favourite_fn handler);
void ui_set_sort_orders(int recordings_sort, int games_sort);
void ui_set_sort_handler(ui_sort_fn handler);
void ui_set_favourite_order_handler(ui_favourite_order_fn handler);
void ui_set_developer(const struct ui_developer *developer);
void ui_set_mcp(const struct ui_mcp *mcp);
void ui_set_mcp_handlers(const struct ui_mcp_handlers *handlers);
void ui_mcp_key_detail(const struct ui_mcp_key_times *times, char *out, size_t size);
void ui_set_away(const struct ui_away *away);
void ui_set_app_login(const struct ui_app_login *login);
void ui_set_tuner_sharing(int enabled);
void ui_set_tuner_sharing_handler(void (*choose)(int enabled));
void ui_set_shared_channels(int count);
void ui_set_shared_channels_handler(void (*choose)(int count));
void ui_set_computers(const struct ui_computer *computers, int count);
void ui_set_online_info(int channel_logos, int programme_pictures);
void ui_set_ad_break_settings(int detection, int skip_automatically);
void ui_set_updates(const struct ui_updates *updates);
void ui_set_bluetooth(const struct ui_bluetooth *bluetooth);
void ui_set_game_pad(const struct ui_game_pad *pad);
void ui_set_update_answer_handler(ui_update_answer_fn handler);
int ui_on_menu_screen(void);
void ui_offer_update(void);
int ui_update_offered(void);
void ui_show_updating(void);
void ui_show_restarting(void);
void ui_restart_failed(void);
void ui_set_learning_cancel_seconds(int seconds);
void ui_set_learning_cancel_key(enum ui_key key);
void ui_set_learning_working_remote(int pressed);
enum ui_pin_answer { UI_PIN_RIGHT, UI_PIN_WRONG, UI_PIN_WAIT };

struct ui_settings_lock_handlers {
  enum ui_pin_answer (*check)(const char *pin, int *wait_seconds);
  int (*wait_seconds)(void);
  int (*set)(const char *pin);
  int (*clear)(void);
};

void ui_set_settings_lock_handlers(const struct ui_settings_lock_handlers *handlers);
void ui_set_settings_lock(int on);
void ui_set_installer_computer(const char *name);
void ui_set_parental(const struct ui_parental *parental);
void ui_parental_relock(void);
void ui_parental_leave_to_kids(int kids);
void ui_settings_lock_again(void);
int ui_pin_showing(void);
void ui_pin_cancel(void);
void ui_pair_request(const char *pin);
void ui_pair_request_computer(const char *pin, const char *who);
void ui_pair_request_confirm(const char *who);
void ui_pair_set_confirm_handler(void (*handler)(int accepted));
void ui_pair_apply(void);
int ui_pair_showing(void);
int ui_pair_handle_key(enum ui_key key);

enum ui_voice_kit { UI_VOICE_KIT_MISSING, UI_VOICE_KIT_DOWNLOADING, UI_VOICE_KIT_READY };

struct ui_voice_search {
  int enabled;
  enum ui_voice_kit kit;
  int percent;
};

#define UI_VOICE_RESULT_LIMIT 24

enum ui_voice_state {
  UI_VOICE_HIDDEN,
  UI_VOICE_LISTENING,
  UI_VOICE_WORKING,
  UI_VOICE_HEARD,
  UI_VOICE_DONE,
  UI_VOICE_NO_SPEECH,
  UI_VOICE_NO_MATCH,
  UI_VOICE_DOWNLOADING,
  UI_VOICE_PROBLEM,
  UI_VOICE_NOT_PAIRED,
  UI_VOICE_NOT_CONNECTED,
  UI_VOICE_NO_BLUETOOTH,
};

struct ui_voice_view {
  enum ui_voice_state state;
  int level;
  int channel_number;
  char heard[UI_TEXT];
  char detail[UI_TEXT];
};

enum ui_voice_result_kind {
  UI_VOICE_RESULT_PROGRAMME,
  UI_VOICE_RESULT_RECORDING_FOLDER,
  UI_VOICE_RESULT_SCHEDULED,
  UI_VOICE_RESULT_GAME,
  UI_VOICE_RESULT_SETTING,
  UI_VOICE_RESULT_MENU,
};

struct ui_voice_result {
  char title[UI_TEXT];
  char detail[UI_TEXT];
  uint32_t event_id;
  int recording;
  int live_channel;
  enum ui_voice_result_kind kind;
  enum ui_place place;
  char target[UI_GAME_PATH_TEXT];
};

struct ui_voice_handlers {
  void (*record)(uint32_t event_id, int series);
};

void ui_set_voice_handlers(const struct ui_voice_handlers *handlers);
void ui_voice_show(const struct ui_voice_view *view);
void ui_voice_set_level(int level);
void ui_voice_confirm_record(const char *title, const char *when, uint32_t event_id);
void ui_voice_confirm_place(enum ui_place place, const char *note);
void ui_place_name(enum ui_place place, const char **title, const char **path);
void ui_voice_show_results(const char *heard, const struct ui_voice_result *results, int count);
void ui_voice_open_winner(const char *heard, const struct ui_voice_result *results, int count,
  int winner);
void ui_voice_hide(void);
void ui_voice_show_help(void);
int ui_voice_showing_results(void);
int ui_voice_handle_key(enum ui_key key);
int ui_voice_take_offer(enum ui_key key);
void ui_set_voice_search(const struct ui_voice_search *voice);

#define UI_AUDIO_LIMIT 16
#define UI_SUBTITLE_TRACK_LIMIT 33

struct ui_audio_choices {
  int count;
  int current;
  int subtitles_available;
  char labels[UI_AUDIO_LIMIT][UI_TEXT];
  int stream_known;
};

struct ui_subtitle_tracks {
  int count;
  int current;
  int ids[UI_SUBTITLE_TRACK_LIMIT];
  char labels[UI_SUBTITLE_TRACK_LIMIT][UI_TEXT];
};

enum ui_subtitle_size { UI_SUBTITLE_STANDARD, UI_SUBTITLE_LARGE, UI_SUBTITLE_SIZE_COUNT };
enum ui_subtitle_colour { UI_SUBTITLE_WHITE, UI_SUBTITLE_YELLOW, UI_SUBTITLE_COLOUR_COUNT };
enum ui_subtitle_background {
  UI_SUBTITLE_BOX, UI_SUBTITLE_ROUNDED_SEE_THROUGH, UI_SUBTITLE_OUTLINE, UI_SUBTITLE_SEE_THROUGH,
  UI_SUBTITLE_ROUNDED_BOX, UI_SUBTITLE_BACKGROUND_COUNT
};

struct ui_subtitle_style {
  int size;
  int colour;
  int background;
};

struct ui_subtitle_handlers {
  void (*choose_audio_track)(int index);
  void (*set_subtitles)(int enabled);
  void (*set_prefer_audio_description)(int enabled);
  void (*set_subtitle_style)(const struct ui_subtitle_style *style);
  void (*choose_subtitles)(int id);
};

#define UI_SLEEP_STEP_MINUTES 30
#define UI_SLEEP_LONGEST_MINUTES 120
#define UI_SLEEP_CHOICE_COUNT (UI_SLEEP_LONGEST_MINUTES / UI_SLEEP_STEP_MINUTES + 1)

typedef void (*ui_sleep_fn)(int minutes);

void ui_set_sleep_handler(ui_sleep_fn handler);
void ui_set_sleep_timer(int minutes, int minutes_left);
void ui_open_sleep_timer(void);

#define UI_REMINDER_LIMIT 64

struct ui_reminder {
  int64_t start;
  int64_t stop;
  int channel_number;
  uint32_t event_id;
  char channel_uuid[UI_CHANNEL_UUID_SIZE];
  char channel[UI_TEXT];
  char title[UI_LONG_TEXT];
};

enum ui_reminder_action {
  UI_REMINDER_ADD,
  UI_REMINDER_CANCEL,
};

typedef void (*ui_reminder_fn)(enum ui_reminder_action action, const struct ui_reminder *reminder);

void ui_set_reminders(const struct ui_reminder *reminders, int count);
void ui_set_reminder_handler(ui_reminder_fn handler);
int ui_reminder_index(int channel_number, int64_t start, const char *title);

enum ui_notice_kind {
  UI_NOTICE_NONE,
  UI_NOTICE_DISK,
  UI_NOTICE_REMINDER,
  UI_NOTICE_STILL_THERE,
  UI_NOTICE_SLEEP,
  UI_NOTICE_RECORDING,
  UI_NOTICE_CHANNEL_SCAN,
  UI_NOTICE_PLAYER_STOPPED,
};

enum ui_notice_answer {
  UI_NOTICE_PENDING,
  UI_NOTICE_ACCEPT,
  UI_NOTICE_DISMISS,
};

struct ui_notice {
  enum ui_notice_kind kind;
  char title[UI_LONG_TEXT];
  char detail[UI_LONG_TEXT * 3];
  char accept[UI_TEXT];
  char dismiss[UI_TEXT];
  char note[UI_LONG_TEXT];
  int starts_on_dismiss;
  int accept_warns;
  int stays;
};

typedef void (*ui_notice_fn)(enum ui_notice_kind kind, enum ui_notice_answer answer);

int ui_message_holds_key(enum ui_key key);
void ui_set_notice_handler(ui_notice_fn handler);
int ui_show_notice(const struct ui_notice *notice);
void ui_hide_notice(enum ui_notice_kind kind);
enum ui_notice_kind ui_notice_shown(void);
int ui_notice_allowed(void);
int ui_player_stopped_can_show(void);
void ui_leave_stopped_player(void);
int ui_player_stopped_take_key(enum ui_key key);

void ui_set_subtitle_handlers(const struct ui_subtitle_handlers *handlers);
void ui_set_subtitle_settings(int subtitles, int prefer_audio_description);
void ui_player_set_audio_choices(const struct ui_audio_choices *choices);
void ui_player_set_subtitle_tracks(const struct ui_subtitle_tracks *tracks);
void ui_set_subtitle_style(const struct ui_subtitle_style *style);
void ui_show_caption(const char *text);
int ui_captions_wanted(void);

enum ui_text_kind { UI_TEXT_PLAIN, UI_TEXT_PASSWORD, UI_TEXT_SEARCH };

struct ui_text_field {
  int active;
  unsigned session;
  enum ui_text_kind kind;
  int max_length;
  char label[UI_LONG_TEXT];
  char done[UI_TEXT];
  char text[UI_TEXT];
};

struct ui_text_fill {
  unsigned session;
  int submit;
  char text[UI_TEXT];
};

void ui_text_field_current(struct ui_text_field *field);
int ui_text_field_fill(const struct ui_text_fill *fill);
void ui_text_field_add_words(const char *words);
int ui_search_take_query(char query[UI_TEXT]);
void ui_search_show_results(const char *query, const struct ui_voice_result *results, int count);
void ui_open_search(void);
void ui_open_games_search(void);
int ui_search_games_only(void);
int ui_search_showing(void);

#endif
