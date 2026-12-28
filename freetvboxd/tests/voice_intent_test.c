#include <stdio.h>
#include <string.h>
#include "voice_intent.h"

#define NOW 1765440000
#define HOUR 3600

static int failures;

static const struct voice_channel channels[] = {
  {2, "ABC TV"}, {20, "ABCTV HD"}, {22, "ABC Kids/ABC Family"}, {24, "ABC NEWS"},
  {3, "SBS ONE"}, {30, "SBS ONE HD"}, {31, "SBS VICELAND"}, {32, "SBS World Movies"},
  {7, "7 Sydney"}, {70, "7HD Sydney"}, {72, "7two Sydney"}, {73, "7mate Sydney"},
  {9, "9HD Sydney"}, {90, "9 Sydney"}, {92, "9GemHD Sydney"}, {93, "9Go! Sydney"},
  {1, "10"}, {10, "10 HD"}, {11, "10 Peach"}, {12, "10 Bold"},
  {28, "triple j"}, {29, "triple j Unearthed"}, {200, "Double J"}, {204, "ABC NewsRadio"},
};
static const struct voice_programme programmes[] = {
  {"MasterChef Australia", 10, NOW + 2 * HOUR, NOW + 3 * HOUR, 101},
  {"MasterChef Australia", 10, NOW + 26 * HOUR, NOW + 27 * HOUR, 102},
  {"Gruen", 2, NOW + 3 * HOUR, NOW + 4 * HOUR, 103},
  {"Bluey", 22, NOW - HOUR / 2, NOW + HOUR / 2, 104},
  {"Bluey's Big Play", 22, NOW + 5 * HOUR, NOW + 6 * HOUR, 105},
  {"Nine Perfect Strangers", 9, NOW + 4 * HOUR, NOW + 5 * HOUR, 106},
  {"The Chase Australia", 7, NOW - HOUR / 4, NOW + HOUR / 2, 107},
  {"Hard Quiz", 2, NOW - 2 * HOUR, NOW - HOUR, 108},
  {"Hard Quiz", 2, NOW + 6 * HOUR, NOW + 7 * HOUR, 109},
  {"Shaun Micallef's Eve of Destruction", 2, NOW + 8 * HOUR, NOW + 9 * HOUR, 110},
  {"Shaun Micallef's On the Sauce", 2, NOW + 9 * HOUR, NOW + 10 * HOUR, 111},
  {"Tennis: Australian Open", 2, NOW + 10 * HOUR, NOW + 12 * HOUR, 112},
  {"1923", 3, NOW + 12 * HOUR, NOW + 13 * HOUR, 113},
};
static const char *const recordings[] = {"Gruen", "Australian Idol", "MasterChef Australia"};
static const struct voice_catalogue catalogue = {
  channels, sizeof channels / sizeof *channels, programmes,
  sizeof programmes / sizeof *programmes, recordings, sizeof recordings / sizeof *recordings, NOW,
  NULL, 0,
};

struct corpus_case {
  const char *heard;
  enum voice_intent_kind kind;
  int target;
};

