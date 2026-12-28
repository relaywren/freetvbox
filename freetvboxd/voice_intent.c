#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "voice_intent.h"

#define TOKEN_LIMIT 24
#define TOKEN_BYTES 32
#define ALIAS_LIMIT 3
#define CHANNEL_LIMIT 256
#define TITLE_LIMIT 4096
#define SHORTEST_QUERY 2
#define SCORE_EXACT 100
#define SCORE_COMPACT 95
#define SCORE_PREFIX 90
#define SCORE_COMPACT_PREFIX 88
#define SCORE_LETTERS_ALIKE 88
#define SCORE_WORD_INSIDE 80
#define SCORE_SOUNDS_ALIKE 75
#define SCORE_TYPO 70
#define SCORE_PLURAL 92
#define SCORE_LOOSE_SOUND 72
#define FUZZY_PLACE_WORDS 4
#define LOOSE_KEY_SHORTEST 3
#define UNCLEAR_WORDS 7
#define REPEATS_DROPPED 3
#define PLACE_RANK_STEP 10
#define PLACE_RANK_LEAD 20
#define SLEEP_WORDS 9
#define MINUTES_PER_HOUR 60
#define HUNDRED 100
#define SUGGEST_SHORTEST 5
#define SUGGEST_WORDS 5
#define SUGGEST_EXTRA_WORDS 2
#define SUGGEST_LEAST 60
#define SUGGEST_LEAD 5
#define SUGGEST_CONTAINED 85
#define SUGGEST_EXTRA_STEP 10

struct tokens {
  int count;
  char word[TOKEN_LIMIT][TOKEN_BYTES];
};

struct named {
  const char *word;
  int value;
};

struct place_phrase {
  const char *phrase;
  enum ui_place place;
};

struct named_kind {
  const char *phrase;
  enum voice_intent_kind kind;
};

struct spelling {
  const char *heard;
  const char *written;
};

struct channel_target {
  int number;
  char alias[ALIAS_LIMIT][VOICE_INTENT_TEXT];
  int alias_count;
};

static const struct named number_words[] = {
  {"zero", 0}, {"one", 1}, {"two", 2}, {"three", 3}, {"four", 4}, {"five", 5},
  {"six", 6}, {"seven", 7}, {"eight", 8}, {"nine", 9}, {"ten", 10}, {"eleven", 11},
  {"twelve", 12}, {"thirteen", 13}, {"fourteen", 14}, {"fifteen", 15}, {"sixteen", 16},
  {"seventeen", 17}, {"eighteen", 18}, {"nineteen", 19}, {"twenty", 20}, {"thirty", 30},
  {"forty", 40}, {"fifty", 50}, {"sixty", 60}, {"seventy", 70}, {"eighty", 80}, {"ninety", 90},
};
static const char *const letter_names[26][3] = {
  {"ay", "eh", NULL}, {"be", "bee", NULL}, {"see", "sea", "cee"}, {"dee", NULL, NULL},
  {"ee", NULL, NULL}, {"ef", "eff", NULL}, {"gee", NULL, NULL}, {"aitch", NULL, NULL},
  {"eye", NULL, NULL}, {"jay", NULL, NULL}, {"kay", NULL, NULL}, {"el", "ell", NULL},
  {"em", NULL, NULL}, {"en", NULL, NULL}, {"owe", NULL, NULL}, {"pee", NULL, NULL},
  {"queue", "cue", NULL}, {"ar", "are", NULL}, {"es", "ess", NULL}, {"tee", "tea", NULL},
  {"you", "yu", NULL}, {"vee", NULL, NULL}, {"double you", NULL, NULL}, {"ex", NULL, NULL},
  {"why", NULL, NULL}, {"zed", "zee", NULL},
};
static const struct spelling spellings[] = {
  {"favorite", "favourite"}, {"favorites", "favourites"}, {"favorited", "favourited"},
  {"faves", "favourites"}, {"favs", "favourites"}, {"color", "colour"}, {"colors", "colours"},
  {"center", "centre"}, {"theater", "theatre"}, {"program", "programme"},
  {"programs", "programmes"}, {"gray", "grey"}, {"disc", "disk"},
};
static const char *const leading_fillers[] = {
  "please", "hey", "ok", "okay", "um", "uh", "er", "oh", "so", "can you", "could you", "would you",
  "i want to", "i wanna", "id like to", "i would like to", "lets", "i want", "can i",
};
static const char *const trailing_fillers[] = {"please", "thanks", "thank you", "now please"};
static const char *const region_words[] = {
  "sydney", "melbourne", "brisbane", "adelaide", "perth", "hobart", "canberra", "darwin",
  "newcastle", "wollongong", "regional", "nsw", "vic", "qld", "sa", "wa", "tas", "act", "nt",
  "hd", "tv",
};
static const char *const watch_words[] = {
  "watch", "put on", "go to", "switch to", "change to", "tune to", "turn to", "play", "show",
};
static const char *const search_words[] = {
  "search for", "search", "find", "look for", "look up", "show me",
};

