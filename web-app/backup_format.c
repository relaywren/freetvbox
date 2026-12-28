#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "../freetvboxd/own_stream_rules.h"
#include "backup_format.h"

#define FORMAT_NAME "freetvbox-backup"
#define DEPTH_LIMIT 8
#define SETTINGS_LIMIT 300
#define SETTING_KEY_LIMIT 40
#define CHANNEL_LIST_LIMIT 400
#define SERIES_LIMIT 200
#define STREAMS_LIMIT 100
#define STREAM_NAME_LIMIT 63
#define TITLE_LIMIT 300
#define NAME_LIMIT 200
#define COMMENT_LIMIT 200
#define TEXT_SETTING "menu_title_name"
#define TEXT_SETTING_LIMIT 64
#define NUMBER_SETTING_LIMIT 1000000
#define NUMBER_SETTING_DIGITS 8
#define FIELDS_LIMIT 400
#define LEFT_OUT_LIMIT 1000
#define REGEX_SYNTAX ".*+?^${}()|[]\\"
#define SAME_SHOW_SUFFIX "( ?[-:(].*)?$"
#define WORD_EDGE "\\b"
#define UUID_HEX 32
#define LINE_LIMIT 512
#define KEY_CODE_HEX 8

struct text {
  char *data;
  size_t used;
  size_t room;
  int failed;
};

struct number_field {
  const char *name;
  int low;
  int high;
};

static const char *const left_out_settings[] = {"away_from_home", "share_tuners",
  "share_tuner_count", "resolution", "picture_rate", "intro_hold_ms"};
static const char *const key_names[] = {
  "up", "down", "left", "right", "ok", "back", "volup", "voldown", "mute", "text",
};
#define KEYS_NEEDED 6
static const char *const button_names[] = {
  "netflix", "apps", "extra_1", "extra_2", "extra_3", "extra_4", "extra_5", "extra_6", "extra_7",
  "extra_8",
};
#define FIRST_EXTRA_BUTTON 2
static const char *const button_places[] = {
  "nothing", "live_tv", "guide", "recordings", "radio", "games", "search", "channel",
};
static const char *const rule_switches[] = {"enabled", "fulltext", "mergetext"};
static const char *const rule_times[] = {"start", "start_window"};
static const struct number_field rule_numbers[] = {
  {"start_extra", 0, 240}, {"stop_extra", 0, 240}, {"pri", 0, 6}, {"record", 0, 63},
  {"maxcount", 0, 9999}, {"maxsched", 0, 9999}, {"retention", 0, 2147483647},
  {"removal", 0, 2147483647}, {"minduration", 0, 86400}, {"maxduration", 0, 86400},
};
#define COUNT(list) ((int)(sizeof list / sizeof list[0]))

static void add_settings(cJSON *backup, const char *text);
static void add_channel_list(cJSON *backup, const char *name, const char *text);
static void add_series(cJSON *backup, const cJSON *rules, const cJSON *channels);
static cJSON *series_json(const cJSON *rule, const cJSON *channels);
static cJSON *channel_json(const char *uuid, int number, const char *name);
static void add_priority(cJSON *backup, const char *text);
static void add_streams(cJSON *backup, const char *text);
static cJSON *stream_json(const cJSON *stream);
static void add_remote_keys(cJSON *backup, const char *text);
static void add_remote_buttons(cJSON *backup, const char *text, const cJSON *channels);
static int next_line(const char **at, char *line, size_t size);
static int nested_too_deep(const char *text);
static enum backup_verdict verdict_of(const cJSON *backup);
static int is_pin(const cJSON *pin);
static int good_backup(const cJSON *backup);
static int good_settings(const cJSON *settings);
static int good_setting(const char *key, const char *value);
static int setting_left_out(const char *key);
static int good_channels(const cJSON *list);
static int good_channel(const cJSON *channel);
static int good_streams(const cJSON *list);
static int good_stream(const cJSON *stream);
static int good_series_list(const cJSON *list);
static int good_series(const cJSON *series);
static int good_rule(const cJSON *rule);
static int good_rule_numbers(const cJSON *rule);
static int good_weekdays(const cJSON *weekdays);
static int good_time(const cJSON *time);
static size_t literal_length(const char *pattern);
static int repeats_a_key(const cJSON *json);
static cJSON *left_out_json(const cJSON *rule);
static int good_left_out(const cJSON *list);
static char *finished(struct text *text);
static int good_priority(const cJSON *list);
static int good_remote_keys(const cJSON *keys);
static int good_remote_buttons(const cJSON *buttons, const cJSON *keys);
static int good_button_code(const cJSON *button, const cJSON *keys);
static int is_extra_button(const char *name);
static const cJSON *array_in(const cJSON *object, const char *name, int limit);
static const cJSON *item_in(const cJSON *object, const char *name);
static const char *text_in(const cJSON *object, const char *name);
static int whole_number(const cJSON *item, double low, double high);
static int plain_text(const cJSON *item, size_t limit, int may_be_empty);
static int valid_utf8(const char *text);
static int is_uuid(const char *text);
static int is_key_code(const char *text);
static int known(const char *const *names, int count, const char *name);
static int channel_number(const cJSON *channel);
static const cJSON *channel_with_uuid(const cJSON *channels, const char *uuid);
static void write_text(struct text *text, const char *format, ...)
  __attribute__((format(printf, 2, 3)));