static const struct corpus_case box_transcripts[] = {
  {"The favorites.", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"Favorites, favourites,", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"Five hundred.", VOICE_INTENT_NO_CHANNEL, 500},
};
static const struct corpus_case moonshine_transcripts[] = {
  {"abc", VOICE_INTENT_TUNE, 2},
  {"A B C..", VOICE_INTENT_TUNE, 2},
  {"I be see.", VOICE_INTENT_TUNE, 2},
  {"Channel 7", VOICE_INTENT_TUNE, 7},
  {"Open recordings.", VOICE_INTENT_OPEN, UI_PLACE_RECORDINGS},
  {"Surround sound.", VOICE_INTENT_OPEN, UI_PLACE_SURROUND_SOUND},
  {"Open sound bar.", VOICE_INTENT_OPEN, UI_PLACE_SURROUND_SOUND},
  {"Open my watchlist.", VOICE_INTENT_OPEN, UI_PLACE_RECORD_WHEN_SHOWN},
  {"Record when it appears", VOICE_INTENT_OPEN, UI_PLACE_RECORD_WHEN_SHOWN},
  {"Watch list.", VOICE_INTENT_OPEN, UI_PLACE_RECORD_WHEN_SHOWN},
  {"What's on to night?", VOICE_INTENT_OPEN, UI_PLACE_GUIDE_TONIGHT},
  {"Record Master Schiff.", VOICE_INTENT_RECORD, 0},
  {"Selling,", VOICE_INTENT_OPEN, UI_PLACE_SETTINGS},
  {"Stages.", VOICE_INTENT_OPEN, UI_PLACE_STATUS},
  {"Go to stages.", VOICE_INTENT_OPEN, UI_PLACE_STATUS},
  {"Guys.", VOICE_INTENT_OPEN, UI_PLACE_GUIDE},
  {"This space.", VOICE_INTENT_OPEN, UI_PLACE_DISK_SPACE},
  {"Disc space.", VOICE_INTENT_OPEN, UI_PLACE_DISK_SPACE},
  {"Show this space.", VOICE_INTENT_OPEN, UI_PLACE_DISK_SPACE},
  {"We fee.", VOICE_INTENT_OPEN, UI_PLACE_WIFI},
  {"Subtitle.", VOICE_INTENT_OPEN, UI_PLACE_SUBTITLES},
  {"Subtitles style.", VOICE_INTENT_OPEN, UI_PLACE_SUBTITLE_STYLE},
  {"So title style.", VOICE_INTENT_OPEN, UI_PLACE_SUBTITLE_STYLE},
  {"Oh, back.", VOICE_INTENT_BACK, 0},
  {"Recall this.", VOICE_INTENT_RECORD_THIS, 0},
  {"Temperature, temperature, temperature, temperature,", VOICE_INTENT_OPEN,
    UI_PLACE_TEMPERATURE},
  {"Bye.", VOICE_INTENT_SEARCH, 0},
  {"Died.", VOICE_INTENT_SEARCH, 0},
  {"Club.", VOICE_INTENT_SEARCH, 0},
  {"Plug.", VOICE_INTENT_SEARCH, 0},
  {"Talk.", VOICE_INTENT_SEARCH, 0},
  {"Hell.", VOICE_INTENT_OPEN, UI_PLACE_HELP},
  {"Oh.", VOICE_INTENT_SEARCH, 0},
  {"Balls.", VOICE_INTENT_SEARCH, 0},
  {"Suggial.", VOICE_INTENT_SEARCH, 0},
};
static const struct corpus_case written_phrases[] = {
  {"favourites", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"favourite radio stations", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITE_STATIONS},
  {"radio favourites", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITE_STATIONS},
  {"radio guide", VOICE_INTENT_OPEN, UI_PLACE_RADIO_GUIDE},
  {"shown in radio", VOICE_INTENT_OPEN, UI_PLACE_SHOWN_STATIONS},
  {"shown in live tv and guide", VOICE_INTENT_OPEN, UI_PLACE_SHOWN_CHANNELS},
  {"Favorites.", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"Favourite.", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"favourite channels", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"my favourites", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"choose favourites", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"open my favorites please", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"go to the favourites page", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"favourites favourites", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"show favourites", VOICE_INTENT_FAVOURITES_ONLY, 0},
  {"Show my favorites.", VOICE_INTENT_FAVOURITES_ONLY, 0},
  {"favourites only", VOICE_INTENT_FAVOURITES_ONLY, 0},
  {"show all channels", VOICE_INTENT_ALL_CHANNELS, 0},
  {"all channels", VOICE_INTENT_ALL_CHANNELS, 0},
  {"show in live TV and guide", VOICE_INTENT_OPEN, UI_PLACE_SHOWN_CHANNELS},
  {"HD and SD", VOICE_INTENT_OPEN, UI_PLACE_HD_AND_SD},
  {"HD channels", VOICE_INTENT_OPEN, UI_PLACE_HD_AND_SD},
  {"share recordings", VOICE_INTENT_OPEN, UI_PLACE_SHARING},
  {"sharing recordings", VOICE_INTENT_SUGGEST, UI_PLACE_SHARING},
  {"screensaver", VOICE_INTENT_OPEN, UI_PLACE_SCREENSAVER},
  {"Screen saver.", VOICE_INTENT_OPEN, UI_PLACE_SCREENSAVER},
  {"preview screensaver", VOICE_INTENT_OPEN, UI_PLACE_SCREENSAVER_PREVIEW},
  {"preview the screen saver", VOICE_INTENT_OPEN, UI_PLACE_SCREENSAVER_PREVIEW},
  {"corner goals", VOICE_INTENT_OPEN, UI_PLACE_CORNER_GOALS},
  {"menu title", VOICE_INTENT_OPEN, UI_PLACE_MENU_TITLE},
  {"Name the box.", VOICE_INTENT_OPEN, UI_PLACE_MENU_TITLE},
  {"greeting", VOICE_INTENT_OPEN, UI_PLACE_MENU_TITLE},
  {"fade the menu title", VOICE_INTENT_OPEN, UI_PLACE_MENU_TITLE_FADE},
  {"Menu title colour.", VOICE_INTENT_OPEN, UI_PLACE_MENU_TITLE_FADE},
  {"Screen saver goals.", VOICE_INTENT_OPEN, UI_PLACE_CORNER_GOALS},
  {"sleep timer settings", VOICE_INTENT_OPEN, UI_PLACE_SLEEP_TIMER},
  {"sleep timer", VOICE_INTENT_SLEEP, VOICE_SLEEP_CHOOSE},
  {"games", VOICE_INTENT_OPEN, UI_PLACE_GAMES},
  {"open games", VOICE_INTENT_OPEN, UI_PLACE_GAMES},
  {"show games in the menu", VOICE_INTENT_OPEN, UI_PLACE_GAMES_MENU},
  {"IP address", VOICE_INTENT_OPEN, UI_PLACE_IP_ADDRESS},
  {"network symbol", VOICE_INTENT_OPEN, UI_PLACE_NETWORK_SYMBOL},
  {"Always show network symbol.", VOICE_INTENT_OPEN, UI_PLACE_NETWORK_SYMBOL},
  {"Wi-Fi icon", VOICE_INTENT_OPEN, UI_PLACE_NETWORK_SYMBOL},
  {"show the wifi symbol", VOICE_INTENT_OPEN, UI_PLACE_NETWORK_SYMBOL},
  {"Wi-Fi", VOICE_INTENT_OPEN, UI_PLACE_WIFI},
  {"Game display mode.", VOICE_INTENT_OPEN, UI_PLACE_PLAY_GAME},
  {"simple mode", VOICE_INTENT_OPEN, UI_PLACE_PLAY_GAME},
  {"game art", VOICE_INTENT_OPEN, UI_PLACE_PLAY_GAME},
  {"snake", VOICE_INTENT_OPEN, UI_PLACE_SNAKE},
  {"play snake", VOICE_INTENT_OPEN, UI_PLACE_SNAKE},
  {"play tennis", VOICE_INTENT_OPEN, UI_PLACE_TENNIS},
  {"tennis", VOICE_INTENT_SEARCH, 0},
  {"bricks", VOICE_INTENT_OPEN, UI_PLACE_BRICKS},
  {"runner", VOICE_INTENT_OPEN, UI_PLACE_RUNNER},
  {"play runner", VOICE_INTENT_OPEN, UI_PLACE_RUNNER},
  {"mini golf", VOICE_INTENT_OPEN, UI_PLACE_GOLF},
  {"play golf", VOICE_INTENT_OPEN, UI_PLACE_GOLF},
  {"racer", VOICE_INTENT_OPEN, UI_PLACE_RACER},
  {"play racer", VOICE_INTENT_OPEN, UI_PLACE_RACER},
  {"reminders", VOICE_INTENT_OPEN, UI_PLACE_SCHEDULED},
  {"tuners", VOICE_INTENT_OPEN, UI_PLACE_SIGNAL},
  {"Favoured.", VOICE_INTENT_OPEN, UI_PLACE_FAVOURITES},
  {"favourite list", VOICE_INTENT_SUGGEST, UI_PLACE_FAVOURITES},
  {"hello", VOICE_INTENT_SEARCH, 0},
  {"bold", VOICE_INTENT_SEARCH, 0},
  {"gem", VOICE_INTENT_SEARCH, 0},
  {"grewn", VOICE_INTENT_SEARCH, 0},
  {"snack", VOICE_INTENT_SEARCH, 0},
  {"weather", VOICE_INTENT_SEARCH, 0},
  {"seven", VOICE_INTENT_TUNE, 7},
  {"nine", VOICE_INTENT_TUNE, 9},
  {"ten", VOICE_INTENT_TUNE, 10},
  {"channel seventy two", VOICE_INTENT_TUNE, 72},
  {"seven two", VOICE_INTENT_TUNE, 72},
  {"channel 55", VOICE_INTENT_NO_CHANNEL, 55},
  {"one hundred", VOICE_INTENT_NO_CHANNEL, 100},
  {"nineteen twenty three", VOICE_INTENT_SEARCH, 0},
  {"watch nine", VOICE_INTENT_TUNE, 9},
  {"Nine Perfect Strangers", VOICE_INTENT_SEARCH, 0},
  {"show me the colour settings", VOICE_INTENT_SEARCH, 0},
  {"the guide", VOICE_INTENT_OPEN, UI_PLACE_GUIDE},
  {"please open the settings", VOICE_INTENT_OPEN, UI_PLACE_SETTINGS},
  {"show me the wifi", VOICE_INTENT_OPEN, UI_PLACE_WIFI},
};