static const char *const place_openers[] = {
  "open up", "open", "go to", "goto", "show me", "show", "take me to", "bring up", "view",
  "see", "display", "check", "go into", "jump to",
};
static const char *const misheard_alone[] = {
  "records", "statues", "selling", "hell", "favoured", "title style",
};
static const char *const place_endings[] = {"page", "screen", "menu", "section", "tab", "please"};
static const struct place_phrase place_phrases[] = {
  {"live tv", UI_PLACE_LIVE_TV}, {"live", UI_PLACE_LIVE_TV}, {"tv", UI_PLACE_LIVE_TV},
  {"channel list", UI_PLACE_LIVE_TV}, {"channels list", UI_PLACE_LIVE_TV},
  {"radio guide", UI_PLACE_RADIO_GUIDE}, {"radio programmes", UI_PLACE_RADIO_GUIDE},
  {"radio screen", UI_PLACE_RADIO_SCREEN}, {"radio station list", UI_PLACE_RADIO},
  {"radio stations", UI_PLACE_RADIO}, {"radios", UI_PLACE_RADIO}, {"radio", UI_PLACE_RADIO},
  {"guide", UI_PLACE_GUIDE}, {"guys", UI_PLACE_GUIDE}, {"tv guide", UI_PLACE_GUIDE}, {"programme guide", UI_PLACE_GUIDE},
  {"program guide", UI_PLACE_GUIDE}, {"epg", UI_PLACE_GUIDE},
  {"recordings", UI_PLACE_RECORDINGS}, {"recorded shows", UI_PLACE_RECORDINGS},
  {"recorded", UI_PLACE_RECORDINGS}, {"my shows", UI_PLACE_RECORDINGS},
  {"records", UI_PLACE_RECORDINGS},
  {"scheduled", UI_PLACE_SCHEDULED}, {"scheduled recordings", UI_PLACE_SCHEDULED},
  {"schedule", UI_PLACE_SCHEDULED}, {"upcoming recordings", UI_PLACE_SCHEDULED},
  {"reminders", UI_PLACE_SCHEDULED}, {"reminder", UI_PLACE_SCHEDULED},
  {"programme reminders", UI_PLACE_SCHEDULED},
  {"status", UI_PLACE_STATUS}, {"stages", UI_PLACE_STATUS}, {"system status", UI_PLACE_STATUS}, {"health", UI_PLACE_STATUS},
  {"statues", UI_PLACE_STATUS},
  {"settings", UI_PLACE_SETTINGS}, {"setting", UI_PLACE_SETTINGS}, {"selling", UI_PLACE_SETTINGS},
  {"preferences", UI_PLACE_SETTINGS}, {"setup", UI_PLACE_SETTINGS},
  {"help", UI_PLACE_HELP}, {"hell", UI_PLACE_HELP}, {"voice help", UI_PLACE_HELP},
  {"network", UI_PLACE_NETWORK}, {"network settings", UI_PLACE_NETWORK},
  {"network symbol", UI_PLACE_NETWORK_SYMBOL}, {"network icon", UI_PLACE_NETWORK_SYMBOL},
  {"always show network symbol", UI_PLACE_NETWORK_SYMBOL},
  {"ip address", UI_PLACE_IP_ADDRESS}, {"fixed address", UI_PLACE_IP_ADDRESS},
  {"static address", UI_PLACE_IP_ADDRESS}, {"fixed ip address", UI_PLACE_IP_ADDRESS},
  {"static ip address", UI_PLACE_IP_ADDRESS},
  {"network indicator", UI_PLACE_NETWORK_SYMBOL}, {"wifi symbol", UI_PLACE_NETWORK_SYMBOL},
  {"wifi icon", UI_PLACE_NETWORK_SYMBOL}, {"ethernet symbol", UI_PLACE_NETWORK_SYMBOL},
  {"ethernet icon", UI_PLACE_NETWORK_SYMBOL}, {"connection symbol", UI_PLACE_NETWORK_SYMBOL},
  {"internet", UI_PLACE_NETWORK}, {"internet settings", UI_PLACE_NETWORK},
  {"wifi", UI_PLACE_WIFI}, {"we fee", UI_PLACE_WIFI}, {"wifi settings", UI_PLACE_WIFI}, {"wifi network", UI_PLACE_WIFI},
  {"wifi networks", UI_PLACE_WIFI}, {"wireless", UI_PLACE_WIFI}, {"wifi password", UI_PLACE_WIFI},
  {"power and remote", UI_PLACE_POWER_AND_REMOTE},
  {"power and remote settings", UI_PLACE_POWER_AND_REMOTE},
  {"tv and remote", UI_PLACE_POWER_AND_REMOTE}, {"tv settings", UI_PLACE_POWER_AND_REMOTE},
  {"remote settings", UI_PLACE_POWER_AND_REMOTE},
  {"power settings", UI_PLACE_POWER}, {"standby settings", UI_PLACE_POWER},
  {"standby with the tv", UI_PLACE_STANDBY_WITH_TV},
  {"standby after no use", UI_PLACE_STANDBY_AFTER},
  {"tv power", UI_PLACE_TV_POWER}, {"turn the tv on and off", UI_PLACE_TV_POWER},
  {"remote setup", UI_PLACE_REMOTE_SETUP}, {"remote set up", UI_PLACE_REMOTE_SETUP},
  {"set up the remote", UI_PLACE_REMOTE_SETUP}, {"set up remote", UI_PLACE_REMOTE_SETUP},
  {"learn the remote", UI_PLACE_REMOTE_SETUP}, {"remote", UI_PLACE_REMOTE_SETUP},
  {"use another remote", UI_PLACE_REMOTE_SETUP}, {"another remote", UI_PLACE_REMOTE_SETUP},
  {"other remote", UI_PLACE_REMOTE_SETUP},
  {"use the tv remote", UI_PLACE_TV_REMOTE}, {"tv remote", UI_PLACE_TV_REMOTE},
  {"bluetooth remote", UI_PLACE_BLUETOOTH}, {"bluetooth", UI_PLACE_BLUETOOTH},
  {"pair a remote", UI_PLACE_BLUETOOTH}, {"pair remote", UI_PLACE_BLUETOOTH},
  {"pair the remote", UI_PLACE_BLUETOOTH}, {"voice remote", UI_PLACE_BLUETOOTH},
  {"fetch remote", UI_PLACE_BLUETOOTH}, {"fetch bluetooth remote", UI_PLACE_BLUETOOTH},
  {"voice search", UI_PLACE_VOICE_SEARCH}, {"voice search settings", UI_PLACE_VOICE_SEARCH},
  {"voice settings", UI_PLACE_VOICE_SEARCH}, {"voice", UI_PLACE_VOICE_SEARCH},
  {"channels", UI_PLACE_CHANNELS}, {"channel settings", UI_PLACE_CHANNELS},
  {"favourites", UI_PLACE_FAVOURITES}, {"favourite", UI_PLACE_FAVOURITES},
  {"favoured", UI_PLACE_FAVOURITES},
  {"favourite channels", UI_PLACE_FAVOURITES}, {"favourite channel", UI_PLACE_FAVOURITES},
  {"choose favourites", UI_PLACE_FAVOURITES}, {"choose favourite channels", UI_PLACE_FAVOURITES},
  {"pick favourites", UI_PLACE_FAVOURITES}, {"edit favourites", UI_PLACE_FAVOURITES},
  {"favourites settings", UI_PLACE_FAVOURITES},
  {"favourite radio stations", UI_PLACE_FAVOURITE_STATIONS},
  {"favourite radio station", UI_PLACE_FAVOURITE_STATIONS},
  {"favourite stations", UI_PLACE_FAVOURITE_STATIONS},
  {"favourite station", UI_PLACE_FAVOURITE_STATIONS},
  {"radio favourites", UI_PLACE_FAVOURITE_STATIONS},
  {"choose favourite stations", UI_PLACE_FAVOURITE_STATIONS},
  {"shown in radio", UI_PLACE_SHOWN_STATIONS}, {"show in radio", UI_PLACE_SHOWN_STATIONS},
  {"shown in live tv and guide", UI_PLACE_SHOWN_CHANNELS},
  {"show in live tv and guide", UI_PLACE_SHOWN_CHANNELS},
  {"in live tv and guide", UI_PLACE_SHOWN_CHANNELS},
  {"favourites filter", UI_PLACE_SHOWN_CHANNELS}, {"channel filter", UI_PLACE_SHOWN_CHANNELS},
  {"hd and sd", UI_PLACE_HD_AND_SD}, {"hd and sd channels", UI_PLACE_HD_AND_SD},
  {"hd channels", UI_PLACE_HD_AND_SD}, {"sd channels", UI_PLACE_HD_AND_SD},
  {"hd only", UI_PLACE_HD_AND_SD}, {"sd only", UI_PLACE_HD_AND_SD},
  {"picture and sound", UI_PLACE_PICTURE_AND_SOUND},
  {"picture and sound settings", UI_PLACE_PICTURE_AND_SOUND},
  {"logos and pictures", UI_PLACE_LOGOS}, {"logos", UI_PLACE_LOGOS},
  {"channel logos", UI_PLACE_LOGOS}, {"programme pictures", UI_PLACE_LOGOS},
  {"program pictures", UI_PLACE_LOGOS},
  {"subtitles and audio", UI_PLACE_SUBTITLES}, {"subtitles", UI_PLACE_SUBTITLES},
  {"subtitle", UI_PLACE_SUBTITLES}, {"subtitles settings", UI_PLACE_SUBTITLES},
  {"subtitle settings", UI_PLACE_SUBTITLES}, {"captions", UI_PLACE_SUBTITLES},
  {"caption settings", UI_PLACE_SUBTITLES}, {"captions settings", UI_PLACE_SUBTITLES},
  {"audio description", UI_PLACE_SUBTITLES}, {"closed captions", UI_PLACE_SUBTITLES},
  {"subtitle style", UI_PLACE_SUBTITLE_STYLE}, {"subtitles style", UI_PLACE_SUBTITLE_STYLE},
  {"subtitle size", UI_PLACE_SUBTITLE_STYLE}, {"so title style", UI_PLACE_SUBTITLE_STYLE},
  {"title style", UI_PLACE_SUBTITLE_STYLE}, {"caption style", UI_PLACE_SUBTITLE_STYLE},
  {"subtitle colour", UI_PLACE_SUBTITLE_STYLE}, {"subtitles colour", UI_PLACE_SUBTITLE_STYLE},
  {"subtitle background", UI_PLACE_SUBTITLE_STYLE},
  {"screensaver", UI_PLACE_SCREENSAVER}, {"screensaver settings", UI_PLACE_SCREENSAVER},
  {"screen burn", UI_PLACE_SCREENSAVER},
  {"screensaver start after", UI_PLACE_SCREENSAVER_START},
  {"screensaver time", UI_PLACE_SCREENSAVER_START},
  {"preview screensaver", UI_PLACE_SCREENSAVER_PREVIEW},
  {"preview the screensaver", UI_PLACE_SCREENSAVER_PREVIEW},
  {"screensaver preview", UI_PLACE_SCREENSAVER_PREVIEW},
  {"start the screensaver", UI_PLACE_SCREENSAVER_PREVIEW},
  {"start screensaver", UI_PLACE_SCREENSAVER_PREVIEW},
  {"corner goals", UI_PLACE_CORNER_GOALS}, {"corner goal", UI_PLACE_CORNER_GOALS},
  {"screensaver goals", UI_PLACE_CORNER_GOALS}, {"screensaver confetti", UI_PLACE_CORNER_GOALS},
  {"sleep timer settings", UI_PLACE_SLEEP_TIMER},
  {"recording settings", UI_PLACE_RECORDING_SETTINGS},
  {"recordings settings", UI_PLACE_RECORDING_SETTINGS},
  {"extra recording time", UI_PLACE_EXTRA_TIME}, {"recording padding", UI_PLACE_EXTRA_TIME},
  {"episodes to keep", UI_PLACE_KEEP_EPISODES}, {"keep episodes", UI_PLACE_KEEP_EPISODES},
  {"watchlist", UI_PLACE_RECORD_WHEN_SHOWN}, {"my watchlist", UI_PLACE_RECORD_WHEN_SHOWN},
  {"watch list", UI_PLACE_RECORD_WHEN_SHOWN},
  {"watchlist channels", UI_PLACE_WATCH_CHANNELS},
  {"record when it appears", UI_PLACE_RECORD_WHEN_SHOWN},
  {"remote buttons", UI_PLACE_REMOTE_BUTTONS}, {"netflix button", UI_PLACE_REMOTE_BUTTONS},
  {"apps button", UI_PLACE_REMOTE_BUTTONS}, {"shortcut buttons", UI_PLACE_REMOTE_BUTTONS},
  {"ad breaks", UI_PLACE_AD_BREAKS}, {"ad break detection", UI_PLACE_AD_BREAKS},
  {"find ad breaks", UI_PLACE_AD_BREAKS}, {"ad break settings", UI_PLACE_AD_BREAKS},
  {"playback", UI_PLACE_PLAYBACK}, {"playback settings", UI_PLACE_PLAYBACK},
  {"skip length", UI_PLACE_SKIP_LENGTH}, {"skip settings", UI_PLACE_SKIP_LENGTH},
  {"pause and rewind live tv", UI_PLACE_LIVE_PAUSE}, {"live pause", UI_PLACE_LIVE_PAUSE},
  {"games settings", UI_PLACE_GAMES_SETTINGS}, {"game settings", UI_PLACE_GAMES_SETTINGS},
  {"games setting", UI_PLACE_GAMES_SETTINGS},
  {"kids", UI_PLACE_KIDS}, {"kids menu", UI_PLACE_KIDS}, {"open kids", UI_PLACE_KIDS},
  {"open kids menu", UI_PLACE_KIDS}, {"open the kids menu", UI_PLACE_KIDS},
  {"open kids settings", UI_PLACE_KIDS_SETTINGS},
  {"kids settings", UI_PLACE_KIDS_SETTINGS}, {"kids setting", UI_PLACE_KIDS_SETTINGS},
  {"kids menu settings", UI_PLACE_KIDS_SETTINGS}, {"kids lock", UI_PLACE_KIDS_SETTINGS},
  {"kids bedtime", UI_PLACE_KIDS_SETTINGS}, {"kids in the menu", UI_PLACE_KIDS_SETTINGS},
  {"show kids in the menu", UI_PLACE_KIDS_SETTINGS},
  {"system", UI_PLACE_SYSTEM}, {"system settings", UI_PLACE_SYSTEM},
  {"about", UI_PLACE_ABOUT}, {"about this box", UI_PLACE_ABOUT},
  {"about freetvbox", UI_PLACE_ABOUT}, {"about free tv box", UI_PLACE_ABOUT},
  {"version", UI_PLACE_ABOUT}, {"software version", UI_PLACE_ABOUT},
  {"updates", UI_PLACE_UPDATES}, {"update", UI_PLACE_UPDATES},
  {"check for updates", UI_PLACE_UPDATES}, {"check for an update", UI_PLACE_UPDATES},
  {"software update", UI_PLACE_UPDATES}, {"software updates", UI_PLACE_UPDATES},
  {"clock", UI_PLACE_CLOCK}, {"clock settings", UI_PLACE_CLOCK},
  {"time format", UI_PLACE_CLOCK}, {"24 hour clock", UI_PLACE_CLOCK},
  {"picture resolution", UI_PLACE_RESOLUTION}, {"resolution", UI_PLACE_RESOLUTION},
  {"screen resolution", UI_PLACE_RESOLUTION}, {"display resolution", UI_PLACE_RESOLUTION},
  {"surround sound", UI_PLACE_SURROUND_SOUND}, {"dolby", UI_PLACE_SURROUND_SOUND},
  {"dolby sound", UI_PLACE_SURROUND_SOUND},
  {"sound bar", UI_PLACE_SURROUND_SOUND}, {"soundbar", UI_PLACE_SURROUND_SOUND},
  {"ssh access", UI_PLACE_SSH_ACCESS}, {"ssh", UI_PLACE_SSH_ACCESS},
  {"s s h access", UI_PLACE_SSH_ACCESS}, {"s s h", UI_PLACE_SSH_ACCESS},
  {"mcp server", UI_PLACE_MCP_SERVER}, {"mcp", UI_PLACE_MCP_SERVER},
  {"m c p server", UI_PLACE_MCP_SERVER}, {"m c p", UI_PLACE_MCP_SERVER},
  {"ai apps", UI_PLACE_MCP_SERVER}, {"http api", UI_PLACE_HTTP_API},
  {"api", UI_PLACE_HTTP_API}, {"a p i", UI_PLACE_HTTP_API},
  {"developer", UI_PLACE_DEVELOPER}, {"developer settings", UI_PLACE_DEVELOPER},
  {"games in the menu", UI_PLACE_GAMES_MENU}, {"show games in the menu", UI_PLACE_GAMES_MENU},
  {"games", UI_PLACE_GAMES}, {"game", UI_PLACE_GAMES}, {"play a game", UI_PLACE_GAMES},
  {"freetvbox games", UI_PLACE_GAMES}, {"your games", UI_PLACE_YOUR_GAMES},
  {"my games", UI_PLACE_YOUR_GAMES}, {"add your own games", UI_PLACE_ADD_GAMES},
  {"add games", UI_PLACE_ADD_GAMES}, {"game pad", UI_PLACE_GAME_PAD},
  {"pair a game pad", UI_PLACE_GAME_PAD}, {"game controller", UI_PLACE_GAME_PAD},
  {"menu sounds", UI_PLACE_MENU_SOUNDS},
  {"game sounds", UI_PLACE_MENU_SOUNDS},
  {"menu title", UI_PLACE_MENU_TITLE}, {"change the menu title", UI_PLACE_MENU_TITLE},
  {"custom title", UI_PLACE_MENU_TITLE}, {"greeting", UI_PLACE_MENU_TITLE},
  {"menu greeting", UI_PLACE_MENU_TITLE}, {"name the box", UI_PLACE_MENU_TITLE},
  {"box name", UI_PLACE_MENU_TITLE}, {"rename the box", UI_PLACE_MENU_TITLE},
  {"fade the menu title to grey", UI_PLACE_MENU_TITLE_FADE},
  {"fade the menu title", UI_PLACE_MENU_TITLE_FADE}, {"fade the title", UI_PLACE_MENU_TITLE_FADE},
  {"menu title colour", UI_PLACE_MENU_TITLE_FADE}, {"menu title color", UI_PLACE_MENU_TITLE_FADE},
  {"picture size", UI_PLACE_GAME_PICTURE_SIZE}, {"fill the screen", UI_PLACE_GAME_PICTURE_SIZE},
  {"sharp pixels", UI_PLACE_GAME_PICTURE_SIZE},
  {"background effects", UI_PLACE_GAME_BACKDROP},
  {"show background effects", UI_PLACE_GAME_BACKDROP},
  {"game music", UI_PLACE_PLAY_GAME}, {"music in games", UI_PLACE_PLAY_GAME},
  {"play music in games", UI_PLACE_PLAY_GAME},
  {"game display mode", UI_PLACE_PLAY_GAME}, {"games display mode", UI_PLACE_PLAY_GAME},
  {"game display", UI_PLACE_PLAY_GAME}, {"simple mode", UI_PLACE_PLAY_GAME},
  {"detailed mode", UI_PLACE_PLAY_GAME}, {"simple games", UI_PLACE_PLAY_GAME},
  {"game art", UI_PLACE_PLAY_GAME}, {"voice and crowd sounds", UI_PLACE_PLAY_GAME},
  {"crowd sounds", UI_PLACE_PLAY_GAME}, {"announcer voice", UI_PLACE_PLAY_GAME},
  {"announcer", UI_PLACE_PLAY_GAME}, {"game difficulty", UI_PLACE_PLAY_GAME},
  {"difficulty", UI_PLACE_PLAY_GAME}, {"easy mode", UI_PLACE_PLAY_GAME},
  {"hard mode", UI_PLACE_PLAY_GAME}, {"free play", UI_PLACE_PLAY_GAME},
  {"allow free play", UI_PLACE_GAMES_FREE_PLAY},
  {"snake", UI_PLACE_SNAKE}, {"play snake", UI_PLACE_SNAKE}, {"snake game", UI_PLACE_SNAKE},
  {"tennis", UI_PLACE_TENNIS}, {"play tennis", UI_PLACE_TENNIS},
  {"tennis game", UI_PLACE_TENNIS},
  {"bricks", UI_PLACE_BRICKS}, {"play bricks", UI_PLACE_BRICKS}, {"bricks game", UI_PLACE_BRICKS},
  {"runner", UI_PLACE_RUNNER}, {"play runner", UI_PLACE_RUNNER}, {"runner game", UI_PLACE_RUNNER},
  {"mini golf", UI_PLACE_GOLF}, {"golf", UI_PLACE_GOLF}, {"play golf", UI_PLACE_GOLF},
  {"play mini golf", UI_PLACE_GOLF}, {"golf game", UI_PLACE_GOLF},
  {"racer", UI_PLACE_RACER}, {"play racer", UI_PLACE_RACER}, {"racer game", UI_PLACE_RACER},
  {"web app", UI_PLACE_WEB_APP}, {"web address", UI_PLACE_WEB_APP},
  {"phone remote", UI_PLACE_WEB_APP}, {"use my phone as a remote", UI_PLACE_WEB_APP},
  {"share recordings", UI_PLACE_SHARING}, {"recording sharing", UI_PLACE_SHARING},
  {"share with other devices", UI_PLACE_SHARING},
  {"dlna", UI_PLACE_SHARING},
  {"signal", UI_PLACE_SIGNAL}, {"signal strength", UI_PLACE_SIGNAL},
  {"reception", UI_PLACE_SIGNAL}, {"tv signal", UI_PLACE_SIGNAL},
  {"tuners", UI_PLACE_SIGNAL}, {"tuner", UI_PLACE_SIGNAL},
  {"disk space", UI_PLACE_DISK_SPACE}, {"disc space", UI_PLACE_DISK_SPACE},
  {"this space", UI_PLACE_DISK_SPACE}, {"storage", UI_PLACE_DISK_SPACE},
  {"free space", UI_PLACE_DISK_SPACE}, {"space", UI_PLACE_DISK_SPACE},
  {"disk", UI_PLACE_DISK_SPACE}, {"storage space", UI_PLACE_DISK_SPACE},
  {"disk health", UI_PLACE_DISK_HEALTH}, {"hard drive", UI_PLACE_DISK_HEALTH},
  {"drive health", UI_PLACE_DISK_HEALTH}, {"hard disk", UI_PLACE_DISK_HEALTH},
  {"temperature", UI_PLACE_TEMPERATURE}, {"temperatures", UI_PLACE_TEMPERATURE},
  {"guide status", UI_PLACE_GUIDE_STATUS}, {"guide update", UI_PLACE_UPDATE_GUIDE},
  {"update the guide", UI_PLACE_UPDATE_GUIDE}, {"update guide", UI_PLACE_UPDATE_GUIDE},
  {"refresh guide", UI_PLACE_UPDATE_GUIDE}, {"refresh the guide", UI_PLACE_UPDATE_GUIDE},
  {"tv status", UI_PLACE_TV_STATUS}, {"tv connection", UI_PLACE_TV_STATUS},
  {"box", UI_PLACE_BOX}, {"box status", UI_PLACE_BOX}, {"this box", UI_PLACE_BOX},
  {"restart and reset", UI_PLACE_RESTART}, {"reset settings", UI_PLACE_RESTART},
  {"radio settings", UI_PLACE_RADIO_SETTINGS}, {"show radio in the menu", UI_PLACE_RADIO_SETTINGS},
  {"picture settings", UI_PLACE_PICTURE}, {"sound settings", UI_PLACE_SOUND},
  {"disk space settings", UI_PLACE_RECORDING_SPACE},
  {"keep deleted recordings", UI_PLACE_RECORDING_SPACE},
  {"make room for new recordings", UI_PLACE_RECORDING_SPACE},
  {"auto delete watched recordings", UI_PLACE_RECORDING_SPACE},
  {"reboot", UI_PLACE_RESTART}, {"restart", UI_PLACE_RESTART},
  {"restart the box", UI_PLACE_RESTART}, {"restart freetvbox", UI_PLACE_RESTART},
  {"network status", UI_PLACE_NETWORK_STATUS}, {"internet connection", UI_PLACE_NETWORK_STATUS},
  {"connection", UI_PLACE_NETWORK_STATUS}, {"wifi status", UI_PLACE_NETWORK_STATUS},
};
static const struct named_kind channel_filter_phrases[] = {
  {"show favourites", VOICE_INTENT_FAVOURITES_ONLY},
  {"show my favourites", VOICE_INTENT_FAVOURITES_ONLY},
  {"show favourite channels", VOICE_INTENT_FAVOURITES_ONLY},
  {"show my favourite channels", VOICE_INTENT_FAVOURITES_ONLY},
  {"show only favourites", VOICE_INTENT_FAVOURITES_ONLY},
  {"show favourites only", VOICE_INTENT_FAVOURITES_ONLY},
  {"show just favourites", VOICE_INTENT_FAVOURITES_ONLY},
  {"favourites only", VOICE_INTENT_FAVOURITES_ONLY},
  {"only favourites", VOICE_INTENT_FAVOURITES_ONLY},
  {"just favourites", VOICE_INTENT_FAVOURITES_ONLY},
  {"show all channels", VOICE_INTENT_ALL_CHANNELS},
  {"show all the channels", VOICE_INTENT_ALL_CHANNELS},
  {"show every channel", VOICE_INTENT_ALL_CHANNELS},
  {"all channels", VOICE_INTENT_ALL_CHANNELS},
  {"every channel", VOICE_INTENT_ALL_CHANNELS},
};
static const struct named_kind playback_phrases[] = {
  {"pause", VOICE_INTENT_PAUSE}, {"pause it", VOICE_INTENT_PAUSE},
  {"pause this", VOICE_INTENT_PAUSE}, {"pause tv", VOICE_INTENT_PAUSE},
  {"hold on", VOICE_INTENT_PAUSE},
  {"play", VOICE_INTENT_PLAY}, {"play it", VOICE_INTENT_PLAY}, {"resume", VOICE_INTENT_PLAY},
  {"keep playing", VOICE_INTENT_PLAY}, {"continue", VOICE_INTENT_PLAY},
  {"unpause", VOICE_INTENT_PLAY}, {"play again", VOICE_INTENT_PLAY},
  {"stop", VOICE_INTENT_STOP}, {"stop it", VOICE_INTENT_STOP},
  {"stop watching", VOICE_INTENT_STOP}, {"stop playing", VOICE_INTENT_STOP},
  {"stop tv", VOICE_INTENT_STOP}, {"stop this", VOICE_INTENT_STOP},
  {"back", VOICE_INTENT_BACK}, {"go back", VOICE_INTENT_BACK},
  {"next channel", VOICE_INTENT_CHANNEL_UP}, {"channel up", VOICE_INTENT_CHANNEL_UP},
  {"up a channel", VOICE_INTENT_CHANNEL_UP}, {"channel plus", VOICE_INTENT_CHANNEL_UP},
  {"previous channel", VOICE_INTENT_CHANNEL_DOWN}, {"channel down", VOICE_INTENT_CHANNEL_DOWN},
  {"down a channel", VOICE_INTENT_CHANNEL_DOWN}, {"last channel", VOICE_INTENT_CHANNEL_DOWN},
  {"channel minus", VOICE_INTENT_CHANNEL_DOWN},
  {"record this", VOICE_INTENT_RECORD_THIS}, {"record it", VOICE_INTENT_RECORD_THIS},
  {"recall this", VOICE_INTENT_RECORD_THIS},
  {"record this show", VOICE_INTENT_RECORD_THIS},
  {"record this programme", VOICE_INTENT_RECORD_THIS},
  {"record this program", VOICE_INTENT_RECORD_THIS},
  {"record", VOICE_INTENT_RECORD_THIS}, {"record now", VOICE_INTENT_RECORD_THIS},
};