cJSON *backup_build(const struct backup_sources *sources) {
  cJSON *backup = cJSON_CreateObject();
  cJSON_AddStringToObject(backup, "format", FORMAT_NAME);
  cJSON_AddNumberToObject(backup, "version", BACKUP_VERSION);
  cJSON_AddStringToObject(backup, "freetvbox", sources->version);
  cJSON_AddNumberToObject(backup, "saved_at", sources->saved_at);
  add_settings(backup, sources->settings);
  add_channel_list(backup, "favourites", sources->favourites);
  add_channel_list(backup, "hidden_channels", sources->hidden_channels);
  add_streams(backup, sources->streams);
  add_series(backup, sources->rules, sources->channels);
  add_priority(backup, sources->priority);
  add_remote_keys(backup, sources->remote_keys);
  add_remote_buttons(backup, sources->remote_buttons, sources->channels);
  return backup;
}

enum backup_verdict backup_request_read(const char *text, size_t size, char pin[BACKUP_PIN_TEXT],
  cJSON **backup) {
  pin[0] = 0;
  *backup = NULL;
  if (strlen(text) != size || nested_too_deep(text) || !valid_utf8(text)) {
    return BACKUP_NOT_A_BACKUP;
  }
  cJSON *request = cJSON_ParseWithOpts(text, NULL, 1);
  const cJSON *given_pin = item_in(request, "pin");
  cJSON *given = (cJSON *)item_in(request, "backup");
  const int fields = 1 + (given_pin != NULL);
  enum backup_verdict verdict = BACKUP_NOT_A_BACKUP;
  if (given && cJSON_GetArraySize(request) == fields && (!given_pin || is_pin(given_pin))) {
    if (given_pin) snprintf(pin, BACKUP_PIN_TEXT, "%s", given_pin->valuestring);
    if (given_pin) memset(given_pin->valuestring, 0, strlen(given_pin->valuestring));
    cJSON *detached = cJSON_DetachItemViaPointer(request, given);
    verdict = verdict_of(detached);
    if (verdict == BACKUP_GOOD) *backup = detached;
    else cJSON_Delete(detached);
  }
  cJSON_Delete(request);
  return verdict;
}

const char *backup_problem(enum backup_verdict verdict) {
  if (verdict == BACKUP_TOO_NEW) return "This backup needs a newer version of Freetvbox";
  if (verdict == BACKUP_DAMAGED) return "This backup file is damaged. Nothing was changed";
  return "That file is not a Freetvbox backup";
}

char *backup_settings_text(const cJSON *backup, const char *current) {
  struct text out = {0};
  const cJSON *settings = item_in(backup, "settings");
  char line[LINE_LIMIT];
  while (next_line(&current, line, sizeof line)) {
    char *equals = strchr(line, '=');
    if (!equals) continue;
    *equals = 0;
    if (setting_left_out(line) || !item_in(settings, line)) {
      write_text(&out, "%s=%s\n", line, equals + 1);
    }
  }
  const cJSON *setting;
  cJSON_ArrayForEach(setting, settings) {
    if (setting_left_out(setting->string)) continue;
    write_text(&out, "%s=%s\n", setting->string, setting->valuestring);
  }
  write_text(&out, "%s", "");
  return finished(&out);
}

char *backup_channels_text(const cJSON *backup, const char *list) {
  struct text out = {0};
  const cJSON *channel;
  write_text(&out, "%s", "");
  cJSON_ArrayForEach(channel, item_in(backup, list)) {
    write_text(&out, "%s\t%d\t%s\n", text_in(channel, "uuid"), channel_number(channel),
      text_in(channel, "name"));
  }
  return finished(&out);
}

char *backup_streams_text(const cJSON *backup) {
  cJSON *json = cJSON_CreateObject();
  cJSON *list = cJSON_AddArrayToObject(json, "streams");
  const cJSON *stream;
  cJSON_ArrayForEach(stream, item_in(backup, "streams")) {
    cJSON_AddItemToArray(list, stream_json(stream));
  }
  char *text = cJSON_PrintUnformatted(json);
  cJSON_Delete(json);
  return text;
}

