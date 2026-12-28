#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "cjson/cJSON.h"
#include "remote_buttons.h"
#include "settings_api.h"
#include "ui.h"

static int failures;

static void test_valid_patch(void);
static void test_switches(void);
static void test_choices_match_the_tv(void);
static void test_scroll_bar_inset(void);
static void test_names(void);
static void test_menu_title_name(void);
static void test_buttons(void);
static void test_extra_buttons(void);
static void test_tv_only(void);
static void test_bad_bodies(void);
static void test_json_shape(void);
static enum settings_patch_answer parse(const char *body, struct settings_patch *patch,
  char *problem);
static void expect(int condition, const char *test, const char *what);

int main(void) {
  test_valid_patch();
  test_switches();
  test_choices_match_the_tv();
  test_scroll_bar_inset();
  test_names();
  test_menu_title_name();
  test_buttons();
  test_extra_buttons();
  test_tv_only();
  test_bad_bodies();
  test_json_shape();
  if (failures) {
    fprintf(stderr, "settings_api_test: %d failure%s\n", failures, failures == 1 ? "" : "s");
    return 1;
  }
  printf("settings_api_test: ok\n");
  return 0;
}

static void test_valid_patch(void) {
  const char *test = "valid patch";
  struct settings_patch patch;
  char problem[200] = "";
  const enum settings_patch_answer answer = parse(
    "{\"clock\":24,\"tv_control\":false,\"channel_filter\":\"hd\",\"record_finish_late\":30}",
    &patch, problem);
  expect(answer == SETTINGS_PATCH_OK, test, "the patch is accepted");
  expect(patch.present[SETTING_CLOCK] && patch.chosen.values[SETTING_CLOCK] == 24, test,
    "clock is 24");
  expect(patch.present[SETTING_TV_CONTROL] && !patch.chosen.values[SETTING_TV_CONTROL], test,
    "TV control is off");
  expect(patch.chosen.values[SETTING_CHANNEL_FILTER] == 1, test, "hd is filter 1");
  expect(patch.chosen.values[SETTING_FINISH_LATE] == 30, test, "finish late is 30");
  expect(!patch.present[SETTING_SUBTITLES], test, "a missing setting stays unchanged");
}