static struct channel_target targets[CHANNEL_LIMIT];
static int target_count;

static void build_targets(const struct voice_catalogue *catalogue);
static void channel_aliases(const char *name, struct channel_target *target);
static void without_region_words(const char *text, char *out, size_t size);
static int best_channel(const char *query, int *score);
static int best_title_on_now(const char *query, const struct voice_catalogue *catalogue,
  int *score);
static int best_programme(const char *query, const struct voice_catalogue *catalogue, int *score,
  int upcoming_only);
static int next_airing(const struct voice_catalogue *catalogue, const char *title,
  int upcoming_only);
static int counts(const struct voice_programme *programme, int64_t now, int upcoming_only);
static int match_sleep(const char *text, int *minutes);
static int sleep_phrase(const char *text);
static int sleep_minutes(const char *text);
static int spoken_count(const char *word);
static int match_remind(const char *text, const struct voice_catalogue *catalogue,
  struct voice_intent *out);
static int channel_exists(const struct voice_catalogue *catalogue, int number);
static int is_number(const char *text, int *value);
static int match_volume(const char *text);
static int match_subtitles(const char *text);
static int match_playback(const char *text);
static int match_channel_filter(const char *text);
static int place_yields_to_titles(enum ui_place place, const char *text);
static int game_place(enum ui_place place);
static int missing_channel(const char *heard, const struct voice_catalogue *catalogue,
  const char *wanted, struct voice_intent *out);