char *backup_priority_text(const cJSON *backup, const struct backup_rule_link *links, int count) {
  struct text out = {0};
  const cJSON *id;
  write_text(&out, "%s", "");
  cJSON_ArrayForEach(id, item_in(backup, "priority")) {
    if (!strcmp(id->valuestring, BACKUP_ONE_OFFS)) write_text(&out, "%s\n", BACKUP_ONE_OFFS);
    for (int i = 0; i < count; i++) {
      if (!strcmp(links[i].id, id->valuestring)) write_text(&out, "%s\n", links[i].uuid);
    }
  }
  return finished(&out);
}

char *backup_remote_keys_text(const cJSON *backup) {
  const cJSON *keys = item_in(backup, "remote_keys");
  if (!keys) return NULL;
  struct text out = {0};
  for (int i = 0; i < COUNT(key_names); i++) {
    const cJSON *code = item_in(keys, key_names[i]);
    if (code) write_text(&out, "%s %s\n", key_names[i], code->valuestring);
  }
  return finished(&out);
}

char *backup_remote_buttons_text(const cJSON *backup, const cJSON *channels) {
  const cJSON *buttons = item_in(backup, "remote_buttons");
  if (!buttons) return NULL;
  struct text out = {0};
  write_text(&out, "%s", "");
  for (int i = 0; i < COUNT(button_names); i++) {
    const cJSON *button = item_in(buttons, button_names[i]);
    const char *place = text_in(button, "place");
    const int opens_channel = !strcmp(place, "channel");
    const cJSON *channel = opens_channel
      ? backup_channel_match(item_in(button, "channel"), channels) : NULL;
    const int lost_channel = opens_channel && !channel;
    const int extra = is_extra_button(button_names[i]);
    if (!button || (lost_channel && !extra)) continue;
    write_text(&out, "%s%s%s=%s%s%s\n", button_names[i], extra ? " " : "", text_in(button, "code"),
      lost_channel ? "nothing" : place, channel ? " " : "", text_in(channel, "uuid"));
  }
  return finished(&out);
}

const cJSON *backup_channel_match(const cJSON *channel, const cJSON *channels) {
  const char *name = text_in(channel, "name");
  const cJSON *same = channel_with_uuid(channels, text_in(channel, "uuid"));
  if (same && !strcasecmp(text_in(same, "name"), name)) return same;
  const cJSON *named = NULL;
  int count = 0;
  const cJSON *candidate;
  cJSON_ArrayForEach(candidate, channels) {
    if (strcasecmp(text_in(candidate, "name"), name)) continue;
    if (channel_number(candidate) == channel_number(channel)) return candidate;
    named = candidate;
    count++;
  }
  return count == 1 ? named : NULL;
}

int backup_title_written_by_box(const char *title) {
  const size_t suffix = strlen(SAME_SHOW_SUFFIX);
  const size_t length = strlen(title);
  if (title[0] == '^') {
    const size_t literal = literal_length(title + 1);
    return literal && length == 1 + literal + suffix &&
      !strcmp(title + 1 + literal, SAME_SHOW_SUFFIX);
  }
  const size_t edge = strlen(WORD_EDGE);
  const size_t first = strncmp(title, WORD_EDGE, edge) ? 0 : edge;
  const size_t literal = literal_length(title + first);
  const char *rest = title + first + literal;
  return literal && (!*rest || !strcmp(rest, WORD_EDGE));
}

int backup_can_hold_rule(const cJSON *rule, const cJSON *channels) {
  cJSON *series = series_json(rule, channels);
  const int good = good_series(series);
  cJSON_Delete(series);
  return good;
}

cJSON *backup_rule_conf(const cJSON *series, const char *channel_uuid, const char *config_uuid) {
  cJSON *conf = cJSON_Duplicate(item_in(series, "rule"), 1);
  cJSON_AddStringToObject(conf, "channel", channel_uuid);
  cJSON_AddStringToObject(conf, "config_name", config_uuid);
  return conf;
}

static void add_settings(cJSON *backup, const char *text) {
  cJSON *settings = cJSON_AddObjectToObject(backup, "settings");
  char line[LINE_LIMIT];
  while (next_line(&text, line, sizeof line)) {
    char *equals = strchr(line, '=');
    if (!equals) continue;
    *equals = 0;
    if (setting_left_out(line) || !good_setting(line, equals + 1)) continue;
    if (!item_in(settings, line)) cJSON_AddStringToObject(settings, line, equals + 1);
  }
}