static void test_switches(void) {
  const char *test = "switches";
  struct settings_patch patch;
  char problem[200] = "";
  expect(parse("{\"subtitles\":1}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "a number is not a switch");
  expect(!strcmp(problem, "subtitles must be true or false"), test, "the problem names it");
  expect(parse("{\"kids_intro\":false,\"kids_intro_music\":false}", &patch, problem) ==
    SETTINGS_PATCH_OK && patch.present[SETTING_KIDS_INTRO] &&
    patch.present[SETTING_KIDS_INTRO_MUSIC] && !patch.chosen.values[SETTING_KIDS_INTRO], test,
    "the Kids intro and its music");
  expect(parse("{\"network_symbol_always\":false}", &patch, problem) == SETTINGS_PATCH_OK &&
    patch.present[SETTING_NETWORK_SYMBOL_ALWAYS] &&
    !patch.chosen.values[SETTING_NETWORK_SYMBOL_ALWAYS], test, "the network symbol");
  expect(parse("{\"auto_update\":true}", &patch, problem) == SETTINGS_PATCH_OK, test,
    "true is a switch");
  expect(parse("{\"disable_hires_assets\":true}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "Game display mode is chosen on each game's intro screen");
}

static void test_choices_match_the_tv(void) {
  const char *test = "choices";
  struct settings_patch patch;
  char problem[200] = "";
  expect(parse("{\"share_tuner_count\":5}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "5 shared tuners");
  expect(!strcmp(problem, "share_tuner_count must be one of 1, 2, 3, 4"), test,
    "shared tuner choices listed");
  expect(parse("{\"share_tuner_count\":4}", &patch, problem) == SETTINGS_PATCH_OK &&
    patch.chosen.values[SETTING_SHARE_TUNER_COUNT] == 4, test, "4 shared tuners");
  expect(parse("{\"clock\":13}", &patch, problem) == SETTINGS_PATCH_BAD, test, "13 hour clock");
  expect(!strcmp(problem, "clock must be one of 12, 24"), test, "clock choices listed");
  expect(parse("{\"record_start_early\":3}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "3 minutes early is not a TV choice");
  expect(!strcmp(problem, "record_start_early must be one of 0, 1, 2, 5, 10, 15"), test,
    "start early choices listed");
  expect(parse("{\"record_start_early\":15}", &patch, problem) == SETTINGS_PATCH_OK, test,
    "15 minutes early");
  expect(parse("{\"keep_episodes\":4}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "keep 4 is not a TV choice");
  expect(parse("{\"keep_episodes\":10}", &patch, problem) == SETTINGS_PATCH_OK, test, "keep 10");
  expect(parse("{\"screensaver_minutes\":20}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "20 screensaver minutes");
  expect(parse("{\"screensaver_minutes\":30}", &patch, problem) == SETTINGS_PATCH_OK, test,
    "30 screensaver minutes");
  expect(parse("{\"standby_after_minutes\":30}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "standby after 30 minutes");
  expect(parse("{\"standby_after_minutes\":0}", &patch, problem) == SETTINGS_PATCH_OK, test,
    "standby after never");
  expect(parse("{\"live_pause_hours\":3}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "3 hours of live pause");
  expect(!strcmp(problem, "live_pause_hours must be one of 1, 2, 4"), test,
    "live pause choices listed");
  expect(parse("{\"live_pause_hours\":4}", &patch, problem) == SETTINGS_PATCH_OK, test,
    "4 hours of live pause");
  expect(parse("{\"skip_back_seconds\":60}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "1 minute of skip back");
  expect(!strcmp(problem, "skip_back_seconds must be one of 10, 30, 120, 300"), test,
    "skip choices listed");
  expect(parse("{\"skip_forward_seconds\":300}", &patch, problem) == SETTINGS_PATCH_OK, test,
    "5 minutes of skip forward");
  expect(parse("{\"clock\":12.5}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "a fraction is refused");
}

static void test_scroll_bar_inset(void) {
  const char *test = "scroll bar inset";
  struct settings_patch patch;
  char problem[200] = "";
  const int choices[] = UI_SCROLL_BAR_INSET_CHOICES;
  for (size_t i = 0; i < sizeof choices / sizeof choices[0]; i++) {
    char body[64];
    snprintf(body, sizeof body, "{\"scroll_bar_inset\":%d}", choices[i]);
    const int accepted = parse(body, &patch, problem) == SETTINGS_PATCH_OK;
    expect(accepted && patch.chosen.values[SETTING_SCROLL_BAR_INSET] == choices[i], test,
      "every TV choice is accepted");
  }
  expect(parse("{\"scroll_bar_inset\":7}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "7 is not a TV choice");
  expect(!strcmp(problem, "scroll_bar_inset must be one of 0, 1, 2, 3, 4, 5, 6, 8, 12"), test,
    "the problem lists the choices");
  expect(parse("{\"scroll_bar_inset\":true}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "a switch value is refused");
}

static void test_names(void) {
  const char *test = "names";
  struct settings_patch patch;
  char problem[200] = "";
  expect(parse("{\"subtitle_background\":\"outline\"}", &patch, problem) == SETTINGS_PATCH_OK,
    test, "outline background");
  expect(patch.chosen.values[SETTING_SUBTITLE_BACKGROUND] == 2, test, "outline is 2");
  expect(parse("{\"screensaver_corner_goals\":\"always\"}", &patch, problem) ==
    SETTINGS_PATCH_BAD, test, "always is not a choice");
  expect(!strcmp(problem, "screensaver_corner_goals must be one of off, rarely, sometimes, often"),
    test, "corner goals listed");
  expect(parse("{\"game_voice\":\"american\"}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "the voice is chosen on each game's intro screen");
  expect(parse("{\"game_difficulty\":\"easy\"}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "the difficulty is chosen on each game's intro screen");
  expect(parse("{\"game_voice_and_crowd\":true}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "the old switch is gone");
  expect(parse("{\"surround_sound\":\"stereo_only\"}", &patch, problem) == SETTINGS_PATCH_OK &&
    patch.present[SETTING_SURROUND_SOUND] &&
    patch.chosen.values[SETTING_SURROUND_SOUND] == UI_SURROUND_STEREO_ONLY, test,
    "the web app can choose Stereo only");
  expect(parse("{\"surround_sound\":\"dts\"}", &patch, problem) == SETTINGS_PATCH_BAD &&
    !strcmp(problem, "surround_sound must be one of automatic, stereo_only"), test,
    "surround sound choices listed");
  expect(parse("{\"four_three\":\"fill\"}", &patch, problem) == SETTINGS_PATCH_OK &&
    patch.chosen.values[SETTING_FOUR_THREE] == UI_FOUR_THREE_FILL, test, "4:3 programmes by name");
  expect(parse("{\"four_three\":\"zoom\"}", &patch, problem) == SETTINGS_PATCH_BAD &&
    !strcmp(problem, "four_three must be one of bars, fill, stretch"), test,
    "4:3 choices listed");
}

static void test_menu_title_name(void) {
  const char *test = "menu title name";
  struct settings_patch patch;
  char problem[200] = "";
  expect(parse("{\"menu_title\":\"custom\",\"menu_title_name\":\"  Lounge TV \"}", &patch,
    problem) == SETTINGS_PATCH_OK, test, "a custom name");
  expect(!strcmp(patch.chosen.menu_title_name, "Lounge TV"), test, "spaces trimmed");
  expect(parse("{\"menu_title_name\":\"abcdefghijklmnopqrstu\"}", &patch, problem) ==
    SETTINGS_PATCH_BAD, test, "21 characters is too long");
}

static void test_buttons(void) {
  const char *test = "remote buttons";
  struct settings_patch patch;
  char problem[200] = "";
  expect(parse("{\"netflix_button\":\"search\",\"apps_button\":\"channel:e2eea9dd\"}", &patch,
    problem) == SETTINGS_PATCH_OK, test, "a place and a channel");
  expect(patch.chosen.buttons[UI_BUTTON_NETFLIX].place == UI_BUTTON_SEARCH, test,
    "Netflix opens Search");
  expect(patch.chosen.buttons[UI_BUTTON_APPS].place == UI_BUTTON_CHANNEL &&
    !strcmp(patch.chosen.buttons[UI_BUTTON_APPS].channel, "e2eea9dd"), test, "Apps opens a channel");
  char *text = settings_api_json(&patch.chosen);
  expect(strstr(text, "\"netflix_button\":\"search\",\"apps_button\":\"channel:e2eea9dd\"") !=
    NULL, test, "the reply has the same words");
  free(text);
  expect(parse("{\"apps_button\":\"channel:\"}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "a channel needs a uuid");
  expect(!strcmp(problem, "apps_button must be one of nothing, live_tv, guide, recordings, radio, "
    "games, search, channel:<uuid>"), test, "the places are listed");
  expect(parse("{\"netflix_button\":\"channel:../etc\"}", &patch, problem) == SETTINGS_PATCH_BAD,
    test, "a uuid is hexadecimal");
  expect(parse("{\"netflix_button\":2}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "a number is refused");
}

static void test_extra_buttons(void) {
  const char *test = "extra buttons";
  char path[128];
  snprintf(path, sizeof path, "build/tests/extra-buttons-%d.txt", (int)getpid());
  struct settings_patch patch;
  char problem[200] = "";
  unlink(path);
  remote_buttons_load(path);
  expect(parse("{\"extra_button_1\":\"guide\"}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "a button that is not learnt is refused");
  expect(!strcmp(problem, "extra_button_1 is not set up. Add the button on the TV first"), test,
    "the problem says what to do");
  remote_button_learn(0xd000);
  expect(parse("{\"extra_button_1\":\"guide\"}", &patch, problem) == SETTINGS_PATCH_OK &&
    patch.chosen.buttons[UI_BUTTON_EXTRA].place == UI_BUTTON_GUIDE, test, "a learnt one is set");
  patch.chosen.button_available[UI_BUTTON_EXTRA] = 1;
  char *text = settings_api_json(&patch.chosen);
  expect(strstr(text, "\"extra_button_1\":\"guide\"") && !strstr(text, "extra_button_2"), test,
    "the reply lists learnt buttons only");
  free(text);
  unlink(path);
}

static void test_tv_only(void) {
  const char *test = "tv only";
  struct settings_patch patch;
  char problem[200] = "";
  expect(parse("{\"clock\":24,\"developer_access\":true}", &patch, problem) ==
    SETTINGS_PATCH_TV_ONLY, test, "developer access is refused");
  expect(!strcmp(problem, "developer_access can only be changed on the TV"), test,
    "the problem names it");
  const char *locked[] = {
    "{\"away_from_home\":true}", "{\"dlna_sharing\":true}", "{\"app_login\":true}",
    "{\"resolution\":\"720p\"}", "{\"picture_rate\":60}", "{\"wifi\":\"Home\"}", "{\"bluetooth\":true}",
    "{\"remote_learning\":true}", "{\"ip_address\":\"192.168.1.60\"}",
  };
  for (size_t i = 0; i < sizeof locked / sizeof locked[0]; i++) {
    expect(parse(locked[i], &patch, problem) == SETTINGS_PATCH_TV_ONLY, test, locked[i]);
  }
}

static void test_bad_bodies(void) {
  const char *test = "bad bodies";
  struct settings_patch patch;
  char problem[200] = "";
  expect(parse("{}", &patch, problem) == SETTINGS_PATCH_BAD, test, "an empty object");
  expect(parse("[1]", &patch, problem) == SETTINGS_PATCH_BAD, test, "a list");
  expect(parse("clock=24", &patch, problem) == SETTINGS_PATCH_BAD, test, "not JSON");
  expect(parse(NULL, &patch, problem) == SETTINGS_PATCH_BAD, test, "no body");
  expect(parse("{\"brightness\":3}", &patch, problem) == SETTINGS_PATCH_BAD, test,
    "an unknown setting");
  expect(!strcmp(problem, "Unknown setting brightness"), test, "the unknown setting is named");
}

static void test_json_shape(void) {
  const char *test = "json";
  struct settings_values values = {0};
  values.values[SETTING_CLOCK] = 24;
  values.values[SETTING_TV_CONTROL] = 1;
  values.values[SETTING_CHANNEL_FILTER] = 2;
  values.values[SETTING_RESOLUTION] = 4;
  snprintf(values.menu_title_name, sizeof values.menu_title_name, "Lounge");
  char *text = settings_api_json(&values);
  cJSON *json = cJSON_Parse(text);
  free(text);
  expect(cJSON_GetObjectItem(json, "clock")->valueint == 24, test, "clock is a number");
  expect(cJSON_IsTrue(cJSON_GetObjectItem(json, "tv_control")), test, "tv_control is true");
  expect(cJSON_IsFalse(cJSON_GetObjectItem(json, "subtitles")), test, "subtitles is false");
  expect(!strcmp(cJSON_GetObjectItem(json, "channel_filter")->valuestring, "sd"), test,
    "the filter is named");
  expect(!strcmp(cJSON_GetObjectItem(json, "resolution")->valuestring, "automatic"), test,
    "an unset resolution is automatic");
  expect(!strcmp(cJSON_GetObjectItem(json, "menu_title_name")->valuestring, "Lounge"), test,
    "the custom name");
  int count = 0;
  for (const cJSON *item = json->child; item; item = item->next) count++;
  expect(count == SETTING_COUNT - UI_EXTRA_BUTTON_LIMIT + 1, test,
    "every setting but the extra buttons, and the read_only list");
  const cJSON *read_only = cJSON_GetObjectItem(json, "read_only");
  expect(cJSON_GetArraySize(read_only) == SETTING_COUNT - SETTING_DEVELOPER_ACCESS, test,
    "every locked setting is listed");
  cJSON_Delete(json);
}

static enum settings_patch_answer parse(const char *body, struct settings_patch *patch,
  char *problem) {
  return settings_patch_read(body, patch, problem, 200);
}

static void expect(int condition, const char *test, const char *what) {
  if (condition) return;
  failures++;
  fprintf(stderr, "settings_api_test %s: %s\n", test, what);
}
