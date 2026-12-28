#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mcp_actions.h"
#include "mcp_text.h"
#include "mcp_tools.h"

#define CHOICE_SIZE 48
#define RULE_SIZE 384
#define SENT_CHARACTERS 60
#define LIST_LIMIT 20
#define ITEM_CHARACTERS 100

enum field_type { TEXT, WHOLE, SWITCH, CHOICE, WHOLE_CHOICE, TEXT_LIST, CHOICE_LIST };
enum tool_flags { READS = 1, DELETES = 2, REPEATS = 4, OPEN_WORLD = 8, ASKS_PERSON = 16 };

struct field {
  const char *name;
  enum field_type type;
  int required;
  int least;
  int most;
  const char *choices;
  const char *usual;
  const char *description;
};

struct mcp_tool {
  const char *name;
  const char *title;
  const char *description;
  int (*run)(struct mcp_call *call);
  int flags;
  const struct field *fields;
  int field_count;
};

#define COUNTED(list) list, (int)(sizeof list / sizeof list[0])
#define LIMIT_FIELD(usual) {"limit", WHOLE, 0, 1, 50, NULL, usual, "The most rows to return."}
#define CURSOR_FIELD {"cursor", TEXT, 0, 1, 24, NULL, NULL, \
  "next_cursor of the last answer. Send the other fields again, unchanged."}
#define CHANNEL_TEXT "A channel uuid, number or name."
#define TIME_TEXT "Local time such as 2026-12-24T20:30, or a time with an offset."
#define TIME_WORDS " Also now, today, tonight or tomorrow."

static const struct field whats_on_fields[] = {
  {"at", TEXT, 0, 1, 40, NULL, "\"now\"", TIME_TEXT TIME_WORDS " Without a channel, tomorrow means "
    "6pm. From 24 hours back to 9 days ahead."},
  {"channel", TEXT, 0, 1, 100, NULL, NULL, CHANNEL_TEXT " Gives the programmes of this channel."},
  {"hours", WHOLE, 0, 1, 24, NULL, "4", "How many hours to list. Only with channel."},
  {"kind", CHOICE, 0, 0, 0, "tv|radio|all", "\"tv\"", "Which channels to list."},
  {"favourites_only", SWITCH, 0, 0, 0, NULL, "false", "List only the favourite channels."},
  {"include_hidden", SWITCH, 0, 0, 0, NULL, "false", "Also list channels that the owner hid."},
  LIMIT_FIELD("50"), CURSOR_FIELD,
};

static const struct field search_guide_fields[] = {
  {"text", TEXT, 0, 2, 60, NULL, NULL, "Part of a title. Give text or programme_id."},
  {"programme_id", TEXT, 0, 1, 60, NULL, NULL,
    "Gives the full description of this programme. Give text or programme_id."},
  {"channel", TEXT, 0, 1, 100, NULL, NULL, CHANNEL_TEXT " Lists only this channel."},
  {"from", TEXT, 0, 1, 40, NULL, NULL, TIME_TEXT TIME_WORDS " Lists showings that end after it."},
  {"to", TEXT, 0, 1, 40, NULL, NULL, TIME_TEXT TIME_WORDS " A word or a date means the end of "
    "that day. Lists showings that start before it."},
  LIMIT_FIELD("20"), CURSOR_FIELD,
};

static const struct field list_bookings_fields[] = {
  {"show", CHOICE, 0, 0, 0, "recordings|series|clashes|all", "\"all\"", "What to list."},
  {"text", TEXT, 0, 1, 60, NULL, NULL, "Part of a title."},
  LIMIT_FIELD("20"), CURSOR_FIELD,
};

static const struct field list_recordings_fields[] = {
  {"text", TEXT, 0, 1, 60, NULL, NULL, "Part of a title, subtitle or channel name."},
  {"unwatched_only", SWITCH, 0, 0, 0, NULL, "false", "List only what nobody watched to the end."},
  {"by_show", SWITCH, 0, 0, 0, NULL, "false", "One row for each show, with counts."},
  {"order", CHOICE, 0, 0, 0, "newest|oldest|title|largest", "\"newest\"", "The order of the rows."},
  {"in_deleted", SWITCH, 0, 0, 0, NULL, "false", "List the Deleted folder in place of the "
    "recordings."},
  LIMIT_FIELD("20"), CURSOR_FIELD,
};

