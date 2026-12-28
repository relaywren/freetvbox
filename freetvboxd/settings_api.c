#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cjson/cJSON.h"
#include "no_use.h"
#include "recording_rules.h"
#include "remote_buttons.h"
#include "settings_api.h"
#include "timeshift_rules.h"
#include "tuner_sharing.h"
#include "ui.h"
#include "ui_playback_rules.h"

#define CHOICE_LIMIT 16
#define CHANNEL_PREFIX "channel:"

enum field_kind { FIELD_SWITCH, FIELD_CHOICE, FIELD_NAMED, FIELD_TEXT, FIELD_NUMBER, FIELD_BUTTON };

struct field {
  const char *name;
  enum field_kind kind;
  int writable;
  const char *const *names;
  int name_count;
};

static const char *const menu_titles[] = {"freetvbox", "greeting", "custom"};
static const char *const channel_filters[] = {"all", "hd", "sd"};
static const char *const watch_channels[] = {"both", "hd", "sd"};
static const char *const corner_goals[] = {"off", "rarely", "sometimes", "often"};
static const char *const subtitle_sizes[] = {"standard", "large"};
static const char *const subtitle_colours[] = {"white", "yellow"};
static const char *const subtitle_backgrounds[] = {
  "box", "rounded_see_through", "outline", "see_through", "rounded_box",
};
static const char *const resolutions[] = {"automatic", "1080p", "1080i", "720p"};
static const char *const four_three_choices[] = {"bars", "fill", "stretch"};
static const char *const surround_sounds[] = {"automatic", "stereo_only"};
static const char *const radio_moves[] = {"every_minute", "every_5_minutes", "every_15_minutes"};
static const char *const radio_dims[] = {"2_minutes", "5_minutes", "10_minutes", "never"};
static const char *const radio_blacks[] = {
  "10_seconds", "15_minutes", "30_minutes", "60_minutes", "never",
};
static const char *const button_places[] = {
  "nothing", "live_tv", "guide", "recordings", "radio", "games", "search",
};
static const char *const tv_only_names[] = {"wifi", "ip_address", "bluetooth", "remote_learning"};
static const int clock_values[] = {12, 24};
static const int screensaver_values[] = UI_SCREENSAVER_MINUTE_CHOICES;
static const int standby_values[] = NO_USE_CHOICES;
static const int live_pause_values[] = TIMESHIFT_HOUR_CHOICES;
static const int shared_tuner_values[] = TUNER_SHARING_CHOICES;
static const int skip_values[] = UI_SKIP_CHOICES;
static const int scroll_bar_inset_values[] = UI_SCROLL_BAR_INSET_CHOICES;

#define NAMED(list) list, (int)(sizeof list / sizeof list[0])
#define CHOICES(list) {list, (int)(sizeof list / sizeof list[0])}

struct choice_list {
  const int *values;
  int count;
};

static const struct choice_list clock_choices = CHOICES(clock_values);
static const struct choice_list screensaver_choices = CHOICES(screensaver_values);
static const struct choice_list standby_choices = CHOICES(standby_values);
static const struct choice_list live_pause_choices = CHOICES(live_pause_values);
static const struct choice_list shared_tuner_choices = CHOICES(shared_tuner_values);
static const struct choice_list skip_choices = CHOICES(skip_values);
static const struct choice_list scroll_bar_inset_choices = CHOICES(scroll_bar_inset_values);

