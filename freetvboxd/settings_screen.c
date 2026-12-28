#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "ui.h"
#include "ui_kids.h"
#include "bluetooth.h"
#include "channel_scan.h"
#include "agent_access.h"
#include "developer_access.h"
#include "display.h"
#include "display_output.h"
#include "fixed_address.h"
#include "game_art_pack.h"
#include "game_files.h"
#include "imagery.h"
#include "network.h"
#include "player.h"
#include "remote.h"
#include "button_capture.h"
#include "monotonic.h"
#include "remote_buttons.h"
#include "recording_sharing.h"
#include "box_name.h"
#include "installer_computer.h"
#include "captions.h"
#include "settings.h"
#include "settings_api.h"
#include "settings_lock.h"
#include "parental.h"
#include "settings_screen.h"
#include "tailnet.h"
#include "tvheadend_logins.h"
#include "uninstall.h"
#include "updates.h"
#include "wifi_settings.h"

#define AGENTS_SHOW_AGAIN_MS 1000
#define AGENTS_NOT_SAVED "The change could not be saved. Check the recordings disk"
#define JOIN_TIMEOUT_SECONDS 60
#define PSK_SIZE 65
#define DHCP_LOG "/root/freetvbox/dhcp.log"
#define WIFI_LEASE " wlan0 LEASE "
#define SETTINGS_LOCK_FILE "/tmp/sda1/freetvbox/settings-lock"
#define INSTALLED_FROM_FILE "/tmp/sda1/freetvbox/installed-from"
#define REMOTE_BUTTONS_FILE "/tmp/sda1/freetvbox/remote-buttons"
#define PARENTAL_FILE "/tmp/sda1/freetvbox/parental"

static pthread_mutex_t join_lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned join_generation;
static enum ui_wifi_join join_state;
static enum ui_wifi_join join_shown;
static unsigned join_shown_generation;
static char join_ssid[WIFI_SSID_SIZE];
static char join_psk[PSK_SIZE];
static unsigned scan_shown_generation;
static int scan_shown_scanning = -1;
static int scan_dirty;
static unsigned developer_shown_generation;
static int developer_shown;
static unsigned updates_shown_generation;
static int updates_shown;
static int updates_shown_automatic;
static int install_wait_told;
static unsigned bluetooth_shown_generation;
static unsigned game_pad_shown_generation;
static unsigned app_login_shown_generation = (unsigned)-1;
static unsigned lock_shown_generation;
static int lock_shown;

static void scan_wifi(void);
static void join_wifi(const char *ssid, const char *password);
static void set_clock_24_hour(int enabled);
static void set_up_remote(void);
static void set_tv_control(int enabled);
static void set_tv_remote(int enabled);
static void set_channel_filter(enum ui_channel_filter filter);
static void set_surround_sound(enum ui_surround_sound choice);
static void set_four_three(enum ui_four_three choice);
static void set_developer_mode(int enabled);
static void remove_developer_keys(void);
static void set_channel_logos(int enabled);
static void set_programme_pictures(int enabled);
static void set_recording_sharing(int enabled);
static void set_menu_title(int choice, const char *name);
static void apply_developer(void);
static void apply_away(void);
static void apply_app_login(void);
static void set_app_login(int enabled);
static void reset_app_login(void);
static void remove_computer(const char *id);
static void show_computers(void);
static void apply_agents(void);
static void fill_agent(const struct agent *agent, int64_t now, struct ui_mcp_key *out);
static void set_agent_access(int enabled);
static void set_agent_delete(int allowed);
static void remove_agent(const char *id);
static int app_login_on(void);
static void set_auto_update(int enabled);
static void check_updates(void);
static void install_update(void);
static void revert_update(void);
static void apply_updates(void);
static enum ui_update_state ui_state_of(enum update_phase phase);
static enum ui_update_note ui_note_of(enum update_result result);
static void apply_scan(void);
static void apply_join(void);
static void apply_remote(void);
static void show_volume_skipped(int result);
static void apply_bluetooth(void);
static void apply_game_pad(void);
static void *join_thread(void *argument);
static void finish_join(unsigned generation, enum ui_wifi_join state);
static int superseded(unsigned generation);
static int joined(const char *ssid, long log_offset);
static long log_end(void);
static int leased_since(long offset);
static void fill_screen_values(int *values);
static void fill_recording_values(int *values);
static void fill_game_values(int *values);
static void fill_power_values(int *values);
static void fill_subtitle_values(int *values);
static void fill_locked_values(int *values);
static enum settings_screen_answer patch_refusal(const struct settings_patch *patch);
static void apply_menu_title(const struct settings_patch *patch);
static void apply_subtitle_style(const struct settings_patch *patch);
static void apply_field(enum settings_field field, int value);
static void apply_screen_field(enum settings_field field, int value);
static void apply_recording_field(enum settings_field field, int value);
static void apply_game_field(enum settings_field field, int value);
static void show_game_choices(void);
static void show_skip_lengths(void);
static void apply_power_field(enum settings_field field, int value);
static void show_recording_rules(void);
static void show_game_picture(void);
static void apply_uninstall(void);
static void start_settings_lock(void);
static enum ui_pin_answer check_settings_pin(const char *pin, int *wait_seconds);
static int settings_pin_wait(void);
static int set_settings_pin(const char *pin);
static int clear_settings_pin(void);
static void apply_settings_lock(void);
static int uninstall_busy(char *reason, size_t size);
static void set_button_choice(int button, const struct ui_button_choice *choice);
static void add_button(void);
static void remove_button(int button);
static void show_button(int button);
static void apply_button_capture(void);
static void apply_button(enum settings_field field, int button,
  const struct settings_patch *patch);
static void set_rating_limit(enum ui_rating_limit limit);
static void set_unrated_needs_pin(int needs_pin);
static void set_pin_hours(const struct ui_pin_hours *hours);
static void set_unlock_minutes(int minutes);
static void set_channel_blocked(const char *uuid, int blocked);

static void set_favourites_only(int radio, int enabled) {
  if (radio) settings_set_radio_favourites_only(enabled);
  else settings_set_favourites_only(enabled);
}

static void check_weak_channels(uint32_t frequency_hz) {
  channel_scan_check_again(frequency_hz);
}

static void add_weak_channels(uint32_t frequency_hz) {
  channel_scan_add_anyway(frequency_hz);
}