static void test_moonshine_outputs_from_the_spike(void);
static void test_channel_names_and_aliases(void);
static void test_radio(void);
static void test_channel_numbers(void);
static void test_channel_beats_title(void);
static void test_record_needs_a_unique_title(void);
static void test_watch_a_programme_on_now(void);
static void test_unmatched_text_searches(void);
static void test_screens_settings_and_volume(void);
static void test_search_lists_guide_then_recordings(void);
static void test_places_by_name(void);
static void test_misheard_on_the_box(void);
static void test_fuzzy_places_leave_channels_and_titles_alone(void);
static void test_fuzzy_places_go_to_search(void);
static void test_misheard_aliases_yield_to_titles(void);
static void test_playback_commands(void);
static void test_long_rambles_are_unclear(void);
static void test_titles_beat_places(void);
static void test_game_names_search(void);
static void test_suggestions(void);
static void test_normalise(void);
static void test_sleep_timer(void);
static void test_reminders(void);
static void test_corpus(void);
static int corpus_passes(const struct corpus_case *cases, int count);
static int corpus_case_passes(const struct corpus_case *wanted);
static void expect_sleep(const char *heard, int minutes);
static void expect_tune(const char *heard, int number);
static void expect_kind(const char *heard, enum voice_intent_kind kind);
static void expect_place(const char *heard, enum ui_place place);
static void expect(int condition, const char *test, const char *what);

int main(void) {
  test_corpus();
  test_moonshine_outputs_from_the_spike();
  test_sleep_timer();
  test_reminders();
  test_channel_names_and_aliases();
  test_radio();
  test_channel_numbers();
  test_channel_beats_title();
  test_record_needs_a_unique_title();
  test_watch_a_programme_on_now();
  test_unmatched_text_searches();
  test_screens_settings_and_volume();
  test_search_lists_guide_then_recordings();
  test_places_by_name();
  test_misheard_on_the_box();
  test_fuzzy_places_leave_channels_and_titles_alone();
  test_fuzzy_places_go_to_search();
  test_misheard_aliases_yield_to_titles();
  test_playback_commands();
  test_long_rambles_are_unclear();
  test_titles_beat_places();
  test_game_names_search();
  test_suggestions();
  test_normalise();
  if (failures) {
    printf("voice_intent_test: %d failure%s\n", failures, failures == 1 ? "" : "s");
    return 1;
  }
  printf("voice_intent_test: all passed\n");
  return 0;
}