static const struct field fields[SETTING_COUNT] = {
  [SETTING_CLOCK] = {"clock", FIELD_CHOICE, 1, NULL, 0},
  [SETTING_MENU_TITLE] = {"menu_title", FIELD_NAMED, 1, NAMED(menu_titles)},
  [SETTING_MENU_TITLE_NAME] = {"menu_title_name", FIELD_TEXT, 1, NULL, 0},
  [SETTING_MENU_TITLE_FADE] = {"menu_title_fade", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_CHANNEL_FILTER] = {"channel_filter", FIELD_NAMED, 1, NAMED(channel_filters)},
  [SETTING_FAVOURITES_ONLY] = {"favourites_only", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_RADIO_FAVOURITES_ONLY] = {"favourites_only_radio", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_CHANNEL_LOGOS] = {"channel_logos", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_PROGRAMME_PICTURES] = {"programme_pictures", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_START_EARLY] = {"record_start_early", FIELD_CHOICE, 1, NULL, 0},
  [SETTING_FINISH_LATE] = {"record_finish_late", FIELD_CHOICE, 1, NULL, 0},
  [SETTING_FOLLOW_LATE_PROGRAMMES] = {"follow_late_programmes", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_KEEP_EPISODES] = {"keep_episodes", FIELD_CHOICE, 1, NULL, 0},
  [SETTING_LIVE_PAUSE_HOURS] = {"live_pause_hours", FIELD_CHOICE, 1, NULL, 0},
  [SETTING_SKIP_BACK_SECONDS] = {"skip_back_seconds", FIELD_CHOICE, 1, NULL, 0},
  [SETTING_SKIP_FORWARD_SECONDS] = {"skip_forward_seconds", FIELD_CHOICE, 1, NULL, 0},
  [SETTING_MAKE_ROOM] = {"make_room_for_recordings", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_AUTO_DELETE_WATCHED] = {"auto_delete_watched", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_KEEP_DELETED] = {"keep_deleted_recordings", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_SHARE_TUNERS] = {"share_tuners", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_SHARE_TUNER_COUNT] = {"share_tuner_count", FIELD_CHOICE, 1, NULL, 0},
  [SETTING_WATCH_CHANNELS] = {"watch_channels", FIELD_NAMED, 1, NAMED(watch_channels)},
  [SETTING_AD_BREAK_DETECTION] = {"ad_break_detection", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_SKIP_AD_BREAKS] = {"skip_ad_breaks", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_PLAY_NEXT_EPISODE] = {"play_next_episode", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_SCREENSAVER] = {"screensaver", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_SCREENSAVER_MINUTES] = {"screensaver_minutes", FIELD_CHOICE, 1, NULL, 0},
  [SETTING_CORNER_GOALS] = {"screensaver_corner_goals", FIELD_NAMED, 1, NAMED(corner_goals)},
  [SETTING_MENU_SOUNDS] = {"menu_sounds", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_NETWORK_SYMBOL_ALWAYS] = {"network_symbol_always", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_SURROUND_SOUND] = {"surround_sound", FIELD_NAMED, 1, NAMED(surround_sounds)},
  [SETTING_FOUR_THREE] = {"four_three", FIELD_NAMED, 1, NAMED(four_three_choices)},
  [SETTING_HIDE_SCROLL_BARS] = {"hide_scroll_bars", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_RADIO_MOVE] = {"radio_move", FIELD_NAMED, 1, NAMED(radio_moves)},
  [SETTING_RADIO_DIM] = {"radio_dim", FIELD_NAMED, 1, NAMED(radio_dims)},
  [SETTING_RADIO_BLACK] = {"radio_black", FIELD_NAMED, 1, NAMED(radio_blacks)},
  [SETTING_RADIO_MENU] = {"radio_menu", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_KIDS_INTRO] = {"kids_intro", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_KIDS_INTRO_MUSIC] = {"kids_intro_music", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_SCROLL_BAR_INSET] = {"scroll_bar_inset", FIELD_CHOICE, 1, NULL, 0},
  [SETTING_GAMES_MENU] = {"games_menu", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_GAMES_FREE_PLAY] = {"games_free_play", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_GAME_FILL] = {"game_fill_screen", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_GAME_BACKDROP] = {"game_background_effects", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_STANDBY_AFTER] = {"standby_after_minutes", FIELD_CHOICE, 1, NULL, 0},
  [SETTING_FOLLOW_TV] = {"follow_tv_standby", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_TV_CONTROL] = {"tv_control", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_TV_REMOTE] = {"tv_remote", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_VOICE_SEARCH] = {"voice_search", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_NETFLIX_BUTTON] = {"netflix_button", FIELD_BUTTON, 1, NAMED(button_places)},
  [SETTING_APPS_BUTTON] = {"apps_button", FIELD_BUTTON, 1, NAMED(button_places)},
  [SETTING_EXTRA_BUTTON_1] = {"extra_button_1", FIELD_BUTTON, 1, NAMED(button_places)},
  [SETTING_EXTRA_BUTTON_2] = {"extra_button_2", FIELD_BUTTON, 1, NAMED(button_places)},
  [SETTING_EXTRA_BUTTON_3] = {"extra_button_3", FIELD_BUTTON, 1, NAMED(button_places)},
  [SETTING_EXTRA_BUTTON_4] = {"extra_button_4", FIELD_BUTTON, 1, NAMED(button_places)},
  [SETTING_EXTRA_BUTTON_5] = {"extra_button_5", FIELD_BUTTON, 1, NAMED(button_places)},
  [SETTING_EXTRA_BUTTON_6] = {"extra_button_6", FIELD_BUTTON, 1, NAMED(button_places)},
  [SETTING_EXTRA_BUTTON_7] = {"extra_button_7", FIELD_BUTTON, 1, NAMED(button_places)},
  [SETTING_EXTRA_BUTTON_8] = {"extra_button_8", FIELD_BUTTON, 1, NAMED(button_places)},
  [SETTING_AUTO_UPDATE] = {"auto_update", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_SUBTITLES] = {"subtitles", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_AUDIO_DESCRIPTION] = {"prefer_audio_description", FIELD_SWITCH, 1, NULL, 0},
  [SETTING_SUBTITLE_SIZE] = {"subtitle_size", FIELD_NAMED, 1, NAMED(subtitle_sizes)},
  [SETTING_SUBTITLE_COLOUR] = {"subtitle_colour", FIELD_NAMED, 1, NAMED(subtitle_colours)},
  [SETTING_SUBTITLE_BACKGROUND] = {
    "subtitle_background", FIELD_NAMED, 1, NAMED(subtitle_backgrounds),
  },
  [SETTING_DEVELOPER_ACCESS] = {"developer_access", FIELD_SWITCH, 0, NULL, 0},
  [SETTING_AGENT_ACCESS] = {"agent_access", FIELD_SWITCH, 0, NULL, 0},
  [SETTING_AGENT_DELETE] = {"agent_delete", FIELD_SWITCH, 0, NULL, 0},
  [SETTING_AWAY_FROM_HOME] = {"away_from_home", FIELD_SWITCH, 0, NULL, 0},
  [SETTING_DLNA_SHARING] = {"dlna_sharing", FIELD_SWITCH, 0, NULL, 0},
  [SETTING_APP_LOGIN] = {"app_login", FIELD_SWITCH, 0, NULL, 0},
  [SETTING_RESOLUTION] = {"resolution", FIELD_NAMED, 0, NAMED(resolutions)},
  [SETTING_PICTURE_RATE] = {"picture_rate", FIELD_NUMBER, 0, NULL, 0},
  [SETTING_INTRO_HOLD_MS] = {"intro_hold_ms", FIELD_NUMBER, 0, NULL, 0},
  [SETTING_RECORDINGS_SORT] = {"recordings_sort", FIELD_NUMBER, 0, NULL, 0},
  [SETTING_GAMES_SORT] = {"games_sort", FIELD_NUMBER, 0, NULL, 0},
  [SETTING_FAVOURITES_ORDERED] = {"favourites_ordered", FIELD_SWITCH, 0, NULL, 0},
};