static const struct field list_own_media_fields[] = {
  {"place", TEXT, 0, 1, 100, NULL, NULL, "place from the first call. Without it, lists the "
    "places."},
  {"path", TEXT, 0, 1, 2000, NULL, NULL, "path of a folder, sent back as it came. Without it, the "
    "top folder."},
  {"order", CHOICE, 0, 0, 0, "name|newest|size", "\"name\"", "The order of the rows."},
  LIMIT_FIELD("50"), CURSOR_FIELD,
};

static const struct field tv_state_fields[] = {
  {"picture", SWITCH, 0, 0, 0, NULL, "false", "Also return a picture of the TV screen."},
};

static const struct field box_status_fields[] = {
  {"include", CHOICE_LIST, 0, 1, 3, "summary|signal|settings", "[\"summary\"]",
    "Which parts to return."},
};

static const struct field record_programme_fields[] = {
  {"programme_id", TEXT, 0, 1, 60, NULL, NULL,
    "From whats_on or search_guide. Give this or title."},
  {"title", TEXT, 0, 2, 60, NULL, NULL, "The whole title. Books its next showing. Give "
    "this or programme_id."},
  {"channel", TEXT, 0, 1, 100, NULL, NULL, CHANNEL_TEXT " Only with title."},
  {"scope", CHOICE, 0, 0, 0, "once|series|when_shown", "\"once\"",
    "One showing, every episode on that channel, or a title that is not in the guide yet."},
  {"start_early", WHOLE, 0, 0, 60, NULL, NULL, "Minutes to start early. Without it, the TV "
    "setting."},
  {"finish_late", WHOLE, 0, 0, 120, NULL, NULL, "Minutes to finish late. Without it, the TV "
    "setting."},
};

static const struct field record_time_span_fields[] = {
  {"channel", TEXT, 1, 1, 100, NULL, NULL, CHANNEL_TEXT " A TV channel that is not hidden."},
  {"start", TEXT, 1, 1, 40, NULL, NULL, TIME_TEXT " Or now. In the next 14 days."},
  {"end", TEXT, 1, 1, 40, NULL, NULL, TIME_TEXT " No words such as "
    "tonight. At most 12 hours after start."},
  {"name", TEXT, 0, 1, 60, NULL, NULL, "Name of the recording. Without it, channel and time."},
  {"accept_skips", TEXT_LIST, 0, 0, LIST_LIMIT, NULL, "[]",
    "Every id from a clash answer, after the person agreed to skip those recordings."},
};

static const struct field change_booking_fields[] = {
  {"booking_id", TEXT, 1, 1, 60, NULL, NULL, "From list_bookings."},
  {"change", CHOICE, 1, 0, 0, "cancel|pause|resume|extra_time|priority_up|priority_down", NULL,
    "pause, resume and priority are for a series."},
  {"start_early", WHOLE, 0, 0, 60, NULL, NULL, "Minutes to start early. Only with extra_time."},
  {"finish_late", WHOLE, 0, 0, 120, NULL, NULL, "Minutes to finish late. Only with extra_time."},
};

static const struct field change_recording_fields[] = {
  {"recording_id", TEXT, 1, 1, 60, NULL, NULL, "From list_recordings."},
  {"change", CHOICE, 1, 0, 0, "protect|unprotect|restore", NULL, "What to do."},
};

static const struct field delete_recording_fields[] = {
  {"recording_id", TEXT, 1, 1, 60, NULL, NULL,
    "From list_recordings. One recording for each call."},
};

static const struct field set_reminder_fields[] = {
  {"programme_id", TEXT, 1, 1, 60, NULL, NULL, "From whats_on or search_guide."},
  {"on", SWITCH, 0, 0, 0, NULL, "true", "false removes the reminder."},
};