static void test_moonshine_outputs_from_the_spike(void) {
  expect_tune("abc", 2);
  expect_tune("A B C..", 2);
  expect_tune("I b c", 2);
  expect_tune("I be see.", 2);
  expect_tune("Channel 7", 7);
  expect_place("Open recordings.", UI_PLACE_RECORDINGS);
  expect_place("What's on to night?", UI_PLACE_GUIDE_TONIGHT);
  struct voice_intent intent;
  voice_intent_match("Record Master Schiff.", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_RECORD, "Record Master Schiff", "records");
  expect(intent.programme == 0, "Record Master Schiff", "picks the next MasterChef airing");
}

static void test_radio(void) {
  expect_place("radio", UI_PLACE_RADIO);
  expect_place("Open radio.", UI_PLACE_RADIO);
  expect_place("show radio stations", UI_PLACE_RADIO);
  expect_place("radio screen", UI_PLACE_RADIO_SCREEN);
  expect_tune("triple j", 28);
  expect_tune("Triple J Unearthed", 29);
  expect_tune("double j", 200);
  expect_tune("ABC NewsRadio", 204);
}

static void test_channel_names_and_aliases(void) {
  expect_tune("SBS", 3);
  expect_tune("SBS Viceland", 31);
  expect_tune("ABC Kids", 22);
  expect_tune("ABC family", 22);
  expect_tune("seven mate", 73);
  expect_tune("seven two", 72);
  expect_tune("nine go", 93);
  expect_tune("nine gem", 92);
  expect_tune("ten peach", 11);
  expect_tune("watch ABC news please", 24);
  expect_tune("put on SBS world movies", 32);
}

static void test_channel_numbers(void) {
  expect_tune("seven", 7);
  expect_tune("channel seven", 7);
  expect_tune("channel number seventy two", 72);
  expect_tune("nine", 9);
  expect_tune("ten", 10);
  expect_tune("go to channel 22", 22);
  expect_kind("channel 55", VOICE_INTENT_NO_CHANNEL);
}

static void test_channel_beats_title(void) {
  expect_tune("watch nine", 9);
}

static void test_record_needs_a_unique_title(void) {
  struct voice_intent intent;
  voice_intent_match("record gruen", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_RECORD && intent.programme == 2, "record gruen",
    "records Gruen");
  voice_intent_match("record hard quiz", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_RECORD && intent.programme == 8, "record hard quiz",
    "skips the finished airing");
  voice_intent_match("record shaun micallef", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH, "record shaun micallef", "two shows tie: search");
  expect(!strcmp(intent.query, "shaun micallef"), "record shaun micallef", "query keeps title");
  voice_intent_match("record the weather", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH, "record the weather", "no title: search");
}

static void test_watch_a_programme_on_now(void) {
  expect_tune("watch the chase", 7);
  expect_tune("watch bluey", 22);
  expect_kind("bluey", VOICE_INTENT_SEARCH);
}

static void test_unmatched_text_searches(void) {
  struct voice_intent intent;
  voice_intent_match("Find MasterChef.", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH && !strcmp(intent.query, "masterchef"), "find",
    "searches MasterChef");
  voice_intent_match("grewn", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH && !strcmp(intent.query, "grewn"), "grewn",
    "unmatched text searches");
  expect_kind("", VOICE_INTENT_NOTHING);
  expect_kind("...", VOICE_INTENT_NOTHING);
}

static void test_screens_settings_and_volume(void) {
  expect_place("show me my recordings", UI_PLACE_RECORDINGS);
  expect_place("open the guide", UI_PLACE_GUIDE);
  expect_place("settings", UI_PLACE_SETTINGS);
  expect_kind("what's on", VOICE_INTENT_WHATS_ON);
  expect_place("what is on now", UI_PLACE_GUIDE);
  expect_kind("Subtitles on.", VOICE_INTENT_SUBTITLES_ON);
  expect_kind("turn off subtitles", VOICE_INTENT_SUBTITLES_OFF);
  expect_kind("captions on", VOICE_INTENT_SUBTITLES_ON);
  expect_kind("Volume up.", VOICE_INTENT_VOLUME_UP);
  expect_kind("louder", VOICE_INTENT_VOLUME_UP);
  expect_kind("turn it down", VOICE_INTENT_VOLUME_DOWN);
  expect_kind("mute", VOICE_INTENT_MUTE);
}

static void test_search_lists_guide_then_recordings(void) {
  struct voice_match matches[8];
  const int count = voice_intent_search("masterchef", &catalogue, matches, 8);
  expect(count == 2, "search masterchef", "one guide title and one recording");
  expect(count > 0 && matches[0].source == VOICE_MATCH_GUIDE && matches[0].index == 0,
    "search masterchef", "guide first, next airing");
  expect(count > 1 && matches[1].source == VOICE_MATCH_RECORDING && matches[1].index == 2,
    "search masterchef", "then the recording");
  expect(voice_intent_search("bluey", &catalogue, matches, 8) == 2, "search bluey",
    "Bluey and Bluey's Big Play");
  expect(voice_intent_search("zzzz", &catalogue, matches, 8) == 0, "search zzzz", "nothing");
}