static enum ui_place suggest_place(const char *text, int *score);
static int misheard_alone_phrase(const char *phrase);
static int suggest_score(const char *query, const char *phrase);
static int contained_score(const char *query, const char *phrase);
static int word_matches(const char *heard, const char *wanted);
static void spoken_words(const char *heard, char *out, size_t size);
static void apply_spellings(struct tokens *tokens);
static int tens_and_ones(struct tokens *tokens, int at, int value);
static void collapse_double(const char *text, char *out, size_t size);
static int best_title_score(const char *query, const struct voice_catalogue *catalogue);
static int match_whats_on(const char *text, struct voice_intent *out);
static enum ui_place match_place(const char *text, int fuzzy, int *score);
static const char *place_words(const char *text, char *out, size_t size);
static int place_rank(const char *query, const char *phrase, int fuzzy);
static int place_score(const char *query, const char *phrase, int fuzzy);
static void loose_key(const char *compacted, char *out, size_t size);
static int same_but_plural(const char *a, const char *b);
static const char *after_any(const char *text, const char *const *prefixes, size_t count);
static const char *after(const char *text, const char *prefix);
static void title_key(const char *title, char *out, size_t size);
static void tokenise(const char *text, struct tokens *out);
static void join_numbers(struct tokens *tokens);
static void join_spoken_time(struct tokens *tokens);
static void join_letters(struct tokens *tokens);
static int letter_of(const char *word);
static int number_of(const char *word);
static void drop_fillers(char *text);
static void drop_repeats(char *text);
static void remove_token(struct tokens *tokens, int index);
static void join_tokens(const struct tokens *tokens, char *out, size_t size);
static void compact(const char *text, char *out, size_t size);
static void sound_key(const char *compacted, char *out, size_t size);
static int letters_alike(const char *a, const char *b);
static int word_count(const char *text);
static void first_words(const char *text, int words, char *out, size_t size);
static int typo_distance(const char *a, const char *b);
static int allowed_typos(size_t length);
static int ends_with(const char *text, const char *suffix);
static int word_in(const char *text, const char *word);

void voice_intent_match(const char *heard, const struct voice_catalogue *catalogue,
  struct voice_intent *out) {
  memset(out, 0, sizeof *out);
  out->programme = -1;
  char text[VOICE_INTENT_TEXT];
  voice_intent_normalise(heard, text, sizeof text);
  drop_fillers(text);
  drop_repeats(text);
  snprintf(out->query, sizeof out->query, "%s", text);
  if (!text[0]) return;
  build_targets(catalogue);
  const int volume = match_volume(text);
  if (volume) {
    out->kind = (enum voice_intent_kind)volume;
    return;
  }
  const int subtitles = match_subtitles(text);
  if (subtitles) {
    out->kind = (enum voice_intent_kind)subtitles;
    return;
  }
  const int playback = match_playback(text);
  if (playback) {
    out->kind = (enum voice_intent_kind)playback;
    return;
  }
  if (match_sleep(text, &out->minutes)) {
    out->kind = VOICE_INTENT_SLEEP;
    return;
  }
  if (match_remind(text, catalogue, out)) return;
  if (match_whats_on(text, out)) return;
  const int channel_filter = match_channel_filter(text);
  if (channel_filter) {
    out->kind = (enum voice_intent_kind)channel_filter;
    return;
  }
  int place_score_found = 0;
  const enum ui_place exact_place = match_place(text, 0, &place_score_found);
  if (exact_place != UI_PLACE_NONE &&
    best_title_score(text, catalogue) < place_yields_to_titles(exact_place, text)) {
    out->kind = VOICE_INTENT_OPEN;
    out->place = exact_place;
    out->score = place_score_found;
    return;
  }
  const char *record = after(text, "record");
  if (record && *record) {
    snprintf(out->query, sizeof out->query, "%s", record);
    const int programme = best_programme(record, catalogue, &out->score, 0);
    out->kind = programme >= 0 ? VOICE_INTENT_RECORD : VOICE_INTENT_SEARCH;
    out->programme = programme;
    return;
  }
  const char *search = after_any(text, search_words, sizeof search_words / sizeof *search_words);
  if (search && *search) {
    snprintf(out->query, sizeof out->query, "%s", search);
    struct voice_match found;
    const enum ui_place suggested = voice_intent_search(search, catalogue, &found, 1)
      ? UI_PLACE_NONE
      : suggest_place(search, &out->score);
    out->kind = suggested != UI_PLACE_NONE ? VOICE_INTENT_SUGGEST : VOICE_INTENT_SEARCH;
    out->place = suggested;
    return;
  }
  const char *watch = after_any(text, watch_words, sizeof watch_words / sizeof *watch_words);
  const char *wanted = watch && *watch ? watch : text;
  const char *channel_number_text = after(wanted, "channel number");
  if (!channel_number_text) channel_number_text = after(wanted, "channel");
  int number;
  char plain_number[VOICE_INTENT_TEXT];
  without_region_words(channel_number_text ? channel_number_text : wanted, plain_number,
    sizeof plain_number);
  if (is_number(plain_number, &number) && channel_exists(catalogue, number)) {
    out->kind = VOICE_INTENT_TUNE;
    out->channel_number = number;
    out->score = SCORE_EXACT;
    return;
  }
  if (channel_number_text && *channel_number_text) wanted = channel_number_text;
  snprintf(out->query, sizeof out->query, "%s", wanted);
  int score = 0;
  const int channel = best_channel(wanted, &score);
  if (channel >= 0) {
    out->kind = VOICE_INTENT_TUNE;
    out->channel_number = channel;
    out->score = score;
    return;
  }
  const enum ui_place fuzzy_place = match_place(text, 1, &score);
  const int title_heard = best_title_score(text, catalogue) >= VOICE_SCORE_CONFIRM ||
    best_title_score(wanted, catalogue) >= VOICE_SCORE_CONFIRM;
  if (fuzzy_place != UI_PLACE_NONE && !title_heard) {
    out->place = fuzzy_place;
    out->score = score;
    if (score >= VOICE_SCORE_ACT) {
      out->kind = VOICE_INTENT_OPEN;
      return;
    }
    place_words(text, out->query, sizeof out->query);
    out->kind = VOICE_INTENT_SEARCH;
    out->open_best = 1;
    return;
  }
  const int on_now = watch ? best_title_on_now(wanted, catalogue, &score) : -1;
  if (on_now >= 0) {
    out->kind = VOICE_INTENT_TUNE;
    out->channel_number = catalogue->programmes[on_now].channel_number;
    out->programme = on_now;
    out->score = score;
    return;
  }
  if (missing_channel(heard, catalogue, wanted, out)) return;
  struct voice_match found;
  const int found_titles = voice_intent_search(wanted, catalogue, &found, 1);
  const enum ui_place suggested = found_titles ? UI_PLACE_NONE : suggest_place(text, &score);
  if (suggested != UI_PLACE_NONE) {
    out->kind = VOICE_INTENT_SUGGEST;
    out->place = suggested;
    out->score = score;
    return;
  }
  const int rambling = word_count(text) >= UNCLEAR_WORDS && !search && !found_titles;
  out->kind = rambling ? VOICE_INTENT_UNCLEAR : VOICE_INTENT_SEARCH;
  out->open_best = !rambling;
}

