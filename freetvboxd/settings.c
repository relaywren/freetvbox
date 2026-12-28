#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "durable_save.h"
#include "no_use.h"
#include "recording_rules.h"
#include "settings.h"
#include "timeshift_rules.h"
#include "tuner_sharing.h"
#include "ui_pip_rules.h"
#include "ui_playback_rules.h"
#include "ui_radio_rules.h"
#include "ui_title_text.h"

#define CLOCK_KEY "clock"
#define INTRO_HOLD_KEY "intro_hold_ms"
#define TV_CONTROL_KEY "tv_control"
#define TV_REMOTE_KEY "tv_remote"
#define VOICE_SEARCH_KEY "voice_search"
#define AWAY_FROM_HOME_KEY "away_from_home"
#define CHANNEL_FILTER_KEY "channel_filter"
#define FAVOURITES_ONLY_KEY "favourites_only"
#define RADIO_FAVOURITES_ONLY_KEY "favourites_only_radio"
#define RECORDINGS_SORT_KEY "recordings_sort"
#define GAMES_SORT_KEY "games_sort"
#define PHOTO_SECONDS_KEY "photo_seconds"
#define PHOTO_ORDER_KEY "photo_order"
#define PHOTO_REPEAT_KEY "photo_repeat"
#define FAVOURITES_ORDERED_KEY "favourites_ordered"
#define CHANNEL_LOGOS_KEY "channel_logos"
#define PROGRAMME_PICTURES_KEY "programme_pictures"
#define AUTO_UPDATE_KEY "auto_update"
#define DEFAULT_INTRO_HOLD_MS 3000
#define SUBTITLES_KEY "subtitles"
#define SUBTITLE_SIZE_KEY "subtitle_size"
#define SUBTITLE_COLOUR_KEY "subtitle_colour"
#define SUBTITLE_BACKGROUND_KEY "subtitle_background"
#define FILM_SOUND_LANGUAGE_KEY "film_sound_language"
#define FILM_SOUND_DESCRIBED_KEY "film_sound_described"
#define FILM_SUBTITLE_LANGUAGE_KEY "film_subtitle_language"
#define FILM_SUBTITLE_HEARING_KEY "film_subtitle_hearing_impaired"
#define FILM_SUBTITLE_INSIDE_KEY "film_subtitle_inside"
#define AUDIO_DESCRIPTION_KEY "prefer_audio_description"
#define RESOLUTION_KEY "resolution"
#define PICTURE_RATE_KEY "picture_rate"
#define FOUR_THREE_KEY "four_three"
#define SCREENSAVER_KEY "screensaver"
#define SCREENSAVER_MINUTES_KEY "screensaver_minutes"
#define CORNER_GOALS_KEY "screensaver_corner_goals"
#define SURROUND_SOUND_KEY "surround_sound"
#define GAMES_MENU_KEY "games_menu"
#define GAMES_FREE_PLAY_KEY "games_free_play"
#define GAME_FILL_KEY "game_fill_screen"
#define GAME_BACKDROP_KEY "game_background_effects"
#define MENU_SOUNDS_KEY "menu_sounds"
#define NETWORK_SYMBOL_ALWAYS_KEY "network_symbol_always"
#define HIDE_SCROLL_BARS_KEY "hide_scroll_bars"
#define RADIO_MOVE_KEY "radio_move"
#define PIP_CORNER_KEY "pip_corner"
#define RADIO_DIM_KEY "radio_dim"
#define RADIO_BLACK_KEY "radio_black"
#define RADIO_MENU_KEY "radio_menu"
#define KIDS_INTRO_KEY "kids_intro"
#define KIDS_INTRO_MUSIC_KEY "kids_intro_music"
#define SCROLL_BAR_INSET_KEY "scroll_bar_inset"
#define GAME_CHOICE_KEY "game_%d_%s"
#define GAME_TIPS_SEEN_KEY "game_tips_seen"
#define AD_BREAK_DETECTION_KEY "ad_break_detection"
#define SKIP_AD_BREAKS_KEY "skip_ad_breaks"
#define FOLLOW_TV_KEY "follow_tv_standby"
#define STANDBY_AFTER_KEY "standby_after_minutes"
#define START_EARLY_KEY "record_start_early"
#define FINISH_LATE_KEY "record_finish_late"
#define KEEP_EPISODES_KEY "keep_episodes"
#define FOLLOW_LATE_PROGRAMMES_KEY "follow_late_programmes"
#define LIVE_PAUSE_HOURS_KEY "live_pause_hours"
#define SKIP_BACK_SECONDS_KEY "skip_back_seconds"
#define SKIP_FORWARD_SECONDS_KEY "skip_forward_seconds"
#define MAKE_ROOM_KEY "make_room"
#define KEEP_DELETED_KEY "keep_deleted"
#define SHARE_TUNERS_KEY "share_tuners"
#define SHARE_TUNER_COUNT_KEY "share_tuner_count"
#define AUTO_DELETE_WATCHED_KEY "auto_delete_watched"
#define PLAY_NEXT_EPISODE_KEY "play_next_episode"
#define WATCH_CHANNELS_KEY "watch_channels"
#define MENU_TITLE_KEY "menu_title"
#define MENU_TITLE_FADE_KEY "menu_title_fade"
#define MENU_TITLE_NAME_KEY "menu_title_name"
#define LINE_LIMIT 256
#define DEFAULT_SCREENSAVER_MINUTES 10
#define LONGEST_SCREENSAVER_MINUTES 60