static const struct field change_favourites_fields[] = {
  {"add", TEXT_LIST, 0, 0, LIST_LIMIT, NULL, "[]", "Channels to add: uuid, number or name."},
  {"remove", TEXT_LIST, 0, 0, LIST_LIMIT, NULL, "[]", "Channels to remove: uuid, number or name."},
  {"position", WHOLE, 0, 1, 200, NULL, NULL, "Where the added channels go. 1 is first. Without it, "
    "at the end."},
};

static const struct field change_settings_fields[] = {
  {"clock", WHOLE_CHOICE, 0, 0, 0, "12|24", NULL, "Hours of the clock."},
  {"channel_filter", CHOICE, 0, 0, 0, "all|hd|sd", NULL, "Which channels the guide shows."},
  {"favourites_only", SWITCH, 0, 0, 0, NULL, NULL, "Show only favourite channels."},
  {"favourites_only_radio", SWITCH, 0, 0, 0, NULL, NULL, "Show only favourite radio stations."},
  {"channel_logos", SWITCH, 0, 0, 0, NULL, NULL, "Show channel logos."},
  {"programme_pictures", SWITCH, 0, 0, 0, NULL, NULL, "Show programme pictures."},
  {"record_start_early", WHOLE_CHOICE, 0, 0, 0, "0|1|2|5|10|15", NULL,
    "Minutes that new recordings start early."},
  {"record_finish_late", WHOLE_CHOICE, 0, 0, 0, "0|2|5|10|15|30|60", NULL,
    "Minutes that new recordings finish late."},
  {"follow_late_programmes", SWITCH, 0, 0, 0, NULL, NULL,
    "Record on when a programme runs late."},
  {"skip_back_seconds", WHOLE_CHOICE, 0, 0, 0, "10|30|120|300", NULL, "Length of a skip back."},
  {"skip_forward_seconds", WHOLE_CHOICE, 0, 0, 0, "10|30|120|300", NULL,
    "Length of a skip forward."},
  {"ad_break_detection", SWITCH, 0, 0, 0, NULL, NULL, "Find ad breaks in recordings."},
  {"skip_ad_breaks", SWITCH, 0, 0, 0, NULL, NULL, "Skip ad breaks in recordings."},
  {"play_next_episode", SWITCH, 0, 0, 0, NULL, NULL, "Play the next episode after a recording."},
  {"subtitles", SWITCH, 0, 0, 0, NULL, NULL, "Show subtitles."},
  {"prefer_audio_description", SWITCH, 0, 0, 0, NULL, NULL,
    "Play audio description where there is one."},
  {"subtitle_size", CHOICE, 0, 0, 0, "standard|large", NULL, "Size of subtitles."},
  {"subtitle_colour", CHOICE, 0, 0, 0, "white|yellow", NULL, "Colour of subtitles."},
  {"subtitle_background", CHOICE, 0, 0, 0,
    "box|rounded_box|see_through|rounded_see_through|outline", NULL, "Background of subtitles."},
  {"screensaver", SWITCH, 0, 0, 0, NULL, NULL, "Turn the screensaver on or off."},
  {"screensaver_minutes", WHOLE_CHOICE, 0, 0, 0, "5|10|15|30", NULL,
    "Minutes before the screensaver starts."},
  {"menu_sounds", SWITCH, 0, 0, 0, NULL, NULL, "Play menu sounds."},
  {"four_three", CHOICE, 0, 0, 0, "bars|fill|stretch", NULL,
    "How a 4:3 programme fills the screen."},
  {"radio_menu", SWITCH, 0, 0, 0, NULL, NULL, "Show radio in the menu."},
  {"games_menu", SWITCH, 0, 0, 0, NULL, NULL, "Show games in the menu."},
};

static const struct field add_stream_fields[] = {
  {"name", TEXT, 1, 1, 60, NULL, NULL, "Name of the station or channel."},
  {"address", TEXT, 1, 8, 1000, NULL, NULL, "Direct address of the stream, http or https."},
};