static enum settings_patch_answer read_item(const cJSON *item, struct settings_patch *patch,
  char *problem, size_t size);
static int field_named(const char *name);
static int tv_only_name(const char *name);
static int read_value(enum settings_field field, const cJSON *item, struct settings_patch *patch);
static int read_choice(enum settings_field field, const cJSON *item, int *out);
static int read_named(const struct field *field, const cJSON *item, int *out);
static int read_text(const cJSON *item, char *out, size_t size);
static int read_button(const struct field *field, const cJSON *item,
  struct ui_button_choice *out);
static int button_of(enum settings_field field);
static int extra_button_field(enum settings_field field);
static cJSON *button_json(const struct ui_button_choice *choice);
static int choices_of(enum settings_field field, int *out);
static int recording_choices(enum recording_rule_kind kind, int *out);
static int copy_choices(const struct choice_list list, int *out);
static void describe_choices(enum settings_field field, char *out, size_t size);
static void describe_names(const struct field *field, char *out, size_t size);
static void explain(enum settings_field field, char *out, size_t size);
static cJSON *value_json(enum settings_field field, const struct settings_values *values);

enum settings_patch_answer settings_patch_read(const char *body, struct settings_patch *patch,
  char *problem, size_t size) {
  memset(patch, 0, sizeof *patch);
  cJSON *json = body ? cJSON_Parse(body) : NULL;
  if (!cJSON_IsObject(json) || !json->child) {
    cJSON_Delete(json);
    snprintf(problem, size, "Send a JSON object with at least one setting");
    return SETTINGS_PATCH_BAD;
  }
  enum settings_patch_answer answer = SETTINGS_PATCH_OK;
  for (const cJSON *item = json->child; item && answer == SETTINGS_PATCH_OK; item = item->next) {
    answer = read_item(item, patch, problem, size);
  }
  cJSON_Delete(json);
  return answer;
}