void settings_screen_start(void) {
  const struct ui_settings_handlers handlers = {
    scan_wifi, join_wifi, set_clock_24_hour, set_up_remote, set_tv_control, set_channel_filter,
    set_developer_mode, remove_developer_keys, set_channel_logos, set_programme_pictures,
    set_auto_update, check_updates, install_update, revert_update, bluetooth_pair,
    bluetooth_cancel_pairing, bluetooth_forget, display_output_try, display_output_answer,
    set_tv_remote, settings_set_voice_search, settings_set_screensaver,
    settings_set_screensaver_minutes, set_favourites_only, set_recording_sharing,
    settings_set_games_menu, settings_set_ad_break_detection, settings_set_skip_ad_breaks,
    settings_set_follow_tv, display_set_standby_after, settings_set_menu_sounds,
    settings_set_start_early, settings_set_finish_late, settings_set_keep_episodes,
    settings_set_watch_channels, settings_set_game_fill, settings_set_game_backdrop,
    settings_set_corner_goals, set_menu_title,
    settings_set_menu_title_fade, tailnet_set_enabled, tailnet_sign_out, set_app_login,
    reset_app_login, remove_computer, settings_set_hide_scroll_bars,
    settings_set_scroll_bar_inset, settings_set_make_room,
    settings_set_auto_delete_watched, set_surround_sound,
    set_rating_limit, set_unrated_needs_pin, set_channel_blocked, display_set_channel_hidden,
    settings_set_play_next_episode, settings_set_radio_move, settings_set_radio_dim,
    settings_set_radio_black, settings_set_radio_menu,
    bluetooth_search_game_pads, bluetooth_pair_game_pad, bluetooth_cancel_game_pad_search,
    bluetooth_forget_game_pad, settings_set_game_tips_seen,
    settings_set_game_choices, settings_set_playing_game, settings_set_games_free_play,
    set_button_choice, set_pin_hours, set_unlock_minutes, settings_set_keep_deleted,
    add_button, remove_button,
    settings_set_follow_late_programmes, settings_set_network_symbol_always,
  };
  ui_set_settings_handlers(&handlers);
  ui_set_mcp_handlers(&(struct ui_mcp_handlers){set_agent_access, set_agent_delete, remove_agent});
  const struct ui_weak_channels_handlers weak_channels_handlers = {
    check_weak_channels, add_weak_channels,
  };
  ui_set_weak_channels_handlers(&weak_channels_handlers);
  const struct ui_playback_handlers playback_handlers = {
    settings_set_skip_back_seconds, settings_set_skip_forward_seconds,
    settings_set_live_pause_hours,
  };
  ui_set_playback_handlers(&playback_handlers);
  show_skip_lengths();
  ui_set_live_pause_hours(settings_live_pause_hours());
  ui_set_address_handlers(&(struct ui_address_handlers){fixed_address_try,
    fixed_address_use_automatic, fixed_address_answer});
  ui_set_picture_rate_handler(display_output_try_rate);
  ui_set_four_three_handler(set_four_three);
  ui_set_tuner_sharing_handler(settings_set_share_tuners);
  ui_set_tuner_sharing(settings_share_tuners());
  ui_set_shared_channels_handler(settings_set_share_tuner_count);
  ui_set_shared_channels(settings_share_tuner_count());
  ui_set_four_three(settings_four_three());
  const struct ui_uninstall_handlers uninstall_handlers = {
    uninstall_open, uninstall_confirm, uninstall_close,
  };
  ui_set_uninstall_handlers(&uninstall_handlers);
  start_settings_lock();
  uninstall_set_busy_source(uninstall_busy);
  uninstall_start();
  uninstall_show_cancelled_note();
  ui_set_clock_24_hour(settings_clock_24_hour());
  ui_set_screensaver(settings_screensaver(), settings_screensaver_minutes());
  ui_set_corner_goals(settings_corner_goals());
  ui_set_menu_title(settings_menu_title(), settings_menu_title_name());
  ui_set_menu_title_fade(settings_menu_title_fade());
  ui_set_tv_control(settings_tv_control());
  ui_set_tv_remote(settings_tv_remote());
  ui_set_follow_tv(settings_follow_tv());
  ui_set_make_room(settings_make_room());
  remote_buttons_load(REMOTE_BUTTONS_FILE);
  for (int button = 0; button < UI_BUTTON_COUNT; button++) show_button(button);
  ui_set_follow_late_programmes(settings_follow_late_programmes());
  ui_set_auto_delete_watched(settings_auto_delete_watched());
  ui_set_keep_deleted(settings_keep_deleted());
  ui_set_play_next_episode(settings_play_next_episode());
  ui_set_standby_after(settings_standby_after_minutes());
  ui_set_channel_filter(settings_channel_filter());
  ui_set_favourites_only(settings_favourites_only());
  ui_set_radio_favourites_only(settings_radio_favourites_only());
  ui_set_sort_orders(settings_recordings_sort(), settings_games_sort());
  ui_set_sort_handler(settings_set_sorts);
  ui_set_recording_sharing(recording_sharing_on());
  ui_set_games_menu(settings_games_menu());
  ui_set_games_free_play(settings_games_free_play());
  ui_set_menu_sounds(settings_menu_sounds());
  ui_set_network_symbol_always(settings_network_symbol_always());
  ui_set_surround_sound(settings_surround_sound());
  ui_set_hide_scroll_bars(settings_hide_scroll_bars());
  ui_set_radio_move(settings_radio_move());
  ui_set_radio_dim(settings_radio_dim());
  ui_set_radio_black(settings_radio_black());
  ui_set_radio_menu(settings_radio_menu());
  ui_set_kids_intro(settings_kids_intro(), settings_kids_intro_music());
  ui_set_scroll_bar_inset(settings_scroll_bar_inset());
  show_game_choices();
  ui_set_game_tips_seen(settings_game_tips_seen());
  show_game_picture();
  ui_set_online_info(settings_channel_logos(), settings_programme_pictures());
  ui_set_ad_break_settings(settings_ad_break_detection(), settings_skip_ad_breaks());
  show_recording_rules();
  apply_developer();
  apply_agents();
  apply_away();
  apply_app_login();
  apply_updates();
  bluetooth_start();
}

void settings_screen_poll(void) {
  apply_scan();
  apply_join();
  apply_remote();
  apply_button_capture();
  apply_developer();
  apply_agents();
  apply_away();
  apply_app_login();
  apply_updates();
  apply_bluetooth();
  apply_game_pad();
  apply_uninstall();
  apply_settings_lock();
}

void settings_screen_values(struct settings_values *out) {
  memset(out, 0, sizeof *out);
  settings_copy_menu_title_name(out->menu_title_name, sizeof out->menu_title_name);
  fill_screen_values(out->values);
  fill_recording_values(out->values);
  fill_game_values(out->values);
  fill_power_values(out->values);
  fill_subtitle_values(out->values);
  fill_locked_values(out->values);
  for (int i = 0; i < UI_BUTTON_COUNT; i++) {
    out->buttons[i] = remote_button_choice(i);
    out->button_available[i] = remote_button_available(i);
  }
}

static void fill_screen_values(int *values) {
  values[SETTING_CLOCK] = settings_clock_24_hour() ? 24 : 12;
  values[SETTING_MENU_TITLE] = settings_menu_title();
  values[SETTING_MENU_TITLE_FADE] = settings_menu_title_fade();
  values[SETTING_CHANNEL_FILTER] = settings_channel_filter();
  values[SETTING_FAVOURITES_ONLY] = settings_favourites_only();
  values[SETTING_RADIO_FAVOURITES_ONLY] = settings_radio_favourites_only();
  values[SETTING_CHANNEL_LOGOS] = settings_channel_logos();
  values[SETTING_PROGRAMME_PICTURES] = settings_programme_pictures();
  values[SETTING_SCREENSAVER] = settings_screensaver();
  values[SETTING_SCREENSAVER_MINUTES] = settings_screensaver_minutes();
  values[SETTING_CORNER_GOALS] = settings_corner_goals();
  values[SETTING_MENU_SOUNDS] = settings_menu_sounds();
  values[SETTING_NETWORK_SYMBOL_ALWAYS] = settings_network_symbol_always();
  values[SETTING_SURROUND_SOUND] = settings_surround_sound();
  values[SETTING_FOUR_THREE] = settings_four_three();
  values[SETTING_HIDE_SCROLL_BARS] = settings_hide_scroll_bars();
  values[SETTING_RADIO_MOVE] = settings_radio_move();
  values[SETTING_RADIO_DIM] = settings_radio_dim();
  values[SETTING_RADIO_BLACK] = settings_radio_black();
  values[SETTING_RADIO_MENU] = settings_radio_menu();
  values[SETTING_KIDS_INTRO] = settings_kids_intro();
  values[SETTING_KIDS_INTRO_MUSIC] = settings_kids_intro_music();
  values[SETTING_SCROLL_BAR_INSET] = settings_scroll_bar_inset();
}