int voice_intent_search(const char *query, const struct voice_catalogue *catalogue,
  struct voice_match *matches, int limit) {
  char wanted[VOICE_INTENT_TEXT];
  char normal[VOICE_INTENT_TEXT];
  voice_intent_normalise(query, normal, sizeof normal);
  drop_fillers(normal);
  title_key(normal, wanted, sizeof wanted);
  int count = 0;
  static char seen[TITLE_LIMIT][VOICE_INTENT_TEXT];
  int seen_count = 0;
  for (int i = 0; i < catalogue->programme_count && count < limit; i++) {
    const struct voice_programme *programme = &catalogue->programmes[i];
    if (programme->stop <= catalogue->now) continue;
    char key[VOICE_INTENT_TEXT];
    title_key(programme->title, key, sizeof key);
    const int score = voice_intent_score(wanted, key);
    if (score < VOICE_SCORE_SEARCH) continue;
    int known = 0;
    for (int j = 0; j < seen_count && !known; j++) known = !strcmp(seen[j], key);
    if (known) continue;
    if (seen_count < TITLE_LIMIT) snprintf(seen[seen_count++], VOICE_INTENT_TEXT, "%s", key);
    const int airing = next_airing(catalogue, key, 0);
    matches[count++] = (struct voice_match){VOICE_MATCH_GUIDE, airing, score};
  }
  for (int i = 0; i < catalogue->recording_count && count < limit; i++) {
    char key[VOICE_INTENT_TEXT];
    title_key(catalogue->recordings[i], key, sizeof key);
    const int score = voice_intent_score(wanted, key);
    if (score >= VOICE_SCORE_SEARCH) {
      matches[count++] = (struct voice_match){VOICE_MATCH_RECORDING, i, score};
    }
  }
  for (int i = 0; i < catalogue->other_title_count && count < limit; i++) {
    char key[VOICE_INTENT_TEXT];
    title_key(catalogue->other_titles[i], key, sizeof key);
    const int score = voice_intent_score(wanted, key);
    if (score >= VOICE_SCORE_SEARCH) {
      matches[count++] = (struct voice_match){VOICE_MATCH_OTHER, i, score};
    }
  }
  for (int i = 1; i < count; i++) {
    const struct voice_match moving = matches[i];
    int j = i - 1;
    while (j >= 0 && (matches[j].score < moving.score ||
      (matches[j].score == moving.score && matches[j].source > moving.source))) {
      matches[j + 1] = matches[j];
      j--;
    }
    matches[j + 1] = moving;
  }
  return count;
}

void voice_intent_normalise(const char *text, char *out, size_t size) {
  struct tokens tokens;
  tokenise(text, &tokens);
  apply_spellings(&tokens);
  join_numbers(&tokens);
  join_spoken_time(&tokens);
  join_letters(&tokens);
  join_tokens(&tokens, out, size);
}

int voice_intent_score(const char *query, const char *name) {
  if (strlen(query) < SHORTEST_QUERY || !name[0]) return 0;
  if (!strcmp(query, name)) return SCORE_EXACT;
  char query_compact[VOICE_INTENT_TEXT];
  char name_compact[VOICE_INTENT_TEXT];
  compact(query, query_compact, sizeof query_compact);
  compact(name, name_compact, sizeof name_compact);
  if (!strcmp(query_compact, name_compact)) return SCORE_COMPACT;
  const size_t query_length = strlen(query);
  if (!strncmp(name, query, query_length) && name[query_length] == ' ') return SCORE_PREFIX;
  if (strlen(query_compact) >= 4 &&
    !strncmp(name_compact, query_compact, strlen(query_compact))) return SCORE_COMPACT_PREFIX;
  if (letters_alike(query, name)) return SCORE_LETTERS_ALIKE;
  if (strlen(query_compact) >= 4) {
    char spaced[VOICE_INTENT_TEXT + 2];
    snprintf(spaced, sizeof spaced, " %s", name);
    char needle[VOICE_INTENT_TEXT + 2];
    snprintf(needle, sizeof needle, " %s", query);
    const char *found = strstr(spaced, needle);
    const char end = found ? found[strlen(needle)] : 0;
    if (found && (end == ' ' || end == 0)) return SCORE_WORD_INSIDE;
  }
  if (strlen(query_compact) < 4) return 0;
  char query_sound[VOICE_INTENT_TEXT];
  sound_key(query_compact, query_sound, sizeof query_sound);
  int best = 0;
  const int words = word_count(name);
  for (int used = 1; used <= words; used++) {
    char part[VOICE_INTENT_TEXT];
    char part_compact[VOICE_INTENT_TEXT];
    char part_sound[VOICE_INTENT_TEXT];
    first_words(name, used, part, sizeof part);
    compact(part, part_compact, sizeof part_compact);
    sound_key(part_compact, part_sound, sizeof part_sound);
    if (strlen(query_sound) >= 3 && !strcmp(query_sound, part_sound)) return SCORE_SOUNDS_ALIKE;
    const size_t longer = strlen(query_compact) > strlen(part_compact)
      ? strlen(query_compact)
      : strlen(part_compact);
    if (typo_distance(query_compact, part_compact) <= allowed_typos(longer)) best = SCORE_TYPO;
  }
  return best;
}

void voice_intent_title_key(const char *title, char *out, size_t size) {
  title_key(title, out, size);
}

const char *voice_intent_place_phrase(int index, enum ui_place *place) {
  const int count = (int)(sizeof place_phrases / sizeof *place_phrases);
  if (index < 0 || index >= count) return NULL;
  *place = place_phrases[index].place;
  return place_phrases[index].phrase;
}

static void build_targets(const struct voice_catalogue *catalogue) {
  target_count = 0;
  for (int i = 0; i < catalogue->channel_count && target_count < CHANNEL_LIMIT; i++) {
    struct channel_target target = {.number = catalogue->channels[i].number};
    channel_aliases(catalogue->channels[i].name, &target);
    if (!target.alias_count) continue;
    int duplicate = 0;
    for (int j = 0; j < target_count && !duplicate; j++) {
      duplicate = !strcmp(targets[j].alias[0], target.alias[0]);
    }
    if (!duplicate) targets[target_count++] = target;
  }
}

static void channel_aliases(const char *name, struct channel_target *target) {
  char copy[VOICE_INTENT_TEXT];
  snprintf(copy, sizeof copy, "%s", name);
  for (char *part = strtok(copy, "/"); part && target->alias_count < ALIAS_LIMIT;
    part = strtok(NULL, "/")) {
    struct tokens tokens;
    char normal[VOICE_INTENT_TEXT];
    voice_intent_normalise(part, normal, sizeof normal);
    tokenise(normal, &tokens);
    for (int i = tokens.count - 1; i >= 0; i--) {
      char *word = tokens.word[i];
      const size_t length = strlen(word);
      if (length > 3 && (ends_with(word, "hd") || ends_with(word, "tv"))) word[length - 2] = 0;
      for (size_t r = 0; r < sizeof region_words / sizeof *region_words; r++) {
        if (tokens.count > 1 && !strcmp(word, region_words[r])) {
          remove_token(&tokens, i);
          break;
        }
      }
    }
    char *alias = target->alias[target->alias_count];
    join_tokens(&tokens, alias, VOICE_INTENT_TEXT);
    if (!alias[0]) continue;
    target->alias_count++;
    if (tokens.count > 1 && !strcmp(tokens.word[tokens.count - 1], "1") &&
      target->alias_count < ALIAS_LIMIT) {
      tokens.count--;
      join_tokens(&tokens, target->alias[target->alias_count++], VOICE_INTENT_TEXT);
    }
  }
}

static void without_region_words(const char *text, char *out, size_t size) {
  struct channel_target target = {0};
  channel_aliases(text, &target);
  snprintf(out, size, "%s", target.alias_count ? target.alias[0] : text);
}

static int best_channel(const char *query, int *score) {
  int best = -1;
  int best_score = 0;
  int runner_up = 0;
  for (int i = 0; i < target_count; i++) {
    int top = 0;
    for (int a = 0; a < targets[i].alias_count; a++) {
      const int scored = voice_intent_score(query, targets[i].alias[a]);
      if (scored > top) top = scored;
    }
    if (top > best_score) {
      runner_up = best_score;
      best_score = top;
      best = i;
    } else if (top > runner_up) {
      runner_up = top;
    }
  }
  *score = best_score;
  if (best < 0 || best_score < VOICE_SCORE_ACT || best_score - runner_up < VOICE_SCORE_LEAD) {
    return -1;
  }
  return targets[best].number;
}

static int best_title_on_now(const char *query, const struct voice_catalogue *catalogue,
  int *score) {
  char wanted[VOICE_INTENT_TEXT];
  title_key(query, wanted, sizeof wanted);
  int best = -1;
  int best_score = 0;
  int runner_up = 0;
  char best_key[VOICE_INTENT_TEXT] = "";
  for (int i = 0; i < catalogue->programme_count; i++) {
    const struct voice_programme *programme = &catalogue->programmes[i];
    if (programme->start > catalogue->now || programme->stop <= catalogue->now) continue;
    char key[VOICE_INTENT_TEXT];
    title_key(programme->title, key, sizeof key);
    const int scored = voice_intent_score(wanted, key);
    if (scored > best_score) {
      if (strcmp(key, best_key)) runner_up = best_score;
      best_score = scored;
      best = i;
      snprintf(best_key, sizeof best_key, "%s", key);
    } else if (scored > runner_up && strcmp(key, best_key)) {
      runner_up = scored;
    }
  }
  *score = best_score;
  if (best < 0 || best_score < VOICE_SCORE_ACT || best_score - runner_up < VOICE_SCORE_LEAD) {
    return -1;
  }
  return best;
}

static int best_programme(const char *query, const struct voice_catalogue *catalogue, int *score,
  int upcoming_only) {
  char wanted[VOICE_INTENT_TEXT];
  title_key(query, wanted, sizeof wanted);
  int best_score = 0;
  int runner_up = 0;
  char best_key[VOICE_INTENT_TEXT] = "";
  for (int i = 0; i < catalogue->programme_count; i++) {
    const struct voice_programme *programme = &catalogue->programmes[i];
    if (!counts(programme, catalogue->now, upcoming_only)) continue;
    char key[VOICE_INTENT_TEXT];
    title_key(programme->title, key, sizeof key);
    if (!strcmp(key, best_key)) continue;
    const int scored = voice_intent_score(wanted, key);
    if (scored > best_score) {
      runner_up = best_score;
      best_score = scored;
      snprintf(best_key, sizeof best_key, "%s", key);
    } else if (scored > runner_up) {
      runner_up = scored;
    }
  }
  *score = best_score;
  if (best_score < VOICE_SCORE_CONFIRM || best_score - runner_up < VOICE_SCORE_LEAD) return -1;
  return next_airing(catalogue, best_key, upcoming_only);
}

static int next_airing(const struct voice_catalogue *catalogue, const char *title,
  int upcoming_only) {
  int best = -1;
  for (int i = 0; i < catalogue->programme_count; i++) {
    const struct voice_programme *programme = &catalogue->programmes[i];
    if (!counts(programme, catalogue->now, upcoming_only)) continue;
    char key[VOICE_INTENT_TEXT];
    title_key(programme->title, key, sizeof key);
    if (strcmp(key, title)) continue;
    if (best < 0 || programme->start < catalogue->programmes[best].start) best = i;
  }
  return best;
}