char *settings_api_json(const struct settings_values *values) {
  cJSON *json = cJSON_CreateObject();
  cJSON *read_only = cJSON_CreateArray();
  for (int field = 0; field < SETTING_COUNT; field++) {
    if (extra_button_field(field) && !values->button_available[button_of(field)]) continue;
    cJSON_AddItemToObject(json, fields[field].name, value_json(field, values));
    if (!fields[field].writable) cJSON_AddItemToArray(read_only,
      cJSON_CreateString(fields[field].name));
  }
  cJSON_AddItemToObject(json, "read_only", read_only);
  char *text = cJSON_PrintUnformatted(json);
  cJSON_Delete(json);
  return text;
}

static enum settings_patch_answer read_item(const cJSON *item, struct settings_patch *patch,
  char *problem, size_t size) {
  const int field = field_named(item->string);
  const int locked = field >= 0 ? !fields[field].writable : tv_only_name(item->string);
  if (locked) {
    snprintf(problem, size, "%s can only be changed on the TV", item->string);
    return SETTINGS_PATCH_TV_ONLY;
  }
  if (field < 0) {
    snprintf(problem, size, "Unknown setting %s", item->string);
    return SETTINGS_PATCH_BAD;
  }
  if (extra_button_field(field) && !remote_button_available(button_of(field))) {
    snprintf(problem, size, "%s is not set up. Add the button on the TV first", item->string);
    return SETTINGS_PATCH_BAD;
  }
  if (read_value(field, item, patch)) return SETTINGS_PATCH_OK;
  explain(field, problem, size);
  return SETTINGS_PATCH_BAD;
}

static int field_named(const char *name) {
  for (int field = 0; field < SETTING_COUNT; field++) {
    if (!strcmp(fields[field].name, name)) return field;
  }
  return -1;
}

static int tv_only_name(const char *name) {
  for (size_t i = 0; i < sizeof tv_only_names / sizeof tv_only_names[0]; i++) {
    if (!strcmp(tv_only_names[i], name)) return 1;
  }
  return 0;
}

static int read_value(enum settings_field field, const cJSON *item, struct settings_patch *patch) {
  int *value = &patch->chosen.values[field];
  const struct field *shape = &fields[field];
  int valid = 0;
  if (shape->kind == FIELD_SWITCH && cJSON_IsBool(item)) {
    *value = cJSON_IsTrue(item);
    valid = 1;
  }
  if (shape->kind == FIELD_CHOICE) valid = read_choice(field, item, value);
  if (shape->kind == FIELD_NAMED) valid = read_named(shape, item, value);
  if (shape->kind == FIELD_TEXT) {
    valid = read_text(item, patch->chosen.menu_title_name, sizeof patch->chosen.menu_title_name);
  }
  if (shape->kind == FIELD_BUTTON) {
    valid = read_button(shape, item, &patch->chosen.buttons[button_of(field)]);
  }
  patch->present[field] = valid;
  return valid;
}

static int read_choice(enum settings_field field, const cJSON *item, int *out) {
  if (!cJSON_IsNumber(item) || item->valuedouble != (double)item->valueint) return 0;
  int choices[CHOICE_LIMIT];
  const int count = choices_of(field, choices);
  for (int i = 0; i < count; i++) {
    if (choices[i] != item->valueint) continue;
    *out = item->valueint;
    return 1;
  }
  return 0;
}

static int read_named(const struct field *field, const cJSON *item, int *out) {
  if (!cJSON_IsString(item)) return 0;
  for (int i = 0; i < field->name_count; i++) {
    if (strcmp(field->names[i], item->valuestring)) continue;
    *out = i;
    return 1;
  }
  return 0;
}

static int read_text(const cJSON *item, char *out, size_t size) {
  if (!cJSON_IsString(item)) return 0;
  if (ui_utf8_characters(item->valuestring) > UI_MENU_TITLE_NAME_LIMIT) return 0;
  ui_title_text_clean(item->valuestring, out, size, UI_MENU_TITLE_NAME_LIMIT);
  return 1;
}

static int read_button(const struct field *field, const cJSON *item,
  struct ui_button_choice *out) {
  *out = (struct ui_button_choice){.place = UI_BUTTON_CHANNEL};
  int place = 0;
  if (read_named(field, item, &place)) {
    out->place = (enum ui_button_place)place;
    return 1;
  }
  const size_t prefix = strlen(CHANNEL_PREFIX);
  if (!cJSON_IsString(item) || strncmp(item->valuestring, CHANNEL_PREFIX, prefix)) return 0;
  const char *uuid = item->valuestring + prefix;
  if (strlen(uuid) >= sizeof out->channel) return 0;
  snprintf(out->channel, sizeof out->channel, "%s", uuid);
  return remote_button_choice_valid(out);
}