static void add_channel_list(cJSON *backup, const char *name, const char *text) {
  cJSON *list = cJSON_AddArrayToObject(backup, name);
  char line[LINE_LIMIT];
  while (next_line(&text, line, sizeof line)) {
    char *number = strchr(line, '\t');
    char *title = number ? strchr(number + 1, '\t') : NULL;
    if (!title) continue;
    *number++ = 0;
    *title++ = 0;
    cJSON *channel = channel_json(line, atoi(number), title);
    if (good_channel(channel) && cJSON_GetArraySize(list) < CHANNEL_LIST_LIMIT) {
      cJSON_AddItemToArray(list, channel);
    } else cJSON_Delete(channel);
  }
}

static void add_streams(cJSON *backup, const char *text) {
  cJSON *list = cJSON_AddArrayToObject(backup, "streams");
  cJSON *saved = text ? cJSON_Parse(text) : NULL;
  const cJSON *stream;
  cJSON_ArrayForEach(stream, item_in(saved, "streams")) {
    if (good_stream(stream) && cJSON_GetArraySize(list) < STREAMS_LIMIT) {
      cJSON_AddItemToArray(list, stream_json(stream));
    }
  }
  cJSON_Delete(saved);
}

static cJSON *stream_json(const cJSON *stream) {
  cJSON *copy = cJSON_CreateObject();
  cJSON_AddStringToObject(copy, "id", text_in(stream, "id"));
  cJSON_AddStringToObject(copy, "name", text_in(stream, "name"));
  cJSON_AddStringToObject(copy, "address", text_in(stream, "address"));
  cJSON_AddBoolToObject(copy, "radio", cJSON_IsTrue(item_in(stream, "radio")));
  return copy;
}

static void add_series(cJSON *backup, const cJSON *rules, const cJSON *channels) {
  cJSON *list = cJSON_AddArrayToObject(backup, "series");
  cJSON *left_out = cJSON_CreateArray();
  const cJSON *rule;
  cJSON_ArrayForEach(rule, rules) {
    cJSON *series = series_json(rule, channels);
    if (good_series(series) && cJSON_GetArraySize(list) < SERIES_LIMIT) {
      cJSON_AddItemToArray(list, series);
      continue;
    }
    cJSON_Delete(series);
    if (cJSON_GetArraySize(left_out) < LEFT_OUT_LIMIT) {
      cJSON_AddItemToArray(left_out, left_out_json(rule));
    }
  }
  cJSON_AddItemToObject(backup, "series_left_out", left_out);
}

static cJSON *left_out_json(const cJSON *rule) {
  cJSON *left_out = cJSON_CreateObject();
  const cJSON *name = item_in(rule, "name");
  cJSON_AddStringToObject(left_out, "id", text_in(rule, "uuid"));
  cJSON_AddStringToObject(left_out, "name",
    plain_text(name, NAME_LIMIT, 0) ? name->valuestring : "");
  return left_out;
}

static cJSON *series_json(const cJSON *rule, const cJSON *channels) {
  cJSON *series = cJSON_CreateObject();
  cJSON_AddStringToObject(series, "id", text_in(rule, "uuid"));
  const char *channel_uuid = text_in(rule, "channel");
  const cJSON *channel = channel_with_uuid(channels, channel_uuid);
  if (channel) {
    cJSON_AddItemToObject(series, "channel",
      channel_json(channel_uuid, channel_number(channel), text_in(channel, "name")));
  } else if (*channel_uuid) cJSON_AddNullToObject(series, "channel");
  cJSON *saved = cJSON_AddObjectToObject(series, "rule");
  static const char *const texts[] = {"name", "title", "comment"};
  const char *const *groups[] = {texts, rule_switches, rule_times};
  const int counts[] = {COUNT(texts), COUNT(rule_switches), COUNT(rule_times)};
  for (int group = 0; group < COUNT(groups); group++) {
    for (int i = 0; i < counts[group]; i++) {
      const cJSON *field = item_in(rule, groups[group][i]);
      if (field) cJSON_AddItemToObject(saved, groups[group][i], cJSON_Duplicate(field, 1));
    }
  }
  for (int i = 0; i < COUNT(rule_numbers); i++) {
    const cJSON *field = item_in(rule, rule_numbers[i].name);
    if (field) cJSON_AddItemToObject(saved, rule_numbers[i].name, cJSON_Duplicate(field, 1));
  }
  const cJSON *weekdays = item_in(rule, "weekdays");
  if (weekdays) cJSON_AddItemToObject(saved, "weekdays", cJSON_Duplicate(weekdays, 1));
  return series;
}