static const struct field play_on_tv_fields[] = {
  {"channel", TEXT, 0, 1, 100, NULL, NULL, CHANNEL_TEXT},
  {"recording_id", TEXT, 0, 1, 60, NULL, NULL, "From list_recordings."},
  {"stream_id", TEXT, 0, 1, 40, NULL, NULL, "Own radio station or TV stream, from add_stream."},
  {"media_place", TEXT, 0, 1, 100, NULL, NULL, "place from list_own_media. Needs media_path."},
  {"media_path", TEXT, 0, 1, 2000, NULL, NULL, "path of a video or music file from "
    "list_own_media."},
  {"game", CHOICE, 0, 0, 0, "snake|tennis|bricks|runner|golf|racer", NULL, "A built-in game."},
  {"from_start", SWITCH, 0, 0, 0, NULL, "false", "Play a recording or media from its start, and "
    "not from where it stopped."},
};

static const struct field control_playback_fields[] = {
  {"do", CHOICE, 1, 0, 0, "pause|play|stop|skip|volume_up|volume_down|mute", NULL,
    "mute switches between on and off."},
  {"seconds", WHOLE, 0, -7200, 7200, NULL, NULL, "Only with skip. Negative goes back."},
  {"steps", WHOLE, 0, 1, 5, NULL, "2", "Only with volume_up and volume_down."},
};

static const struct field set_power_fields[] = {
  {"state", CHOICE, 0, 0, 0, "on|standby", NULL, "Wake the box or put it in standby."},
  {"sleep_timer_minutes", WHOLE_CHOICE, 0, 0, 0, "0|30|60|90|120", NULL,
    "Minutes until standby. 0 turns the timer off."},
  {"tv", SWITCH, 0, 0, 0, NULL, "true", "Also turn the TV on or off, with state."},
};

static const struct field show_message_fields[] = {
  {"text", TEXT, 1, 1, 100, NULL, NULL, "One line of text."},
  {"seconds", WHOLE, 0, 5, 20, NULL, "8", "How long the text shows."},
};

static const struct field press_key_fields[] = {
  {"key", CHOICE, 1, 0, 0,
    "up|down|left|right|ok|back|exit|guide|info|channel_up|channel_down", NULL,
    "One key for each call."},
};