static int counts(const struct voice_programme *programme, int64_t now, int upcoming_only) {
  return upcoming_only ? programme->start > now : programme->stop > now;
}

static int match_sleep(const char *text, int *minutes) {
  if (!sleep_phrase(text) || word_count(text) > SLEEP_WORDS) return 0;
  if (word_in(text, "settings") || word_in(text, "setting")) return 0;
  const int asked = sleep_minutes(text);
  const int cancelling = word_in(text, "off") || word_in(text, "cancel") || word_in(text, "stop");
  if (asked > 0) *minutes = asked;
  else if (cancelling && word_in(text, "sleep")) *minutes = 0;
  else if (word_in(text, "sleep")) *minutes = VOICE_SLEEP_CHOOSE;
  else return 0;
  return 1;
}

static int sleep_phrase(const char *text) {
  static const char *const openers[] = {
    "turn off in", "switch off in", "standby in", "go to standby in", "turn the tv off in",
    "turn tv off in", "go to sleep in",
  };
  if (word_in(text, "sleep") && (word_in(text, "timer") || word_in(text, "in") ||
    !strcmp(text, "sleep"))) return 1;
  return after_any(text, openers, sizeof openers / sizeof *openers) != NULL;
}

static int sleep_minutes(const char *text) {
  if (strstr(text, "hour and a half") || strstr(text, "1 and a half hour")) return 90;
  if (strstr(text, "half an hour") || strstr(text, "half hour")) return 30;
  struct tokens tokens;
  tokenise(text, &tokens);
  for (int i = 0; i + 1 < tokens.count; i++) {
    const int value = spoken_count(tokens.word[i]);
    const char *unit = tokens.word[i + 1];
    if (value <= 0) continue;
    if (!strncmp(unit, "min", 3)) return value;
    if (!strncmp(unit, "hour", 4)) return value * MINUTES_PER_HOUR;
  }
  return 0;
}

static int spoken_count(const char *word) {
  int value = 0;
  if (is_number(word, &value)) return value;
  return !strcmp(word, "an") || !strcmp(word, "a");
}

static int match_remind(const char *text, const struct voice_catalogue *catalogue,
  struct voice_intent *out) {
  static const char *const openers[] = {
    "remind me about", "remind me when", "remind me of", "remind me to watch", "remind me for",
    "remind me",
  };
  static const char *const endings[] = {
    " starts", " is on", " comes on", " begins", " is starting",
  };
  const char *rest = after_any(text, openers, sizeof openers / sizeof *openers);
  if (!rest || !*rest) return 0;
  char wanted[VOICE_INTENT_TEXT];
  snprintf(wanted, sizeof wanted, "%s", rest);
  for (size_t i = 0; i < sizeof endings / sizeof *endings; i++) {
    if (ends_with(wanted, endings[i])) wanted[strlen(wanted) - strlen(endings[i])] = 0;
  }
  snprintf(out->query, sizeof out->query, "%s", wanted);
  out->programme = best_programme(wanted, catalogue, &out->score, 1);
  out->kind = out->programme >= 0 ? VOICE_INTENT_REMIND : VOICE_INTENT_SEARCH;
  return 1;
}

static int channel_exists(const struct voice_catalogue *catalogue, int number) {
  for (int i = 0; i < catalogue->channel_count; i++) {
    if (catalogue->channels[i].number == number) return 1;
  }
  return 0;
}

static int is_number(const char *text, int *value) {
  if (!text || !*text) return 0;
  for (const char *at = text; *at; at++) if (!isdigit((unsigned char)*at)) return 0;
  *value = atoi(text);
  return 1;
}

static int match_volume(const char *text) {
  static const char *const up[] = {
    "volume up", "turn it up", "turn up the volume", "turn the volume up", "louder", "turn up",
    "volume louder",
  };
  static const char *const down[] = {
    "volume down", "turn it down", "turn down the volume", "turn the volume down", "quieter",
    "softer", "turn down", "volume quieter",
  };
  static const char *const mute[] = {"mute", "unmute", "volume off", "mute the sound", "sound off"};
  for (size_t i = 0; i < sizeof up / sizeof *up; i++) {
    if (!strcmp(text, up[i])) return VOICE_INTENT_VOLUME_UP;
  }
  for (size_t i = 0; i < sizeof down / sizeof *down; i++) {
    if (!strcmp(text, down[i])) return VOICE_INTENT_VOLUME_DOWN;
  }
  for (size_t i = 0; i < sizeof mute / sizeof *mute; i++) {
    if (!strcmp(text, mute[i])) return VOICE_INTENT_MUTE;
  }
  return 0;
}

static int match_subtitles(const char *text) {
  const int named = word_in(text, "subtitles") || word_in(text, "subtitle") ||
    word_in(text, "captions");
  if (!named || word_count(text) > 4) return 0;
  if (word_in(text, "on")) return VOICE_INTENT_SUBTITLES_ON;
  if (word_in(text, "off")) return VOICE_INTENT_SUBTITLES_OFF;
  return 0;
}

static int best_title_score(const char *query, const struct voice_catalogue *catalogue) {
  char wanted[VOICE_INTENT_TEXT];
  title_key(query, wanted, sizeof wanted);
  int best = 0;
  for (int i = 0; i < catalogue->programme_count; i++) {
    if (catalogue->programmes[i].stop <= catalogue->now) continue;
    char key[VOICE_INTENT_TEXT];
    title_key(catalogue->programmes[i].title, key, sizeof key);
    const int scored = voice_intent_score(wanted, key);
    if (scored > best) best = scored;
  }
  for (int i = 0; i < catalogue->recording_count; i++) {
    char key[VOICE_INTENT_TEXT];
    title_key(catalogue->recordings[i], key, sizeof key);
    const int scored = voice_intent_score(wanted, key);
    if (scored > best) best = scored;
  }
  for (int i = 0; i < catalogue->other_title_count; i++) {
    char key[VOICE_INTENT_TEXT];
    title_key(catalogue->other_titles[i], key, sizeof key);
    const int scored = voice_intent_score(wanted, key);
    if (scored > best) best = scored;
  }
  return best;
}

static int match_playback(const char *text) {
  for (size_t i = 0; i < sizeof playback_phrases / sizeof *playback_phrases; i++) {
    if (!strcmp(text, playback_phrases[i].phrase)) return playback_phrases[i].kind;
  }
  return 0;
}

static int match_channel_filter(const char *text) {
  for (size_t i = 0; i < sizeof channel_filter_phrases / sizeof *channel_filter_phrases; i++) {
    if (!strcmp(text, channel_filter_phrases[i].phrase)) return channel_filter_phrases[i].kind;
  }
  return 0;
}

static int place_yields_to_titles(enum ui_place place, const char *text) {
  if (game_place(place)) return VOICE_SCORE_SEARCH;
  char words[VOICE_INTENT_TEXT];
  char once[VOICE_INTENT_TEXT];
  place_words(text, words, sizeof words);
  collapse_double(words, once, sizeof once);
  return misheard_alone_phrase(once) ? VOICE_SCORE_CONFIRM : SCORE_COMPACT;
}

static int game_place(enum ui_place place) {
  return place == UI_PLACE_GAMES || place == UI_PLACE_SNAKE || place == UI_PLACE_TENNIS ||
    place == UI_PLACE_BRICKS || place == UI_PLACE_RUNNER ||
    place == UI_PLACE_GOLF || place == UI_PLACE_RACER;
}

static int missing_channel(const char *heard, const struct voice_catalogue *catalogue,
  const char *wanted, struct voice_intent *out) {
  int number;
  if (!is_number(wanted, &number) || channel_exists(catalogue, number)) return 0;
  struct voice_match found;
  if (voice_intent_search(wanted, catalogue, &found, 1)) return 0;
  char words[VOICE_INTENT_TEXT];
  spoken_words(heard, words, sizeof words);
  int score = 0;
  const enum ui_place suggested = suggest_place(words, &score);
  out->kind = suggested != UI_PLACE_NONE ? VOICE_INTENT_SUGGEST : VOICE_INTENT_NO_CHANNEL;
  out->place = suggested;
  out->channel_number = number;
  out->score = score;
  return 1;
}

static enum ui_place suggest_place(const char *text, int *score) {
  char words[VOICE_INTENT_TEXT];
  char once[VOICE_INTENT_TEXT];
  place_words(text, words, sizeof words);
  collapse_double(words, once, sizeof once);
  *score = 0;
  if (word_count(once) > SUGGEST_WORDS || strpbrk(once, "0123456789")) return UI_PLACE_NONE;
  enum ui_place best = UI_PLACE_NONE;
  int runner_up = 0;
  for (size_t i = 0; i < sizeof place_phrases / sizeof *place_phrases; i++) {
    if (misheard_alone_phrase(place_phrases[i].phrase)) continue;
    const int scored = suggest_score(once, place_phrases[i].phrase);
    if (!scored) continue;
    if (place_phrases[i].place == best) {
      if (scored > *score) *score = scored;
      continue;
    }
    if (scored > *score) {
      runner_up = *score;
      *score = scored;
      best = place_phrases[i].place;
    } else if (scored > runner_up) {
      runner_up = scored;
    }
  }
  if (*score < SUGGEST_LEAST || *score - runner_up < SUGGEST_LEAD) return UI_PLACE_NONE;
  return best;
}

static int misheard_alone_phrase(const char *phrase) {
  for (size_t i = 0; i < sizeof misheard_alone / sizeof *misheard_alone; i++) {
    if (!strcmp(phrase, misheard_alone[i])) return 1;
  }
  return 0;
}

static int suggest_score(const char *query, const char *phrase) {
  char query_compact[VOICE_INTENT_TEXT];
  char phrase_compact[VOICE_INTENT_TEXT];
  compact(query, query_compact, sizeof query_compact);
  compact(phrase, phrase_compact, sizeof phrase_compact);
  const int query_length = (int)strlen(query_compact);
  const int phrase_length = (int)strlen(phrase_compact);
  if (query_length < SUGGEST_SHORTEST || phrase_length < SUGGEST_SHORTEST) return 0;
  const int longer = query_length > phrase_length ? query_length : phrase_length;
  const int distance = typo_distance(query_compact, phrase_compact);
  const int typed = distance <= longer / 3 ? 100 - 100 * distance / longer : 0;
  const int contained = contained_score(query, phrase);
  return typed > contained ? typed : contained;
}