static cJSON *channel_json(const char *uuid, int number, const char *name) {
  cJSON *channel = cJSON_CreateObject();
  cJSON_AddStringToObject(channel, "uuid", uuid);
  cJSON_AddNumberToObject(channel, "number", number);
  cJSON_AddStringToObject(channel, "name", name);
  return channel;
}

static void add_priority(cJSON *backup, const char *text) {
  cJSON *list = cJSON_AddArrayToObject(backup, "priority");
  char line[LINE_LIMIT];
  while (next_line(&text, line, sizeof line) && cJSON_GetArraySize(list) <= SERIES_LIMIT) {
    if (is_uuid(line) || !strcmp(line, BACKUP_ONE_OFFS)) {
      cJSON_AddItemToArray(list, cJSON_CreateString(line));
    }
  }
}

static void add_remote_keys(cJSON *backup, const char *text) {
  cJSON *keys = cJSON_CreateObject();
  char line[LINE_LIMIT];
  while (next_line(&text, line, sizeof line)) {
    char *code = strchr(line, ' ');
    if (!code) continue;
    *code++ = 0;
    if (known(key_names, COUNT(key_names), line) && !item_in(keys, line)) {
      cJSON_AddStringToObject(keys, line, code);
    }
  }
  if (good_remote_keys(keys)) cJSON_AddItemToObject(backup, "remote_keys", keys);
  else cJSON_Delete(keys);
}

static void add_remote_buttons(cJSON *backup, const char *text, const cJSON *channels) {
  cJSON *buttons = cJSON_CreateObject();
  char line[LINE_LIMIT];
  while (next_line(&text, line, sizeof line)) {
    char *place = strchr(line, '=');
    if (!place) continue;
    *place++ = 0;
    char *uuid = strchr(place, ' ');
    if (uuid) *uuid++ = 0;
    char *code = strchr(line, ' ');
    if (code) *code++ = 0;
    if (!known(button_names, COUNT(button_names), line) || item_in(buttons, line)) continue;
    const cJSON *channel = uuid ? channel_with_uuid(channels, uuid) : NULL;
    const int lost_channel = uuid && !channel;
    if (lost_channel && !is_extra_button(line)) continue;
    cJSON *button = cJSON_AddObjectToObject(buttons, line);
    cJSON_AddStringToObject(button, "place", lost_channel ? "nothing" : place);
    if (code) cJSON_AddStringToObject(button, "code", code);
    if (channel) {
      cJSON_AddItemToObject(button, "channel",
        channel_json(uuid, channel_number(channel), text_in(channel, "name")));
    }
  }
  if (buttons->child && good_remote_buttons(buttons, item_in(backup, "remote_keys"))) {
    cJSON_AddItemToObject(backup, "remote_buttons", buttons);
  } else cJSON_Delete(buttons);
}

static int next_line(const char **at, char *line, size_t size) {
  if (!*at || !**at) return 0;
  const size_t length = strcspn(*at, "\n");
  const size_t kept = length < size ? length : size - 1;
  memcpy(line, *at, kept);
  line[kept] = 0;
  line[strcspn(line, "\r")] = 0;
  *at += length + ((*at)[length] == '\n');
  return 1;
}

static enum backup_verdict verdict_of(const cJSON *backup) {
  const cJSON *version = item_in(backup, "version");
  if (!cJSON_IsObject(backup) || strcmp(text_in(backup, "format"), FORMAT_NAME)) {
    return BACKUP_NOT_A_BACKUP;
  }
  if (!whole_number(version, 1, 1e9)) return BACKUP_DAMAGED;
  if (version->valueint > BACKUP_VERSION) return BACKUP_TOO_NEW;
  return repeats_a_key(backup) || !good_backup(backup) ? BACKUP_DAMAGED : BACKUP_GOOD;
}

static int is_pin(const cJSON *pin) {
  return cJSON_IsString(pin) && strlen(pin->valuestring) == BACKUP_PIN_TEXT - 1 &&
    strspn(pin->valuestring, "0123456789") == BACKUP_PIN_TEXT - 1;
}

static int nested_too_deep(const char *text) {
  int depth = 0;
  int in_string = 0;
  for (const char *at = text; *at; at++) {
    if (in_string) {
      if (*at == '\\' && at[1]) at++;
      else if (*at == '"') in_string = 0;
      continue;
    }
    if (*at == '"') in_string = 1;
    if (*at == '{' || *at == '[') depth++;
    if (*at == '}' || *at == ']') depth--;
    if (depth > DEPTH_LIMIT) return 1;
  }
  return 0;
}