static pthread_mutex_t settings_lock = PTHREAD_MUTEX_INITIALIZER;
static const char *settings_path;
static int clock_24_hour;
static int intro_hold_ms = DEFAULT_INTRO_HOLD_MS;
static int tv_control = 1;
static volatile int tv_remote = 1;
static volatile int voice_search = 1;
static volatile int away_from_home;
static volatile int subtitles;
static struct ui_subtitle_style subtitle_style;
static struct film_choices film_choices;
static volatile int prefer_audio_description;
static int auto_update = 1;
static enum ui_channel_filter channel_filter = UI_CHANNEL_FILTER_ALL;
static int favourites_only;
static int radio_favourites_only;
static int recordings_sort;
static int games_sort;
static struct photo_choices photo_choices = {10, 0, 1};
static int favourites_ordered;
static int channel_logos = 1;
static int programme_pictures = 1;
static enum ui_resolution resolution = UI_RESOLUTION_COUNT;
static enum ui_picture_rate picture_rate = UI_PICTURE_RATE_COUNT;
static volatile int four_three = UI_FOUR_THREE_BARS;
static int screensaver = 1;
static int screensaver_minutes = DEFAULT_SCREENSAVER_MINUTES;
static enum ui_corner_goals corner_goals = UI_CORNER_GOALS_SOMETIMES;
static enum ui_surround_sound surround_sound = UI_SURROUND_AUTOMATIC;
static int games_menu = 1;
static int games_free_play = 1;
static int game_fill = 1;
static int game_backdrop = 1;
static struct ui_game_choices game_choices[UI_BUILT_IN_GAMES] = {
  [0 ... UI_BUILT_IN_GAMES - 1] = {GAME_DIFFICULTY_NORMAL, 0, UI_GAME_VOICE_AUSTRALIAN, 1},
};
static int playing_game;
static int game_tips_seen;
static int menu_sounds;
static int network_symbol_always = 1;
static int hide_scroll_bars;
static enum ui_radio_move radio_move = UI_RADIO_MOVE_EVERY_MINUTE;
static int pip_corner = UI_PIP_DEFAULT_CORNER;
static enum ui_radio_dim radio_dim = UI_RADIO_DIM_2_MINUTES;
static enum ui_radio_black radio_black = UI_RADIO_BLACK_15_MINUTES;
static int radio_menu = 1;
static int kids_intro = 1;
static int kids_intro_music = 1;
static int scroll_bar_inset = UI_SCROLL_BAR_INSET_DEFAULT;
static volatile int ad_break_detection;
static volatile int skip_ad_breaks;
static volatile int follow_tv = 1;
static int standby_after_minutes = NO_USE_DEFAULT_MINUTES;
static volatile int start_early = RECORDING_RULES_START_EARLY;
static volatile int finish_late = RECORDING_RULES_FINISH_LATE;
static volatile int keep_episodes = RECORDING_RULES_KEEP_ALL;
static volatile int follow_late_programmes = 1;
static volatile int live_pause_hours = TIMESHIFT_DEFAULT_HOURS;
static volatile int skip_back_seconds = UI_SKIP_BACK_DEFAULT;
static volatile int skip_forward_seconds = UI_SKIP_FORWARD_DEFAULT;
static volatile int make_room = 1;
static volatile int keep_deleted = 1;
static volatile int share_tuners;
static volatile int share_tuner_count = TUNER_SHARING_DEFAULT;
static volatile int auto_delete_watched;
static volatile int play_next_episode = 1;
static volatile int watch_channels = RECORDING_CHANNELS_BOTH;
static enum ui_menu_title menu_title = UI_MENU_TITLE_FREETVBOX;
static int menu_title_fade = 1;
static char menu_title_name[UI_TITLE_TEXT_BYTES];

static void write_file(void);
static void fill_settings(FILE *file);
static int valid_sort(int value, int count);
static enum ui_channel_filter valid_channel_filter(int value);
static int valid_watch_channels(int value);
static enum ui_resolution valid_resolution(int value);
static enum ui_picture_rate valid_picture_rate(int value);
static enum ui_four_three valid_four_three(int value);
static int valid_screensaver_minutes(int value);
static int valid_scroll_bar_inset(int value);
static enum ui_corner_goals valid_corner_goals(int value);
static enum game_difficulty valid_difficulty(int value);
static enum game_difficulty offered_difficulty(int game, enum game_difficulty difficulty);
static void drop_free_play_choices(void);
static enum ui_game_voice valid_voice(int value);
static int known_game(int game);
static void load_game_choice(const char *key, int value);
static void fill_game_choices(FILE *file);
static enum ui_surround_sound valid_surround_sound(int value);
static void load_value(const char *key, int value);
static void load_text(const char *key, const char *text);
static enum ui_menu_title valid_menu_title(int value);
static void copy_title_name(const char *text);
static void copy_language(const char *text, char out[FILM_LANGUAGE_BYTES]);

void settings_load(const char *path) {
  durable_save_flush();
  pthread_mutex_lock(&settings_lock);
  settings_path = path;
  FILE *file = fopen(path, "r");
  char line[LINE_LIMIT];
  while (file && fgets(line, sizeof line, file)) {
    line[strcspn(line, "\r\n")] = '\0';
    char *equals = strchr(line, '=');
    if (!equals) continue;
    *equals = '\0';
    load_text(line, equals + 1);
  }
  if (file) fclose(file);
  drop_free_play_choices();
  pthread_mutex_unlock(&settings_lock);
}

static void load_text(const char *key, const char *text) {
  if (!strcmp(key, MENU_TITLE_NAME_KEY)) {
    copy_title_name(text);
    return;
  }
  if (!strcmp(key, FILM_SOUND_LANGUAGE_KEY)) copy_language(text, film_choices.sound_language);
  if (!strcmp(key, FILM_SUBTITLE_LANGUAGE_KEY)) {
    copy_language(text, film_choices.subtitle_language);
  }
  int value;
  if (sscanf(text, "%d", &value) == 1) load_value(key, value);
}