static int button_of(enum settings_field field) {
  if (extra_button_field(field)) return UI_BUTTON_EXTRA + (int)(field - SETTING_EXTRA_BUTTON_1);
  return field == SETTING_APPS_BUTTON ? UI_BUTTON_APPS : UI_BUTTON_NETFLIX;
}

static int extra_button_field(enum settings_field field) {
  return field >= SETTING_EXTRA_BUTTON_1 && field <= SETTING_EXTRA_BUTTON_8;
}

static int choices_of(enum settings_field field, int *out) {
  if (field == SETTING_START_EARLY) return recording_choices(RECORDING_RULE_START_EARLY, out);
  if (field == SETTING_FINISH_LATE) return recording_choices(RECORDING_RULE_FINISH_LATE, out);
  if (field == SETTING_KEEP_EPISODES) return recording_choices(RECORDING_RULE_KEEP, out);
  if (field == SETTING_SCREENSAVER_MINUTES) return copy_choices(screensaver_choices, out);
  if (field == SETTING_STANDBY_AFTER) return copy_choices(standby_choices, out);
  if (field == SETTING_LIVE_PAUSE_HOURS) return copy_choices(live_pause_choices, out);
  if (field == SETTING_SHARE_TUNER_COUNT) return copy_choices(shared_tuner_choices, out);
  const int skip = field == SETTING_SKIP_BACK_SECONDS || field == SETTING_SKIP_FORWARD_SECONDS;
  if (skip) return copy_choices(skip_choices, out);
  if (field == SETTING_SCROLL_BAR_INSET) return copy_choices(scroll_bar_inset_choices, out);
  return copy_choices(clock_choices, out);
}

static int recording_choices(enum recording_rule_kind kind, int *out) {
  const int count = recording_rules_choice_count(kind);
  const int kept = count < CHOICE_LIMIT ? count : CHOICE_LIMIT;
  for (int i = 0; i < kept; i++) out[i] = recording_rules_choice(kind, i);
  return kept;
}

static int copy_choices(const struct choice_list list, int *out) {
  for (int i = 0; i < list.count; i++) out[i] = list.values[i];
  return list.count;
}

static void explain(enum settings_field field, char *out, size_t size) {
  const struct field *shape = &fields[field];
  char allowed[160] = "";
  if (shape->kind == FIELD_CHOICE) describe_choices(field, allowed, sizeof allowed);
  const int named = shape->kind == FIELD_NAMED || shape->kind == FIELD_BUTTON;
  if (named) describe_names(shape, allowed, sizeof allowed);
  if (shape->kind == FIELD_SWITCH) snprintf(out, size, "%s must be true or false", shape->name);
  else if (shape->kind == FIELD_TEXT) {
    snprintf(out, size, "%s must be text of at most %d characters", shape->name,
      UI_MENU_TITLE_NAME_LIMIT);
  }
  else snprintf(out, size, "%s must be one of %s%s", shape->name, allowed,
    shape->kind == FIELD_BUTTON ? ", " CHANNEL_PREFIX "<uuid>" : "");
}

static void describe_choices(enum settings_field field, char *out, size_t size) {
  int choices[CHOICE_LIMIT];
  const int count = choices_of(field, choices);
  size_t used = 0;
  for (int i = 0; i < count && used < size; i++) {
    used += (size_t)snprintf(out + used, size - used, "%s%d", i ? ", " : "", choices[i]);
  }
}

static void describe_names(const struct field *field, char *out, size_t size) {
  size_t used = 0;
  for (int i = 0; i < field->name_count && used < size; i++) {
    used += (size_t)snprintf(out + used, size - used, "%s%s", i ? ", " : "", field->names[i]);
  }
}

static cJSON *value_json(enum settings_field field, const struct settings_values *values) {
  const struct field *shape = &fields[field];
  const int value = values->values[field];
  if (shape->kind == FIELD_SWITCH) return cJSON_CreateBool(value);
  if (shape->kind == FIELD_TEXT) return cJSON_CreateString(values->menu_title_name);
  if (shape->kind == FIELD_BUTTON) return button_json(&values->buttons[button_of(field)]);
  if (shape->kind != FIELD_NAMED) return cJSON_CreateNumber(value);
  return cJSON_CreateString(shape->names[value >= 0 && value < shape->name_count ? value : 0]);
}

static cJSON *button_json(const struct ui_button_choice *choice) {
  if (choice->place != UI_BUTTON_CHANNEL) return cJSON_CreateString(button_places[choice->place]);
  char text[sizeof CHANNEL_PREFIX + UI_CHANNEL_UUID_SIZE];
  snprintf(text, sizeof text, CHANNEL_PREFIX "%s", choice->channel);
  return cJSON_CreateString(text);
}