static const struct mcp_tool tools[] = {
  {"whats_on", "What is on",
    "Lists what is on TV or radio, now or at another time, with the next programme on each "
    "channel. Also use it to list the channels. Give a channel to see its programmes for some "
    "hours. To find a programme by name, use search_guide.",
    mcp_whats_on, READS | OPEN_WORLD, COUNTED(whats_on_fields)},
  {"search_guide", "Search the guide",
    "Finds programmes by title from now to the end of the guide, about 7 days. Give programme_id "
    "in place of text to get the full description of one programme. To book the next showing of a "
    "known title, call record_programme with the title. You do not need to search first.",
    mcp_search_guide, READS | OPEN_WORLD, COUNTED(search_guide_fields)},
  {"list_bookings", "Booked recordings",
    "Lists what is set to record, each series rule, and clashes where more recordings overlap than "
    "the box has tuners. Use the booking_id with change_booking.",
    mcp_list_bookings, READS | OPEN_WORLD, COUNTED(list_bookings_fields)},
  {"list_recordings", "Recordings",
    "Lists finished recordings, newest first. Use unwatched_only for what is still to watch. Use "
    "by_show for one line for each show with its counts.",
    mcp_list_recordings, READS | OPEN_WORLD, COUNTED(list_recordings_fields)},
  {"list_own_media", "Your media",
    "Lists USB sticks and home servers, or the films, music and photos in one folder. With no "
    "place it lists the places.",
    mcp_list_own_media, READS | OPEN_WORLD, COUNTED(list_own_media_fields)},
  {"tv_state", "What the TV shows",
    "Tells what plays on the TV now, if it is paused, and which screen is open. Set picture to "
    "true to also get a picture of the screen. The picture is refused on pages with a PIN, a code "
    "or a password.",
    mcp_tv_state, READS | OPEN_WORLD, COUNTED(tv_state_fields)},
  {"box_status", "Box status",
    "Checks the box: disk space, signal, temperature, network, version, update and problems. Add "
    "settings to read the settings that change_settings can change.",
    mcp_box_status, READS, COUNTED(box_status_fields)},
  {"record_programme", "Record a programme or series",
    "Books a recording. Give a programme_id, or a title to book its next showing. scope \"once\" "
    "records one showing, \"series\" records every episode on that channel, \"when_shown\" waits "
    "for a title that is not in the guide yet. Read the clash field in the answer and tell the "
    "person about it.",
    mcp_record_programme, REPEATS, COUNTED(record_programme_fields)},
  {"record_time_span", "Record a channel between two times",
    "Records one channel from a start time to an end time, whatever is on. Use it for events that "
    "the guide splits or lists wrongly. If the answer is clash, ask the person, then call again "
    "with accept_skips.",
    mcp_record_time_span, 0, COUNTED(record_time_span_fields)},
  {"change_booking", "Change or cancel a booking",
    "Changes one booking from list_bookings. \"cancel\" removes a booking. On one episode of a "
    "series it skips that episode only. On a recording that runs now it stops it and keeps the "
    "part that is recorded. Confirm with the person before you cancel a series.",
    mcp_change_booking, DELETES, COUNTED(change_booking_fields)},
  {"change_recording", "Protect or restore a recording",
    "\"protect\" stops the box from deleting a recording to make room. \"restore\" brings a "
    "recording back from Deleted. To find those, call list_recordings with in_deleted.",
    mcp_change_recording, REPEATS, COUNTED(change_recording_fields)},
  {"delete_recording", "Delete a recording",
    "Moves one recording to Deleted, where it can be restored. Name the recording to the person "
    "and get a yes first.",
    mcp_delete_recording, DELETES | ASKS_PERSON, COUNTED(delete_recording_fields)},
  {"set_reminder", "Remind on the TV",
    "Shows a notice on the TV when a programme starts. It does not record.",
    mcp_set_reminder, REPEATS, COUNTED(set_reminder_fields)},
  {"change_favourites", "Change favourite channels",
    "Adds or removes favourite channels or stations, and keeps the order of the rest.",
    mcp_change_favourites, REPEATS, COUNTED(change_favourites_fields)},
  {"change_settings", "Change settings",
    "Changes everyday settings such as subtitles, the clock and extra recording time. Call "
    "box_status with include settings to see the names and values.",
    mcp_change_settings, REPEATS, COUNTED(change_settings_fields)},
  {"add_stream", "Add a radio station or TV stream",
    "Checks an internet address and adds it to Your streams. Use the direct address of the "
    "stream, not of a web page. Use only addresses that the person gave you or agreed to.",
    mcp_add_stream, OPEN_WORLD, COUNTED(add_stream_fields)},
  {"play_on_tv", "Play on the TV",
    "Plays a channel, recording, own stream or own media on the TV, or opens a built-in game. It "
    "wakes the box and turns on the TV. It replaces what plays now, so use it only when the "
    "person asked for it.",
    mcp_play_on_tv, 0, COUNTED(play_on_tv_fields)},
  {"control_playback", "Pause, skip and volume",
    "Controls what plays now. \"skip\" takes seconds, negative to go back. Volume goes to the TV "
    "over HDMI, in steps. The box cannot read the volume, so ask the person if it is right.",
    mcp_control_playback, 0, COUNTED(control_playback_fields)},
  {"set_power", "Standby, wake and sleep timer",
    "Wakes the box or puts it in standby, together with the TV, or sets the sleep timer. "
    "Recordings go on in standby. If someone uses the TV, a countdown of 60 seconds shows first "
    "and any key on the remote stops it.",
    mcp_set_power, REPEATS, COUNTED(set_power_fields)},
  {"show_message", "Show a message on the TV",
    "Shows a short line of text on the TV for some seconds, with the name of the agent. It does "
    "not wake the box.",
    mcp_show_message, 0, COUNTED(show_message_fields)},
  {"press_key", "Press a remote key",
    "Last resort: presses one key of the remote when no other action does the job. Call tv_state "
    "with a picture before and after. It is refused in Settings, on PIN pages and on questions.",
    mcp_press_key, DELETES, COUNTED(press_key_fields)},
};
#define TOOL_COUNT (sizeof tools / sizeof tools[0])