static void test_places_by_name(void) {
  expect_place("Live TV", UI_PLACE_LIVE_TV);
  expect_place("go to the guide", UI_PLACE_GUIDE);
  expect_place("open recordings", UI_PLACE_RECORDINGS);
  expect_place("scheduled recordings", UI_PLACE_SCHEDULED);
  expect_place("go to status", UI_PLACE_STATUS);
  expect_place("open settings", UI_PLACE_SETTINGS);
  expect_place("help", UI_PLACE_HELP);
  expect_place("network settings", UI_PLACE_NETWORK);
  expect_place("Wi-Fi", UI_PLACE_WIFI);
  expect_place("wifi", UI_PLACE_WIFI);
  expect_place("Power and remote", UI_PLACE_POWER_AND_REMOTE);
  expect_place("TV and remote", UI_PLACE_POWER_AND_REMOTE);
  expect_place("power settings", UI_PLACE_POWER);
  expect_place("standby settings", UI_PLACE_POWER);
  expect_place("standby with the TV", UI_PLACE_STANDBY_WITH_TV);
  expect_place("standby after no use", UI_PLACE_STANDBY_AFTER);
  expect_place("TV power", UI_PLACE_TV_POWER);
  expect_place("set up the remote", UI_PLACE_REMOTE_SETUP);
  expect_place("use another remote", UI_PLACE_REMOTE_SETUP);
  expect_place("Bluetooth remote", UI_PLACE_BLUETOOTH);
  expect_place("Fetch Bluetooth remote", UI_PLACE_BLUETOOTH);
  expect_place("fetch remote", UI_PLACE_BLUETOOTH);
  expect_place("voice remote", UI_PLACE_BLUETOOTH);
  expect_place("use the TV remote", UI_PLACE_TV_REMOTE);
  expect_place("open voice search", UI_PLACE_VOICE_SEARCH);
  expect_place("channels", UI_PLACE_CHANNELS);
  expect_place("picture and sound", UI_PLACE_PICTURE_AND_SOUND);
  expect_place("logos and pictures", UI_PLACE_LOGOS);
  expect_place("subtitles settings", UI_PLACE_SUBTITLES);
  expect_place("subtitles", UI_PLACE_SUBTITLES);
  expect_place("subtitle style", UI_PLACE_SUBTITLE_STYLE);
  expect_place("recording settings", UI_PLACE_RECORDING_SETTINGS);
  expect_place("recordings settings", UI_PLACE_RECORDING_SETTINGS);
  expect_place("ad breaks", UI_PLACE_AD_BREAKS);
  expect_place("ad break detection", UI_PLACE_AD_BREAKS);
  expect_place("playback settings", UI_PLACE_PLAYBACK);
  expect_place("skip length", UI_PLACE_SKIP_LENGTH);
  expect_place("pause and rewind live TV", UI_PLACE_LIVE_PAUSE);
  expect_place("games settings", UI_PLACE_GAMES_SETTINGS);
  expect_place("kids", UI_PLACE_KIDS);
  expect_place("Kids menu.", UI_PLACE_KIDS);
  expect_place("open kids", UI_PLACE_KIDS);
  expect_place("open the kids' menu", UI_PLACE_KIDS);
  expect_place("open kids settings", UI_PLACE_KIDS_SETTINGS);
  expect_place("Go to the kids' settings", UI_PLACE_KIDS_SETTINGS);
  expect_place("kids menu settings", UI_PLACE_KIDS_SETTINGS);
  expect_place("show Kids in the menu", UI_PLACE_KIDS_SETTINGS);
  expect_place("system", UI_PLACE_SYSTEM);
  expect_place("about this box", UI_PLACE_ABOUT);
  expect_place("check for updates", UI_PLACE_UPDATES);
  expect_place("clock", UI_PLACE_CLOCK);
  expect_place("picture resolution", UI_PLACE_RESOLUTION);
  expect_place("developer", UI_PLACE_DEVELOPER);
  expect_place("ssh access", UI_PLACE_SSH_ACCESS);
  expect_place("mcp server", UI_PLACE_MCP_SERVER);
  expect_place("http api", UI_PLACE_HTTP_API);
  expect_place("web app", UI_PLACE_WEB_APP);
  expect_place("open the web app", UI_PLACE_WEB_APP);
  expect_place("signal", UI_PLACE_SIGNAL);
  expect_place("show disk space", UI_PLACE_DISK_SPACE);
  expect_place("disk health", UI_PLACE_DISK_HEALTH);
  expect_place("temperature", UI_PLACE_TEMPERATURE);
  expect_place("guide status", UI_PLACE_GUIDE_STATUS);
  expect_place("TV status", UI_PLACE_TV_STATUS);
  expect_place("box status", UI_PLACE_BOX);
  expect_place("network status", UI_PLACE_NETWORK_STATUS);
  expect_place("settings page please", UI_PLACE_SETTINGS);
}

static void test_misheard_on_the_box(void) {
  expect_place("Selling,", UI_PLACE_SETTINGS);
  expect_place("Status", UI_PLACE_STATUS);
  expect_place("Stages.", UI_PLACE_STATUS);
  expect_place("Go to stages.", UI_PLACE_STATUS);
  expect_place("Guys.", UI_PLACE_GUIDE);
  expect_place("This space.", UI_PLACE_DISK_SPACE);
  expect_place("Disc space.", UI_PLACE_DISK_SPACE);
  expect_place("Show this space.", UI_PLACE_DISK_SPACE);
  expect_place("We fee.", UI_PLACE_WIFI);
  expect_place("Subtitle.", UI_PLACE_SUBTITLES);
  expect_place("Subtitles style.", UI_PLACE_SUBTITLE_STYLE);
  expect_place("So title style.", UI_PLACE_SUBTITLE_STYLE);
  expect_place("Bluetooth remotes.", UI_PLACE_BLUETOOTH);
  expect_place("Schedule.", UI_PLACE_SCHEDULED);
  expect_place("Temperature, temperature, temperature, temperature,", UI_PLACE_TEMPERATURE);
  expect_kind("Oh, back.", VOICE_INTENT_BACK);
  expect_kind("Recall this.", VOICE_INTENT_RECORD_THIS);
}