static void fill_recording_values(int *values) {
  values[SETTING_START_EARLY] = settings_start_early();
  values[SETTING_FINISH_LATE] = settings_finish_late();
  values[SETTING_FOLLOW_LATE_PROGRAMMES] = settings_follow_late_programmes();
  values[SETTING_KEEP_EPISODES] = settings_keep_episodes();
  values[SETTING_LIVE_PAUSE_HOURS] = settings_live_pause_hours();
  values[SETTING_SKIP_BACK_SECONDS] = settings_skip_back_seconds();
  values[SETTING_SKIP_FORWARD_SECONDS] = settings_skip_forward_seconds();
  values[SETTING_MAKE_ROOM] = settings_make_room();
  values[SETTING_AUTO_DELETE_WATCHED] = settings_auto_delete_watched();
  values[SETTING_KEEP_DELETED] = settings_keep_deleted();
  values[SETTING_SHARE_TUNERS] = settings_share_tuners();
  values[SETTING_SHARE_TUNER_COUNT] = settings_share_tuner_count();
  values[SETTING_WATCH_CHANNELS] = settings_watch_channels();
  values[SETTING_AD_BREAK_DETECTION] = settings_ad_break_detection();
  values[SETTING_SKIP_AD_BREAKS] = settings_skip_ad_breaks();
  values[SETTING_PLAY_NEXT_EPISODE] = settings_play_next_episode();
}

static void fill_game_values(int *values) {
  values[SETTING_GAMES_MENU] = settings_games_menu();
  values[SETTING_GAMES_FREE_PLAY] = settings_games_free_play();
  values[SETTING_GAME_FILL] = settings_game_fill();
  values[SETTING_GAME_BACKDROP] = settings_game_backdrop();
}

static void fill_power_values(int *values) {
  values[SETTING_STANDBY_AFTER] = settings_standby_after_minutes();
  values[SETTING_FOLLOW_TV] = settings_follow_tv();
  values[SETTING_TV_CONTROL] = settings_tv_control();
  values[SETTING_TV_REMOTE] = settings_tv_remote();
  values[SETTING_VOICE_SEARCH] = settings_voice_search();
  values[SETTING_AUTO_UPDATE] = settings_auto_update();
}

static void fill_subtitle_values(int *values) {
  const struct ui_subtitle_style style = settings_subtitle_style();
  values[SETTING_SUBTITLES] = settings_subtitles();
  values[SETTING_AUDIO_DESCRIPTION] = settings_prefer_audio_description();
  values[SETTING_SUBTITLE_SIZE] = style.size;
  values[SETTING_SUBTITLE_COLOUR] = style.colour;
  values[SETTING_SUBTITLE_BACKGROUND] = style.background;
}

static void fill_locked_values(int *values) {
  struct developer_state developer;
  developer_access_state(&developer);
  values[SETTING_DEVELOPER_ACCESS] = developer.enabled;
  values[SETTING_AGENT_ACCESS] = agent_access_enabled();
  values[SETTING_AGENT_DELETE] = agent_access_delete_allowed();
  values[SETTING_AWAY_FROM_HOME] = settings_away_from_home();
  values[SETTING_DLNA_SHARING] = recording_sharing_on();
  values[SETTING_APP_LOGIN] = app_login_on();
  values[SETTING_RESOLUTION] = settings_resolution();
  values[SETTING_PICTURE_RATE] = settings_picture_rate() == UI_PICTURE_RATE_60 ? 60 : 50;
  values[SETTING_INTRO_HOLD_MS] = settings_intro_hold_ms();
  values[SETTING_RECORDINGS_SORT] = settings_recordings_sort();
  values[SETTING_GAMES_SORT] = settings_games_sort();
  values[SETTING_FAVOURITES_ORDERED] = settings_favourites_ordered();
}

enum settings_screen_answer settings_screen_apply(const struct settings_patch *patch) {
  const enum settings_screen_answer refusal = patch_refusal(patch);
  if (refusal != SETTINGS_SCREEN_APPLIED) return refusal;
  apply_menu_title(patch);
  apply_subtitle_style(patch);
  apply_button(SETTING_NETFLIX_BUTTON, UI_BUTTON_NETFLIX, patch);
  apply_button(SETTING_APPS_BUTTON, UI_BUTTON_APPS, patch);
  for (int i = 0; i < UI_EXTRA_BUTTON_LIMIT; i++) {
    apply_button(SETTING_EXTRA_BUTTON_1 + i, UI_BUTTON_EXTRA + i, patch);
  }
  for (int field = 0; field < SETTING_COUNT; field++) {
    if (patch->present[field]) apply_field(field, patch->chosen.values[field]);
  }
  printf("FREETVBOXD SETTINGS CHANGED BY=api\n");
  return SETTINGS_SCREEN_APPLIED;
}

static enum settings_screen_answer patch_refusal(const struct settings_patch *patch) {
  const int favourites_wanted = patch->present[SETTING_FAVOURITES_ONLY] &&
    patch->chosen.values[SETTING_FAVOURITES_ONLY];
  if (favourites_wanted && !ui_kind_favourites_total(0)) return SETTINGS_SCREEN_NO_FAVOURITES;
  const int stations_wanted = patch->present[SETTING_RADIO_FAVOURITES_ONLY] &&
    patch->chosen.values[SETTING_RADIO_FAVOURITES_ONLY];
  if (stations_wanted && !ui_kind_favourites_total(1)) return SETTINGS_SCREEN_NO_FAVOURITES;
  const int choice = patch->present[SETTING_MENU_TITLE]
    ? patch->chosen.values[SETTING_MENU_TITLE]
    : (int)settings_menu_title();
  char name[UI_TITLE_TEXT_BYTES];
  settings_copy_menu_title_name(name, sizeof name);
  const char *final_name = patch->present[SETTING_MENU_TITLE_NAME]
    ? patch->chosen.menu_title_name
    : name;
  if (choice == UI_MENU_TITLE_CUSTOM && !final_name[0]) return SETTINGS_SCREEN_NO_TITLE_NAME;
  return SETTINGS_SCREEN_APPLIED;
}