static int contained_score(const char *query, const char *phrase) {
  struct tokens heard;
  struct tokens wanted;
  tokenise(query, &heard);
  tokenise(phrase, &wanted);
  const int extra = heard.count - wanted.count;
  if (extra < 1 || extra > SUGGEST_EXTRA_WORDS) return 0;
  int used = 0;
  for (int w = 0; w < wanted.count; w++) {
    int found = 0;
    for (int h = 0; h < heard.count && !found; h++) {
      if (used & (1 << h) || !word_matches(heard.word[h], wanted.word[w])) continue;
      used |= 1 << h;
      found = 1;
    }
    if (!found) return 0;
  }
  return SUGGEST_CONTAINED - SUGGEST_EXTRA_STEP * extra;
}

static int word_matches(const char *heard, const char *wanted) {
  if (!strcmp(heard, wanted)) return 1;
  if (strlen(wanted) < SUGGEST_SHORTEST) return 0;
  return same_but_plural(heard, wanted) || typo_distance(heard, wanted) <= 1;
}

static void spoken_words(const char *heard, char *out, size_t size) {
  struct tokens tokens;
  tokenise(heard, &tokens);
  apply_spellings(&tokens);
  join_tokens(&tokens, out, size);
  drop_fillers(out);
}

static int match_whats_on(const char *text, struct voice_intent *out) {
  const char *rest = after(text, "whats on");
  if (!rest) rest = after(text, "what is on");
  if (!rest) rest = after(text, "whats playing");
  if (!rest) return 0;
  out->place = UI_PLACE_GUIDE;
  if (word_in(rest, "tonight")) out->place = UI_PLACE_GUIDE_TONIGHT;
  const int here = !*rest || !strcmp(rest, "here") || !strcmp(rest, "this channel") ||
    !strcmp(rest, "this") || !strcmp(rest, "at the moment");
  out->kind = here ? VOICE_INTENT_WHATS_ON : VOICE_INTENT_OPEN;
  return 1;
}

static enum ui_place match_place(const char *text, int fuzzy, int *score) {
  char words[VOICE_INTENT_TEXT];
  char once[VOICE_INTENT_TEXT];
  place_words(text, words, sizeof words);
  collapse_double(words, once, sizeof once);
  const char *candidates[3] = {text, words, once};
  if (fuzzy && word_count(candidates[1]) > FUZZY_PLACE_WORDS) return UI_PLACE_NONE;
  enum ui_place best = UI_PLACE_NONE;
  int best_score = 0;
  int runner_up = 0;
  for (size_t i = 0; i < sizeof place_phrases / sizeof *place_phrases; i++) {
    if (fuzzy && game_place(place_phrases[i].place)) continue;
    int top = 0;
    for (int c = 0; c < 3; c++) {
      const int scored = place_rank(candidates[c], place_phrases[i].phrase, fuzzy);
      if (scored > top) top = scored;
    }
    if (!top) continue;
    if (place_phrases[i].place == best) {
      if (top > best_score) best_score = top;
      continue;
    }
    if (top > best_score) {
      runner_up = best_score;
      best_score = top;
      best = place_phrases[i].place;
    } else if (top > runner_up) {
      runner_up = top;
    }
  }
  *score = best_score / PLACE_RANK_STEP;
  const int needed = fuzzy ? SCORE_TYPO : SCORE_COMPACT;
  if (best == UI_PLACE_NONE || *score < needed) return UI_PLACE_NONE;
  if (fuzzy && best_score - runner_up < PLACE_RANK_LEAD) return UI_PLACE_NONE;
  return best;
}

static int place_rank(const char *query, const char *phrase, int fuzzy) {
  const int scored = place_score(query, phrase, fuzzy);
  if (!scored) return 0;
  char query_compact[VOICE_INTENT_TEXT];
  char phrase_compact[VOICE_INTENT_TEXT];
  compact(query, query_compact, sizeof query_compact);
  compact(phrase, phrase_compact, sizeof phrase_compact);
  int distance = typo_distance(query_compact, phrase_compact);
  if (distance >= PLACE_RANK_STEP) distance = PLACE_RANK_STEP - 1;
  return scored * PLACE_RANK_STEP + PLACE_RANK_STEP - 1 - distance;
}

static const char *place_words(const char *text, char *out, size_t size) {
  const char *rest = after_any(text, place_openers, sizeof place_openers / sizeof *place_openers);
  if (!rest || !*rest) rest = text;
  for (const char *const *word = (const char *const[]){"my", "the", "me", NULL}; *word; word++) {
    const char *without = after(rest, *word);
    if (without && *without) rest = without;
  }
  snprintf(out, size, "%s", rest);
  for (size_t i = 0; i < sizeof place_endings / sizeof *place_endings; i++) {
    char suffix[TOKEN_BYTES + 2];
    snprintf(suffix, sizeof suffix, " %s", place_endings[i]);
    if (ends_with(out, suffix) && strlen(out) > strlen(suffix)) out[strlen(out) - strlen(suffix)] = 0;
  }
  return out;
}

static int place_score(const char *query, const char *phrase, int fuzzy) {
  if (!strcmp(query, phrase)) return SCORE_EXACT;
  char query_compact[VOICE_INTENT_TEXT];
  char phrase_compact[VOICE_INTENT_TEXT];
  compact(query, query_compact, sizeof query_compact);
  compact(phrase, phrase_compact, sizeof phrase_compact);
  if (!strcmp(query_compact, phrase_compact)) return SCORE_COMPACT;
  if (!fuzzy || strpbrk(query_compact, "0123456789")) return 0;
  if (same_but_plural(query_compact, phrase_compact)) return SCORE_PLURAL;
  if (strlen(query_compact) < 4 || strlen(phrase_compact) < 4) return 0;
  char query_sound[VOICE_INTENT_TEXT];
  char phrase_sound[VOICE_INTENT_TEXT];
  sound_key(query_compact, query_sound, sizeof query_sound);
  sound_key(phrase_compact, phrase_sound, sizeof phrase_sound);
  if (strlen(query_sound) >= 3 && !strcmp(query_sound, phrase_sound)) return SCORE_SOUNDS_ALIKE;
  loose_key(query_compact, query_sound, sizeof query_sound);
  loose_key(phrase_compact, phrase_sound, sizeof phrase_sound);
  if (strlen(query_sound) >= LOOSE_KEY_SHORTEST && !strcmp(query_sound, phrase_sound)) {
    return SCORE_LOOSE_SOUND;
  }
  const size_t longer = strlen(query_compact) > strlen(phrase_compact)
    ? strlen(query_compact)
    : strlen(phrase_compact);
  return typo_distance(query_compact, phrase_compact) <= allowed_typos(longer) ? SCORE_TYPO : 0;
}

static void loose_key(const char *compacted, char *out, size_t size) {
  static const char *const groups[][2] = {
    {"ng", "N"}, {"nk", "N"}, {"th", "T"}, {"sh", "S"}, {"ch", "S"}, {"ph", "F"}, {"wh", ""},
    {"ck", "K"}, {"qu", "K"}, {"x", "KS"}, {"t", "T"}, {"d", "T"}, {"l", "T"}, {"r", "T"},
    {"n", "N"}, {"m", "N"}, {"s", "S"}, {"z", "S"}, {"c", "K"}, {"k", "K"}, {"g", "K"},
    {"q", "K"}, {"p", "P"}, {"b", "P"}, {"f", "F"}, {"v", "F"},
  };
  char spelt[VOICE_INTENT_TEXT * 2] = "";
  size_t used = 0;
  for (const char *at = compacted; *at && used + 3 < sizeof spelt;) {
    int swapped = 0;
    for (size_t i = 0; i < sizeof groups / sizeof *groups && !swapped; i++) {
      const size_t length = strlen(groups[i][0]);
      if (strncmp(at, groups[i][0], length)) continue;
      used += (size_t)snprintf(spelt + used, sizeof spelt - used, "%s", groups[i][1]);
      at += length;
      swapped = 1;
    }
    if (!swapped) {
      if (used && spelt[used - 1] != '.') spelt[used++] = '.';
      at++;
    }
    spelt[used] = 0;
  }
  size_t kept = 0;
  for (size_t i = 0; spelt[i] && kept + 1 < size; i++) {
    if (kept && out[kept - 1] == spelt[i]) continue;
    out[kept++] = spelt[i];
  }
  out[kept] = 0;
  size_t written = 0;
  for (size_t i = 0; out[i]; i++) if (out[i] != '.') out[written++] = out[i];
  if (written > 1 && out[written - 1] == 'S') written--;
  out[written] = 0;
}

static int same_but_plural(const char *a, const char *b) {
  const size_t a_length = strlen(a);
  const size_t b_length = strlen(b);
  if (a_length < 4 || b_length < 4) return 0;
  if (a_length + 1 == b_length && b[a_length] == 's') return !strncmp(a, b, a_length);
  if (b_length + 1 == a_length && a[b_length] == 's') return !strncmp(a, b, b_length);
  return 0;
}

static const char *after_any(const char *text, const char *const *prefixes, size_t count) {
  for (size_t i = 0; i < count; i++) {
    const char *rest = after(text, prefixes[i]);
    if (rest) return rest;
  }
  return NULL;
}

static const char *after(const char *text, const char *prefix) {
  const size_t length = strlen(prefix);
  if (strncmp(text, prefix, length)) return NULL;
  if (text[length] == 0) return text + length;
  return text[length] == ' ' ? text + length + 1 : NULL;
}

static void title_key(const char *title, char *out, size_t size) {
  char normal[VOICE_INTENT_TEXT];
  voice_intent_normalise(title, normal, sizeof normal);
  const char *rest = after(normal, "the");
  snprintf(out, size, "%s", rest && *rest ? rest : normal);
}

static void tokenise(const char *text, struct tokens *out) {
  out->count = 0;
  int used = 0;
  int previous_kind = 0;
  for (const unsigned char *at = (const unsigned char *)text;; at++) {
    const int c = *at;
    const int kind = isdigit(c) ? 1 : isalpha(c) ? 2 : 0;
    const int apostrophe = c == '\'' || (c == 0xe2 && at[1] == 0x80 && at[2] == 0x99);
    if (apostrophe) {
      if (c == 0xe2) at += 2;
      continue;
    }
    const int boundary = !kind || (used && kind != previous_kind);
    if (boundary && used && out->count < TOKEN_LIMIT) {
      out->word[out->count][used] = 0;
      out->count++;
      used = 0;
    }
    if (!c) break;
    if (c == '&' && out->count < TOKEN_LIMIT) {
      snprintf(out->word[out->count++], TOKEN_BYTES, "and");
      continue;
    }
    if (kind && out->count < TOKEN_LIMIT && used < TOKEN_BYTES - 1) {
      out->word[out->count][used++] = (char)tolower(c);
    }
    previous_kind = kind;
  }
}