static int good_backup(const cJSON *backup) {
  const cJSON *keys = item_in(backup, "remote_keys");
  const cJSON *buttons = item_in(backup, "remote_buttons");
  const int has_streams = item_in(backup, "streams") != NULL;
  return whole_number(item_in(backup, "saved_at"), 1, 1e11) &&
    good_settings(item_in(backup, "settings")) &&
    good_channels(array_in(backup, "favourites", CHANNEL_LIST_LIMIT)) &&
    good_channels(array_in(backup, "hidden_channels", CHANNEL_LIST_LIMIT)) &&
    (!has_streams || good_streams(array_in(backup, "streams", STREAMS_LIMIT))) &&
    good_series_list(array_in(backup, "series", SERIES_LIMIT)) &&
    good_priority(array_in(backup, "priority", SERIES_LIMIT + 1)) &&
    good_left_out(array_in(backup, "series_left_out", LEFT_OUT_LIMIT)) &&
    (!keys || good_remote_keys(keys)) && (!buttons || good_remote_buttons(buttons, keys));
}

static int good_settings(const cJSON *settings) {
  if (!cJSON_IsObject(settings) || cJSON_GetArraySize(settings) > SETTINGS_LIMIT) return 0;
  const cJSON *setting;
  cJSON_ArrayForEach(setting, settings) {
    if (!cJSON_IsString(setting) || !good_setting(setting->string, setting->valuestring)) return 0;
  }
  return 1;
}

static int good_setting(const char *key, const char *value) {
  const size_t length = strlen(key);
  if (!length || length > SETTING_KEY_LIMIT) return 0;
  if (strspn(key, "abcdefghijklmnopqrstuvwxyz0123456789_") != length) return 0;
  if (!strcmp(key, TEXT_SETTING)) {
    const cJSON text = {.type = cJSON_String, .valuestring = (char *)value};
    return plain_text(&text, TEXT_SETTING_LIMIT, 1);
  }
  if (strlen(value) > NUMBER_SETTING_DIGITS) return 0;
  char *end = NULL;
  const long number = strtol(value, &end, 10);
  return (isdigit((unsigned char)value[0]) || value[0] == '-') && !*end &&
    number >= -NUMBER_SETTING_LIMIT && number <= NUMBER_SETTING_LIMIT;
}

static int setting_left_out(const char *key) {
  return known(left_out_settings, COUNT(left_out_settings), key);
}

static int good_channels(const cJSON *list) {
  if (!list) return 0;
  const cJSON *channel;
  cJSON_ArrayForEach(channel, list) {
    if (!good_channel(channel)) return 0;
  }
  return 1;
}

static int good_channel(const cJSON *channel) {
  const char *uuid = text_in(channel, "uuid");
  return cJSON_IsObject(channel) && (is_uuid(uuid) || own_stream_id_good(uuid)) &&
    whole_number(item_in(channel, "number"), 0, 99999) &&
    plain_text(item_in(channel, "name"), NAME_LIMIT, 0);
}

static int good_streams(const cJSON *list) {
  if (!list) return 0;
  const cJSON *stream;
  cJSON_ArrayForEach(stream, list) if (!good_stream(stream)) return 0;
  return 1;
}

static int good_stream(const cJSON *stream) {
  return cJSON_IsObject(stream) && own_stream_id_good(text_in(stream, "id")) &&
    own_stream_address_good(text_in(stream, "address")) && cJSON_IsBool(item_in(stream, "radio")) &&
    plain_text(item_in(stream, "name"), STREAM_NAME_LIMIT, 0);
}

static int good_series_list(const cJSON *list) {
  if (!list) return 0;
  const cJSON *series;
  cJSON_ArrayForEach(series, list) {
    if (!good_series(series)) return 0;
  }
  return 1;
}

static int good_series(const cJSON *series) {
  const cJSON *channel = item_in(series, "channel");
  return cJSON_IsObject(series) && is_uuid(text_in(series, "id")) &&
    (!channel || good_channel(channel)) && good_rule(item_in(series, "rule"));
}

static int good_rule(const cJSON *rule) {
  if (!cJSON_IsObject(rule) || !plain_text(item_in(rule, "name"), NAME_LIMIT, 0) ||
    !plain_text(item_in(rule, "title"), TITLE_LIMIT, 0)) {
    return 0;
  }
  const cJSON *field;
  cJSON_ArrayForEach(field, rule) {
    const char *name = field->string;
    int good = !strcmp(name, "name") || !strcmp(name, "title");
    if (!strcmp(name, "comment")) good = plain_text(field, COMMENT_LIMIT, 1);
    if (!strcmp(name, "weekdays")) good = good_weekdays(field);
    if (known(rule_switches, COUNT(rule_switches), name)) good = cJSON_IsBool(field);
    if (known(rule_times, COUNT(rule_times), name)) good = good_time(field);
    for (int i = 0; i < COUNT(rule_numbers); i++) good |= !strcmp(name, rule_numbers[i].name);
    if (!good) return 0;
  }
  return good_rule_numbers(rule);
}