static void apply_menu_title(const struct settings_patch *patch) {
  const int title_changed = patch->present[SETTING_MENU_TITLE] ||
    patch->present[SETTING_MENU_TITLE_NAME];
  if (!title_changed) return;
  const int choice = patch->present[SETTING_MENU_TITLE]
    ? patch->chosen.values[SETTING_MENU_TITLE]
    : (int)settings_menu_title();
  set_menu_title(choice,
    patch->present[SETTING_MENU_TITLE_NAME] ? patch->chosen.menu_title_name : NULL);
  char name[UI_TITLE_TEXT_BYTES];
  settings_copy_menu_title_name(name, sizeof name);
  ui_set_menu_title(settings_menu_title(), name);
}

static void apply_subtitle_style(const struct settings_patch *patch) {
  const int fields[] = {
    SETTING_SUBTITLE_SIZE, SETTING_SUBTITLE_COLOUR, SETTING_SUBTITLE_BACKGROUND,
  };
  struct ui_subtitle_style style = settings_subtitle_style();
  int *parts[] = {&style.size, &style.colour, &style.background};
  int changed = 0;
  for (size_t i = 0; i < sizeof fields / sizeof fields[0]; i++) {
    if (!patch->present[fields[i]]) continue;
    *parts[i] = patch->chosen.values[fields[i]];
    changed = 1;
  }
  if (!changed) return;
  settings_set_subtitle_style(&style);
  ui_set_subtitle_style(&style);
}

static void apply_field(enum settings_field field, int value) {
  apply_screen_field(field, value);
  apply_recording_field(field, value);
  apply_game_field(field, value);
  apply_power_field(field, value);
}

static void apply_screen_field(enum settings_field field, int value) {
  if (field == SETTING_CLOCK) {
    settings_set_clock_24_hour(value == 24);
    ui_set_clock_24_hour(value == 24);
  }
  if (field == SETTING_MENU_TITLE_FADE) {
    settings_set_menu_title_fade(value);
    ui_set_menu_title_fade(value);
  }
  if (field == SETTING_CHANNEL_FILTER) {
    settings_set_channel_filter((enum ui_channel_filter)value);
    ui_set_channel_filter((enum ui_channel_filter)value);
  }
  if (field == SETTING_FAVOURITES_ONLY) {
    settings_set_favourites_only(value);
    ui_set_favourites_only(value);
  }
  if (field == SETTING_RADIO_FAVOURITES_ONLY) {
    settings_set_radio_favourites_only(value);
    ui_set_radio_favourites_only(value);
  }
  if (field == SETTING_CHANNEL_LOGOS) set_channel_logos(value);
  if (field == SETTING_PROGRAMME_PICTURES) set_programme_pictures(value);
  const int online = field == SETTING_CHANNEL_LOGOS || field == SETTING_PROGRAMME_PICTURES;
  if (online) ui_set_online_info(settings_channel_logos(), settings_programme_pictures());
  if (field == SETTING_SCREENSAVER) settings_set_screensaver(value);
  if (field == SETTING_SCREENSAVER_MINUTES) settings_set_screensaver_minutes(value);
  const int screensaver = field == SETTING_SCREENSAVER || field == SETTING_SCREENSAVER_MINUTES;
  if (screensaver) ui_set_screensaver(settings_screensaver(), settings_screensaver_minutes());
  if (field == SETTING_CORNER_GOALS) {
    settings_set_corner_goals(value);
    ui_set_corner_goals(settings_corner_goals());
  }
  if (field == SETTING_NETWORK_SYMBOL_ALWAYS) {
    settings_set_network_symbol_always(value);
    ui_set_network_symbol_always(value);
  }
  if (field == SETTING_MENU_SOUNDS) {
    settings_set_menu_sounds(value);
    ui_set_menu_sounds(value);
  }
  if (field == SETTING_SURROUND_SOUND) {
    set_surround_sound((enum ui_surround_sound)value);
    ui_set_surround_sound(settings_surround_sound());
  }
  if (field == SETTING_FOUR_THREE) {
    set_four_three((enum ui_four_three)value);
    ui_set_four_three(settings_four_three());
  }
  if (field == SETTING_RADIO_MOVE) {
    settings_set_radio_move(value);
    ui_set_radio_move(settings_radio_move());
  }
  if (field == SETTING_RADIO_DIM) {
    settings_set_radio_dim(value);
    ui_set_radio_dim(settings_radio_dim());
  }
  if (field == SETTING_RADIO_BLACK) {
    settings_set_radio_black(value);
    ui_set_radio_black(settings_radio_black());
  }
  if (field == SETTING_RADIO_MENU) {
    settings_set_radio_menu(value);
    ui_set_radio_menu(settings_radio_menu());
  }
  if (field == SETTING_KIDS_INTRO) settings_set_kids_intro(value, settings_kids_intro_music());
  if (field == SETTING_KIDS_INTRO_MUSIC) settings_set_kids_intro(settings_kids_intro(), value);
  if (field == SETTING_KIDS_INTRO || field == SETTING_KIDS_INTRO_MUSIC) {
    ui_set_kids_intro(settings_kids_intro(), settings_kids_intro_music());
  }
  if (field == SETTING_HIDE_SCROLL_BARS) {
    settings_set_hide_scroll_bars(value);
    ui_set_hide_scroll_bars(value);
  }
  if (field == SETTING_SCROLL_BAR_INSET) {
    settings_set_scroll_bar_inset(value);
    ui_set_scroll_bar_inset(value);
  }
}

static void apply_recording_field(enum settings_field field, int value) {
  if (field == SETTING_START_EARLY) settings_set_start_early(value);
  if (field == SETTING_FINISH_LATE) settings_set_finish_late(value);
  if (field == SETTING_FOLLOW_LATE_PROGRAMMES) {
    settings_set_follow_late_programmes(value);
    ui_set_follow_late_programmes(value);
  }
  if (field == SETTING_KEEP_EPISODES) settings_set_keep_episodes(value);
  if (field == SETTING_LIVE_PAUSE_HOURS) {
    settings_set_live_pause_hours(value);
    ui_set_live_pause_hours(value);
  }
  if (field == SETTING_SKIP_BACK_SECONDS) settings_set_skip_back_seconds(value);
  if (field == SETTING_SKIP_FORWARD_SECONDS) settings_set_skip_forward_seconds(value);
  const int skips = field == SETTING_SKIP_BACK_SECONDS || field == SETTING_SKIP_FORWARD_SECONDS;
  if (skips) show_skip_lengths();
  if (field == SETTING_MAKE_ROOM) {
    settings_set_make_room(value);
    ui_set_make_room(value);
  }
  if (field == SETTING_AUTO_DELETE_WATCHED) {
    settings_set_auto_delete_watched(value);
    ui_set_auto_delete_watched(value);
  }
  if (field == SETTING_KEEP_DELETED) {
    settings_set_keep_deleted(value);
    ui_set_keep_deleted(value);
  }
  if (field == SETTING_SHARE_TUNERS) {
    settings_set_share_tuners(value);
    ui_set_tuner_sharing(value);
  }
  if (field == SETTING_SHARE_TUNER_COUNT) {
    settings_set_share_tuner_count(value);
    ui_set_shared_channels(value);
  }
  if (field == SETTING_WATCH_CHANNELS) settings_set_watch_channels(value);
  if (field == SETTING_PLAY_NEXT_EPISODE) {
    settings_set_play_next_episode(value);
    ui_set_play_next_episode(value);
  }
  const int rules = field == SETTING_START_EARLY || field == SETTING_FINISH_LATE ||
    field == SETTING_KEEP_EPISODES || field == SETTING_WATCH_CHANNELS;
  if (rules) show_recording_rules();
  if (field == SETTING_AD_BREAK_DETECTION) settings_set_ad_break_detection(value);
  if (field == SETTING_SKIP_AD_BREAKS) settings_set_skip_ad_breaks(value);
  const int ad_breaks = field == SETTING_AD_BREAK_DETECTION || field == SETTING_SKIP_AD_BREAKS;
  if (!ad_breaks) return;
  ui_set_ad_break_settings(settings_ad_break_detection(), settings_skip_ad_breaks());
}