static void test_fuzzy_places_go_to_search(void) {
  const char *test = "fuzzy place";
  struct voice_intent intent;
  voice_intent_match("Titus.", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH && intent.open_best, test, "titus searches");
  expect(!strcmp(intent.query, "titus"), test, "titus is the search");
  voice_intent_match("Settling.", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH && intent.place == UI_PLACE_SETTINGS, test,
    "settling searches with Settings in hand");
  voice_intent_match("Go to the stattus page", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH && !strcmp(intent.query, "stattus"), test,
    "openers and endings leave the search");
  expect_place("status", UI_PLACE_STATUS);
  expect_place("show status", UI_PLACE_STATUS);
  expect_place("settings", UI_PLACE_SETTINGS);
  expect_place("recording", UI_PLACE_RECORDINGS);
}

static void test_misheard_aliases_yield_to_titles(void) {
  const char *test = "misheard alias";
  static const struct voice_programme shows[] = {
    {"Selling Houses Australia", 9, NOW + HOUR, NOW + 2 * HOUR, 301},
    {"Hell's Kitchen", 9, NOW + 2 * HOUR, NOW + 3 * HOUR, 302},
  };
  const struct voice_catalogue guide = {channels, sizeof channels / sizeof *channels, shows,
    sizeof shows / sizeof *shows, recordings, 0, NOW, NULL, 0};
  struct voice_intent intent;
  voice_intent_match("Selling,", &guide, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH, test, "selling searches beside Selling Houses");
  voice_intent_match("Hell.", &guide, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH, test, "hell searches beside Hell's Kitchen");
  voice_intent_match("Settings", &guide, &intent);
  expect(intent.kind == VOICE_INTENT_OPEN && intent.place == UI_PLACE_SETTINGS, test,
    "settings still opens");
}

static void test_fuzzy_places_leave_channels_and_titles_alone(void) {
  expect_place("Statues.", UI_PLACE_STATUS);
  expect_place("Records.", UI_PLACE_RECORDINGS);
  expect_tune("seven", 7);
  expect_tune("nine", 9);
  expect_tune("ten", 10);
  expect_kind("bold", VOICE_INTENT_SEARCH);
  expect_kind("gem", VOICE_INTENT_SEARCH);
  expect_kind("bluey", VOICE_INTENT_SEARCH);
  expect_kind("selling houses", VOICE_INTENT_SEARCH);
  expect_kind("channel 55", VOICE_INTENT_NO_CHANNEL);
  expect_kind("hello", VOICE_INTENT_SEARCH);
}

static void test_playback_commands(void) {
  expect_kind("pause", VOICE_INTENT_PAUSE);
  expect_kind("Play.", VOICE_INTENT_PLAY);
  expect_kind("resume", VOICE_INTENT_PLAY);
  expect_kind("stop", VOICE_INTENT_STOP);
  expect_kind("back", VOICE_INTENT_BACK);
  expect_kind("go back", VOICE_INTENT_BACK);
  expect_kind("next channel", VOICE_INTENT_CHANNEL_UP);
  expect_kind("channel up", VOICE_INTENT_CHANNEL_UP);
  expect_kind("channel down", VOICE_INTENT_CHANNEL_DOWN);
  expect_kind("previous channel", VOICE_INTENT_CHANNEL_DOWN);
  expect_tune("channel 2", 2);
  expect_tune("two", 2);
  expect_kind("record this", VOICE_INTENT_RECORD_THIS);
  expect_kind("what's on", VOICE_INTENT_WHATS_ON);
  expect_place("what's on now", UI_PLACE_GUIDE);
  expect_place("what's on tonight", UI_PLACE_GUIDE_TONIGHT);
  expect_tune("play ABC", 2);
  expect_tune("watch bluey", 22);
}

static void test_long_rambles_are_unclear(void) {
  expect_kind("and then she said that we should all go down to the beach tomorrow",
    VOICE_INTENT_UNCLEAR);
  expect_kind("find the great australian bake off christmas at the bakery", VOICE_INTENT_SEARCH);
}

static void test_game_names_search(void) {
  static const char *const games[] = {"Thwaite", "Rex Runner GB", "Renegade Rush"};
  const struct voice_catalogue with_games = {channels, sizeof channels / sizeof *channels,
    programmes, sizeof programmes / sizeof *programmes, recordings, 0, NOW, games,
    sizeof games / sizeof *games};
  const struct {
    const char *said;
    enum voice_intent_kind kind;
    enum ui_place place;
  } cases[] = {
    {"Thwaite.", VOICE_INTENT_SEARCH, UI_PLACE_NONE},
    {"Thwate.", VOICE_INTENT_SEARCH, UI_PLACE_NONE},
    {"play thwaite", VOICE_INTENT_SEARCH, UI_PLACE_NONE},
    {"tennis", VOICE_INTENT_SEARCH, UI_PLACE_NONE},
    {"play tennis", VOICE_INTENT_OPEN, UI_PLACE_TENNIS},
    {"snake", VOICE_INTENT_OPEN, UI_PLACE_SNAKE},
    {"your games", VOICE_INTENT_OPEN, UI_PLACE_YOUR_GAMES},
    {"wifi", VOICE_INTENT_OPEN, UI_PLACE_WIFI},
    {"reboot", VOICE_INTENT_OPEN, UI_PLACE_RESTART},
  };
  for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
    struct voice_intent intent;
    voice_intent_match(cases[i].said, &with_games, &intent);
    if (intent.kind == cases[i].kind && intent.place == cases[i].place) continue;
    failures++;
    printf("FAIL games \"%s\": got kind %d place %d\n", cases[i].said, intent.kind,
      intent.place);
  }
}