static int good_rule_numbers(const cJSON *rule) {
  for (int i = 0; i < COUNT(rule_numbers); i++) {
    const cJSON *field = item_in(rule, rule_numbers[i].name);
    if (field && !whole_number(field, rule_numbers[i].low, rule_numbers[i].high)) return 0;
  }
  return 1;
}

static int good_weekdays(const cJSON *weekdays) {
  if (!cJSON_IsArray(weekdays) || cJSON_GetArraySize(weekdays) > 7) return 0;
  const cJSON *day;
  cJSON_ArrayForEach(day, weekdays) {
    if (!whole_number(day, 1, 7)) return 0;
  }
  return 1;
}

static int good_time(const cJSON *time) {
  if (!cJSON_IsString(time)) return 0;
  const char *text = time->valuestring;
  if (!strcmp(text, "Any")) return 1;
  return strlen(text) == 5 && text[2] == ':' && isdigit((unsigned char)text[0]) &&
    isdigit((unsigned char)text[1]) && isdigit((unsigned char)text[3]) &&
    isdigit((unsigned char)text[4]) && atoi(text) < 24 && atoi(text + 3) < 60;
}

static size_t literal_length(const char *pattern) {
  size_t at = 0;
  while (pattern[at]) {
    if (pattern[at] == '\\') {
      if (!pattern[at + 1] || !strchr(REGEX_SYNTAX, pattern[at + 1])) break;
      at += 2;
    } else if (strchr(REGEX_SYNTAX, pattern[at])) break;
    else at++;
  }
  return at;
}

static int repeats_a_key(const cJSON *json) {
  if (cJSON_IsObject(json) && cJSON_GetArraySize(json) > FIELDS_LIMIT) return 1;
  for (const cJSON *item = json->child; item; item = item->next) {
    if ((cJSON_IsObject(item) || cJSON_IsArray(item)) && repeats_a_key(item)) return 1;
    for (const cJSON *other = item->next; cJSON_IsObject(json) && other; other = other->next) {
      if (!strcmp(item->string, other->string)) return 1;
    }
  }
  return 0;
}

static int good_left_out(const cJSON *list) {
  if (!list) return 0;
  const cJSON *rule;
  cJSON_ArrayForEach(rule, list) {
    if (!cJSON_IsObject(rule) || !is_uuid(text_in(rule, "id")) ||
      !plain_text(item_in(rule, "name"), NAME_LIMIT, 1)) return 0;
  }
  return 1;
}

static int good_priority(const cJSON *list) {
  if (!list) return 0;
  const cJSON *id;
  cJSON_ArrayForEach(id, list) {
    if (!cJSON_IsString(id)) return 0;
    if (!is_uuid(id->valuestring) && strcmp(id->valuestring, BACKUP_ONE_OFFS)) return 0;
  }
  return 1;
}

static int good_remote_keys(const cJSON *keys) {
  if (!cJSON_IsObject(keys)) return 0;
  for (int i = 0; i < KEYS_NEEDED; i++) {
    const char *code = text_in(keys, key_names[i]);
    if (!is_key_code(code) || !strtoul(code, NULL, 16)) return 0;
  }
  const cJSON *key;
  cJSON_ArrayForEach(key, keys) {
    if (!known(key_names, COUNT(key_names), key->string)) return 0;
    if (!cJSON_IsString(key) || !is_key_code(key->valuestring)) return 0;
    const unsigned long code = strtoul(key->valuestring, NULL, 16);
    for (const cJSON *other = key->next; code && other; other = other->next) {
      if (cJSON_IsString(other) && strtoul(other->valuestring, NULL, 16) == code) return 0;
    }
  }
  return 1;
}

static int good_remote_buttons(const cJSON *buttons, const cJSON *keys) {
  if (!cJSON_IsObject(buttons)) return 0;
  const cJSON *button;
  cJSON_ArrayForEach(button, buttons) {
    const char *place = text_in(button, "place");
    const cJSON *channel = item_in(button, "channel");
    if (!known(button_names, COUNT(button_names), button->string)) return 0;
    if (!known(button_places, COUNT(button_places), place)) return 0;
    if (!strcmp(place, "channel") ? !good_channel(channel) : channel != NULL) return 0;
    if (!good_button_code(button, keys)) return 0;
  }
  return 1;
}