static void show_skip_lengths(void) {
  ui_set_skip_lengths(settings_skip_back_seconds(), settings_skip_forward_seconds());
}

static void apply_game_field(enum settings_field field, int value) {
  if (field == SETTING_GAMES_MENU) {
    settings_set_games_menu(value);
    ui_set_games_menu(value);
  }
  if (field == SETTING_GAMES_FREE_PLAY) {
    settings_set_games_free_play(value);
    ui_set_games_free_play(value);
    show_game_choices();
  }
  if (field == SETTING_GAME_FILL) settings_set_game_fill(value);
  if (field == SETTING_GAME_BACKDROP) settings_set_game_backdrop(value);
  if (field == SETTING_GAME_FILL || field == SETTING_GAME_BACKDROP) show_game_picture();
}

static void show_game_choices(void) {
  for (int game = 0; game < UI_BUILT_IN_GAMES; game++) {
    const struct ui_game_choices choices = settings_game_choices(game);
    ui_set_game_choices(game, &choices);
  }
}

static void apply_power_field(enum settings_field field, int value) {
  if (field == SETTING_STANDBY_AFTER) {
    display_set_standby_after(value);
    ui_set_standby_after(settings_standby_after_minutes());
  }
  if (field == SETTING_FOLLOW_TV) {
    settings_set_follow_tv(value);
    ui_set_follow_tv(value);
  }
  if (field == SETTING_TV_CONTROL) {
    set_tv_control(value);
    ui_set_tv_control(value);
  }
  if (field == SETTING_TV_REMOTE) {
    set_tv_remote(value);
    ui_set_tv_remote(value);
  }
  if (field == SETTING_VOICE_SEARCH) settings_set_voice_search(value);
  if (field == SETTING_AUTO_UPDATE) set_auto_update(value);
  if (field == SETTING_SUBTITLES) {
    settings_set_subtitles(value);
    captions_set_wanted(value);
  }
  if (field == SETTING_AUDIO_DESCRIPTION) settings_set_prefer_audio_description(value);
  const int subtitles = field == SETTING_SUBTITLES || field == SETTING_AUDIO_DESCRIPTION;
  if (!subtitles) return;
  ui_set_subtitle_settings(settings_subtitles(), settings_prefer_audio_description());
}

static void show_recording_rules(void) {
  const struct ui_recording_rules recording_rules = {
    settings_start_early(), settings_finish_late(), settings_keep_episodes(),
    settings_watch_channels(), 0,
  };
  ui_set_recording_rules(&recording_rules);
}

static void show_game_picture(void) {
  struct ui_game_picture picture = {settings_game_fill(), settings_game_backdrop(), "", ""};
  game_fill_note(picture.fill_note, sizeof picture.fill_note);
  game_backdrop_note(picture.backdrop_note, sizeof picture.backdrop_note);
  ui_set_game_picture(&picture);
}

static void apply_game_pad(void) {
  struct ui_game_pad pad;
  const unsigned generation = bluetooth_game_pad_copy(&pad);
  if (generation == game_pad_shown_generation) return;
  game_pad_shown_generation = generation;
  ui_set_game_pad(&pad);
}

static void apply_bluetooth(void) {
  struct ui_bluetooth bluetooth;
  const unsigned generation = bluetooth_copy(&bluetooth);
  if (generation == bluetooth_shown_generation) return;
  bluetooth_shown_generation = generation;
  ui_set_bluetooth(&bluetooth);
}

static void scan_wifi(void) {
  wifi_scan_start();
  scan_dirty = 1;
}

static void join_wifi(const char *ssid, const char *password) {
  pthread_mutex_lock(&join_lock);
  const unsigned generation = ++join_generation;
  snprintf(join_ssid, sizeof join_ssid, "%s", ssid);
  snprintf(join_psk, sizeof join_psk, "%s", password);
  join_state = UI_WIFI_JOIN_WORKING;
  pthread_mutex_unlock(&join_lock);
  pthread_t thread;
  if (pthread_create(&thread, NULL, join_thread, (void *)(uintptr_t)generation)) {
    pthread_mutex_lock(&join_lock);
    memset(join_psk, 0, sizeof join_psk);
    pthread_mutex_unlock(&join_lock);
    finish_join(generation, UI_WIFI_JOIN_SAVE_FAILED);
    return;
  }
  pthread_detach(thread);
}

static void set_clock_24_hour(int enabled) {
  settings_set_clock_24_hour(enabled);
}

static void set_tv_control(int enabled) {
  settings_set_tv_control(enabled);
}

static void set_tv_remote(int enabled) {
  settings_set_tv_remote(enabled);
}

static void set_channel_filter(enum ui_channel_filter filter) {
  settings_set_channel_filter(filter);
}

static void set_surround_sound(enum ui_surround_sound choice) {
  settings_set_surround_sound(choice);
  player_set_surround_sound(settings_surround_sound());
}

static void set_four_three(enum ui_four_three choice) {
  settings_set_four_three(choice);
  player_apply_four_three();
}

static void set_developer_mode(int enabled) {
  developer_access_set_enabled(enabled);
}

static void remove_developer_keys(void) {
  developer_access_clear();
}

static void set_channel_logos(int enabled) {
  settings_set_channel_logos(enabled);
  imagery_set_channel_logos(enabled);
  if (!enabled) imagery_apply();
}

static void set_menu_title(int choice, const char *name) {
  settings_set_menu_title(choice, name);
  box_name_publish();
}

static void set_app_login(int enabled) {
  tvheadend_logins_request(enabled ? TVHEADEND_APP_TURN_ON : TVHEADEND_APP_TURN_OFF);
}

static void reset_app_login(void) {
  tvheadend_logins_request(TVHEADEND_APP_RESET);
}

static int app_login_on(void) {
  struct tvheadend_app_view view;
  tvheadend_logins_view(&view);
  const int on = view.state == TVHEADEND_APP_ON || view.state == TVHEADEND_APP_CHANGED;
  memset(&view, 0, sizeof view);
  return on;
}

static void apply_app_login(void) {
  struct tvheadend_app_view view;
  tvheadend_logins_view(&view);
  if (view.generation == app_login_shown_generation) return;
  app_login_shown_generation = view.generation;
  struct ui_app_login login = {(enum ui_app_login_state)view.state, "", "", ""};
  snprintf(login.address, sizeof login.address, "%s", view.address);
  snprintf(login.username, sizeof login.username, "%s", view.username);
  snprintf(login.password, sizeof login.password, "%s", view.password);
  ui_set_app_login(&login);
  memset(&view, 0, sizeof view);
}