static void load_value(const char *key, int value) {
  if (!strcmp(key, CLOCK_KEY)) clock_24_hour = value == 24;
  if (!strcmp(key, INTRO_HOLD_KEY) && value >= 0) intro_hold_ms = value;
  if (!strcmp(key, TV_CONTROL_KEY)) tv_control = value != 0;
  if (!strcmp(key, TV_REMOTE_KEY)) tv_remote = value != 0;
  if (!strcmp(key, VOICE_SEARCH_KEY)) voice_search = value != 0;
  if (!strcmp(key, AWAY_FROM_HOME_KEY)) away_from_home = value != 0;
  if (!strcmp(key, SUBTITLES_KEY)) subtitles = value != 0;
  if (!strcmp(key, SUBTITLE_SIZE_KEY)) subtitle_style.size = value;
  if (!strcmp(key, SUBTITLE_COLOUR_KEY)) subtitle_style.colour = value;
  if (!strcmp(key, SUBTITLE_BACKGROUND_KEY)) subtitle_style.background = value;
  if (!strcmp(key, FILM_SOUND_DESCRIBED_KEY)) film_choices.sound_described = value != 0;
  if (!strcmp(key, FILM_SUBTITLE_HEARING_KEY)) film_choices.subtitle_hearing_impaired = value != 0;
  if (!strcmp(key, FILM_SUBTITLE_INSIDE_KEY)) film_choices.subtitle_inside = value != 0;
  if (!strcmp(key, AUDIO_DESCRIPTION_KEY)) prefer_audio_description = value != 0;
  if (!strcmp(key, CHANNEL_FILTER_KEY)) channel_filter = valid_channel_filter(value);
  if (!strcmp(key, FAVOURITES_ONLY_KEY)) favourites_only = value != 0;
  if (!strcmp(key, RADIO_FAVOURITES_ONLY_KEY)) radio_favourites_only = value != 0;
  if (!strcmp(key, RECORDINGS_SORT_KEY)) recordings_sort = valid_sort(value, UI_RECORDINGS_SORT_COUNT);
  if (!strcmp(key, PHOTO_SECONDS_KEY)) photo_choices.seconds = value;
  if (!strcmp(key, PHOTO_ORDER_KEY)) photo_choices.order = value;
  if (!strcmp(key, PHOTO_REPEAT_KEY)) photo_choices.repeats = value != 0;
  if (!strcmp(key, GAMES_SORT_KEY)) games_sort = valid_sort(value, UI_GAMES_SORT_COUNT);
  if (!strcmp(key, FAVOURITES_ORDERED_KEY)) favourites_ordered = value != 0;
  if (!strcmp(key, CHANNEL_LOGOS_KEY)) channel_logos = value != 0;
  if (!strcmp(key, PROGRAMME_PICTURES_KEY)) programme_pictures = value != 0;
  if (!strcmp(key, AUTO_UPDATE_KEY)) auto_update = value != 0;
  if (!strcmp(key, RESOLUTION_KEY)) resolution = valid_resolution(value);
  if (!strcmp(key, PICTURE_RATE_KEY)) picture_rate = valid_picture_rate(value);
  if (!strcmp(key, FOUR_THREE_KEY)) four_three = valid_four_three(value);
  if (!strcmp(key, SCREENSAVER_KEY)) screensaver = value != 0;
  if (!strcmp(key, CORNER_GOALS_KEY)) corner_goals = valid_corner_goals(value);
  if (!strcmp(key, SURROUND_SOUND_KEY)) surround_sound = valid_surround_sound(value);
  if (!strcmp(key, GAMES_MENU_KEY)) games_menu = value != 0;
  if (!strcmp(key, GAMES_FREE_PLAY_KEY)) games_free_play = value != 0;
  if (!strcmp(key, GAME_FILL_KEY)) game_fill = value != 0;
  if (!strcmp(key, GAME_BACKDROP_KEY)) game_backdrop = value != 0;
  load_game_choice(key, value);
  if (!strcmp(key, GAME_TIPS_SEEN_KEY)) game_tips_seen = value;
  if (!strcmp(key, MENU_SOUNDS_KEY)) menu_sounds = value != 0;
  if (!strcmp(key, NETWORK_SYMBOL_ALWAYS_KEY)) network_symbol_always = value != 0;
  if (!strcmp(key, HIDE_SCROLL_BARS_KEY)) hide_scroll_bars = value != 0;
  if (!strcmp(key, RADIO_MOVE_KEY)) radio_move = ui_radio_move_checked(value);
  if (!strcmp(key, PIP_CORNER_KEY)) pip_corner = ui_pip_corner_checked(value);
  if (!strcmp(key, RADIO_DIM_KEY)) radio_dim = ui_radio_dim_checked(value);
  if (!strcmp(key, RADIO_BLACK_KEY)) radio_black = ui_radio_black_checked(value);
  if (!strcmp(key, RADIO_MENU_KEY)) radio_menu = value != 0;
  if (!strcmp(key, KIDS_INTRO_KEY)) kids_intro = value != 0;
  if (!strcmp(key, KIDS_INTRO_MUSIC_KEY)) kids_intro_music = value != 0;
  if (!strcmp(key, SCROLL_BAR_INSET_KEY)) scroll_bar_inset = valid_scroll_bar_inset(value);
  if (!strcmp(key, AD_BREAK_DETECTION_KEY)) ad_break_detection = value != 0;
  if (!strcmp(key, SKIP_AD_BREAKS_KEY)) skip_ad_breaks = value != 0;
  if (!strcmp(key, FOLLOW_TV_KEY)) follow_tv = value != 0;
  if (!strcmp(key, STANDBY_AFTER_KEY)) standby_after_minutes = no_use_choice(value);
  if (!strcmp(key, START_EARLY_KEY)) start_early = recording_rules_padding(value, start_early);
  if (!strcmp(key, FINISH_LATE_KEY)) finish_late = recording_rules_padding(value, finish_late);
  if (!strcmp(key, KEEP_EPISODES_KEY)) keep_episodes = recording_rules_keep(value, keep_episodes);
  if (!strcmp(key, FOLLOW_LATE_PROGRAMMES_KEY)) follow_late_programmes = value != 0;
  if (!strcmp(key, LIVE_PAUSE_HOURS_KEY)) live_pause_hours = timeshift_hours_choice(value);
  if (!strcmp(key, SKIP_BACK_SECONDS_KEY)) {
    skip_back_seconds = ui_skip_choice(value, UI_SKIP_BACK_DEFAULT);
  }
  if (!strcmp(key, SKIP_FORWARD_SECONDS_KEY)) {
    skip_forward_seconds = ui_skip_choice(value, UI_SKIP_FORWARD_DEFAULT);
  }
  if (!strcmp(key, MAKE_ROOM_KEY)) make_room = value != 0;
  if (!strcmp(key, KEEP_DELETED_KEY)) keep_deleted = value != 0;
  if (!strcmp(key, SHARE_TUNERS_KEY)) share_tuners = value != 0;
  if (!strcmp(key, SHARE_TUNER_COUNT_KEY)) share_tuner_count = tuner_sharing_count(value);
  if (!strcmp(key, AUTO_DELETE_WATCHED_KEY)) auto_delete_watched = value != 0;
  if (!strcmp(key, PLAY_NEXT_EPISODE_KEY)) play_next_episode = value != 0;
  if (!strcmp(key, WATCH_CHANNELS_KEY)) watch_channels = valid_watch_channels(value);
  if (!strcmp(key, SCREENSAVER_MINUTES_KEY)) {
    screensaver_minutes = valid_screensaver_minutes(value);
  }
  if (!strcmp(key, MENU_TITLE_KEY)) menu_title = valid_menu_title(value);
  if (!strcmp(key, MENU_TITLE_FADE_KEY)) menu_title_fade = value != 0;
}