static void test_titles_beat_places(void) {
  static const char *const titles[] = {
    "Austin", "Batwheels", "Supertato", "The Dish", "The Voice", "Settings Sun",
    "8 Out Of 10 Cats Does Countdown: Xmas", "James May's Shed Load Of Ideas",
    "Pokemon the Series: Ruby and Sapphire", "Taronga: Who's Who In The Zoo",
  };
  const int count = sizeof titles / sizeof *titles;
  struct voice_programme shows[16];
  for (int i = 0; i < count; i++) {
    shows[i] = (struct voice_programme){titles[i], 2, NOW + HOUR, NOW + 2 * HOUR, 200 + i};
  }
  const struct voice_catalogue guide = {channels, sizeof channels / sizeof *channels, shows,
    count, recordings, 0, NOW, NULL, 0};
  for (int i = 0; i < count; i++) {
    char watched[VOICE_INTENT_TEXT];
    snprintf(watched, sizeof watched, "watch %s", titles[i]);
    const char *said[2] = {titles[i], watched};
    for (int w = 0; w < 2; w++) {
      struct voice_intent intent;
      voice_intent_match(said[w], &guide, &intent);
      if (intent.kind == VOICE_INTENT_SEARCH || intent.kind == VOICE_INTENT_TUNE ||
        intent.kind == VOICE_INTENT_RECORD) continue;
      failures++;
      printf("FAIL title \"%s\": got kind %d place %d\n", said[w], intent.kind, intent.place);
    }
  }
  struct voice_intent intent;
  voice_intent_match("Selling,", &guide, &intent);
  expect(intent.kind == VOICE_INTENT_OPEN && intent.place == UI_PLACE_SETTINGS, "selling",
    "Settings when no title sounds like it");
}

static void test_suggestions(void) {
  static const char *const too_short[] = {"hello", "snack", "bold", "gem", "grewn", "club",
    "plug", "bye", "weather", "selling houses"};
  for (size_t i = 0; i < sizeof too_short / sizeof *too_short; i++) {
    struct voice_intent intent;
    voice_intent_match(too_short[i], &catalogue, &intent);
    expect(intent.kind != VOICE_INTENT_SUGGEST, too_short[i], "no suggestion");
  }
  struct voice_intent intent;
  voice_intent_match("favourite list", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SUGGEST && intent.place == UI_PLACE_FAVOURITES,
    "favourite list", "one extra word suggests the place");
  voice_intent_match("my favourite channel list please thanks", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SUGGEST && intent.place == UI_PLACE_FAVOURITES,
    "my favourite channel list", "fillers are dropped first");
  voice_intent_match("the favourite channel list on the box", &catalogue, &intent);
  expect(intent.kind != VOICE_INTENT_SUGGEST, "favourite channel list on the box",
    "three extra words: no suggestion");
  voice_intent_match("find favoured", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SUGGEST && intent.place == UI_PLACE_FAVOURITES,
    "find favoured", "a search with no results suggests a place");
  voice_intent_match("find bluey", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH, "find bluey", "titles found: no suggestion");
  voice_intent_match("Five hundred.", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_NO_CHANNEL && intent.channel_number == 500, "five hundred",
    "no channel 500");
  voice_intent_match("1923", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH, "1923", "a title beats a missing channel");
  voice_intent_match("channel sharing recordings", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SUGGEST && intent.place == UI_PLACE_SHARING,
    "channel sharing recordings", "words after channel still suggest");
}

static void test_normalise(void) {
  char out[VOICE_INTENT_TEXT];
  voice_intent_normalise("What’s on SBS&ABC?", out, sizeof out);
  expect(!strcmp(out, "whats on sbs and abc"), "normalise", "apostrophe and ampersand");
  voice_intent_normalise("7two 9GemHD", out, sizeof out);
  expect(!strcmp(out, "7 2 9 gemhd"), "normalise", "digits split from letters");
  voice_intent_normalise("My Favorites, the program color", out, sizeof out);
  expect(!strcmp(out, "my favourites the programme colour"), "normalise", "Australian spelling");
  voice_intent_normalise("five hundred", out, sizeof out);
  expect(!strcmp(out, "500"), "normalise", "hundreds");
  voice_intent_normalise("two hundred and seventy three", out, sizeof out);
  expect(!strcmp(out, "273"), "normalise", "hundreds, tens and ones");
  voice_intent_normalise("seven two", out, sizeof out);
  expect(!strcmp(out, "7 2"), "normalise", "separate numbers stay apart");
  expect(voice_intent_score("masterchef", "masterchef australia") >= VOICE_SCORE_ACT, "score",
    "compact prefix acts");
  expect(voice_intent_score("master schiff", "masterchef australia") >= VOICE_SCORE_CONFIRM,
    "score", "sound-alike confirms");
  expect(voice_intent_score("master schiff", "masterchef australia") < VOICE_SCORE_ACT, "score",
    "sound-alike never acts alone");
}