static void set_recording_sharing(int enabled) {
  if (!recording_sharing_set(enabled)) return;
  ui_show_message("Sharing not changed. Check the recordings disk");
}

static void set_programme_pictures(int enabled) {
  settings_set_programme_pictures(enabled);
  imagery_set_programme_pictures(enabled);
  if (!enabled) imagery_apply();
}

static void apply_developer(void) {
  struct developer_state state;
  developer_access_state(&state);
  if (developer_shown && state.generation == developer_shown_generation) return;
  developer_shown = 1;
  developer_shown_generation = state.generation;
  const struct ui_developer developer = {
    state.enabled, state.ready, state.applied, state.key_count,
  };
  ui_set_developer(&developer);
  show_computers();
}

static void show_computers(void) {
  struct developer_computer found[DEVELOPER_COMPUTERS_LIMIT];
  const int count = developer_access_computers(found, DEVELOPER_COMPUTERS_LIMIT);
  struct ui_computer shown[UI_COMPUTERS_LIMIT];
  const int kept = count < UI_COMPUTERS_LIMIT ? count : UI_COMPUTERS_LIMIT;
  for (int i = 0; i < kept; i++) {
    snprintf(shown[i].id, sizeof shown[i].id, "%s", found[i].id);
    snprintf(shown[i].name, sizeof shown[i].name, "%s", found[i].name);
    char date[32] = "";
    const time_t added = (time_t)found[i].added;
    if (added) strftime(date, sizeof date, "%-d %b %Y", localtime(&added));
    if (found[i].address[0] && date[0]) {
      snprintf(shown[i].detail, sizeof shown[i].detail, "%s \xc2\xb7 Paired %s",
        found[i].address, date);
    } else snprintf(shown[i].detail, sizeof shown[i].detail, "Paired when Freetvbox was installed");
  }
  ui_set_computers(shown, kept);
}

static void apply_agents(void) {
  static int64_t next_ms;
  static struct ui_mcp shown;
  static int has_shown;
  static unsigned generation_shown;
  static struct agent_access_view view;
  agent_access_view(&view);
  const int due = monotonic_ms() >= next_ms;
  if (has_shown && !due && view.generation == generation_shown) return;
  next_ms = monotonic_ms() + AGENTS_SHOW_AGAIN_MS;
  generation_shown = view.generation;
  static struct ui_mcp fresh;
  memset(&fresh, 0, sizeof fresh);
  fresh.enabled = view.enabled;
  fresh.delete_allowed = view.delete_allowed;
  fresh.count = view.count;
  for (int i = 0; i < view.count; i++) {
    fill_agent(&view.agents[i], (int64_t)time(NULL), &fresh.keys[i]);
  }
  if (has_shown && !memcmp(&fresh, &shown, sizeof fresh)) return;
  has_shown = 1;
  shown = fresh;
  ui_set_mcp(&fresh);
}

static void fill_agent(const struct agent *agent, int64_t now, struct ui_mcp_key *out) {
  const struct ui_mcp_key_times times = {agent->added_at, agent->used_at, now,
    settings_clock_24_hour()};
  snprintf(out->id, sizeof out->id, "%s", agent->id);
  snprintf(out->name, sizeof out->name, "%s", agent->name);
  ui_mcp_key_detail(&times, out->detail, sizeof out->detail);
}

static void set_agent_access(int enabled) {
  if (agent_access_set_enabled(enabled)) ui_show_message(AGENTS_NOT_SAVED);
}

static void set_agent_delete(int allowed) {
  if (agent_access_set_delete(allowed)) ui_show_message(AGENTS_NOT_SAVED);
}

static void remove_agent(const char *id) {
  if (agent_access_remove(id) == AGENT_ACCESS_SAVE_FAILED) ui_show_message(AGENTS_NOT_SAVED);
}

static void remove_computer(const char *id) {
  developer_access_remove_computer(id);
}

_Static_assert((int)TAILNET_SIGN_IN == (int)UI_AWAY_SIGN_IN && (int)TAILNET_ON == (int)UI_AWAY_ON,
  "tailnet and UI states line up");

static void apply_away(void) {
  static struct ui_away shown;
  static int has_shown;
  struct tailnet_view view;
  tailnet_read_view(&view);
  struct ui_away away;
  memset(&away, 0, sizeof away);
  away.state = (enum ui_away_state)view.state;
  away.percent = view.percent;
  snprintf(away.sign_in_link, sizeof away.sign_in_link, "%s", view.sign_in_link);
  snprintf(away.account, sizeof away.account, "%s", view.account);
  snprintf(away.name, sizeof away.name, "%s", view.name);
  if (has_shown && !memcmp(&shown, &away, sizeof away)) return;
  shown = away;
  has_shown = 1;
  ui_set_away(&away);
}

static void set_auto_update(int enabled) {
  settings_set_auto_update(enabled);
  updates_wake();
}

static void check_updates(void) {
  updates_check_now();
}

static void install_update(void) {
  updates_install_now();
}

static void revert_update(void) {
  updates_revert_now();
}

static void apply_updates(void) {
  struct update_status status;
  updates_copy(&status);
  const int automatic = settings_auto_update();
  if (updates_shown && status.generation == updates_shown_generation &&
    automatic == updates_shown_automatic) return;
  updates_shown = 1;
  updates_shown_generation = status.generation;
  updates_shown_automatic = automatic;
  struct ui_updates shown = {0};
  shown.automatic = automatic;
  shown.install_requested = status.install_requested;
  shown.waiting_for_recording = status.waiting == UPDATE_WAIT_RECORDING ||
    status.waiting == UPDATE_WAIT_DUE;
  shown.rolled_back = status.rolled_back;
  shown.reverting = status.reverting;
  snprintf(shown.previous, sizeof shown.previous, "%s", status.previous);
  shown.state = ui_state_of(status.phase);
  shown.note = ui_note_of(status.result);
  snprintf(shown.current, sizeof shown.current, "%s", status.current);
  snprintf(shown.available, sizeof shown.available, "%s", status.available);
  snprintf(shown.failed, sizeof shown.failed, "%s", status.failed);
  shown.last_check = status.last_check;
  ui_set_updates(&shown);
  const int install_waits = shown.install_requested && shown.waiting_for_recording;
  if (install_waits && !install_wait_told) ui_show_message("Installs when the recording ends");
  install_wait_told = install_waits;
}

static enum ui_update_state ui_state_of(enum update_phase phase) {
  static const enum ui_update_state states[] = {
    UI_UPDATE_IDLE, UI_UPDATE_CHECKING, UI_UPDATE_DOWNLOADING, UI_UPDATE_READY,
    UI_UPDATE_INSTALLING,
  };
  return states[phase];
}

static enum ui_update_note ui_note_of(enum update_result result) {
  static const enum ui_update_note notes[] = {
    UI_UPDATE_NOTE_NONE, UI_UPDATE_NOTE_CURRENT, UI_UPDATE_NOTE_UNREACHABLE,
    UI_UPDATE_NOTE_REJECTED, UI_UPDATE_NOTE_NO_KEY, UI_UPDATE_NOTE_NO_CLOCK, UI_UPDATE_NOTE_DISK,
    UI_UPDATE_NOTE_INSTALL_FAILED,
  };
  return notes[result];
}