static cJSON *tool_json(const struct mcp_tool *tool);
static cJSON *schema_json(const struct mcp_tool *tool);
static cJSON *field_json(const struct field *field);
static void add_limits(cJSON *json, const struct field *field);
static cJSON *choices_json(const struct field *field);
static cJSON *annotations_json(const struct mcp_tool *tool);
static int input_refused(const struct mcp_tool *tool, struct mcp_call *call);
static int name_refused(const struct mcp_tool *tool, struct mcp_call *call, const char *name);
static int never_for_agents(const char *name);
static int value_refused(struct mcp_call *call, const struct field *field, const cJSON *value);
static int value_fits(const struct field *field, const cJSON *value);
static int item_fits(const struct field *field, const cJSON *value);
static int is_choice(const struct field *field, const cJSON *value);
static const char *next_choice(const char *at, char *out);
static void rule_of(const struct field *field, char *out, size_t size);
static void choices_rule(const struct field *field, char *out, size_t size);
static const struct field *field_named(const struct mcp_tool *tool, const char *name);
static int whole_number(const cJSON *value);

const struct mcp_tool *mcp_tool_named(const char *name) {
  for (size_t i = 0; i < TOOL_COUNT; i++) {
    if (!strcmp(tools[i].name, name)) return &tools[i];
  }
  return NULL;
}

cJSON *mcp_tools_json(void) {
  cJSON *list = cJSON_CreateArray();
  for (size_t i = 0; i < TOOL_COUNT; i++) cJSON_AddItemToArray(list, tool_json(&tools[i]));
  return list;
}

int mcp_tool_run(const struct mcp_tool *tool, struct mcp_call *call) {
  return input_refused(tool, call) || tool->run(call);
}

int mcp_tool_changes(const struct mcp_tool *tool) {
  return !(tool->flags & READS);
}

const char *mcp_tool_name(const struct mcp_tool *tool) {
  return tool->name;
}

const char *mcp_tool_field(const struct mcp_tool *tool, int index) {
  return index < tool->field_count ? tool->fields[index].name : NULL;
}

static cJSON *tool_json(const struct mcp_tool *tool) {
  cJSON *json = cJSON_CreateObject();
  cJSON_AddStringToObject(json, "name", tool->name);
  cJSON_AddStringToObject(json, "title", tool->title);
  cJSON_AddStringToObject(json, "description", tool->description);
  cJSON_AddItemToObject(json, "inputSchema", schema_json(tool));
  cJSON_AddItemToObject(json, "annotations", annotations_json(tool));
  if (tool->flags & ASKS_PERSON) {
    cJSON *meta = cJSON_AddObjectToObject(json, "_meta");
    cJSON_AddTrueToObject(meta, "anthropic/requiresUserInteraction");
  }
  return json;
}

static cJSON *schema_json(const struct mcp_tool *tool) {
  cJSON *schema = cJSON_CreateObject();
  cJSON_AddStringToObject(schema, "type", "object");
  cJSON *properties = cJSON_AddObjectToObject(schema, "properties");
  cJSON *required = cJSON_CreateArray();
  for (int i = 0; i < tool->field_count; i++) {
    const struct field *field = &tool->fields[i];
    cJSON_AddItemToObject(properties, field->name, field_json(field));
    if (field->required) cJSON_AddItemToArray(required, cJSON_CreateString(field->name));
  }
  if (cJSON_GetArraySize(required)) cJSON_AddItemToObject(schema, "required", required);
  else cJSON_Delete(required);
  cJSON_AddFalseToObject(schema, "additionalProperties");
  return schema;
}

static cJSON *field_json(const struct field *field) {
  static const char *const types[] = {
    [TEXT] = "string", [WHOLE] = "integer", [SWITCH] = "boolean", [CHOICE] = "string",
    [WHOLE_CHOICE] = "integer", [TEXT_LIST] = "array", [CHOICE_LIST] = "array",
  };
  cJSON *json = cJSON_CreateObject();
  cJSON_AddStringToObject(json, "type", types[field->type]);
  add_limits(json, field);
  if (field->usual) cJSON_AddRawToObject(json, "default", field->usual);
  cJSON_AddStringToObject(json, "description", field->description);
  return json;
}