static int good_button_code(const cJSON *button, const cJSON *keys) {
  const char *code = text_in(button, "code");
  if (!is_extra_button(button->string)) return !item_in(button, "code");
  if (!is_key_code(code) || !strtoul(code, NULL, 16)) return 0;
  for (const cJSON *other = button->next; other; other = other->next) {
    if (!strcasecmp(text_in(other, "code"), code)) return 0;
  }
  const cJSON *key;
  cJSON_ArrayForEach(key, keys) {
    if (cJSON_IsString(key) && !strcasecmp(key->valuestring, code)) return 0;
  }
  return 1;
}

static int is_extra_button(const char *name) {
  return known(button_names + FIRST_EXTRA_BUTTON, COUNT(button_names) - FIRST_EXTRA_BUTTON, name);
}

static const cJSON *array_in(const cJSON *object, const char *name, int limit) {
  const cJSON *item = item_in(object, name);
  return cJSON_IsArray(item) && cJSON_GetArraySize(item) <= limit ? item : NULL;
}

static const cJSON *item_in(const cJSON *object, const char *name) {
  return cJSON_GetObjectItemCaseSensitive(object, name);
}

static const char *text_in(const cJSON *object, const char *name) {
  const cJSON *item = item_in(object, name);
  return cJSON_IsString(item) ? item->valuestring : "";
}

static int whole_number(const cJSON *item, double low, double high) {
  return cJSON_IsNumber(item) && item->valuedouble >= low && item->valuedouble <= high &&
    item->valuedouble == (double)(long long)item->valuedouble;
}

static int plain_text(const cJSON *item, size_t limit, int may_be_empty) {
  if (!cJSON_IsString(item)) return 0;
  const size_t length = strlen(item->valuestring);
  if (length > limit || (!length && !may_be_empty)) return 0;
  for (const unsigned char *at = (const unsigned char *)item->valuestring; *at; at++) {
    if (*at < 0x20 || *at == 0x7f) return 0;
  }
  return valid_utf8(item->valuestring);
}

static int valid_utf8(const char *text) {
  const unsigned char *at = (const unsigned char *)text;
  while (*at) {
    const int more = *at < 0x80 ? 0 : *at >= 0xc2 && *at < 0xe0 ? 1 : (*at & 0xf0) == 0xe0 ? 2
      : *at >= 0xf0 && *at < 0xf5 ? 3 : -1;
    if (more < 0) return 0;
    if (*at == 0xe0 && at[1] < 0xa0) return 0;
    if (*at == 0xed && at[1] > 0x9f) return 0;
    if (*at == 0xf0 && at[1] < 0x90) return 0;
    if (*at == 0xf4 && at[1] > 0x8f) return 0;
    at++;
    for (int i = 0; i < more; i++, at++) {
      if ((*at & 0xc0) != 0x80) return 0;
    }
  }
  return 1;
}

static int is_uuid(const char *text) {
  return strlen(text) == UUID_HEX && strspn(text, "0123456789abcdef") == UUID_HEX;
}

static int is_key_code(const char *text) {
  return strlen(text) == KEY_CODE_HEX && strspn(text, "0123456789abcdef") == KEY_CODE_HEX;
}

static int known(const char *const *names, int count, const char *name) {
  for (int i = 0; i < count; i++) {
    if (!strcmp(names[i], name)) return 1;
  }
  return 0;
}

static int channel_number(const cJSON *channel) {
  const cJSON *number = item_in(channel, "number");
  return cJSON_IsNumber(number) ? number->valueint : 0;
}

static const cJSON *channel_with_uuid(const cJSON *channels, const char *uuid) {
  const cJSON *channel;
  cJSON_ArrayForEach(channel, channels) {
    if (*uuid && !strcmp(text_in(channel, "uuid"), uuid)) return channel;
  }
  return NULL;
}

static char *finished(struct text *text) {
  if (!text->failed) return text->data;
  free(text->data);
  return NULL;
}

static void write_text(struct text *text, const char *format, ...) {
  char line[LINE_LIMIT * 2];
  va_list arguments;
  va_start(arguments, format);
  const int length = vsnprintf(line, sizeof line, format, arguments);
  va_end(arguments);
  if (length < 0 || (size_t)length >= sizeof line) text->failed = 1;
  if (text->failed) return;
  if (text->used + (size_t)length + 1 > text->room) {
    const size_t room = (text->used + (size_t)length + 1) * 2;
    char *larger = realloc(text->data, room);
    if (!larger) {
      free(text->data);
      *text = (struct text){.failed = 1};
      return;
    }
    text->data = larger;
    text->room = room;
  }
  memcpy(text->data + text->used, line, (size_t)length + 1);
  text->used += (size_t)length;
}