void settings_screen_show_learning(int working_remote_pressed) {
  ui_set_learning_cancel_key(remote_learning_cancel_key());
  ui_set_learning_working_remote(working_remote_pressed);
  ui_show_learning(remote_learning_wanted(), remote_learning_step(), remote_learning_steps(),
    remote_learning_skippable());
}

void settings_screen_cancel_remote_setup(const char *cause) {
  remote_learning_cancel();
  ui_show_home();
  ui_show_message(strcmp(cause, "wait")
    ? "Remote setup cancelled. Your old buttons still work"
    : "No button press arrived. Your old buttons still work");
  printf("FREETVBOXD REMOTE RELEARN CANCELLED CAUSE=%s\n", cause);
}

static void set_up_remote(void) {
  remote_learning_restart();
  if (!remote_learning()) return;
  ui_set_learning_cancel_seconds(REMOTE_RELEARN_CANCEL_SECONDS);
  settings_screen_show_learning(0);
}

static void apply_scan(void) {
  static struct wifi_scan scan;
  static struct ui_wifi_network networks[UI_WIFI_LIMIT];
  wifi_scan_copy(&scan);
  const int changed = scan.generation != scan_shown_generation ||
    scan.scanning != scan_shown_scanning;
  if (!changed && !scan_dirty) return;
  scan_dirty = 0;
  scan_shown_generation = scan.generation;
  scan_shown_scanning = scan.scanning;
  char saved[WIFI_SSID_SIZE];
  wifi_saved_ssid(saved, sizeof saved);
  const int count = scan.count < UI_WIFI_LIMIT ? scan.count : UI_WIFI_LIMIT;
  for (int i = 0; i < count; i++) {
    const struct wifi_network *found = &scan.networks[i];
    struct ui_wifi_network *network = &networks[i];
    snprintf(network->ssid, sizeof network->ssid, "%s", found->ssid);
    snprintf(network->band, sizeof network->band, "%s", found->band ? found->band : "");
    network->bars = found->bars;
    network->secured = found->secured;
    network->saved = saved[0] && !strcmp(saved, found->ssid);
  }
  ui_set_wifi_networks(networks, count, scan.scanning);
}

static void apply_join(void) {
  pthread_mutex_lock(&join_lock);
  const enum ui_wifi_join state = join_state;
  const unsigned generation = join_generation;
  pthread_mutex_unlock(&join_lock);
  if (state == join_shown && generation == join_shown_generation) return;
  join_shown = state;
  join_shown_generation = generation;
  ui_set_wifi_join(state);
}

static void apply_remote(void) {
  const int skipped = remote_learning_skip_idle();
  if (skipped) {
    show_volume_skipped(skipped);
    return;
  }
  if (remote_learning_abandoned()) settings_screen_cancel_remote_setup("wait");
}

static void show_volume_skipped(int result) {
  settings_screen_forget_reused_buttons();
  ui_show_home();
  ui_show_message(result > 0
    ? "Remote set up. Optional buttons skipped"
    : "Remote set up, but the buttons could not be saved");
  printf("FREETVBOXD REMOTE RELEARN VOLUME SKIPPED SAVED=%d\n", result > 0);
}

static void *join_thread(void *argument) {
  const unsigned generation = (unsigned)(uintptr_t)argument;
  char ssid[WIFI_SSID_SIZE];
  char psk[PSK_SIZE];
  pthread_mutex_lock(&join_lock);
  memcpy(ssid, join_ssid, sizeof ssid);
  memcpy(psk, join_psk, sizeof psk);
  memset(join_psk, 0, sizeof join_psk);
  pthread_mutex_unlock(&join_lock);
  const long log_offset = log_end();
  const enum wifi_connect_result saved = wifi_connect(ssid, psk);
  memset(psk, 0, sizeof psk);
  if (saved != WIFI_CONNECT_OK) {
    finish_join(generation, saved == WIFI_CONNECT_WRITE_FAILED
      ? UI_WIFI_JOIN_SAVE_FAILED
      : UI_WIFI_JOIN_FAILED);
    return NULL;
  }
  for (int waited = 0; waited < JOIN_TIMEOUT_SECONDS; waited++) {
    sleep(1);
    if (superseded(generation)) return NULL;
    if (joined(ssid, log_offset)) {
      wifi_connect_confirm();
      finish_join(generation, UI_WIFI_JOIN_CONNECTED);
      printf("FREETVBOXD WIFI JOINED\n");
      return NULL;
    }
  }
  if (superseded(generation)) return NULL;
  wifi_connect_revert();
  finish_join(generation, UI_WIFI_JOIN_FAILED);
  printf("FREETVBOXD WIFI JOIN TIMED OUT\n");
  return NULL;
}

static void finish_join(unsigned generation, enum ui_wifi_join state) {
  pthread_mutex_lock(&join_lock);
  if (generation == join_generation) join_state = state;
  pthread_mutex_unlock(&join_lock);
}

static int superseded(unsigned generation) {
  pthread_mutex_lock(&join_lock);
  const int replaced = generation != join_generation;
  pthread_mutex_unlock(&join_lock);
  return replaced;
}

static int joined(const char *ssid, long log_offset) {
  struct ui_network network;
  network_copy(&network);
  return !strcmp(network.wifi_ssid, ssid) && leased_since(log_offset);
}

static long log_end(void) {
  FILE *file = fopen(DHCP_LOG, "r");
  if (!file) return 0;
  const long end = fseek(file, 0, SEEK_END) ? 0 : ftell(file);
  fclose(file);
  return end > 0 ? end : 0;
}

static int leased_since(long offset) {
  FILE *file = fopen(DHCP_LOG, "r");
  if (!file) return 0;
  fseek(file, 0, SEEK_END);
  if (ftell(file) < offset) offset = 0;
  fseek(file, offset, SEEK_SET);
  char line[256];
  int found = 0;
  while (!found && fgets(line, sizeof line, file)) found = strstr(line, WIFI_LEASE) != NULL;
  fclose(file);
  return found;
}

static void apply_uninstall(void) {
  static unsigned shown_generation;
  struct uninstall_view view;
  uninstall_copy(&view);
  if (view.generation == shown_generation) return;
  shown_generation = view.generation;
  struct ui_uninstall shown = {0};
  shown.stage = (enum ui_uninstall_stage)view.stage;
  shown.fetch_recordings = view.summary.fetch_recordings;
  shown.set_aside = view.summary.set_aside;
  shown.kept_recordings = view.summary.kept_recordings;
  shown.freetvbox_recordings = view.summary.freetvbox_recordings;
  shown.freetvbox_bytes = view.summary.freetvbox_bytes;
  snprintf(shown.message, sizeof shown.message, "%s", view.message);
  ui_set_uninstall(&shown);
}

static int uninstall_busy(char *reason, size_t size) {
  struct update_status status;
  updates_copy(&status);
  const int busy = status.phase == UPDATE_PHASE_DOWNLOADING ||
    status.phase == UPDATE_PHASE_INSTALLING || status.reverting || status.install_requested;
  if (busy) snprintf(reason, size, "An update is downloading or installing. Try again when it "
    "finishes.");
  return busy;
}