static void add_limits(cJSON *json, const struct field *field) {
  if (field->type == TEXT) {
    cJSON_AddNumberToObject(json, "minLength", field->least);
    cJSON_AddNumberToObject(json, "maxLength", field->most);
  }
  if (field->type == WHOLE) {
    cJSON_AddNumberToObject(json, "minimum", field->least);
    cJSON_AddNumberToObject(json, "maximum", field->most);
  }
  if (field->type == CHOICE || field->type == WHOLE_CHOICE) {
    cJSON_AddItemToObject(json, "enum", choices_json(field));
  }
  if (field->type != TEXT_LIST && field->type != CHOICE_LIST) return;
  cJSON *items = cJSON_AddObjectToObject(json, "items");
  cJSON_AddStringToObject(items, "type", "string");
  if (field->choices) cJSON_AddItemToObject(items, "enum", choices_json(field));
  if (field->least) cJSON_AddNumberToObject(json, "minItems", field->least);
  cJSON_AddNumberToObject(json, "maxItems", field->most);
}

static cJSON *choices_json(const struct field *field) {
  cJSON *list = cJSON_CreateArray();
  char choice[CHOICE_SIZE];
  const char *at = field->choices;
  while ((at = next_choice(at, choice))) {
    cJSON_AddItemToArray(list, field->type == WHOLE_CHOICE ? cJSON_CreateNumber(atoi(choice))
      : cJSON_CreateString(choice));
  }
  return list;
}

static cJSON *annotations_json(const struct mcp_tool *tool) {
  const int reads = (tool->flags & READS) != 0;
  cJSON *json = cJSON_CreateObject();
  cJSON_AddBoolToObject(json, "readOnlyHint", reads);
  if (!reads) {
    cJSON_AddBoolToObject(json, "destructiveHint", tool->flags & DELETES);
    cJSON_AddBoolToObject(json, "idempotentHint", tool->flags & REPEATS);
  }
  cJSON_AddBoolToObject(json, "openWorldHint", tool->flags & OPEN_WORLD);
  return json;
}

static int input_refused(const struct mcp_tool *tool, struct mcp_call *call) {
  const cJSON *item;
  cJSON_ArrayForEach(item, call->input) {
    const struct field *field = field_named(tool, item->string);
    if (!field) return name_refused(tool, call, item->string);
    if (value_refused(call, field, item)) return 1;
  }
  for (int i = 0; i < tool->field_count; i++) {
    if (!tool->fields[i].required || mcp_has(call, tool->fields[i].name)) continue;
    return mcp_refuse_field(call, tool->fields[i].name, "is missing.");
  }
  return 0;
}

static int name_refused(const struct mcp_tool *tool, struct mcp_call *call, const char *name) {
  char shown[SENT_CHARACTERS * 4 + 8];
  char message[RULE_SIZE * 2];
  mcp_text_clean(name, SENT_CHARACTERS, MCP_TEXT_ONE_LINE, shown, sizeof shown);
  if (tool->run == mcp_change_settings && never_for_agents(name)) {
    snprintf(message, sizeof message,
      "Agents cannot change %s. The person can change it in Settings on the TV.", shown);
    return mcp_refuse_with(call, "not_for_agents", message);
  }
  size_t used = (size_t)snprintf(message, sizeof message,
    "There is no field \"%s\". The fields are", shown);
  for (int i = 0; i < tool->field_count && used < sizeof message; i++) {
    used += (size_t)snprintf(message + used, sizeof message - used, "%s %s", i ? "," : "",
      tool->fields[i].name);
  }
  return mcp_refuse_with(call, "bad_input", message);
}

static int never_for_agents(const char *name) {
  static const char *const names[] = {
    "keep_deleted_recordings", "auto_delete_watched", "make_room_for_recordings", "keep_episodes",
    "share_tuners", "share_tuner_count", "dlna_sharing", "app_login", "away_from_home",
    "developer_access",
    "agent_access", "agent_delete", "auto_update", "tv_control", "tv_remote", "follow_tv_standby",
    "standby_after_minutes", "voice_search", "netflix_button", "apps_button", "live_pause_hours",
  };
  for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
    if (!strcmp(names[i], name)) return 1;
  }
  return !strncmp(name, "extra_button_", 13);
}