int settings_clock_24_hour(void) {
  return clock_24_hour;
}

int settings_intro_hold_ms(void) {
  return intro_hold_ms;
}

void settings_set_clock_24_hour(int enabled) {
  pthread_mutex_lock(&settings_lock);
  clock_24_hour = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_tv_control(void) {
  return tv_control;
}

void settings_set_tv_control(int enabled) {
  pthread_mutex_lock(&settings_lock);
  tv_control = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_tv_remote(void) {
  return tv_remote;
}

void settings_set_tv_remote(int enabled) {
  pthread_mutex_lock(&settings_lock);
  tv_remote = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_voice_search(void) {
  return voice_search;
}

void settings_set_voice_search(int enabled) {
  pthread_mutex_lock(&settings_lock);
  voice_search = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_away_from_home(void) {
  return away_from_home;
}

void settings_set_away_from_home(int enabled) {
  pthread_mutex_lock(&settings_lock);
  away_from_home = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

struct ui_subtitle_style settings_subtitle_style(void) {
  pthread_mutex_lock(&settings_lock);
  const struct ui_subtitle_style style = subtitle_style;
  pthread_mutex_unlock(&settings_lock);
  return style;
}

void settings_set_subtitle_style(const struct ui_subtitle_style *style) {
  pthread_mutex_lock(&settings_lock);
  subtitle_style = *style;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_subtitles(void) {
  return subtitles;
}

void settings_set_subtitles(int enabled) {
  pthread_mutex_lock(&settings_lock);
  subtitles = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

struct film_choices settings_film_choices(void) {
  pthread_mutex_lock(&settings_lock);
  const struct film_choices choices = film_choices;
  pthread_mutex_unlock(&settings_lock);
  return choices;
}

void settings_set_film_choices(const struct film_choices *choices) {
  pthread_mutex_lock(&settings_lock);
  copy_language(choices->sound_language, film_choices.sound_language);
  copy_language(choices->subtitle_language, film_choices.subtitle_language);
  film_choices.sound_described = choices->sound_described != 0;
  film_choices.subtitle_hearing_impaired = choices->subtitle_hearing_impaired != 0;
  film_choices.subtitle_inside = choices->subtitle_inside != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_prefer_audio_description(void) {
  return prefer_audio_description;
}

void settings_set_prefer_audio_description(int enabled) {
  pthread_mutex_lock(&settings_lock);
  prefer_audio_description = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

enum ui_channel_filter settings_channel_filter(void) {
  return channel_filter;
}

void settings_set_channel_filter(enum ui_channel_filter filter) {
  pthread_mutex_lock(&settings_lock);
  channel_filter = valid_channel_filter((int)filter);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_favourites_only(void) {
  return favourites_only;
}

void settings_set_favourites_only(int enabled) {
  pthread_mutex_lock(&settings_lock);
  favourites_only = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_radio_favourites_only(void) {
  return radio_favourites_only;
}

void settings_set_radio_favourites_only(int enabled) {
  pthread_mutex_lock(&settings_lock);
  radio_favourites_only = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_recordings_sort(void) {
  return recordings_sort;
}

int settings_games_sort(void) {
  return games_sort;
}

void settings_set_sorts(int recordings, int games) {
  pthread_mutex_lock(&settings_lock);
  recordings_sort = valid_sort(recordings, UI_RECORDINGS_SORT_COUNT);
  games_sort = valid_sort(games, UI_GAMES_SORT_COUNT);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

struct photo_choices settings_photo_choices(void) {
  return photo_choices;
}

void settings_set_photo_choices(struct photo_choices choices) {
  pthread_mutex_lock(&settings_lock);
  photo_choices = choices;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

static int valid_sort(int value, int count) {
  return value >= 0 && value < count ? value : 0;
}

int settings_favourites_ordered(void) {
  return favourites_ordered;
}

void settings_set_favourites_ordered(int ordered) {
  pthread_mutex_lock(&settings_lock);
  favourites_ordered = ordered != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_channel_logos(void) {
  return channel_logos;
}

void settings_set_channel_logos(int enabled) {
  pthread_mutex_lock(&settings_lock);
  channel_logos = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_programme_pictures(void) {
  return programme_pictures;
}

void settings_set_programme_pictures(int enabled) {
  pthread_mutex_lock(&settings_lock);
  programme_pictures = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_auto_update(void) {
  return auto_update;
}

void settings_set_auto_update(int enabled) {
  pthread_mutex_lock(&settings_lock);
  auto_update = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

enum ui_resolution settings_resolution(void) {
  return resolution;
}

void settings_set_resolution(enum ui_resolution value) {
  pthread_mutex_lock(&settings_lock);
  resolution = valid_resolution((int)value);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

enum ui_picture_rate settings_picture_rate(void) {
  return picture_rate;
}

void settings_set_picture_rate(enum ui_picture_rate value) {
  pthread_mutex_lock(&settings_lock);
  picture_rate = value == UI_PICTURE_RATE_60 ? UI_PICTURE_RATE_60 : UI_PICTURE_RATE_50;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

enum ui_four_three settings_four_three(void) {
  return (enum ui_four_three)four_three;
}

void settings_set_four_three(enum ui_four_three value) {
  pthread_mutex_lock(&settings_lock);
  four_three = valid_four_three((int)value);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_screensaver(void) {
  return screensaver;
}

void settings_set_screensaver(int enabled) {
  pthread_mutex_lock(&settings_lock);
  screensaver = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_screensaver_minutes(void) {
  return screensaver_minutes;
}

void settings_set_screensaver_minutes(int minutes) {
  pthread_mutex_lock(&settings_lock);
  screensaver_minutes = valid_screensaver_minutes(minutes);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

enum ui_corner_goals settings_corner_goals(void) {
  return corner_goals;
}

void settings_set_corner_goals(int choice) {
  pthread_mutex_lock(&settings_lock);
  corner_goals = valid_corner_goals(choice);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

enum ui_surround_sound settings_surround_sound(void) {
  return surround_sound;
}

void settings_set_surround_sound(int choice) {
  pthread_mutex_lock(&settings_lock);
  surround_sound = valid_surround_sound(choice);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_menu_sounds(void) {
  return menu_sounds;
}

void settings_set_menu_sounds(int enabled) {
  pthread_mutex_lock(&settings_lock);
  menu_sounds = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_network_symbol_always(void) {
  return network_symbol_always;
}

void settings_set_network_symbol_always(int always) {
  pthread_mutex_lock(&settings_lock);
  network_symbol_always = always != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_radio_move(void) {
  return radio_move;
}

int settings_radio_dim(void) {
  return radio_dim;
}

int settings_radio_black(void) {
  return radio_black;
}

int settings_radio_menu(void) {
  return radio_menu;
}

int settings_kids_intro(void) {
  return kids_intro;
}

int settings_kids_intro_music(void) {
  return kids_intro_music;
}

int settings_pip_corner(void) {
  return pip_corner;
}

void settings_set_pip_corner(int corner) {
  pthread_mutex_lock(&settings_lock);
  pip_corner = ui_pip_corner_checked(corner);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

void settings_set_radio_move(int choice) {
  pthread_mutex_lock(&settings_lock);
  radio_move = ui_radio_move_checked(choice);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

void settings_set_radio_dim(int choice) {
  pthread_mutex_lock(&settings_lock);
  radio_dim = ui_radio_dim_checked(choice);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

void settings_set_radio_black(int choice) {
  pthread_mutex_lock(&settings_lock);
  radio_black = ui_radio_black_checked(choice);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

void settings_set_kids_intro(int plays, int music) {
  pthread_mutex_lock(&settings_lock);
  kids_intro = plays != 0;
  kids_intro_music = music != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

void settings_set_radio_menu(int shown) {
  pthread_mutex_lock(&settings_lock);
  radio_menu = shown != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_hide_scroll_bars(void) {
  return hide_scroll_bars;
}

void settings_set_hide_scroll_bars(int hide) {
  pthread_mutex_lock(&settings_lock);
  hide_scroll_bars = hide != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_scroll_bar_inset(void) {
  return scroll_bar_inset;
}

void settings_set_scroll_bar_inset(int design_px) {
  pthread_mutex_lock(&settings_lock);
  scroll_bar_inset = valid_scroll_bar_inset(design_px);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_games_menu(void) {
  return games_menu;
}

void settings_set_games_menu(int enabled) {
  pthread_mutex_lock(&settings_lock);
  games_menu = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_games_free_play(void) {
  return games_free_play;
}

void settings_set_games_free_play(int allowed) {
  pthread_mutex_lock(&settings_lock);
  games_free_play = allowed != 0;
  drop_free_play_choices();
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_game_fill(void) {
  return game_fill;
}

void settings_set_game_fill(int enabled) {
  pthread_mutex_lock(&settings_lock);
  game_fill = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_game_backdrop(void) {
  return game_backdrop;
}

void settings_set_game_backdrop(int enabled) {
  pthread_mutex_lock(&settings_lock);
  game_backdrop = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

struct ui_game_choices settings_game_choices(int game) {
  return game_choices[known_game(game) ? game : 0];
}

void settings_set_game_choices(int game, const struct ui_game_choices *choices) {
  if (!known_game(game)) return;
  pthread_mutex_lock(&settings_lock);
  const enum game_difficulty difficulty = valid_difficulty((int)choices->difficulty);
  game_choices[game] = (struct ui_game_choices){offered_difficulty(game, difficulty),
    choices->simple != 0, valid_voice((int)choices->voice), choices->music != 0};
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

void settings_set_playing_game(int game) {
  if (known_game(game)) playing_game = game;
}

int settings_game_simple(void) {
  return game_choices[playing_game].simple;
}

int settings_game_cues(void) {
  return game_choices[playing_game].voice != UI_GAME_VOICE_OFF;
}

int settings_announcer_american(void) {
  return game_choices[playing_game].voice == UI_GAME_VOICE_AMERICAN;
}

enum game_difficulty settings_game_difficulty(void) {
  return game_choices[playing_game].difficulty;
}

int settings_game_tips_seen(void) {
  return game_tips_seen;
}

void settings_set_game_tips_seen(int seen) {
  pthread_mutex_lock(&settings_lock);
  game_tips_seen = seen;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_ad_break_detection(void) {
  return ad_break_detection;
}

void settings_set_ad_break_detection(int enabled) {
  pthread_mutex_lock(&settings_lock);
  ad_break_detection = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_skip_ad_breaks(void) {
  return skip_ad_breaks;
}

void settings_set_skip_ad_breaks(int enabled) {
  pthread_mutex_lock(&settings_lock);
  skip_ad_breaks = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_follow_tv(void) {
  return follow_tv;
}

void settings_set_follow_tv(int enabled) {
  pthread_mutex_lock(&settings_lock);
  follow_tv = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_standby_after_minutes(void) {
  return standby_after_minutes;
}

void settings_set_standby_after_minutes(int minutes) {
  pthread_mutex_lock(&settings_lock);
  standby_after_minutes = no_use_choice(minutes);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_start_early(void) {
  return start_early;
}

void settings_set_start_early(int minutes) {
  pthread_mutex_lock(&settings_lock);
  start_early = recording_rules_padding(minutes, start_early);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_finish_late(void) {
  return finish_late;
}

void settings_set_finish_late(int minutes) {
  pthread_mutex_lock(&settings_lock);
  finish_late = recording_rules_padding(minutes, finish_late);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_follow_late_programmes(void) {
  return follow_late_programmes;
}

void settings_set_follow_late_programmes(int enabled) {
  pthread_mutex_lock(&settings_lock);
  follow_late_programmes = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_keep_episodes(void) {
  return keep_episodes;
}

void settings_set_keep_episodes(int keep) {
  pthread_mutex_lock(&settings_lock);
  keep_episodes = recording_rules_keep(keep, keep_episodes);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_live_pause_hours(void) {
  return live_pause_hours;
}

void settings_set_live_pause_hours(int hours) {
  pthread_mutex_lock(&settings_lock);
  live_pause_hours = timeshift_hours_choice(hours);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_skip_back_seconds(void) {
  return skip_back_seconds;
}

void settings_set_skip_back_seconds(int seconds) {
  pthread_mutex_lock(&settings_lock);
  skip_back_seconds = ui_skip_choice(seconds, skip_back_seconds);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_skip_forward_seconds(void) {
  return skip_forward_seconds;
}

void settings_set_skip_forward_seconds(int seconds) {
  pthread_mutex_lock(&settings_lock);
  skip_forward_seconds = ui_skip_choice(seconds, skip_forward_seconds);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_make_room(void) {
  return make_room;
}

void settings_set_make_room(int enabled) {
  pthread_mutex_lock(&settings_lock);
  make_room = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_keep_deleted(void) {
  return keep_deleted;
}

void settings_set_keep_deleted(int keep) {
  pthread_mutex_lock(&settings_lock);
  keep_deleted = keep != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_share_tuners(void) {
  return share_tuners;
}

void settings_set_share_tuners(int enabled) {
  pthread_mutex_lock(&settings_lock);
  share_tuners = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_share_tuner_count(void) {
  return share_tuner_count;
}

void settings_set_share_tuner_count(int count) {
  pthread_mutex_lock(&settings_lock);
  share_tuner_count = tuner_sharing_count(count);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_auto_delete_watched(void) {
  return auto_delete_watched;
}

void settings_set_auto_delete_watched(int enabled) {
  pthread_mutex_lock(&settings_lock);
  auto_delete_watched = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_play_next_episode(void) {
  return play_next_episode;
}

void settings_set_play_next_episode(int enabled) {
  pthread_mutex_lock(&settings_lock);
  play_next_episode = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_watch_channels(void) {
  return watch_channels;
}

void settings_set_watch_channels(int channels) {
  pthread_mutex_lock(&settings_lock);
  watch_channels = valid_watch_channels(channels);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

enum ui_menu_title settings_menu_title(void) {
  return menu_title;
}

const char *settings_menu_title_name(void) {
  return menu_title_name;
}

void settings_copy_menu_title_name(char *out, size_t size) {
  pthread_mutex_lock(&settings_lock);
  snprintf(out, size, "%s", menu_title_name);
  pthread_mutex_unlock(&settings_lock);
}

void settings_set_menu_title(int choice, const char *name) {
  pthread_mutex_lock(&settings_lock);
  if (name) copy_title_name(name);
  menu_title = valid_menu_title(choice);
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

int settings_menu_title_fade(void) {
  return menu_title_fade;
}

void settings_set_menu_title_fade(int enabled) {
  pthread_mutex_lock(&settings_lock);
  menu_title_fade = enabled != 0;
  write_file();
  pthread_mutex_unlock(&settings_lock);
}

static void write_file(void) {
  if (settings_path) durable_save_later(settings_path, fill_settings, 0);
}

static void fill_settings(FILE *file) {
  pthread_mutex_lock(&settings_lock);
  fprintf(file, "%s=%d\n", CLOCK_KEY, clock_24_hour ? 24 : 12);
  fprintf(file, "%s=%d\n", INTRO_HOLD_KEY, intro_hold_ms);
  fprintf(file, "%s=%d\n", SUBTITLES_KEY, subtitles);
  fprintf(file, "%s=%d\n", SUBTITLE_SIZE_KEY, subtitle_style.size);
  fprintf(file, "%s=%d\n", SUBTITLE_COLOUR_KEY, subtitle_style.colour);
  fprintf(file, "%s=%d\n", SUBTITLE_BACKGROUND_KEY, subtitle_style.background);
  fprintf(file, "%s=%s\n", FILM_SOUND_LANGUAGE_KEY, film_choices.sound_language);
  fprintf(file, "%s=%d\n", FILM_SOUND_DESCRIBED_KEY, film_choices.sound_described);
  fprintf(file, "%s=%s\n", FILM_SUBTITLE_LANGUAGE_KEY, film_choices.subtitle_language);
  fprintf(file, "%s=%d\n", FILM_SUBTITLE_HEARING_KEY, film_choices.subtitle_hearing_impaired);
  fprintf(file, "%s=%d\n", FILM_SUBTITLE_INSIDE_KEY, film_choices.subtitle_inside);
  fprintf(file, "%s=%d\n", AUDIO_DESCRIPTION_KEY, prefer_audio_description);
  fprintf(file, "%s=%d\n", TV_CONTROL_KEY, tv_control);
  fprintf(file, "%s=%d\n", TV_REMOTE_KEY, tv_remote);
  fprintf(file, "%s=%d\n", VOICE_SEARCH_KEY, voice_search);
  fprintf(file, "%s=%d\n", AWAY_FROM_HOME_KEY, away_from_home);
  fprintf(file, "%s=%d\n", CHANNEL_FILTER_KEY, (int)channel_filter);
  fprintf(file, "%s=%d\n", FAVOURITES_ONLY_KEY, favourites_only);
  fprintf(file, "%s=%d\n", RADIO_FAVOURITES_ONLY_KEY, radio_favourites_only);
  fprintf(file, "%s=%d\n", RECORDINGS_SORT_KEY, recordings_sort);
  fprintf(file, "%s=%d\n", GAMES_SORT_KEY, games_sort);
  fprintf(file, "%s=%d\n", PHOTO_SECONDS_KEY, photo_choices.seconds);
  fprintf(file, "%s=%d\n", PHOTO_ORDER_KEY, photo_choices.order);
  fprintf(file, "%s=%d\n", PHOTO_REPEAT_KEY, photo_choices.repeats);
  fprintf(file, "%s=%d\n", FAVOURITES_ORDERED_KEY, favourites_ordered);
  fprintf(file, "%s=%d\n", CHANNEL_LOGOS_KEY, channel_logos);
  fprintf(file, "%s=%d\n", PROGRAMME_PICTURES_KEY, programme_pictures);
  fprintf(file, "%s=%d\n", AUTO_UPDATE_KEY, auto_update);
  fprintf(file, "%s=%d\n", SCREENSAVER_KEY, screensaver);
  fprintf(file, "%s=%d\n", SCREENSAVER_MINUTES_KEY, screensaver_minutes);
  fprintf(file, "%s=%d\n", CORNER_GOALS_KEY, (int)corner_goals);
  fprintf(file, "%s=%d\n", SURROUND_SOUND_KEY, (int)surround_sound);
  fprintf(file, "%s=%d\n", GAMES_MENU_KEY, games_menu);
  fprintf(file, "%s=%d\n", GAMES_FREE_PLAY_KEY, games_free_play);
  fprintf(file, "%s=%d\n", GAME_FILL_KEY, game_fill);
  fprintf(file, "%s=%d\n", GAME_BACKDROP_KEY, game_backdrop);
  fill_game_choices(file);
  fprintf(file, "%s=%d\n", GAME_TIPS_SEEN_KEY, game_tips_seen);
  fprintf(file, "%s=%d\n", MENU_SOUNDS_KEY, menu_sounds);
  fprintf(file, "%s=%d\n", NETWORK_SYMBOL_ALWAYS_KEY, network_symbol_always);
  fprintf(file, "%s=%d\n", HIDE_SCROLL_BARS_KEY, hide_scroll_bars);
  fprintf(file, "%s=%d\n", RADIO_MOVE_KEY, (int)radio_move);
  fprintf(file, "%s=%d\n", PIP_CORNER_KEY, pip_corner);
  fprintf(file, "%s=%d\n", RADIO_DIM_KEY, (int)radio_dim);
  fprintf(file, "%s=%d\n", RADIO_BLACK_KEY, (int)radio_black);
  fprintf(file, "%s=%d\n", RADIO_MENU_KEY, radio_menu);
  fprintf(file, "%s=%d\n", KIDS_INTRO_KEY, kids_intro);
  fprintf(file, "%s=%d\n", KIDS_INTRO_MUSIC_KEY, kids_intro_music);
  fprintf(file, "%s=%d\n", SCROLL_BAR_INSET_KEY, scroll_bar_inset);
  fprintf(file, "%s=%d\n", AD_BREAK_DETECTION_KEY, ad_break_detection);
  fprintf(file, "%s=%d\n", SKIP_AD_BREAKS_KEY, skip_ad_breaks);
  fprintf(file, "%s=%d\n", FOLLOW_TV_KEY, follow_tv);
  fprintf(file, "%s=%d\n", STANDBY_AFTER_KEY, standby_after_minutes);
  fprintf(file, "%s=%d\n", START_EARLY_KEY, start_early);
  fprintf(file, "%s=%d\n", FINISH_LATE_KEY, finish_late);
  fprintf(file, "%s=%d\n", KEEP_EPISODES_KEY, keep_episodes);
  fprintf(file, "%s=%d\n", FOLLOW_LATE_PROGRAMMES_KEY, follow_late_programmes);
  fprintf(file, "%s=%d\n", LIVE_PAUSE_HOURS_KEY, live_pause_hours);
  fprintf(file, "%s=%d\n", SKIP_BACK_SECONDS_KEY, skip_back_seconds);
  fprintf(file, "%s=%d\n", SKIP_FORWARD_SECONDS_KEY, skip_forward_seconds);
  fprintf(file, "%s=%d\n", MAKE_ROOM_KEY, make_room);
  fprintf(file, "%s=%d\n", KEEP_DELETED_KEY, keep_deleted);
  fprintf(file, "%s=%d\n", SHARE_TUNERS_KEY, share_tuners);
  fprintf(file, "%s=%d\n", SHARE_TUNER_COUNT_KEY, share_tuner_count);
  fprintf(file, "%s=%d\n", AUTO_DELETE_WATCHED_KEY, auto_delete_watched);
  fprintf(file, "%s=%d\n", PLAY_NEXT_EPISODE_KEY, play_next_episode);
  fprintf(file, "%s=%d\n", WATCH_CHANNELS_KEY, watch_channels);
  if (resolution != UI_RESOLUTION_COUNT) fprintf(file, "%s=%d\n", RESOLUTION_KEY, (int)resolution);
  if (picture_rate != UI_PICTURE_RATE_COUNT) {
    fprintf(file, "%s=%d\n", PICTURE_RATE_KEY, picture_rate == UI_PICTURE_RATE_60 ? 60 : 50);
  }
  fprintf(file, "%s=%d\n", FOUR_THREE_KEY, four_three);
  fprintf(file, "%s=%d\n", MENU_TITLE_KEY, (int)menu_title);
  fprintf(file, "%s=%d\n", MENU_TITLE_FADE_KEY, menu_title_fade);
  fprintf(file, "%s=%s\n", MENU_TITLE_NAME_KEY, menu_title_name);
  pthread_mutex_unlock(&settings_lock);
}

static int valid_watch_channels(int value) {
  return value >= 0 && value < RECORDING_CHANNELS_COUNT ? value : RECORDING_CHANNELS_BOTH;
}

static enum ui_channel_filter valid_channel_filter(int value) {
  const int known = value >= UI_CHANNEL_FILTER_ALL && value < UI_CHANNEL_FILTER_COUNT;
  return known ? (enum ui_channel_filter)value : UI_CHANNEL_FILTER_ALL;
}

static enum ui_resolution valid_resolution(int value) {
  const int known = value >= UI_RESOLUTION_AUTOMATIC && value < UI_RESOLUTION_COUNT;
  return known ? (enum ui_resolution)value : UI_RESOLUTION_AUTOMATIC;
}

static enum ui_picture_rate valid_picture_rate(int value) {
  if (value == 60) return UI_PICTURE_RATE_60;
  return value == 50 ? UI_PICTURE_RATE_50 : UI_PICTURE_RATE_COUNT;
}

static enum ui_four_three valid_four_three(int value) {
  const int known = value >= UI_FOUR_THREE_BARS && value < UI_FOUR_THREE_COUNT;
  return known ? (enum ui_four_three)value : UI_FOUR_THREE_BARS;
}

static int valid_screensaver_minutes(int value) {
  const int known = value > 0 && value <= LONGEST_SCREENSAVER_MINUTES;
  return known ? value : DEFAULT_SCREENSAVER_MINUTES;
}

static int valid_scroll_bar_inset(int value) {
  static const int choices[] = UI_SCROLL_BAR_INSET_CHOICES;
  for (size_t i = 0; i < sizeof choices / sizeof choices[0]; i++) {
    if (choices[i] == value) return value;
  }
  return UI_SCROLL_BAR_INSET_DEFAULT;
}

static enum ui_corner_goals valid_corner_goals(int value) {
  const int known = value >= UI_CORNER_GOALS_OFF && value < UI_CORNER_GOALS_COUNT;
  return known ? (enum ui_corner_goals)value : UI_CORNER_GOALS_SOMETIMES;
}

static enum game_difficulty valid_difficulty(int value) {
  const int known = value >= GAME_DIFFICULTY_EASY && value < GAME_DIFFICULTY_COUNT;
  return known ? (enum game_difficulty)value : GAME_DIFFICULTY_NORMAL;
}

static enum game_difficulty offered_difficulty(int game, enum game_difficulty difficulty) {
  const int offered = games_free_play && game != UI_GOLF_GAME;
  const int dropped = difficulty == GAME_DIFFICULTY_FREE_PLAY && !offered;
  return dropped ? GAME_DIFFICULTY_EASY : difficulty;
}

static void drop_free_play_choices(void) {
  for (int game = 0; game < UI_BUILT_IN_GAMES; game++) {
    game_choices[game].difficulty = offered_difficulty(game, game_choices[game].difficulty);
  }
}

static enum ui_game_voice valid_voice(int value) {
  const int known = value >= UI_GAME_VOICE_AUSTRALIAN && value < UI_GAME_VOICE_COUNT;
  return known ? (enum ui_game_voice)value : UI_GAME_VOICE_AUSTRALIAN;
}

static int known_game(int game) {
  return game >= 0 && game < UI_BUILT_IN_GAMES;
}

static void load_game_choice(const char *key, int value) {
  int game;
  char field[32];
  if (sscanf(key, "game_%d_%31s", &game, field) != 2 || !known_game(game)) return;
  struct ui_game_choices *choices = &game_choices[game];
  if (!strcmp(field, "difficulty")) choices->difficulty = valid_difficulty(value);
  if (!strcmp(field, "graphics")) choices->simple = value != 0;
  if (!strcmp(field, "voice")) choices->voice = valid_voice(value);
  if (!strcmp(field, "music")) choices->music = value != 0;
}

static void fill_game_choices(FILE *file) {
  for (int game = 0; game < UI_BUILT_IN_GAMES; game++) {
    const struct ui_game_choices *choices = &game_choices[game];
    fprintf(file, GAME_CHOICE_KEY "=%d\n", game, "difficulty", (int)choices->difficulty);
    fprintf(file, GAME_CHOICE_KEY "=%d\n", game, "graphics", choices->simple);
    fprintf(file, GAME_CHOICE_KEY "=%d\n", game, "voice", (int)choices->voice);
    fprintf(file, GAME_CHOICE_KEY "=%d\n", game, "music", choices->music);
  }
}

static enum ui_surround_sound valid_surround_sound(int value) {
  return value == UI_SURROUND_STEREO_ONLY ? UI_SURROUND_STEREO_ONLY : UI_SURROUND_AUTOMATIC;
}

static enum ui_menu_title valid_menu_title(int value) {
  const int known = value >= UI_MENU_TITLE_FREETVBOX && value < UI_MENU_TITLE_COUNT;
  return known ? (enum ui_menu_title)value : UI_MENU_TITLE_FREETVBOX;
}

static void copy_title_name(const char *text) {
  ui_title_text_clean(text, menu_title_name, sizeof menu_title_name, UI_MENU_TITLE_NAME_LIMIT);
}

static void copy_language(const char *text, char out[FILM_LANGUAGE_BYTES]) {
  size_t used = 0;
  while (used + 1 < FILM_LANGUAGE_BYTES && (isalnum((unsigned char)text[used]) ||
    text[used] == '-')) {
    out[used] = text[used];
    used++;
  }
  out[used] = 0;
}