static void start_settings_lock(void) {
  settings_lock_load(SETTINGS_LOCK_FILE, settings_lock_clock());
  parental_load(PARENTAL_FILE);
  const struct ui_settings_lock_handlers handlers = {
    check_settings_pin, settings_pin_wait, set_settings_pin, clear_settings_pin,
  };
  ui_set_settings_lock_handlers(&handlers);
  char computer[48];
  installer_computer_read(INSTALLED_FROM_FILE, computer, sizeof computer);
  ui_set_installer_computer(computer);
  apply_settings_lock();
}

static enum ui_pin_answer check_settings_pin(const char *pin, int *wait_seconds) {
  const enum settings_lock_answer answer = settings_lock_check(pin, settings_lock_clock(),
    wait_seconds);
  if (answer == SETTINGS_LOCK_WRONG) printf("FREETVBOXD SETTINGS_LOCK WRONG_PIN\n");
  if (answer == SETTINGS_LOCK_WAIT) return UI_PIN_WAIT;
  return answer == SETTINGS_LOCK_WRONG ? UI_PIN_WRONG : UI_PIN_RIGHT;
}

static int settings_pin_wait(void) {
  struct settings_lock_state state;
  settings_lock_state(settings_lock_clock(), &state);
  return state.wait_seconds;
}

static int set_settings_pin(const char *pin) {
  const int failed = settings_lock_set(pin);
  printf("FREETVBOXD SETTINGS_LOCK %s BY=tv\n", failed ? "SAVE_FAILED" : "ON");
  return failed;
}

static int clear_settings_pin(void) {
  const int failed = settings_lock_clear();
  printf("FREETVBOXD SETTINGS_LOCK %s BY=tv\n", failed ? "OFF_FAILED" : "OFF");
  return failed;
}

static void apply_settings_lock(void) {
  const unsigned generation = settings_lock_generation();
  if (lock_shown && generation == lock_shown_generation) return;
  lock_shown = 1;
  lock_shown_generation = generation;
  struct settings_lock_state state;
  settings_lock_state(settings_lock_clock(), &state);
  ui_set_settings_lock(state.on);
  display_parental_changed();
}

int settings_screen_apply_parental(const struct parental_patch *patch) {
  int failed = 0;
  if (patch->has_limit) failed |= parental_set_limit(patch->limit);
  if (patch->has_unrated) failed |= parental_set_unrated_needs_pin(patch->unrated_needs_pin);
  if (patch->has_hours) {
    const struct ui_pin_hours hours = parental_patch_hours(patch, parental_hours());
    failed |= parental_set_hours(&hours);
  }
  if (patch->has_unlock) failed |= parental_set_unlock_minutes(patch->unlock_minutes);
  if (patch->has_channel) {
    failed |= parental_set_channel_blocked(patch->channel_uuid, patch->channel_blocked);
  }
  printf("FREETVBOXD PARENTAL CHANGED BY=api%s\n", failed ? " SAVE_FAILED" : "");
  display_parental_changed();
  return failed;
}

static void apply_button(enum settings_field field, int button,
  const struct settings_patch *patch) {
  if (!patch->present[field]) return;
  set_button_choice(button, &patch->chosen.buttons[button]);
  show_button(button);
}

static void show_button(int button) {
  const struct ui_button_choice choice = remote_button_choice(button);
  ui_set_button_learnt(button, remote_button_available(button));
  ui_set_button_choice(button, &choice);
}

static void add_button(void) {
  button_capture_start(monotonic_ms());
  if (button_capture_active()) ui_show_button_capture(BUTTON_CAPTURE_SECONDS, UI_KEY_NONE);
}

static void remove_button(int button) {
  const int failed = remote_button_forget(button);
  show_button(button);
  printf("FREETVBOXD REMOTE BUTTON=%d REMOVED%s\n", button, failed ? " SAVE_FAILED" : "");
}

int settings_screen_capturing_button(void) {
  return button_capture_active() && ui_button_capture_showing();
}

void settings_screen_capture_button(const struct button_press *press) {
  const struct button_capture_result result = button_capture_take(press);
  if (result.step == BUTTON_CAPTURE_IGNORED) return;
  printf("FREETVBOXD REMOTE BUTTON_CAPTURE STEP=%d BUTTON=%d CODE=%x\n", (int)result.step,
    result.button, press->code);
  if (result.step == BUTTON_CAPTURE_IN_USE) {
    ui_show_button_capture(BUTTON_CAPTURE_SECONDS, press->key);
    return;
  }
  ui_hide_button_capture();
  if (result.step == BUTTON_CAPTURE_FAILED) ui_show_message("The button could not be saved");
  if (result.step != BUTTON_CAPTURE_LEARNT) return;
  show_button(result.button);
  ui_open_learnt_button(result.button);
}

static void apply_button_capture(void) {
  if (!button_capture_active()) return;
  const int seconds = button_capture_seconds_left(monotonic_ms());
  if (seconds && ui_button_capture_showing()) {
    ui_show_button_capture(seconds, button_capture_key_in_use());
    return;
  }
  button_capture_stop();
  ui_hide_button_capture();
  printf("FREETVBOXD REMOTE BUTTON_CAPTURE ENDED CAUSE=%s\n", seconds ? "screen" : "wait");
}

void settings_screen_forget_reused_buttons(void) {
  for (int button = UI_BUTTON_EXTRA; button < UI_BUTTON_COUNT; button++) {
    if (remote_translate(remote_button_code(button)) != UI_KEY_NONE) remove_button(button);
  }
}

static void set_button_choice(int button, const struct ui_button_choice *choice) {
  const int failed = remote_button_set(button, choice);
  printf("FREETVBOXD REMOTE BUTTON=%d PLACE=%d%s\n", button, (int)choice->place,
    failed ? " SAVE_FAILED" : "");
}

static void set_rating_limit(enum ui_rating_limit limit) {
  const int failed = parental_set_limit(limit);
  printf("FREETVBOXD PARENTAL LIMIT=%d%s\n", (int)limit, failed ? " SAVE_FAILED" : "");
  display_parental_changed();
}

static void set_unrated_needs_pin(int needs_pin) {
  const int failed = parental_set_unrated_needs_pin(needs_pin);
  printf("FREETVBOXD PARENTAL UNRATED=%d%s\n", needs_pin != 0, failed ? " SAVE_FAILED" : "");
  display_parental_changed();
}

static void set_pin_hours(const struct ui_pin_hours *hours) {
  const int failed = parental_set_hours(hours);
  printf("FREETVBOXD PARENTAL HOURS=%d FROM=%d UNTIL=%d%s\n", hours->limited, hours->from,
    hours->until, failed ? " SAVE_FAILED" : "");
  display_parental_changed();
}

static void set_unlock_minutes(int minutes) {
  const int failed = parental_set_unlock_minutes(minutes);
  printf("FREETVBOXD PARENTAL UNLOCK_MINUTES=%d%s\n", minutes, failed ? " SAVE_FAILED" : "");
  display_parental_changed();
}

static void set_channel_blocked(const char *uuid, int blocked) {
  const int failed = parental_set_channel_blocked(uuid, blocked);
  printf("FREETVBOXD PARENTAL BLOCK=%d%s\n", blocked != 0, failed ? " SAVE_FAILED" : "");
  display_parental_changed();
}
