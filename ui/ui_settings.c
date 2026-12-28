#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "recording_rules.h"
#include "ui_guide_internal.h"
#include "ui_internal.h"
#include "ui_disk_space.h"
#include "ui_ip_address.h"
#include "ui_playback.h"
#include "ui_pin_times.h"
#include "ui_remote_buttons.h"
#include "ui_kids_settings.h"
#include "ui_mcp.h"
#include "ui_reset.h"
#include "ui_settings_rows.h"

#define ROW_HEIGHT ui_px(60)
#define ROW_GAP ui_px(8)
#define CHOICE_DOT_CLEARANCE ui_px(40)
#define ROW_WIDTH (CONTENT_WIDTH - ui_px(8))
#define PAGE_ROWS 6
#define PAGE_ROWS_UNDER_A_LINE 5
#define ROOT_PAGE_ROWS 8
#define ROOT_ROW_GAP ((CONTENT_HEIGHT - ROOT_PAGE_ROWS * ROW_HEIGHT) / (ROOT_PAGE_ROWS - 1))
#define SCROLL_BAR_INSET_PAGE_ROWS 5
#define SCROLL_BAR_INSET_LIST_HEIGHT \
  (SCROLL_BAR_INSET_PAGE_ROWS * (ROW_HEIGHT + ROW_GAP) - ROW_GAP)
#define HEADED_ROWS_Y (ROW_HEIGHT + ROW_GAP)
#define HEADING_HEIGHT (HEADED_ROWS_Y - ui_px(4))
#define QUESTION_ROWS_Y (HEADED_ROWS_Y + ui_px(106))
#define ROW_TEXT_Y ui_px(-1)
#define ROW_NUMBER_WIDTH ui_px(52)
#define ICON_AREA ui_px(72)
#define BAR_COUNT 4
#define BAR_WIDTH ui_px(4)
#define BAR_GAP ui_px(2)
#define LOCK_WIDTH ui_px(14)
#define PASSWORD_MIN 8
#define PASSWORD_MAX 63
#define MESSAGE_WIDTH ui_px(720)
#define BUTTON_WIDTH ui_px(360)
#define FOCUSED_UNLIT 0x3a8f7f
#define DISABLED_OPA LV_OPA_40
#define NOTE_GAP ui_px(12)
#define NOTE_AREA_WIDTH ui_px(480)
#define DEVELOPER_BUTTON_WIDTH ui_px(480)
#define DEVELOPER_TEXT_GAP ui_px(16)
#define DEVELOPER_HELP_Y NOTE_BELOW_ROWS_Y(2)
#define DEVELOPER_ROW_REMOVE 2
#define ONLINE_NAME_WIDTH (ROW_WIDTH - ui_px(160))
#define NOTE_BELOW_ROWS_Y(count) (HEADED_ROWS_Y + (count) * (ROW_HEIGHT + ROW_GAP) + ui_px(8))
#define ONLINE_NOTE_Y NOTE_BELOW_ROWS_Y(2)
#define TV_NOTE_Y ONLINE_NOTE_Y
#define RESOLUTION_NOTE_Y NOTE_BELOW_ROWS_Y(UI_RESOLUTION_COUNT)
#define ROW_NOTE_GAP ui_px(2)
#define ROW_NOTE_WIDTH (ROW_WIDTH - ui_px(168))
#define ROW_NOTE_FLAG UI_SETTINGS_LEAD_FLAG
#define ROW_NOTE_FOCUSED_OPA LV_OPA_80
#define SUBTITLES_NOTE_ROW_EXTRA (ROW_NOTE_GAP + ui_px(22))
#define SUBTITLES_ROWS_BOTTOM \
  (HEADED_ROWS_Y + 3 * (ROW_HEIGHT + ROW_GAP) - ROW_GAP + SUBTITLES_NOTE_ROW_EXTRA)
#define SUBTITLES_NOTE_Y (SUBTITLES_ROWS_BOTTOM + ui_px(16))
#define STYLE_PREVIEW_Y (HEADED_ROWS_Y + STYLE_ROW_COUNT * (ROW_HEIGHT + ROW_GAP) + ui_px(16))
#define GROUP_ROW_LIMIT 11
#define PAD_LEAD_Y (HEADING_HEIGHT + ui_px(8))
#define PAD_STEP_FIRST_Y (PAD_LEAD_Y + ui_px(44))
#define PAD_STEP_PITCH ui_px(29)
#define PAD_STEP_NAME_WIDTH ui_px(190)
#define PAD_STEP_TEXT_WIDTH (CONTENT_WIDTH - PAD_STEP_NAME_WIDTH - ui_px(8))
#define PAD_STEPS_NOTE_Y (PAD_STEP_FIRST_Y + PAD_STEP_COUNT * PAD_STEP_PITCH + ui_px(10))
#define PAD_STATUS_Y (PAD_STEPS_NOTE_Y + ui_px(40))
#define PAD_STATUS_NOTE_Y (PAD_STATUS_Y + ui_px(36))
#define PAD_BUTTON_Y (PAD_STATUS_Y + ui_px(72))
#define PAD_FOUND_NOTE_Y (PAD_LEAD_Y + ui_px(38))
#define PAD_FOUND_ROWS_Y (PAD_LEAD_Y + ui_px(84))
#define PAD_STEP_COUNT 6
#define GAME_PAD_NOTICE_MS 3000
#define PAIRED_TICK_SIZE ui_px(56)
#define PAIRED_TEXT_X (ui_px(4) + PAIRED_TICK_SIZE + ui_px(20))
#define PAIRING_START_MS 3000
#define REMOTE_LINE_GAP ui_px(6)
#define GROUP_NOTE_GAP ui_px(16)
#define UPDATES_TEXT_TOP ui_px(8)
#define UPDATES_TEXT_GAP ui_px(12)
#define GUIDE_SPINNER_INDENT ui_px(52)
#define DAY_SECONDS 86400
#define SCREENSAVER_NOTE_Y NOTE_BELOW_ROWS_Y(SCREENSAVER_ROW_COUNT)
#define CORNER_GOALS_NOTE_Y NOTE_BELOW_ROWS_Y(UI_CORNER_GOALS_COUNT)
#define SCREENSAVER_CHOICE_COUNT 4
#define STANDBY_AFTER_CHOICE_COUNT 4
#define STANDBY_AFTER_NOTE_Y NOTE_BELOW_ROWS_Y(STANDBY_AFTER_CHOICE_COUNT)
#define EXTRA_TIME_NOTE_Y SUBTITLES_NOTE_Y
#define KEEP_CHOICE_COUNT 4
#define KEEP_NOTE_Y NOTE_BELOW_ROWS_Y(KEEP_CHOICE_COUNT)
#define WATCH_CHANNELS_NOTE_Y NOTE_BELOW_ROWS_Y(RECORDING_CHANNELS_COUNT)
#define FAVOURITE_LIMIT 200
#define COLUMN_GAP ui_px(16)
#define COLUMN_WIDTH ((ROW_WIDTH - COLUMN_GAP) / 2)
#define COLUMN_ROWS_Y (HEADED_ROWS_Y + ui_px(34))
#define MARK_SIZE ui_px(22)
#define LIFT_OUTLINE ui_px(2)
#define LIFT_SHADOW ui_px(28)
#define MUTED_OPA LV_OPA_40
#define RATING_LIMIT_NOTE_Y NOTE_BELOW_ROWS_Y(UI_LIMIT_COUNT)
#define UNRATED_NOTE_Y NOTE_BELOW_ROWS_Y(2)
#define BLOCKED_ROWS_Y (HEADED_ROWS_Y + ui_px(34))
#define BLOCKED_MARK_SIZE ui_px(22)
#define BLOCKED_NAME_WIDTH (ROW_WIDTH - ui_px(120))
#define HIDDEN_ROWS_Y (HEADED_ROWS_Y + ui_px(34))
#define HIDDEN_NAME_WIDTH (ROW_WIDTH - ui_px(200))
#define GAMES_HOST_HEIGHT (CONTENT_HEIGHT - HEADED_ROWS_Y - ui_px(26) - ROW_GAP)

enum level {
  LEVEL_TOP, LEVEL_NETWORK, LEVEL_POWER_AND_REMOTE, LEVEL_POWER, LEVEL_CHANNELS_GROUP,
  LEVEL_PICTURE_AND_SOUND, LEVEL_RECORDINGS_GROUP, LEVEL_SYSTEM, LEVEL_STATUS,
  LEVEL_WIFI, LEVEL_PASSWORD, LEVEL_JOIN, LEVEL_CHANNELS, LEVEL_ONLINE, LEVEL_CLOCK, LEVEL_TV,
  LEVEL_REMOTE, LEVEL_UPDATES, LEVEL_SSH_ACCESS, LEVEL_SSH_CONFIRM, LEVEL_SUBTITLES,
  LEVEL_ABOUT, LEVEL_SUBTITLE_STYLE, LEVEL_BLUETOOTH, LEVEL_BLUETOOTH_PAIR, LEVEL_BLUETOOTH_FORGET,
  LEVEL_RESOLUTION, LEVEL_TV_REMOTE, LEVEL_VOICE, LEVEL_SCREENSAVER, LEVEL_SCREENSAVER_START,
  LEVEL_CORNER_GOALS,
  LEVEL_FAVOURITES, LEVEL_FAVOURITE_STATIONS, LEVEL_SHOWN_CHANNELS, LEVEL_SHOWN_STATIONS,
  LEVEL_SHARING, LEVEL_WEB_APP,
  LEVEL_AWAY,
  LEVEL_AWAY_SIGN_IN, LEVEL_AWAY_SIGN_OUT, LEVEL_APP_LOGIN, LEVEL_TUNER_SHARING,
  LEVEL_SHARED_CHANNELS, LEVEL_COMPUTERS,
  LEVEL_COMPUTER_REMOVE, LEVEL_SLEEP_TIMER,
  LEVEL_GAMES_SETTINGS, LEVEL_PLAY_GAME, LEVEL_YOUR_GAMES, LEVEL_ADD_GAMES, LEVEL_DELETE_GAME,
  LEVEL_START_OVER,
  LEVEL_NETWORK_SYMBOL,
  LEVEL_GAMES, LEVEL_AD_BREAKS, LEVEL_FOLLOW_TV, LEVEL_STANDBY_AFTER, LEVEL_MENU_SOUNDS,
  LEVEL_EXTRA_TIME, LEVEL_KEEP_EPISODES, LEVEL_WATCH_CHANNELS, LEVEL_RESTART, LEVEL_GUIDE,
  LEVEL_GAME_PICTURE_SIZE, LEVEL_GAME_BACKDROP, LEVEL_GAMES_FREE_PLAY, LEVEL_MENU_TITLE,
  LEVEL_MENU_TITLE_NAME, LEVEL_MENU_TITLE_FADE, LEVEL_SETTINGS_LOCK, LEVEL_SCROLL_BARS,
  LEVEL_SCROLL_BAR_INSET, LEVEL_MAKE_ROOM, LEVEL_AUTO_DELETE,
  LEVEL_CHANNEL_SCAN, LEVEL_WEAK_CHANNELS, LEVEL_SHARE_RECORDINGS, LEVEL_SURROUND_SOUND,
  LEVEL_PARENTAL, LEVEL_RATING_LIMIT, LEVEL_UNRATED, LEVEL_BLOCKED_CHANNELS,
  LEVEL_HIDDEN_CHANNELS, LEVEL_PLAY_NEXT, LEVEL_RADIO_SCREEN, LEVEL_RADIO_MOVE, LEVEL_RADIO_DIM,
  LEVEL_RADIO_BLACK, LEVEL_RADIO_MENU, LEVEL_GAME_PAD, LEVEL_GAME_PAD_PAIR,
  LEVEL_GAME_PAD_FORGET, LEVEL_REMOTE_BUTTONS, LEVEL_BUTTON_PLACE, LEVEL_BUTTON_CHANNEL,
  LEVEL_PIN_WHEN, LEVEL_PIN_HOURS, LEVEL_UNLOCK_DURATION, LEVEL_RESTART_GROUP,
  LEVEL_RADIO_GROUP, LEVEL_PICTURE, LEVEL_SOUND, LEVEL_DISK_SPACE, LEVEL_KEEP_DELETED,
  LEVEL_FOUR_THREE, LEVEL_PICTURE_RATE, LEVEL_RESET, LEVEL_BUTTON_REMOVE,
  LEVEL_KIDS_MENU, LEVEL_KIDS_SHOW, LEVEL_KIDS_CHANNELS, LEVEL_KIDS_RECORDINGS, LEVEL_KIDS_GAMES,
  LEVEL_KIDS_LIMIT, LEVEL_KIDS_LOCK, LEVEL_KIDS_BUTTONS, LEVEL_KIDS_BEDTIME,
  LEVEL_KIDS_INTRO,
  LEVEL_PLAYBACK, LEVEL_SKIP_LENGTH, LEVEL_LIVE_PAUSE, LEVEL_ADD_CHANNELS, LEVEL_OWN_STREAMS,
  LEVEL_DEVELOPER, LEVEL_MCP_SERVER, LEVEL_MCP_KEYS, LEVEL_MCP_REMOVE, LEVEL_MCP_DELETE,
  LEVEL_HTTP_API, LEVEL_IP_ADDRESS, LEVEL_IP_ADDRESS_EDIT,
  LEVEL_COUNT
};
enum pad_view {
  PAD_VIEW_UNAVAILABLE, PAD_VIEW_SEARCHING, PAD_VIEW_FOUND, PAD_VIEW_PAIRING, PAD_VIEW_PAIRED,
  PAD_VIEW_NOT_FOUND, PAD_VIEW_FAILED, PAD_VIEW_REMOTE_BUSY, PAD_VIEW_STOPPED,
};
enum favourite_column { COLUMN_CHANNELS, COLUMN_FAVOURITES };
#define ROOT_GROUP_COUNT 8
#define SYSTEM_GROUP 0
#define GROUP_COUNT 20
#define MENU_TITLE_FADE_ROW UI_MENU_TITLE_COUNT
#define MENU_TITLE_PAGE_ROWS (UI_MENU_TITLE_COUNT + 1)
#define SCROLL_BARS_CHOICE_COUNT 2
#define SCROLL_BARS_ENDS_ROW SCROLL_BARS_CHOICE_COUNT
#define SCROLL_BARS_PAGE_ROWS (SCROLL_BARS_CHOICE_COUNT + 1)
#define SHARED_CHANNELS_ROW 2
#define TUNER_SHARING_ROWS (SHARED_CHANNELS_ROW + 1)
#define SHARED_CHANNEL_CHOICES 4
#define SETTING_BELOW_CHOICES_GAP ui_px(24)
enum online_row { ONLINE_LOGOS, ONLINE_PICTURES, ONLINE_COUNT };
enum ad_break_row { AD_BREAK_ROW_DETECTION, AD_BREAK_ROW_SKIP, AD_BREAK_ROW_COUNT };
enum extra_time_row {
  EXTRA_TIME_ROW_START, EXTRA_TIME_ROW_FINISH, EXTRA_TIME_ROW_FOLLOW, EXTRA_TIME_ROW_COUNT
};
enum subtitles_row {
  SUBTITLES_ROW_SUBTITLES, SUBTITLES_ROW_STYLE, SUBTITLES_ROW_DESCRIPTION, SUBTITLES_ROW_COUNT
};
enum screensaver_row {
  SCREENSAVER_ROW_ON, SCREENSAVER_ROW_START, SCREENSAVER_ROW_GOALS, SCREENSAVER_ROW_PREVIEW,
  SCREENSAVER_ROW_COUNT
};
enum style_row { STYLE_ROW_SIZE, STYLE_ROW_COLOUR, STYLE_ROW_BACKGROUND, STYLE_ROW_COUNT };
enum bluetooth_row { BLUETOOTH_ROW_PAIR, BLUETOOTH_ROW_FORGET, BLUETOOTH_ROW_COUNT };
enum remote_mark { REMOTE_MARK_NONE, REMOTE_MARK_MIC, REMOTE_MARK_TICK };
#define REMOTE_NOTE_COUNT 2
struct remote_view {
  const char *lead;
  const char *notes[REMOTE_NOTE_COUNT];
  const char *faint;
  const char *button;
  enum remote_mark mark;
  int busy;
};
struct remote_panel {
  lv_obj_t *column;
  lv_obj_t *mic;
  lv_obj_t *tick;
  lv_obj_t *lead;
  lv_obj_t *notes[REMOTE_NOTE_COUNT];
  lv_obj_t *faint;
  lv_obj_t *spinner;
  lv_obj_t *button;
};
enum join_view { JOIN_WORKING, JOIN_CONNECTED, JOIN_FAILED, JOIN_SAVE_FAILED, JOIN_OPEN_NETWORK };

typedef const char *(*summary_fn)(void);

struct setting_row {
  const char *title;
  enum level opens;
  summary_fn summary;
};

struct setting_group {
  const char *title;
  enum level level;
  summary_fn summary;
  summary_fn note;
  struct setting_row rows[GROUP_ROW_LIMIT];
};

static const char description_note[] =
  "A narrator describes what happens on screen. On some ABC and SBS programmes.";
static const char *const subtitles_titles[SUBTITLES_ROW_COUNT] = {
  "Subtitles", "Subtitle style", "Prefer audio description",
};
static const char *const style_titles[STYLE_ROW_COUNT] = {"Size", "Text colour", "Background"};
static const char *const size_names[UI_SUBTITLE_SIZE_COUNT] = {"Standard", "Large"};
static const char *const colour_names[UI_SUBTITLE_COLOUR_COUNT] = {"White", "Yellow"};
static const int background_order[UI_SUBTITLE_BACKGROUND_COUNT] = {
  UI_SUBTITLE_BOX, UI_SUBTITLE_ROUNDED_BOX, UI_SUBTITLE_SEE_THROUGH,
  UI_SUBTITLE_ROUNDED_SEE_THROUGH, UI_SUBTITLE_OUTLINE,
};
static const char *const background_summaries[UI_SUBTITLE_BACKGROUND_COUNT] = {
  [UI_SUBTITLE_BOX] = "box",
  [UI_SUBTITLE_ROUNDED_BOX] = "rounded box",
  [UI_SUBTITLE_SEE_THROUGH] = "see-through box",
  [UI_SUBTITLE_ROUNDED_SEE_THROUGH] = "rounded see-through box",
  [UI_SUBTITLE_OUTLINE] = "outline with shadow",
};
static const char *const background_names[UI_SUBTITLE_BACKGROUND_COUNT] = {
  [UI_SUBTITLE_BOX] = "Box",
  [UI_SUBTITLE_ROUNDED_BOX] = "Rounded box",
  [UI_SUBTITLE_SEE_THROUGH] = "See-through box",
  [UI_SUBTITLE_ROUNDED_SEE_THROUGH] = "Rounded see-through box",
  [UI_SUBTITLE_OUTLINE] = "Outline with shadow",
};
static const char *const online_titles[ONLINE_COUNT] = {
  "Channel logos", "Programme pictures and episode text",
};
static const char *const on_off[2] = {"Off", "On"};
static const char *const ad_break_titles[AD_BREAK_ROW_COUNT] = {
  "Find ad breaks", "Skip ad breaks automatically",
};
static const char ad_break_note[] = "Finds the ad breaks in finished recordings "
  "while the box is in standby. During an ad break, press OK to skip it.";
static const char *const extra_time_titles[EXTRA_TIME_ROW_COUNT] = {
  "Start early", "Finish late", "Keep recording when a programme runs late",
};
static const char follow_late_note[] =
  "If a programme runs late, the recording continues to the new end time.";
static const char extra_time_note[] = "Recordings can start a little early and finish a little late, "
  "in case a programme starts early or runs over. Change it when you record, or later in "
  "Scheduled.";
static const char keep_note[] = "For each series. When a new episode finishes recording, older "
  "ones are deleted. Partly watched episodes are kept. Change it for one series in Scheduled.";
static const char watch_channels_note[] = "For shows added to the " UI_WATCHLIST_NAME
  " from now on. To change one show, open it in Scheduled.";
static const char *const shared_channels_title = "Channels at the same time";
static const char *const shared_channel_titles[SHARED_CHANNEL_CHOICES] = {
  "1 channel", "2 channels", "3 channels", "4 channels",
};
static const char *const shared_channels_note = "Each channel can use one of the 4 tuners. The TV "
  "and your recordings always come first, so channels in Plex and Jellyfin can stop.";
static const char *const screensaver_titles[SCREENSAVER_ROW_COUNT] = {
  "Screensaver", "Start after", "Corner goals", "Preview screensaver",
};
static const char *const corner_goal_titles[UI_CORNER_GOALS_COUNT] = {
  "Off", "Rarely", "Sometimes", "Often",
};
static const char corner_goals_note[] = "Shows confetti and the score when a shape bounces "
  "right into a corner.";
static const int screensaver_minute_choices[SCREENSAVER_CHOICE_COUNT] =
  UI_SCREENSAVER_MINUTE_CHOICES;
static const char *const screensaver_choice_titles[SCREENSAVER_CHOICE_COUNT] = {
  "5 minutes", "10 minutes", "15 minutes", "30 minutes",
};
static const char screensaver_note[] = "Shows moving shapes when the menu is left on screen, "
  "to prevent screen burn on the TV. Press any button to return to the menu.";
enum update_row { UPDATE_ROW_AUTOMATIC, UPDATE_ROW_CHECK, UPDATE_ROW_INSTALL, UPDATE_ROW_GO_BACK,
  UPDATE_ROW_COUNT };
static const char *const update_row_titles[UPDATE_ROW_COUNT] = {
  "Automatic", "Check now", "Install now", "Restore previous version",
};
static const char *const filter_titles[UI_CHANNEL_FILTER_COUNT] = {
  "All channels", "HD only", "SD only",
};
static const char *const clock_titles[2] = {"12-hour", "24-hour"};
static const char *const radio_move_titles[UI_RADIO_MOVE_COUNT] = {
  "Every minute", "Every 5 minutes", "Every 15 minutes",
};
static const char *const radio_dim_titles[UI_RADIO_DIM_COUNT] = {
  "After 2 minutes", "After 5 minutes", "After 10 minutes", "Never",
};
static const char *const radio_black_titles[UI_RADIO_BLACK_COUNT] = {
  "After 10 seconds", "After 15 minutes", "After 30 minutes", "After an hour", "Never",
};
static const char *const radio_menu_titles[2] = {
  "Show radio in the menu", "Don't show radio in the menu",
};
static const char radio_group_note[] = "While a radio station plays, the TV shows the station "
  "on a black screen. Any button shows the details again at full brightness.";
static const char restart_group_note[] = "Reset settings clears settings, favourites, reminders, "
  "the PIN, game saves and scores, the Away from home sign-in, MCP keys and paired computers, "
  "phones and tablets. It keeps recordings, channels, Wi-Fi, your games, the learnt remote keys, "
  "Remote buttons and the paired Bluetooth remote.";
static const char *const menu_title_titles[UI_MENU_TITLE_COUNT] = {
  "Freetvbox", "Greeting", "Custom title",
};
static const char menu_title_note[] = "Shows at the top left of the menu.";
static const char menu_title_fade_title[] = "Fade to grey";
static const char *const menu_title_fade_titles[2] = {"Fade to grey", "Don't fade to grey"};
static const char menu_title_fade_note[] =
  "The title turns grey 3 seconds after the menu opens.";
static const char *const surround_sound_titles[UI_SURROUND_COUNT] = {"Automatic", "Stereo only"};
static const char surround_sound_note[] = "Automatic sends Dolby surround sound to a TV or sound "
  "bar that supports it. Stereo only sends stereo sound on HDMI and the optical output. Choose it "
  "if some channels have no sound.";
static const char *const resolution_titles[UI_RESOLUTION_COUNT] = {
  "Automatic", "1080p", "1080i", "720p",
};
static const char *const tv_titles[2] = {"Turn the TV on and off with Freetvbox", "Don't turn the TV on or off"};
static const char *const tv_summaries[2] = {"Off", "On"};
static const char *const tv_remote_titles[2] = {"Use the TV remote", "Don't use the TV remote"};
static const char *const follow_tv_titles[2] = {
  "Go to standby when the TV turns off", "Stay on when the TV turns off",
};
static const char *const make_room_titles[2] = {
  "Delete the oldest watched recordings", "Don't delete anything",
};
static const char make_room_note[] = "When space runs low, Freetvbox deletes the oldest watched "
  "recordings so new recordings fit. A recording stays for 7 days after you watch it, and "
  "protected recordings always stay. When nothing can go, a message shows that recording space "
  "is full.";
static const char *const auto_delete_titles[2] = {
  "Delete 7 days after watching", "Keep watched recordings",
};
static const char *const auto_delete_summaries[2] = {"Off", "After 7 days"};
static const char auto_delete_note[] = "Deletes each recording 7 days after you finish watching "
  "it, whatever the free space. Partly watched and protected recordings stay. To protect one, "
  "press Info on it in Recordings.";
static const char channel_scan_note[] = "Use this after a channel change or a house move. A scan "
  "takes about 5 minutes. New channels are added. Favourites and channel order stay. Channels "
  "no longer on air stay in the list. A scan can't start while a recording is in progress or "
  "due before the scan would finish.";
static const char follow_tv_note[] = "Recordings continue in standby. Freetvbox turns back on "
  "when the TV turns on with the Freetvbox input chosen. Changing the TV's input does not count.";
static const int standby_after_choices[STANDBY_AFTER_CHOICE_COUNT] = {0, 60, 120, 240};
static const char *const standby_after_titles[STANDBY_AFTER_CHOICE_COUNT] = {
  "Off", "1 hour", "2 hours", "4 hours",
};
static const char standby_after_note[] = "Counts the time since the last button press on a "
  "remote or in the web app. A 60-second notice shows first. Recordings continue in standby.";
static const char *const sharing_titles[2] = {"Share with other devices",
  "Don't share with other devices"};
static const char *const developer_titles[2] = {"Off", "On"};
static const char *const games_titles[2] = {
  "Show games in the menu", "Don't show games in the menu",
};
static const char *const menu_sounds_titles[2] = {"Play menu sounds", "Don't play menu sounds"};
static const char *const network_symbol_titles[2] = {
  "Always show network symbol", "Show it only when the connection changes",
};
static const char network_symbol_note[] = "The symbol near the clock shows Ethernet or Wi-Fi. When "
  "this is off, it shows for a moment when the connection changes, and for as long as there is "
  "no connection.";
static const char *const play_next_titles[2] = {
  "Play the next episode automatically", "Don't play the next episode automatically",
};
static const char play_next_note[] = "When an episode ends, the next unwatched episode of the "
  "series plays after 10 seconds. Press OK to play it now, or Back to stay on the one that "
  "ended. When this is off, the next episode plays when you press OK.";
static const char *const scroll_bars_titles[SCROLL_BARS_CHOICE_COUNT] = {
  "Always show scroll bars", "Show scroll bars only while scrolling",
};
static const char *const scroll_bars_summaries[SCROLL_BARS_CHOICE_COUNT] = {
  "Always", "While scrolling",
};
static const char scroll_bars_note[] = "A long list shows a thin bar at its right edge with your "
  "place in the list. Only while scrolling: the bar fades a second after the list stops.";
static const int scroll_bar_inset_choices[UI_SCROLL_BAR_INSET_CHOICE_COUNT] =
  UI_SCROLL_BAR_INSET_CHOICES;
static const char *const scroll_bar_inset_titles[UI_SCROLL_BAR_INSET_CHOICE_COUNT] = {
  "Level with the rows", "1 pixel shorter", "2 pixels shorter", "3 pixels shorter",
  "4 pixels shorter", "5 pixels shorter", "6 pixels shorter", "8 pixels shorter",
  "12 pixels shorter",
};
static const char scroll_bar_inset_note[] = "Shortens the scroll bar at the top and bottom.";
static const char *const picture_size_titles[2] = {"Sharp pixels", "Fill the screen"};
static const char *const backdrop_titles[2] = {
  "Show background effects", "Don't show background effects",
};
static const char *const free_play_titles[2] = {"Allow free play", "Don't allow free play"};
static const char free_play_note[] = "Adds Free play to Difficulty on the Options card of every "
  "built-in game except Mini golf. On Free play, a crash never ends the game, and no best is saved. "
  "Turning this off moves those games back to Easy.";
static const char *const confirm_titles[2] = {"Cancel", "Remove all keys"};
static const char *const settings_lock_titles[2] = {
  "Lock Settings with a PIN", "Don't lock Settings",
};
static const char settings_lock_note[] = "Opening a Settings group needs a 4-digit PIN. "
  "So do pairing a new phone or computer and watching anything blocked by parental controls. "
  "Settings › Games and Play a game need no PIN. To change the PIN in the web app, open its "
  "Settings page and type the current PIN. ";
static const char lock_needed_refusal[] = "Parental controls use this lock. First set Rating "
  "limit to No limit, allow programmes with no rating and unblock every channel.";
static const char kids_lock_refusal[] = "The kids menu uses this PIN. First turn off Lock the "
  "kids menu.";
static const char *const rating_limit_titles[UI_LIMIT_COUNT] = {
  "No limit", "G and below", "PG and below", "M and below", "MA15+ and below",
};
static const char rating_limit_note[] = "Programmes rated above the limit need the PIN. This "
  "covers live TV and recordings. Children's programmes (C and P) count as G.";
static const char *const unrated_titles[2] = {
  "Allow programmes with no rating", "Need the PIN for programmes with no rating",
};
static const char *const unrated_summaries[2] = {"Allowed", "Need the PIN"};
static const char unrated_note[] = "News, sport and some documentaries have no rating. "
  "Your own TV streams always need the PIN while parental controls are on.";
static const char parental_group_note[] = "Watching a blocked channel or a programme above the "
  "limit needs the PIN. This covers live TV and recordings. Sharing recordings with other "
  "devices is paused while parental controls are on.";
static const char hidden_lead[] = "Hidden channels leave Live TV and the Guide. Recordings and "
  "series are not affected.";
static const char blocked_lead[] = "Blocked channels stay in Live TV and the Guide. Watching "
  "them needs the PIN.";
static const char *const away_titles[2] = {"Off", "On"};
static const char *const app_login_titles[2] = {"Off", "On"};
static const char *const computer_remove_titles[2] = {"Cancel", "Remove"};
static const char *const sign_out_titles[2] = {"Cancel", "Sign out"};
static const char *const bluetooth_row_titles[BLUETOOTH_ROW_COUNT] = {
  "Pair again", "Forget this remote",
};
static const char *const forget_titles[2] = {"Cancel", "Forget"};
static const struct {
  const char *name;
  const char *steps;
} pad_steps[PAD_STEP_COUNT] = {
  {"8BitDo Micro", "Switch to S, press Home, then hold Pair until the light blinks fast"},
  {"Other 8BitDo", "Use Switch mode, then hold Pair until the light blinks fast"},
  {"Switch Pro", "Hold the sync button on top until the lights move"},
  {"PlayStation 4", "Hold Share and PS until the light bar flashes"},
  {"PlayStation 5", "Hold Create and PS until the lights flash"},
  {"Xbox", "Hold the pair button on top until the Xbox button flashes fast"},
};
static const char pad_steps_note[] = "Other game pads: follow the pairing steps in the manual. "
  "Only the 8BitDo Micro is tested.";
static const char *const restart_titles[2] = {"Cancel", "Restart"};

struct restart_block {
  const char *title;
  const char *detail;
};

static const char guide_schedule_note[] = "Updates from the TV signal at 2am and 2pm";
static const char *const delete_game_titles[2] = {"Cancel", "Delete"};
static const char *const start_over_titles[2] = {"Cancel", "Start over"};

static lv_obj_t *pages[LEVEL_COUNT];
static lv_obj_t *headings[LEVEL_COUNT];
static lv_obj_t *top_rows[ROOT_GROUP_COUNT];
static lv_obj_t *group_rows[GROUP_COUNT][GROUP_ROW_LIMIT];
static lv_obj_t *group_lists[GROUP_COUNT];
static lv_obj_t *group_notes[GROUP_COUNT];
static lv_obj_t *clock_rows[2];
static lv_obj_t *menu_title_rows[MENU_TITLE_PAGE_ROWS];
static lv_obj_t *menu_title_fade_rows[2];
static lv_obj_t *resolution_rows[UI_RESOLUTION_COUNT];
static lv_obj_t *surround_sound_rows[UI_SURROUND_COUNT];
static lv_obj_t *tv_rows[2];
static lv_obj_t *tv_remote_rows[2];
static lv_obj_t *follow_tv_rows[2];
static lv_obj_t *make_room_rows[2];
static lv_obj_t *auto_delete_rows[2];
static lv_obj_t *channel_scan_rows[1];
static lv_obj_t *channel_scan_text;
static lv_obj_t *channel_scan_help;
static lv_obj_t *channel_scan_spinner;
static char channel_scan_status_text[UI_LONG_TEXT];
static lv_obj_t *standby_after_rows[STANDBY_AFTER_CHOICE_COUNT];
static lv_obj_t *sharing_rows[2];
static lv_obj_t *games_rows[2];
static lv_obj_t *menu_sounds_rows[2];
static lv_obj_t *network_symbol_rows[2];
static lv_obj_t *play_next_rows[2];
static lv_obj_t *radio_move_rows[UI_RADIO_MOVE_COUNT];
static lv_obj_t *radio_dim_rows[UI_RADIO_DIM_COUNT];
static lv_obj_t *radio_black_rows[UI_RADIO_BLACK_COUNT];
static lv_obj_t *radio_menu_rows[2];
static lv_obj_t *scroll_bars_rows[SCROLL_BARS_PAGE_ROWS];
static lv_obj_t *scroll_bar_inset_rows[UI_SCROLL_BAR_INSET_CHOICE_COUNT];
static lv_obj_t *scroll_bar_inset_list;
static lv_obj_t *picture_size_rows[2];
static lv_obj_t *backdrop_rows[2];
static lv_obj_t *free_play_rows[2];
static lv_obj_t *fill_note_label;
static lv_obj_t *backdrop_note_label;
static lv_obj_t *play_game_host;
static lv_obj_t *your_games_host;
static int games_hosted;
static lv_obj_t *delete_game_question;
static lv_obj_t *delete_game_rows[2];
static struct ui_game_file game_to_delete;
static lv_obj_t *start_over_question;
static lv_obj_t *start_over_rows[2];
static struct ui_game_file game_to_clear;
static char your_games_summary_text[UI_TEXT];
static lv_obj_t *voice_rows[2];
static lv_obj_t *voice_status;
static lv_obj_t *filter_rows[UI_CHANNEL_FILTER_COUNT];
struct favourite_page {
  lv_obj_t *tally;
  lv_obj_t *channel_column;
  lv_obj_t *favourite_column;
  lv_obj_t *column_labels[2];
  lv_obj_t *note;
};
static struct favourite_page favourite_pages[2];
static enum favourite_column focused_column;
static int favourite_row;
static lv_obj_t *shown_channel_rows[2];
static lv_obj_t *shown_station_rows[2];
static lv_obj_t *online_rows[ONLINE_COUNT];
static lv_obj_t *ad_break_rows[AD_BREAK_ROW_COUNT];
static lv_obj_t *extra_time_rows[EXTRA_TIME_ROW_COUNT];
static lv_obj_t *keep_rows[KEEP_CHOICE_COUNT];
static lv_obj_t *watch_channel_rows[RECORDING_CHANNELS_COUNT];
static char extra_time_summary_text[UI_TEXT];
static char keep_summary_text[UI_TEXT];
static lv_obj_t *developer_rows[2];
static lv_obj_t *settings_lock_rows[2];
static lv_obj_t *rating_limit_rows[UI_LIMIT_COUNT];
static lv_obj_t *unrated_rows[2];
static lv_obj_t *blocked_list;
static lv_obj_t *blocked_tally;
static lv_obj_t *hidden_list;
static lv_obj_t *hidden_tally;
static enum level pending_parental_level;
static int pending_parental_value;
static char pending_parental_uuid[UI_CHANNEL_UUID_SIZE];
static lv_obj_t *subtitles_rows[SUBTITLES_ROW_COUNT];
static lv_obj_t *screensaver_rows[SCREENSAVER_ROW_COUNT];
static lv_obj_t *screensaver_start_rows[SCREENSAVER_CHOICE_COUNT];
static lv_obj_t *corner_goal_rows[UI_CORNER_GOALS_COUNT];
static lv_obj_t *sleep_rows[UI_SLEEP_CHOICE_COUNT];
static char screensaver_summary_text[UI_TEXT];
static lv_obj_t *style_rows_list[STYLE_ROW_COUNT];
static char style_summary_text[UI_TEXT];
static lv_obj_t *developer_intro;
static lv_obj_t *developer_command;
static lv_obj_t *developer_detail;
static lv_obj_t *developer_button;
static lv_obj_t *confirm_rows[2];
static lv_obj_t *away_rows[2];
static lv_obj_t *app_login_rows[2];
static lv_obj_t *computer_rows[UI_COMPUTERS_LIMIT];
static lv_obj_t *computer_list;
static lv_obj_t *computers_empty;
static lv_obj_t *computer_remove_rows[2];
static lv_obj_t *computer_remove_detail;
static lv_obj_t *sign_out_rows[2];
static lv_obj_t *wifi_list;
static lv_obj_t *wifi_note;
static lv_obj_t *wifi_spinner;
static lv_obj_t *password_heading;
static lv_obj_t *password_keyboard;
static lv_obj_t *join_status;
static lv_obj_t *join_detail;
static lv_obj_t *join_button;
static lv_obj_t *remote_button;
static lv_obj_t *bluetooth_rows[BLUETOOTH_ROW_COUNT];
static lv_obj_t *bluetooth_status;
static lv_obj_t *bluetooth_note;
static struct remote_panel remote_intro;
static struct remote_panel remote_pairing;
static uint32_t pairing_asked_at;
static int pairing_waits_for_start;
static lv_obj_t *forget_question;
static lv_obj_t *forget_detail;
static lv_obj_t *forget_rows[2];
static lv_obj_t *restart_detail;
static lv_obj_t *restart_rows[2];
static lv_obj_t *guide_rows[1];
static lv_obj_t *guide_status_text;
static lv_obj_t *guide_schedule_text;
static lv_obj_t *guide_spinner;
static struct ui_bluetooth bluetooth;
static struct ui_game_pad game_pad;
static char game_pad_choice[UI_TEXT];
static lv_obj_t *game_pad_intro;
static lv_obj_t *game_pad_start_button;
static lv_obj_t *game_pad_row;
static lv_obj_t *game_pad_note;
static lv_obj_t *pad_steps_block;
static lv_obj_t *pad_progress;
static lv_obj_t *pad_spinner;
static lv_obj_t *pad_progress_text;
static lv_obj_t *pad_message;
static lv_obj_t *pad_message_note;
static lv_obj_t *pad_tick;
static lv_obj_t *pad_list;
static lv_obj_t *pad_rows[UI_GAME_PAD_FOUND_LIMIT];
static lv_obj_t *pad_button;
static lv_obj_t *pad_forget_question;
static lv_obj_t *pad_forget_rows[2];
static char bluetooth_status_text[2 * UI_TEXT];
static lv_obj_t *update_rows[UPDATE_ROW_COUNT];
static lv_obj_t *update_version_text;
static lv_obj_t *update_note_text;
static struct ui_updates updates = {.automatic = 1};
static struct ui_settings_handlers handlers;
static struct ui_wifi_network networks[UI_WIFI_LIMIT];
static int network_count;
static int scanning;
static char current_ssid[UI_TEXT];
static enum ui_network_kind network_kind;
static const char *const voice_titles[2] = {"Use voice search", "Don't use voice search"};
static char chosen_ssid[UI_TEXT];
static char previous_ssid[UI_TEXT];
static int clock_24_hour;
static enum ui_resolution resolution = UI_RESOLUTION_COUNT;
static char automatic_format[UI_TEXT];
static char resolution_summary_text[UI_TEXT];
static enum ui_surround_sound surround_sound;
static int tv_control = 1;
static int tv_remote = 1;
static int follow_tv = 1;
static int make_room = 1;
static int keep_deleted = 1;
static int follow_late_programmes = 1;
static int auto_delete_watched;
static int standby_after = 240;
static int recording_sharing = 1;
static int games_menu;
static int games_free_play = 1;
static int menu_sounds;
static int network_symbol_always = 1;
static int play_next_episode = 1;
static struct ui_radio_timing radio_timing = {
  UI_RADIO_MOVE_EVERY_MINUTE, UI_RADIO_DIM_2_MINUTES, UI_RADIO_BLACK_15_MINUTES,
};
static int radio_menu = 1;
static int hide_scroll_bars;
static int scroll_bar_inset = UI_SCROLL_BAR_INSET_DEFAULT;
static int game_fill;
static int game_backdrop;
static int game_tips_seen;
static struct ui_game_choices game_choices[UI_BUILT_IN_GAMES] = {
  [0 ... UI_BUILT_IN_GAMES - 1] = {GAME_DIFFICULTY_NORMAL, 0, UI_GAME_VOICE_AUSTRALIAN, 1},
};
static char fill_note_text[UI_TEXT];
static char backdrop_note_text[UI_TEXT];
static struct ui_voice_search voice = {.enabled = 1};
static enum ui_channel_filter channel_filter;
static int online_values[ONLINE_COUNT];
static int ad_break_values[AD_BREAK_ROW_COUNT];
static struct ui_developer developer;
static struct ui_away away;
static struct ui_app_login app_login;
static lv_obj_t *tuner_sharing_rows[TUNER_SHARING_ROWS];
static lv_obj_t *shared_channel_rows[SHARED_CHANNEL_CHOICES];
static int tuner_sharing;
static int shared_channels = 1;
static char tuner_app_channel[UI_LONG_TEXT];
static void (*choose_tuner_sharing)(int enabled);
static void (*choose_shared_channels)(int count);
static struct ui_computer computers[UI_COMPUTERS_LIMIT];
static int computer_count;
static char box_address[UI_TEXT];
static char box_version[UI_TEXT];
static char version_text[UI_TEXT + 16];
static enum level level;
static lv_obj_t *wayfinding_bar;
static enum join_view join_view;
static int focused;
static int rows[LEVEL_COUNT];

static const char *wifi_summary(void);
static const char *tv_summary(void);
static const char *tv_remote_summary(void);
static const char *follow_tv_summary(void);
static const char *make_room_summary(void);
static const char *auto_delete_summary(void);
static const char *keep_deleted_summary(void);
static const char *restart_group_note_text(void);
static const char *radio_group_summary(void);
static const char *channel_scan_summary(void);
static const char *standby_after_summary(void);
static const char *sharing_summary(void);
static const char *games_summary(void);
static const char *game_pad_summary(void);
static const char *menu_sounds_summary(void);
static const char *network_symbol_summary(void);
static const char *play_next_summary(void);
static const char *scroll_bars_summary(void);
static const char *radio_move_summary(void);
static const char *radio_dim_summary(void);
static const char *radio_black_summary(void);
static const char *radio_group_note_text(void);
static const char *radio_menu_summary(void);
static const char *scroll_bar_inset_summary(void);
static int scroll_bar_inset_row(void);
static void choose_scroll_bar_inset(int row);
static int handle_scroll_bar_inset_key(enum ui_key key);
static const char *picture_size_summary(void);
static const char *backdrop_summary(void);
static const char *free_play_summary(void);
static void drop_free_play_choices(void);
static const char *games_group_summary(void);
static int known_game(int game);
static const char *your_games_summary(void);
static const char *channels_summary(void);
static const char *network_summary(void);
static const char *channel_favourites_summary(void);
static const char *station_favourites_summary(void);
static const char *shown_channels_summary(void);
static const char *shown_stations_summary(void);
static enum level favourites_page_for(enum level shown);
static void build_shown_page(lv_obj_t *panel, enum level shown, const char *const *titles,
  lv_obj_t **row_list);
static int row_waits_for_favourites(enum level opens);
static const char *online_summary(void);
static const char *ad_break_summary(void);
static const char *extra_time_summary(void);
static const char *keep_summary(void);
static const char *watch_channels_summary(void);
static const char *subtitles_summary(void);
static const char *clock_summary(void);
static const char *menu_title_summary(void);
static const char *menu_title_fade_summary(void);
static const char *resolution_summary(void);
static const char *surround_sound_summary(void);
static const char *developer_summary(void);
static const char *ssh_summary(void);
static const char *settings_lock_summary(void);
static const char *parental_summary(void);
static const char *parental_note(void);
static const char *rating_limit_summary(void);
static const char *unrated_summary(void);
static const char *blocked_summary(void);
static const char *hidden_summary(void);
static const char *version_summary(void);
static const char *updates_summary(void);
static void place_system_state(void);
static lv_obj_t *system_state;
static const char *network_note(void);
static const char *web_app_summary(void);
static const char *away_summary(void);
static const char *app_login_summary(void);
static const char *tuner_sharing_summary(void);
static const char *computers_summary(void);
static const char *bluetooth_summary(void);
static const char *voice_summary(void);
static const char *guide_summary(void);
static const char *guide_age(void);
static const char *screensaver_summary(void);

static const struct setting_group groups[GROUP_COUNT] = {
  {"System", LEVEL_SYSTEM, version_summary, NULL, {
    {"About", LEVEL_ABOUT, version_summary},
    {"Updates", LEVEL_UPDATES, updates_summary},
    {"Status", LEVEL_STATUS, ui_status_summary},
    {"Clock", LEVEL_CLOCK, clock_summary},
    {"Parental controls", LEVEL_PARENTAL, parental_summary},
    {"Developer", LEVEL_DEVELOPER, developer_summary},
    {"Restart and reset", LEVEL_RESTART_GROUP, NULL},
  }},
  {"Channels", LEVEL_CHANNELS_GROUP, NULL, NULL, {
    {"Favourite channels", LEVEL_FAVOURITES, channel_favourites_summary},
    {"Shown in Live TV and Guide", LEVEL_SHOWN_CHANNELS, shown_channels_summary},
    {"HD and SD", LEVEL_CHANNELS, channels_summary},
    {"Hide channels", LEVEL_HIDDEN_CHANNELS, hidden_summary},
    {"Radio", LEVEL_RADIO_GROUP, radio_group_summary},
    {"Logos and pictures", LEVEL_ONLINE, online_summary},
    {"Add channels", LEVEL_ADD_CHANNELS, ui_own_streams_group_summary},
    {"Update guide", LEVEL_GUIDE, guide_summary},
  }},
  {"Recordings", LEVEL_RECORDINGS_GROUP, NULL, NULL, {
    {"Extra recording time", LEVEL_EXTRA_TIME, extra_time_summary},
    {"Episodes to keep", LEVEL_KEEP_EPISODES, keep_summary},
    {UI_WATCHLIST_NAME " channels", LEVEL_WATCH_CHANNELS, watch_channels_summary},
    {"Playback", LEVEL_PLAYBACK, NULL},
    {"Share recordings and live TV", LEVEL_SHARE_RECORDINGS, NULL},
    {"Disk space", LEVEL_DISK_SPACE, ui_disk_space_summary},
  }},
  {"Picture and sound", LEVEL_PICTURE_AND_SOUND, NULL, NULL, {
    {"Subtitles and audio", LEVEL_SUBTITLES, subtitles_summary},
    {"Picture", LEVEL_PICTURE, resolution_summary},
    {"Sound", LEVEL_SOUND, NULL},
    {"Screensaver", LEVEL_SCREENSAVER, screensaver_summary},
    {"Menu title", LEVEL_MENU_TITLE, menu_title_summary},
    {"Play menu sounds", LEVEL_MENU_SOUNDS, menu_sounds_summary},
    {"Scroll bars", LEVEL_SCROLL_BARS, scroll_bars_summary},
  }},
  {"Power and remote", LEVEL_POWER_AND_REMOTE, NULL, NULL, {
    {"Power", LEVEL_POWER, NULL},
    {"Fetch Bluetooth remote", LEVEL_BLUETOOTH, bluetooth_summary},
    {"Voice search", LEVEL_VOICE, voice_summary},
    {"Remote buttons", LEVEL_REMOTE_BUTTONS, ui_remote_buttons_summary},
    {"Use the TV remote", LEVEL_TV_REMOTE, tv_remote_summary},
    {"Use another remote", LEVEL_REMOTE, NULL},
  }},
  {"Network", LEVEL_NETWORK, network_summary, network_note, {
    {"Wi-Fi", LEVEL_WIFI, wifi_summary},
    {"IP address", LEVEL_IP_ADDRESS, ui_ip_address_summary},
    {"Web app", LEVEL_WEB_APP, web_app_summary},
    {"Away from home", LEVEL_AWAY, away_summary},
    {"Paired computers", LEVEL_COMPUTERS, computers_summary},
    {"Always show network symbol", LEVEL_NETWORK_SYMBOL, network_symbol_summary},
  }},
  {"Games", LEVEL_GAMES_SETTINGS, games_group_summary, NULL, {
    {"Show games in the menu", LEVEL_GAMES, games_summary},
    {"Play a game", LEVEL_PLAY_GAME, NULL},
    {"Allow free play", LEVEL_GAMES_FREE_PLAY, free_play_summary},
    {"Your games", LEVEL_YOUR_GAMES, your_games_summary},
    {"Add your own games", LEVEL_ADD_GAMES, NULL},
    {"Game pad", LEVEL_GAME_PAD, game_pad_summary},
    {"Picture size", LEVEL_GAME_PICTURE_SIZE, picture_size_summary},
    {"Show background effects", LEVEL_GAME_BACKDROP, backdrop_summary},
  }},
  {"Kids", LEVEL_KIDS_MENU, ui_kids_menu_summary, NULL, {
    {"Show Kids in the menu", LEVEL_KIDS_SHOW, ui_kids_shown_summary},
    {"Channels", LEVEL_KIDS_CHANNELS, ui_kids_channels_summary},
    {"Recordings", LEVEL_KIDS_RECORDINGS, ui_kids_recordings_summary},
    {"Games", LEVEL_KIDS_GAMES, ui_kids_games_summary},
    {"Kids menu rating limit", LEVEL_KIDS_LIMIT, ui_kids_limit_summary},
    {"Lock the kids menu", LEVEL_KIDS_LOCK, ui_kids_lock_summary},
    {"Buttons to leave Kids", LEVEL_KIDS_BUTTONS, ui_kids_buttons_summary},
    {"Bedtime", LEVEL_KIDS_BEDTIME, ui_kids_bedtime_summary},
    {"Intro", LEVEL_KIDS_INTRO, ui_kids_intro_summary},
  }},
  {"Power", LEVEL_POWER, NULL, NULL, {
    {"TV power", LEVEL_TV, tv_summary},
    {"Standby with the TV", LEVEL_FOLLOW_TV, follow_tv_summary},
    {"Standby after no use", LEVEL_STANDBY_AFTER, standby_after_summary},
    {"Sleep timer", LEVEL_SLEEP_TIMER, ui_sleep_summary},
  }},
  {"Share recordings and live TV", LEVEL_SHARE_RECORDINGS, NULL, NULL, {
    {"Share with other devices", LEVEL_SHARING, sharing_summary},
    {"Let other apps use recordings", LEVEL_APP_LOGIN, app_login_summary},
    {"Let Plex and Jellyfin use the tuners", LEVEL_TUNER_SHARING, tuner_sharing_summary},
  }},
  {"Radio screen", LEVEL_RADIO_SCREEN, NULL, radio_group_note_text, {
    {"Move the details", LEVEL_RADIO_MOVE, radio_move_summary},
    {"Dim the details", LEVEL_RADIO_DIM, radio_dim_summary},
    {"Turn the screen black", LEVEL_RADIO_BLACK, radio_black_summary},
  }},
  {"Parental controls", LEVEL_PARENTAL, NULL, parental_note, {
    {"Rating limit", LEVEL_RATING_LIMIT, rating_limit_summary},
    {"Blocked channels", LEVEL_BLOCKED_CHANNELS, blocked_summary},
    {"Programmes with no rating", LEVEL_UNRATED, unrated_summary},
    {"When the PIN is needed", LEVEL_PIN_WHEN, ui_pin_when_summary},
    {"Unlock duration", LEVEL_UNLOCK_DURATION, ui_unlock_duration_summary},
    {"Lock Settings with a PIN", LEVEL_SETTINGS_LOCK, settings_lock_summary},
  }},
  {"Restart and reset", LEVEL_RESTART_GROUP, NULL, restart_group_note_text, {
    {"Restart Freetvbox", LEVEL_RESTART, NULL},
    {"Reset settings", LEVEL_RESET, NULL},
  }},
  {"Developer", LEVEL_DEVELOPER, NULL, NULL, {
    {"SSH access", LEVEL_SSH_ACCESS, ssh_summary},
    {"MCP server", LEVEL_MCP_SERVER, ui_mcp_summary},
    {"HTTP API", LEVEL_HTTP_API, NULL},
  }},
  {"Radio", LEVEL_RADIO_GROUP, NULL, NULL, {
    {"Show radio in the menu", LEVEL_RADIO_MENU, radio_menu_summary},
    {"Favourite radio stations", LEVEL_FAVOURITE_STATIONS, station_favourites_summary},
    {"Shown in Radio", LEVEL_SHOWN_STATIONS, shown_stations_summary},
    {"Radio screen", LEVEL_RADIO_SCREEN, NULL},
  }},
  {"Picture", LEVEL_PICTURE, NULL, NULL, {
    {"Resolution", LEVEL_RESOLUTION, resolution_summary},
    {"4:3 programmes", LEVEL_FOUR_THREE, ui_four_three_summary},
    {"Picture rate", LEVEL_PICTURE_RATE, ui_picture_rate_summary},
  }},
  {"Add channels", LEVEL_ADD_CHANNELS, NULL, NULL, {
    {"Scan for channels", LEVEL_CHANNEL_SCAN, channel_scan_summary},
    {"Your streams", LEVEL_OWN_STREAMS, ui_own_streams_summary},
  }},
  {"Sound", LEVEL_SOUND, NULL, NULL, {
    {"Surround sound", LEVEL_SURROUND_SOUND, surround_sound_summary},
  }},
  {"Disk space", LEVEL_DISK_SPACE, NULL, ui_disk_space_note, {
    {"Make room for new recordings", LEVEL_MAKE_ROOM, make_room_summary},
    {"Auto-delete watched recordings", LEVEL_AUTO_DELETE, auto_delete_summary},
    {"Keep deleted recordings", LEVEL_KEEP_DELETED, keep_deleted_summary},
  }},
  {"Playback", LEVEL_PLAYBACK, NULL, NULL, {
    {"Skip length", LEVEL_SKIP_LENGTH, ui_skip_length_summary},
    {"Ad break detection", LEVEL_AD_BREAKS, ad_break_summary},
    {"Play the next episode automatically", LEVEL_PLAY_NEXT, play_next_summary},
    {"Pause and rewind live TV", LEVEL_LIVE_PAUSE, ui_live_pause_summary},
  }},
};

static lv_obj_t *build_page(lv_obj_t *panel, enum level shown, const char *heading);
static void fit_one_line(lv_obj_t *label);
static int heading_y(void);
static void build_top_page(lv_obj_t *panel);
static void build_group_page(lv_obj_t *panel, int group);
static void build_about_page(lv_obj_t *panel);
static void build_web_app_page(lv_obj_t *panel);
static int whole_rows_height(int room);
static lv_obj_t *build_rows(lv_obj_t *page, int y);
static lv_obj_t *build_row(lv_obj_t *parent, const char *title);
static lv_obj_t *build_row_with_note(lv_obj_t *parent, const char *title, const char *note);
static lv_obj_t *build_setting_below_choices(lv_obj_t *page, int choice_count, const char *title);
static int note_below_setting_y(int choice_count);
static int icon_child_count(lv_obj_t *row);
static lv_obj_t *build_button(lv_obj_t *page, int y, const char *title);
static lv_obj_t *build_message(lv_obj_t *page, const lv_font_t *font, uint32_t colour, int y);
static void build_lock(lv_obj_t *row);
static void build_bars(lv_obj_t *row);
static void build_dot(lv_obj_t *row);
static void build_wifi_page(lv_obj_t *panel);
static void build_ip_address_pages(lv_obj_t *panel);
static int handle_ip_address_edit_key(enum ui_key key);
static void build_password_page(lv_obj_t *panel);
static void build_join_page(lv_obj_t *panel);
static void build_clock_page(lv_obj_t *panel);
static void build_menu_title_pages(lv_obj_t *panel);
static void refresh_menu_title_rows(void);
static void choose_menu_title(int row);
static void choose_menu_title_fade(int row);
static void open_menu_title_name(void);
static void handle_menu_title_name_key(enum ui_key key);
static void trim_spaces(char *text);
static void build_resolution_page(lv_obj_t *panel);
static void build_surround_sound_page(lv_obj_t *panel);
static void choose_surround_sound(int row);
static void build_channels_page(lv_obj_t *panel);
static void build_favourite_page(lv_obj_t *panel, int radio);
static void build_shown_channels_page(lv_obj_t *panel);
static void build_hidden_channels_page(lv_obj_t *panel);
static void refresh_hidden_channels(void);
static void show_hidden_rows(void);
static void toggle_hidden_channel(int row);
static void add_hidden_hints(void);
static void refresh_favourites(void);
static lv_obj_t *build_column_list(lv_obj_t *page, int x);
static void show_column(lv_obj_t *list, const int *indices, int count, int focus,
  int in_favourites);
static int on_favourite_page(void);
static int favourite_kind(void);
static int kind_channels(int radio, int *indices);
static int kind_favourites(int radio, int *indices);
static int kind_favourite_row(int number);
static void refresh_favourite_tally(int radio);
static void dim_unready_rows(void);
static int row_unready(enum level opens);
static lv_obj_t *build_column_row(lv_obj_t *list);
static void scroll_to_row(lv_obj_t *list, lv_obj_t *row);
static void show_column_row(lv_obj_t *row, int index, int row_focused, int in_favourites);
static int handle_favourites_key(enum ui_key key);
static int handle_channel_column_key(enum ui_key key);
static int handle_lifted_key(enum ui_key key);
static void remove_focused_favourite(int chosen);
static void cancel_lift(void);
static int focused_favourite_number(void);
static void add_favourite_hints(void);
static void toggle_kind_favourite(int row);
static void build_tv_page(lv_obj_t *panel);
static void build_tv_remote_page(lv_obj_t *panel);
static void build_follow_tv_page(lv_obj_t *panel);
static void build_make_room_page(lv_obj_t *panel);
static void build_auto_delete_page(lv_obj_t *panel);
static void build_channel_scan_page(lv_obj_t *panel);
static void refresh_channel_scan(void);
static void ask_to_scan(void);
static int handle_channel_scan_key(enum ui_key key);
static void add_channel_scan_hints(void);
static int channel_scan_running(void);
static const char *describe_channel_scan(void);
static const char *describe_finished_scan(const struct ui_channel_scan_status *scan);
static void build_standby_after_page(lv_obj_t *panel);
static int standby_after_row(void);
static void build_sharing_page(lv_obj_t *panel);
static void build_games_page(lv_obj_t *panel);
static void build_menu_sounds_page(lv_obj_t *panel);
static void build_network_symbol_page(lv_obj_t *panel);
static void build_play_next_page(lv_obj_t *panel);
static void build_radio_pages(lv_obj_t *panel);
static void build_choice_page(lv_obj_t *panel, enum level shown, const char *heading,
  const char *const *titles, int count, lv_obj_t **row_list);
static void build_scroll_bars_page(lv_obj_t *panel);
static void build_scroll_bar_inset_page(lv_obj_t *panel);
static void build_picture_size_page(lv_obj_t *panel);
static void build_backdrop_page(lv_obj_t *panel);
static void build_free_play_page(lv_obj_t *panel);
static void show_picture_notes(void);
static lv_obj_t *build_games_host(lv_obj_t *panel, enum level shown, const char *heading);
static void build_add_games_page(lv_obj_t *panel);
static void build_delete_game_page(lv_obj_t *panel);
static void build_start_over_page(lv_obj_t *panel);
static int handle_your_games_key(enum ui_key key);
static void add_your_games_hints(void);
static void refresh_delete_game(void);
static void refresh_start_over(void);
static void host_games(enum level shown);
static void build_voice_page(lv_obj_t *panel);
static void refresh_voice(void);
static void build_online_page(lv_obj_t *panel);
static void toggle_online_row(int row);
static void refresh_online(void);
static void build_ad_break_page(lv_obj_t *panel);
static void toggle_ad_break_row(int row);
static void refresh_ad_breaks(void);
static void build_extra_time_page(lv_obj_t *panel);
static void cycle_extra_time_row(int row);
static void refresh_extra_time(void);
static void build_keep_page(lv_obj_t *panel);
static void build_watch_channels_page(lv_obj_t *panel);
static void choose_watch_channels(int row);
static void refresh_watch_channels(void);
static void choose_keep(int row);
static int keep_row(void);
static void refresh_keep(void);
static void build_remote_page(lv_obj_t *panel);
static void build_remote_button_pages(lv_obj_t *panel);
static void choose_button_place(int row);
static void refresh_remote_buttons(void);
static int handle_remote_buttons_key(enum ui_key key);
static void choose_button_remove_row(int row);
static void add_remote_button_hints(void);
static void build_bluetooth_page(lv_obj_t *panel);
static void build_bluetooth_pair_page(lv_obj_t *panel);
static void build_bluetooth_forget_page(lv_obj_t *panel);
static int bluetooth_usable(void);
static int voice_remote_paired(void);
static int bluetooth_row_count(void);
static int handle_bluetooth_key(enum ui_key key);
static void choose_bluetooth_row(int row);
static void offer_pairing(void);
static void start_pairing(void);
static int pairing_runs(void);
static void handle_pair_key(enum ui_key key);
static void stop_pairing_on_leave(enum level next);
static void forget_paired_remote(int row);
static void refresh_bluetooth(void);
static struct remote_view remote_intro_view(void);
static struct remote_view remote_pairing_view(void);
static struct remote_view paired_view(void);
static const char *known_remote_name(void);
static const char *bluetooth_status_line(void);
static void build_remote_panel(struct remote_panel *panel, lv_obj_t *page);
static lv_obj_t *build_remote_column(lv_obj_t *parent, lv_flex_flow_t flow);
static lv_obj_t *build_remote_line(lv_obj_t *parent, const lv_font_t *font, uint32_t colour);
static void show_remote_panel(const struct remote_panel *panel, const struct remote_view *view,
  int button_focused);
static void show_remote_line(lv_obj_t *line, const char *text);
static void build_game_pad_pages(lv_obj_t *panel);
static void build_game_pad_page(lv_obj_t *panel);
static void build_game_pad_pair_page(lv_obj_t *panel);
static void build_game_pad_steps(lv_obj_t *page);
static void build_game_pad_forget_page(lv_obj_t *panel);
static int handle_game_pad_key(enum ui_key key);
static int handle_game_pad_pair_key(enum ui_key key);
static void start_game_pad_search(void);
static void pair_focused_game_pad(void);
static void forget_game_pad(int row);
static void stop_game_pad_search_on_leave(enum level next);
static enum pad_view game_pad_view(void);
static void refresh_game_pad(void);
static void refresh_game_pad_pair(void);
static void show_pad_progress(const char *text);
static void show_pad_message(const char *message, const char *note, const char *button);
static void show_pad_rows(void);
static void add_game_pad_hints(void);
static void set_shown(lv_obj_t *object, int shown);
static void show_game_pad_link_change(const struct ui_game_pad *next);
static void cancel_game_pad_pairing(void);
static void build_developer_page(lv_obj_t *panel);
static void build_settings_lock_page(lv_obj_t *panel);
static void build_parental_pages(lv_obj_t *panel);
static void build_pin_times_pages(lv_obj_t *panel);
static int handle_pin_hours_key(enum ui_key key);
static void refresh_pin_times(void);
static void add_pin_hours_hints(void);
static int group_note_scrolls(int group);
static void show_group_focus(int group, int row);
static void end_on_whole_row(lv_obj_t *list, lv_obj_t *last);
static int handle_disk_space_key(enum ui_key key);
static void toggle_keep_deleted(void);
static void add_disk_space_hints(void);
static void choose_rating_limit(int row);
static void choose_unrated(int row);
static void toggle_blocked_channel(int row);
static int parental_value_protects(enum level shown, int value);
static void ask_for_new_pin(enum level shown, int value, const char *uuid);
static void new_pin_chosen(int passed);
static void apply_parental(enum level shown, int value, const char *uuid);
static void refresh_parental(void);
static void show_blocked_rows(void);
static void add_blocked_hints(void);
static int handle_settings_lock_key(enum ui_key key);
static void choose_settings_lock(int row);
static void settings_lock_chosen(int passed);
static void add_settings_lock_hints(void);
static void build_updates_page(lv_obj_t *panel);
static void build_restart_page(lv_obj_t *panel);
static void build_guide_page(lv_obj_t *panel);
static void refresh_restart(void);
static void refresh_guide(void);
static const struct restart_block *restart_block(void);
static int guide_updating(void);
static void choose_update_row(int row);
static void refresh_updates(void);
static void describe_last_check(char *out, size_t size);
static const char *update_note(char *out, size_t size);
static const char *update_problem(void);
static int update_row_count(void);
static int update_row_shown(enum update_row row);
static enum update_row update_row_at(int index);
static void build_developer_confirm_page(lv_obj_t *panel);
static void build_away_pages(lv_obj_t *panel);
static int handle_away_key(enum ui_key key);
static void choose_away_row(int row);
static void refresh_away(void);
static void add_away_hints(void);
static void build_app_login_page(lv_obj_t *panel);
static void build_tuner_sharing_page(lv_obj_t *panel);
static void build_shared_channels_page(lv_obj_t *panel);
static void refresh_tuner_sharing(void);
static int tuner_sharing_row_count(void);
static void choose_tuner_sharing_row(int row);
static void choose_shared_channels_row(int row);
static int handle_app_login_key(enum ui_key key);
static void choose_app_login_row(int row);
static void refresh_app_login(void);
static void add_app_login_hints(void);
static int app_login_resettable(void);
static void build_computer_pages(lv_obj_t *panel);
static int handle_computers_key(enum ui_key key);
static void choose_computer_remove_row(int row);
static void refresh_computers(void);
static void add_computer_hints(void);
static int focused_computer(void);
static void find_asked_computer(const char *id);
static void build_subtitles_page(lv_obj_t *panel);
static void toggle_subtitles_row(int row);
static void refresh_subtitles(void);
static void build_subtitle_style_page(lv_obj_t *panel);
static void build_screensaver_page(lv_obj_t *panel);
static void build_screensaver_start_page(lv_obj_t *panel);
static void build_corner_goals_page(lv_obj_t *panel);
static void choose_corner_goals(int row);
static void refresh_corner_goals(void);
static void build_sleep_page(lv_obj_t *panel);
static void choose_sleep_minutes(int row);
static void refresh_sleep(void);
static int sleep_row(void);
static void choose_screensaver_row(int row);
static void choose_screensaver_minutes(int row);
static int screensaver_choice_row(void);
static void refresh_screensaver(void);
static void cycle_style_row(int row);
static int next_background(int background);
static void refresh_subtitle_style(void);
static const char *style_summary(void);
static void choose_developer_row(int row);
static void refresh_developer(void);
static void show_developer_text(const char *intro, const char *command, const char *detail);
static int developer_row_count(void);
static int tv_row(int value);
static int handle_list_key(enum ui_key key, int count);
static int row_opens_page(void);
static int paged_row(enum ui_key key, int row, int count);
static lv_obj_t *paged_list(void);
static int rows_per_page(void);
static int paged_row_count(void);
static int go_back(void);
static void close_page(void);
static void enter(enum level next);
static void open_level(enum level next);
static enum level parent_of(enum level shown);
static int group_of_level(enum level shown);
static int group_row_count(int group);
static int row_hidden(enum level opens);
static lv_obj_t *group_row_object(int group, int row);
static const struct setting_row *group_row(int group, int row);
static void build_mcp_pages(lv_obj_t *panel);
static int mcp_level(enum level shown);
static enum ui_mcp_page mcp_page(enum level shown);
static int handle_mcp_key(enum ui_key key);
static void choose_mcp_row(int row);
static void refresh_mcp(void);
static void add_mcp_hints(void);
static int kids_level(enum level shown);
static enum ui_kids_page kids_page(enum level shown);
static int handle_kids_key(enum ui_key key);
static void refresh_kids_pages(void);
static void add_kids_hints(void);
static void build_kids_pages(lv_obj_t *panel);
static int root_rows(void);
static int group_row_opening(int group, enum level opens);
static enum level level_of_place(enum ui_place place);
static enum ui_place place_of_level(enum level shown);
static void open_group(int row);
static void open_group_row(enum level child);
static int level_needs_pin(enum level shown);
static int row_opening(enum level parent, enum level child);
static void activate(void);
static void choose_network(int index);
static void handle_password_key(enum ui_key key);
static void handle_join_ok(void);
static void show_join(enum join_view view);
static void start_scan(void);
static void sort_networks(void);
static void rebuild_wifi_list(void);
static void refresh(void);
static void refresh_wayfinding(void);
static const char *back_title(void);
static void refresh_groups(void);
static void show_automatic_format(void);
static void show_summary(lv_obj_t *row, summary_fn summary);
static void refresh_clock_dots(void);
static void refresh_scroll_bar_inset(void);
static void refresh_choice_dots(lv_obj_t *const *row_list, int count, int chosen);
static void refresh_choice_page(lv_obj_t *const *row_list, int count, int chosen,
  enum level shown);
static void refresh_wifi_note(void);
static void keep_focus_clamped_to_networks(void);
static void add_wifi_hints(void);
static void add_about_hints(void);
static int welcome_video_available;
static int handle_about_key(enum ui_key key);
static int handle_wifi_key(enum ui_key key);
static void style_rows(lv_obj_t *const *row_list, int count, int row);
static void style_row(lv_obj_t *row, int focused_row);
static void style_row_note(lv_obj_t *row, int focused_row);
static void style_wifi_rows(void);
static void style_icons(lv_obj_t *row, uint32_t lit, uint32_t unlit);
static lv_obj_t *wifi_row(int index);
static int wifi_choice_count(void);
static int scan_row_enabled(void);
static int find_network(const char *ssid);
static int network_rank(const struct ui_wifi_network *network);

lv_obj_t *ui_settings_create(lv_obj_t *screen) {
  lv_obj_t *panel = ui_panel(screen);
  build_top_page(panel);
  for (int i = 0; i < GROUP_COUNT; i++) build_group_page(panel, i);
  ui_disk_space_create(pages[LEVEL_DISK_SPACE], group_notes[group_of_level(LEVEL_DISK_SPACE)]);
  build_wifi_page(panel);
  build_ip_address_pages(panel);
  build_password_page(panel);
  build_join_page(panel);
  build_channels_page(panel);
  build_favourite_page(panel, 0);
  build_favourite_page(panel, 1);
  build_shown_channels_page(panel);
  build_hidden_channels_page(panel);
  build_online_page(panel);
  build_ad_break_page(panel);
  build_extra_time_page(panel);
  ui_skip_length_create(build_page(panel, LEVEL_SKIP_LENGTH, "Skip length"));
  ui_live_pause_create(build_page(panel, LEVEL_LIVE_PAUSE, "Pause and rewind live TV"));
  build_keep_page(panel);
  build_watch_channels_page(panel);
  build_clock_page(panel);
  build_menu_title_pages(panel);
  build_resolution_page(panel);
  ui_four_three_create(build_page(panel, LEVEL_FOUR_THREE, "4:3 programmes"));
  ui_picture_rate_create(build_page(panel, LEVEL_PICTURE_RATE, "Picture rate"));
  build_surround_sound_page(panel);
  build_tv_page(panel);
  build_tv_remote_page(panel);
  build_follow_tv_page(panel);
  build_make_room_page(panel);
  build_auto_delete_page(panel);
  build_channel_scan_page(panel);
  ui_weak_channels_create(build_page(panel, LEVEL_WEAK_CHANNELS, "Weak channels"), HEADED_ROWS_Y);
  build_standby_after_page(panel);
  build_sharing_page(panel);
  build_games_page(panel);
  build_menu_sounds_page(panel);
  build_network_symbol_page(panel);
  build_play_next_page(panel);
  build_radio_pages(panel);
  build_scroll_bars_page(panel);
  build_scroll_bar_inset_page(panel);
  build_picture_size_page(panel);
  build_backdrop_page(panel);
  build_free_play_page(panel);
  play_game_host = build_games_host(panel, LEVEL_PLAY_GAME, "Play a game");
  your_games_host = build_games_host(panel, LEVEL_YOUR_GAMES, "Your games");
  build_add_games_page(panel);
  build_delete_game_page(panel);
  build_start_over_page(panel);
  build_voice_page(panel);
  build_remote_page(panel);
  build_remote_button_pages(panel);
  build_bluetooth_page(panel);
  build_bluetooth_pair_page(panel);
  build_bluetooth_forget_page(panel);
  build_game_pad_pages(panel);
  build_updates_page(panel);
  build_restart_page(panel);
  ui_reset_create(build_page(panel, LEVEL_RESET, NULL));
  build_guide_page(panel);
  build_developer_page(panel);
  build_settings_lock_page(panel);
  build_parental_pages(panel);
  build_pin_times_pages(panel);
  build_kids_pages(panel);
  build_developer_confirm_page(panel);
  build_mcp_pages(panel);
  build_subtitles_page(panel);
  build_subtitle_style_page(panel);
  build_screensaver_page(panel);
  build_screensaver_start_page(panel);
  build_corner_goals_page(panel);
  build_sleep_page(panel);
  build_about_page(panel);
  build_web_app_page(panel);
  ui_own_streams_create(build_page(panel, LEVEL_OWN_STREAMS, "Your streams"), HEADED_ROWS_Y);
  build_away_pages(panel);
  build_app_login_page(panel);
  build_tuner_sharing_page(panel);
  build_shared_channels_page(panel);
  build_computer_pages(panel);
  ui_status_create(build_page(panel, LEVEL_STATUS, NULL));
  wayfinding_bar = ui_hint_bar(panel, ROW_WIDTH, CONTENT_HEIGHT - ui_px(26));
  open_level(LEVEL_TOP);
  refresh();
  return panel;
}

int ui_settings_handle_key(enum ui_key key) {
  int handled = 1;
  const int group = group_of_level(level);
  if (level == LEVEL_TOP) handled = handle_list_key(key, root_rows());
  else if (level == LEVEL_STATUS) handled = ui_status_handle_key(key) || go_back();
  else if (level == LEVEL_DISK_SPACE) handled = handle_disk_space_key(key);
  else if (group >= 0) handled = handle_list_key(key, group_row_count(group));
  else if (level == LEVEL_WIFI) handled = handle_wifi_key(key);
  else if (level == LEVEL_IP_ADDRESS) handled = handle_list_key(key, UI_IP_ADDRESS_ROWS);
  else if (level == LEVEL_IP_ADDRESS_EDIT) handled = handle_ip_address_edit_key(key);
  else if (level == LEVEL_CHANNELS) handled = handle_list_key(key, UI_CHANNEL_FILTER_COUNT);
  else if (level == LEVEL_SHOWN_CHANNELS) handled = handle_list_key(key, 2);
  else if (level == LEVEL_SHOWN_STATIONS) handled = handle_list_key(key, 2);
  else if (on_favourite_page()) handled = handle_favourites_key(key);
  else if (level == LEVEL_ONLINE) handled = handle_list_key(key, ONLINE_COUNT);
  else if (level == LEVEL_AD_BREAKS) handled = handle_list_key(key, AD_BREAK_ROW_COUNT);
  else if (level == LEVEL_EXTRA_TIME) handled = handle_list_key(key, EXTRA_TIME_ROW_COUNT);
  else if (level == LEVEL_KEEP_EPISODES) handled = handle_list_key(key, KEEP_CHOICE_COUNT);
  else if (level == LEVEL_SKIP_LENGTH) handled = handle_list_key(key, UI_SKIP_ROWS);
  else if (level == LEVEL_LIVE_PAUSE) handled = handle_list_key(key, UI_LIVE_PAUSE_CHOICES);
  else if (level == LEVEL_WATCH_CHANNELS) {
    handled = handle_list_key(key, RECORDING_CHANNELS_COUNT);
  }
  else if (level == LEVEL_CLOCK) handled = handle_list_key(key, 2);
  else if (level == LEVEL_MENU_TITLE) handled = handle_list_key(key, MENU_TITLE_PAGE_ROWS);
  else if (level == LEVEL_MENU_TITLE_NAME) handle_menu_title_name_key(key);
  else if (level == LEVEL_MENU_TITLE_FADE) handled = handle_list_key(key, 2);
  else if (level == LEVEL_RESOLUTION) handled = handle_list_key(key, UI_RESOLUTION_COUNT);
  else if (level == LEVEL_FOUR_THREE) handled = handle_list_key(key, UI_FOUR_THREE_COUNT);
  else if (level == LEVEL_PICTURE_RATE) handled = handle_list_key(key, UI_PICTURE_RATE_COUNT);
  else if (level == LEVEL_SURROUND_SOUND) handled = handle_list_key(key, UI_SURROUND_COUNT);
  else if (level == LEVEL_TV) handled = handle_list_key(key, 2);
  else if (level == LEVEL_TV_REMOTE) handled = handle_list_key(key, 2);
  else if (level == LEVEL_FOLLOW_TV) handled = handle_list_key(key, 2);
  else if (level == LEVEL_MAKE_ROOM) handled = handle_list_key(key, 2);
  else if (level == LEVEL_AUTO_DELETE) handled = handle_list_key(key, 2);
  else if (level == LEVEL_CHANNEL_SCAN) handled = handle_channel_scan_key(key);
  else if (level == LEVEL_WEAK_CHANNELS) handled = ui_weak_channels_handle_key(key) || go_back();
  else if (level == LEVEL_STANDBY_AFTER) {
    handled = handle_list_key(key, STANDBY_AFTER_CHOICE_COUNT);
  }
  else if (level == LEVEL_SHARING) handled = handle_list_key(key, 2);
  else if (level == LEVEL_GAMES) handled = handle_list_key(key, 2);
  else if (level == LEVEL_MENU_SOUNDS) handled = handle_list_key(key, 2);
  else if (level == LEVEL_NETWORK_SYMBOL) handled = handle_list_key(key, 2);
  else if (level == LEVEL_PLAY_NEXT) handled = handle_list_key(key, 2);
  else if (level == LEVEL_RADIO_MOVE) handled = handle_list_key(key, UI_RADIO_MOVE_COUNT);
  else if (level == LEVEL_RADIO_DIM) handled = handle_list_key(key, UI_RADIO_DIM_COUNT);
  else if (level == LEVEL_RADIO_BLACK) handled = handle_list_key(key, UI_RADIO_BLACK_COUNT);
  else if (level == LEVEL_RADIO_MENU) handled = handle_list_key(key, 2);
  else if (level == LEVEL_SCROLL_BARS) handled = handle_list_key(key, SCROLL_BARS_PAGE_ROWS);
  else if (level == LEVEL_SCROLL_BAR_INSET) handled = handle_scroll_bar_inset_key(key);
  else if (level == LEVEL_GAME_PICTURE_SIZE) handled = handle_list_key(key, 2);
  else if (level == LEVEL_GAME_BACKDROP) handled = handle_list_key(key, 2);
  else if (level == LEVEL_GAMES_FREE_PLAY) handled = handle_list_key(key, 2);
  else if (level == LEVEL_PLAY_GAME) {
    if (!ui_games_handle_key(key)) handled = go_back();
  }
  else if (level == LEVEL_YOUR_GAMES) handled = handle_your_games_key(key);
  else if (level == LEVEL_DELETE_GAME) handled = handle_list_key(key, 2);
  else if (level == LEVEL_START_OVER) handled = handle_list_key(key, 2);
  else if (level == LEVEL_REMOTE_BUTTONS) handled = handle_remote_buttons_key(key);
  else if (level == LEVEL_BUTTON_REMOVE) handled = handle_list_key(key, 2);
  else if (level == LEVEL_BUTTON_PLACE) handled = handle_list_key(key, UI_BUTTON_PLACE_COUNT);
  else if (level == LEVEL_BUTTON_CHANNEL) {
    handled = handle_list_key(key, ui_remote_button_channel_count());
  }
  else if (level == LEVEL_VOICE) handled = handle_list_key(key, 2);
  else if (level == LEVEL_UPDATES) handled = handle_list_key(key, update_row_count());
  else if (level == LEVEL_RESET) handled = ui_reset_handle_key(key) || go_back();
  else if (level == LEVEL_RESTART) handled = handle_list_key(key, restart_block() ? 1 : 2);
  else if (level == LEVEL_GUIDE) handled = handle_list_key(key, 1);
  else if (level == LEVEL_SSH_ACCESS) handled = handle_list_key(key, developer_row_count());
  else if (level == LEVEL_SSH_CONFIRM) handled = handle_list_key(key, 2);
  else if (level == LEVEL_SETTINGS_LOCK) handled = handle_settings_lock_key(key);
  else if (level == LEVEL_RATING_LIMIT) handled = handle_list_key(key, UI_LIMIT_COUNT);
  else if (level == LEVEL_UNRATED) handled = handle_list_key(key, 2);
  else if (kids_level(level)) handled = handle_kids_key(key);
  else if (mcp_level(level)) handled = handle_mcp_key(key);
  else if (level == LEVEL_PIN_WHEN) handled = handle_list_key(key, UI_PIN_WHEN_ROWS);
  else if (level == LEVEL_PIN_HOURS) handled = handle_pin_hours_key(key);
  else if (level == LEVEL_UNLOCK_DURATION) handled = handle_list_key(key, UI_UNLOCK_CHOICE_COUNT);
  else if (level == LEVEL_BLOCKED_CHANNELS) handled = handle_list_key(key, ui_channel_total());
  else if (level == LEVEL_HIDDEN_CHANNELS) handled = handle_list_key(key, ui_channel_total());
  else if (level == LEVEL_AWAY) handled = handle_away_key(key);
  else if (level == LEVEL_APP_LOGIN) handled = handle_app_login_key(key);
  else if (level == LEVEL_TUNER_SHARING) handled = handle_list_key(key, tuner_sharing_row_count());
  else if (level == LEVEL_SHARED_CHANNELS) handled = handle_list_key(key, SHARED_CHANNEL_CHOICES);
  else if (level == LEVEL_COMPUTERS) handled = handle_computers_key(key);
  else if (level == LEVEL_COMPUTER_REMOVE) handled = handle_list_key(key, 2);
  else if (level == LEVEL_AWAY_SIGN_OUT) handled = handle_list_key(key, 2);
  else if (level == LEVEL_SUBTITLES) handled = handle_list_key(key, SUBTITLES_ROW_COUNT);
  else if (level == LEVEL_SUBTITLE_STYLE) handled = handle_list_key(key, STYLE_ROW_COUNT);
  else if (level == LEVEL_SCREENSAVER) handled = handle_list_key(key, SCREENSAVER_ROW_COUNT);
  else if (level == LEVEL_SCREENSAVER_START) {
    handled = handle_list_key(key, SCREENSAVER_CHOICE_COUNT);
  }
  else if (level == LEVEL_CORNER_GOALS) handled = handle_list_key(key, UI_CORNER_GOALS_COUNT);
  else if (level == LEVEL_SLEEP_TIMER) handled = handle_list_key(key, UI_SLEEP_CHOICE_COUNT);
  else if (level == LEVEL_BLUETOOTH) handled = handle_bluetooth_key(key);
  else if (level == LEVEL_BLUETOOTH_FORGET) handled = handle_list_key(key, 2);
  else if (level == LEVEL_BLUETOOTH_PAIR) handle_pair_key(key);
  else if (level == LEVEL_GAME_PAD) handled = handle_game_pad_key(key);
  else if (level == LEVEL_GAME_PAD_PAIR) handled = handle_game_pad_pair_key(key);
  else if (level == LEVEL_GAME_PAD_FORGET) handled = handle_list_key(key, 2);
  else if (level == LEVEL_PASSWORD) handle_password_key(key);
  else if (level == LEVEL_ABOUT) handled = handle_about_key(key);
  else if (key == UI_KEY_BACK || key == UI_KEY_LEFT) handled = go_back();
  else if (key == UI_KEY_OK && level == LEVEL_JOIN) handle_join_ok();
  else if (key == UI_KEY_OK) activate();
  refresh();
  return handled;
}

void ui_settings_focus(int is_focused) {
  focused = is_focused;
  if (!focused) cancel_lift();
  if (!focused && level != LEVEL_TOP) {
    ui_keyboard_wipe();
    open_level(LEVEL_TOP);
  }
  refresh();
}

void ui_settings_open_place(enum ui_place place) {
  enum level target = level_of_place(place);
  if (row_waits_for_favourites(target)) target = favourites_page_for(target);
  if (target == LEVEL_VOICE && row_hidden(target)) target = LEVEL_BLUETOOTH;
  ui_keyboard_wipe();
  for (enum level child = target; child != LEVEL_TOP;) {
    const enum level parent = parent_of(child);
    rows[parent] = row_opening(parent, child);
    child = parent;
  }
  if (target == LEVEL_TOP) open_level(LEVEL_TOP);
  else enter(target);
  if (place == UI_PLACE_SCREENSAVER_PREVIEW) rows[LEVEL_SCREENSAVER] = SCREENSAVER_ROW_PREVIEW;
  if (target == LEVEL_STATUS) ui_status_open_place(place);
  refresh();
}

int ui_settings_page_needs_pin(void) {
  return level_needs_pin(level);
}

int ui_settings_place_needs_pin(enum ui_place place) {
  if (place == UI_PLACE_SETTINGS) return 0;
  const enum level target = level_of_place(place);
  return target == LEVEL_TOP || level_needs_pin(target);
}

enum ui_place ui_settings_place(void) {
  enum level shown = level;
  while (shown != LEVEL_TOP && place_of_level(shown) == UI_PLACE_NONE) shown = parent_of(shown);
  return shown == LEVEL_TOP ? UI_PLACE_SETTINGS : place_of_level(shown);
}

int ui_settings_on_status(void) {
  return focused && level == LEVEL_STATUS;
}

int ui_settings_row(void) {
  return rows[level];
}

int ui_settings_on_menu_title(void) {
  return focused && level == LEVEL_MENU_TITLE;
}

int ui_settings_on_address_edit(void) {
  return focused && level == LEVEL_IP_ADDRESS_EDIT;
}

int ui_settings_on_pin_hours(void) {
  return focused && level == LEVEL_PIN_HOURS;
}

int ui_settings_on_disk_space(void) {
  return focused && level == LEVEL_DISK_SPACE;
}

int ui_settings_on_mcp_keys(void) {
  return focused && level == LEVEL_MCP_KEYS;
}

int ui_settings_on_kids_menu(void) {
  return focused && (level == LEVEL_KIDS_MENU || kids_level(level));
}

int ui_settings_on_kids_bedtime(void) {
  return focused && level == LEVEL_KIDS_BEDTIME;
}

int ui_settings_on_kids_intro(void) {
  return focused && level == LEVEL_KIDS_INTRO;
}

int ui_settings_on_voice(void) {
  return focused && level == LEVEL_VOICE;
}

int ui_settings_on_away(void) {
  return focused && (level == LEVEL_AWAY || level == LEVEL_AWAY_SIGN_IN ||
    level == LEVEL_AWAY_SIGN_OUT);
}

int ui_settings_on_remote_buttons(void) {
  return focused && level == LEVEL_REMOTE_BUTTONS;
}

int ui_settings_on_bluetooth(void) {
  return focused && (level == LEVEL_BLUETOOTH || level == LEVEL_BLUETOOTH_PAIR ||
    level == LEVEL_BLUETOOTH_FORGET);
}

void ui_set_bluetooth(const struct ui_bluetooth *state) {
  const int group = group_of_level(LEVEL_POWER_AND_REMOTE);
  const enum level chosen = group_row(group, rows[LEVEL_POWER_AND_REMOTE])->opens;
  bluetooth = *state;
  rows[LEVEL_POWER_AND_REMOTE] = group_row_opening(group,
    row_hidden(chosen) ? LEVEL_BLUETOOTH : chosen);
  if (!bluetooth_row_count()) rows[LEVEL_BLUETOOTH] = 0;
  if (level == LEVEL_BLUETOOTH_FORGET && !bluetooth.paired) open_level(LEVEL_BLUETOOTH);
  if (level == LEVEL_VOICE && row_hidden(LEVEL_VOICE)) open_level(LEVEL_POWER_AND_REMOTE);
  refresh();
}

int ui_settings_on_game_pad(void) {
  return focused && (level == LEVEL_GAME_PAD || level == LEVEL_GAME_PAD_PAIR ||
    level == LEVEL_GAME_PAD_FORGET);
}

void ui_set_game_pad(const struct ui_game_pad *state) {
  show_game_pad_link_change(state);
  game_pad = *state;
  const int count = game_pad.found_count;
  if (rows[LEVEL_GAME_PAD_PAIR] >= count) rows[LEVEL_GAME_PAD_PAIR] = count > 0 ? count - 1 : 0;
  if (level == LEVEL_GAME_PAD_FORGET && !game_pad.saved) open_level(LEVEL_GAME_PAD);
  refresh();
}

int ui_settings_typing(void) {
  return focused && (level == LEVEL_PASSWORD || level == LEVEL_MENU_TITLE_NAME);
}

const char *ui_settings_typing_label(void) {
  if (level == LEVEL_MENU_TITLE_NAME) return lv_label_get_text(headings[LEVEL_MENU_TITLE_NAME]);
  return lv_label_get_text(password_heading);
}

void ui_settings_update_network(const struct ui_network *network) {
  if (network_kind != network->kind) {
    network_kind = network->kind;
    refresh();
  }
  if (strcmp(box_address, network->address)) {
    snprintf(box_address, sizeof box_address, "%s", network->address);
    ui_web_app_set_address(box_address);
    ui_own_streams_set_address(box_address);
    ui_mcp_set_address(box_address);
    refresh();
  }
  if (!strcmp(current_ssid, network->wifi_ssid)) return;
  snprintf(current_ssid, sizeof current_ssid, "%s", network->wifi_ssid);
  sort_networks();
  rebuild_wifi_list();
  refresh();
}

void ui_set_settings_handlers(const struct ui_settings_handlers *settings_handlers) {
  handlers = *settings_handlers;
}

void ui_set_wifi_networks(const struct ui_wifi_network *found, int count, int is_scanning) {
  char focused_ssid[UI_TEXT] = "";
  if (rows[LEVEL_WIFI] < network_count) {
    snprintf(focused_ssid, sizeof focused_ssid, "%s", networks[rows[LEVEL_WIFI]].ssid);
  }
  network_count = count < UI_WIFI_LIMIT ? count : UI_WIFI_LIMIT;
  memcpy(networks, found, sizeof networks[0] * (size_t)network_count);
  scanning = is_scanning;
  sort_networks();
  const int kept = find_network(focused_ssid);
  if (kept >= 0) rows[LEVEL_WIFI] = kept;
  keep_focus_clamped_to_networks();
  rebuild_wifi_list();
  refresh();
  ui_scroll_refit();
}

void ui_set_wifi_join(enum ui_wifi_join state) {
  if (level != LEVEL_JOIN || join_view == JOIN_OPEN_NETWORK) return;
  if (state == UI_WIFI_JOIN_CONNECTED) show_join(JOIN_CONNECTED);
  if (state == UI_WIFI_JOIN_FAILED) show_join(JOIN_FAILED);
  if (state == UI_WIFI_JOIN_SAVE_FAILED) show_join(JOIN_SAVE_FAILED);
  refresh();
}

void ui_set_tv_control(int enabled) {
  tv_control = enabled != 0;
  refresh();
}

void ui_set_voice_search(const struct ui_voice_search *fresh) {
  voice = *fresh;
  refresh();
}

void ui_set_tv_remote(int enabled) {
  tv_remote = enabled != 0;
  refresh();
}

void ui_set_follow_tv(int enabled) {
  follow_tv = enabled != 0;
  refresh();
}

void ui_set_keep_deleted(int keep) {
  keep_deleted = keep != 0;
  ui_recordings_set_keep_deleted(keep_deleted);
  refresh();
}

void ui_set_follow_late_programmes(int enabled) {
  follow_late_programmes = enabled != 0;
  refresh();
}

void ui_set_make_room(int enabled) {
  make_room = enabled != 0;
  refresh();
}

void ui_set_auto_delete_watched(int enabled) {
  auto_delete_watched = enabled != 0;
  refresh();
}

void ui_set_standby_after(int minutes) {
  standby_after = minutes;
  refresh();
}

void ui_set_recording_sharing(int enabled) {
  recording_sharing = enabled != 0;
  refresh();
}

void ui_settings_set_menu_sounds(int enabled) {
  menu_sounds = enabled != 0;
}

void ui_settings_set_network_symbol_always(int always) {
  network_symbol_always = always != 0;
  refresh();
}

void ui_settings_set_play_next_episode(int enabled) {
  play_next_episode = enabled != 0;
  refresh();
}

void ui_settings_set_hide_scroll_bars(int hide) {
  hide_scroll_bars = hide != 0;
}

void ui_settings_set_scroll_bar_inset(int design_px) {
  scroll_bar_inset = design_px;
}

void ui_set_games_free_play(int allowed) {
  games_free_play = allowed != 0;
  drop_free_play_choices();
}

int ui_settings_free_play_allowed(void) {
  return games_free_play;
}

static void drop_free_play_choices(void) {
  for (int game = 0; game < UI_BUILT_IN_GAMES; game++) {
    if (game_choices[game].difficulty != GAME_DIFFICULTY_FREE_PLAY) continue;
    if (games_free_play && game != UI_GOLF_GAME) continue;
    game_choices[game].difficulty = GAME_DIFFICULTY_EASY;
  }
}

void ui_set_game_choices(int game, const struct ui_game_choices *choices) {
  if (!known_game(game)) return;
  const int known_difficulty = choices->difficulty >= 0 &&
    choices->difficulty < GAME_DIFFICULTY_COUNT;
  const int known_voice = choices->voice >= 0 && choices->voice < UI_GAME_VOICE_COUNT;
  game_choices[game] = (struct ui_game_choices){
    known_difficulty ? choices->difficulty : GAME_DIFFICULTY_NORMAL, choices->simple != 0,
    known_voice ? choices->voice : UI_GAME_VOICE_AUSTRALIAN, choices->music != 0};
  drop_free_play_choices();
}

struct ui_game_choices ui_settings_game_choices(int game) {
  return game_choices[known_game(game) ? game : 0];
}

void ui_settings_save_game_choices(int game, const struct ui_game_choices *choices) {
  ui_set_game_choices(game, choices);
  if (handlers.set_game_choices && known_game(game)) {
    handlers.set_game_choices(game, &game_choices[game]);
  }
}

void ui_settings_play_game(int game) {
  if (handlers.play_game && known_game(game)) handlers.play_game(game);
}

void ui_set_game_tips_seen(int seen) {
  game_tips_seen = seen;
}

int ui_settings_game_tip_seen(int game) {
  return (game_tips_seen >> game) & 1;
}

void ui_settings_note_game_tip_seen(int game) {
  game_tips_seen |= 1 << game;
  if (handlers.set_game_tips_seen) handlers.set_game_tips_seen(game_tips_seen);
}

void ui_set_game_picture(const struct ui_game_picture *picture) {
  game_fill = picture->fill != 0;
  game_backdrop = picture->backdrop != 0;
  snprintf(fill_note_text, sizeof fill_note_text, "%s", picture->fill_note);
  snprintf(backdrop_note_text, sizeof backdrop_note_text, "%s", picture->backdrop_note);
  show_picture_notes();
}

void ui_settings_set_games_menu(int enabled) {
  games_menu = enabled != 0;
  refresh();
}

void ui_settings_refresh_status(void) {
  ui_weak_channels_update(focused);
  if (level == LEVEL_WEAK_CHANNELS && !ui_weak_channels_count()) close_page();
  if (wayfinding_bar && focused) refresh();
}

void ui_settings_refresh_kids(void) {
  if (wayfinding_bar) refresh();
}

void ui_settings_refresh_games(void) {
  if (wayfinding_bar) refresh();
}

void ui_set_updates(const struct ui_updates *state) {
  updates = *state;
  const int count = update_row_count();
  if (rows[LEVEL_UPDATES] >= count) rows[LEVEL_UPDATES] = count - 1;
  refresh();
}

const struct ui_updates *ui_settings_updates(void) {
  return &updates;
}

void ui_settings_close_page(void) {
  close_page();
  refresh();
}

void ui_settings_go_back(void) {
  if (handlers.revert_update) handlers.revert_update();
}

void ui_settings_check_updates(void) {
  if (handlers.check_updates) handlers.check_updates();
}

void ui_set_computers(const struct ui_computer *list, int count) {
  char asked[sizeof computers[0].id] = "";
  if (level == LEVEL_COMPUTER_REMOVE) {
    snprintf(asked, sizeof asked, "%s", computers[focused_computer()].id);
  }
  computer_count = count < UI_COMPUTERS_LIMIT ? count : UI_COMPUTERS_LIMIT;
  for (int i = 0; i < computer_count; i++) computers[i] = list[i];
  if (rows[LEVEL_COMPUTERS] >= computer_count) {
    rows[LEVEL_COMPUTERS] = computer_count ? computer_count - 1 : 0;
  }
  if (level == LEVEL_COMPUTER_REMOVE) find_asked_computer(asked);
  refresh();
}

static void find_asked_computer(const char *id) {
  for (int i = 0; i < computer_count; i++) {
    if (strcmp(computers[i].id, id)) continue;
    rows[LEVEL_COMPUTERS] = i;
    return;
  }
  open_level(LEVEL_COMPUTERS);
}

void ui_set_tuner_sharing(int enabled) {
  tuner_sharing = enabled != 0;
  if (!tuner_sharing && level == LEVEL_SHARED_CHANNELS) open_level(LEVEL_TUNER_SHARING);
  rows[LEVEL_TUNER_SHARING] = LV_MIN(rows[LEVEL_TUNER_SHARING], tuner_sharing_row_count() - 1);
  refresh();
}

void ui_set_tuner_sharing_handler(void (*choose)(int enabled)) {
  choose_tuner_sharing = choose;
}

void ui_set_shared_channels(int count) {
  shared_channels = LV_CLAMP(1, count, SHARED_CHANNEL_CHOICES);
  refresh();
}

void ui_set_shared_channels_handler(void (*choose)(int count)) {
  choose_shared_channels = choose;
}

void ui_settings_update_tuner_app(const char *channel) {
  if (!strcmp(tuner_app_channel, channel)) return;
  snprintf(tuner_app_channel, sizeof tuner_app_channel, "%s", channel);
  refresh();
}

void ui_set_app_login(const struct ui_app_login *state) {
  app_login = *state;
  refresh();
}

void ui_set_away(const struct ui_away *state) {
  const int sign_in_started = state->state == UI_AWAY_SIGN_IN && away.state != UI_AWAY_SIGN_IN;
  away = *state;
  if (level == LEVEL_AWAY && sign_in_started) open_level(LEVEL_AWAY_SIGN_IN);
  if (level == LEVEL_AWAY_SIGN_IN && away.state != UI_AWAY_SIGN_IN) open_level(LEVEL_AWAY);
  if (level == LEVEL_AWAY_SIGN_OUT && away.state == UI_AWAY_OFF) open_level(LEVEL_AWAY);
  refresh();
}

void ui_set_developer(const struct ui_developer *state) {
  developer = *state;
  const int count = developer_row_count();
  if (rows[LEVEL_SSH_ACCESS] >= count) rows[LEVEL_SSH_ACCESS] = count - 1;
  if (level == LEVEL_SSH_CONFIRM && !developer.key_count) open_level(LEVEL_SSH_ACCESS);
  refresh();
}

int ui_settings_tv_control(void) {
  return tv_control;
}

void ui_settings_save_favourites_only(int radio, int only) {
  if (handlers.set_favourites_only) handlers.set_favourites_only(radio, only);
  refresh();
}

void ui_settings_show_channel_filter(enum ui_channel_filter filter) {
  channel_filter = filter;
  refresh();
}

void ui_settings_show_subtitles(void) {
  refresh();
}

void ui_set_ad_break_settings(int detection, int skip_automatically) {
  ad_break_values[AD_BREAK_ROW_DETECTION] = detection != 0;
  ad_break_values[AD_BREAK_ROW_SKIP] = skip_automatically != 0;
  refresh();
}

void ui_set_online_info(int channel_logos, int programme_pictures) {
  online_values[ONLINE_LOGOS] = channel_logos != 0;
  online_values[ONLINE_PICTURES] = programme_pictures != 0;
  ui_guide_sheet_set_pictures_enabled(online_values[ONLINE_PICTURES]);
  ui_live_info_set_pictures_enabled(online_values[ONLINE_PICTURES]);
  refresh();
}

void ui_set_clock_24_hour(int enabled) {
  clock_24_hour = enabled != 0;
  refresh();
}

void ui_set_resolution(enum ui_resolution setting, const char *format) {
  resolution = setting < UI_RESOLUTION_COUNT ? setting : UI_RESOLUTION_COUNT;
  snprintf(automatic_format, sizeof automatic_format, "%s", format ? format : "");
  refresh();
}

void ui_set_surround_sound(enum ui_surround_sound choice) {
  surround_sound = choice == UI_SURROUND_STEREO_ONLY ? choice : UI_SURROUND_AUTOMATIC;
  refresh();
}

void ui_settings_answer_resolution(int keep) {
  if (handlers.answer_resolution) handlers.answer_resolution(keep);
}

void ui_settings_show_version(const char *version) {
  if (!strcmp(box_version, version)) return;
  snprintf(box_version, sizeof box_version, "%s", version);
  snprintf(version_text, sizeof version_text, "Version %s", box_version);
  ui_about_set_version(box_version);
  refresh();
}

static const char *wifi_summary(void) {
  return current_ssid[0] ? current_ssid : "Not connected";
}

static const char *tv_summary(void) {
  return tv_summaries[tv_control];
}

static const char *voice_summary(void) {
  return on_off[voice.enabled];
}

static const char *games_summary(void) {
  return on_off[games_menu];
}

static const char *surround_sound_summary(void) {
  return surround_sound_titles[surround_sound];
}

static const char *menu_sounds_summary(void) {
  return on_off[menu_sounds];
}

static const char *network_symbol_summary(void) {
  return on_off[network_symbol_always];
}

static const char *play_next_summary(void) {
  return on_off[play_next_episode];
}

static const char *scroll_bars_summary(void) {
  return scroll_bars_summaries[hide_scroll_bars];
}

static const char *scroll_bar_inset_summary(void) {
  return scroll_bar_inset_titles[scroll_bar_inset_row()];
}

static int scroll_bar_inset_row(void) {
  int fallback = 0;
  for (int i = 0; i < UI_SCROLL_BAR_INSET_CHOICE_COUNT; i++) {
    if (scroll_bar_inset_choices[i] == scroll_bar_inset) return i;
    if (scroll_bar_inset_choices[i] == UI_SCROLL_BAR_INSET_DEFAULT) fallback = i;
  }
  return fallback;
}

static const char *picture_size_summary(void) {
  return picture_size_titles[game_fill];
}

static const char *backdrop_summary(void) {
  return on_off[game_backdrop];
}

static const char *free_play_summary(void) {
  return on_off[games_free_play];
}

static const char *games_group_summary(void) {
  return games_menu ? "In the menu" : "Not in the menu";
}

static const char *your_games_summary(void) {
  const int count = ui_games_file_count();
  if (!count) return "None";
  snprintf(your_games_summary_text, sizeof your_games_summary_text, "%d %s", count,
    count == 1 ? "game" : "games");
  return your_games_summary_text;
}

static const char *tv_remote_summary(void) {
  return on_off[tv_remote];
}

static const char *make_room_summary(void) {
  return on_off[make_room];
}

static const char *keep_deleted_summary(void) {
  return on_off[keep_deleted];
}

static const char *radio_group_summary(void) {
  return radio_menu ? "In the menu" : "Not in the menu";
}

static const char *auto_delete_summary(void) {
  return auto_delete_summaries[auto_delete_watched];
}

static const char *channel_scan_summary(void) {
  return channel_scan_running() ? "Scanning" : "";
}

static const char *follow_tv_summary(void) {
  return on_off[follow_tv];
}

static const char *standby_after_summary(void) {
  return standby_after_titles[standby_after_row()];
}

static int standby_after_row(void) {
  for (int i = 0; i < STANDBY_AFTER_CHOICE_COUNT; i++) {
    if (standby_after_choices[i] == standby_after) return i;
  }
  return 0;
}

static const char *sharing_summary(void) {
  if (recording_sharing && ui_parental_active(ui_parental_current())) return "Paused";
  return on_off[recording_sharing];
}

static const char *channels_summary(void) {
  return filter_titles[channel_filter];
}

static const char *clock_summary(void) {
  return clock_titles[clock_24_hour];
}

static const char *resolution_summary(void) {
  if (resolution == UI_RESOLUTION_COUNT) return automatic_format;
  if (resolution != UI_RESOLUTION_AUTOMATIC || !automatic_format[0]) {
    return resolution_titles[resolution];
  }
  snprintf(resolution_summary_text, sizeof resolution_summary_text, "Automatic · %s",
    automatic_format);
  return resolution_summary_text;
}

static const char *parental_summary(void) {
  static char summary[UI_TEXT];
  const struct ui_parental *parental = ui_parental_current();
  if (!ui_parental_active(parental)) return "Off";
  if (parental->limit != UI_LIMIT_NONE) return rating_limit_titles[parental->limit];
  if (parental->blocked_count) {
    snprintf(summary, sizeof summary, "%d blocked", parental->blocked_count);
    return summary;
  }
  return "On";
}

static const char *parental_note(void) {
  return parental_group_note;
}

static const char *rating_limit_summary(void) {
  return rating_limit_titles[ui_rating_limit_checked((int)ui_parental_current()->limit)];
}

static const char *unrated_summary(void) {
  return unrated_summaries[ui_parental_current()->unrated_needs_pin ? 1 : 0];
}

static const char *hidden_summary(void) {
  static char summary[UI_TEXT];
  const int count = ui_channels_hidden_count();
  if (!count) return "None";
  snprintf(summary, sizeof summary, "%d hidden", count);
  return summary;
}

static const char *blocked_summary(void) {
  static char summary[UI_TEXT];
  const int count = ui_parental_current()->blocked_count;
  if (!count) return "None";
  snprintf(summary, sizeof summary, "%d channel%s", count, count == 1 ? "" : "s");
  return summary;
}

static const char *settings_lock_summary(void) {
  return on_off[ui_settings_lock_on()];
}

static const char *developer_summary(void) {
  return ui_mcp_developer_summary(developer.enabled);
}

static const char *ssh_summary(void) {
  return developer_titles[developer.enabled];
}

static const char *version_summary(void) {
  return box_version[0] ? version_text : "";
}

static const char *updates_summary(void) {
  return updates.state == UI_UPDATE_READY ? "Update ready" : updates.current;
}

static const char *system_state_text(void) {
  if (updates.state == UI_UPDATE_READY) return "Update ready";
  return ui_status_warning();
}

static void place_system_state(void) {
  const char *state = system_state_text();
  static char text[UI_TEXT + 8];
  snprintf(text, sizeof text, "%s ·", state);
  lv_label_set_text(system_state, state[0] ? text : "");
  if (!state[0]) return;
  lv_obj_t *value = lv_obj_get_child(top_rows[SYSTEM_GROUP], 1);
  lv_obj_update_layout(top_rows[SYSTEM_GROUP]);
  const int gap = lv_font_get_glyph_width(ui_fonts.body, ' ', 0);
  lv_obj_align_to(system_state, value, LV_ALIGN_OUT_LEFT_MID, -gap, 0);
}

static const char *bluetooth_summary(void) {
  if (!bluetooth_usable()) return "Not available";
  if (!bluetooth.paired) return "Not paired";
  return bluetooth.connected ? "Connected" : "Paired";
}

static const char *screensaver_summary(void) {
  if (!ui_screensaver_enabled()) return on_off[0];
  snprintf(screensaver_summary_text, sizeof screensaver_summary_text, "After %d minutes",
    ui_screensaver_minutes());
  return screensaver_summary_text;
}

static const char *computers_summary(void) {
  static char text[16];
  snprintf(text, sizeof text, "%d", computer_count);
  return computer_count ? text : "None";
}

static const char *tuner_sharing_summary(void) {
  return on_off[tuner_sharing];
}

static const char *app_login_summary(void) {
  return ui_app_login_summary(&app_login);
}

static const char *away_summary(void) {
  return ui_away_summary(&away);
}

static const char *web_app_summary(void) {
  return box_address[0] ? box_address : "No network";
}

static const char *network_summary(void) {
  return network_kind == UI_NETWORK_ETHERNET ? "Ethernet" : wifi_summary();
}

static const char *network_note(void) {
  if (network_kind == UI_NETWORK_ETHERNET && current_ssid[0]) {
    return "Using Ethernet. Wi-Fi is used if Ethernet is unplugged.";
  }
  if (network_kind == UI_NETWORK_ETHERNET) {
    return "Using Ethernet. Choose a Wi-Fi network as a backup.";
  }
  if (network_kind == UI_NETWORK_WIFI) {
    return "Using Wi-Fi. Ethernet is used instead when plugged in.";
  }
  return "Not connected. Plug in Ethernet or choose a Wi-Fi network.";
}

static lv_obj_t *build_page(lv_obj_t *panel, enum level shown, const char *heading) {
  lv_obj_t *page = lv_obj_create(panel);
  lv_obj_remove_style_all(page);
  lv_obj_set_size(page, CONTENT_WIDTH, CONTENT_HEIGHT);
  lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
  pages[shown] = page;
  if (!heading) return page;
  headings[shown] = ui_text(page, ui_fonts.title, COLOUR_TEXT_1, heading);
  lv_obj_set_pos(headings[shown], ui_px(4), heading_y());
  return page;
}

static void fit_one_line(lv_obj_t *label) {
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_height(label, lv_font_get_line_height(lv_obj_get_style_text_font(label, 0)));
  lv_obj_set_width(label, CONTENT_WIDTH - ui_px(8));
}

static int heading_y(void) {
  return (ROW_HEIGHT - lv_font_get_line_height(ui_fonts.title)) / 2 + ROW_TEXT_Y;
}

static void build_top_page(lv_obj_t *panel) {
  lv_obj_t *list = build_rows(build_page(panel, LEVEL_TOP, NULL), 0);
  lv_obj_set_height(list, CONTENT_HEIGHT);
  lv_obj_set_style_pad_row(list, ROOT_ROW_GAP, 0);
  for (int i = 0; i < ROOT_GROUP_COUNT; i++) top_rows[i] = build_row(list, groups[i].title);
  system_state = ui_text(top_rows[SYSTEM_GROUP], ui_fonts.body, COLOUR_TEXT_3, "");
  lv_obj_add_flag(system_state, ROW_NOTE_FLAG);
}

static void build_group_page(lv_obj_t *panel, int group) {
  if (!group_row_count(group)) return;
  lv_obj_t *page = build_page(panel, groups[group].level, groups[group].title);
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  const int count = group_row_count(group);
  group_lists[group] = list;
  if (count > PAGE_ROWS || group_note_scrolls(group)) {
    lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  }
  for (int i = 0; groups[group].rows[i].title; i++) {
    group_rows[group][i] = build_row(list, groups[group].rows[i].title);
  }
  if (!groups[group].note) return;
  if (group_note_scrolls(group)) {
    group_notes[group] = build_message(list, ui_fonts.body, COLOUR_TEXT_2, 0);
    lv_obj_set_style_margin_top(group_notes[group], GROUP_NOTE_GAP - ROW_GAP, 0);
    return;
  }
  const int note_y = HEADED_ROWS_Y + count * (ROW_HEIGHT + ROW_GAP) - ROW_GAP + GROUP_NOTE_GAP;
  group_notes[group] = build_message(page, ui_fonts.body, COLOUR_TEXT_2, note_y);
}

static int group_note_scrolls(int group) {
  return groups[group].note && group_row_count(group) >= PAGE_ROWS;
}

static void build_about_page(lv_obj_t *panel) {
  ui_about_create(build_page(panel, LEVEL_ABOUT, "About"), HEADED_ROWS_Y);
}

static void build_web_app_page(lv_obj_t *panel) {
  ui_web_app_create(build_page(panel, LEVEL_WEB_APP, "Web app"), HEADED_ROWS_Y);
}

static int whole_rows_height(int room) {
  const int pitch = ROW_HEIGHT + ROW_GAP;
  return (room + ROW_GAP) / pitch * pitch - ROW_GAP;
}

static lv_obj_t *build_rows(lv_obj_t *page, int y) {
  lv_obj_t *list = lv_obj_create(page);
  lv_obj_remove_style_all(list);
  lv_obj_set_pos(list, 0, y);
  lv_obj_set_size(list, CONTENT_WIDTH, whole_rows_height(CONTENT_HEIGHT - y));
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(list, ROW_GAP, 0);
  lv_obj_set_style_pad_all(list, ui_px(4), 0);
  lv_obj_set_style_pad_ver(list, 0, 0);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
  lv_obj_remove_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  return list;
}

static lv_obj_t *build_row(lv_obj_t *parent, const char *title) {
  lv_obj_t *row = lv_obj_create(parent);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, ROW_WIDTH, ROW_HEIGHT);
  lv_obj_set_style_radius(row, ROW_RADIUS, 0);
  lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_hor(row, ui_px(24), 0);
  lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *name = ui_text(row, ui_fonts.section, COLOUR_TEXT_1, title);
  lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_height(name, lv_font_get_line_height(lv_obj_get_style_text_font(name, 0)));
  lv_obj_set_width(name, ROW_WIDTH - ui_px(360));
  lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, ROW_TEXT_Y);
  lv_obj_t *value = ui_text(row, ui_fonts.body, COLOUR_TEXT_2, "");
  lv_obj_align(value, LV_ALIGN_RIGHT_MID, 0, ROW_TEXT_Y);
  style_row(row, 0);
  return row;
}

lv_obj_t *ui_settings_list(lv_obj_t *page, int shown_rows) {
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  lv_obj_set_height(list, shown_rows * (ROW_HEIGHT + ROW_GAP) - ROW_GAP);
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  return list;
}

int ui_settings_heading_line(const lv_font_t *font) {
  return ui_top_on_baseline(font, ui_fonts.title, heading_y());
}

void ui_settings_show_row(lv_obj_t *list, lv_obj_t *row) {
  scroll_to_row(list, row);
}

int ui_settings_row_y(int row) {
  return HEADED_ROWS_Y + row * (ROW_HEIGHT + ROW_GAP);
}

lv_obj_t *ui_settings_row_create(lv_obj_t *list, const char *title) {
  return build_row(list, title);
}

lv_obj_t *ui_settings_noted_row_create(lv_obj_t *list) {
  return build_row_with_note(list, "", "");
}

void ui_settings_noted_row_set(lv_obj_t *row, const char *title, const char *note) {
  lv_label_set_text(lv_obj_get_child(row, 0), title);
  lv_label_set_text(lv_obj_get_child(row, -1), note);
}

lv_obj_t *ui_settings_choice_create(lv_obj_t *list, const char *title) {
  lv_obj_t *row = build_row(list, title);
  build_dot(row);
  return row;
}

lv_obj_t *ui_settings_numbered_choice_create(lv_obj_t *list) {
  lv_obj_t *row = ui_settings_choice_create(list, "");
  lv_obj_align(lv_obj_get_child(row, 0), LV_ALIGN_LEFT_MID, ROW_NUMBER_WIDTH, ROW_TEXT_Y);
  lv_obj_t *number = ui_text(row, ui_fonts.body, COLOUR_TEXT_2, "");
  lv_obj_align(number, LV_ALIGN_LEFT_MID, 0, ROW_TEXT_Y);
  lv_obj_add_flag(number, ROW_NOTE_FLAG);
  return row;
}

void ui_settings_numbered_choice_set(lv_obj_t *row, int number, const char *title) {
  lv_label_set_text(lv_obj_get_child(row, 0), title);
  lv_label_set_text_fmt(lv_obj_get_child(row, -1), "%d", number);
}

void ui_settings_row_set_value(lv_obj_t *row, const char *value) {
  lv_label_set_text(lv_obj_get_child(row, 1), value);
}

void ui_settings_row_mark_chosen(lv_obj_t *row, int chosen) {
  refresh_choice_dots(&row, 1, chosen ? 0 : -1);
  lv_obj_align(lv_obj_get_child(row, 1), LV_ALIGN_RIGHT_MID, chosen ? -CHOICE_DOT_CLEARANCE : 0,
    ROW_TEXT_Y);
}

void ui_settings_row_focus(lv_obj_t *row, int row_focused) {
  style_row(row, row_focused);
}

void ui_settings_row_dim(lv_obj_t *row, int row_focused) {
  lv_obj_set_style_opa(row, row_focused ? LV_OPA_COVER : DISABLED_OPA, 0);
}

lv_obj_t *ui_settings_question_create(lv_obj_t *page) {
  return build_message(page, ui_fonts.body, COLOUR_TEXT_2, HEADING_HEIGHT + ui_px(8));
}

lv_obj_t *ui_settings_question_list(lv_obj_t *page) {
  return build_rows(page, QUESTION_ROWS_Y);
}

lv_obj_t *ui_settings_note_create(lv_obj_t *page, int rows_above) {
  return build_message(page, ui_fonts.body, COLOUR_TEXT_2,
    ui_settings_row_y(rows_above) + ui_px(8));
}

static lv_obj_t *build_setting_below_choices(lv_obj_t *page, int choice_count, const char *title) {
  const int y = HEADED_ROWS_Y + choice_count * (ROW_HEIGHT + ROW_GAP) + SETTING_BELOW_CHOICES_GAP;
  return build_row(build_rows(page, y), title);
}

static int note_below_setting_y(int choice_count) {
  return HEADED_ROWS_Y + (choice_count + 1) * (ROW_HEIGHT + ROW_GAP) + SETTING_BELOW_CHOICES_GAP +
    ui_px(8);
}

static lv_obj_t *build_row_with_note(lv_obj_t *parent, const char *title, const char *note) {
  lv_obj_t *row = build_row(parent, title);
  lv_obj_t *label = ui_text(row, ui_fonts.meta, COLOUR_TEXT_3, note);
  lv_obj_add_flag(label, ROW_NOTE_FLAG);
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_size(label, ROW_NOTE_WIDTH, lv_font_get_line_height(ui_fonts.meta));
  const int title_height = lv_font_get_line_height(ui_fonts.section);
  const int note_height = lv_font_get_line_height(ui_fonts.meta);
  const int extra = ROW_NOTE_GAP + note_height;
  lv_obj_set_height(row, ROW_HEIGHT + extra);
  lv_obj_t *name = lv_obj_get_child(row, 0);
  const int title_top = (ROW_HEIGHT - title_height) / 2 + ROW_TEXT_Y;
  lv_obj_align(name, LV_ALIGN_TOP_LEFT, 0, title_top);
  lv_obj_align(label, LV_ALIGN_TOP_LEFT, 0, title_top + title_height + ROW_NOTE_GAP);
  style_row(row, 0);
  return row;
}

static lv_obj_t *build_button(lv_obj_t *page, int y, const char *title) {
  lv_obj_t *button = build_row(page, title);
  lv_obj_set_pos(button, ui_px(4), y);
  lv_obj_set_width(button, BUTTON_WIDTH);
  lv_obj_t *name = lv_obj_get_child(button, 0);
  lv_obj_set_width(name, BUTTON_WIDTH - ui_px(48));
  lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
  return button;
}

static lv_obj_t *build_message(lv_obj_t *page, const lv_font_t *font, uint32_t colour, int y) {
  lv_obj_t *label = ui_text(page, font, colour, "");
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(label, MESSAGE_WIDTH);
  lv_obj_set_pos(label, ui_px(4), y);
  return label;
}

static void build_lock(lv_obj_t *row) {
  lv_obj_t *lock = lv_obj_create(row);
  lv_obj_remove_style_all(lock);
  lv_obj_set_size(lock, LOCK_WIDTH, ui_px(18));
  lv_obj_align(lock, LV_ALIGN_RIGHT_MID, ui_px(-38), 0);
  lv_obj_t *shackle = lv_obj_create(lock);
  lv_obj_remove_style_all(shackle);
  lv_obj_set_size(shackle, ui_px(10), ui_px(14));
  lv_obj_align(shackle, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_style_radius(shackle, ui_px(5), 0);
  lv_obj_set_style_border_width(shackle, ui_px(2), 0);
  lv_obj_t *body = lv_obj_create(lock);
  lv_obj_remove_style_all(body);
  lv_obj_set_size(body, LOCK_WIDTH, ui_px(10));
  lv_obj_align(body, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_radius(body, ui_px(2), 0);
  lv_obj_set_style_bg_opa(body, LV_OPA_COVER, 0);
}

static void build_bars(lv_obj_t *row) {
  lv_obj_t *bars = lv_obj_create(row);
  lv_obj_remove_style_all(bars);
  lv_obj_set_size(bars, BAR_COUNT * BAR_WIDTH + (BAR_COUNT - 1) * BAR_GAP, ui_px(18));
  lv_obj_align(bars, LV_ALIGN_RIGHT_MID, 0, 0);
  for (int i = 0; i < BAR_COUNT; i++) {
    lv_obj_t *bar = lv_obj_create(bars);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, BAR_WIDTH, ui_px(6 + i * 4));
    lv_obj_align(bar, LV_ALIGN_BOTTOM_LEFT, i * (BAR_WIDTH + BAR_GAP), 0);
    lv_obj_set_style_radius(bar, ui_px(1), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
  }
}

static void build_dot(lv_obj_t *row) {
  lv_obj_t *dot = lv_obj_create(row);
  lv_obj_remove_style_all(dot);
  lv_obj_set_size(dot, ui_px(14), ui_px(14));
  lv_obj_align(dot, LV_ALIGN_RIGHT_MID, 0, 0);
  lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
}

static void build_wifi_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_WIFI, "Wi-Fi");
  lv_obj_t *note_area = lv_obj_create(page);
  lv_obj_remove_style_all(note_area);
  lv_obj_set_size(note_area, NOTE_AREA_WIDTH, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(note_area, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(note_area, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(note_area, NOTE_GAP, 0);
  lv_obj_align(note_area, LV_ALIGN_TOP_RIGHT, -ROW_INSET,
    ui_top_on_baseline(ui_fonts.body, ui_fonts.title, heading_y()));
  wifi_spinner = ui_spinner(note_area);
  wifi_note = ui_text(note_area, ui_fonts.body, COLOUR_TEXT_2, "");
  wifi_list = build_rows(page, HEADED_ROWS_Y);
  lv_obj_add_flag(wifi_list, LV_OBJ_FLAG_SCROLLABLE);
  rebuild_wifi_list();
}

static void build_ip_address_pages(lv_obj_t *panel) {
  ui_ip_address_create(build_page(panel, LEVEL_IP_ADDRESS, "IP address"));
  lv_obj_t *page = build_page(panel, LEVEL_IP_ADDRESS_EDIT, "");
  ui_ip_address_edit_create(page, headings[LEVEL_IP_ADDRESS_EDIT]);
}

static int handle_ip_address_edit_key(enum ui_key key) {
  return ui_ip_address_handle_edit_key(key) || go_back();
}

static void build_password_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_PASSWORD, "");
  password_heading = headings[LEVEL_PASSWORD];
  fit_one_line(password_heading);
  password_keyboard = ui_keyboard_create(page);
  lv_obj_set_pos(password_keyboard, ROW_INSET, HEADING_HEIGHT);
}

static void build_join_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_JOIN, "");
  fit_one_line(headings[LEVEL_JOIN]);
  join_status = build_message(page, ui_fonts.section, COLOUR_TEXT_1, HEADING_HEIGHT + ui_px(8));
  fit_one_line(join_status);
  join_detail = build_message(page, ui_fonts.body, COLOUR_TEXT_2, HEADING_HEIGHT + ui_px(44));
  join_button = build_button(page, HEADING_HEIGHT + ui_px(124), "");
}

static void build_tv_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_TV, "TV power");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    tv_rows[i] = build_row(list, tv_titles[i]);
    build_dot(tv_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  ui_set_wrapped_text(note, "Uses HDMI-CEC. Some TVs need it turned on in the TV's settings, "
    "for example Panasonic VIERA Link.");
}

static void build_tv_remote_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_TV_REMOTE, "Use the TV remote");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    tv_remote_rows[i] = build_row(list, tv_remote_titles[i]);
    build_dot(tv_remote_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  ui_set_wrapped_text(note, "Use the arrows, OK, Back, numbers and colour buttons on the TV's "
    "remote. Some TVs need this turned on in the TV's settings, for example Panasonic VIERA Link.");
}

static void build_follow_tv_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_FOLLOW_TV, "Standby with the TV");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    follow_tv_rows[i] = build_row(list, follow_tv_titles[i]);
    build_dot(follow_tv_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  ui_set_wrapped_text(note, follow_tv_note);
}

static void build_make_room_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_MAKE_ROOM, "Make room for new recordings");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    make_room_rows[i] = build_row(list, make_room_titles[i]);
    build_dot(make_room_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  ui_set_wrapped_text(note, make_room_note);
}

static int handle_disk_space_key(enum ui_key key) {
  if (key == UI_KEY_RED) {
    ui_disk_space_ask_delete_all(keep_deleted);
    return 1;
  }
  return handle_list_key(key, group_row_count(group_of_level(LEVEL_DISK_SPACE)));
}

static void toggle_keep_deleted(void) {
  ui_set_keep_deleted(!keep_deleted);
  if (handlers.set_keep_deleted) handlers.set_keep_deleted(keep_deleted);
}

static void add_disk_space_hints(void) {
  if (level != LEVEL_DISK_SPACE || !ui_recordings_deletable_count()) return;
  ui_colour_hint(wayfinding_bar, COLOUR_RECORD, "Delete all recordings");
}

static void build_auto_delete_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_AUTO_DELETE, "Auto-delete watched recordings");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    auto_delete_rows[i] = build_row(list, auto_delete_titles[i]);
    build_dot(auto_delete_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  ui_set_wrapped_text(note, auto_delete_note);
}

static void build_channel_scan_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_CHANNEL_SCAN, "Scan for channels");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  channel_scan_rows[0] = build_row(list, "Scan now");
  const int text_y = NOTE_BELOW_ROWS_Y(1);
  channel_scan_text = build_message(page, ui_fonts.body, COLOUR_TEXT_2, text_y);
  channel_scan_help = build_message(page, ui_fonts.body, COLOUR_TEXT_2, text_y);
  ui_set_wrapped_text(channel_scan_help, channel_scan_note);
  channel_scan_spinner = ui_spinner(page);
  lv_obj_set_pos(channel_scan_spinner, ui_px(8), text_y);
}

static void build_standby_after_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_STANDBY_AFTER, "Standby after no use");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < STANDBY_AFTER_CHOICE_COUNT; i++) {
    standby_after_rows[i] = build_row(list, standby_after_titles[i]);
    build_dot(standby_after_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, STANDBY_AFTER_NOTE_Y);
  ui_set_wrapped_text(note, standby_after_note);
}

static void build_sharing_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SHARING, sharing_titles[0]);
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    sharing_rows[i] = build_row(list, sharing_titles[i]);
    build_dot(sharing_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  ui_set_wrapped_text(note, "Smart TVs and apps such as VLC on your home network can list and "
    "play your recordings. Web app downloads work either way.");
}

static void build_games_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_GAMES, "Show games in the menu");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    games_rows[i] = build_row(list, games_titles[i]);
    build_dot(games_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  ui_set_wrapped_text(note, "Adds Games to the menu, between Recordings and Settings. Recordings "
    "keep going while you play.");
}

static void build_radio_pages(lv_obj_t *panel) {
  build_choice_page(panel, LEVEL_RADIO_MOVE, "Move the details", radio_move_titles,
    UI_RADIO_MOVE_COUNT, radio_move_rows);
  build_choice_page(panel, LEVEL_RADIO_DIM, "Dim the details", radio_dim_titles,
    UI_RADIO_DIM_COUNT, radio_dim_rows);
  build_choice_page(panel, LEVEL_RADIO_BLACK, "Turn the screen black", radio_black_titles,
    UI_RADIO_BLACK_COUNT, radio_black_rows);
  build_choice_page(panel, LEVEL_RADIO_MENU, radio_menu_titles[0], radio_menu_titles, 2,
    radio_menu_rows);
  lv_obj_t *menu_note = build_message(pages[LEVEL_RADIO_MENU], ui_fonts.body, COLOUR_TEXT_2,
    TV_NOTE_Y);
  ui_set_wrapped_text(menu_note, "Adds Radio to the menu, below Recordings. It shows only while "
    "the box has radio stations.");
}

static void build_choice_page(lv_obj_t *panel, enum level shown, const char *heading,
  const char *const *titles, int count, lv_obj_t **row_list) {
  lv_obj_t *page = build_page(panel, shown, heading);
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < count; i++) {
    row_list[i] = build_row(list, titles[i]);
    build_dot(row_list[i]);
  }
}

static const char *radio_move_summary(void) {
  return radio_move_titles[radio_timing.move];
}

static const char *radio_dim_summary(void) {
  return radio_dim_titles[radio_timing.dim];
}

static const char *radio_black_summary(void) {
  return radio_black_titles[radio_timing.black];
}

static const char *restart_group_note_text(void) {
  return restart_group_note;
}

static const char *radio_group_note_text(void) {
  return radio_group_note;
}

static const char *radio_menu_summary(void) {
  return on_off[radio_menu];
}

void ui_settings_show_radio_timing(struct ui_radio_timing timing) {
  radio_timing = timing;
  refresh();
}

void ui_settings_show_radio_menu(int shown) {
  radio_menu = shown != 0;
  refresh();
}

static void build_menu_sounds_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_MENU_SOUNDS, menu_sounds_titles[0]);
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    menu_sounds_rows[i] = build_row(list, menu_sounds_titles[i]);
    build_dot(menu_sounds_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  ui_set_wrapped_text(note, "Plays a soft click as you move through menus. Games play their "
    "own sounds either way.");
}

static void build_network_symbol_page(lv_obj_t *panel) {
  build_choice_page(panel, LEVEL_NETWORK_SYMBOL, network_symbol_titles[0], network_symbol_titles, 2,
    network_symbol_rows);
  lv_obj_t *note = build_message(pages[LEVEL_NETWORK_SYMBOL], ui_fonts.body, COLOUR_TEXT_2,
    TV_NOTE_Y);
  ui_set_wrapped_text(note, network_symbol_note);
}

static void build_play_next_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_PLAY_NEXT, play_next_titles[0]);
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    play_next_rows[i] = build_row(list, play_next_titles[i]);
    build_dot(play_next_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  ui_set_wrapped_text(note, play_next_note);
}

static void build_surround_sound_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SURROUND_SOUND, "Surround sound");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < UI_SURROUND_COUNT; i++) {
    surround_sound_rows[i] = build_row(list, surround_sound_titles[i]);
    build_dot(surround_sound_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  ui_set_wrapped_text(note, surround_sound_note);
}

static void choose_surround_sound(int row) {
  ui_set_surround_sound((enum ui_surround_sound)row);
  if (handlers.set_surround_sound) handlers.set_surround_sound(surround_sound);
  close_page();
}

static void build_scroll_bars_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SCROLL_BARS, "Scroll bars");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < SCROLL_BARS_CHOICE_COUNT; i++) {
    scroll_bars_rows[i] = build_row(list, scroll_bars_titles[i]);
    build_dot(scroll_bars_rows[i]);
  }
  scroll_bars_rows[SCROLL_BARS_ENDS_ROW] =
    build_setting_below_choices(page, SCROLL_BARS_CHOICE_COUNT, "Ends");
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2,
    note_below_setting_y(SCROLL_BARS_CHOICE_COUNT));
  ui_set_wrapped_text(note, scroll_bars_note);
}

static void build_scroll_bar_inset_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SCROLL_BAR_INSET, "Scroll bar ends");
  scroll_bar_inset_list = build_rows(page, HEADED_ROWS_Y);
  lv_obj_set_height(scroll_bar_inset_list, SCROLL_BAR_INSET_LIST_HEIGHT);
  lv_obj_add_flag(scroll_bar_inset_list, LV_OBJ_FLAG_SCROLLABLE);
  for (int i = 0; i < UI_SCROLL_BAR_INSET_CHOICE_COUNT; i++) {
    scroll_bar_inset_rows[i] = build_row(scroll_bar_inset_list, scroll_bar_inset_titles[i]);
    build_dot(scroll_bar_inset_rows[i]);
  }
  const int note_y = HEADED_ROWS_Y + SCROLL_BAR_INSET_LIST_HEIGHT + ui_px(16);
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, note_y);
  ui_set_wrapped_text(note, scroll_bar_inset_note);
}

static void build_picture_size_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_GAME_PICTURE_SIZE, "Picture size");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    picture_size_rows[i] = build_row(list, picture_size_titles[i]);
    build_dot(picture_size_rows[i]);
  }
  fill_note_label = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  show_picture_notes();
}

static void build_backdrop_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_GAME_BACKDROP, "Show background effects");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    backdrop_rows[i] = build_row(list, backdrop_titles[i]);
    build_dot(backdrop_rows[i]);
  }
  backdrop_note_label = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  show_picture_notes();
}

static void build_free_play_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_GAMES_FREE_PLAY, "Allow free play");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    free_play_rows[i] = build_row(list, free_play_titles[i]);
    build_dot(free_play_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y);
  ui_set_wrapped_text(note, free_play_note);
}

static void show_picture_notes(void) {
  char note[UI_TEXT * 4];
  if (fill_note_label) {
    snprintf(note, sizeof note, "Sharp pixels makes each game pixel a whole number of screen "
      "pixels. Fill the screen makes the game as tall as the TV picture, with softer pixel "
      "edges.%s%s", fill_note_text[0] ? " " : "", fill_note_text);
    ui_set_wrapped_text(fill_note_label, note);
  }
  if (!backdrop_note_label) return;
  snprintf(note, sizeof note, "Fills the space around the game with a dark, blurred copy of "
    "the game picture.%s%s", backdrop_note_text[0] ? " " : "", backdrop_note_text);
  ui_set_wrapped_text(backdrop_note_label, note);
}

static lv_obj_t *build_games_host(lv_obj_t *panel, enum level shown, const char *heading) {
  lv_obj_t *host = lv_obj_create(build_page(panel, shown, heading));
  lv_obj_remove_style_all(host);
  lv_obj_remove_flag(host, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_pos(host, 0, HEADED_ROWS_Y);
  lv_obj_set_size(host, CONTENT_WIDTH, GAMES_HOST_HEIGHT);
  return host;
}

static void build_add_games_page(lv_obj_t *panel) {
  lv_obj_t *steps = lv_obj_create(build_page(panel, LEVEL_ADD_GAMES, "Add your own games"));
  lv_obj_remove_style_all(steps);
  lv_obj_remove_flag(steps, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_pos(steps, ui_px(4), HEADED_ROWS_Y);
  lv_obj_set_size(steps, CONTENT_WIDTH, GAMES_HOST_HEIGHT);
  lv_obj_set_flex_flow(steps, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(steps, ui_px(16), 0);
  ui_games_build_add_steps(steps);
}

static void build_delete_game_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_DELETE_GAME, "");
  delete_game_question = headings[LEVEL_DELETE_GAME];
  fit_one_line(delete_game_question);
  lv_obj_t *detail = build_message(page, ui_fonts.body, COLOUR_TEXT_2, HEADING_HEIGHT + ui_px(8));
  ui_set_wrapped_text(detail, "Its saved progress is deleted too.");
  lv_obj_t *list = build_rows(page, QUESTION_ROWS_Y);
  for (int i = 0; i < 2; i++) delete_game_rows[i] = build_row(list, delete_game_titles[i]);
}

static void build_start_over_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_START_OVER, "");
  start_over_question = headings[LEVEL_START_OVER];
  fit_one_line(start_over_question);
  lv_obj_t *detail = build_message(page, ui_fonts.body, COLOUR_TEXT_2, HEADING_HEIGHT + ui_px(8));
  ui_set_wrapped_text(detail, "Deletes saved progress, including saves made in the game.");
  lv_obj_t *list = build_rows(page, QUESTION_ROWS_Y);
  for (int i = 0; i < 2; i++) start_over_rows[i] = build_row(list, start_over_titles[i]);
}

static int handle_your_games_key(enum ui_key key) {
  const struct ui_game_file *focused_file = ui_games_focused_file();
  if (key == UI_KEY_YELLOW && focused_file && focused_file->progress) {
    game_to_clear = *focused_file;
    open_level(LEVEL_START_OVER);
    return 1;
  }
  if (key == UI_KEY_RED && focused_file && !focused_file->on_usb) {
    game_to_delete = *focused_file;
    open_level(LEVEL_DELETE_GAME);
    return 1;
  }
  return ui_games_handle_key(key) || go_back();
}

static void add_your_games_hints(void) {
  if (level != LEVEL_YOUR_GAMES) return;
  const struct ui_game_file *focused_file = ui_games_focused_file();
  if (focused_file && !focused_file->on_usb) {
    ui_colour_hint(wayfinding_bar, COLOUR_RECORD, "Delete");
  }
  if (focused_file && focused_file->progress) {
    ui_colour_hint(wayfinding_bar, COLOUR_KEY_YELLOW, "Start over");
  }
}

static void mark_destructive(lv_obj_t **list, enum level page) {
  const int resting = level != page || rows[page] != 1;
  lv_obj_set_style_text_color(lv_obj_get_child(list[1], 0),
    lv_color_hex(resting ? COLOUR_RECORD : COLOUR_ON_PRIMARY), 0);
}

static void refresh_start_over(void) {
  lv_label_set_text_fmt(start_over_question, "Start over %s?", game_to_clear.name);
  style_rows(start_over_rows, 2, level == LEVEL_START_OVER ? rows[LEVEL_START_OVER] : -1);
  mark_destructive(start_over_rows, LEVEL_START_OVER);
}

static void refresh_delete_game(void) {
  lv_label_set_text_fmt(delete_game_question, "Delete %s?", game_to_delete.name);
  style_rows(delete_game_rows, 2, level == LEVEL_DELETE_GAME ? rows[LEVEL_DELETE_GAME] : -1);
  mark_destructive(delete_game_rows, LEVEL_DELETE_GAME);
}

static void host_games(enum level shown) {
  const int wanted = shown == LEVEL_PLAY_GAME || shown == LEVEL_YOUR_GAMES;
  if (!wanted && !games_hosted) return;
  games_hosted = wanted;
  if (shown == LEVEL_PLAY_GAME) ui_games_host_in(play_game_host, UI_GAMES_ALL);
  else if (shown == LEVEL_YOUR_GAMES) ui_games_host_in(your_games_host, UI_GAMES_YOURS);
  else ui_games_host_in(NULL, UI_GAMES_ALL);
}

static void build_voice_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_VOICE, "Voice search");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    voice_rows[i] = build_row(list, voice_titles[i]);
    build_dot(voice_rows[i]);
  }
  voice_status = build_message(page, ui_fonts.section, COLOUR_TEXT_1, TV_NOTE_Y);
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y + ui_px(44));
  ui_set_wrapped_text(note, "Hold the mic button and say a channel, programme or screen. "
    "Runs on this box, with no internet needed after setup.");
}

static void refresh_voice(void) {
  refresh_choice_dots(voice_rows, 2, tv_row(voice.enabled));
  style_rows(voice_rows, 2, level == LEVEL_VOICE ? rows[LEVEL_VOICE] : -1);
  char status[UI_TEXT];
  if (voice.kit == UI_VOICE_KIT_READY) snprintf(status, sizeof status, "Ready");
  else if (voice.kit == UI_VOICE_KIT_DOWNLOADING) {
    snprintf(status, sizeof status, "Setting up \xc2\xb7 %d%%", voice.percent);
  } else snprintf(status, sizeof status, "Sets up the first time you hold the mic button");
  lv_label_set_text(voice_status, status);
}

static const char *channel_favourites_summary(void) {
  static char text[32];
  int indices[FAVOURITE_LIMIT];
  const int count = kind_favourites(0, indices);
  if (!count) return "None yet";
  snprintf(text, sizeof text, "%d %s", count, count == 1 ? "channel" : "channels");
  return text;
}

static const char *station_favourites_summary(void) {
  static char text[32];
  int indices[FAVOURITE_LIMIT];
  if (!kind_channels(1, indices)) return "No radio stations";
  const int count = kind_favourites(1, indices);
  if (!count) return "None yet";
  snprintf(text, sizeof text, "%d %s", count, count == 1 ? "station" : "stations");
  return text;
}

static int row_waits_for_favourites(enum level opens) {
  int indices[FAVOURITE_LIMIT];
  if (opens == LEVEL_SHOWN_CHANNELS) return !kind_favourites(0, indices);
  return opens == LEVEL_SHOWN_STATIONS && !kind_favourites(1, indices);
}

static enum level favourites_page_for(enum level shown) {
  return shown == LEVEL_SHOWN_STATIONS ? LEVEL_FAVOURITE_STATIONS : LEVEL_FAVOURITES;
}

static int row_unready(enum level opens) {
  if (opens == LEVEL_KIDS_BUTTONS) return !ui_kids_rules()->locked;
  int indices[FAVOURITE_LIMIT];
  const int stations = kind_channels(1, indices);
  if (opens == LEVEL_FAVOURITE_STATIONS) return !stations;
  if (opens == LEVEL_SHOWN_STATIONS && !stations) return 1;
  return row_waits_for_favourites(opens);
}

static const char *shown_channels_summary(void) {
  int indices[FAVOURITE_LIMIT];
  if (!kind_favourites(0, indices)) return "Choose favourites first";
  return ui_favourites_only_for(0) ? "Favourites" : "All channels";
}

static const char *shown_stations_summary(void) {
  int indices[FAVOURITE_LIMIT];
  if (!kind_channels(1, indices)) return "No radio stations";
  if (!kind_favourites(1, indices)) return "Choose favourites first";
  return ui_favourites_only_for(1) ? "Favourites" : "All stations";
}

static void build_shown_channels_page(lv_obj_t *panel) {
  static const char *const channel_titles[2] = {"All channels", "Favourites"};
  static const char *const station_titles[2] = {"All stations", "Favourites"};
  build_shown_page(panel, LEVEL_SHOWN_CHANNELS, channel_titles, shown_channel_rows);
  build_shown_page(panel, LEVEL_SHOWN_STATIONS, station_titles, shown_station_rows);
}

static void build_shown_page(lv_obj_t *panel, enum level shown, const char *const *titles,
  lv_obj_t **row_list) {
  const int radio = shown == LEVEL_SHOWN_STATIONS;
  const char *title = radio ? "Shown in Radio" : "Shown in Live TV and Guide";
  lv_obj_t *page = build_page(panel, shown, title);
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    row_list[i] = build_row(list, titles[i]);
    build_dot(row_list[i]);
  }
  lv_obj_t *note = ui_colour_key_line(&(struct ui_colour_key_text){
    .parent = page, .font = ui_fonts.body, .text_colour = COLOUR_TEXT_2,
    .before = radio ? "In Radio," : "In Live TV and the Guide,", .key_colour = COLOUR_KEY_YELLOW,
    .after = "switches between these."});
  lv_obj_set_pos(note, ui_px(4), HEADED_ROWS_Y + 2 * (ROW_HEIGHT + ROW_GAP) + ui_px(16));
}

static void build_hidden_channels_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_HIDDEN_CHANNELS, "Hide channels");
  hidden_tally = ui_text(page, ui_fonts.meta, COLOUR_TEXT_3, "");
  lv_obj_align(hidden_tally, LV_ALIGN_TOP_RIGHT, -ROW_INSET,
    ui_top_on_baseline(ui_fonts.meta, ui_fonts.title, heading_y()));
  lv_obj_t *lead = ui_text(page, ui_fonts.meta, COLOUR_TEXT_2, hidden_lead);
  lv_obj_set_pos(lead, ui_px(4), HEADED_ROWS_Y);
  hidden_list = build_rows(page, HIDDEN_ROWS_Y);
  const int height = whole_rows_height(CONTENT_HEIGHT - HIDDEN_ROWS_Y - ui_px(52)) + ui_px(8);
  lv_obj_set_size(hidden_list, ROW_WIDTH + ui_px(8), height);
  lv_obj_set_style_pad_ver(hidden_list, ui_px(4), 0);
  lv_obj_add_flag(hidden_list, LV_OBJ_FLAG_SCROLLABLE);
}

static void toggle_hidden_channel(int row) {
  const char *uuid = ui_channel_uuid_at(row);
  if (!uuid[0]) return;
  const int hiding = !ui_channel_hidden_at(row);
  const int last_shown = ui_channel_total() - ui_channels_hidden_count() <= 1;
  if (hiding && last_shown) {
    ui_show_message("At least one channel must stay shown");
    return;
  }
  if (handlers.set_channel_hidden) handlers.set_channel_hidden(uuid, hiding);
}

static void refresh_hidden_channels(void) {
  const int hidden = ui_channels_hidden_count();
  if (hidden) lv_label_set_text_fmt(hidden_tally, "%d hidden", hidden);
  else lv_label_set_text(hidden_tally, "None hidden");
  if (level == LEVEL_HIDDEN_CHANNELS) show_hidden_rows();
}

static void show_hidden_rows(void) {
  const int count = ui_channel_total();
  while ((int)lv_obj_get_child_count(hidden_list) < count) {
    lv_obj_t *row = build_row(hidden_list, "");
    lv_obj_set_width(lv_obj_get_child(row, 0), HIDDEN_NAME_WIDTH);
  }
  if (rows[LEVEL_HIDDEN_CHANNELS] >= count) rows[LEVEL_HIDDEN_CHANNELS] = count ? count - 1 : 0;
  const int focus = rows[LEVEL_HIDDEN_CHANNELS];
  for (int i = 0; i < (int)lv_obj_get_child_count(hidden_list); i++) {
    lv_obj_t *row = lv_obj_get_child(hidden_list, i);
    if (i >= count) {
      lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_remove_flag(row, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text_fmt(lv_obj_get_child(row, 0), "%d   %s", ui_channel_number_at(i),
      ui_channel_label(i));
    lv_label_set_text(lv_obj_get_child(row, 1), ui_channel_hidden_at(i) ? "Hidden" : "");
    style_row(row, focused && i == focus);
    if (ui_channel_hidden_at(i) && !(focused && i == focus)) {
      lv_obj_set_style_text_color(lv_obj_get_child(row, 0), lv_color_hex(COLOUR_TEXT_3), 0);
    }
  }
  if (focus < count) scroll_to_row(hidden_list, lv_obj_get_child(hidden_list, focus));
}

static void add_hidden_hints(void) {
  if (level != LEVEL_HIDDEN_CHANNELS || !ui_channel_total()) return;
  ui_key_hint(wayfinding_bar, "OK", "Hide or show");
}

static void build_favourite_page(lv_obj_t *panel, int radio) {
  static const char *const titles[2] = {"Favourite channels", "Favourite radio stations"};
  static const char *const notes[2] = {
    "Press OK on a channel to add it here.", "Press OK on a station to add it here.",
  };
  const char *const column_titles[2] = {radio ? "All stations" : "All channels", "Your favourites"};
  struct favourite_page *shown = &favourite_pages[radio];
  lv_obj_t *page = build_page(panel, radio ? LEVEL_FAVOURITE_STATIONS : LEVEL_FAVOURITES,
    titles[radio]);
  shown->tally = ui_text(page, ui_fonts.meta, COLOUR_TEXT_3, "");
  lv_obj_align(shown->tally, LV_ALIGN_TOP_RIGHT, -ROW_INSET,
    ui_top_on_baseline(ui_fonts.meta, ui_fonts.title, heading_y()));
  shown->channel_column = build_column_list(page, 0);
  shown->favourite_column = build_column_list(page, COLUMN_WIDTH + COLUMN_GAP);
  for (int i = 0; i < 2; i++) {
    shown->column_labels[i] = ui_text(page, ui_fonts.meta, COLOUR_TEXT_3, column_titles[i]);
    lv_obj_set_pos(shown->column_labels[i], ui_px(4) + i * (COLUMN_WIDTH + COLUMN_GAP),
      HEADED_ROWS_Y);
  }
  shown->note = ui_text(page, ui_fonts.body, COLOUR_TEXT_3, notes[radio]);
  lv_label_set_long_mode(shown->note, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(shown->note, COLUMN_WIDTH - ui_px(24));
  lv_obj_set_pos(shown->note, COLUMN_WIDTH + COLUMN_GAP + ui_px(28), COLUMN_ROWS_Y + ui_px(16));
}

static int on_favourite_page(void) {
  return level == LEVEL_FAVOURITES || level == LEVEL_FAVOURITE_STATIONS;
}

static int favourite_kind(void) {
  return level == LEVEL_FAVOURITE_STATIONS;
}

static int kind_channels(int radio, int *indices) {
  int count = 0;
  for (int i = 0; i < ui_channel_total() && count < FAVOURITE_LIMIT; i++) {
    if (ui_channel_radio_at(i) == radio) indices[count++] = i;
  }
  return count;
}

static int kind_favourites(int radio, int *indices) {
  int order[FAVOURITE_LIMIT];
  const int chosen = ui_favourite_order(order);
  int count = 0;
  for (int at = 0; at < chosen; at++) {
    if (ui_channel_radio_at(order[at]) == radio) indices[count++] = order[at];
  }
  return count;
}

static int kind_favourite_row(int number) {
  int indices[FAVOURITE_LIMIT];
  const int count = kind_favourites(favourite_kind(), indices);
  for (int row = 0; row < count; row++) {
    if (ui_channel_number_at(indices[row]) == number) return row;
  }
  return 0;
}

static void toggle_kind_favourite(int row) {
  int indices[FAVOURITE_LIMIT];
  const int count = kind_channels(favourite_kind(), indices);
  if (row < count) ui_toggle_favourite(ui_channel_number_at(indices[row]));
}

static lv_obj_t *build_column_list(lv_obj_t *page, int x) {
  lv_obj_t *list = build_rows(page, COLUMN_ROWS_Y);
  const int height = whole_rows_height(CONTENT_HEIGHT - COLUMN_ROWS_Y - ui_px(52)) + ui_px(8);
  lv_obj_set_pos(list, x, COLUMN_ROWS_Y);
  lv_obj_set_size(list, COLUMN_WIDTH + ui_px(8), height);
  lv_obj_set_style_pad_ver(list, ui_px(4), 0);
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  return list;
}

static void refresh_favourites(void) {
  refresh_favourite_tally(0);
  refresh_favourite_tally(1);
  dim_unready_rows();
  if (!on_favourite_page()) return;
  const int radio = favourite_kind();
  const struct favourite_page *page = &favourite_pages[radio];
  int channels[FAVOURITE_LIMIT];
  int order[FAVOURITE_LIMIT];
  const int listed = kind_channels(radio, channels);
  const int chosen = kind_favourites(radio, order);
  if (!chosen) focused_column = COLUMN_CHANNELS;
  const int on_channels = focused && focused_column == COLUMN_CHANNELS;
  const int on_favourites = focused && focused_column == COLUMN_FAVOURITES;
  show_column(page->channel_column, channels, listed, on_channels ? rows[level] : -1, 0);
  show_column(page->favourite_column, order, chosen, on_favourites ? favourite_row : -1, 1);
  const int lifting = ui_favourite_lifted() >= 0;
  for (int i = 0; i < 2; i++) {
    const int lit = focused && (int)focused_column == i;
    lv_obj_set_style_text_color(page->column_labels[i],
      lv_color_hex(lit ? COLOUR_TEXT_1 : COLOUR_TEXT_3), 0);
    lv_obj_set_style_opa(page->column_labels[i], lifting ? MUTED_OPA : LV_OPA_COVER, 0);
  }
}

static void refresh_favourite_tally(int radio) {
  const struct favourite_page *page = &favourite_pages[radio];
  int order[FAVOURITE_LIMIT];
  const int chosen = kind_favourites(radio, order);
  if (chosen) lv_label_set_text_fmt(page->tally, "%d selected", chosen);
  else lv_label_set_text(page->tally, "None selected");
  if (chosen) lv_obj_add_flag(page->note, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_remove_flag(page->note, LV_OBJ_FLAG_HIDDEN);
}

static void dim_unready_rows(void) {
  static const enum level dimmable[] = {
    LEVEL_SHOWN_CHANNELS, LEVEL_FAVOURITE_STATIONS, LEVEL_SHOWN_STATIONS, LEVEL_KIDS_BUTTONS,
  };
  for (size_t i = 0; i < sizeof dimmable / sizeof dimmable[0]; i++) {
    const int group = group_of_level(parent_of(dimmable[i]));
    const int index = group_row_opening(group, dimmable[i]);
    const int row_focused = focused && level == groups[group].level && index == rows[level];
    if (row_unready(dimmable[i])) ui_settings_row_dim(group_row_object(group, index), row_focused);
  }
}

static void show_column(lv_obj_t *list, const int *indices, int count, int focus,
  int in_favourites) {
  while ((int)lv_obj_get_child_count(list) < count) build_column_row(list);
  for (int row = 0; row < (int)lv_obj_get_child_count(list); row++) {
    lv_obj_t *child = lv_obj_get_child(list, row);
    if (row >= count) {
      lv_obj_add_flag(child, LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_remove_flag(child, LV_OBJ_FLAG_HIDDEN);
    show_column_row(child, indices[row], row == focus, in_favourites);
  }
  if (focus >= 0 && focus < count) scroll_to_row(list, lv_obj_get_child(list, focus));
}

static void scroll_to_row(lv_obj_t *list, lv_obj_t *row) {
  lv_obj_update_layout(list);
  const int bottom = lv_obj_get_y(row) + lv_obj_get_height(row) + ui_px(4);
  if (bottom <= lv_obj_get_content_height(list)) ui_scroll_to_y(list, 0);
  else ui_scroll_row_into_view(list, row);
}

static lv_obj_t *build_column_row(lv_obj_t *list) {
  lv_obj_t *row = build_row(list, "");
  lv_obj_set_width(row, COLUMN_WIDTH);
  lv_obj_set_width(lv_obj_get_child(row, 0), COLUMN_WIDTH - ui_px(96));
  lv_obj_t *mark = ui_glyph_create(row, MARK_SIZE);
  lv_obj_align(mark, LV_ALIGN_RIGHT_MID, 0, 0);
  lv_obj_set_style_outline_pad(row, LIFT_OUTLINE, 0);
  lv_obj_set_style_outline_color(row, lv_color_hex(COLOUR_TEXT_1), 0);
  lv_obj_set_style_shadow_color(row, lv_color_hex(0x000000), 0);
  lv_obj_set_style_shadow_opa(row, LV_OPA_70, 0);
  lv_obj_set_style_shadow_offset_y(row, ui_px(8), 0);
  return row;
}

static void show_column_row(lv_obj_t *row, int index, int row_focused, int in_favourites) {
  const int number = ui_channel_number_at(index);
  const int lifted_number = ui_favourite_lifted();
  const int lifted = in_favourites && lifted_number == number;
  lv_label_set_text_fmt(lv_obj_get_child(row, 0), "%d   %s", number, ui_channel_label(index));
  style_row(row, row_focused);
  if (lifted_number >= 0 && !lifted) lv_obj_set_style_opa(row, MUTED_OPA, 0);
  lv_obj_set_style_outline_width(row, lifted ? LIFT_OUTLINE : 0, 0);
  lv_obj_set_style_shadow_width(row, lifted ? LIFT_SHADOW : 0, 0);
  lv_obj_t *mark = lv_obj_get_child(row, 2);
  const enum ui_glyph starred = ui_favourite_number(number) ? UI_GLYPH_STAR : UI_GLYPH_NONE;
  ui_glyph_set(mark, in_favourites ? UI_GLYPH_GRIP : starred, 0);
  const uint32_t rest_colour = in_favourites ? COLOUR_TEXT_3 : COLOUR_TEXT_1;
  lv_obj_set_style_text_color(mark, lv_color_hex(row_focused ? COLOUR_ON_PRIMARY : rest_colour), 0);
}

static int handle_favourites_key(enum ui_key key) {
  if (ui_favourite_lifted() >= 0) return handle_lifted_key(key);
  if (focused_column == COLUMN_CHANNELS) return handle_channel_column_key(key);
  int order[FAVOURITE_LIMIT];
  const int chosen = kind_favourites(favourite_kind(), order);
  if (key == UI_KEY_UP) favourite_row = ui_step_row(favourite_row, chosen, -1);
  if (key == UI_KEY_DOWN) favourite_row = ui_step_row(favourite_row, chosen, 1);
  if (chosen > rows_per_page()) favourite_row = paged_row(key, favourite_row, chosen);
  if (key == UI_KEY_LEFT) focused_column = COLUMN_CHANNELS;
  const int moves = key == UI_KEY_OK || key == UI_KEY_YELLOW;
  if (moves && chosen > 1) ui_favourite_lift(focused_favourite_number());
  if (key == UI_KEY_RED) remove_focused_favourite(chosen);
  if (key == UI_KEY_BACK) return go_back();
  return 1;
}

static int handle_channel_column_key(enum ui_key key) {
  int indices[FAVOURITE_LIMIT];
  const int radio = favourite_kind();
  const int chosen = kind_favourites(radio, indices);
  if (key != UI_KEY_RIGHT || !chosen) return handle_list_key(key, kind_channels(radio, indices));
  focused_column = COLUMN_FAVOURITES;
  if (favourite_row >= chosen) favourite_row = chosen - 1;
  return 1;
}

static int handle_lifted_key(enum ui_key key) {
  if (key == UI_KEY_UP) ui_favourite_shift(-1);
  if (key == UI_KEY_DOWN) ui_favourite_shift(1);
  const int moved = key == UI_KEY_UP || key == UI_KEY_DOWN;
  if (moved) favourite_row = kind_favourite_row(ui_favourite_lifted());
  if (key == UI_KEY_OK || key == UI_KEY_YELLOW) ui_favourite_place();
  if (key == UI_KEY_BACK) cancel_lift();
  return 1;
}

static void cancel_lift(void) {
  const int number = ui_favourite_lifted();
  if (number < 0) return;
  ui_favourite_cancel();
  favourite_row = kind_favourite_row(number);
}

static void remove_focused_favourite(int chosen) {
  ui_toggle_favourite(focused_favourite_number());
  if (favourite_row == chosen - 1 && favourite_row > 0) favourite_row--;
  if (chosen == 1) focused_column = COLUMN_CHANNELS;
}

static int focused_favourite_number(void) {
  int order[FAVOURITE_LIMIT];
  const int chosen = kind_favourites(favourite_kind(), order);
  return favourite_row < chosen ? ui_channel_number_at(order[favourite_row]) : -1;
}

static void add_favourite_hints(void) {
  if (!on_favourite_page()) return;
  if (ui_favourite_lifted() >= 0) {
    lv_obj_clean(wayfinding_bar);
    ui_glyph_hint(wayfinding_bar, UI_GLYPH_UP, UI_GLYPH_DOWN, "Move");
    ui_key_hint(wayfinding_bar, "OK", "Drop");
    ui_key_hint(wayfinding_bar, "Back", "Cancel");
    return;
  }
  if (focused_column != COLUMN_FAVOURITES) return;
  int order[FAVOURITE_LIMIT];
  if (kind_favourites(favourite_kind(), order) > 1) ui_key_hint(wayfinding_bar, "OK", "Move");
  ui_colour_hint(wayfinding_bar, COLOUR_RECORD, "Remove");
}

static void build_channels_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_CHANNELS, "HD and SD");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < UI_CHANNEL_FILTER_COUNT; i++) {
    filter_rows[i] = build_row(list, filter_titles[i]);
    build_dot(filter_rows[i]);
  }
}

static void build_online_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_ONLINE, "Logos and pictures");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < ONLINE_COUNT; i++) {
    online_rows[i] = build_row(list, online_titles[i]);
    lv_obj_set_width(lv_obj_get_child(online_rows[i], 0), ONLINE_NAME_WIDTH);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, ONLINE_NOTE_Y);
  ui_set_wrapped_text(note, "Channel logos and programme pictures download over the internet.");
}

static void build_ad_break_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_AD_BREAKS, "Ad break detection");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < AD_BREAK_ROW_COUNT; i++) {
    ad_break_rows[i] = build_row(list, ad_break_titles[i]);
    lv_obj_set_width(lv_obj_get_child(ad_break_rows[i], 0), ONLINE_NAME_WIDTH);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, ONLINE_NOTE_Y);
  ui_set_wrapped_text(note, ad_break_note);
}

static void build_extra_time_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_EXTRA_TIME, "Extra recording time");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < EXTRA_TIME_ROW_COUNT; i++) {
    extra_time_rows[i] = i == EXTRA_TIME_ROW_FOLLOW
      ? build_row_with_note(list, extra_time_titles[i], follow_late_note)
      : build_row(list, extra_time_titles[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, EXTRA_TIME_NOTE_Y);
  ui_set_wrapped_text(note, extra_time_note);
}

static void cycle_extra_time_row(int row) {
  if (row == EXTRA_TIME_ROW_FOLLOW) {
    follow_late_programmes = !follow_late_programmes;
    if (handlers.set_follow_late_programmes) {
      handlers.set_follow_late_programmes(follow_late_programmes);
    }
    return;
  }
  struct ui_recording_rules *rules = ui_recording_rules_defaults();
  if (row == EXTRA_TIME_ROW_START) {
    rules->start_early = recording_rules_step(RECORDING_RULE_START_EARLY, rules->start_early, 1);
    if (handlers.set_start_early) handlers.set_start_early(rules->start_early);
    return;
  }
  rules->finish_late = recording_rules_step(RECORDING_RULE_FINISH_LATE, rules->finish_late, 1);
  if (handlers.set_finish_late) handlers.set_finish_late(rules->finish_late);
}

static void refresh_extra_time(void) {
  const struct ui_recording_rules *rules = ui_recording_rules_defaults();
  const int values[EXTRA_TIME_ROW_FOLLOW] = {rules->start_early, rules->finish_late};
  char text[UI_TEXT];
  lv_label_set_text(lv_obj_get_child(extra_time_rows[EXTRA_TIME_ROW_FOLLOW], 1),
    on_off[follow_late_programmes]);
  for (int i = 0; i < EXTRA_TIME_ROW_FOLLOW; i++) {
    ui_minutes_text(values[i], text, sizeof text);
    lv_label_set_text(lv_obj_get_child(extra_time_rows[i], 1), text);
  }
  style_rows(extra_time_rows, EXTRA_TIME_ROW_COUNT,
    level == LEVEL_EXTRA_TIME ? rows[LEVEL_EXTRA_TIME] : -1);
}

static const char *extra_time_summary(void) {
  const struct ui_recording_rules *rules = ui_recording_rules_defaults();
  snprintf(extra_time_summary_text, sizeof extra_time_summary_text, "%d min early, %d min late",
    rules->start_early, rules->finish_late);
  return extra_time_summary_text;
}

static void build_keep_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_KEEP_EPISODES, "Episodes to keep");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  char title[UI_TEXT];
  for (int i = 0; i < KEEP_CHOICE_COUNT; i++) {
    ui_keep_text(recording_rules_choice(RECORDING_RULE_KEEP, i), title, sizeof title);
    keep_rows[i] = build_row(list, title);
    build_dot(keep_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, KEEP_NOTE_Y);
  ui_set_wrapped_text(note, keep_note);
}

static void choose_keep(int row) {
  struct ui_recording_rules *rules = ui_recording_rules_defaults();
  rules->keep = recording_rules_choice(RECORDING_RULE_KEEP, row);
  if (handlers.set_keep_episodes) handlers.set_keep_episodes(rules->keep);
  close_page();
}

static int keep_row(void) {
  const int keep = ui_recording_rules_defaults()->keep;
  for (int i = 0; i < KEEP_CHOICE_COUNT; i++) {
    if (recording_rules_choice(RECORDING_RULE_KEEP, i) == keep) return i;
  }
  return 0;
}

static void refresh_keep(void) {
  refresh_choice_dots(keep_rows, KEEP_CHOICE_COUNT, keep_row());
  style_rows(keep_rows, KEEP_CHOICE_COUNT,
    level == LEVEL_KEEP_EPISODES ? rows[LEVEL_KEEP_EPISODES] : -1);
}

static const char *keep_summary(void) {
  ui_keep_text(ui_recording_rules_defaults()->keep, keep_summary_text, sizeof keep_summary_text);
  return keep_summary_text;
}

static void build_watch_channels_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_WATCH_CHANNELS, UI_WATCHLIST_NAME " channels");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < RECORDING_CHANNELS_COUNT; i++) {
    watch_channel_rows[i] = build_row(list, ui_channels_text(i));
    build_dot(watch_channel_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, WATCH_CHANNELS_NOTE_Y);
  ui_set_wrapped_text(note, watch_channels_note);
}

static void choose_watch_channels(int row) {
  ui_recording_rules_defaults()->channels = row;
  if (handlers.set_watch_channels) handlers.set_watch_channels(row);
  close_page();
}

static void refresh_watch_channels(void) {
  refresh_choice_dots(watch_channel_rows, RECORDING_CHANNELS_COUNT,
    ui_recording_rules_defaults()->channels);
  style_rows(watch_channel_rows, RECORDING_CHANNELS_COUNT,
    level == LEVEL_WATCH_CHANNELS ? rows[LEVEL_WATCH_CHANNELS] : -1);
}

static const char *watch_channels_summary(void) {
  return ui_channels_text(ui_recording_rules_defaults()->channels);
}

static void build_clock_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_CLOCK, "Clock");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    clock_rows[i] = build_row(list, clock_titles[i]);
    build_dot(clock_rows[i]);
  }
}

static void build_menu_title_pages(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_MENU_TITLE, "Menu title");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < UI_MENU_TITLE_COUNT; i++) {
    menu_title_rows[i] = build_row(list, menu_title_titles[i]);
    build_dot(menu_title_rows[i]);
    lv_obj_t *value = lv_obj_get_child(menu_title_rows[i], 1);
    lv_obj_align(value, LV_ALIGN_RIGHT_MID, -CHOICE_DOT_CLEARANCE, ROW_TEXT_Y);
  }
  menu_title_rows[MENU_TITLE_FADE_ROW] =
    build_setting_below_choices(page, UI_MENU_TITLE_COUNT, menu_title_fade_title);
  const int note_y = note_below_setting_y(UI_MENU_TITLE_COUNT);
  ui_set_wrapped_text(build_message(page, ui_fonts.body, COLOUR_TEXT_2, note_y), menu_title_note);
  build_page(panel, LEVEL_MENU_TITLE_NAME, "Custom title");
  fit_one_line(headings[LEVEL_MENU_TITLE_NAME]);
  lv_obj_t *fade_page = build_page(panel, LEVEL_MENU_TITLE_FADE, menu_title_fade_title);
  lv_obj_t *fade_list = build_rows(fade_page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    menu_title_fade_rows[i] = build_row(fade_list, menu_title_fade_titles[i]);
    build_dot(menu_title_fade_rows[i]);
  }
  ui_set_wrapped_text(build_message(fade_page, ui_fonts.body, COLOUR_TEXT_2, TV_NOTE_Y),
    menu_title_fade_note);
}

static void refresh_menu_title_rows(void) {
  lv_label_set_text(lv_obj_get_child(menu_title_rows[UI_MENU_TITLE_GREETING], 1),
    ui_menu_greeting());
  lv_label_set_text(lv_obj_get_child(menu_title_rows[UI_MENU_TITLE_CUSTOM], 1), ui_menu_title_name());
  lv_label_set_text(lv_obj_get_child(menu_title_rows[MENU_TITLE_FADE_ROW], 1),
    menu_title_fade_summary());
  refresh_choice_dots(menu_title_rows, UI_MENU_TITLE_COUNT, ui_menu_title());
  style_rows(menu_title_rows, MENU_TITLE_PAGE_ROWS,
    level == LEVEL_MENU_TITLE ? rows[LEVEL_MENU_TITLE] : -1);
  refresh_choice_dots(menu_title_fade_rows, 2, tv_row(ui_menu_title_fades()));
  style_rows(menu_title_fade_rows, 2,
    level == LEVEL_MENU_TITLE_FADE ? rows[LEVEL_MENU_TITLE_FADE] : -1);
}

static const char *menu_title_fade_summary(void) {
  return on_off[ui_menu_title_fades()];
}

static void choose_menu_title_fade(int row) {
  ui_set_menu_title_fade(tv_row(row));
  if (handlers.set_menu_title_fade) handlers.set_menu_title_fade(ui_menu_title_fades());
  close_page();
}

static const char *menu_title_summary(void) {
  const enum ui_menu_title choice = ui_menu_title();
  return choice == UI_MENU_TITLE_CUSTOM ? ui_menu_title_name() : menu_title_titles[choice];
}

static void choose_menu_title(int row) {
  if (row == MENU_TITLE_FADE_ROW) {
    enter(LEVEL_MENU_TITLE_FADE);
    return;
  }
  if (row == UI_MENU_TITLE_CUSTOM) {
    open_menu_title_name();
    return;
  }
  ui_set_menu_title((enum ui_menu_title)row, NULL);
  if (handlers.set_menu_title) handlers.set_menu_title(row, ui_menu_title_name());
  close_page();
}

static void open_menu_title_name(void) {
  lv_obj_set_parent(password_keyboard, pages[LEVEL_MENU_TITLE_NAME]);
  ui_keyboard_show_in(password_keyboard);
  ui_keyboard_open("Save", 1, UI_MENU_TITLE_NAME_LIMIT, 0);
  ui_keyboard_allow_unicode();
  ui_keyboard_set_text(ui_menu_title_name());
  open_level(LEVEL_MENU_TITLE_NAME);
}

static void handle_menu_title_name_key(enum ui_key key) {
  const enum ui_keyboard_result result = ui_keyboard_handle_key(key);
  if (result == UI_KEYBOARD_CANCELLED) {
    go_back();
    return;
  }
  if (result != UI_KEYBOARD_DONE) return;
  char typed[UI_TEXT];
  snprintf(typed, sizeof typed, "%s", ui_keyboard_text());
  trim_spaces(typed);
  ui_keyboard_wipe();
  ui_set_menu_title(typed[0] ? UI_MENU_TITLE_CUSTOM : UI_MENU_TITLE_FREETVBOX, typed);
  if (handlers.set_menu_title) handlers.set_menu_title(ui_menu_title(), ui_menu_title_name());
  open_level(parent_of(LEVEL_MENU_TITLE));
}

static void trim_spaces(char *text) {
  size_t start = 0;
  while (text[start] == ' ') start++;
  memmove(text, text + start, strlen(text + start) + 1);
  size_t end = strlen(text);
  while (end > 0 && text[end - 1] == ' ') text[--end] = '\0';
}

static void build_resolution_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_RESOLUTION, "Resolution");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < UI_RESOLUTION_COUNT; i++) {
    resolution_rows[i] = build_row(list, resolution_titles[i]);
    build_dot(resolution_rows[i]);
  }
  lv_obj_t *format = lv_obj_get_child(resolution_rows[UI_RESOLUTION_AUTOMATIC], 1);
  lv_obj_align(format, LV_ALIGN_RIGHT_MID, -CHOICE_DOT_CLEARANCE, ROW_TEXT_Y);
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, RESOLUTION_NOTE_Y);
  ui_set_wrapped_text(note, "Automatic uses the sharpest picture the TV supports.");
}

static void build_remote_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_REMOTE, "Use another remote");
  lv_obj_t *message = build_message(page, ui_fonts.body, COLOUR_TEXT_2, HEADING_HEIGHT + ui_px(8));
  ui_set_wrapped_text(message, "The Fetch remote works without setup. To use another remote made "
    "for this box, press each of its buttons when the name appears. Exit cancels. "
    "To pair a Bluetooth remote, go back and choose Fetch Bluetooth remote.");
  remote_button = build_button(page, HEADING_HEIGHT + ui_px(128), "Set up another remote");
}

static void build_remote_button_pages(lv_obj_t *panel) {
  const struct ui_button_pages button_pages = {
    build_page(panel, LEVEL_REMOTE_BUTTONS, "Remote buttons"),
    build_page(panel, LEVEL_BUTTON_PLACE, ui_remote_button_title()),
    build_page(panel, LEVEL_BUTTON_CHANNEL, "A favourite channel"),
    build_page(panel, LEVEL_BUTTON_REMOVE, ""),
  };
  ui_remote_buttons_create(&button_pages);
}

static void choose_button_place(int row) {
  const enum ui_button_place_step step = ui_remote_button_choose_place(row);
  if (step == UI_BUTTON_PLACE_SAVED) close_page();
  if (step == UI_BUTTON_PLACE_CHANNELS) enter(LEVEL_BUTTON_CHANNEL);
}

static int handle_remote_buttons_key(enum ui_key key) {
  const int row = rows[LEVEL_REMOTE_BUTTONS];
  if (key == UI_KEY_YELLOW && ui_remote_buttons_room()) {
    if (handlers.add_button) handlers.add_button();
    return 1;
  }
  if (key == UI_KEY_RED && ui_remote_button_removable(row)) {
    ui_remote_button_open(row);
    open_level(LEVEL_BUTTON_REMOVE);
    return 1;
  }
  return handle_list_key(key, ui_remote_button_rows());
}

static void choose_button_remove_row(int row) {
  open_level(LEVEL_REMOTE_BUTTONS);
  if (row == 1) ui_remote_button_remove();
}

static void add_remote_button_hints(void) {
  if (level != LEVEL_REMOTE_BUTTONS) return;
  if (ui_remote_buttons_room()) {
    ui_colour_hint(wayfinding_bar, COLOUR_KEY_YELLOW, "Add a button");
  }
  if (!ui_remote_button_removable(rows[LEVEL_REMOTE_BUTTONS])) return;
  ui_colour_hint(wayfinding_bar, COLOUR_RECORD, "Remove");
}

static void refresh_remote_buttons(void) {
  lv_label_set_text(headings[LEVEL_BUTTON_PLACE], ui_remote_button_title());
  lv_label_set_text_fmt(headings[LEVEL_BUTTON_REMOVE], "Remove %s?", ui_remote_button_title());
  const int button_count = ui_remote_button_rows();
  if (rows[LEVEL_REMOTE_BUTTONS] >= button_count) rows[LEVEL_REMOTE_BUTTONS] = button_count - 1;
  const int channels = ui_remote_button_channel_count();
  if (level == LEVEL_BUTTON_CHANNEL && !channels) open_level(LEVEL_BUTTON_PLACE);
  if (rows[LEVEL_BUTTON_CHANNEL] >= channels) {
    rows[LEVEL_BUTTON_CHANNEL] = channels ? channels - 1 : 0;
  }
  const struct ui_button_focus focus = {
    focused && level == LEVEL_REMOTE_BUTTONS ? rows[LEVEL_REMOTE_BUTTONS] : -1,
    focused && level == LEVEL_BUTTON_PLACE ? rows[LEVEL_BUTTON_PLACE] : -1,
    focused && level == LEVEL_BUTTON_CHANNEL ? rows[LEVEL_BUTTON_CHANNEL] : -1,
    focused && level == LEVEL_BUTTON_REMOVE ? rows[LEVEL_BUTTON_REMOVE] : -1,
  };
  ui_remote_buttons_refresh(&focus);
}

void ui_settings_refresh_buttons(void) {
  if (pages[LEVEL_REMOTE_BUTTONS]) refresh();
}

void ui_settings_remove_button(int button) {
  if (handlers.remove_button) handlers.remove_button(button);
}

void ui_settings_open_learnt_button(int button) {
  if (level != LEVEL_REMOTE_BUTTONS) return;
  rows[LEVEL_REMOTE_BUTTONS] = ui_remote_button_row_of(button);
  ui_remote_button_open(rows[LEVEL_REMOTE_BUTTONS]);
  enter(LEVEL_BUTTON_PLACE);
  refresh();
}

void ui_settings_save_button(int button, const struct ui_button_choice *choice) {
  if (handlers.set_button_choice) handlers.set_button_choice(button, choice);
}

static void build_bluetooth_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_BLUETOOTH, "Fetch Bluetooth remote");
  build_remote_panel(&remote_intro, page);
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < BLUETOOTH_ROW_COUNT; i++) {
    bluetooth_rows[i] = build_row(list, bluetooth_row_titles[i]);
  }
  const int status_y = NOTE_BELOW_ROWS_Y(BLUETOOTH_ROW_COUNT);
  bluetooth_status = build_message(page, ui_fonts.section, COLOUR_TEXT_1, status_y);
  bluetooth_note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, status_y + ui_px(44));
  ui_set_wrapped_text(bluetooth_note, "To change to another remote, choose Pair again with the "
    "new one.");
}

static void build_bluetooth_pair_page(lv_obj_t *panel) {
  build_remote_panel(&remote_pairing, build_page(panel, LEVEL_BLUETOOTH_PAIR, "Pair the remote"));
}

static void build_bluetooth_forget_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_BLUETOOTH_FORGET, "");
  forget_question = headings[LEVEL_BLUETOOTH_FORGET];
  fit_one_line(forget_question);
  forget_detail = build_message(page, ui_fonts.body, COLOUR_TEXT_2, HEADING_HEIGHT + ui_px(8));
  lv_obj_t *list = build_rows(page, QUESTION_ROWS_Y);
  for (int i = 0; i < 2; i++) forget_rows[i] = build_row(list, forget_titles[i]);
}

static int bluetooth_usable(void) {
  return bluetooth.running && bluetooth.available;
}

static int voice_remote_paired(void) {
  return bluetooth_usable() && bluetooth.paired && bluetooth.voice;
}

static int bluetooth_row_count(void) {
  return bluetooth_usable() && bluetooth.paired ? BLUETOOTH_ROW_COUNT : 0;
}

static int handle_bluetooth_key(enum ui_key key) {
  if (bluetooth_row_count()) return handle_list_key(key, BLUETOOTH_ROW_COUNT);
  if (key == UI_KEY_BACK || key == UI_KEY_LEFT) return go_back();
  if (key == UI_KEY_OK && bluetooth_usable()) start_pairing();
  return 1;
}

static void choose_bluetooth_row(int row) {
  if (row == BLUETOOTH_ROW_PAIR) offer_pairing();
  if (row == BLUETOOTH_ROW_FORGET) open_level(LEVEL_BLUETOOTH_FORGET);
}

static void offer_pairing(void) {
  pairing_waits_for_start = 1;
  open_level(LEVEL_BLUETOOTH_PAIR);
}

static void start_pairing(void) {
  pairing_waits_for_start = 0;
  bluetooth.pairing = bluetooth_usable();
  bluetooth.connecting = 0;
  bluetooth.result = UI_BLUETOOTH_RESULT_NONE;
  pairing_asked_at = lv_tick_get();
  open_level(LEVEL_BLUETOOTH_PAIR);
  if (handlers.pair_remote) handlers.pair_remote();
}

static int pairing_runs(void) {
  if (!bluetooth_usable() || pairing_waits_for_start) return 0;
  const int starting = bluetooth.result == UI_BLUETOOTH_RESULT_NONE &&
    lv_tick_elaps(pairing_asked_at) < PAIRING_START_MS;
  return bluetooth.pairing || starting;
}

static void handle_pair_key(enum ui_key key) {
  if (key != UI_KEY_BACK && key != UI_KEY_OK) return;
  const int retry = key == UI_KEY_OK && bluetooth_usable() && !pairing_runs() &&
    (pairing_waits_for_start || bluetooth.result != UI_BLUETOOTH_RESULT_PAIRED);
  if (retry) start_pairing();
  else close_page();
}

static void stop_pairing_on_leave(enum level next) {
  if (level != LEVEL_BLUETOOTH_PAIR || next == LEVEL_BLUETOOTH_PAIR || !pairing_runs()) return;
  bluetooth.pairing = 0;
  bluetooth.connecting = 0;
  if (handlers.cancel_pairing) handlers.cancel_pairing();
}

static void forget_paired_remote(int row) {
  open_level(LEVEL_BLUETOOTH);
  if (row != 1) return;
  const struct ui_bluetooth forgotten = {.running = bluetooth.running,
    .available = bluetooth.available, .battery = -1};
  ui_set_bluetooth(&forgotten);
  if (handlers.forget_remote) handlers.forget_remote();
}

static void refresh_bluetooth(void) {
  const int paired = bluetooth_row_count() > 0;
  for (int i = 0; i < BLUETOOTH_ROW_COUNT; i++) set_shown(bluetooth_rows[i], paired);
  style_rows(bluetooth_rows, BLUETOOTH_ROW_COUNT,
    level == LEVEL_BLUETOOTH ? rows[LEVEL_BLUETOOTH] : -1);
  set_shown(bluetooth_status, paired);
  set_shown(bluetooth_note, paired);
  ui_set_wrapped_text(bluetooth_status, bluetooth_status_line());
  set_shown(remote_intro.column, !paired);
  const struct remote_view intro = remote_intro_view();
  show_remote_panel(&remote_intro, &intro, focused && level == LEVEL_BLUETOOTH);
  const struct remote_view pairing = remote_pairing_view();
  show_remote_panel(&remote_pairing, &pairing, focused && level == LEVEL_BLUETOOTH_PAIR);
  const char *name = known_remote_name();
  lv_label_set_text_fmt(forget_question, "Forget %s?", bluetooth.voice
    ? "the Fetch Bluetooth remote" : name[0] ? name : "the remote");
  ui_set_wrapped_text(forget_detail, bluetooth.voice
    ? "It still works when pointed at the box. Voice search stops until the remote is paired again."
    : "Its buttons stop working until you pair it again.");
  style_rows(forget_rows, 2,
    level == LEVEL_BLUETOOTH_FORGET ? rows[LEVEL_BLUETOOTH_FORGET] : -1);
  mark_destructive(forget_rows, LEVEL_BLUETOOTH_FORGET);
}

static struct remote_view remote_intro_view(void) {
  if (!bluetooth_usable()) {
    return (struct remote_view){.lead = "Bluetooth isn't available on this box",
      .notes = {"The Fetch remote works when pointed at the box."}};
  }
  return (struct remote_view){.lead = "It's the Fetch remote with a mic button",
    .notes = {"Pair it to search by voice and to use it without pointing at the box."},
    .faint = "Another brand of Bluetooth remote pairs here too.", .button = "Pair the remote",
    .mark = REMOTE_MARK_MIC};
}

static struct remote_view remote_pairing_view(void) {
  if (!bluetooth_usable()) {
    struct remote_view unavailable = remote_intro_view();
    unavailable.button = "Back";
    return unavailable;
  }
  if (pairing_waits_for_start) {
    return (struct remote_view){.lead = "Choose Start, then hold ● and Left",
      .notes = {"Let go when the light flashes green and red. Keep the remote near the box."},
      .faint = "For another brand, follow the pairing steps in its manual.", .button = "Start"};
  }
  if (pairing_runs() && bluetooth.connecting) {
    return (struct remote_view){.lead = "Remote found",
      .notes = {"Let go of the buttons. Connecting takes about 10 seconds."},
      .button = "Cancel", .busy = 1};
  }
  if (pairing_runs()) {
    return (struct remote_view){
      .lead = "Hold ● and Left until the light flashes green and red",
      .notes = {"Then let go, and keep the remote near the box."},
      .faint = "For another brand, follow the pairing steps in its manual.",
      .button = "Cancel", .busy = 1};
  }
  if (bluetooth.result == UI_BLUETOOTH_RESULT_PAIRED) return paired_view();
  if (bluetooth.result == UI_BLUETOOTH_RESULT_FAILED) {
    return (struct remote_view){.lead = "The remote didn't connect",
      .notes = {"It was found, but the connection didn't finish.",
        "Hold ● and Left again until the light flashes, then let go."},
      .faint = "The remote still works when pointed at the box.", .button = "Try again"};
  }
  return (struct remote_view){.lead = "No remote found",
    .notes = {"Hold ● and Left until the light flashes green and red, then let go.",
      "Keep the remote near the box."},
    .faint = "A Fetch remote with no mic button needs no pairing.", .button = "Try again"};
}

static struct remote_view paired_view(void) {
  return (struct remote_view){.lead = "Paired",
    .notes = {!bluetooth.voice ? "To try it, press a button on the new remote."
      : voice.enabled ? "To try it, hold the mic button and say a channel."
      : "To try it, point the remote away from the box and press a button."},
    .button = "Done", .mark = REMOTE_MARK_TICK};
}

static const char *known_remote_name(void) {
  return strcmp(bluetooth.name, "Bluetooth remote") ? bluetooth.name : "";
}

static const char *bluetooth_status_line(void) {
  const char *name = bluetooth.voice ? "" : known_remote_name();
  char battery[24] = "";
  if (bluetooth.connected && bluetooth.battery >= 0) {
    snprintf(battery, sizeof battery, " · Battery %d%%", bluetooth.battery);
  }
  snprintf(bluetooth_status_text, sizeof bluetooth_status_text, "%s%s%s%s", name,
    name[0] ? " · " : "",
    bluetooth.connected ? "Connected" : "Paired. Connects when you press a button.", battery);
  return bluetooth_status_text;
}

static void build_remote_panel(struct remote_panel *panel, lv_obj_t *page) {
  panel->column = build_remote_column(page, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_pos(panel->column, ui_px(4), HEADING_HEIGHT + ui_px(8));
  lv_obj_t *top = build_remote_column(panel->column, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(top, PAIRED_TEXT_X - PAIRED_TICK_SIZE - ui_px(4), 0);
  panel->mic = ui_mic_badge(top);
  panel->tick = ui_glyph_create(top, PAIRED_TICK_SIZE);
  lv_obj_set_style_text_color(panel->tick, lv_color_hex(COLOUR_PRIMARY), 0);
  lv_obj_t *texts = build_remote_column(top, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(texts, REMOTE_LINE_GAP, 0);
  panel->lead = build_remote_line(texts, ui_fonts.section, COLOUR_TEXT_1);
  lv_obj_set_style_margin_bottom(panel->lead, ui_px(6), 0);
  for (int i = 0; i < REMOTE_NOTE_COUNT; i++) {
    panel->notes[i] = build_remote_line(texts, ui_fonts.body, COLOUR_TEXT_2);
  }
  panel->faint = build_remote_line(texts, ui_fonts.body, COLOUR_TEXT_3);
  panel->spinner = ui_spinner(panel->column);
  lv_obj_set_style_margin_top(panel->spinner, ui_px(20), 0);
  lv_obj_set_style_margin_left(panel->spinner, ui_px(4), 0);
  panel->button = build_button(panel->column, 0, "");
  lv_obj_set_style_margin_top(panel->button, ui_px(32), 0);
}

static lv_obj_t *build_remote_column(lv_obj_t *parent, lv_flex_flow_t flow) {
  lv_obj_t *box = lv_obj_create(parent);
  lv_obj_remove_style_all(box);
  lv_obj_set_size(box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(box, flow);
  lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  return box;
}

static lv_obj_t *build_remote_line(lv_obj_t *parent, const lv_font_t *font, uint32_t colour) {
  return ui_colour_key_line(&(struct ui_colour_key_text){.parent = parent, .font = font,
    .text_colour = colour, .before = "", .key_colour = COLOUR_RECORD, .after = ""});
}

static void show_remote_panel(const struct remote_panel *panel, const struct remote_view *view,
  int button_focused) {
  set_shown(panel->mic, view->mark == REMOTE_MARK_MIC);
  set_shown(panel->tick, view->mark == REMOTE_MARK_TICK);
  ui_glyph_set(panel->tick, view->mark == REMOTE_MARK_TICK ? UI_GLYPH_TICK : UI_GLYPH_NONE, 0);
  show_remote_line(panel->lead, view->lead);
  for (int i = 0; i < REMOTE_NOTE_COUNT; i++) show_remote_line(panel->notes[i], view->notes[i]);
  show_remote_line(panel->faint, view->faint);
  ui_spinner_show(panel->spinner, view->busy);
  set_shown(panel->button, view->button != NULL);
  lv_label_set_text(lv_obj_get_child(panel->button, 0), view->button ? view->button : "");
  style_row(panel->button, button_focused);
}

static void show_remote_line(lv_obj_t *line, const char *text) {
  set_shown(line, text != NULL);
  if (!text) return;
  const char *key = strstr(text, " ● ");
  set_shown(lv_obj_get_child(line, 1), key != NULL);
  set_shown(lv_obj_get_child(line, 2), key != NULL);
  lv_label_set_text_fmt(lv_obj_get_child(line, 0), "%.*s",
    (int)(key ? (size_t)(key - text) : strlen(text)), text);
  if (key) lv_label_set_text(lv_obj_get_child(line, 2), key + strlen(" ● "));
}

static void build_game_pad_pages(lv_obj_t *panel) {
  build_game_pad_page(panel);
  build_game_pad_pair_page(panel);
  build_game_pad_forget_page(panel);
}

static void build_game_pad_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_GAME_PAD, "Game pad");
  game_pad_intro = build_message(page, ui_fonts.body, COLOUR_TEXT_2, HEADING_HEIGHT + ui_px(8));
  game_pad_start_button = build_button(page, HEADING_HEIGHT + ui_px(128), "Pair a game pad");
  game_pad_row = build_row(build_rows(page, HEADED_ROWS_Y), "");
  game_pad_note = build_message(page, ui_fonts.body, COLOUR_TEXT_2,
    HEADED_ROWS_Y + ROW_HEIGHT + GROUP_NOTE_GAP);
}

static void build_game_pad_pair_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_GAME_PAD_PAIR, "Pair a game pad");
  build_game_pad_steps(page);
  pad_progress = lv_obj_create(page);
  lv_obj_remove_style_all(pad_progress);
  lv_obj_set_size(pad_progress, MESSAGE_WIDTH, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(pad_progress, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(pad_progress, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
    LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(pad_progress, NOTE_GAP, 0);
  lv_obj_set_pos(pad_progress, ui_px(8), PAD_STATUS_Y);
  pad_spinner = ui_spinner(pad_progress);
  pad_progress_text = ui_text(pad_progress, ui_fonts.body, COLOUR_TEXT_2, "");
  pad_message = build_message(page, ui_fonts.section, COLOUR_TEXT_1, PAD_STATUS_Y);
  pad_message_note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, PAD_STATUS_NOTE_Y);
  pad_tick = ui_glyph_create(page, PAIRED_TICK_SIZE);
  lv_obj_set_style_text_color(pad_tick, lv_color_hex(COLOUR_PRIMARY), 0);
  lv_obj_set_pos(pad_tick, ui_px(4), HEADING_HEIGHT + ui_px(8));
  pad_list = build_rows(page, PAD_FOUND_ROWS_Y);
  for (int i = 0; i < UI_GAME_PAD_FOUND_LIMIT; i++) pad_rows[i] = build_row(pad_list, "");
  pad_button = build_button(page, PAD_BUTTON_Y, "");
}

static void build_game_pad_steps(lv_obj_t *page) {
  pad_steps_block = lv_obj_create(page);
  lv_obj_remove_style_all(pad_steps_block);
  lv_obj_set_size(pad_steps_block, CONTENT_WIDTH, PAD_STATUS_Y);
  lv_obj_remove_flag(pad_steps_block, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *lead = build_message(pad_steps_block, ui_fonts.section, COLOUR_TEXT_1, PAD_LEAD_Y);
  ui_set_wrapped_text(lead, "Put your game pad in pairing mode");
  for (int i = 0; i < PAD_STEP_COUNT; i++) {
    const int y = PAD_STEP_FIRST_Y + i * PAD_STEP_PITCH;
    lv_obj_t *name = ui_text(pad_steps_block, ui_fonts.body, COLOUR_TEXT_1, pad_steps[i].name);
    lv_obj_set_pos(name, ui_px(4), y);
    lv_obj_t *steps = ui_text(pad_steps_block, ui_fonts.body, COLOUR_TEXT_2, pad_steps[i].steps);
    lv_label_set_long_mode(steps, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(steps, PAD_STEP_TEXT_WIDTH);
    lv_obj_set_pos(steps, ui_px(4) + PAD_STEP_NAME_WIDTH, y);
  }
  lv_obj_t *note = ui_text(pad_steps_block, ui_fonts.meta, COLOUR_TEXT_3, pad_steps_note);
  lv_obj_set_pos(note, ui_px(4), PAD_STEPS_NOTE_Y);
}

static void build_game_pad_forget_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_GAME_PAD_FORGET, "");
  pad_forget_question = headings[LEVEL_GAME_PAD_FORGET];
  fit_one_line(pad_forget_question);
  lv_obj_t *detail = build_message(page, ui_fonts.body, COLOUR_TEXT_2, HEADING_HEIGHT + ui_px(8));
  ui_set_wrapped_text(detail, "Its buttons stop working. To use it again, pair it again.");
  lv_obj_t *list = build_rows(page, QUESTION_ROWS_Y);
  for (int i = 0; i < 2; i++) pad_forget_rows[i] = build_row(list, forget_titles[i]);
}

static const char *game_pad_summary(void) {
  if (!bluetooth_usable()) return "Not available";
  if (!game_pad.saved) return "Not paired";
  return game_pad.connected ? "Connected" : "Not connected";
}

static int handle_game_pad_key(enum ui_key key) {
  if (key == UI_KEY_RED && game_pad.saved) {
    open_level(LEVEL_GAME_PAD_FORGET);
    return 1;
  }
  if (key == UI_KEY_OK && bluetooth_usable() && !game_pad.saved) {
    start_game_pad_search();
    return 1;
  }
  if (key == UI_KEY_BACK || key == UI_KEY_LEFT) return go_back();
  return 1;
}

static int handle_game_pad_pair_key(enum ui_key key) {
  const enum pad_view view = game_pad_view();
  const int choosing = view == PAD_VIEW_FOUND;
  if (key == UI_KEY_BACK && view == PAD_VIEW_PAIRING) {
    cancel_game_pad_pairing();
    return 1;
  }
  if (key == UI_KEY_BACK) return go_back();
  if (choosing && key == UI_KEY_OK) {
    pair_focused_game_pad();
    return 1;
  }
  if (choosing) return key == UI_KEY_LEFT ? 1 : handle_list_key(key, game_pad.found_count);
  if (key != UI_KEY_OK) return 1;
  if (view == PAD_VIEW_PAIRED || view == PAD_VIEW_UNAVAILABLE) return go_back();
  const int retry = view == PAD_VIEW_NOT_FOUND || view == PAD_VIEW_FAILED ||
    view == PAD_VIEW_STOPPED;
  if (retry) start_game_pad_search();
  return 1;
}

static void start_game_pad_search(void) {
  game_pad.searching = 1;
  game_pad.result = UI_GAME_PAD_RESULT_NONE;
  game_pad.found_count = 0;
  rows[LEVEL_GAME_PAD_PAIR] = 0;
  if (level != LEVEL_GAME_PAD_PAIR) open_level(LEVEL_GAME_PAD_PAIR);
  if (handlers.search_game_pads) handlers.search_game_pads();
}

static void pair_focused_game_pad(void) {
  const int row = rows[LEVEL_GAME_PAD_PAIR];
  if (row >= game_pad.found_count) return;
  const struct ui_game_pad_found *chosen = &game_pad.found[row];
  snprintf(game_pad_choice, sizeof game_pad_choice, "%s", chosen->name[0] ? chosen->name
    : "the game pad");
  game_pad.searching = 0;
  game_pad.pairing = 1;
  game_pad.result = UI_GAME_PAD_RESULT_NONE;
  if (handlers.pair_game_pad) handlers.pair_game_pad(chosen->address);
}

static void cancel_game_pad_pairing(void) {
  game_pad.pairing = 0;
  game_pad.result = UI_GAME_PAD_RESULT_NONE;
  if (handlers.cancel_game_pad_search) handlers.cancel_game_pad_search();
}

static void show_game_pad_link_change(const struct ui_game_pad *next) {
  const int same_pad = game_pad.saved && next->saved && !strcmp(game_pad.name, next->name);
  if (!same_pad || game_pad.connected == next->connected) return;
  if (level == LEVEL_GAME_PAD_PAIR && focused) return;
  ui_show_message_for(next->connected ? "Game pad connected" : "Game pad disconnected",
    GAME_PAD_NOTICE_MS);
}

static void forget_game_pad(int row) {
  open_level(LEVEL_GAME_PAD);
  if (row != 1) return;
  game_pad.saved = 0;
  game_pad.connected = 0;
  game_pad.result = UI_GAME_PAD_RESULT_NONE;
  if (handlers.forget_game_pad) handlers.forget_game_pad();
}

static void stop_game_pad_search_on_leave(enum level next) {
  const int on_pairing = level == LEVEL_GAME_PAD_PAIR;
  const int staying = next == LEVEL_GAME_PAD_PAIR;
  if (!on_pairing || staying) return;
  if (game_pad.pairing) cancel_game_pad_pairing();
  if (!game_pad.searching) return;
  game_pad.searching = 0;
  if (handlers.cancel_game_pad_search) handlers.cancel_game_pad_search();
}

static enum pad_view game_pad_view(void) {
  if (!bluetooth_usable()) return PAD_VIEW_UNAVAILABLE;
  if (game_pad.pairing) return PAD_VIEW_PAIRING;
  if (game_pad.saved && game_pad.result == UI_GAME_PAD_RESULT_PAIRED) return PAD_VIEW_PAIRED;
  if (bluetooth.pairing) return PAD_VIEW_REMOTE_BUSY;
  if (game_pad.result == UI_GAME_PAD_RESULT_REMOTE_BUSY) return PAD_VIEW_STOPPED;
  if (game_pad.result == UI_GAME_PAD_RESULT_FAILED) return PAD_VIEW_FAILED;
  if (game_pad.found_count) return PAD_VIEW_FOUND;
  if (game_pad.searching) return PAD_VIEW_SEARCHING;
  return PAD_VIEW_NOT_FOUND;
}

static void refresh_game_pad(void) {
  const int usable = bluetooth_usable();
  const int saved = usable && game_pad.saved;
  set_shown(game_pad_intro, !saved);
  set_shown(game_pad_start_button, usable && !saved);
  set_shown(game_pad_row, saved);
  set_shown(game_pad_note, saved);
  ui_set_wrapped_text(game_pad_intro, usable
    ? "Pair a Bluetooth game pad to play games and move around the menus. "
      "The remote keeps working too."
    : "Bluetooth isn't available on this box.");
  style_row(game_pad_start_button, focused && level == LEVEL_GAME_PAD);
  lv_label_set_text(lv_obj_get_child(game_pad_row, 0), game_pad.name[0] ? game_pad.name
    : "Game pad");
  lv_label_set_text(lv_obj_get_child(game_pad_row, 1), game_pad_summary());
  style_row(game_pad_row, focused && level == LEVEL_GAME_PAD);
  ui_set_wrapped_text(game_pad_note, game_pad.connected
    ? "The remote keeps working too. To use a different game pad, forget this one first."
    : "Press Home on the game pad to connect it. To use a different game pad, forget this "
      "one first.");
  lv_label_set_text_fmt(pad_forget_question, "Forget %s?", game_pad.name[0] ? game_pad.name
    : "the game pad");
  style_rows(pad_forget_rows, 2,
    level == LEVEL_GAME_PAD_FORGET ? rows[LEVEL_GAME_PAD_FORGET] : -1);
  mark_destructive(pad_forget_rows, LEVEL_GAME_PAD_FORGET);
  refresh_game_pad_pair();
}

static void refresh_game_pad_pair(void) {
  static char text[UI_TEXT + 32];
  const enum pad_view view = game_pad_view();
  const int paired = view == PAD_VIEW_PAIRED;
  const int choosing = view == PAD_VIEW_FOUND || view == PAD_VIEW_PAIRING;
  set_shown(pad_steps_block, !paired && !choosing && view != PAD_VIEW_UNAVAILABLE);
  ui_glyph_set(pad_tick, paired ? UI_GLYPH_TICK : UI_GLYPH_NONE, 0);
  set_shown(pad_progress, 0);
  set_shown(pad_message, 0);
  set_shown(pad_message_note, 0);
  set_shown(pad_button, 0);
  set_shown(pad_list, view == PAD_VIEW_FOUND);
  lv_obj_set_pos(pad_message, ui_px(4), PAD_STATUS_Y);
  lv_obj_set_pos(pad_message_note, ui_px(4), PAD_STATUS_NOTE_Y);
  lv_obj_set_y(pad_button, PAD_BUTTON_Y);
  lv_obj_set_y(pad_progress, choosing ? PAD_LEAD_Y : PAD_STATUS_Y);
  if (view == PAD_VIEW_SEARCHING) show_pad_progress("Scanning for game pads");
  if (view == PAD_VIEW_FOUND) {
    show_pad_rows();
    show_pad_message("Choose your game pad", "The 8BitDo Micro shows as Pro Controller.", "");
    lv_obj_set_y(pad_message, PAD_LEAD_Y);
    lv_obj_set_y(pad_message_note, PAD_FOUND_NOTE_Y);
  }
  if (view == PAD_VIEW_PAIRING) {
    snprintf(text, sizeof text, "Pairing with %s", game_pad_choice);
    show_pad_progress(text);
  }
  if (view == PAD_VIEW_NOT_FOUND) {
    show_pad_message("No game pads found", "Check that the light blinks fast, then scan again.",
      "Scan again");
  }
  if (view == PAD_VIEW_FAILED) {
    snprintf(text, sizeof text, "Can't pair %s", game_pad_choice[0] ? game_pad_choice
      : "the game pad");
    show_pad_message(text, "Put it in pairing mode again, then scan again.", "Scan again");
  }
  if (view == PAD_VIEW_REMOTE_BUSY) {
    show_pad_message("A remote is pairing", "Scan for game pads after the remote pairs.", "");
  }
  if (view == PAD_VIEW_STOPPED) {
    show_pad_message("Scan stopped", "The scan stopped while a remote paired. Scan again.",
      "Scan again");
  }
  if (view == PAD_VIEW_UNAVAILABLE) {
    show_pad_message("Bluetooth isn't available on this box", "", "Back");
    lv_obj_set_y(pad_message, PAD_LEAD_Y);
    lv_obj_set_y(pad_button, PAD_LEAD_Y + ui_px(64));
  }
  if (!paired) return;
  show_pad_message(game_pad.name[0] ? game_pad.name : "Game pad",
    "Paired. Press a button on the game pad to try it.", "Done");
  lv_obj_set_pos(pad_message, PAIRED_TEXT_X, HEADING_HEIGHT + ui_px(4));
  lv_obj_set_pos(pad_message_note, PAIRED_TEXT_X, HEADING_HEIGHT + ui_px(40));
  lv_obj_set_y(pad_button, HEADING_HEIGHT + ui_px(128));
}

static void show_pad_progress(const char *text) {
  set_shown(pad_progress, 1);
  lv_label_set_text(pad_progress_text, text);
  ui_spinner_show(pad_spinner, 1);
}

static void show_pad_message(const char *message, const char *note, const char *button) {
  ui_spinner_show(pad_spinner, 0);
  set_shown(pad_message, 1);
  set_shown(pad_message_note, note[0] != 0);
  set_shown(pad_button, button[0] != 0);
  ui_set_wrapped_text(pad_message, message);
  ui_set_wrapped_text(pad_message_note, note);
  lv_label_set_text(lv_obj_get_child(pad_button, 0), button);
  style_row(pad_button, focused && level == LEVEL_GAME_PAD_PAIR);
}

static void show_pad_rows(void) {
  ui_spinner_show(pad_spinner, 0);
  for (int i = 0; i < UI_GAME_PAD_FOUND_LIMIT; i++) {
    set_shown(pad_rows[i], i < game_pad.found_count);
    if (i >= game_pad.found_count) continue;
    const struct ui_game_pad_found *found = &game_pad.found[i];
    lv_label_set_text(lv_obj_get_child(pad_rows[i], 0), found->name[0] ? found->name
      : found->address);
  }
  style_rows(pad_rows, game_pad.found_count,
    level == LEVEL_GAME_PAD_PAIR ? rows[LEVEL_GAME_PAD_PAIR] : -1);
}

static void add_game_pad_hints(void) {
  if (level == LEVEL_GAME_PAD && game_pad.saved && bluetooth_usable()) {
    ui_colour_hint(wayfinding_bar, COLOUR_RECORD, "Forget");
  }
}

static void set_shown(lv_obj_t *object, int shown) {
  if (shown) lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
}

static void build_updates_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_UPDATES, "Updates");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < UPDATE_ROW_COUNT; i++) update_rows[i] = build_row(list, update_row_titles[i]);
  update_version_text = build_message(page, ui_fonts.body, COLOUR_TEXT_2, 0);
  update_note_text = build_message(page, ui_fonts.section, COLOUR_TEXT_1, 0);
}

static void build_restart_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_RESTART, "");
  fit_one_line(headings[LEVEL_RESTART]);
  restart_detail = build_message(page, ui_fonts.body, COLOUR_TEXT_2, HEADING_HEIGHT + ui_px(8));
  lv_obj_t *list = build_rows(page, QUESTION_ROWS_Y);
  for (int i = 0; i < 2; i++) restart_rows[i] = build_row(list, restart_titles[i]);
}

static void build_guide_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_GUIDE, "Update guide");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  guide_rows[0] = build_row(list, "Update now");
  const int text_y = NOTE_BELOW_ROWS_Y(1);
  guide_status_text = build_message(page, ui_fonts.body, COLOUR_TEXT_2, text_y);
  guide_schedule_text = build_message(page, ui_fonts.body, COLOUR_TEXT_2,
    text_y + lv_font_get_line_height(ui_fonts.body) + UPDATES_TEXT_GAP);
  ui_set_wrapped_text(guide_schedule_text, guide_schedule_note);
  guide_spinner = ui_spinner(page);
  lv_obj_set_pos(guide_spinner, ui_px(8), text_y);
}

static void build_developer_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SSH_ACCESS, "SSH access");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    developer_rows[i] = build_row(list, developer_titles[i]);
    build_dot(developer_rows[i]);
  }
  lv_obj_t *help = lv_obj_create(page);
  lv_obj_remove_style_all(help);
  lv_obj_set_pos(help, ui_px(4), DEVELOPER_HELP_Y);
  lv_obj_set_size(help, CONTENT_WIDTH - ui_px(8), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(help, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(help, DEVELOPER_TEXT_GAP, 0);
  lv_obj_remove_flag(help, LV_OBJ_FLAG_SCROLLABLE);
  developer_intro = build_message(help, ui_fonts.body, COLOUR_TEXT_2, 0);
  developer_command = build_message(help, ui_fonts.section, COLOUR_TEXT_1, 0);
  developer_detail = ui_web_text_create(help, ui_fonts.body, COLOUR_TEXT_2, MESSAGE_WIDTH);
  developer_button = build_button(help, 0, "Remove all developer keys");
  lv_obj_set_width(developer_button, DEVELOPER_BUTTON_WIDTH);
  lv_obj_set_width(lv_obj_get_child(developer_button, 0), DEVELOPER_BUTTON_WIDTH - ui_px(48));
  lv_obj_set_style_margin_top(developer_button, DEVELOPER_TEXT_GAP, 0);
}

static void build_settings_lock_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SETTINGS_LOCK, "Lock Settings with a PIN");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    settings_lock_rows[i] = build_row(list, settings_lock_titles[i]);
    build_dot(settings_lock_rows[i]);
  }
  lv_obj_t *note = ui_web_text_create(page, ui_fonts.body, COLOUR_TEXT_2, MESSAGE_WIDTH);
  lv_obj_set_pos(note, ui_px(4), TV_NOTE_Y);
  char words[sizeof settings_lock_note + UI_FORGOT_PIN_BYTES];
  snprintf(words, sizeof words, "%s", settings_lock_note);
  ui_forgot_pin_words(words + strlen(words), sizeof words - strlen(words));
  ui_web_text_set(note, words);
}

static int handle_settings_lock_key(enum ui_key key) {
  if (key == UI_KEY_GREEN && ui_settings_lock_on()) {
    ui_pin_open(UI_PIN_CHOOSE, settings_lock_chosen);
    return 1;
  }
  return handle_list_key(key, 2);
}

static void choose_settings_lock(int row) {
  const int wanted = tv_row(row);
  if (wanted && !ui_settings_lock_on()) {
    ui_pin_open(UI_PIN_CHOOSE, settings_lock_chosen);
    return;
  }
  if (!wanted && ui_kids_available() && ui_kids_rules()->locked) {
    ui_show_refusal(kids_lock_refusal);
    return;
  }
  if (!wanted && ui_parental_active(ui_parental_current())) {
    ui_show_refusal(lock_needed_refusal);
    return;
  }
  if (!wanted && ui_settings_lock_on() && ui_settings_lock_turn_off()) {
    ui_play_menu_sound("error");
    refresh();
    return;
  }
  close_page();
}

static void settings_lock_chosen(int passed) {
  if (!passed) return;
  ui_settings_mark_unlocked();
  if (level == LEVEL_SETTINGS_LOCK) close_page();
  refresh();
}

static void build_parental_pages(lv_obj_t *panel) {
  lv_obj_t *limit_page = build_page(panel, LEVEL_RATING_LIMIT, "Rating limit");
  lv_obj_t *limit_list = build_rows(limit_page, HEADED_ROWS_Y);
  for (int i = 0; i < UI_LIMIT_COUNT; i++) {
    rating_limit_rows[i] = build_row(limit_list, rating_limit_titles[i]);
    build_dot(rating_limit_rows[i]);
  }
  lv_obj_t *limit_note = build_message(limit_page, ui_fonts.body, COLOUR_TEXT_2,
    RATING_LIMIT_NOTE_Y);
  ui_set_wrapped_text(limit_note, rating_limit_note);
  lv_obj_t *unrated_page = build_page(panel, LEVEL_UNRATED, "Programmes with no rating");
  lv_obj_t *unrated_list = build_rows(unrated_page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    unrated_rows[i] = build_row(unrated_list, unrated_titles[i]);
    lv_obj_set_width(lv_obj_get_child(unrated_rows[i], 0), ROW_WIDTH - ui_px(120));
    build_dot(unrated_rows[i]);
  }
  lv_obj_t *unrated_message = build_message(unrated_page, ui_fonts.body, COLOUR_TEXT_2,
    UNRATED_NOTE_Y);
  ui_set_wrapped_text(unrated_message, unrated_note);
  lv_obj_t *blocked_page = build_page(panel, LEVEL_BLOCKED_CHANNELS, "Blocked channels");
  blocked_tally = ui_text(blocked_page, ui_fonts.meta, COLOUR_TEXT_3, "");
  lv_obj_align(blocked_tally, LV_ALIGN_TOP_RIGHT, -ROW_INSET,
    ui_top_on_baseline(ui_fonts.meta, ui_fonts.title, heading_y()));
  lv_obj_t *lead = ui_text(blocked_page, ui_fonts.meta, COLOUR_TEXT_2, blocked_lead);
  lv_obj_set_pos(lead, ui_px(4), HEADED_ROWS_Y);
  blocked_list = build_rows(blocked_page, BLOCKED_ROWS_Y);
  const int height = whole_rows_height(CONTENT_HEIGHT - BLOCKED_ROWS_Y - ui_px(52)) + ui_px(8);
  lv_obj_set_size(blocked_list, ROW_WIDTH + ui_px(8), height);
  lv_obj_set_style_pad_ver(blocked_list, ui_px(4), 0);
  lv_obj_add_flag(blocked_list, LV_OBJ_FLAG_SCROLLABLE);
}

static void build_pin_times_pages(lv_obj_t *panel) {
  const struct ui_pin_times_pages times_pages = {
    build_page(panel, LEVEL_PIN_WHEN, "When the PIN is needed"),
    build_page(panel, LEVEL_PIN_HOURS, "Set hours"),
    build_page(panel, LEVEL_UNLOCK_DURATION, "Unlock duration"),
  };
  ui_pin_times_create(&times_pages);
}

static void build_mcp_pages(lv_obj_t *panel) {
  static const char *const headings_shown[UI_MCP_PAGES] = {
    "MCP server", "Keys", "Remove this key?", "Delete recordings", "HTTP API",
  };
  lv_obj_t *mcp_pages[UI_MCP_PAGES];
  for (int i = 0; i < UI_MCP_PAGES; i++) {
    mcp_pages[i] = build_page(panel, (enum level)(LEVEL_MCP_SERVER + i), headings_shown[i]);
  }
  ui_mcp_create(mcp_pages);
}

static int mcp_level(enum level shown) {
  return shown >= LEVEL_MCP_SERVER && shown <= LEVEL_HTTP_API;
}

static enum ui_mcp_page mcp_page(enum level shown) {
  return (enum ui_mcp_page)(shown - LEVEL_MCP_SERVER);
}

static int handle_mcp_key(enum ui_key key) {
  if (level == LEVEL_MCP_KEYS && key == UI_KEY_RED && ui_mcp_ask_to_remove(rows[level])) {
    open_level(LEVEL_MCP_REMOVE);
    return 1;
  }
  return handle_list_key(key, ui_mcp_rows(mcp_page(level)));
}

static void choose_mcp_row(int row) {
  const enum ui_mcp_next next = ui_mcp_choose(mcp_page(level), row);
  if (next == UI_MCP_OPEN_KEYS) enter(LEVEL_MCP_KEYS);
  if (next == UI_MCP_OPEN_DELETE) enter(LEVEL_MCP_DELETE);
  if (next == UI_MCP_CLOSE) close_page();
}

void ui_set_mcp(const struct ui_mcp *fresh) {
  ui_mcp_take(fresh);
  if (level == LEVEL_MCP_REMOVE && !ui_mcp_rows(UI_MCP_PAGE_KEYS)) open_level(LEVEL_MCP_KEYS);
  const int inside = level == LEVEL_MCP_KEYS || level == LEVEL_MCP_REMOVE ||
    level == LEVEL_MCP_DELETE;
  if (inside && !ui_mcp_on()) open_level(LEVEL_MCP_SERVER);
  refresh();
}

static void refresh_mcp(void) {
  if (!mcp_level(level)) return;
  const int count = ui_mcp_rows(mcp_page(level));
  if (rows[level] >= count) rows[level] = count ? count - 1 : 0;
  ui_mcp_refresh(mcp_page(level), focused ? rows[level] : -1);
}

static void add_mcp_hints(void) {
  if (level != LEVEL_MCP_KEYS || !ui_mcp_rows(UI_MCP_PAGE_KEYS)) return;
  ui_colour_hint(wayfinding_bar, COLOUR_RECORD, "Remove");
}

static void build_kids_pages(lv_obj_t *panel) {
  static const char *const headings_shown[UI_KIDS_PAGES] = {
    "Show Kids in the menu", "Channels", "Recordings", "Games", "Kids menu rating limit",
    "Lock the kids menu", "Buttons to leave Kids", "Bedtime", "Intro",
  };
  lv_obj_t *kids_pages[UI_KIDS_PAGES];
  for (int i = 0; i < UI_KIDS_PAGES; i++) {
    kids_pages[i] = build_page(panel, (enum level)(LEVEL_KIDS_SHOW + i), headings_shown[i]);
  }
  ui_kids_settings_create(kids_pages, rating_limit_titles);
}

static int kids_level(enum level shown) {
  return shown >= LEVEL_KIDS_SHOW && shown <= LEVEL_KIDS_INTRO;
}

static enum ui_kids_page kids_page(enum level shown) {
  return (enum ui_kids_page)(shown - LEVEL_KIDS_SHOW);
}

static int handle_kids_key(enum ui_key key) {
  const enum ui_kids_page page = kids_page(level);
  const int step = (key == UI_KEY_RIGHT) - (key == UI_KEY_LEFT);
  if (page == UI_KIDS_PAGE_BEDTIME && step && ui_kids_settings_step(rows[level], step)) return 1;
  return handle_list_key(key, ui_kids_settings_rows(page));
}

static void refresh_kids_pages(void) {
  if (!kids_level(level)) return;
  const int count = ui_kids_settings_rows(kids_page(level));
  if (rows[level] >= count) rows[level] = count ? count - 1 : 0;
  ui_kids_settings_refresh(kids_page(level), focused ? rows[level] : -1);
}

static void add_kids_hints(void) {
  const int picks = level == LEVEL_KIDS_CHANNELS || level == LEVEL_KIDS_RECORDINGS ||
    level == LEVEL_KIDS_GAMES;
  if (!picks || !ui_kids_settings_rows(kids_page(level))) return;
  ui_key_hint(wayfinding_bar, "OK", "Choose");
}

static int handle_pin_hours_key(enum ui_key key) {
  const int step = (key == UI_KEY_RIGHT) - (key == UI_KEY_LEFT);
  if (step) {
    ui_pin_hours_change(rows[LEVEL_PIN_HOURS], step);
    return 1;
  }
  return handle_list_key(key, UI_PIN_HOURS_ROWS);
}

static void refresh_pin_times(void) {
  const struct ui_pin_times_focus focus = {
    focused && level == LEVEL_PIN_WHEN ? rows[LEVEL_PIN_WHEN] : -1,
    focused && level == LEVEL_PIN_HOURS ? rows[LEVEL_PIN_HOURS] : -1,
    focused && level == LEVEL_UNLOCK_DURATION ? rows[LEVEL_UNLOCK_DURATION] : -1,
  };
  ui_pin_times_refresh(&focus);
}

static void add_pin_hours_hints(void) {
  if (level != LEVEL_PIN_HOURS) return;
  ui_key_hint(wayfinding_bar, "\xe2\x80\xb9 \xe2\x80\xba", "Change");
}

void ui_settings_save_pin_hours(const struct ui_pin_hours *hours) {
  if (handlers.set_pin_hours) handlers.set_pin_hours(hours);
}

void ui_settings_save_unlock_minutes(int minutes) {
  if (handlers.set_unlock_minutes) handlers.set_unlock_minutes(minutes);
}

int ui_settings_clock_24_hour(void) {
  return clock_24_hour;
}

static void choose_rating_limit(int row) {
  if (parental_value_protects(LEVEL_RATING_LIMIT, row) && !ui_settings_lock_on()) {
    ask_for_new_pin(LEVEL_RATING_LIMIT, row, "");
    return;
  }
  apply_parental(LEVEL_RATING_LIMIT, row, "");
  close_page();
}

static void choose_unrated(int row) {
  if (parental_value_protects(LEVEL_UNRATED, row) && !ui_settings_lock_on()) {
    ask_for_new_pin(LEVEL_UNRATED, row, "");
    return;
  }
  apply_parental(LEVEL_UNRATED, row, "");
  close_page();
}

static void toggle_blocked_channel(int row) {
  const char *uuid = ui_channel_uuid_at(row);
  if (!uuid[0]) return;
  const int blocking = !ui_channel_blocked_at(row);
  if (blocking && !ui_settings_lock_on()) {
    ask_for_new_pin(LEVEL_BLOCKED_CHANNELS, 1, uuid);
    return;
  }
  apply_parental(LEVEL_BLOCKED_CHANNELS, blocking, uuid);
}

static int parental_value_protects(enum level shown, int value) {
  if (shown == LEVEL_RATING_LIMIT) return value != UI_LIMIT_NONE;
  return value != 0;
}

static void ask_for_new_pin(enum level shown, int value, const char *uuid) {
  pending_parental_level = shown;
  pending_parental_value = value;
  snprintf(pending_parental_uuid, sizeof pending_parental_uuid, "%s", uuid);
  ui_pin_open(UI_PIN_CHOOSE, new_pin_chosen);
}

static void new_pin_chosen(int passed) {
  if (!passed) return;
  ui_settings_mark_unlocked();
  apply_parental(pending_parental_level, pending_parental_value, pending_parental_uuid);
  if (level == LEVEL_RATING_LIMIT || level == LEVEL_UNRATED) close_page();
  refresh();
}

static void apply_parental(enum level shown, int value, const char *uuid) {
  if (shown == LEVEL_RATING_LIMIT && handlers.set_rating_limit) {
    handlers.set_rating_limit(ui_rating_limit_checked(value));
  }
  if (shown == LEVEL_UNRATED && handlers.set_unrated_needs_pin) {
    handlers.set_unrated_needs_pin(value != 0);
  }
  if (shown == LEVEL_BLOCKED_CHANNELS && handlers.set_channel_blocked) {
    handlers.set_channel_blocked(uuid, value);
  }
}

void ui_settings_refresh_channels(void) {
  if (pages[LEVEL_HIDDEN_CHANNELS]) refresh();
}

void ui_settings_refresh_parental(void) {
  if (pages[LEVEL_PARENTAL]) refresh();
}

static void refresh_parental(void) {
  const struct ui_parental *parental = ui_parental_current();
  refresh_choice_dots(rating_limit_rows, UI_LIMIT_COUNT,
    ui_rating_limit_checked((int)parental->limit));
  style_rows(rating_limit_rows, UI_LIMIT_COUNT,
    level == LEVEL_RATING_LIMIT ? rows[LEVEL_RATING_LIMIT] : -1);
  refresh_choice_dots(unrated_rows, 2, parental->unrated_needs_pin ? 1 : 0);
  style_rows(unrated_rows, 2, level == LEVEL_UNRATED ? rows[LEVEL_UNRATED] : -1);
  if (parental->blocked_count) {
    lv_label_set_text_fmt(blocked_tally, "%d blocked", parental->blocked_count);
  } else {
    lv_label_set_text(blocked_tally, "None blocked");
  }
  refresh_pin_times();
  refresh_kids_pages();
  if (level == LEVEL_BLOCKED_CHANNELS) show_blocked_rows();
}

static void show_blocked_rows(void) {
  const int count = ui_channel_total();
  while ((int)lv_obj_get_child_count(blocked_list) < count) {
    lv_obj_t *row = build_row(blocked_list, "");
    lv_obj_set_width(lv_obj_get_child(row, 0), BLOCKED_NAME_WIDTH);
    lv_obj_t *mark = ui_glyph_create(row, BLOCKED_MARK_SIZE);
    lv_obj_align(mark, LV_ALIGN_RIGHT_MID, 0, 0);
  }
  if (rows[LEVEL_BLOCKED_CHANNELS] >= count) rows[LEVEL_BLOCKED_CHANNELS] = count ? count - 1 : 0;
  const int focus = rows[LEVEL_BLOCKED_CHANNELS];
  for (int i = 0; i < (int)lv_obj_get_child_count(blocked_list); i++) {
    lv_obj_t *row = lv_obj_get_child(blocked_list, i);
    if (i >= count) {
      lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_remove_flag(row, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text_fmt(lv_obj_get_child(row, 0), "%d   %s", ui_channel_number_at(i),
      ui_channel_label(i));
    style_row(row, focused && i == focus);
    lv_obj_t *mark = lv_obj_get_child(row, 2);
    ui_glyph_set(mark, ui_channel_blocked_at(i) ? UI_GLYPH_LOCK : UI_GLYPH_NONE, 0);
    const uint32_t colour = focused && i == focus ? COLOUR_ON_PRIMARY : COLOUR_TEXT_2;
    lv_obj_set_style_text_color(mark, lv_color_hex(colour), 0);
  }
  if (focus < count) scroll_to_row(blocked_list, lv_obj_get_child(blocked_list, focus));
}

static void add_blocked_hints(void) {
  if (level != LEVEL_BLOCKED_CHANNELS || !ui_channel_total()) return;
  ui_key_hint(wayfinding_bar, "OK", "Block or unblock");
}

static void add_settings_lock_hints(void) {
  if (level != LEVEL_SETTINGS_LOCK || !ui_settings_lock_on()) return;
  ui_colour_hint(wayfinding_bar, COLOUR_KEY_GREEN, "Change the PIN");
}

void ui_settings_refresh_lock(void) {
  if (pages[LEVEL_SETTINGS_LOCK]) refresh();
}

static void build_away_pages(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_AWAY, "Away from home");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    away_rows[i] = build_row(list, away_titles[i]);
    build_dot(away_rows[i]);
  }
  lv_obj_t *sign_in = build_page(panel, LEVEL_AWAY_SIGN_IN, "Sign in to Tailscale");
  ui_away_create(page, TV_NOTE_Y, sign_in, HEADED_ROWS_Y);
  lv_obj_t *sign_out = build_page(panel, LEVEL_AWAY_SIGN_OUT, "Sign out of Tailscale?");
  lv_obj_t *detail = build_message(sign_out, ui_fonts.body, COLOUR_TEXT_2,
    HEADING_HEIGHT + ui_px(8));
  ui_set_wrapped_text(detail, "Phones can no longer open Freetvbox away from home. "
    "To use it again, choose On and sign in.");
  lv_obj_t *rows_list = build_rows(sign_out, QUESTION_ROWS_Y);
  for (int i = 0; i < 2; i++) sign_out_rows[i] = build_row(rows_list, sign_out_titles[i]);
}

static int handle_away_key(enum ui_key key) {
  if (key == UI_KEY_YELLOW && away.state == UI_AWAY_ON) {
    open_level(LEVEL_AWAY_SIGN_OUT);
    return 1;
  }
  return handle_list_key(key, 2);
}

static void choose_away_row(int row) {
  if (!row) {
    away.state = UI_AWAY_OFF;
    if (handlers.set_away_from_home) handlers.set_away_from_home(0);
    close_page();
    return;
  }
  if (away.state == UI_AWAY_SIGN_IN) {
    open_level(LEVEL_AWAY_SIGN_IN);
    return;
  }
  if (away.state == UI_AWAY_OFF || away.state == UI_AWAY_SETUP_FAILED) {
    away.state = UI_AWAY_SETTING_UP;
    away.percent = 0;
  }
  if (handlers.set_away_from_home) handlers.set_away_from_home(1);
}

static void refresh_away(void) {
  refresh_choice_dots(away_rows, 2, away.state != UI_AWAY_OFF);
  style_rows(away_rows, 2, level == LEVEL_AWAY ? rows[LEVEL_AWAY] : -1);
  style_rows(sign_out_rows, 2, level == LEVEL_AWAY_SIGN_OUT ? rows[LEVEL_AWAY_SIGN_OUT] : -1);
  mark_destructive(sign_out_rows, LEVEL_AWAY_SIGN_OUT);
  ui_away_show(&away);
}

static void add_away_hints(void) {
  if (level != LEVEL_AWAY || away.state != UI_AWAY_ON) return;
  ui_colour_hint(wayfinding_bar, COLOUR_KEY_YELLOW, "Sign out of Tailscale");
}

static void build_app_login_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_APP_LOGIN, "Let other apps use recordings");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    app_login_rows[i] = build_row(list, app_login_titles[i]);
    build_dot(app_login_rows[i]);
  }
  ui_app_login_create(page, TV_NOTE_Y);
}

static void build_tuner_sharing_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_TUNER_SHARING, "Let Plex and Jellyfin use the tuners");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < SHARED_CHANNELS_ROW; i++) {
    tuner_sharing_rows[i] = build_row(list, on_off[i]);
    build_dot(tuner_sharing_rows[i]);
  }
  tuner_sharing_rows[SHARED_CHANNELS_ROW] =
    build_setting_below_choices(page, SHARED_CHANNELS_ROW, shared_channels_title);
  ui_tuner_sharing_create(page, TV_NOTE_Y, note_below_setting_y(SHARED_CHANNELS_ROW));
}

static void build_shared_channels_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SHARED_CHANNELS, shared_channels_title);
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < SHARED_CHANNEL_CHOICES; i++) {
    shared_channel_rows[i] = build_row(list, shared_channel_titles[i]);
    build_dot(shared_channel_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2,
    NOTE_BELOW_ROWS_Y(SHARED_CHANNEL_CHOICES));
  ui_set_wrapped_text(note, shared_channels_note);
}

static void refresh_tuner_sharing(void) {
  lv_obj_t *count_row = tuner_sharing_rows[SHARED_CHANNELS_ROW];
  lv_label_set_text(lv_obj_get_child(count_row, 1), shared_channel_titles[shared_channels - 1]);
  if (tuner_sharing) lv_obj_remove_flag(count_row, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(count_row, LV_OBJ_FLAG_HIDDEN);
  refresh_choice_dots(tuner_sharing_rows, SHARED_CHANNELS_ROW, tuner_sharing);
  style_rows(tuner_sharing_rows, TUNER_SHARING_ROWS,
    level == LEVEL_TUNER_SHARING ? rows[LEVEL_TUNER_SHARING] : -1);
  refresh_choice_dots(shared_channel_rows, SHARED_CHANNEL_CHOICES, shared_channels - 1);
  style_rows(shared_channel_rows, SHARED_CHANNEL_CHOICES,
    level == LEVEL_SHARED_CHANNELS ? rows[LEVEL_SHARED_CHANNELS] : -1);
  ui_tuner_sharing_show(&(struct ui_tuner_sharing){tuner_sharing, box_address, tuner_app_channel});
}

static int tuner_sharing_row_count(void) {
  return tuner_sharing ? TUNER_SHARING_ROWS : SHARED_CHANNELS_ROW;
}

static void choose_tuner_sharing_row(int row) {
  if (row == SHARED_CHANNELS_ROW) {
    enter(LEVEL_SHARED_CHANNELS);
    return;
  }
  tuner_sharing = row;
  if (choose_tuner_sharing) choose_tuner_sharing(tuner_sharing);
}

static void choose_shared_channels_row(int row) {
  shared_channels = row + 1;
  if (choose_shared_channels) choose_shared_channels(shared_channels);
  close_page();
}

static int handle_app_login_key(enum ui_key key) {
  if (key == UI_KEY_YELLOW && app_login_resettable()) {
    app_login.state = UI_APP_LOGIN_WORKING;
    if (handlers.reset_app_login) handlers.reset_app_login();
    refresh();
    return 1;
  }
  return handle_list_key(key, 2);
}

static void choose_app_login_row(int row) {
  const int on = app_login.state != UI_APP_LOGIN_OFF;
  if (row == on && app_login.state != UI_APP_LOGIN_FAILED) return;
  app_login.state = row ? UI_APP_LOGIN_WORKING : UI_APP_LOGIN_OFF;
  if (handlers.set_app_login) handlers.set_app_login(row);
}

static void refresh_app_login(void) {
  refresh_choice_dots(app_login_rows, 2, app_login.state != UI_APP_LOGIN_OFF);
  style_rows(app_login_rows, 2, level == LEVEL_APP_LOGIN ? rows[LEVEL_APP_LOGIN] : -1);
  ui_app_login_show(&app_login);
}

static void add_app_login_hints(void) {
  if (level != LEVEL_APP_LOGIN || !app_login_resettable()) return;
  ui_colour_hint(wayfinding_bar, COLOUR_KEY_YELLOW, "New password");
}

static int app_login_resettable(void) {
  return app_login.state == UI_APP_LOGIN_ON || app_login.state == UI_APP_LOGIN_CHANGED;
}

static void build_computer_pages(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_COMPUTERS, "Paired computers");
  lv_obj_t *intro = build_message(page, ui_fonts.body, COLOUR_TEXT_2, HEADING_HEIGHT + ui_px(8));
  ui_set_wrapped_text(intro, "Each computer has full control of the box over the home "
    "network, for installs and updates.");
  computer_list = build_rows(page, QUESTION_ROWS_Y);
  for (int i = 0; i < UI_COMPUTERS_LIMIT; i++) {
    computer_rows[i] = build_row_with_note(computer_list, "", "");
  }
  computers_empty = build_message(page, ui_fonts.body, COLOUR_TEXT_3, QUESTION_ROWS_Y);
  ui_set_wrapped_text(computers_empty, "No paired computers");
  lv_obj_t *remove = build_page(panel, LEVEL_COMPUTER_REMOVE, "Remove this computer?");
  computer_remove_detail = build_message(remove, ui_fonts.body, COLOUR_TEXT_2,
    HEADING_HEIGHT + ui_px(8));
  lv_obj_t *list = build_rows(remove, QUESTION_ROWS_Y);
  for (int i = 0; i < 2; i++) {
    computer_remove_rows[i] = build_row(list, computer_remove_titles[i]);
  }
}

static int handle_computers_key(enum ui_key key) {
  if (key == UI_KEY_RED && computer_count) {
    char text[UI_TEXT * 2];
    snprintf(text, sizeof text, "%s can no longer control the box. Pair it again with a "
      "code from the TV.", computers[focused_computer()].name);
    ui_set_wrapped_text(computer_remove_detail, text);
    open_level(LEVEL_COMPUTER_REMOVE);
    return 1;
  }
  return handle_list_key(key, computer_count);
}

static void choose_computer_remove_row(int row) {
  const int chosen = focused_computer();
  open_level(LEVEL_COMPUTERS);
  if (row != 1 || chosen >= computer_count) return;
  if (handlers.remove_computer) handlers.remove_computer(computers[chosen].id);
}

static void refresh_computers(void) {
  for (int i = 0; i < UI_COMPUTERS_LIMIT; i++) {
    lv_obj_t *row = computer_rows[i];
    if (i >= computer_count) {
      lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_remove_flag(row, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(lv_obj_get_child(row, 0), computers[i].name);
    lv_label_set_text(lv_obj_get_child(row, -1), computers[i].detail);
  }
  if (computer_count) lv_obj_add_flag(computers_empty, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_remove_flag(computers_empty, LV_OBJ_FLAG_HIDDEN);
  const int shown = level == LEVEL_COMPUTERS ? rows[LEVEL_COMPUTERS] : -1;
  style_rows(computer_rows, computer_count, shown);
  if (shown >= 0 && computer_count) {
    ui_scroll_row_into_view(computer_list, computer_rows[shown]);
  }
  style_rows(computer_remove_rows, 2,
    level == LEVEL_COMPUTER_REMOVE ? rows[LEVEL_COMPUTER_REMOVE] : -1);
  mark_destructive(computer_remove_rows, LEVEL_COMPUTER_REMOVE);
}

static void add_computer_hints(void) {
  if (level != LEVEL_COMPUTERS || !computer_count) return;
  ui_colour_hint(wayfinding_bar, COLOUR_RECORD, "Remove");
}

static int focused_computer(void) {
  return rows[LEVEL_COMPUTERS];
}

static void build_developer_confirm_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SSH_CONFIRM, "Remove all developer keys?");
  lv_obj_t *detail = build_message(page, ui_fonts.body, COLOUR_TEXT_2, HEADING_HEIGHT + ui_px(8));
  ui_set_wrapped_text(detail, "Computers using these keys can no longer sign in. "
    "The key Freetvbox was installed with keeps working.");
  lv_obj_t *list = build_rows(page, QUESTION_ROWS_Y);
  for (int i = 0; i < 2; i++) confirm_rows[i] = build_row(list, confirm_titles[i]);
}

static void build_subtitles_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SUBTITLES, "Subtitles and audio");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < SUBTITLES_ROW_COUNT; i++) {
    subtitles_rows[i] = i == SUBTITLES_ROW_DESCRIPTION
      ? build_row_with_note(list, subtitles_titles[i], description_note)
      : build_row(list, subtitles_titles[i]);
  }
  const struct ui_colour_key_text note = {page, ui_fonts.body, COLOUR_TEXT_2,
    "While you watch, press Text or", COLOUR_KEY_YELLOW, "to turn subtitles on or off."};
  lv_obj_set_pos(ui_colour_key_line(&note), ui_px(4), SUBTITLES_NOTE_Y);
}

static void toggle_subtitles_row(int row) {
  if (row == SUBTITLES_ROW_SUBTITLES) ui_subtitles_set_on(!ui_subtitles_on());
  else if (row == SUBTITLES_ROW_STYLE) enter(LEVEL_SUBTITLE_STYLE);
  else ui_subtitles_set_prefer_description(!ui_subtitles_prefer_description());
}

static void build_screensaver_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SCREENSAVER, "Screensaver");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < SCREENSAVER_ROW_COUNT; i++) {
    screensaver_rows[i] = build_row(list, screensaver_titles[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, SCREENSAVER_NOTE_Y);
  ui_set_wrapped_text(note, screensaver_note);
}

static void build_screensaver_start_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SCREENSAVER_START, "Start after");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < SCREENSAVER_CHOICE_COUNT; i++) {
    screensaver_start_rows[i] = build_row(list, screensaver_choice_titles[i]);
    build_dot(screensaver_start_rows[i]);
  }
}

static void build_corner_goals_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_CORNER_GOALS, "Corner goals");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < UI_CORNER_GOALS_COUNT; i++) {
    corner_goal_rows[i] = build_row(list, corner_goal_titles[i]);
    build_dot(corner_goal_rows[i]);
  }
  lv_obj_t *note = build_message(page, ui_fonts.body, COLOUR_TEXT_2, CORNER_GOALS_NOTE_Y);
  ui_set_wrapped_text(note, corner_goals_note);
}

static void choose_screensaver_row(int row) {
  if (row == SCREENSAVER_ROW_START) {
    enter(LEVEL_SCREENSAVER_START);
    return;
  }
  if (row == SCREENSAVER_ROW_GOALS) {
    enter(LEVEL_CORNER_GOALS);
    return;
  }
  if (row == SCREENSAVER_ROW_PREVIEW) {
    ui_screensaver_start();
    return;
  }
  const int enabled = !ui_screensaver_enabled();
  ui_set_screensaver(enabled, ui_screensaver_minutes());
  if (handlers.set_screensaver) handlers.set_screensaver(enabled);
}

static void choose_screensaver_minutes(int row) {
  const int minutes = screensaver_minute_choices[row];
  ui_set_screensaver(ui_screensaver_enabled(), minutes);
  if (handlers.set_screensaver_minutes) handlers.set_screensaver_minutes(minutes);
  close_page();
}

static void choose_corner_goals(int row) {
  ui_set_corner_goals((enum ui_corner_goals)row);
  if (handlers.set_corner_goals) handlers.set_corner_goals(row);
  close_page();
}

static int screensaver_choice_row(void) {
  for (int i = 0; i < SCREENSAVER_CHOICE_COUNT; i++) {
    if (screensaver_minute_choices[i] == ui_screensaver_minutes()) return i;
  }
  return -1;
}

static void refresh_screensaver(void) {
  char start_value[UI_TEXT];
  snprintf(start_value, sizeof start_value, "%d minutes", ui_screensaver_minutes());
  lv_label_set_text(lv_obj_get_child(screensaver_rows[SCREENSAVER_ROW_ON], 1),
    on_off[ui_screensaver_enabled()]);
  lv_label_set_text(lv_obj_get_child(screensaver_rows[SCREENSAVER_ROW_START], 1), start_value);
  lv_label_set_text(lv_obj_get_child(screensaver_rows[SCREENSAVER_ROW_GOALS], 1),
    corner_goal_titles[ui_screensaver_corner_goals()]);
  style_rows(screensaver_rows, SCREENSAVER_ROW_COUNT,
    level == LEVEL_SCREENSAVER ? rows[LEVEL_SCREENSAVER] : -1);
  refresh_choice_dots(screensaver_start_rows, SCREENSAVER_CHOICE_COUNT, screensaver_choice_row());
  style_rows(screensaver_start_rows, SCREENSAVER_CHOICE_COUNT,
    level == LEVEL_SCREENSAVER_START ? rows[LEVEL_SCREENSAVER_START] : -1);
  refresh_corner_goals();
}

static void refresh_corner_goals(void) {
  refresh_choice_dots(corner_goal_rows, UI_CORNER_GOALS_COUNT, ui_screensaver_corner_goals());
  style_rows(corner_goal_rows, UI_CORNER_GOALS_COUNT,
    level == LEVEL_CORNER_GOALS ? rows[LEVEL_CORNER_GOALS] : -1);
}

static void build_sleep_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SLEEP_TIMER, "Sleep timer");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < UI_SLEEP_CHOICE_COUNT; i++) {
    sleep_rows[i] = build_row(list, ui_sleep_choice_title(i));
    lv_obj_align(lv_obj_get_child(sleep_rows[i], 1), LV_ALIGN_RIGHT_MID, -CHOICE_DOT_CLEARANCE,
      ROW_TEXT_Y);
    build_dot(sleep_rows[i]);
  }
}

static void choose_sleep_minutes(int row) {
  ui_sleep_choose(ui_sleep_choice_minutes(row));
  close_page();
}

static void refresh_sleep(void) {
  for (int i = 0; i < UI_SLEEP_CHOICE_COUNT; i++) {
    const int counting = ui_sleep_minutes() && ui_sleep_choice_minutes(i) == ui_sleep_minutes();
    lv_label_set_text(lv_obj_get_child(sleep_rows[i], 1), counting ? ui_sleep_summary() : "");
  }
  refresh_choice_dots(sleep_rows, UI_SLEEP_CHOICE_COUNT, sleep_row());
  style_rows(sleep_rows, UI_SLEEP_CHOICE_COUNT,
    level == LEVEL_SLEEP_TIMER ? rows[LEVEL_SLEEP_TIMER] : -1);
}

static int sleep_row(void) {
  return ui_sleep_minutes() / UI_SLEEP_STEP_MINUTES;
}

void ui_settings_show_sleep_timer(void) {
  if (!sleep_rows[0]) return;
  refresh();
}

static void build_subtitle_style_page(lv_obj_t *panel) {
  lv_obj_t *page = build_page(panel, LEVEL_SUBTITLE_STYLE, "Subtitle style");
  lv_obj_t *list = build_rows(page, HEADED_ROWS_Y);
  for (int i = 0; i < STYLE_ROW_COUNT; i++) style_rows_list[i] = build_row(list, style_titles[i]);
  lv_obj_t *preview = ui_subtitles_preview_create(page, ROW_WIDTH);
  lv_obj_set_pos(preview, ui_px(4), STYLE_PREVIEW_Y);
}

static void cycle_style_row(int row) {
  struct ui_subtitle_style next = *ui_subtitles_style();
  if (row == STYLE_ROW_SIZE) next.size = (next.size + 1) % UI_SUBTITLE_SIZE_COUNT;
  if (row == STYLE_ROW_COLOUR) next.colour = (next.colour + 1) % UI_SUBTITLE_COLOUR_COUNT;
  if (row == STYLE_ROW_BACKGROUND) {
    next.background = next_background(next.background);
  }
  ui_subtitles_set_style(&next);
}

static int next_background(int background) {
  int position = 0;
  while (position < UI_SUBTITLE_BACKGROUND_COUNT && background_order[position] != background) {
    position++;
  }
  return background_order[(position + 1) % UI_SUBTITLE_BACKGROUND_COUNT];
}

static void refresh_subtitle_style(void) {
  const struct ui_subtitle_style *style = ui_subtitles_style();
  const char *const values[STYLE_ROW_COUNT] = {
    size_names[style->size], colour_names[style->colour], background_names[style->background],
  };
  for (int i = 0; i < STYLE_ROW_COUNT; i++) {
    lv_label_set_text(lv_obj_get_child(style_rows_list[i], 1), values[i]);
  }
  style_rows(style_rows_list, STYLE_ROW_COUNT,
    level == LEVEL_SUBTITLE_STYLE ? rows[LEVEL_SUBTITLE_STYLE] : -1);
}

static const char *style_summary(void) {
  const struct ui_subtitle_style *style = ui_subtitles_style();
  snprintf(style_summary_text, sizeof style_summary_text, "%s, %s, %s", size_names[style->size],
    style->colour == UI_SUBTITLE_YELLOW ? "yellow" : "white",
    background_summaries[style->background]);
  return style_summary_text;
}

static void refresh_subtitles(void) {
  const char *const values[SUBTITLES_ROW_COUNT] = {
    on_off[ui_subtitles_on()], style_summary(), on_off[ui_subtitles_prefer_description()],
  };
  for (int i = 0; i < SUBTITLES_ROW_COUNT; i++) {
    lv_label_set_text(lv_obj_get_child(subtitles_rows[i], 1), values[i]);
  }
  style_rows(subtitles_rows, SUBTITLES_ROW_COUNT,
    level == LEVEL_SUBTITLES ? rows[LEVEL_SUBTITLES] : -1);
}

static const char *subtitles_summary(void) {
  const int subtitles = ui_subtitles_on();
  const int description = ui_subtitles_prefer_description();
  if (subtitles && description) return "Subtitles, audio description";
  if (subtitles) return "Subtitles on";
  return description ? "Audio description" : "Off";
}

static int paged_row(enum ui_key key, int row, int count) {
  const int step = ui_page_step(key);
  lv_obj_t *list = paged_list();
  if (!step || !list) return row;
  const struct ui_scroll_rows rows = {.container = list, .count = count};
  return ui_scroll_page(&rows, row, step);
}

static lv_obj_t *paged_list(void) {
  const int group = group_of_level(level);
  if (group >= 0) return group_lists[group];
  if (level == LEVEL_WIFI) return wifi_list;
  if (level == LEVEL_BLOCKED_CHANNELS) return blocked_list;
  if (kids_level(level)) return ui_kids_settings_list(kids_page(level));
  if (level == LEVEL_HIDDEN_CHANNELS) return hidden_list;
  if (level == LEVEL_SCROLL_BAR_INSET) return scroll_bar_inset_list;
  if (level == LEVEL_REMOTE_BUTTONS) return ui_remote_buttons_list();
  if (level == LEVEL_BUTTON_PLACE) return ui_remote_button_places_list();
  if (level == LEVEL_BUTTON_CHANNEL) return ui_remote_button_channels_list();
  if (!on_favourite_page()) return NULL;
  const struct favourite_page *page = &favourite_pages[favourite_kind()];
  return focused_column == COLUMN_FAVOURITES ? page->favourite_column : page->channel_column;
}

static int handle_scroll_bar_inset_key(enum ui_key key) {
  const int handled = handle_list_key(key, UI_SCROLL_BAR_INSET_CHOICE_COUNT);
  const int previewing = level == LEVEL_SCROLL_BAR_INSET;
  const int row = rows[LEVEL_SCROLL_BAR_INSET];
  ui_scroll_thumb_set_inset(previewing ? scroll_bar_inset_choices[row] : scroll_bar_inset);
  return handled;
}

static void choose_scroll_bar_inset(int row) {
  scroll_bar_inset = scroll_bar_inset_choices[row];
  if (handlers.set_scroll_bar_inset) handlers.set_scroll_bar_inset(scroll_bar_inset);
  ui_set_scroll_bar_inset(scroll_bar_inset);
  close_page();
}

static int handle_list_key(enum ui_key key, int count) {
  int *row = &rows[level];
  if (key == UI_KEY_UP) *row = ui_step_row(*row, count, -1);
  if (key == UI_KEY_DOWN) *row = ui_step_row(*row, count, 1);
  if (paged_row_count() > rows_per_page() || count > rows_per_page()) {
    *row = paged_row(key, *row, count);
  }
  if (key == UI_KEY_OK && count > 0) activate();
  if (key == UI_KEY_RIGHT && count > 0 && row_opens_page()) activate();
  if (key == UI_KEY_BACK || key == UI_KEY_LEFT) return go_back();
  return 1;
}

static int row_opens_page(void) {
  const int row = rows[level];
  if (level == LEVEL_DISK_SPACE) {
    return group_row(group_of_level(level), row)->opens != LEVEL_KEEP_DELETED;
  }
  if (level == LEVEL_TOP || group_of_level(level) >= 0) return 1;
  if (level == LEVEL_IP_ADDRESS) return row % 2;
  if (level == LEVEL_SUBTITLES) return row == SUBTITLES_ROW_STYLE;
  if (level == LEVEL_MENU_TITLE) return row == MENU_TITLE_FADE_ROW;
  if (level == LEVEL_SCROLL_BARS) return row == SCROLL_BARS_ENDS_ROW;
  if (level == LEVEL_TUNER_SHARING) return row == SHARED_CHANNELS_ROW;
  if (level == LEVEL_REMOTE_BUTTONS) return 1;
  if (level == LEVEL_PIN_WHEN) return row == UI_PIN_WHEN_ROWS - 1;
  if (level == LEVEL_BUTTON_PLACE) return row == UI_BUTTON_CHANNEL;
  if (level != LEVEL_SCREENSAVER) return 0;
  return row == SCREENSAVER_ROW_START || row == SCREENSAVER_ROW_GOALS;
}

static int go_back(void) {
  if (level == LEVEL_TOP) return 0;
  if (level == LEVEL_PASSWORD || level == LEVEL_JOIN || level == LEVEL_MENU_TITLE_NAME) {
    ui_keyboard_wipe();
  }
  const int from_favourites = on_favourite_page();
  close_page();
  if (from_favourites) ui_return_from_favourites();
  return 1;
}

static void close_page(void) {
  open_level(parent_of(level));
}

static void enter(enum level next) {
  if (next == LEVEL_WIFI) rows[LEVEL_WIFI] = 0;
  if (next == LEVEL_PIN_HOURS) rows[LEVEL_PIN_HOURS] = 0;
  if (next == LEVEL_BUTTON_PLACE) rows[LEVEL_BUTTON_PLACE] = ui_remote_button_place_row();
  if (next == LEVEL_FAVOURITES || next == LEVEL_FAVOURITE_STATIONS) {
    focused_column = COLUMN_CHANNELS;
  }
  if (next == LEVEL_SSH_ACCESS) rows[LEVEL_SSH_ACCESS] = developer.enabled;
  if (next == LEVEL_MCP_SERVER || next == LEVEL_MCP_KEYS) {
    rows[next] = ui_mcp_first_row(mcp_page(next));
  }
  if (next == LEVEL_UPDATES) rows[LEVEL_UPDATES] = 0;
  if (next == LEVEL_BLUETOOTH) rows[LEVEL_BLUETOOTH] = 0;
  if (next == LEVEL_EXTRA_TIME) rows[LEVEL_EXTRA_TIME] = 0;
  if (next == LEVEL_SKIP_LENGTH) rows[LEVEL_SKIP_LENGTH] = 0;
  if (next == LEVEL_MENU_TITLE) rows[LEVEL_MENU_TITLE] = ui_menu_title();
  if (next == LEVEL_SCROLL_BARS) rows[LEVEL_SCROLL_BARS] = hide_scroll_bars;
  if (next == LEVEL_TUNER_SHARING) rows[LEVEL_TUNER_SHARING] = tuner_sharing;
  open_level(next);
  if (next == LEVEL_WIFI) start_scan();
}

static void open_level(enum level next) {
  stop_game_pad_search_on_leave(next);
  if (next != LEVEL_IP_ADDRESS_EDIT) ui_ip_address_leave_edit();
  stop_pairing_on_leave(next);
  const int left_address_edit = level == LEVEL_IP_ADDRESS_EDIT;
  level = next;
  ui_status_focus(level == LEVEL_STATUS);
  host_games(level);
  for (int i = 0; i < LEVEL_COUNT; i++) {
    if (!pages[i]) continue;
    if (i == (int)level) lv_obj_remove_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
  }
  if (level == LEVEL_IP_ADDRESS) {
    rows[LEVEL_IP_ADDRESS] = left_address_edit ? ui_ip_address_edited_row()
      : ui_ip_address_first_row();
  }
  if (level == LEVEL_CHANNELS) rows[LEVEL_CHANNELS] = channel_filter;
  if (level == LEVEL_RATING_LIMIT) rows[LEVEL_RATING_LIMIT] = ui_parental_current()->limit;
  if (level == LEVEL_KIDS_MENU) ui_kids_rules_changed();
  if (kids_level(level)) rows[level] = ui_kids_settings_first_row(kids_page(level));
  if (level == LEVEL_MCP_DELETE || level == LEVEL_MCP_REMOVE) {
    rows[level] = ui_mcp_first_row(mcp_page(level));
  }
  if (level == LEVEL_UNRATED) rows[LEVEL_UNRATED] = ui_parental_current()->unrated_needs_pin != 0;
  if (level == LEVEL_SHOWN_CHANNELS) rows[LEVEL_SHOWN_CHANNELS] = ui_favourites_only_for(0);
  if (level == LEVEL_SHOWN_STATIONS) rows[LEVEL_SHOWN_STATIONS] = ui_favourites_only_for(1);
  if (level == LEVEL_CLOCK) rows[LEVEL_CLOCK] = clock_24_hour;
  if (level == LEVEL_MENU_TITLE_FADE) rows[LEVEL_MENU_TITLE_FADE] = tv_row(ui_menu_title_fades());
  if (level == LEVEL_RESOLUTION) {
    rows[LEVEL_RESOLUTION] = resolution < UI_RESOLUTION_COUNT ? resolution : 0;
  }
  if (level == LEVEL_FOUR_THREE) rows[LEVEL_FOUR_THREE] = ui_four_three_row();
  if (level == LEVEL_PICTURE_RATE) rows[LEVEL_PICTURE_RATE] = ui_picture_rate_row();
  if (level == LEVEL_TV) rows[LEVEL_TV] = tv_row(tv_control);
  if (level == LEVEL_TV_REMOTE) rows[LEVEL_TV_REMOTE] = tv_row(tv_remote);
  if (level == LEVEL_FOLLOW_TV) rows[LEVEL_FOLLOW_TV] = tv_row(follow_tv);
  if (level == LEVEL_MAKE_ROOM) rows[LEVEL_MAKE_ROOM] = tv_row(make_room);
  if (level == LEVEL_AUTO_DELETE) rows[LEVEL_AUTO_DELETE] = tv_row(auto_delete_watched);
  if (level == LEVEL_STANDBY_AFTER) rows[LEVEL_STANDBY_AFTER] = standby_after_row();
  if (level == LEVEL_KEEP_EPISODES) rows[LEVEL_KEEP_EPISODES] = keep_row();
  if (level == LEVEL_LIVE_PAUSE) rows[LEVEL_LIVE_PAUSE] = ui_live_pause_row();
  if (level == LEVEL_WATCH_CHANNELS) {
    rows[LEVEL_WATCH_CHANNELS] = ui_recording_rules_defaults()->channels;
  }
  if (level == LEVEL_SHARING) rows[LEVEL_SHARING] = tv_row(recording_sharing);
  if (level == LEVEL_GAMES) rows[LEVEL_GAMES] = tv_row(games_menu);
  if (level == LEVEL_MENU_SOUNDS) rows[LEVEL_MENU_SOUNDS] = tv_row(menu_sounds);
  if (level == LEVEL_NETWORK_SYMBOL) rows[LEVEL_NETWORK_SYMBOL] = tv_row(network_symbol_always);
  if (level == LEVEL_PLAY_NEXT) rows[LEVEL_PLAY_NEXT] = tv_row(play_next_episode);
  if (level == LEVEL_RADIO_MOVE) rows[LEVEL_RADIO_MOVE] = radio_timing.move;
  if (level == LEVEL_RADIO_DIM) rows[LEVEL_RADIO_DIM] = radio_timing.dim;
  if (level == LEVEL_RADIO_BLACK) rows[LEVEL_RADIO_BLACK] = radio_timing.black;
  if (level == LEVEL_RADIO_MENU) rows[LEVEL_RADIO_MENU] = tv_row(radio_menu);
  if (level == LEVEL_SURROUND_SOUND) rows[LEVEL_SURROUND_SOUND] = surround_sound;
  if (level == LEVEL_SCROLL_BAR_INSET) rows[LEVEL_SCROLL_BAR_INSET] = scroll_bar_inset_row();
  if (level == LEVEL_GAME_PICTURE_SIZE) rows[LEVEL_GAME_PICTURE_SIZE] = game_fill;
  if (level == LEVEL_GAME_BACKDROP) rows[LEVEL_GAME_BACKDROP] = tv_row(game_backdrop);
  if (level == LEVEL_GAMES_FREE_PLAY) rows[LEVEL_GAMES_FREE_PLAY] = tv_row(games_free_play);
  if (level == LEVEL_VOICE) rows[LEVEL_VOICE] = tv_row(voice.enabled);
  if (level == LEVEL_SSH_CONFIRM) rows[LEVEL_SSH_CONFIRM] = 0;
  if (level == LEVEL_SETTINGS_LOCK) rows[LEVEL_SETTINGS_LOCK] = tv_row(ui_settings_lock_on());
  if (level == LEVEL_AWAY) rows[LEVEL_AWAY] = away.state != UI_AWAY_OFF;
  if (level == LEVEL_APP_LOGIN) rows[LEVEL_APP_LOGIN] = app_login.state != UI_APP_LOGIN_OFF;
  if (level == LEVEL_SHARED_CHANNELS) rows[LEVEL_SHARED_CHANNELS] = shared_channels - 1;
  if (level == LEVEL_COMPUTER_REMOVE) rows[LEVEL_COMPUTER_REMOVE] = 0;
  if (level == LEVEL_BUTTON_REMOVE) rows[LEVEL_BUTTON_REMOVE] = 0;
  if (level == LEVEL_AWAY_SIGN_OUT) rows[LEVEL_AWAY_SIGN_OUT] = 0;
  if (level == LEVEL_RESTART) rows[LEVEL_RESTART] = 0;
  if (level == LEVEL_RESET) ui_reset_open();
  if (level == LEVEL_BLUETOOTH_FORGET) rows[LEVEL_BLUETOOTH_FORGET] = 0;
  if (level == LEVEL_GAME_PAD_FORGET) rows[LEVEL_GAME_PAD_FORGET] = 0;
  if (level == LEVEL_DELETE_GAME) rows[LEVEL_DELETE_GAME] = 0;
  if (level == LEVEL_START_OVER) rows[LEVEL_START_OVER] = 0;
  if (level == LEVEL_SLEEP_TIMER) rows[LEVEL_SLEEP_TIMER] = sleep_row();
  if (level == LEVEL_PIN_WHEN) rows[LEVEL_PIN_WHEN] = ui_pin_when_row();
  if (level == LEVEL_UNLOCK_DURATION) rows[LEVEL_UNLOCK_DURATION] = ui_unlock_duration_row();
  if (level == LEVEL_BUTTON_CHANNEL) rows[LEVEL_BUTTON_CHANNEL] = ui_remote_button_channel_row();
  if (level == LEVEL_SCREENSAVER_START) {
    const int chosen = screensaver_choice_row();
    rows[LEVEL_SCREENSAVER_START] = chosen >= 0 ? chosen : 0;
  }
  if (level == LEVEL_CORNER_GOALS) rows[LEVEL_CORNER_GOALS] = ui_screensaver_corner_goals();
}

static enum level parent_of(enum level shown) {
  if (shown == LEVEL_PASSWORD || shown == LEVEL_JOIN) return LEVEL_WIFI;
  if (shown == LEVEL_IP_ADDRESS_EDIT) return LEVEL_IP_ADDRESS;
  if (shown == LEVEL_WEAK_CHANNELS) return LEVEL_CHANNEL_SCAN;
  if (shown == LEVEL_BUTTON_PLACE || shown == LEVEL_BUTTON_REMOVE) return LEVEL_REMOTE_BUTTONS;
  if (shown == LEVEL_PIN_HOURS) return LEVEL_PIN_WHEN;
  if (shown == LEVEL_BUTTON_CHANNEL) return LEVEL_BUTTON_PLACE;
  if (shown == LEVEL_SSH_CONFIRM) return LEVEL_SSH_ACCESS;
  if (shown == LEVEL_MCP_KEYS || shown == LEVEL_MCP_DELETE) return LEVEL_MCP_SERVER;
  if (shown == LEVEL_MCP_REMOVE) return LEVEL_MCP_KEYS;
  if (shown == LEVEL_COMPUTER_REMOVE) return LEVEL_COMPUTERS;
  if (shown == LEVEL_AWAY_SIGN_IN || shown == LEVEL_AWAY_SIGN_OUT) return LEVEL_AWAY;
  if (shown == LEVEL_MENU_TITLE_NAME || shown == LEVEL_MENU_TITLE_FADE) return LEVEL_MENU_TITLE;
  if (shown == LEVEL_SCROLL_BAR_INSET) return LEVEL_SCROLL_BARS;
  if (shown == LEVEL_SHARED_CHANNELS) return LEVEL_TUNER_SHARING;
  if (shown == LEVEL_SUBTITLE_STYLE) return LEVEL_SUBTITLES;
  if (shown == LEVEL_SCREENSAVER_START || shown == LEVEL_CORNER_GOALS) return LEVEL_SCREENSAVER;
  if (shown == LEVEL_DELETE_GAME || shown == LEVEL_START_OVER) return LEVEL_YOUR_GAMES;
  if (shown == LEVEL_BLUETOOTH_PAIR || shown == LEVEL_BLUETOOTH_FORGET) return LEVEL_BLUETOOTH;
  if (shown == LEVEL_GAME_PAD_PAIR || shown == LEVEL_GAME_PAD_FORGET) return LEVEL_GAME_PAD;
  for (int group = 0; group < GROUP_COUNT; group++) {
    for (const struct setting_row *row = groups[group].rows; row->title; row++) {
      if (row->opens == shown) return groups[group].level;
    }
  }
  return LEVEL_TOP;
}

static int group_of_level(enum level shown) {
  for (int group = 0; group < GROUP_COUNT; group++) {
    if (groups[group].level == shown && group_row_count(group)) return group;
  }
  return -1;
}

static const struct setting_row *group_row(int group, int row) {
  const struct setting_row *at = groups[group].rows;
  for (; at->title; at++) {
    if (!row_hidden(at->opens) && row-- == 0) return at;
  }
  return at;
}

static int row_hidden(enum level opens) {
  return opens == LEVEL_VOICE && !voice_remote_paired();
}

static lv_obj_t *group_row_object(int group, int row) {
  return group_rows[group][group_row(group, row) - groups[group].rows];
}

static int group_row_count(int group) {
  int count = 0;
  while (count < GROUP_ROW_LIMIT - 1 && group_row(group, count)->title) count++;
  return count;
}

static int root_rows(void) {
  return ui_kids_available() ? ROOT_GROUP_COUNT : ROOT_GROUP_COUNT - 1;
}

static int group_row_opening(int group, enum level opens) {
  for (int row = 0; row < group_row_count(group); row++) {
    if (group_row(group, row)->opens == opens) return row;
  }
  return 0;
}

static enum level level_of_place(enum ui_place place) {
  static const enum level levels[UI_PLACE_COUNT] = {
    [UI_PLACE_NETWORK] = LEVEL_NETWORK, [UI_PLACE_WIFI] = LEVEL_WIFI,
    [UI_PLACE_POWER_AND_REMOTE] = LEVEL_POWER_AND_REMOTE, [UI_PLACE_POWER] = LEVEL_POWER,
    [UI_PLACE_TV_POWER] = LEVEL_TV, [UI_PLACE_STANDBY_WITH_TV] = LEVEL_FOLLOW_TV,
    [UI_PLACE_STANDBY_AFTER] = LEVEL_STANDBY_AFTER,
    [UI_PLACE_REMOTE_SETUP] = LEVEL_REMOTE, [UI_PLACE_TV_REMOTE] = LEVEL_TV_REMOTE,
    [UI_PLACE_BLUETOOTH] = LEVEL_BLUETOOTH, [UI_PLACE_VOICE_SEARCH] = LEVEL_VOICE,
    [UI_PLACE_CHANNELS] = LEVEL_CHANNELS_GROUP,
    [UI_PLACE_PICTURE_AND_SOUND] = LEVEL_PICTURE_AND_SOUND,
    [UI_PLACE_LOGOS] = LEVEL_ONLINE, [UI_PLACE_SUBTITLES] = LEVEL_SUBTITLES,
    [UI_PLACE_SUBTITLE_STYLE] = LEVEL_SUBTITLE_STYLE, [UI_PLACE_SYSTEM] = LEVEL_SYSTEM,
    [UI_PLACE_ABOUT] = LEVEL_ABOUT, [UI_PLACE_UPDATES] = LEVEL_UPDATES,
    [UI_PLACE_CLOCK] = LEVEL_CLOCK, [UI_PLACE_RESOLUTION] = LEVEL_RESOLUTION,
    [UI_PLACE_DEVELOPER] = LEVEL_DEVELOPER, [UI_PLACE_WEB_APP] = LEVEL_WEB_APP,
    [UI_PLACE_FAVOURITES] = LEVEL_FAVOURITES, [UI_PLACE_SHOWN_CHANNELS] = LEVEL_SHOWN_CHANNELS,
    [UI_PLACE_FAVOURITE_STATIONS] = LEVEL_FAVOURITE_STATIONS,
    [UI_PLACE_SHOWN_STATIONS] = LEVEL_SHOWN_STATIONS,
    [UI_PLACE_HD_AND_SD] = LEVEL_CHANNELS, [UI_PLACE_SHARING] = LEVEL_SHARING,
    [UI_PLACE_SCREENSAVER] = LEVEL_SCREENSAVER,
    [UI_PLACE_SCREENSAVER_START] = LEVEL_SCREENSAVER_START,
    [UI_PLACE_SCREENSAVER_PREVIEW] = LEVEL_SCREENSAVER, [UI_PLACE_SLEEP_TIMER] = LEVEL_SLEEP_TIMER,
    [UI_PLACE_GAMES_MENU] = LEVEL_GAMES, [UI_PLACE_STATUS] = LEVEL_STATUS,
    [UI_PLACE_SIGNAL] = LEVEL_STATUS, [UI_PLACE_DISK_SPACE] = LEVEL_STATUS,
    [UI_PLACE_DISK_HEALTH] = LEVEL_STATUS, [UI_PLACE_TEMPERATURE] = LEVEL_STATUS,
    [UI_PLACE_GUIDE_STATUS] = LEVEL_STATUS, [UI_PLACE_TV_STATUS] = LEVEL_STATUS,
    [UI_PLACE_BOX] = LEVEL_STATUS, [UI_PLACE_NETWORK_STATUS] = LEVEL_STATUS,
    [UI_PLACE_RECORDING_SETTINGS] = LEVEL_RECORDINGS_GROUP, [UI_PLACE_AD_BREAKS] = LEVEL_AD_BREAKS,
    [UI_PLACE_EXTRA_TIME] = LEVEL_EXTRA_TIME, [UI_PLACE_KEEP_EPISODES] = LEVEL_KEEP_EPISODES,
    [UI_PLACE_GAMES_SETTINGS] = LEVEL_GAMES_SETTINGS, [UI_PLACE_PLAY_GAME] = LEVEL_PLAY_GAME,
    [UI_PLACE_YOUR_GAMES] = LEVEL_YOUR_GAMES, [UI_PLACE_ADD_GAMES] = LEVEL_ADD_GAMES,
    [UI_PLACE_MENU_SOUNDS] = LEVEL_MENU_SOUNDS, [UI_PLACE_WATCH_CHANNELS] = LEVEL_WATCH_CHANNELS,
    [UI_PLACE_RESTART] = LEVEL_RESTART_GROUP, [UI_PLACE_UPDATE_GUIDE] = LEVEL_GUIDE,
    [UI_PLACE_GAME_PICTURE_SIZE] = LEVEL_GAME_PICTURE_SIZE,
    [UI_PLACE_GAME_BACKDROP] = LEVEL_GAME_BACKDROP,
    [UI_PLACE_CORNER_GOALS] = LEVEL_CORNER_GOALS,
    [UI_PLACE_MENU_TITLE] = LEVEL_MENU_TITLE, [UI_PLACE_MENU_TITLE_FADE] = LEVEL_MENU_TITLE_FADE,
    [UI_PLACE_SURROUND_SOUND] = LEVEL_SURROUND_SOUND,
    [UI_PLACE_RADIO_SCREEN] = LEVEL_RADIO_SCREEN, [UI_PLACE_GAME_PAD] = LEVEL_GAME_PAD,
    [UI_PLACE_GAMES_FREE_PLAY] = LEVEL_GAMES_FREE_PLAY,
    [UI_PLACE_REMOTE_BUTTONS] = LEVEL_REMOTE_BUTTONS,
    [UI_PLACE_RADIO_SETTINGS] = LEVEL_RADIO_GROUP, [UI_PLACE_PICTURE] = LEVEL_PICTURE,
    [UI_PLACE_SOUND] = LEVEL_SOUND, [UI_PLACE_RECORDING_SPACE] = LEVEL_DISK_SPACE,
    [UI_PLACE_PLAYBACK] = LEVEL_PLAYBACK, [UI_PLACE_SKIP_LENGTH] = LEVEL_SKIP_LENGTH,
    [UI_PLACE_LIVE_PAUSE] = LEVEL_LIVE_PAUSE, [UI_PLACE_SSH_ACCESS] = LEVEL_SSH_ACCESS,
    [UI_PLACE_MCP_SERVER] = LEVEL_MCP_SERVER, [UI_PLACE_HTTP_API] = LEVEL_HTTP_API,
    [UI_PLACE_KIDS_SETTINGS] = LEVEL_KIDS_MENU,
    [UI_PLACE_NETWORK_SYMBOL] = LEVEL_NETWORK_SYMBOL,
    [UI_PLACE_IP_ADDRESS] = LEVEL_IP_ADDRESS,
  };
  return place > UI_PLACE_NONE && place < UI_PLACE_COUNT ? levels[place] : LEVEL_TOP;
}

static enum ui_place place_of_level(enum level shown) {
  for (enum ui_place place = UI_PLACE_NONE + 1; place < UI_PLACE_COUNT; place++) {
    if (level_of_place(place) == shown) return place;
  }
  return UI_PLACE_NONE;
}

static void open_group(int row) {
  if (ui_settings_pin_asked(place_of_level(groups[row].level))) return;
  open_level(groups[row].level);
}

static void open_group_row(enum level child) {
  if (child == LEVEL_KEEP_DELETED) {
    toggle_keep_deleted();
    return;
  }
  if (ui_settings_pin_asked(place_of_level(child))) return;
  enter(child);
}

static int level_needs_pin(enum level shown) {
  return shown != LEVEL_TOP && shown != LEVEL_GAMES_SETTINGS && shown != LEVEL_PLAY_GAME;
}

static int row_opening(enum level parent, enum level child) {
  if (parent == LEVEL_TOP) {
    for (int group = 0; group < ROOT_GROUP_COUNT; group++) {
      if (groups[group].level == child) return group;
    }
    return 0;
  }
  if (parent == LEVEL_SUBTITLES) return SUBTITLES_ROW_STYLE;
  if (parent == LEVEL_MENU_TITLE) return MENU_TITLE_FADE_ROW;
  if (parent == LEVEL_SCROLL_BARS) return SCROLL_BARS_ENDS_ROW;
  if (parent == LEVEL_TUNER_SHARING) return SHARED_CHANNELS_ROW;
  if (parent == LEVEL_SCREENSAVER) {
    return child == LEVEL_CORNER_GOALS ? SCREENSAVER_ROW_GOALS : SCREENSAVER_ROW_START;
  }
  const int group = group_of_level(parent);
  return group >= 0 ? group_row_opening(group, child) : 0;
}

static void activate(void) {
  const int row = rows[level];
  const int group = group_of_level(level);
  if (level == LEVEL_TOP) open_group(row);
  else if (group >= 0 && !row_unready(group_row(group, row)->opens)) {
    open_group_row(group_row(group, row)->opens);
  }
  else if (level == LEVEL_MENU_TITLE) choose_menu_title(row);
  else if (level == LEVEL_MENU_TITLE_FADE) choose_menu_title_fade(row);
  else if (level == LEVEL_ONLINE) toggle_online_row(row);
  else if (level == LEVEL_AD_BREAKS) toggle_ad_break_row(row);
  else if (level == LEVEL_EXTRA_TIME) cycle_extra_time_row(row);
  else if (level == LEVEL_KEEP_EPISODES) choose_keep(row);
  else if (level == LEVEL_SKIP_LENGTH) ui_skip_length_step(row);
  else if (level == LEVEL_LIVE_PAUSE) {
    ui_live_pause_choose(row);
    close_page();
  }
  else if (level == LEVEL_WATCH_CHANNELS) choose_watch_channels(row);
  else if (level == LEVEL_SURROUND_SOUND) choose_surround_sound(row);
  else if (level == LEVEL_REMOTE_BUTTONS) {
    ui_remote_button_open(row);
    enter(LEVEL_BUTTON_PLACE);
  }
  else if (level == LEVEL_BUTTON_PLACE) choose_button_place(row);
  else if (level == LEVEL_BUTTON_REMOVE) choose_button_remove_row(row);
  else if (level == LEVEL_BUTTON_CHANNEL) {
    ui_remote_button_choose_channel(row);
    open_level(LEVEL_REMOTE_BUTTONS);
  }
  else if (level == LEVEL_SUBTITLES) toggle_subtitles_row(row);
  else if (level == LEVEL_UPDATES) choose_update_row(row);
  else if (level == LEVEL_RESTART) {
    const int restarts = row == 1 && !restart_block();
    close_page();
    if (restarts) ui_status_restart();
  }
  else if (level == LEVEL_GUIDE) {
    if (!guide_updating()) ui_status_update_guide();
  }
  else if (level == LEVEL_CHANNEL_SCAN) {
    if (!channel_scan_running()) ask_to_scan();
  }
  else if (level == LEVEL_SUBTITLE_STYLE) cycle_style_row(row);
  else if (level == LEVEL_SCREENSAVER) choose_screensaver_row(row);
  else if (level == LEVEL_SCREENSAVER_START) choose_screensaver_minutes(row);
  else if (level == LEVEL_SCROLL_BAR_INSET) choose_scroll_bar_inset(row);
  else if (level == LEVEL_CORNER_GOALS) choose_corner_goals(row);
  else if (level == LEVEL_SLEEP_TIMER) choose_sleep_minutes(row);
  else if (level == LEVEL_SSH_ACCESS) choose_developer_row(row);
  else if (level == LEVEL_SETTINGS_LOCK) choose_settings_lock(row);
  else if (level == LEVEL_RATING_LIMIT) choose_rating_limit(row);
  else if (level == LEVEL_UNRATED) choose_unrated(row);
  else if (mcp_level(level)) choose_mcp_row(row);
  else if (kids_level(level)) {
    if (ui_kids_settings_choose(kids_page(level), row)) close_page();
  }
  else if (level == LEVEL_PIN_WHEN) {
    if (ui_pin_when_choose(row)) enter(LEVEL_PIN_HOURS);
    else close_page();
  }
  else if (level == LEVEL_UNLOCK_DURATION) {
    ui_unlock_duration_choose(row);
    close_page();
  }
  else if (level == LEVEL_BLOCKED_CHANNELS) toggle_blocked_channel(row);
  else if (level == LEVEL_HIDDEN_CHANNELS) toggle_hidden_channel(row);
  else if (level == LEVEL_AWAY) choose_away_row(row);
  else if (level == LEVEL_APP_LOGIN) choose_app_login_row(row);
  else if (level == LEVEL_TUNER_SHARING) choose_tuner_sharing_row(row);
  else if (level == LEVEL_SHARED_CHANNELS) choose_shared_channels_row(row);
  else if (level == LEVEL_COMPUTER_REMOVE) choose_computer_remove_row(row);
  else if (level == LEVEL_BLUETOOTH) choose_bluetooth_row(row);
  else if (level == LEVEL_DELETE_GAME) {
    open_level(LEVEL_YOUR_GAMES);
    if (row == 1) ui_games_delete_file(&game_to_delete);
  }
  else if (level == LEVEL_START_OVER) {
    open_level(LEVEL_YOUR_GAMES);
    if (row == 1) ui_games_clear_progress(&game_to_clear);
  }
  else if (level == LEVEL_BLUETOOTH_FORGET) {
    forget_paired_remote(row);
  }
  else if (level == LEVEL_GAME_PAD_FORGET) forget_game_pad(row);
  else if (level == LEVEL_SSH_CONFIRM) {
    open_level(LEVEL_SSH_ACCESS);
    if (row == 1 && handlers.remove_developer_keys) handlers.remove_developer_keys();
  }
  else if (level == LEVEL_AWAY_SIGN_OUT) {
    if (row == 1) away.state = UI_AWAY_OFF;
    open_level(LEVEL_AWAY);
    if (row == 1 && handlers.sign_out_of_tailscale) handlers.sign_out_of_tailscale();
  }
  else if (level == LEVEL_WIFI) choose_network(row);
  else if (level == LEVEL_IP_ADDRESS) {
    if (ui_ip_address_choose(row)) open_level(LEVEL_IP_ADDRESS_EDIT);
  }
  else if (on_favourite_page()) toggle_kind_favourite(row);
  else if (level == LEVEL_SHOWN_CHANNELS || level == LEVEL_SHOWN_STATIONS) {
    ui_choose_favourites_only(level == LEVEL_SHOWN_STATIONS, row);
    close_page();
  }
  else if (level == LEVEL_CHANNELS) {
    ui_set_channel_filter((enum ui_channel_filter)row);
    if (handlers.set_channel_filter) handlers.set_channel_filter(channel_filter);
    close_page();
  } else if (level == LEVEL_CLOCK) {
    clock_24_hour = row;
    if (handlers.set_clock_24_hour) handlers.set_clock_24_hour(clock_24_hour);
    close_page();
  } else if (level == LEVEL_RESOLUTION) {
    if (row != (int)resolution && handlers.set_resolution) {
      handlers.set_resolution((enum ui_resolution)row);
    }
  } else if (level == LEVEL_FOUR_THREE) {
    ui_four_three_choose(row);
    close_page();
  } else if (level == LEVEL_PICTURE_RATE) {
    ui_picture_rate_choose(row);
  } else if (level == LEVEL_TV) {
    tv_control = tv_row(row);
    if (handlers.set_tv_control) handlers.set_tv_control(tv_control);
    close_page();
  } else if (level == LEVEL_VOICE) {
    voice.enabled = tv_row(row);
    if (handlers.set_voice_search) handlers.set_voice_search(voice.enabled);
    close_page();
  } else if (level == LEVEL_SHARING) {
    recording_sharing = tv_row(row);
    if (handlers.set_recording_sharing) handlers.set_recording_sharing(recording_sharing);
    close_page();
  } else if (level == LEVEL_FOLLOW_TV) {
    follow_tv = tv_row(row);
    if (handlers.set_follow_tv) handlers.set_follow_tv(follow_tv);
    close_page();
  } else if (level == LEVEL_MAKE_ROOM) {
    make_room = tv_row(row);
    if (handlers.set_make_room) handlers.set_make_room(make_room);
    close_page();
  } else if (level == LEVEL_AUTO_DELETE) {
    auto_delete_watched = tv_row(row);
    if (handlers.set_auto_delete_watched) handlers.set_auto_delete_watched(auto_delete_watched);
    close_page();
  } else if (level == LEVEL_STANDBY_AFTER) {
    standby_after = standby_after_choices[row];
    if (handlers.set_standby_after) handlers.set_standby_after(standby_after);
    close_page();
  } else if (level == LEVEL_TV_REMOTE) {
    tv_remote = tv_row(row);
    if (handlers.set_tv_remote) handlers.set_tv_remote(tv_remote);
    close_page();
  } else if (level == LEVEL_SCROLL_BARS && row == SCROLL_BARS_ENDS_ROW) {
    enter(LEVEL_SCROLL_BAR_INSET);
  } else if (level == LEVEL_SCROLL_BARS) {
    hide_scroll_bars = row;
    if (handlers.set_hide_scroll_bars) handlers.set_hide_scroll_bars(hide_scroll_bars);
    ui_set_hide_scroll_bars(hide_scroll_bars);
    close_page();
  } else if (level == LEVEL_RADIO_MOVE) {
    if (handlers.set_radio_move) handlers.set_radio_move(row);
    ui_set_radio_move(row);
    close_page();
  } else if (level == LEVEL_RADIO_DIM) {
    if (handlers.set_radio_dim) handlers.set_radio_dim(row);
    ui_set_radio_dim(row);
    close_page();
  } else if (level == LEVEL_RADIO_BLACK) {
    if (handlers.set_radio_black) handlers.set_radio_black(row);
    ui_set_radio_black(row);
    close_page();
  } else if (level == LEVEL_RADIO_MENU) {
    if (handlers.set_radio_menu) handlers.set_radio_menu(tv_row(row));
    ui_set_radio_menu(tv_row(row));
    close_page();
  } else if (level == LEVEL_MENU_SOUNDS) {
    menu_sounds = tv_row(row);
    if (handlers.set_menu_sounds) handlers.set_menu_sounds(menu_sounds);
    ui_set_menu_sounds(menu_sounds);
    close_page();
  } else if (level == LEVEL_NETWORK_SYMBOL) {
    ui_set_network_symbol_always(tv_row(row));
    if (handlers.set_network_symbol_always) {
      handlers.set_network_symbol_always(network_symbol_always);
    }
    close_page();
  } else if (level == LEVEL_PLAY_NEXT) {
    play_next_episode = tv_row(row);
    if (handlers.set_play_next_episode) handlers.set_play_next_episode(play_next_episode);
    ui_set_play_next_episode(play_next_episode);
    close_page();
  } else if (level == LEVEL_GAME_PICTURE_SIZE) {
    game_fill = row;
    if (handlers.set_game_fill) handlers.set_game_fill(game_fill);
    close_page();
  } else if (level == LEVEL_GAME_BACKDROP) {
    game_backdrop = tv_row(row);
    if (handlers.set_game_backdrop) handlers.set_game_backdrop(game_backdrop);
    close_page();
  } else if (level == LEVEL_GAMES_FREE_PLAY) {
    ui_set_games_free_play(tv_row(row));
    if (handlers.set_games_free_play) handlers.set_games_free_play(games_free_play);
    close_page();
  } else if (level == LEVEL_GAMES) {
    games_menu = tv_row(row);
    if (handlers.set_games_menu) handlers.set_games_menu(games_menu);
    ui_set_games_menu(games_menu);
    close_page();
  } else if (level == LEVEL_REMOTE) {
    close_page();
    if (handlers.set_up_remote) handlers.set_up_remote();
  }
}

static void choose_update_row(int row) {
  const enum update_row chosen = update_row_at(row);
  if (chosen == UPDATE_ROW_AUTOMATIC) {
    updates.automatic = !updates.automatic;
    if (handlers.set_auto_update) handlers.set_auto_update(updates.automatic);
  }
  else if (chosen == UPDATE_ROW_CHECK && handlers.check_updates) handlers.check_updates();
  else if (chosen == UPDATE_ROW_INSTALL && handlers.install_update) handlers.install_update();
  else if (chosen == UPDATE_ROW_GO_BACK) ui_update_confirm_go_back(updates.previous);
}

static void toggle_ad_break_row(int row) {
  ad_break_values[row] = !ad_break_values[row];
  if (row == AD_BREAK_ROW_DETECTION && handlers.set_ad_break_detection) {
    handlers.set_ad_break_detection(ad_break_values[row]);
  }
  if (row == AD_BREAK_ROW_SKIP && handlers.set_skip_ad_breaks) {
    handlers.set_skip_ad_breaks(ad_break_values[row]);
  }
}

static void toggle_online_row(int row) {
  online_values[row] = !online_values[row];
  if (row == ONLINE_LOGOS && handlers.set_channel_logos) {
    handlers.set_channel_logos(online_values[row]);
  }
  if (row == ONLINE_PICTURES) ui_guide_sheet_set_pictures_enabled(online_values[row]);
  if (row == ONLINE_PICTURES) ui_live_info_set_pictures_enabled(online_values[row]);
  if (row == ONLINE_PICTURES && handlers.set_programme_pictures) {
    handlers.set_programme_pictures(online_values[row]);
  }
}

static void choose_developer_row(int row) {
  if (row == DEVELOPER_ROW_REMOVE) {
    open_level(LEVEL_SSH_CONFIRM);
    return;
  }
  developer.enabled = row;
  if (handlers.set_developer_mode) handlers.set_developer_mode(developer.enabled);
}

static void choose_network(int index) {
  if (index >= network_count) return;
  snprintf(chosen_ssid, sizeof chosen_ssid, "%s", networks[index].ssid);
  if (!networks[index].secured) {
    open_level(LEVEL_JOIN);
    show_join(JOIN_OPEN_NETWORK);
    return;
  }
  lv_label_set_text_fmt(password_heading, "Password for %s", chosen_ssid);
  lv_obj_set_parent(password_keyboard, pages[LEVEL_PASSWORD]);
  ui_keyboard_show_in(password_keyboard);
  ui_keyboard_open("Join", PASSWORD_MIN, PASSWORD_MAX, 1);
  open_level(LEVEL_PASSWORD);
}

static void handle_password_key(enum ui_key key) {
  const enum ui_keyboard_result result = ui_keyboard_handle_key(key);
  if (result == UI_KEYBOARD_CANCELLED) {
    go_back();
    return;
  }
  if (result != UI_KEYBOARD_DONE) return;
  const int moving = current_ssid[0] && strcmp(current_ssid, chosen_ssid);
  snprintf(previous_ssid, sizeof previous_ssid, "%s", moving ? current_ssid : "");
  open_level(LEVEL_JOIN);
  show_join(JOIN_WORKING);
  if (handlers.join_wifi) handlers.join_wifi(chosen_ssid, ui_keyboard_text());
}

static void handle_join_ok(void) {
  if (join_view == JOIN_WORKING) {
    go_back();
    return;
  }
  if (join_view == JOIN_FAILED || join_view == JOIN_SAVE_FAILED) {
    lv_obj_set_parent(password_keyboard, pages[LEVEL_PASSWORD]);
    ui_keyboard_show_in(password_keyboard);
    ui_keyboard_resume("Join", PASSWORD_MIN, PASSWORD_MAX, 1);
    open_level(LEVEL_PASSWORD);
    return;
  }
  ui_keyboard_wipe();
  open_level(join_view == JOIN_CONNECTED ? parent_of(LEVEL_WIFI) : LEVEL_WIFI);
}

static void show_join(enum join_view view) {
  join_view = view;
  const int working = view == JOIN_WORKING;
  const int retry = view == JOIN_FAILED || view == JOIN_SAVE_FAILED;
  lv_label_set_text(headings[LEVEL_JOIN], chosen_ssid);
  if (working) lv_label_set_text(join_status, "Joining this network");
  if (view == JOIN_CONNECTED) lv_label_set_text(join_status, "Connected to this network");
  if (view == JOIN_FAILED) lv_label_set_text(join_status, "Couldn't join this network");
  if (view == JOIN_SAVE_FAILED) lv_label_set_text(join_status, "Couldn't save the Wi-Fi settings");
  if (view == JOIN_OPEN_NETWORK) {
    lv_label_set_text(join_status, "Freetvbox can't join open networks yet");
  }
  const char *detail = "";
  if (working) detail = "This can take up to a minute";
  char still_on[UI_LONG_TEXT];
  snprintf(still_on, sizeof still_on, "Still on %s. Check the password and try again.",
    previous_ssid);
  if (view == JOIN_FAILED) detail = "Check the password and try again";
  if (view == JOIN_FAILED && previous_ssid[0]) detail = still_on;
  if (view == JOIN_SAVE_FAILED) detail = "Check the recordings disk, then try again";
  if (view == JOIN_OPEN_NETWORK) detail = "Choose a network with a password";
  ui_set_wrapped_text(join_detail, detail);
  const char *button = working ? "Back" : retry ? "Try again" : "Done";
  lv_label_set_text(lv_obj_get_child(join_button, 0), button);
}

static void start_scan(void) {
  scanning = 1;
  keep_focus_clamped_to_networks();
  refresh_wifi_note();
  if (handlers.scan_wifi) handlers.scan_wifi();
}

static void sort_networks(void) {
  struct ui_wifi_network sorted[UI_WIFI_LIMIT];
  int used = 0;
  for (int rank = 0; rank < 3; rank++) {
    for (int i = 0; i < network_count; i++) {
      if (network_rank(&networks[i]) == rank) sorted[used++] = networks[i];
    }
  }
  memcpy(networks, sorted, sizeof networks[0] * (size_t)used);
}

static void rebuild_wifi_list(void) {
  lv_obj_clean(wifi_list);
  for (int i = 0; i < network_count; i++) {
    const struct ui_wifi_network *network = &networks[i];
    lv_obj_t *row = build_row(wifi_list, network->ssid);
    lv_obj_t *value = lv_obj_get_child(row, 1);
    const int current = !strcmp(network->ssid, current_ssid);
    if (current) lv_label_set_text_fmt(value, "Connected · %s", network->band);
    else if (network->saved) lv_label_set_text_fmt(value, "Saved · %s", network->band);
    else lv_label_set_text(value, network->band);
    lv_obj_align(value, LV_ALIGN_RIGHT_MID, -ICON_AREA, 0);
    build_lock(row);
    if (!network->secured) lv_obj_add_flag(lv_obj_get_child(row, 2), LV_OBJ_FLAG_HIDDEN);
    build_bars(row);
    lv_obj_set_user_data(row, (void *)(intptr_t)network->bars);
  }
}

static void refresh(void) {
  refresh_wayfinding();
  refresh_parental();
  refresh_hidden_channels();
  refresh_groups();
  refresh_clock_dots();
  refresh_wifi_note();
  style_rows(clock_rows, 2, level == LEVEL_CLOCK ? rows[LEVEL_CLOCK] : -1);
  refresh_menu_title_rows();
  refresh_choice_dots(resolution_rows, UI_RESOLUTION_COUNT, resolution);
  show_automatic_format();
  style_rows(resolution_rows, UI_RESOLUTION_COUNT,
    level == LEVEL_RESOLUTION ? rows[LEVEL_RESOLUTION] : -1);
  ui_four_three_refresh(focused && level == LEVEL_FOUR_THREE ? rows[LEVEL_FOUR_THREE] : -1);
  ui_picture_rate_refresh(
    focused && level == LEVEL_PICTURE_RATE ? rows[LEVEL_PICTURE_RATE] : -1);
  refresh_favourites();
  refresh_choice_dots(shown_channel_rows, 2, ui_favourites_only_for(0));
  style_rows(shown_channel_rows, 2,
    level == LEVEL_SHOWN_CHANNELS ? rows[LEVEL_SHOWN_CHANNELS] : -1);
  refresh_choice_dots(shown_station_rows, 2, ui_favourites_only_for(1));
  style_rows(shown_station_rows, 2,
    level == LEVEL_SHOWN_STATIONS ? rows[LEVEL_SHOWN_STATIONS] : -1);
  refresh_choice_dots(filter_rows, UI_CHANNEL_FILTER_COUNT, channel_filter);
  style_rows(filter_rows, UI_CHANNEL_FILTER_COUNT,
    level == LEVEL_CHANNELS ? rows[LEVEL_CHANNELS] : -1);
  refresh_choice_dots(tv_rows, 2, tv_row(tv_control));
  style_rows(tv_rows, 2, level == LEVEL_TV ? rows[LEVEL_TV] : -1);
  refresh_choice_dots(tv_remote_rows, 2, tv_row(tv_remote));
  style_rows(tv_remote_rows, 2, level == LEVEL_TV_REMOTE ? rows[LEVEL_TV_REMOTE] : -1);
  refresh_choice_dots(make_room_rows, 2, tv_row(make_room));
  style_rows(make_room_rows, 2, level == LEVEL_MAKE_ROOM ? rows[LEVEL_MAKE_ROOM] : -1);
  refresh_choice_dots(auto_delete_rows, 2, tv_row(auto_delete_watched));
  style_rows(auto_delete_rows, 2, level == LEVEL_AUTO_DELETE ? rows[LEVEL_AUTO_DELETE] : -1);
  refresh_choice_dots(follow_tv_rows, 2, tv_row(follow_tv));
  style_rows(follow_tv_rows, 2, level == LEVEL_FOLLOW_TV ? rows[LEVEL_FOLLOW_TV] : -1);
  refresh_choice_dots(standby_after_rows, STANDBY_AFTER_CHOICE_COUNT, standby_after_row());
  style_rows(standby_after_rows, STANDBY_AFTER_CHOICE_COUNT,
    level == LEVEL_STANDBY_AFTER ? rows[LEVEL_STANDBY_AFTER] : -1);
  refresh_choice_dots(sharing_rows, 2, tv_row(recording_sharing));
  style_rows(sharing_rows, 2, level == LEVEL_SHARING ? rows[LEVEL_SHARING] : -1);
  refresh_choice_dots(games_rows, 2, tv_row(games_menu));
  style_rows(games_rows, 2, level == LEVEL_GAMES ? rows[LEVEL_GAMES] : -1);
  refresh_choice_dots(surround_sound_rows, UI_SURROUND_COUNT, surround_sound);
  style_rows(surround_sound_rows, UI_SURROUND_COUNT,
    level == LEVEL_SURROUND_SOUND ? rows[LEVEL_SURROUND_SOUND] : -1);
  refresh_choice_dots(menu_sounds_rows, 2, tv_row(menu_sounds));
  style_rows(menu_sounds_rows, 2, level == LEVEL_MENU_SOUNDS ? rows[LEVEL_MENU_SOUNDS] : -1);
  refresh_choice_page(network_symbol_rows, 2, tv_row(network_symbol_always),
    LEVEL_NETWORK_SYMBOL);
  refresh_choice_dots(play_next_rows, 2, tv_row(play_next_episode));
  style_rows(play_next_rows, 2, level == LEVEL_PLAY_NEXT ? rows[LEVEL_PLAY_NEXT] : -1);
  refresh_choice_page(radio_move_rows, UI_RADIO_MOVE_COUNT, radio_timing.move, LEVEL_RADIO_MOVE);
  refresh_choice_page(radio_dim_rows, UI_RADIO_DIM_COUNT, radio_timing.dim, LEVEL_RADIO_DIM);
  refresh_choice_page(radio_black_rows, UI_RADIO_BLACK_COUNT, radio_timing.black,
    LEVEL_RADIO_BLACK);
  refresh_choice_page(radio_menu_rows, 2, tv_row(radio_menu), LEVEL_RADIO_MENU);
  lv_label_set_text(lv_obj_get_child(scroll_bars_rows[SCROLL_BARS_ENDS_ROW], 1),
    scroll_bar_inset_summary());
  refresh_choice_dots(scroll_bars_rows, SCROLL_BARS_CHOICE_COUNT, hide_scroll_bars);
  style_rows(scroll_bars_rows, SCROLL_BARS_PAGE_ROWS,
    level == LEVEL_SCROLL_BARS ? rows[LEVEL_SCROLL_BARS] : -1);
  refresh_scroll_bar_inset();
  refresh_choice_dots(picture_size_rows, 2, game_fill);
  style_rows(picture_size_rows, 2,
    level == LEVEL_GAME_PICTURE_SIZE ? rows[LEVEL_GAME_PICTURE_SIZE] : -1);
  refresh_choice_dots(backdrop_rows, 2, tv_row(game_backdrop));
  style_rows(backdrop_rows, 2, level == LEVEL_GAME_BACKDROP ? rows[LEVEL_GAME_BACKDROP] : -1);
  refresh_choice_dots(free_play_rows, 2, tv_row(games_free_play));
  style_rows(free_play_rows, 2, level == LEVEL_GAMES_FREE_PLAY ? rows[LEVEL_GAMES_FREE_PLAY] : -1);
  refresh_delete_game();
  refresh_start_over();
  refresh_voice();
  style_wifi_rows();
  ui_ip_address_refresh(focused && level == LEVEL_IP_ADDRESS ? rows[LEVEL_IP_ADDRESS] : -1,
    level == LEVEL_IP_ADDRESS_EDIT);
  if (level == LEVEL_WIFI && rows[LEVEL_WIFI] < wifi_choice_count()) {
    ui_scroll_row_into_view(wifi_list, wifi_row(rows[LEVEL_WIFI]));
  }
  style_row(join_button, focused && level == LEVEL_JOIN);
  style_row(remote_button, focused && level == LEVEL_REMOTE);
  ui_disk_space_refresh();
  refresh_remote_buttons();
  refresh_online();
  refresh_ad_breaks();
  refresh_extra_time();
  ui_skip_length_refresh(focused && level == LEVEL_SKIP_LENGTH ? rows[LEVEL_SKIP_LENGTH] : -1);
  ui_live_pause_refresh(focused && level == LEVEL_LIVE_PAUSE ? rows[LEVEL_LIVE_PAUSE] : -1);
  refresh_keep();
  refresh_watch_channels();
  refresh_developer();
  refresh_away();
  refresh_app_login();
  refresh_tuner_sharing();
  refresh_computers();
  refresh_mcp();
  refresh_subtitles();
  refresh_updates();
  refresh_restart();
  ui_reset_refresh(focused && level == LEVEL_RESET);
  refresh_guide();
  refresh_channel_scan();
  ui_weak_channels_refresh(focused && level == LEVEL_WEAK_CHANNELS);
  refresh_subtitle_style();
  refresh_screensaver();
  refresh_sleep();
  refresh_bluetooth();
  refresh_game_pad();
}

static void refresh_updates(void) {
  lv_label_set_text(lv_obj_get_child(update_rows[UPDATE_ROW_AUTOMATIC], 1),
    updates.automatic ? "On" : "Off");
  const int busy = updates.state == UI_UPDATE_CHECKING || updates.state == UI_UPDATE_DOWNLOADING;
  lv_label_set_text(lv_obj_get_child(update_rows[UPDATE_ROW_CHECK], 1), busy ? "Checking" : "");
  lv_label_set_text(lv_obj_get_child(update_rows[UPDATE_ROW_GO_BACK], 1), updates.previous);
  const int focused_row = level == LEVEL_UPDATES ? (int)update_row_at(rows[LEVEL_UPDATES]) : -1;
  for (int i = 0; i < UPDATE_ROW_COUNT; i++) {
    if (update_row_shown((enum update_row)i)) lv_obj_remove_flag(update_rows[i], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(update_rows[i], LV_OBJ_FLAG_HIDDEN);
    style_row(update_rows[i], focused && i == focused_row);
  }
  const int text_y = HEADED_ROWS_Y + update_row_count() * (ROW_HEIGHT + ROW_GAP) + UPDATES_TEXT_TOP;
  lv_obj_set_y(update_version_text, text_y);
  lv_obj_set_y(update_note_text,
    text_y + lv_font_get_line_height(ui_fonts.body) + UPDATES_TEXT_GAP);
  char checked[UI_TEXT];
  describe_last_check(checked, sizeof checked);
  char version[UI_LONG_TEXT];
  snprintf(version, sizeof version, "Version %s · %s", updates.current, checked);
  ui_set_wrapped_text(update_version_text, version);
  char note[UI_LONG_TEXT];
  ui_set_wrapped_text(update_note_text, update_note(note, sizeof note));
}

static void refresh_restart(void) {
  const struct restart_block *block = restart_block();
  lv_label_set_text(headings[LEVEL_RESTART], block ? block->title : "Restart Freetvbox?");
  ui_set_wrapped_text(restart_detail, block ? block->detail : "Recordings in progress stop.");
  lv_label_set_text(lv_obj_get_child(restart_rows[0], 0), block ? "Back" : restart_titles[0]);
  if (block) lv_obj_add_flag(restart_rows[1], LV_OBJ_FLAG_HIDDEN);
  else lv_obj_remove_flag(restart_rows[1], LV_OBJ_FLAG_HIDDEN);
  style_rows(restart_rows, 2, level == LEVEL_RESTART ? rows[LEVEL_RESTART] : -1);
}

static void refresh_guide(void) {
  const int updating = guide_updating();
  lv_label_set_text(lv_obj_get_child(guide_rows[0], 1), updating ? "Updating" : "");
  style_rows(guide_rows, 1, level == LEVEL_GUIDE ? 0 : -1);
  ui_set_wrapped_text(guide_status_text, updating ? "Updating guide" : guide_age());
  lv_obj_set_x(guide_status_text, updating ? GUIDE_SPINNER_INDENT : ui_px(4));
  ui_spinner_show(guide_spinner, updating);
}

static const struct restart_block *restart_block(void) {
  static const struct restart_block recording = {"A recording is in progress",
    "Restart when the recording ends."};
  static const struct restart_block scan = {"A channel scan is in progress",
    "Restart when the scan ends."};
  static const struct restart_block due = {"A recording starts soon",
    "Restart when the recording ends."};
  const struct ui_status *status = ui_status_latest();
  if (status->recordings_in_progress > 0) return &recording;
  if (channel_scan_running()) return &scan;
  return status->recording_due ? &due : NULL;
}

static void refresh_channel_scan(void) {
  const int running = channel_scan_running();
  lv_label_set_text(lv_obj_get_child(channel_scan_rows[0], 1), running ? "Scanning" : "");
  style_rows(channel_scan_rows, 1, level == LEVEL_CHANNEL_SCAN ? 0 : -1);
  const char *scan_result = describe_channel_scan();
  ui_set_wrapped_text(channel_scan_text, scan_result);
  lv_obj_set_y(channel_scan_help, NOTE_BELOW_ROWS_Y(1) +
    (scan_result[0] ? lv_font_get_line_height(ui_fonts.body) + UPDATES_TEXT_GAP : 0));
  lv_obj_set_x(channel_scan_text, running ? GUIDE_SPINNER_INDENT : ui_px(4));
  ui_spinner_show(channel_scan_spinner, running);
}

static int handle_channel_scan_key(enum ui_key key) {
  if (key != UI_KEY_YELLOW) return handle_list_key(key, 1);
  if (!channel_scan_running() && ui_weak_channels_count()) open_level(LEVEL_WEAK_CHANNELS);
  return 1;
}

static void add_channel_scan_hints(void) {
  if (level == LEVEL_WEAK_CHANNELS) ui_weak_channels_hints(wayfinding_bar);
  if (level != LEVEL_CHANNEL_SCAN || channel_scan_running() || !ui_weak_channels_count()) return;
  ui_colour_hint(wayfinding_bar, COLOUR_KEY_YELLOW, "Weak channels");
}

static void ask_to_scan(void) {
  struct ui_notice notice = {.kind = UI_NOTICE_CHANNEL_SCAN};
  snprintf(notice.title, sizeof notice.title, "Scan for channels?");
  snprintf(notice.detail, sizeof notice.detail, "%s", channel_scan_note);
  snprintf(notice.accept, sizeof notice.accept, "Scan");
  snprintf(notice.dismiss, sizeof notice.dismiss, "Cancel");
  ui_show_notice(&notice);
}

static int channel_scan_running(void) {
  const enum ui_channel_scan_stage stage = ui_status_latest()->channel_scan.stage;
  return stage != UI_CHANNEL_SCAN_IDLE && stage != UI_CHANNEL_SCAN_DONE &&
    stage != UI_CHANNEL_SCAN_FAILED;
}

static const char *describe_channel_scan(void) {
  const struct ui_channel_scan_status *scan = &ui_status_latest()->channel_scan;
  char *out = channel_scan_status_text;
  const size_t size = sizeof channel_scan_status_text;
  if (scan->stage == UI_CHANNEL_SCAN_CHECKING_FREQUENCIES) {
    snprintf(out, size, "Checking frequencies: %d of %d", scan->frequencies_checked,
      scan->frequencies_total);
  } else if (scan->stage == UI_CHANNEL_SCAN_SCANNING) {
    snprintf(out, size, "Scanning frequencies: %d of %d", scan->muxes_scanned, scan->muxes_total);
  } else if (scan->stage == UI_CHANNEL_SCAN_ADDING_CHANNELS) {
    snprintf(out, size, "Adding channels");
  } else {
    return describe_finished_scan(scan);
  }
  return out;
}

static const char *describe_finished_scan(const struct ui_channel_scan_status *scan) {
  char *out = channel_scan_status_text;
  const size_t size = sizeof channel_scan_status_text;
  const int added = scan->channels_after - scan->channels_before;
  if (scan->stage == UI_CHANNEL_SCAN_IDLE) return "";
  if (scan->refusal == UI_CHANNEL_SCAN_RECORDING_NOW) {
    return "A recording is in progress. Scan again after it finishes.";
  }
  if (scan->refusal == UI_CHANNEL_SCAN_RECORDING_SOON) {
    return "A recording starts before a scan could finish. Scan again after it.";
  }
  if (scan->stage == UI_CHANNEL_SCAN_FAILED) return "The scan did not finish. Try again.";
  char found[UI_TEXT] = "No new channels.";
  if (added > 0) snprintf(found, sizeof found, "%d new channel%s.", added, added == 1 ? "" : "s");
  const int weak = scan->weak_count;
  char skipped[UI_TEXT] = "";
  if (weak) {
    snprintf(skipped, sizeof skipped, " %d weak channel group%s skipped.", weak,
      weak == 1 ? " was" : "s were");
  }
  snprintf(out, size, "Scan finished. %s%s", found, skipped);
  return out;
}

static int guide_updating(void) {
  return ui_status_latest()->guide.updating;
}

static const char *guide_summary(void) {
  return guide_updating() ? "Updating" : guide_age();
}

static const char *guide_age(void) {
  static char age[UI_TEXT];
  const struct ui_status *latest = ui_status_latest();
  if (latest->guide.updated_at <= 0 || latest->now <= 0) return "Not updated yet";
  char since[UI_TEXT];
  ui_health_describe_since(latest->now, latest->guide.updated_at, since, sizeof since);
  snprintf(age, sizeof age, "Updated %s", since);
  return age;
}

static void describe_last_check(char *out, size_t size) {
  if (!updates.last_check) {
    snprintf(out, size, "Not checked yet");
    return;
  }
  char time_text[24];
  ui_guide_format_time(updates.last_check, clock_24_hour, 0, time_text, sizeof time_text);
  const int64_t age = (int64_t)time(NULL) - updates.last_check;
  if (age >= 0 && age < DAY_SECONDS) {
    snprintf(out, size, "Last checked %s", time_text);
    return;
  }
  const time_t moment = (time_t)updates.last_check;
  struct tm local;
  localtime_r(&moment, &local);
  char day[16];
  strftime(day, sizeof day, "%a %-d %b", &local);
  snprintf(out, size, "Last checked %s %s", day, time_text);
}

static const char *update_note(char *out, size_t size) {
  if (updates.state == UI_UPDATE_INSTALLING) {
    snprintf(out, size, updates.reverting ? "Restoring version %s" : "Restarting to install %s",
      updates.available);
    return out;
  }
  if (updates.state == UI_UPDATE_CHECKING) return "Checking for updates";
  if (updates.state == UI_UPDATE_DOWNLOADING) {
    snprintf(out, size, "Downloading %s", updates.available);
    return out;
  }
  if (updates.state == UI_UPDATE_READY && updates.install_requested) {
    if (updates.waiting_for_recording) return "Installs after the recording";
    snprintf(out, size, "Installing %s", updates.available);
    return out;
  }
  if (updates.state == UI_UPDATE_READY) {
    snprintf(out, size, updates.automatic
      ? "%s is ready. It installs when the TV is off or overnight." : "%s is ready.", updates.available);
    return out;
  }
  if (updates.rolled_back) {
    snprintf(out, size, "Update failed. Freetvbox restored to version %s.", updates.current);
    return out;
  }
  return update_problem();
}

static const char *update_problem(void) {
  static const char *const notes[] = {
    "", "Up to date", "Couldn't reach the update server.", "The update didn't pass its checks.",
    "Updates need a reinstall of Freetvbox.", "Clock not set yet. Try again soon.",
    "Check the recordings disk, then try again.", "Couldn't install the update.",
  };
  return notes[updates.note];
}


static void refresh_ad_breaks(void) {
  for (int i = 0; i < AD_BREAK_ROW_COUNT; i++) {
    lv_label_set_text(lv_obj_get_child(ad_break_rows[i], 1), on_off[ad_break_values[i]]);
  }
  style_rows(ad_break_rows, AD_BREAK_ROW_COUNT,
    level == LEVEL_AD_BREAKS ? rows[LEVEL_AD_BREAKS] : -1);
}

static void refresh_online(void) {
  for (int i = 0; i < ONLINE_COUNT; i++) {
    lv_label_set_text(lv_obj_get_child(online_rows[i], 1), on_off[online_values[i]]);
  }
  style_rows(online_rows, ONLINE_COUNT, level == LEVEL_ONLINE ? rows[LEVEL_ONLINE] : -1);
}

static void refresh_developer(void) {
  refresh_choice_dots(settings_lock_rows, 2, tv_row(ui_settings_lock_on()));
  style_rows(settings_lock_rows, 2, level == LEVEL_SETTINGS_LOCK ? rows[LEVEL_SETTINGS_LOCK] : -1);
  refresh_choice_dots(developer_rows, 2, developer.enabled);
  style_rows(developer_rows, 2, level == LEVEL_SSH_ACCESS ? rows[LEVEL_SSH_ACCESS] : -1);
  style_rows(confirm_rows, 2, level == LEVEL_SSH_CONFIRM ? rows[LEVEL_SSH_CONFIRM] : -1);
  mark_destructive(confirm_rows, LEVEL_SSH_CONFIRM);
  style_row(developer_button,
    focused && level == LEVEL_SSH_ACCESS && rows[LEVEL_SSH_ACCESS] == DEVELOPER_ROW_REMOVE);
  if (developer.key_count && developer.enabled) {
    lv_obj_remove_flag(developer_button, LV_OBJ_FLAG_HIDDEN);
  }
  else lv_obj_add_flag(developer_button, LV_OBJ_FLAG_HIDDEN);
  char command[UI_TEXT + 16];
  snprintf(command, sizeof command, "ssh root@%s", box_address);
  char keys[UI_LONG_TEXT];
  if (developer.key_count == 1) snprintf(keys, sizeof keys, "1 developer key added.");
  else if (developer.key_count) {
    snprintf(keys, sizeof keys, "%d developer keys added.", developer.key_count);
  }
  else snprintf(keys, sizeof keys, "No developer keys yet.");
  char detail[UI_LONG_TEXT * 2];
  if (box_address[0]) {
    snprintf(detail, sizeof detail, "%s To add keys, open `%s` in a browser, then go to Settings › System "
      "› Developer › SSH access.", keys, box_address);
  }
  else {
    snprintf(detail, sizeof detail, "%s To add keys, open the Freetvbox web app, then go to Settings › "
      "System › Developer › SSH access.", keys);
  }
  if (developer.ready && !developer.applied) {
    show_developer_text("Couldn't update the sign-in keys on this box", NULL,
      "Check the recordings disk, then choose Off or On again");
  }
  else if (!developer.enabled) {
    show_developer_text("Lets your computer connect to the box over SSH, for example to run your "
      "own tools or an AI agent. Leave it off unless you need it.", NULL, NULL);
  }
  else if (!developer.ready) {
    show_developer_text("This box has no maintenance key, so developer keys can't be turned on.",
      NULL, "Run the Freetvbox installer again with an SSH key.");
  }
  else if (!box_address[0]) {
    show_developer_text("Connect Freetvbox to your home network to see its address", NULL,
      detail);
  }
  else show_developer_text("Sign in from a computer on your home network:", command, detail);
}

static void show_developer_text(const char *intro, const char *command, const char *detail) {
  lv_obj_t *const labels[3] = {developer_intro, developer_command, developer_detail};
  const char *const texts[3] = {intro, command, detail};
  for (int i = 0; i < 3; i++) {
    const char *text = texts[i] ? texts[i] : "";
    if (labels[i] == developer_detail) ui_web_text_set(labels[i], text);
    else ui_set_wrapped_text(labels[i], text);
    if (texts[i]) lv_obj_remove_flag(labels[i], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(labels[i], LV_OBJ_FLAG_HIDDEN);
  }
}

static void show_automatic_format(void) {
  lv_obj_t *format = lv_obj_get_child(resolution_rows[UI_RESOLUTION_AUTOMATIC], 1);
  lv_label_set_text(format, resolution == UI_RESOLUTION_AUTOMATIC ? automatic_format : "");
}

static void refresh_groups(void) {
  for (int group = 0; group < GROUP_COUNT; group++) {
    const int count = group_row_count(group);
    if (group < ROOT_GROUP_COUNT) show_summary(top_rows[group], groups[group].summary);
    if (group == SYSTEM_GROUP) place_system_state();
    lv_obj_t *shown[GROUP_ROW_LIMIT];
    for (int i = 0; groups[group].rows[i].title; i++) {
      set_shown(group_rows[group][i], !row_hidden(groups[group].rows[i].opens));
    }
    for (int row = 0; row < count; row++) {
      shown[row] = group_row_object(group, row);
      show_summary(shown[row], group_row(group, row)->summary);
    }
    style_rows(shown, count, level == groups[group].level ? rows[level] : -1);
    if (groups[group].note) ui_set_wrapped_text(group_notes[group], groups[group].note());
    if (group_note_scrolls(group)) end_on_whole_row(group_lists[group], group_notes[group]);
    if (level == groups[group].level && rows[level] < count) show_group_focus(group, rows[level]);
  }
  set_shown(top_rows[ROOT_GROUP_COUNT - 1], ui_kids_available());
  style_rows(top_rows, ROOT_GROUP_COUNT, level == LEVEL_TOP ? rows[LEVEL_TOP] : -1);
}

static void show_group_focus(int group, int row) {
  const int count = group_row_count(group);
  lv_obj_t *list = group_lists[group];
  if (group_note_scrolls(group) && row == count - 1) {
    ui_scroll_row_into_view(list, group_notes[group]);
  }
  else if (group_note_scrolls(group) || count > PAGE_ROWS) {
    ui_scroll_row_into_view(list, group_row_object(group, row));
  }
}

static void end_on_whole_row(lv_obj_t *list, lv_obj_t *last) {
  lv_obj_update_layout(list);
  const int pitch = ROW_HEIGHT + ROW_GAP;
  const int padded = lv_obj_get_style_pad_bottom(last, 0);
  const int bottom = lv_obj_get_y(last) + lv_obj_get_height(last) - padded;
  const int hidden = bottom - lv_obj_get_height(list);
  const int whole = (hidden + pitch - 1) / pitch * pitch;
  const int padding = hidden > 0 ? whole - hidden : 0;
  if (padding != padded) lv_obj_set_style_pad_bottom(last, padding, 0);
}

static void show_summary(lv_obj_t *row, summary_fn summary) {
  lv_label_set_text(lv_obj_get_child(row, 1), summary ? summary() : "");
}

static const char *ad_break_summary(void) {
  return on_off[ad_break_values[AD_BREAK_ROW_DETECTION]];
}

static const char *online_summary(void) {
  if (online_values[ONLINE_LOGOS] && online_values[ONLINE_PICTURES]) return "On";
  if (online_values[ONLINE_LOGOS]) return "Logos only";
  if (online_values[ONLINE_PICTURES]) return "Pictures only";
  return "Off";
}

static void refresh_choice_dots(lv_obj_t *const *row_list, int count, int chosen) {
  for (int i = 0; i < count; i++) {
    lv_obj_t *dot = lv_obj_get_child(row_list[i], 2);
    if (i == chosen) lv_obj_remove_flag(dot, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(dot, LV_OBJ_FLAG_HIDDEN);
  }
}

static void refresh_choice_page(lv_obj_t *const *row_list, int count, int chosen,
  enum level shown) {
  refresh_choice_dots(row_list, count, chosen);
  style_rows(row_list, count, level == shown ? rows[shown] : -1);
}

static void refresh_scroll_bar_inset(void) {
  const int shown = level == LEVEL_SCROLL_BAR_INSET;
  const int row = rows[LEVEL_SCROLL_BAR_INSET];
  refresh_choice_dots(scroll_bar_inset_rows, UI_SCROLL_BAR_INSET_CHOICE_COUNT,
    scroll_bar_inset_row());
  style_rows(scroll_bar_inset_rows, UI_SCROLL_BAR_INSET_CHOICE_COUNT, shown ? row : -1);
  if (shown) ui_scroll_row_into_view(scroll_bar_inset_list, scroll_bar_inset_rows[row]);
}

static void refresh_clock_dots(void) {
  for (int i = 0; i < 2; i++) {
    lv_obj_t *dot = lv_obj_get_child(clock_rows[i], 2);
    if (i == clock_24_hour) lv_obj_remove_flag(dot, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(dot, LV_OBJ_FLAG_HIDDEN);
  }
}

static void refresh_wifi_note(void) {
  const char *note = network_count ? "" : "No networks found";
  lv_label_set_text(wifi_note, scanning ? "Scanning for networks" : note);
  ui_spinner_show(wifi_spinner, scanning);
}


static void keep_focus_clamped_to_networks(void) {
  if (rows[LEVEL_WIFI] < network_count) return;
  rows[LEVEL_WIFI] = network_count > 0 ? network_count - 1 : 0;
}

static int handle_wifi_key(enum ui_key key) {
  if (key == UI_KEY_GREEN && scan_row_enabled()) {
    start_scan();
    return 1;
  }
  return handle_list_key(key, wifi_choice_count());
}

static int paged_row_count(void) {
  const int group = group_of_level(level);
  if (level == LEVEL_TOP) return root_rows();
  if (group >= 0) return group_row_count(group) + group_note_scrolls(group);
  if (level == LEVEL_WIFI) return wifi_choice_count();
  if (level == LEVEL_WEAK_CHANNELS) return ui_weak_channels_count();
  if (level == LEVEL_BLOCKED_CHANNELS) return ui_channel_total();
  if (kids_level(level)) return ui_kids_settings_rows(kids_page(level));
  if (level == LEVEL_MCP_KEYS) return ui_mcp_rows(UI_MCP_PAGE_KEYS);
  if (level == LEVEL_HIDDEN_CHANNELS) return ui_channel_total();
  if (level == LEVEL_SCROLL_BAR_INSET) return UI_SCROLL_BAR_INSET_CHOICE_COUNT;
  if (level == LEVEL_REMOTE_BUTTONS) return ui_remote_button_rows();
  if (level == LEVEL_BUTTON_PLACE) return UI_BUTTON_PLACE_COUNT;
  if (level == LEVEL_BUTTON_CHANNEL) return ui_remote_button_channel_count();
  if (level == LEVEL_BLUETOOTH) return bluetooth_row_count();
  if (level == LEVEL_UPDATES) return update_row_count();
  if (level == LEVEL_SSH_ACCESS) return developer_row_count();
  if (!on_favourite_page()) return 0;
  int indices[FAVOURITE_LIMIT];
  const int radio = favourite_kind();
  if (focused_column == COLUMN_FAVOURITES) return kind_favourites(radio, indices);
  return kind_channels(radio, indices);
}

static int rows_per_page(void) {
  if (level == LEVEL_SCROLL_BAR_INSET) return SCROLL_BAR_INSET_PAGE_ROWS;
  if (level == LEVEL_WEAK_CHANNELS) return ui_weak_channels_page_rows();
  if (level == LEVEL_MCP_KEYS) return UI_MCP_KEYS_SHOWN;
  if (kids_level(level) && ui_kids_settings_list(kids_page(level))) return PAGE_ROWS_UNDER_A_LINE;
  if (level == LEVEL_BUTTON_CHANNEL) return UI_BUTTON_CHANNEL_PAGE_ROWS;
  if (level == LEVEL_REMOTE_BUTTONS) return UI_BUTTON_PAGE_ROWS;
  const int under_a_line = level == LEVEL_BLOCKED_CHANNELS || level == LEVEL_HIDDEN_CHANNELS;
  if (under_a_line || on_favourite_page()) return PAGE_ROWS_UNDER_A_LINE;
  return level == LEVEL_TOP ? ROOT_PAGE_ROWS : PAGE_ROWS;
}

static void add_page_hint(void) {
  if (ui_favourite_lifted() >= 0) return;
  const int games_page = level == LEVEL_PLAY_GAME || level == LEVEL_YOUR_GAMES;
  if (games_page) ui_page_hint(wayfinding_bar, ui_games_row_count(), ui_games_page_rows());
  else ui_page_hint(wayfinding_bar, paged_row_count(), rows_per_page());
}

void ui_set_welcome_video_available(int available) {
  welcome_video_available = available != 0;
  refresh();
}

static void add_about_hints(void) {
  if (level != LEVEL_ABOUT) return;
  if (welcome_video_available) ui_colour_hint(wayfinding_bar, COLOUR_KEY_GREEN, "Welcome video");
  ui_colour_hint(wayfinding_bar, COLOUR_RECORD, "Uninstall Freetvbox");
}

static int handle_about_key(enum ui_key key) {
  if (key == UI_KEY_RED) {
    ui_uninstall_open();
    return 1;
  }
  if (key == UI_KEY_GREEN && welcome_video_available) {
    ui_open_welcome_video();
    return 1;
  }
  return key == UI_KEY_BACK || key == UI_KEY_LEFT ? go_back() : 1;
}

static void add_wifi_hints(void) {
  if (level != LEVEL_WIFI || !scan_row_enabled()) return;
  ui_colour_hint(wayfinding_bar, COLOUR_KEY_GREEN, "Scan again");
}

static void style_rows(lv_obj_t *const *row_list, int count, int row) {
  for (int i = 0; i < count; i++) style_row(row_list[i], focused && i == row);
}

static void style_wifi_rows(void) {
  for (int i = 0; i < network_count; i++) {
    style_row(wifi_row(i), focused && i == rows[LEVEL_WIFI]);
  }
}

static void style_row(lv_obj_t *row, int focused_row) {
  lv_obj_set_style_opa(row, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(row, lv_color_hex(focused_row ? COLOUR_PRIMARY : COLOUR_SURFACE_1), 0);
  lv_obj_set_style_text_color(lv_obj_get_child(row, 0),
    lv_color_hex(focused_row ? COLOUR_ON_PRIMARY : COLOUR_TEXT_1), 0);
  lv_obj_set_style_text_color(lv_obj_get_child(row, 1),
    lv_color_hex(focused_row ? COLOUR_ON_PRIMARY : COLOUR_TEXT_2), 0);
  style_row_note(row, focused_row);
  if (focused_row) style_icons(row, COLOUR_ON_PRIMARY, FOCUSED_UNLIT);
  else style_icons(row, COLOUR_TEXT_2, COLOUR_SURFACE_3);
}

static void style_row_note(lv_obj_t *row, int focused_row) {
  lv_obj_t *note = lv_obj_get_child(row, -1);
  if (!lv_obj_has_flag(note, ROW_NOTE_FLAG)) return;
  lv_obj_set_style_text_color(note,
    lv_color_hex(focused_row ? COLOUR_ON_PRIMARY : COLOUR_TEXT_3), 0);
  lv_obj_set_style_text_opa(note, focused_row ? ROW_NOTE_FOCUSED_OPA : LV_OPA_COVER, 0);
}

static int icon_child_count(lv_obj_t *row) {
  const int children = (int)lv_obj_get_child_count(row);
  return lv_obj_has_flag(lv_obj_get_child(row, -1), ROW_NOTE_FLAG) ? children - 1 : children;
}

static void style_icons(lv_obj_t *row, uint32_t lit, uint32_t unlit) {
  const int children = icon_child_count(row);
  if (children == 3) lv_obj_set_style_bg_color(lv_obj_get_child(row, 2), lv_color_hex(lit), 0);
  if (children < 4) return;
  lv_obj_t *lock = lv_obj_get_child(row, 2);
  lv_obj_set_style_border_color(lv_obj_get_child(lock, 0), lv_color_hex(lit), 0);
  lv_obj_set_style_bg_color(lv_obj_get_child(lock, 1), lv_color_hex(lit), 0);
  lv_obj_t *bars = lv_obj_get_child(row, 3);
  const int strength = (int)(intptr_t)lv_obj_get_user_data(row);
  for (int i = 0; i < BAR_COUNT; i++) {
    const uint32_t colour = i < strength ? lit : unlit;
    lv_obj_set_style_bg_color(lv_obj_get_child(bars, i), lv_color_hex(colour), 0);
  }
}

static int tv_row(int value) {
  return !value;
}

static int update_row_count(void) {
  int count = 0;
  for (int i = 0; i < UPDATE_ROW_COUNT; i++) count += update_row_shown((enum update_row)i);
  return count;
}

static int update_row_shown(enum update_row row) {
  if (row == UPDATE_ROW_INSTALL) return updates.state == UI_UPDATE_READY;
  if (row == UPDATE_ROW_GO_BACK) return updates.previous[0] && updates.state != UI_UPDATE_INSTALLING;
  return 1;
}

static enum update_row update_row_at(int index) {
  for (int i = 0; i < UPDATE_ROW_COUNT; i++) {
    if (!update_row_shown((enum update_row)i)) continue;
    if (index-- == 0) return (enum update_row)i;
  }
  return UPDATE_ROW_AUTOMATIC;
}

static int developer_row_count(void) {
  return developer.enabled && developer.key_count ? 3 : 2;
}

static lv_obj_t *wifi_row(int index) {
  return lv_obj_get_child(wifi_list, index);
}

static int wifi_choice_count(void) {
  return network_count;
}

static int scan_row_enabled(void) {
  return !scanning;
}

static int find_network(const char *ssid) {
  if (!ssid[0]) return -1;
  for (int i = 0; i < network_count; i++) if (!strcmp(networks[i].ssid, ssid)) return i;
  return -1;
}

static int network_rank(const struct ui_wifi_network *network) {
  if (current_ssid[0] && !strcmp(network->ssid, current_ssid)) return 0;
  return network->saved ? 1 : 2;
}

static void refresh_wayfinding(void) {
  if (level == LEVEL_TOP || level == LEVEL_STATUS) {
    lv_obj_add_flag(wayfinding_bar, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  const int typing = level == LEVEL_PASSWORD || level == LEVEL_MENU_TITLE_NAME;
  const int editing_address = level == LEVEL_IP_ADDRESS_EDIT;
  const int exit_leaves_menu = ui_exit_leaves_menu() && !typing && !editing_address;
  ui_wayfinding_hints(wayfinding_bar, back_title(), exit_leaves_menu);
  if (typing) ui_voice_input_hint(wayfinding_bar);
  if (editing_address) ui_ip_address_edit_hints(wayfinding_bar);
  add_favourite_hints();
  add_wifi_hints();
  add_channel_scan_hints();
  add_about_hints();
  add_your_games_hints();
  add_away_hints();
  add_app_login_hints();
  add_computer_hints();
  add_mcp_hints();
  add_remote_button_hints();
  add_game_pad_hints();
  add_settings_lock_hints();
  add_blocked_hints();
  add_pin_hours_hints();
  add_kids_hints();
  add_disk_space_hints();
  add_hidden_hints();
  add_page_hint();
  lv_obj_remove_flag(wayfinding_bar, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(wayfinding_bar);
}

static const char *back_title(void) {
  const enum level parent = parent_of(level);
  return headings[parent] ? lv_label_get_text(headings[parent]) : "Settings";
}

static int known_game(int game) {
  return game >= 0 && game < UI_BUILT_IN_GAMES;
}