static void expect_tune(const char *heard, int number) {
  struct voice_intent intent;
  voice_intent_match(heard, &catalogue, &intent);
  if (intent.kind == VOICE_INTENT_TUNE && intent.channel_number == number) return;
  failures++;
  printf("FAIL \"%s\": wanted tune %d, got kind %d channel %d score %d query \"%s\"\n", heard,
    number, intent.kind, intent.channel_number, intent.score, intent.query);
}

static void expect_kind(const char *heard, enum voice_intent_kind kind) {
  struct voice_intent intent;
  voice_intent_match(heard, &catalogue, &intent);
  if (intent.kind == kind) return;
  failures++;
  printf("FAIL \"%s\": wanted kind %d, got %d (channel %d, query \"%s\")\n", heard, kind,
    intent.kind, intent.channel_number, intent.query);
}

static void expect_place(const char *heard, enum ui_place place) {
  struct voice_intent intent;
  voice_intent_match(heard, &catalogue, &intent);
  if (intent.kind == VOICE_INTENT_OPEN && intent.place == place) return;
  failures++;
  printf("FAIL \"%s\": wanted place %d, got kind %d place %d score %d query \"%s\"\n", heard,
    place, intent.kind, intent.place, intent.score, intent.query);
}

static void expect(int condition, const char *test, const char *what) {
  if (condition) return;
  failures++;
  printf("FAIL %s: %s\n", test, what);
}

static void test_sleep_timer(void) {
  expect_sleep("sleep in 30 minutes", 30);
  expect_sleep("Sleep in thirty minutes.", 30);
  expect_sleep("set the sleep timer for 90 minutes", 90);
  expect_sleep("sleep timer one hour", 60);
  expect_sleep("turn off in an hour", 60);
  expect_sleep("go to standby in two hours", 120);
  expect_sleep("sleep in an hour and a half", 90);
  expect_sleep("sleep in half an hour", 30);
  expect_sleep("sleep timer off", 0);
  expect_sleep("cancel the sleep timer", 0);
  expect_sleep("sleep timer", VOICE_SLEEP_CHOOSE);
  struct voice_intent intent;
  voice_intent_match("Sleepy Hollow", &catalogue, &intent);
  expect(intent.kind != VOICE_INTENT_SLEEP, "Sleepy Hollow", "a title, not the timer");
  voice_intent_match("turn off subtitles", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SUBTITLES_OFF, "turn off subtitles", "still subtitles");
}

static void test_reminders(void) {
  struct voice_intent intent;
  voice_intent_match("remind me about MasterChef", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_REMIND && intent.programme == 0, "remind me about MasterChef",
    "next MasterChef");
  voice_intent_match("remind me when Gruen starts", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_REMIND && intent.programme == 2, "remind me when Gruen starts",
    "Gruen");
  voice_intent_match("remind me about hard quiz", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_REMIND && intent.programme == 8, "remind me about hard quiz",
    "the airing that has not started");
  voice_intent_match("remind me about the chase", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SEARCH, "remind me about the chase", "on now: search");
  voice_intent_match("remind me about bluey", &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_REMIND && intent.programme == 4, "remind me about bluey",
    "the next Bluey programme that starts later");
}

static void test_corpus(void) {
  const int box = corpus_passes(box_transcripts,
    sizeof box_transcripts / sizeof *box_transcripts);
  const int moonshine = corpus_passes(moonshine_transcripts,
    sizeof moonshine_transcripts / sizeof *moonshine_transcripts);
  const int written = corpus_passes(written_phrases,
    sizeof written_phrases / sizeof *written_phrases);
  const int total = (int)(sizeof box_transcripts / sizeof *box_transcripts +
    sizeof moonshine_transcripts / sizeof *moonshine_transcripts +
    sizeof written_phrases / sizeof *written_phrases);
  printf("voice_intent_test: corpus %d/%d (box %d, moonshine %d, written %d)\n",
    box + moonshine + written, total, box, moonshine, written);
}

static int corpus_passes(const struct corpus_case *cases, int count) {
  int passed = 0;
  for (int i = 0; i < count; i++) {
    if (corpus_case_passes(&cases[i])) {
      passed++;
      continue;
    }
    failures++;
  }
  return passed;
}

static int corpus_case_passes(const struct corpus_case *wanted) {
  struct voice_intent intent;
  voice_intent_match(wanted->heard, &catalogue, &intent);
  int target = 0;
  if (intent.kind == VOICE_INTENT_OPEN || intent.kind == VOICE_INTENT_SUGGEST) {
    target = (int)intent.place;
  }
  if (intent.kind == VOICE_INTENT_TUNE || intent.kind == VOICE_INTENT_NO_CHANNEL) {
    target = intent.channel_number;
  }
  if (intent.kind == VOICE_INTENT_RECORD) target = intent.programme;
  if (intent.kind == VOICE_INTENT_SLEEP) target = intent.minutes;
  if (intent.kind == wanted->kind && target == wanted->target) return 1;
  printf("FAIL corpus \"%s\": wanted kind %d target %d, got kind %d target %d query \"%s\"\n",
    wanted->heard, wanted->kind, wanted->target, intent.kind, target, intent.query);
  return 0;
}

static void expect_sleep(const char *heard, int minutes) {
  struct voice_intent intent;
  voice_intent_match(heard, &catalogue, &intent);
  expect(intent.kind == VOICE_INTENT_SLEEP && intent.minutes == minutes, heard, "sleep timer");
}