static int value_refused(struct mcp_call *call, const struct field *field, const cJSON *value) {
  if (value_fits(field, value)) return 0;
  char rule[RULE_SIZE];
  char sent[SENT_CHARACTERS * 4 + 8];
  char message[RULE_SIZE + sizeof sent + 32];
  char *text = cJSON_PrintUnformatted(value);
  rule_of(field, rule, sizeof rule);
  mcp_text_clean(text ? text : "", SENT_CHARACTERS, MCP_TEXT_ONE_LINE, sent, sizeof sent);
  free(text);
  snprintf(message, sizeof message, "%s You sent %s.", rule, sent);
  return mcp_refuse_field(call, field->name, message);
}

static int value_fits(const struct field *field, const cJSON *value) {
  if (field->type != TEXT_LIST && field->type != CHOICE_LIST) return item_fits(field, value);
  const int count = cJSON_GetArraySize(value);
  if (!cJSON_IsArray(value) || count < field->least || count > field->most) return 0;
  const cJSON *item;
  cJSON_ArrayForEach(item, value) if (!item_fits(field, item)) return 0;
  return 1;
}

static int item_fits(const struct field *field, const cJSON *value) {
  if (field->type == SWITCH) return cJSON_IsBool(value);
  if (field->type == WHOLE) {
    return whole_number(value) && value->valueint >= field->least &&
      value->valueint <= field->most;
  }
  if (field->choices) return is_choice(field, value);
  if (!cJSON_IsString(value)) return 0;
  const size_t length = mcp_text_length(value->valuestring);
  if (field->type == TEXT_LIST) return length >= 1 && length <= ITEM_CHARACTERS;
  return length >= (size_t)field->least && length <= (size_t)field->most;
}

static int is_choice(const struct field *field, const cJSON *value) {
  const int number = field->type == WHOLE_CHOICE;
  if (number ? !whole_number(value) : !cJSON_IsString(value)) return 0;
  char choice[CHOICE_SIZE];
  const char *at = field->choices;
  while ((at = next_choice(at, choice))) {
    if (number ? atoi(choice) == value->valueint : !strcmp(choice, value->valuestring)) return 1;
  }
  return 0;
}

static const char *next_choice(const char *at, char *out) {
  if (!*at) return NULL;
  const size_t length = strcspn(at, "|");
  snprintf(out, CHOICE_SIZE, "%.*s", (int)length, at);
  return at + length + (at[length] == '|');
}

static void rule_of(const struct field *field, char *out, size_t size) {
  if (field->type == SWITCH) snprintf(out, size, "must be true or false.");
  else if (field->type == WHOLE) {
    snprintf(out, size, "must be a whole number from %d to %d.", field->least, field->most);
  }
  else if (field->type == TEXT_LIST) {
    snprintf(out, size, "must be a list of at most %d texts.", field->most);
  }
  else if (field->type == TEXT) {
    snprintf(out, size, "must be text of %d to %d characters.", field->least, field->most);
  }
  else choices_rule(field, out, size);
}

static void choices_rule(const struct field *field, char *out, size_t size) {
  char choice[CHOICE_SIZE];
  const char *at = field->choices;
  size_t used = (size_t)snprintf(out, size, "%s",
    field->type == CHOICE_LIST ? "must be a list of" : "must be one of");
  const char *between = " ";
  while (used < size && (at = next_choice(at, choice))) {
    used += (size_t)snprintf(out + used, size - used, "%s%s", between, choice);
    between = ", ";
  }
  if (used < size) snprintf(out + used, size - used, ".");
}

static const struct field *field_named(const struct mcp_tool *tool, const char *name) {
  for (int i = 0; i < tool->field_count; i++) {
    if (!strcmp(tool->fields[i].name, name)) return &tool->fields[i];
  }
  return NULL;
}

static int whole_number(const cJSON *value) {
  return cJSON_IsNumber(value) && value->valuedouble == (double)value->valueint;
}