static void join_numbers(struct tokens *tokens) {
  for (int i = 0; i < tokens->count; i++) {
    const int value = number_of(tokens->word[i]);
    if (value < 0) continue;
    int total = tens_and_ones(tokens, i, value);
    const int hundreds = total > 0 && total < 10 && i + 1 < tokens->count &&
      !strcmp(tokens->word[i + 1], "hundred");
    if (hundreds) {
      remove_token(tokens, i + 1);
      total *= HUNDRED;
      const int joined = i + 2 < tokens->count && !strcmp(tokens->word[i + 1], "and") &&
        number_of(tokens->word[i + 2]) > 0;
      if (joined) remove_token(tokens, i + 1);
      const int rest = i + 1 < tokens->count ? number_of(tokens->word[i + 1]) : -1;
      if (rest > 0) {
        total += tens_and_ones(tokens, i + 1, rest);
        remove_token(tokens, i + 1);
      }
    }
    snprintf(tokens->word[i], TOKEN_BYTES, "%d", total);
  }
}

static int tens_and_ones(struct tokens *tokens, int at, int value) {
  if (value < 20 || value % 10 || at + 1 >= tokens->count) return value;
  const int ones = number_of(tokens->word[at + 1]);
  if (ones <= 0 || ones >= 10) return value;
  remove_token(tokens, at + 1);
  return value + ones;
}

static void apply_spellings(struct tokens *tokens) {
  for (int i = 0; i < tokens->count; i++) {
    for (size_t s = 0; s < sizeof spellings / sizeof *spellings; s++) {
      if (strcmp(tokens->word[i], spellings[s].heard)) continue;
      snprintf(tokens->word[i], TOKEN_BYTES, "%s", spellings[s].written);
      break;
    }
  }
}

static void collapse_double(const char *text, char *out, size_t size) {
  struct tokens tokens;
  tokenise(text, &tokens);
  const int half = tokens.count / 2;
  int doubled = half > 0 && tokens.count % 2 == 0;
  for (int i = 0; i < half && doubled; i++) {
    doubled = !strcmp(tokens.word[i], tokens.word[i + half]);
  }
  if (doubled) tokens.count = half;
  join_tokens(&tokens, out, size);
}

static void join_spoken_time(struct tokens *tokens) {
  for (int i = 0; i + 1 < tokens->count; i++) {
    if (strcmp(tokens->word[i], "to")) continue;
    const char *next = tokens->word[i + 1];
    if (strcmp(next, "night") && strcmp(next, "day") && strcmp(next, "morrow")) continue;
    char joined[TOKEN_BYTES];
    snprintf(joined, sizeof joined, "to%s", next);
    snprintf(tokens->word[i], TOKEN_BYTES, "%s", joined);
    remove_token(tokens, i + 1);
  }
}

static void join_letters(struct tokens *tokens) {
  for (int i = 0; i < tokens->count; i++) {
    int end = i;
    int single = 0;
    while (end < tokens->count && letter_of(tokens->word[end])) {
      single |= strlen(tokens->word[end]) == 1;
      end++;
    }
    if (end - i < 2 || !single) continue;
    char letters[TOKEN_BYTES] = "";
    for (int j = i; j < end && j - i < TOKEN_BYTES - 1; j++) {
      letters[j - i] = (char)letter_of(tokens->word[j]);
      letters[j - i + 1] = 0;
    }
    snprintf(tokens->word[i], TOKEN_BYTES, "%s", letters);
    for (int j = end - 1; j > i; j--) remove_token(tokens, j);
  }
}

static int letter_of(const char *word) {
  if (strlen(word) == 1 && isalpha((unsigned char)word[0])) return word[0];
  for (int letter = 0; letter < 26; letter++) {
    for (int n = 0; n < 3 && letter_names[letter][n]; n++) {
      if (!strcmp(word, letter_names[letter][n])) return 'a' + letter;
    }
  }
  return 0;
}

static int number_of(const char *word) {
  for (size_t i = 0; i < sizeof number_words / sizeof *number_words; i++) {
    if (!strcmp(word, number_words[i].word)) return number_words[i].value;
  }
  return -1;
}

static void drop_fillers(char *text) {
  for (int changed = 1; changed;) {
    changed = 0;
    for (size_t i = 0; i < sizeof leading_fillers / sizeof *leading_fillers; i++) {
      const char *rest = after(text, leading_fillers[i]);
      if (!rest || !*rest) continue;
      memmove(text, rest, strlen(rest) + 1);
      changed = 1;
    }
    for (size_t i = 0; i < sizeof trailing_fillers / sizeof *trailing_fillers; i++) {
      char suffix[VOICE_INTENT_TEXT];
      snprintf(suffix, sizeof suffix, " %s", trailing_fillers[i]);
      if (!ends_with(text, suffix)) continue;
      text[strlen(text) - strlen(suffix)] = 0;
      changed = 1;
    }
  }
}

static void drop_repeats(char *text) {
  struct tokens tokens;
  tokenise(text, &tokens);
  for (int period = 1; period * REPEATS_DROPPED <= tokens.count; period++) {
    if (tokens.count % period) continue;
    int repeating = 1;
    for (int i = period; i < tokens.count && repeating; i++) {
      repeating = !strcmp(tokens.word[i], tokens.word[i % period]);
    }
    if (!repeating) continue;
    tokens.count = period;
    join_tokens(&tokens, text, VOICE_INTENT_TEXT);
    return;
  }
}

static void remove_token(struct tokens *tokens, int index) {
  for (int i = index; i + 1 < tokens->count; i++) {
    memcpy(tokens->word[i], tokens->word[i + 1], TOKEN_BYTES);
  }
  tokens->count--;
}

static void join_tokens(const struct tokens *tokens, char *out, size_t size) {
  size_t used = 0;
  out[0] = 0;
  for (int i = 0; i < tokens->count; i++) {
    const int written = snprintf(out + used, size - used, "%s%s", used ? " " : "",
      tokens->word[i]);
    if (written < 0 || (size_t)written >= size - used) break;
    used += (size_t)written;
  }
}

static void compact(const char *text, char *out, size_t size) {
  size_t used = 0;
  for (const char *at = text; *at && used + 1 < size; at++) if (*at != ' ') out[used++] = *at;
  out[used] = 0;
}

static void sound_key(const char *compacted, char *out, size_t size) {
  static const char *const swaps[][2] = {
    {"tch", "sh"}, {"sch", "sh"}, {"ch", "sh"}, {"ph", "f"}, {"ck", "k"}, {"gh", ""},
    {"qu", "k"}, {"q", "k"}, {"x", "ks"}, {"z", "s"}, {"ce", "se"}, {"ci", "si"}, {"cy", "sy"},
    {"c", "k"}, {"wh", "w"},
  };
  char spelt[VOICE_INTENT_TEXT * 2] = "";
  size_t used = 0;
  for (const char *at = compacted; *at && used + 3 < sizeof spelt;) {
    int swapped = 0;
    for (size_t i = 0; i < sizeof swaps / sizeof *swaps && !swapped; i++) {
      const size_t length = strlen(swaps[i][0]);
      if (strncmp(at, swaps[i][0], length)) continue;
      used += (size_t)snprintf(spelt + used, sizeof spelt - used, "%s", swaps[i][1]);
      at += length;
      swapped = 1;
    }
    if (!swapped) spelt[used++] = *at++;
    spelt[used] = 0;
  }
  size_t kept = 0;
  for (size_t i = 0; spelt[i] && kept + 1 < size; i++) {
    const int vowel = strchr("aeiouy", spelt[i]) != NULL;
    if (i > 0 && vowel) continue;
    if (kept && out[kept - 1] == spelt[i]) continue;
    out[kept++] = spelt[i];
  }
  out[kept] = 0;
}

static int letters_alike(const char *a, const char *b) {
  const size_t length = strlen(a);
  if (length < 2 || length > 4 || length != strlen(b)) return 0;
  int differences = 0;
  for (size_t i = 0; i < length; i++) {
    if (!isalpha((unsigned char)a[i]) || !isalpha((unsigned char)b[i])) return 0;
    if (a[i] == b[i]) continue;
    if (!strchr("aeiy", a[i]) || !strchr("aeiy", b[i])) return 0;
    differences++;
  }
  return differences == 1;
}

static int word_count(const char *text) {
  int count = *text ? 1 : 0;
  for (const char *at = text; *at; at++) count += *at == ' ';
  return count;
}

static void first_words(const char *text, int words, char *out, size_t size) {
  size_t used = 0;
  int seen = 0;
  for (const char *at = text; *at && used + 1 < size; at++) {
    if (*at == ' ' && ++seen == words) break;
    out[used++] = *at;
  }
  out[used] = 0;
}

static int typo_distance(const char *a, const char *b) {
  const int rows = (int)strlen(a);
  const int columns = (int)strlen(b);
  if (rows >= VOICE_INTENT_TEXT || columns >= VOICE_INTENT_TEXT) return VOICE_INTENT_TEXT;
  static int table[VOICE_INTENT_TEXT][VOICE_INTENT_TEXT];
  for (int i = 0; i <= rows; i++) table[i][0] = i;
  for (int j = 0; j <= columns; j++) table[0][j] = j;
  for (int i = 1; i <= rows; i++) {
    for (int j = 1; j <= columns; j++) {
      const int cost = a[i - 1] != b[j - 1];
      int best = table[i - 1][j] + 1;
      if (table[i][j - 1] + 1 < best) best = table[i][j - 1] + 1;
      if (table[i - 1][j - 1] + cost < best) best = table[i - 1][j - 1] + cost;
      if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1] &&
        table[i - 2][j - 2] + 1 < best) best = table[i - 2][j - 2] + 1;
      table[i][j] = best;
    }
  }
  return table[rows][columns];
}

static int allowed_typos(size_t length) {
  if (length >= 6) return 2;
  if (length >= 4) return 1;
  return 0;
}

static int ends_with(const char *text, const char *suffix) {
  const size_t length = strlen(text);
  const size_t suffix_length = strlen(suffix);
  return length >= suffix_length && !strcmp(text + length - suffix_length, suffix);
}

static int word_in(const char *text, const char *word) {
  char spaced[VOICE_INTENT_TEXT + 2];
  char needle[TOKEN_BYTES + 2];
  snprintf(spaced, sizeof spaced, " %s ", text);
  snprintf(needle, sizeof needle, " %s ", word);
  return strstr(spaced, needle) != NULL;
}
