#define _GNU_SOURCE
#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include "freetvboxd.h"
#include "apps_tuners.h"
#include "bluetooth.h"
#include "maker_library.h"
#include "monotonic.h"
#include "nexus_sizes.h"
#include "voice.h"
#include "welcome_video.h"
#include "boot_cause.h"
#include "boot_files.h"
#include "recording_state.h"
#include "saved_clock.h"
#include "licence_files.h"
#include "bt_service.h"
#include "chip_watchdog.h"
#include "disk_screen.h"
#include "reset_settings.h"
#include "uninstall.h"
#include "cjson/cJSON.h"
#include "developer_access.h"
#include "tuner_sharing.h"
#include "tvheadend_logins.h"
#include "computer_pairing.h"
#include "crash_note.h"
#include "headphones_experiment.h"
#include "pad_experiment.h"
#include "deleted_api.h"
#include "display.h"
#include "display_output.h"
#include "durable_save.h"
#include "games.h"
#include "guide.h"
#include "channel_scan.h"
#include "signal_check.h"
#include "speed_test.h"
#include "split_recordings.h"
#include "lock_gate.h"
#include "lock_search.h"
#include "ts_errors.h"
#include "guide_grab.h"
#include "http_accept.h"
#include "live_takeback.h"
#include "live_watch.h"
#include "fixed_address.h"
#include "network.h"
#include "next_airing.h"
#include "outside_stream.h"
#include "outside_stream_rules.h"
#include "picture_shape.h"
#include "box_restart.h"
#include "player.h"
#include "player_rescue_thread.h"
#include "player_stopped_message.h"
#include "power_plan.h"
#include "present_programmes.h"
#include "recording_light.h"
#include "recording_pictures.h"
#include "recording_rules.h"
#include "remote.h"
#include "install_hold.h"
#include "record_by_time_api.h"
#include "schedule.h"
#include "stopped_episodes.h"
#include "sensors.h"
#include "box_control.h"
#include "box_name.h"
#include "box_only.h"
#include "channel_heights.h"
#include "ui_title_text.h"
#include "settings.h"
#include "settings_api.h"
#include "settings_lock.h"
#include "settings_screen.h"
#include "timeshift.h"
#include "timeshift_readers.h"
#include "settings.h"
#include "still_there_experiment.h"
#include "nexus_experiment.h"
#include "library.h"
#include "text_field.h"
#include "tvh.h"
#include "vendor_call_log.h"
#include "vendor_player.h"
#include "hidden_channels.h"
#include "media_api.h"
#include "media_helper.h"
#include "media_helper_repair.h"
#include "media_home.h"
#include "media_picture.h"
#include "media_progress.h"
#include "own_stream_logos.h"
#include "own_stream_session.h"
#include "own_stream_engine.h"
#include "agent_access.h"
#include "agent_api.h"
#include "own_streams_api.h"
#include "usb_exfat.h"
#include "parental.h"
#include "parental_api.h"
#include "kids_menu_api.h"
#include "ui_kids_intro_motion.h"
#include "ui_kids.h"
#include "tuner_layout.h"
#include "tv_cec.h"
#include "tailnet.h"
#include "update_window.h"
#include "updates.h"
#include "wifi.h"
#include "wifi_settings.h"

typedef uint32_t word;

int NEXUS_Platform_Init_tagged(void *settings, const void *memory_settings, word version,
  word api_version, word struct_size);
int DTV_frontend_init(void);
word *DTV_frontend_GetTunerModule(int tag);
int DTV_frontend_Tune(word *module);
int DTV_frontend_GetLockStatus(word *module);
int DTV_frontend_GetStrength(word *module);
int DTV_frontend_GetQuality(word *module);
int DTV_frontend_ConnectParserBand(word *module, word parser_band);
int DTV_frontend_EnterStandby(word *module);
int DTV_frontend_ExitStandby(word *module);
int MXL101SF_HY_LockStatus(word *module);
int HY_MXL101SF_HY_setAddInfo(word bus, word demodulator, word tuner);
int MxLWare_API_GetDemodStatus(word item, word *answer);

void NEXUS_Recpump_GetDefaultOpenSettings(void *settings);
void *NEXUS_Recpump_Open(word index, const void *settings);
void NEXUS_Recpump_GetDefaultAddPidChannelSettings(void *settings);
void NEXUS_Recpump_GetSettings(void *pump, void *settings);
int NEXUS_Recpump_SetSettings(void *pump, const void *settings);
int NEXUS_Recpump_AddPidChannel(void *pump, void *pid_channel, const void *settings);
int NEXUS_Recpump_Start(void *pump);
int NEXUS_Recpump_GetDataBuffer(void *pump, const void **buffer, word *size);
int NEXUS_Recpump_DataReadComplete(void *pump, word size);
void NEXUS_Recpump_Stop(void *pump);
void NEXUS_Recpump_RemoveAllPidChannels(void *pump);
void NEXUS_Recpump_Close(void *pump);
int NEXUS_Recpump_GetStatus(void *pump, void *status);
void NEXUS_ParserBand_GetSettings(word parser_band, void *settings);
int NEXUS_ParserBand_SetSettings(word parser_band, const void *settings);
void NEXUS_PidChannel_GetDefaultSettings(void *settings);
void *NEXUS_PidChannel_Open(word parser_band, uint16_t pid, const void *settings);
void NEXUS_PidChannel_Close(void *pid_channel);

#define NEXUS_ANY_ID 0xfefefefeU
#define AUDIO_SWITCH_WAIT_MS 1500
#define RECPUMP_DATA_READY_CALLBACK 1
#define RECPUMP_DATA_BUFFER_SIZE 2
#define RECPUMP_LARGE_BUFFER (12U * 188U * 4096U + 68U)
#define RECPUMP_SMALLEST_BUFFER (64U * 1024U)
#define CALLBACK_WORDS 3
#define RECPUMP_DATA_READY_CONTEXT 2
#define RECPUMP_DATA_READY_PARAM 3
#define STALL_LOG_MS 200
#define TUNER_CONFIG_FILE "/home/hybroad/share/.DTV_frontend_config.cfg"
#define DEMOD_STREAM_LOCK 28
#define DEMOD_LOCKED_WORD 1

#define PORT 9990
#define TUNERS 4
#define LOCK_ATTEMPTS 3
#define TUNER_REST_SWITCH "/tmp/freetvbox-standby-tuners"
#define TUNER_REST_AFTER_MS 60000
#define DEFAULT_BANDWIDTH_MHZ 7
#define TS_PACKET 188
#define SEND_CHUNK (TS_PACKET * 7 * 16)
#define MAX_PIDS 96
#define MAX_PROGRAMS 32
#define DISCOVERY_MS 6000
#define STALL_MS 10000
#define REQUEST_LIMIT 2048
#define RANGE_TEXT 32
#define REQUEST_HEADER_DEADLINE_MS 5000
#define CONNECTION_LIMIT 64
#define CONNECTION_STACK_BYTES (1024 * 1024)
#define LOCAL_CONNECTION_RESERVE 16
#define SEND_TIMEOUT_S 10
#define CLAIM_WAIT_MS 3000
#define GUIDE_GRAB_HANDOVER_MS 10000
#define LIVE_TV_KEEP_MS 15000
#define SIGNAL_SETTLE_MS 500
#define SIGNAL_THOUSANDTHS_PER_PERCENT 10
#define FREETVBOXD_VERSION "1.0.12"
#define AGENTS_DIRECTORY "/tmp/sda1/freetvbox/agents"
#define DEVELOPER_DIRECTORY "/tmp/sda1/freetvbox/ssh"
#define DATA_DIRECTORY "/tmp/sda1/freetvbox"
#define PROGRESS_FILE DATA_DIRECTORY "/progress.txt"
#define MEDIA_PROGRESS_FILE DATA_DIRECTORY "/media-progress.txt"
#define MEDIA_SERVERS_FILE DATA_DIRECTORY "/media-servers.txt"
#define UPDATE_NEXT_DIRECTORY DATA_DIRECTORY "/update/next"
#define PLAYER_RESTARTS_FILE DATA_DIRECTORY "/player-restarts"
#define DELETED_FILE DATA_DIRECTORY "/deleted.txt"
#define PINS_FILE DATA_DIRECTORY "/pinned.txt"
#define DLNA_HIDDEN_FILE DATA_DIRECTORY "/dlna-hidden"
#define APP_LOGIN_PATH "/tvheadend-login"
#define KIDS_MENU_PATH "/kids-menu"
#define KIDS_MENU_ANSWER "{\"error\":\"The kids menu is open on the TV\",\"kids_menu\":true}\n"
#define KIDS_MENU_REFUSAL "The kids menu is open on the TV. Type the Settings PIN"
#define INSTALLING_REFUSAL "Installing Freetvbox. The TV works again when the installer shows Done"
#define COMPUTER_PAIRING_PATH "/computer-pairing"
#define PAIRING_STATE_FILE "/tmp/sda1/freetvbox/ssh/pairing-lockout"
#define AUTHORIZED_KEYS_FILE "/tmp/sda1/freetvbox/alpine/root/.ssh/authorized_keys"
#define DEVELOPER_BODY_LIMIT 8192
#define STREAM_LIST_ATTEMPTS 10
#define STREAM_LIST_WAIT_MS 200
#define RECORD_BY_TIME_PATH "/schedule/by-time"
#define DEVELOPER_KEYS_PATH "/developer/keys"
#define WATCHDOG_DIRECTORY "/tmp/freetvbox-watchdog"

enum slot_state { IDLE, TUNING, STREAMING, CLOSING, LIVE };

static const char *const state_names[] = {"idle", "tuning", "streaming", "closing", "live"};
static const uint16_t psi_pids[] = {0x00, 0x10, 0x11, 0x12, 0x14};
#define PSI_PID_COUNT (sizeof psi_pids / sizeof psi_pids[0])

struct mux {
  void *pump;
  word parser_band;
  unsigned count;
  unsigned opened;
  uint16_t pids[MAX_PIDS];
  void *channels[MAX_PIDS];
  unsigned programs;
  uint16_t pmt_pids[MAX_PROGRAMS];
  unsigned char pmt_seen[MAX_PROGRAMS];
  int pat_seen;
  unsigned char partial[TS_PACKET];
  unsigned partial_size;
  word open_settings[1024];
  word pid_settings[1024];
  word add_settings[1024];
  word pump_settings[1024];
  volatile unsigned callback_counts[3];
  volatile unsigned parser_counts[3];
  word parser_settings[1024];
};

struct slot {
  int tag;
  word *module;
  int state;
  int client;
  word frequency_hz;
  word bandwidth_mhz;
  unsigned long long bytes;
  unsigned pids;
  int last_error;
  int lock_only;
  int kept_for_live;
  int64_t kept_for_recording_until;
  int checking_signal;
  int asked_from_network;
  int has_lock;
  struct ts_errors errors;
  struct present_programmes_reader present_programmes;
  struct mux mux;
};

struct request {
  int lock_only;
  int tuner;
  word frequency_hz;
  word bandwidth_mhz;
};

static struct slot slots[TUNERS];
static freetvboxd_given_up_fn live_given_up;
static pthread_mutex_t slots_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t frontend_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t connections_lock = PTHREAD_MUTEX_INITIALIZER;
static int connections;
static int connections_full;
static char box_mac[18] = "unknown";
static int tuners_ready;
static int tuners_resting;
static int64_t tuners_idle_since_ms;
static struct lock_gate lock_gate;
static int last_strength[TUNERS];
static int last_quality[TUNERS];

static int initialise_hardware(void);
static int platform_result = -1;
static int signal_read_wanted(const struct slot *slot);
static void rest_or_wake_tuners(void);
static int all_tuners_idle(void);
static void rest_tuners_locked(void);
static void wake_tuners_locked(const char *reason);
static void read_box_mac(void);
static int serve(void);
static void handle_client(int client);
static void reply_deleted(int client, const char *method, const char *path);
static void reply_next_airing(int client, const char *method, const char *uuid);
static void reply_media(int client, const char *method, const char *path,
  const char *request_text);
static void serve_media(int client, const char *path, const char *request_text);
static void reply_own_streams(int client, const char *method, const char *path,
  const char *request_text);
static void serve_own_stream(int client, const char *path);
static void send_own_stream_logo(int client, const char *query);
static int64_t seconds_now(void);
static int play_own_stream(const char *id);
static char *read_body(int client, const char *request_text, long limit);
static void play_media(int client, const cJSON *asked);
static void send_media_picture(int client, const cJSON *asked);
static void reply_parental_locked(int client, const char *path);
static void reply_parental(int client, const char *method, const char *request_text);
static void reply_parental_state(int client);
static void change_parental(int client, const char *request_text);
static int parental_pin_refused(int client, struct parental_patch *patch);
static void reply_text_or_error(int client, int status, char *text);
static int parental_subject_locked(const char *kind, const char *uuid);
static int parental_pin_needed_now(void);
static int kids_refuse_phone(const char *kind, const char *uuid);
static void reply_kids_menu(int client, const char *method, const char *path,
  const char *request_text);
static int kids_route(const char *method, const char *path, enum kids_action *action);
static int kids_pin_refused(int client, struct kids_request *request);
static int kids_action_needs_pin(enum kids_action action);
static void run_kids_request(int client, struct kids_request *request);
static int left_kids_for_watching(int client, const char *body);
static int kids_refuses_media(int client);
static int kids_locked_on_tv(void);
static int live_channel_locked(const char *uuid);
static int minute_now(void);
static void reply_text_field(int client, const char *method, const char *request_text);
static void reply_developer(int client, const char *method, const char *path,
  const char *request_text);
static void reply_developer_state(int client, const char *result);
static void reply_json_error(int client, int status, const char *message);
static void add_developer_key(int client, const char *request_text);
static void remove_developer_key(int client, const char *rest);
static char *read_developer_body(int client, const char *request_text);
static void start_connection(int client);
static int enter_connection(int local);
static void leave_connection(void);
static void *stream_worker(void *argument);
static int stream_mux(struct slot *slot);
static int open_stream(struct slot *slot, int *started);
static int tune_and_lock(struct slot *slot);
static int lock_beside_other_tuners(struct slot *slot);
static int lock_alone(struct slot *slot);
static int polls_without_waiting(const struct slot *slot);
static void note_lock(struct slot *slot, int locked);
static void close_mux(struct mux *mux, int started);
static struct slot *claim_slot_for_signal_check(const struct request *request);
static int take_back_signal_check_slot(void);
static int admit_lock_only(int from_network);
static int signal_check_stopped(const struct slot *slot);
static int nobody_waits(int client, int lock_only);
static void read_slot_signal(struct slot *slot, struct freetvboxd_signal *signal);
static int count_errors(struct slot *slot);
static int strength_percent_of(struct slot *slot);
static int tuner_free_for_signal_check(void);
static int slot_free_for_signal_check(const struct slot *slot);
static void note_streaming_readings(void);
static void note_stream_errors(uint32_t frequency_hz, struct ts_errors *errors, const void *data,
  size_t size);
static int reply_signal_groups(int client, const char *method, const char *path);
static int reply_speed_test(int client, const char *method, const char *path);
static struct slot *take_slot_from_guide_grab(const struct request *request);
static int64_t take_tuner_from_outside_stream(const struct request *request, int client,
  struct outside_stream_wait *wait);
static int64_t stop_outside_streams_for_tv(struct outside_stream_wait *wait);
static int64_t stop_outside_streams(enum outside_stream_reason reason, const cJSON *subscriptions,
  struct outside_stream_wait *wait);
static int take_tuner_from_live_tv(const struct request *request, int client);
static void keep_live_slots_for_recording(void);
static int mux_busy_elsewhere(uint32_t frequency_hz);
static int cut_guide_grab_on(uint32_t frequency_hz);
static void end_live_tv_ask(void);
static int client_gone(int client);
static void note_tv_tuners(void);
static int cut_guide_grab_stream(void);
static struct slot *streaming_slot(void);
static void release_kept_slots(void);
static int start_live_slot(struct slot *slot, uint32_t **module);
static int open_pump(struct mux *mux);
static void say(const char *stage, const char *format, ...)
  __attribute__((format(printf, 2, 3)));
static int display_wanted(void);
static int healthy(void);
static const char *health_name(void);
static void describe_stopped_player_json(char *out, size_t size);
static void quoted_box_name(char *out, size_t size);
static void describe_watchdog_json(char *out, size_t size);
static int started_as(const char *path, const char *name);
static int watchdog_crashes(const char *name);
static void reply_update(int client, const char *path);
static void reply_update_revert(int client);
static const char *revert_refusal(enum update_revert answer);
static void reply_update_state(int client);
static void reply_schedule(int client, const char *rest);
static void reply_record_by_time(int client, const char *method, const char *rest,
  const char *request_text);
static void reply_priority_move(int client, const char *query);
static void reply_power(int client, const char *path);
static int read_power_path(const char *path, struct power_request *request);
static void reply_power_state(int client, int changed);
static int answered_without_screen(int client);
static int answered_unfinished(int client, enum box_request_outcome outcome);
static void reply_settings(int client, const char *method, const char *request_text);
static void reply_app_login(int client, const char *method, const char *path);
static void reply_apps_tuners(int client, const char *method, const char *request_text);
static void start_apps_tuners(void);
static enum apps_login_state read_app_password(char *out, size_t size);
static int read_apps_tuners(struct apps_tuner *tuners, int limit);
static cJSON *read_tvheadend_quickly(const char *path, int budget_ms);
static void reply_computer_pairing(int client, const char *method, const char *path,
  const char *request_text);
static void start_computer_pairing(int client, const char *address, const char *request_text);
static void finish_computer_pairing(int client, const char *address, const char *request_text);
static void reply_computer_answer(int client, enum computer_pairing_answer answer, int retry);
static unsigned peer_of(int client, char *text, size_t size);
static void reply_tuner_sharing(int client, const char *path);
static void hide_computer_code(void);
static enum tvheadend_app_action app_login_action(enum logins_route route);
static void reply_settings_values(int client);
static void reply_settings_lock(int client, const char *method, const char *path,
  const char *request_text);
static void reply_settings_lock_state(int client);
static void set_settings_lock(int client, const char *request_text);
static void clear_settings_lock(int client, const char *request_text);
static void turn_settings_lock_off(int client);
static void check_settings_pin(int client, const char *request_text);
static int settings_lock_request_refused(int client, const char *request_text,
  int needs_new_pin, struct settings_lock_request *request);
static int old_pin_refused(int client, struct settings_lock_request *request);
static int pin_check_refused(int client, const char *pin);
static char *pin_check_answer(const char *pin, int *status);
static char *refuse_stream_play(int *status);
static char *refuse_stream_change(const char *id, const char *pin, int *status);
static void change_settings(int client, const char *request_text);
static const char *settings_refusal(enum settings_screen_answer answer);
static int reply_control(int client, const char *method, const char *path,
  const char *request_text);
static void reply_restart(int client);
static void reply_guide_update(int client);
static void reply_channel_scan(int client, const char *method);
static void reply_weak_channels(int client, const char *method, const char *path);
static void reply_scan_state(int client);
static void reply_sleep_timer(int client, const char *method, const char *request_text);
static void reply_reminders(int client, const char *method, const char *path,
  const char *request_text);
static int read_reminder_request(int client, const char *method, const char *path,
  const char *request_text, struct reminder_request *request);
static void run_reminder_request(int client, struct reminder_request *request);
static void reply_favourites(int client, const char *method, const char *request_text);
static int read_favourites_request(int client, int put, const char *request_text,
  struct favourites_request *request);
static void run_favourites_request(int client, struct favourites_request *request);
static void reply_watch(int client, const char *method, const char *request_text);
static void reply_built_json(int client, char *json);
static void reply_agent(int client, int on_agent, const struct agent_api_call *asked);
static void send_agent_screen(int client, const char *caller);
static int run_agent_request(struct agent_request *request, enum ui_agent_answer *answer);
static int64_t clock_for_agents(void);
static void reply_control_refusal(int client, enum box_control_answer answer,
  const char *not_found);

static const struct recording_state_files recording_files = {
  PROGRESS_FILE, DELETED_FILE, DLNA_HIDDEN_FILE, PINS_FILE,
};

int main(int argc, char **argv) {
  if (started_as(argv[0], BT_PROGRAM_NAME)) return bt_service_main(argc, argv);
  if (disk_screen_started_as(argv[0])) return disk_screen_main();
  setvbuf(stdout, NULL, _IONBF, 0);
  setvbuf(stderr, NULL, _IONBF, 0);
  signal(SIGPIPE, SIG_IGN);
  crash_note_start();
  saved_clock_trust_restored(boot_cause_note_box() == BOOT_CAUSE_PLANNED);
  chip_watchdog_note_boot();
  reset_settings_finish(DATA_DIRECTORY, FREETVBOXD_VERSION);
  developer_access_start(DEVELOPER_DIRECTORY, AUTHORIZED_KEYS_FILE);
  agent_access_start(AGENTS_DIRECTORY);
  const struct computer_pairing_hooks pairing_hooks = {ui_pair_request_computer,
    ui_pair_request_confirm, hide_computer_code, developer_access_add_computer,
    display_standing_by, tvheadend_logins_lan_contains, PAIRING_STATE_FILE, 0, NULL, NULL};
  computer_pairing_configure(&pairing_hooks);
  recording_state_start(&recording_files);
  media_progress_use(MEDIA_PROGRESS_FILE);
  media_helper_prepare(DATA_DIRECTORY, UPDATE_NEXT_DIRECTORY);
  media_home_use(MEDIA_SERVERS_FILE);
  if (display_wanted()) usb_exfat_start();
  start_apps_tuners();
  channel_scan_recover();
  ui_pair_set_confirm_handler(computer_pairing_confirmed);
  alarm(90);
  const int initialised = initialise_hardware();
  alarm(0);
  if (initialised) {
    chip_watchdog_stop("exit");
    say("EXIT", "RC=%d", initialised);
    _exit(initialised);
  }
  display_note_hardware_ready();
  boot_cause_start(healthy);
  updates_start(FREETVBOXD_VERSION, display_wanted() ? display_standing_by : NULL,
    settings_auto_update);
  own_stream_engine_use_home(tailnet_home_address);
  media_helper_repair_start(DATA_DIRECTORY, FREETVBOXD_VERSION);
  tailnet_start();
  tvheadend_logins_start(DATA_DIRECTORY, all_tuners_idle);
  licence_files_start();
  if (display_wanted()) recording_pictures_start(&(struct recording_pictures_hooks){
    display_standing_by, display_idle_seconds, all_tuners_idle});
  if (display_wanted()) boot_files_start(healthy);
  split_recordings_start(DATA_DIRECTORY, updates_restart_expected);
  if (display_wanted()) player_rescue_start(PLAYER_RESTARTS_FILE);
  const int served = serve();
  durable_save_flush();
  chip_watchdog_stop("exit");
  say("EXIT", "RC=%d", served);
  _exit(served);
}

static int started_as(const char *path, const char *name) {
  const char *slash = strrchr(path, '/');
  return !strcmp(slash ? slash + 1 : path, name);
}

static void read_signal_for_sensors(int *strength, int *quality, int count) {
  rest_or_wake_tuners();
  for (int i = 0; i < count && i < TUNERS; i++) {
    pthread_mutex_lock(&frontend_lock);
    if (signal_read_wanted(&slots[i])) {
      last_strength[i] = DTV_frontend_GetStrength(slots[i].module);
      last_quality[i] = DTV_frontend_GetQuality(slots[i].module);
    }
    strength[i] = last_strength[i];
    quality[i] = last_quality[i];
    pthread_mutex_unlock(&frontend_lock);
  }
  note_streaming_readings();
}

static void note_streaming_readings(void) {
  for (int i = 0; i < TUNERS; i++) {
    pthread_mutex_lock(&slots_lock);
    const int streaming = slots[i].state == STREAMING || slots[i].state == LIVE;
    const uint32_t frequency_hz = slots[i].frequency_hz;
    pthread_mutex_unlock(&slots_lock);
    if (!streaming || slots[i].checking_signal) continue;
    signal_check_note_reading(frequency_hz, 1,
      last_strength[i] / SIGNAL_THOUSANDTHS_PER_PERCENT);
  }
}

static int signal_read_wanted(const struct slot *slot) {
  if (tuners_resting) return 0;
  pthread_mutex_lock(&slots_lock);
  const int idle = slot->state == IDLE;
  const int can_have_signal = slot->has_lock && slot->state != TUNING;
  pthread_mutex_unlock(&slots_lock);
  return can_have_signal && (!idle || !display_standing_by());
}

static void rest_or_wake_tuners(void) {
  pthread_mutex_lock(&frontend_lock);
  const int64_t now = monotonic_ms();
  const int idle = all_tuners_idle();
  if (!idle) tuners_idle_since_ms = 0;
  else if (!tuners_idle_since_ms) tuners_idle_since_ms = now;
  const int wanted = idle && display_standing_by() && access(TUNER_REST_SWITCH, F_OK) == 0 &&
    now - tuners_idle_since_ms >= TUNER_REST_AFTER_MS;
  if (wanted && !tuners_resting) rest_tuners_locked();
  if (!wanted && tuners_resting) wake_tuners_locked("STANDBY_ENDED");
  pthread_mutex_unlock(&frontend_lock);
}

static int all_tuners_idle(void) {
  pthread_mutex_lock(&slots_lock);
  int idle = 1;
  for (int i = 0; i < TUNERS; i++) idle &= slots[i].state == IDLE && !slots[i].kept_for_live;
  pthread_mutex_unlock(&slots_lock);
  return idle;
}

static void rest_tuners_locked(void) {
  tuners_resting = 1;
  for (int i = 0; i < TUNERS; i++) {
    note_lock(&slots[i], 0);
    say("TUNER_REST", "TUNER=%d RC=%d", slots[i].tag, DTV_frontend_EnterStandby(slots[i].module));
  }
}

static void wake_tuners_locked(const char *reason) {
  if (!tuners_resting) return;
  tuners_resting = 0;
  for (int i = 0; i < TUNERS; i++) {
    say("TUNER_WAKE", "TUNER=%d REASON=%s RC=%d", slots[i].tag, reason,
      DTV_frontend_ExitStandby(slots[i].module));
  }
}

static void read_tuners_for_display(struct ui_tuner *tuners, int count) {
  static unsigned long long previous_bytes[TUNERS];
  static int64_t previous_ms;
  const int64_t now = monotonic_ms();
  const double seconds = previous_ms ? (now - previous_ms) / 1000.0 : 0;
  previous_ms = now;
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < count && i < TUNERS; i++) {
    const struct slot *slot = &slots[i];
    const unsigned long long bytes = slot->bytes;
    const unsigned long long delta = bytes >= previous_bytes[i] ? bytes - previous_bytes[i] : bytes;
    previous_bytes[i] = bytes;
    snprintf(tuners[i].state, sizeof tuners[i].state, "%s", state_names[slot->state]);
    tuners[i].frequency_hz = slot->frequency_hz;
    tuners[i].megabits_per_second = seconds > 0 ? delta * 8 / seconds / 1e6 : 0;
  }
  pthread_mutex_unlock(&slots_lock);
}

static int display_wanted(void) {
  const char *flag = getenv("FREETVBOX_DISPLAY");
  return flag && *flag == '1';
}

int NEXUS_Platform_Init_tagged(void *settings, const void *memory_settings, word version,
  word api_version, word struct_size) {
  int (*real_init)(void *, const void *, word, word, word);
  *(void **)&real_init = dlsym(RTLD_NEXT, "NEXUS_Platform_Init_tagged");
  platform_result = real_init
    ? real_init(settings, memory_settings, version, api_version, struct_size)
    : -1;
  say("MAKER_START", "RC=%d VERSION=%u API=%#x SIZE=%u", platform_result, version, api_version,
    struct_size);
  return platform_result;
}

static int initialise_platform(void) {
  chip_watchdog_note_nexus_opened();
  maker_library_read();
  if (display_wanted()) {
    const int board = display_board_init();
    say("BOARD_INIT", "RC=%d HDCP_DISABLED=%d", board, display_hdcp_disabled());
    if (board) return 10;
    say("PLAYER_START", "RC=%d", player_start());
    say("DISPLAY_START", "RC=%d", display_start(FREETVBOXD_VERSION, read_tuners_for_display));
    wifi_start();
    network_start();
    fixed_address_start();
    return 0;
  }
  int (*const start)(void) = (int (*)(void))(uintptr_t)maker_function("ys_board_init");
  const int asked = start ? start() : -1;
  const int platform = asked ? asked : platform_result;
  say("PLATFORM_INIT", "RC=%d", platform);
  return platform ? 10 : 0;
}

static int initialise_hardware(void) {
  const int platform = initialise_platform();
  if (platform) return platform;
  read_box_mac();
  const int frontend = DTV_frontend_init();
  say("FRONTEND_INIT", "RC=%d", frontend);
  if (frontend) return 11;
  word *modules[TUNERS];
  for (int i = 0; i < TUNERS; i++) {
    slots[i].tag = i + 1;
    slots[i].client = -1;
    modules[i] = slots[i].module = DTV_frontend_GetTunerModule(i + 1);
    if (!slots[i].module) return 12;
  }
  tuner_layout_use(modules, TUNER_CONFIG_FILE, (word)(uintptr_t)MXL101SF_HY_LockStatus);
  for (int i = 0; i < TUNERS; i++) {
    say("TUNER", "TAG=%d PARSER_BAND=%u", i + 1, tuner_layout_parser_band(slots[i].module));
  }
  tuners_ready = 1;
  const struct signal_check_hooks signal_hooks = {tuner_free_for_signal_check,
    sensors_check_now};
  say("SIGNAL_CHECK_START", "RC=%d", signal_check_open(&signal_hooks));
  say("SENSORS_START", "RC=%d", sensors_start(read_signal_for_sensors, display_wanted()));
  return 0;
}

static int open_listener(void) {
  const int listener = socket(AF_INET, SOCK_STREAM, 0);
  if (listener < 0) return -1;
  const int yes = 1;
  setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
  struct sockaddr_in address = {0};
  address.sin_family = AF_INET;
  address.sin_port = htons(PORT);
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  if (bind(listener, (struct sockaddr *)&address, sizeof address) || listen(listener, 16)) {
    close(listener);
    return -1;
  }
  return listener;
}

static int serve(void) {
  const int listener = open_listener();
  if (listener < 0) return 40;
  const struct live_watch_hooks watch_hooks = {parental_pin_needed_now, live_channel_locked};
  live_watch_start(&watch_hooks);
  say("READY", "HTTP=0.0.0.0:%d TUNERS=%d", PORT, TUNERS);
  http_accept_loop(listener, start_connection);
  return 41;
}

static void pause_ms(int ms) {
  struct timespec wait = {ms / 1000, (ms % 1000) * 1000000L};
  nanosleep(&wait, NULL);
}

static int send_all(int client, const void *data, size_t size) {
  const unsigned char *at = data;
  while (size) {
    const ssize_t sent = send(client, at, size, MSG_NOSIGNAL);
    if (sent < 0 && errno == EINTR) continue;
    if (sent <= 0) return -1;
    at += sent;
    size -= (size_t)sent;
  }
  return 0;
}

static void reply(int client, int status, const char *type, const char *body) {
  const char *reason = status == 200 ? "OK" : status == 404 ? "Not Found"
    : status == 403 ? "Forbidden" : status == 400 ? "Bad Request" : status == 409 ? "Conflict"
    : status == 401 ? "Unauthorized" : status == 429 ? "Too Many Requests" : "Service Unavailable";
  char header[256];
  const int length = snprintf(header, sizeof header,
    "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nConnection: close\r\n\r\n",
    status, reason, type, (unsigned)strlen(body));
  send_all(client, header, (size_t)length);
  send_all(client, body, strlen(body));
}

static int read_request(int client, char *buffer, size_t limit) {
  return http_read_headers(client, buffer, limit, REQUEST_HEADER_DEADLINE_MS);
}

static int parse_number(const char **cursor, word *value) {
  char *end = NULL;
  const unsigned long parsed = strtoul(*cursor, &end, 10);
  if (end == *cursor) return -1;
  *value = (word)parsed;
  *cursor = end;
  return 0;
}

static int valid_tuning(const struct request *request) {
  return request->frequency_hz >= 45000000U && request->frequency_hz <= 870000000U &&
    request->frequency_hz % 1000 == 0 && request->bandwidth_mhz >= 6 &&
    request->bandwidth_mhz <= 8;
}

static int parse_tuner_query(const char **cursor, struct request *request) {
  if (**cursor != '?') return 0;
  if (strncmp(*cursor, "?tuner=", 7)) return -1;
  *cursor += 7;
  word tuner = 0;
  if (parse_number(cursor, &tuner) || tuner < 1 || tuner > TUNERS) return -1;
  request->tuner = (int)tuner;
  return 0;
}

static int parse_tuning_path(const char *path, struct request *request) {
  memset(request, 0, sizeof *request);
  const char *cursor = path;
  if (!strncmp(cursor, "/mux/", 5)) cursor += 5;
  else if (!strncmp(cursor, "/lock/", 6)) {
    cursor += 6;
    request->lock_only = 1;
  } else return -1;
  request->bandwidth_mhz = DEFAULT_BANDWIDTH_MHZ;
  if (parse_number(&cursor, &request->frequency_hz)) return -1;
  if (*cursor == '/') {
    cursor++;
    if (parse_number(&cursor, &request->bandwidth_mhz)) return -1;
  }
  if (parse_tuner_query(&cursor, request)) return -1;
  if (*cursor != ' ') return -1;
  return valid_tuning(request) ? 0 : -1;
}

static void read_box_mac(void) {
  FILE *file = fopen("/sys/class/net/eth0/address", "r");
  if (!file) return;
  if (fscanf(file, "%17s", box_mac) != 1) snprintf(box_mac, sizeof box_mac, "unknown");
  fclose(file);
}

static void reply_signal(int client) {
  char body[600];
  size_t used = (size_t)snprintf(body, sizeof body, "{\"tuners\":[");
  for (int i = 0; i < TUNERS; i++) {
    pthread_mutex_lock(&frontend_lock);
    wake_tuners_locked("SIGNAL_CHECK");
    const int strength = DTV_frontend_GetStrength(slots[i].module);
    const int quality = DTV_frontend_GetQuality(slots[i].module);
    pthread_mutex_unlock(&frontend_lock);
    used += (size_t)snprintf(body + used, sizeof body - used,
      "%s{\"tuner\":%d,\"strength\":%d,\"quality\":%d}", i ? "," : "", i + 1, strength, quality);
  }
  snprintf(body + used, sizeof body - used, "]}\n");
  reply(client, 200, "application/json", body);
}

static int reply_signal_groups(int client, const char *method, const char *path) {
  const int start = !strcmp(method, "POST") && !strncmp(path, "/status/check ", 14);
  const int read_only = !strcmp(method, "GET") && !strncmp(path, "/signal/groups ", 15);
  if (!start && !read_only) return 0;
  if (start && !signal_check_start()) {
    reply_json_error(client, 429, "The box checked less than 30 seconds ago");
    return 1;
  }
  char *body = signal_check_describe_json();
  if (body) reply(client, 200, "application/json", body);
  else reply(client, 500, "text/plain", "No memory\n");
  free(body);
  return 1;
}

static int reply_speed_test(int client, const char *method, const char *path) {
  const int start = !strcmp(method, "POST");
  if (strncmp(path, "/internet-speed ", 16) || (!start && strcmp(method, "GET"))) return 0;
  if (start && !speed_test_start()) {
    reply_json_error(client, 429, "The box tested the speed less than a minute ago");
    return 1;
  }
  char body[128];
  speed_test_describe_json(body, sizeof body);
  reply(client, 200, "application/json", body);
  return 1;
}

static void reply_status(int client) {
  char body[6880];
  char box_name[96];
  quoted_box_name(box_name, sizeof box_name);
  size_t used = (size_t)snprintf(body, sizeof body,
    "{\"product\":\"freetvboxd\",\"version\":\"%s\",\"mac\":\"%s\",\"box_name\":%s,"
    "\"tuners\":[", FREETVBOXD_VERSION, box_mac, box_name);
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < TUNERS; i++) {
    const struct slot *slot = &slots[i];
    used += (size_t)snprintf(body + used, sizeof body - used,
      "%s{\"tuner\":%d,\"state\":\"%s\",\"frequency\":%u,\"bytes\":%llu,\"pids\":%u,"
      "\"last_error\":%d}", i ? "," : "", slot->tag, state_names[slot->state],
      slot->frequency_hz, slot->bytes, slot->pids, slot->last_error);
  }
  pthread_mutex_unlock(&slots_lock);
  char player[1280] = "null";
  if (display_wanted()) player_describe_json(player, sizeof player);
  char wifi[192];
  wifi_describe_json(wifi, sizeof wifi);
  char developer[120];
  developer_access_status_json(developer, sizeof developer);
  char sensors[1400];
  sensors_describe_json(sensors, sizeof sensors);
  char update[400];
  updates_describe_json(update, sizeof update);
  char watchdog[120];
  describe_watchdog_json(watchdog, sizeof watchdog);
  char chip_watchdog[240];
  chip_watchdog_describe_json(chip_watchdog, sizeof chip_watchdog);
  char bluetooth[160];
  bluetooth_status_json(bluetooth, sizeof bluetooth);
  char voice[96];
  voice_status_json(voice, sizeof voice);
  char tailnet[600];
  tailnet_status_json(tailnet, sizeof tailnet);
  char welcome[96];
  welcome_video_status_json(display_welcome_page_showing(), welcome, sizeof welcome);
  char output[480] = "null";
  if (display_wanted()) display_output_describe_json(output, sizeof output);
  char picture[240] = "null";
  if (display_wanted()) picture_shape_describe_json(picture, sizeof picture);
  char game[GAME_STATUS_TEXT] = "null";
  if (display_wanted()) games_describe_json(game, sizeof game);
  char stopped_player[360];
  describe_stopped_player_json(stopped_player, sizeof stopped_player);
  static const char *const filters[] = {"all", "hd", "sd"};
  const enum ui_channel_filter filter = settings_channel_filter();
  snprintf(body + used, sizeof body - used,
    "],\"player\":%s,\"wifi\":%s,\"standby\":%d,\"developer\":%s,\"sensors\":%s,"
    "\"settings\":{\"channel_filter\":\"%s\",\"clock\":\"%s\",\"start_early\":%d,"
    "\"finish_late\":%d,\"keep_episodes\":%d,\"watch_channels\":\"%s\","
    "\"favourites_only\":%s,\"favourites_only_radio\":%s},"
    "\"health\":\"%s\",\"player_loop\":\"%s\",\"player_stopped\":%s,"
    "\"ui_loop\":\"%s\",\"update\":%s,\"watchdog\":%s,\"chip_watchdog\":%s,"
    "\"bluetooth\":%s,\"voice\":%s,"
    "\"tailnet\":%s,\"display\":%s,\"picture\":%s,\"game\":%s,\"welcome\":%s}\n",
    player, wifi, display_standing_by(), developer, sensors,
    filter < UI_CHANNEL_FILTER_COUNT ? filters[filter] : filters[0],
    settings_clock_24_hour() ? "24" : "12", settings_start_early(), settings_finish_late(),
    settings_keep_episodes(), recording_rules_channels_name(settings_watch_channels()),
    settings_favourites_only() ? "true" : "false",
    settings_radio_favourites_only() ? "true" : "false",
    health_name(), vendor_stopped_for_good() ? "stalled" : "ok", stopped_player,
    display_wanted() ? display_ui_loop_state() : "off", update, watchdog,
    chip_watchdog, bluetooth, voice, tailnet, output, picture, game, welcome);
  reply(client, 200, "application/json", body);
}

static void quoted_box_name(char *out, size_t size) {
  char title[UI_TITLE_TEXT_BYTES];
  box_name_title(title, sizeof title);
  cJSON *name = cJSON_CreateString(title);
  char *quoted = name ? cJSON_PrintUnformatted(name) : NULL;
  snprintf(out, size, "%s", quoted ? quoted : "\"" UI_TITLE_FALLBACK_NAME "\"");
  cJSON_free(quoted);
  cJSON_Delete(name);
}

static const char *health_name(void) {
  if (healthy()) return "ok";
  return vendor_stopped_for_good() ? "player_stalled" : "starting";
}

static void describe_stopped_player_json(char *out, size_t size) {
  struct player_stopped_words words = {.now = time(NULL),
    .clock_24_hour = settings_clock_24_hour(), .seconds_left = PLAYER_STOPPED_SOON};
  player_rescue_copy(&words.view);
  player_stopped_describe_json(&words, out, size);
}

static int healthy(void) {
  return tuners_ready && (!display_wanted() || display_ui_alive()) && !vendor_stopped_for_good();
}

static void describe_watchdog_json(char *out, size_t size) {
  static const char *const names[] = {"freetvboxd", "freetvbox-web", "tvheadend"};
  size_t used = (size_t)snprintf(out, size, "{");
  for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
    used += (size_t)snprintf(out + used, size - used, "%s\"%s\":%d", i ? "," : "", names[i],
      watchdog_crashes(names[i]));
  }
  snprintf(out + used, size - used, "}");
}

static int watchdog_crashes(const char *name) {
  char path[96];
  snprintf(path, sizeof path, "%s/%s.crashes", WATCHDOG_DIRECTORY, name);
  FILE *file = fopen(path, "r");
  if (!file) return 0;
  int crashes = 0;
  if (fscanf(file, "%d", &crashes) != 1) crashes = 0;
  fclose(file);
  return crashes;
}

static void reply_update(int client, const char *path) {
  if (!strncmp(path, "/update/revert ", 15) && kids_locked_on_tv()) {
    reply_json_error(client, 403, KIDS_MENU_REFUSAL);
    return;
  }
  if (!strncmp(path, "/update/revert ", 15)) {
    reply_update_revert(client);
    return;
  }
  if (!strncmp(path, "/update/check ", 14)) updates_check_now();
  else if (!strncmp(path, "/update/install ", 16)) updates_install_now();
  else if (strncmp(path, "/update ", 8)) {
    reply(client, 404, "text/plain",
      "Use /update, /update/check, /update/install or /update/revert\n");
    return;
  }
  reply_update_state(client);
}

static void reply_update_revert(int client) {
  const char *refusal = revert_refusal(updates_revert_now());
  if (refusal) reply_json_error(client, 409, refusal);
  else reply_update_state(client);
}

static const char *revert_refusal(enum update_revert answer) {
  if (answer == UPDATE_REVERT_NO_PREVIOUS) return "No previous version to restore";
  if (answer == UPDATE_REVERT_INSTALLING) return "An update is installing";
  return NULL;
}

static void reply_update_state(int client) {
  char update[400];
  updates_describe_json(update, sizeof update);
  char body[sizeof update + 2];
  snprintf(body, sizeof body, "%s\n", update);
  reply(client, 200, "application/json", body);
}

static void reply_network(int client) {
  char body[800];
  network_describe_json(body, sizeof body);
  reply(client, 200, "application/json", body);
}

static void reply_wifi_scan(int client) {
  wifi_scan_start();
  char *json = wifi_scan_json();
  if (json) reply(client, 200, "application/json", json);
  else reply(client, 503, "text/plain", "Out of memory\n");
  free(json);
}

static int tv_volume_code_of(const char *name) {
  if (!strcmp(name, "volup")) return TV_CEC_VOLUME_UP;
  if (!strcmp(name, "voldown")) return TV_CEC_VOLUME_DOWN;
  return strcmp(name, "mute") ? -1 : TV_CEC_MUTE;
}

static void reply_key(int client, const char *path) {
  if (display_install_holding()) {
    reply(client, 409, "text/plain", INSTALLING_REFUSAL "\n");
    return;
  }
  char name[16] = {0};
  sscanf(path, "/key/%15[a-z0-9]", name);
  const int tv_volume_code = tv_volume_code_of(name);
  if (tv_volume_code >= 0) {
    display_note_use();
    if (tv_cec_press_tv_key((uint8_t)tv_volume_code)) {
      reply(client, 503, "text/plain", "TV volume unavailable\n");
      return;
    }
    reply(client, 200, "text/plain", "OK\n");
    return;
  }
  if (!display_wanted()) {
    reply(client, 409, "text/plain", "No TV screen on this box\n");
    return;
  }
  unsigned code = 0;
  const int raw_code = sscanf(path, "/key/0x%x", &code) == 1;
  if (!raw_code && uninstall_flow_open()) {
    reply(client, 409, "text/plain", "Uninstall pages take keys from the remote only\n");
    return;
  }
  if (raw_code) {
    remote_push_code(code);
    reply(client, 200, "text/plain", "OK\n");
    return;
  }
  if (remote_push_key_name(name)) {
    reply(client, 404, "text/plain", "Unknown key name\n");
    return;
  }
  reply(client, 200, "text/plain", "OK\n");
}

static void reply_install_hold(int client, const char *action) {
  if (!strncmp(action, "beat ", 5)) {
    const int held = !install_hold_beat(INSTALL_HOLD_FILE, monotonic_ms());
    reply(client, held ? 200 : 404, "application/json",
      held ? "{\"held\":true}\n" : "{\"held\":false}\n");
    return;
  }
  if (!strncmp(action, "done ", 5)) {
    const int cleared = !install_hold_clear(INSTALL_HOLD_FILE);
    if (cleared) say("INSTALL_HOLD", "DONE");
    reply(client, cleared ? 200 : 503, "application/json",
      cleared ? "{\"held\":false}\n" : "{\"error\":\"The flag could not be removed\"}\n");
    return;
  }
  if (!strncmp(action, "stopped ", 8)) {
    const int noted = !install_hold_stop(INSTALL_HOLD_FILE);
    if (noted) say("INSTALL_HOLD", "STOPPED");
    reply(client, noted ? 200 : 404, "application/json", "{\"held\":false}\n");
    return;
  }
  reply(client, 404, "text/plain", "Use /install-hold/beat, /install-hold/stopped or "
    "/install-hold/done\n");
}

static void reply_power(int client, const char *path) {
  if (answered_without_screen(client)) return;
  if (!strncmp(path, "/power ", 7)) {
    reply_power_state(client, 0);
    return;
  }
  struct power_request request;
  if (read_power_path(path, &request)) {
    reply_json_error(client, 404, "Use /power, /power/wake?tv=0|1 or /power/standby?tv=0|1");
    return;
  }
  int changed = 0;
  const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_POWER, &request, NULL,
    &changed);
  if (!answered_unfinished(client, outcome)) reply_power_state(client, changed);
}

static int read_power_path(const char *path, struct power_request *request) {
  const char *rest;
  if (!strncmp(path, "/power/wake", 11)) {
    request->wanted = POWER_WANTED_ON;
    rest = path + 11;
  }
  else if (!strncmp(path, "/power/standby", 14)) {
    request->wanted = POWER_WANTED_STANDBY;
    rest = path + 14;
  }
  else return 1;
  request->tv_wanted = 1;
  if (*rest == ' ') return 0;
  if (strncmp(rest, "?tv=", 4) || (rest[4] != '0' && rest[4] != '1') || rest[5] != ' ') return 1;
  request->tv_wanted = rest[4] == '1';
  return 0;
}

static void reply_power_state(int client, int changed) {
  char body[64];
  snprintf(body, sizeof body, "{\"state\":\"%s\",\"changed\":%s}\n",
    power_state_name(display_standing_by()), changed ? "true" : "false");
  reply(client, 200, "application/json", body);
}

static void reply_settings(int client, const char *method, const char *request_text) {
  if (answered_without_screen(client)) return;
  if (!strcmp(method, "GET")) reply_settings_values(client);
  else if (!strcmp(method, "PATCH")) change_settings(client, request_text);
  else reply_json_error(client, 404, "Use GET /settings or PATCH /settings");
}

static void reply_app_login(int client, const char *method, const char *path) {
  const enum logins_route route = logins_route_of(method, path);
  if (route == LOGINS_ROUTE_NONE) {
    reply_json_error(client, 404, "Use GET, POST or DELETE " APP_LOGIN_PATH
      ", or POST " APP_LOGIN_PATH "/reset");
    return;
  }
  const enum tvheadend_app_action action = app_login_action(route);
  if (action != TVHEADEND_APP_NO_ACTION && tvheadend_logins_apply(action)) {
    reply_json_error(client, 503, "The TV service did not take the change. Try again in a minute");
    return;
  }
  char *json = tvheadend_logins_json();
  if (json) reply(client, 200, "application/json", json);
  else reply_json_error(client, 503, "Out of memory");
  free(json);
}

static void reply_tuner_sharing(int client, const char *path) {
  char name[UI_TITLE_TEXT_BYTES];
  box_name_network(name, sizeof name);
  const unsigned peer = tuner_sharing_peer_of(path);
  const struct tuner_sharing_state state = {settings_share_tuners(),
    settings_share_tuner_count(), computer_pairing_allowed_peer(peer, 0), name, box_mac};
  char *json = tuner_sharing_json(&state);
  if (json) reply(client, 200, "application/json", json);
  else reply_json_error(client, 503, "Out of memory");
  free(json);
}

static void reply_apps_tuners(int client, const char *method, const char *request_text) {
  char address[INET_ADDRSTRLEN] = "";
  const unsigned peer = peer_of(client, address, sizeof address);
  size_t size = 0;
  char *response = apps_tuners_answer(method, request_text, peer, box_only_client(client), &size);
  if (!response) {
    reply_json_error(client, 503, "Out of memory");
    return;
  }
  struct timeval timeout = {SEND_TIMEOUT_S, 0};
  setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
  send_all(client, response, size);
  free(response);
}

static void start_apps_tuners(void) {
  const struct apps_tuners_hooks hooks = {computer_pairing_allowed_peer, read_app_password,
    read_apps_tuners, channel_heights_of, read_tvheadend_quickly, monotonic_ms, FREETVBOXD_VERSION};
  apps_tuners_configure(&hooks);
}

static enum apps_login_state read_app_password(char *out, size_t size) {
  struct tvheadend_app_view view;
  tvheadend_logins_view(&view);
  const int on = (view.state == TVHEADEND_APP_ON || view.state == TVHEADEND_APP_CHANGED) &&
    view.password[0];
  const int changing = view.state == TVHEADEND_APP_WORKING || view.state == TVHEADEND_APP_FAILED;
  snprintf(out, size, "%s", on ? view.password : "");
  apps_tuners_wipe(&view, sizeof view);
  if (changing) return APPS_LOGIN_CHANGING;
  return on ? APPS_LOGIN_ON : APPS_LOGIN_OFF;
}

static int read_apps_tuners(struct apps_tuner *tuners, int limit) {
  const int count = limit < TUNERS ? limit : TUNERS;
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < count; i++) {
    const struct slot *slot = &slots[i];
    tuners[i].tuner = slot->tag;
    tuners[i].frequency_hz = slot->frequency_hz;
    tuners[i].holder = slot->state == IDLE ? APPS_TUNER_FREE
      : slot->client < 0 ? APPS_TUNER_TV : APPS_TUNER_TVHEADEND;
  }
  pthread_mutex_unlock(&slots_lock);
  return count;
}

static cJSON *read_tvheadend_quickly(const char *path, int budget_ms) {
  return tvh_get_json_within(path, budget_ms, APPS_TUNERS_FETCH_BYTES);
}

static void reply_computer_pairing(int client, const char *method, const char *path,
  const char *request_text) {
  char address[INET_ADDRSTRLEN] = "";
  const unsigned peer = peer_of(client, address, sizeof address);
  if (!computer_pairing_allowed_peer(peer, box_only_client(client))) {
    reply_json_error(client, 403, "Pair a computer from the home network");
    return;
  }
  if (!computer_pairing_headers_ok(request_text)) {
    reply_json_error(client, 415, "Send JSON from the Freetvbox installer");
    return;
  }
  if (strcmp(method, "POST")) {
    reply_json_error(client, 404, "Use POST " COMPUTER_PAIRING_PATH "/start or POST "
      COMPUTER_PAIRING_PATH);
    return;
  }
  if (!strncmp(path, COMPUTER_PAIRING_PATH "/start ", strlen(COMPUTER_PAIRING_PATH) + 7)) {
    start_computer_pairing(client, address, request_text);
  } else if (!strncmp(path, COMPUTER_PAIRING_PATH " ", strlen(COMPUTER_PAIRING_PATH) + 1)) {
    finish_computer_pairing(client, address, request_text);
  } else {
    reply_json_error(client, 404, "Use POST " COMPUTER_PAIRING_PATH "/start or POST "
      COMPUTER_PAIRING_PATH);
  }
}

static void start_computer_pairing(int client, const char *address, const char *request_text) {
  if (answered_without_screen(client)) return;
  char *body = read_developer_body(client, request_text);
  cJSON *json = body ? cJSON_Parse(body) : NULL;
  free(body);
  const cJSON *name = cJSON_GetObjectItem(json, "name");
  int retry = 0;
  const enum computer_pairing_answer answer = computer_pairing_start(
    cJSON_IsString(name) ? name->valuestring : "", address, &retry);
  cJSON_Delete(json);
  reply_computer_answer(client, answer, retry);
}

static void finish_computer_pairing(int client, const char *address, const char *request_text) {
  if (answered_without_screen(client)) return;
  char *body = read_developer_body(client, request_text);
  cJSON *json = body ? cJSON_Parse(body) : NULL;
  if (body) memset(body, 0, strlen(body));
  free(body);
  const cJSON *code = cJSON_GetObjectItem(json, "code");
  const cJSON *key = cJSON_GetObjectItem(json, "key");
  const cJSON *name = cJSON_GetObjectItem(json, "name");
  int retry = 0;
  const enum computer_pairing_answer answer = cJSON_IsString(code) && cJSON_IsString(key)
    ? computer_pairing_finish(code->valuestring, key->valuestring,
      cJSON_IsString(name) ? name->valuestring : "", address, &retry)
    : COMPUTER_PAIRING_BAD_KEY;
  cJSON_Delete(json);
  reply_computer_answer(client, answer, retry);
}

static void reply_computer_answer(int client, enum computer_pairing_answer answer, int retry) {
  char text[96];
  if (answer == COMPUTER_PAIRING_SHOWN) {
    snprintf(text, sizeof text, "{\"expires_in\":%d}\n", COMPUTER_PAIRING_SECONDS);
    reply(client, 202, "application/json", text);
  } else if (answer == COMPUTER_PAIRING_ADDED || answer == COMPUTER_PAIRING_ALREADY_ADDED) {
    reply(client, 200, "application/json", answer == COMPUTER_PAIRING_ADDED
      ? "{\"result\":\"added\"}\n" : "{\"result\":\"already_added\"}\n");
  } else if (answer == COMPUTER_PAIRING_STANDBY) {
    reply_json_error(client, 409,
      "The box is in standby. Turn it on with the remote, then try again");
  } else if (answer == COMPUTER_PAIRING_DECLINED) {
    reply_json_error(client, 403, "The computer was not added on the TV");
  } else if (answer == COMPUTER_PAIRING_TOO_SOON) {
    reply_json_error(client, 429, "A code is already on the TV");
  } else if (answer == COMPUTER_PAIRING_LOCKED ||
    (answer == COMPUTER_PAIRING_WRONG_CODE && retry)) {
    snprintf(text, sizeof text, "{\"error\":\"Too many tries. Try again in a few minutes\","
      "\"retry_after\":%d}\n", retry);
    reply(client, 429, "application/json", text);
  } else if (answer == COMPUTER_PAIRING_WRONG_CODE) {
    reply_json_error(client, 401, "That code is not right");
  } else if (answer == COMPUTER_PAIRING_NO_CODE) {
    reply_json_error(client, 409, "No code is waiting. Ask for a new code");
  } else if (answer == COMPUTER_PAIRING_BAD_KEY) {
    reply_json_error(client, 400, "Send a code and one SSH public key");
  } else reply_json_error(client, 503, "The key could not be saved on the box");
}

static unsigned peer_of(int client, char *text, size_t size) {
  struct sockaddr_in peer = {0};
  socklen_t peer_size = sizeof peer;
  if (getpeername(client, (struct sockaddr *)&peer, &peer_size) || peer.sin_family != AF_INET) {
    return 0;
  }
  inet_ntop(AF_INET, &peer.sin_addr, text, (socklen_t)size);
  return ntohl(peer.sin_addr.s_addr);
}

static void hide_computer_code(void) {
  ui_pair_request(NULL);
}

static enum tvheadend_app_action app_login_action(enum logins_route route) {
  if (route == LOGINS_ROUTE_TURN_ON) return TVHEADEND_APP_TURN_ON;
  if (route == LOGINS_ROUTE_RESET) return TVHEADEND_APP_RESET;
  return route == LOGINS_ROUTE_TURN_OFF ? TVHEADEND_APP_TURN_OFF : TVHEADEND_APP_NO_ACTION;
}

static void reply_settings_lock(int client, const char *method, const char *path,
  const char *request_text) {
  if (answered_without_screen(client)) return;
  const int on_lock = !strncmp(path, "/settings-lock ", 15);
  const int on_off = !strncmp(path, "/settings-lock/off ", 19);
  const int on_check = !strncmp(path, "/settings-lock/check ", 21);
  if (on_lock && !strcmp(method, "GET")) reply_settings_lock_state(client);
  else if (on_lock && !strcmp(method, "PUT")) set_settings_lock(client, request_text);
  else if (on_lock && !strcmp(method, "DELETE")) clear_settings_lock(client, request_text);
  else if (on_off && !strcmp(method, "POST")) turn_settings_lock_off(client);
  else if (on_check && !strcmp(method, "POST")) check_settings_pin(client, request_text);
  else {
    reply_json_error(client, 404,
      "Use GET, PUT or DELETE /settings-lock, or POST /settings-lock/off or /check");
  }
}

static void reply_settings_lock_state(int client) {
  struct settings_lock_state state;
  settings_lock_state(settings_lock_clock(), &state);
  char body[96];
  snprintf(body, sizeof body, "{\"on\":%s,\"wait_seconds\":%d,\"pin_id\":\"%s\"}\n",
    state.on ? "true" : "false", state.wait_seconds, state.pin_id);
  reply(client, 200, "application/json", body);
}

static void set_settings_lock(int client, const char *request_text) {
  struct settings_lock_request request;
  if (settings_lock_request_refused(client, request_text, 1, &request)) return;
  const int failed = settings_lock_set(request.pin);
  settings_lock_request_wipe(&request);
  if (failed) {
    reply_json_error(client, 503, "Could not save the PIN");
    return;
  }
  printf("FREETVBOXD SETTINGS_LOCK ON BY=api\n");
  reply_settings_lock_state(client);
}

static void clear_settings_lock(int client, const char *request_text) {
  struct settings_lock_request request;
  if (settings_lock_request_refused(client, request_text, 0, &request)) return;
  settings_lock_request_wipe(&request);
  turn_settings_lock_off(client);
}

static void check_settings_pin(int client, const char *request_text) {
  struct settings_lock_request request;
  if (settings_lock_request_refused(client, request_text, 0, &request)) return;
  settings_lock_request_wipe(&request);
  reply_settings_lock_state(client);
}

static void turn_settings_lock_off(int client) {
  if (settings_lock_clear()) {
    reply_json_error(client, 503, "Could not turn the lock off");
    return;
  }
  printf("FREETVBOXD SETTINGS_LOCK OFF BY=api\n");
  reply_settings_lock_state(client);
}

static int settings_lock_request_refused(int client, const char *request_text,
  int needs_new_pin, struct settings_lock_request *request) {
  char *body = read_developer_body(client, request_text);
  char problem[200];
  const int unreadable = settings_lock_request_read(body, needs_new_pin, request, problem,
    sizeof problem);
  if (body) memset(body, 0, strlen(body));
  free(body);
  if (unreadable) {
    reply_json_error(client, 400, problem);
    return 1;
  }
  if (!old_pin_refused(client, request)) return 0;
  settings_lock_request_wipe(request);
  return 1;
}

static int old_pin_refused(int client, struct settings_lock_request *request) {
  struct settings_lock_state lock;
  settings_lock_state(settings_lock_clock(), &lock);
  const enum settings_lock_gate gate = settings_lock_request_gate(request, lock.on);
  if (gate == SETTINGS_LOCK_GATE_OPEN) return 0;
  if (gate == SETTINGS_LOCK_GATE_NEEDS_OLD_PIN) {
    reply_text_or_error(client, 403, parental_api_pin_error("Type the current Settings PIN",
      lock.wait_seconds));
    return 1;
  }
  return pin_check_refused(client, request->old_pin);
}

static void reply_settings_values(int client) {
  struct settings_values values;
  settings_screen_values(&values);
  char *json = settings_api_json(&values);
  if (json) reply(client, 200, "application/json", json);
  else reply_json_error(client, 503, "Out of memory");
  free(json);
}

static void change_settings(int client, const char *request_text) {
  char *body = read_developer_body(client, request_text);
  struct settings_patch patch;
  char problem[200];
  const enum settings_patch_answer answer = settings_patch_read(body, &patch, problem,
    sizeof problem);
  free(body);
  if (answer != SETTINGS_PATCH_OK) {
    reply_json_error(client, answer == SETTINGS_PATCH_TV_ONLY ? 403 : 400, problem);
    return;
  }
  int applied = 0;
  const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_SETTINGS, &patch,
    NULL, &applied);
  if (answered_unfinished(client, outcome)) return;
  const char *refusal = settings_refusal(applied);
  if (refusal) reply_json_error(client, 409, refusal);
  else reply_settings_values(client);
}

static const char *settings_refusal(enum settings_screen_answer answer) {
  if (answer == SETTINGS_SCREEN_NO_FAVOURITES) return "Add a favourite channel first";
  if (answer == SETTINGS_SCREEN_NO_TITLE_NAME) return "Send a menu_title_name for a custom title";
  return NULL;
}

static int reply_control(int client, const char *method, const char *path,
  const char *request_text) {
  const int restart = !strncmp(path, "/restart ", 9);
  const int guide_update = !strncmp(path, "/guide/update ", 14);
  const int sleep_timer = !strncmp(path, "/sleep-timer ", 13);
  const int reminders = !strncmp(path, "/reminders", 10) && (path[10] == ' ' || path[10] == '/');
  const int favourites = !strncmp(path, "/favourites ", 12);
  const int watch = !strncmp(path, "/watch ", 7);
  const int channel_scan = !strncmp(path, "/channels/scan ", 15);
  const int weak_channels = !strncmp(path, "/channels/weak/", 15);
  const int known = restart || guide_update || sleep_timer || reminders || favourites || watch ||
    channel_scan || weak_channels;
  if (!known) return 0;
  if (answered_without_screen(client)) return 1;
  const int get = !strcmp(method, "GET");
  if (restart && get) reply_restart(client);
  else if (guide_update && get) reply_guide_update(client);
  else if (sleep_timer) reply_sleep_timer(client, method, request_text);
  else if (reminders) reply_reminders(client, method, path, request_text);
  else if (favourites) reply_favourites(client, method, request_text);
  else if (watch) reply_watch(client, method, request_text);
  else if (channel_scan) reply_channel_scan(client, method);
  else if (weak_channels) reply_weak_channels(client, method, path + 15);
  else reply_json_error(client, 404, "Use GET /restart or GET /guide/update");
  return 1;
}

static void reply_restart(int client) {
  int answer = 0;
  const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_RESTART, NULL, NULL,
    &answer);
  if (answered_unfinished(client, outcome)) return;
  if (answer != BOX_CONTROL_OK) reply_control_refusal(client, answer, "");
  else reply(client, 200, "application/json", "{\"restarting\":true}\n");
}

static void reply_guide_update(int client) {
  guide_update_now();
  reply(client, 200, "application/json", "{\"updating\":true}\n");
}

static void reply_channel_scan(int client, const char *method) {
  const int start = !strcmp(method, "POST");
  if (!start && strcmp(method, "GET")) {
    reply_json_error(client, 400, "Use GET or POST /channels/scan");
    return;
  }
  if (start && channel_scan_start() == UI_CHANNEL_SCAN_ALREADY_RUNNING) {
    reply_json_error(client, 409, "A channel scan is already running");
    return;
  }
  reply_scan_state(client);
}

static void reply_weak_channels(int client, const char *method, const char *path) {
  unsigned frequency_hz = 0;
  const int check = sscanf(path, "check?frequency=%u ", &frequency_hz) == 1;
  const int add = !check && sscanf(path, "add?frequency=%u ", &frequency_hz) == 1;
  if (strcmp(method, "POST") || (!check && !add)) {
    reply_json_error(client, 400, "Use POST /channels/weak/check?frequency=<hz> or "
      "/channels/weak/add?frequency=<hz>");
    return;
  }
  const enum ui_channel_scan_refusal answer = check
    ? channel_scan_check_again(frequency_hz)
    : channel_scan_add_anyway(frequency_hz);
  if (answer == UI_CHANNEL_SCAN_NOT_WEAK) {
    reply_json_error(client, 404, "This frequency is not in the weak channels list");
  } else if (answer == UI_CHANNEL_SCAN_ALREADY_RUNNING) {
    reply_json_error(client, 409, "A channel scan is already running");
  } else {
    reply_scan_state(client);
  }
}

static void reply_scan_state(int client) {
  char *json = channel_scan_describe_json();
  if (json) reply(client, 200, "application/json", json);
  else reply_json_error(client, 503, "No scan state");
  free(json);
}

static void reply_sleep_timer(int client, const char *method, const char *request_text) {
  struct sleep_request request = {BOX_CONTROL_READ, 0};
  if (!strcmp(method, "DELETE")) request.action = BOX_CONTROL_CLEAR;
  else if (!strcmp(method, "POST")) {
    char *body = read_developer_body(client, request_text);
    const int bad = box_control_read_sleep(body, &request.minutes);
    free(body);
    if (bad) {
      reply_json_error(client, 400, "Send minutes of 30, 60, 90 or 120");
      return;
    }
    request.action = BOX_CONTROL_SET;
  }
  else if (strcmp(method, "GET")) {
    reply_json_error(client, 404, "Use GET, POST or DELETE /sleep-timer");
    return;
  }
  struct sleep_state state = {0, 0};
  int answer = 0;
  const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_SLEEP_TIMER, &request,
    &state, &answer);
  if (answered_unfinished(client, outcome)) return;
  if (answer == BOX_CONTROL_OK) reply_built_json(client, box_control_sleep_json(&state));
  else reply_control_refusal(client, answer, "");
}

static void reply_reminders(int client, const char *method, const char *path,
  const char *request_text) {
  struct reminder_request *request = calloc(1, sizeof *request);
  struct ui_reminder *list = calloc(UI_REMINDER_LIMIT, sizeof *list);
  if (!request || !list) reply_json_error(client, 503, "Out of memory");
  else if (!read_reminder_request(client, method, path, request_text, request)) {
    request->list = list;
    run_reminder_request(client, request);
  }
  free(list);
  free(request);
}

static void run_reminder_request(int client, struct reminder_request *request) {
  int answer = 0;
  const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_REMINDERS, NULL,
    request, &answer);
  if (answered_unfinished(client, outcome)) return;
  if (answer == BOX_CONTROL_OK) {
    reply_built_json(client, box_control_reminders_json(request->list, request->count));
  }
  else reply_control_refusal(client, answer, "No reminder for that programme");
}

static int read_reminder_request(int client, const char *method, const char *path,
  const char *request_text, struct reminder_request *request) {
  const int on_list = path[10] == ' ';
  unsigned event_id = 0;
  char after = 0;
  const int on_event = sscanf(path, "/reminders/%u%c", &event_id, &after) == 2 && after == ' ' &&
    event_id;
  request->action = BOX_CONTROL_READ;
  if (on_list && !strcmp(method, "GET")) return 0;
  if (on_event && !strcmp(method, "DELETE")) {
    request->action = BOX_CONTROL_CLEAR;
    request->reminder.event_id = event_id;
    return 0;
  }
  if (!on_list || strcmp(method, "POST")) {
    reply_json_error(client, 404, "Use GET /reminders, POST /reminders or "
      "DELETE /reminders/<event_id>");
    return 1;
  }
  char *body = read_developer_body(client, request_text);
  const int bad = box_control_read_reminder(body, &request->reminder);
  free(body);
  if (bad) {
    reply_json_error(client, 400, "Send event_id, start, stop, channel_number, channel_uuid, "
      "channel and title");
    return 1;
  }
  request->action = BOX_CONTROL_SET;
  return 0;
}

static void reply_favourites(int client, const char *method, const char *request_text) {
  const int put = !strcmp(method, "PUT");
  if (!put && strcmp(method, "GET")) {
    reply_json_error(client, 404, "Use GET /favourites or PUT /favourites");
    return;
  }
  struct favourites_request *request = calloc(1, sizeof *request);
  struct favourite_channel *list = calloc(FAVOURITES_LIMIT, sizeof *list);
  if (!request || !list) reply_json_error(client, 503, "Out of memory");
  else if (!read_favourites_request(client, put, request_text, request)) {
    request->list = list;
    run_favourites_request(client, request);
  }
  free(list);
  free(request);
}

static int read_favourites_request(int client, int put, const char *request_text,
  struct favourites_request *request) {
  request->action = put ? BOX_CONTROL_SET : BOX_CONTROL_READ;
  if (!put) return 0;
  char *body = read_developer_body(client, request_text);
  request->count = box_control_read_favourites(body, request->picks, FAVOURITES_LIMIT);
  free(body);
  if (request->count >= 0) return 0;
  reply_json_error(client, 400, "Send channels as a list of channel ids or numbers, each once");
  return 1;
}

static void run_favourites_request(int client, struct favourites_request *request) {
  int answer = 0;
  const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_FAVOURITES, NULL,
    request, &answer);
  if (answered_unfinished(client, outcome)) return;
  if (answer == BOX_CONTROL_OK) {
    reply_built_json(client, box_control_favourites_json(request->list, request->listed));
  }
  else reply_control_refusal(client, answer, "No channel with one of those ids or numbers");
}

static void reply_watch(int client, const char *method, const char *request_text) {
  if (strcmp(method, "POST")) {
    reply_json_error(client, 404, "Use POST /watch");
    return;
  }
  char *body = read_developer_body(client, request_text);
  struct watch_request request;
  const int bad = box_control_read_watch(body, &request);
  const int refused = !bad && left_kids_for_watching(client, body);
  if (body) memset(body, 0, strlen(body));
  free(body);
  if (refused) return;
  if (bad) {
    reply_json_error(client, 400, "Send a channel (uuid or number) or a recording uuid, "
      "and tv as true or false");
    return;
  }
  int answer = 0;
  int woke = 0;
  const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_WATCH, &request, &woke,
    &answer);
  if (answered_unfinished(client, outcome)) return;
  if (answer == BOX_CONTROL_OK) reply_power_state(client, woke);
  else reply_control_refusal(client, answer, request.kind == WATCH_RECORDING
    ? "No recording with that id"
    : "No channel with that id or number");
}

static void reply_built_json(int client, char *json) {
  if (json) reply(client, 200, "application/json", json);
  else reply_json_error(client, 503, "Out of memory");
  free(json);
}

static void reply_control_refusal(int client, enum box_control_answer answer,
  const char *not_found) {
  if (answer == BOX_CONTROL_NOT_FOUND) reply_json_error(client, 404, not_found);
  else if (box_control_restart_refusal(answer)) {
    reply_json_error(client, 409, box_control_restart_refusal(answer));
  }
  else if (answer == BOX_CONTROL_STANDING_BY) {
    reply_json_error(client, 409, "The box is in standby. Wake it first");
  }
  else if (answer == BOX_CONTROL_FULL) {
    reply_json_error(client, 409, "The reminder list is full. Cancel a reminder first");
  }
  else if (answer == BOX_CONTROL_INSTALLING) {
    reply_json_error(client, 409, INSTALLING_REFUSAL);
  }
  else if (answer == BOX_CONTROL_KIDS_MENU) {
    reply(client, 403, "application/json",
      "{\"error\":\"" KIDS_MENU_REFUSAL "\",\"kids_menu\":true}\n");
  }
  else reply_json_error(client, 503, "The change could not be saved. Check the recordings disk");
}

static int answered_without_screen(int client) {
  if (display_wanted()) return 0;
  reply_json_error(client, 409, "No TV screen on this box");
  return 1;
}

static int answered_unfinished(int client, enum box_request_outcome outcome) {
  if (outcome == BOX_REQUEST_DONE) return 0;
  reply_json_error(client, 503, outcome == BOX_REQUEST_FULL
    ? "The box is busy. Try again"
    : "The TV screen did not answer in time");
  return 1;
}

static void reply_overlay(int client, const char *path) {
  char mode[16] = {0};
  sscanf(path, "/overlay/%15[a-z]", mode);
  if (!display_wanted() || display_set_overlay_mode(mode)) {
    reply(client, 404, "text/plain", "Use /overlay/alpha or /overlay/hide\n");
    return;
  }
  reply(client, 200, "text/plain", "OK\n");
}

static void reply_pair(int client, const char *path) {
  char pin[8] = {0};
  if (!display_wanted()) {
    reply(client, 404, "text/plain", "No screen\n");
    return;
  }
  if (!strncmp(path, "/pair/hide ", 11)) {
    ui_pair_request(NULL);
    reply(client, 200, "text/plain", "OK\n");
    return;
  }
  if (sscanf(path, "/pair/show?pin=%7[0-9]", pin) != 1 || strlen(pin) != 6) {
    reply(client, 404, "text/plain", "Use /pair/show?pin=NNNNNN or /pair/hide\n");
    return;
  }
  display_request_wake();
  ui_pair_request(pin);
  reply(client, 200, "text/plain", "OK\n");
}

static void serve_timeshift(int client, const char *request_text) {
  long long from_ms = -1;
  char summary[160];
  snprintf(summary, sizeof summary, "%s", request_text);
  for (char *at = summary; *at; at++) if (*at == '\r' || *at == '\n') *at = '|';
  say("TIMESHIFT", "REQUEST %s", summary);
  unsigned segment = 0;
  unsigned long long offset = 0;
  const int by_picture = sscanf(request_text, "GET /timeshift/stream?segment=%u&offset=%llu",
    &segment, &offset) == 2;
  const int by_time = !by_picture &&
    sscanf(request_text, "GET /timeshift/stream?from_ms=%lld", &from_ms) == 1 && from_ms >= 0;
  if (!by_picture && !by_time) {
    reply(client, 404, "text/plain",
      "Use /timeshift/stream?from_ms=N or /timeshift/stream?segment=N&offset=B\n");
    return;
  }
  static const char header[] = "HTTP/1.1 200 OK\r\nContent-Type: video/mp2t\r\n"
    "Connection: close\r\n\r\n";
  if (send_all(client, header, sizeof header - 1)) return;
  if (timeshift_readers_add(client)) return;
  const int refused = by_picture ? timeshift_stream_picture(client, segment, offset)
    : timeshift_stream(client, from_ms);
  timeshift_readers_remove(client);
  if (refused) say("TIMESHIFT", "STREAM_REFUSED FROM_MS=%lld SEGMENT=%u", from_ms, segment);
}

static void reply_audio(int client, const char *path) {
  if (!display_wanted()) {
    reply(client, 404, "text/plain", "No player\n");
    return;
  }
  int index = -1;
  if (sscanf(path, "/audio/%d", &index) == 1) {
    player_set_audio_track(index);
    pause_ms(AUDIO_SWITCH_WAIT_MS);
  }
  char body[4096];
  player_describe_audio_json(body, sizeof body);
  reply(client, 200, "application/json", body);
}

static struct spike_state spike_state_now(void) {
  struct spike_state state = {0};
  struct library_snapshot *snapshot = malloc(sizeof *snapshot);
  if (snapshot) {
    library_copy(snapshot);
    for (int i = 0; i < snapshot->recording_count; i++) {
      state.recordings_now += snapshot->recordings[i].recording_now != 0;
    }
    free(snapshot);
  } else {
    state.recordings_now = 1;
  }
  struct player_view view;
  player_read(&view);
  state.player_busy = view.state != UI_PLAYER_IDLE || view.watching_live;
  state.standing_by = display_standing_by();
  return state;
}

static void reply_nexus_experiment(int client, const char *path) {
  char body[4096];
  const struct spike_state state = spike_state_now();
  const int tone = !strncmp(path, "/experiment/pcm-tone", 20);
  char url[128] = {0};
  sscanf(path, "%127s", url);
  const int add_to_mixer = strstr(url, "mixer=1") != NULL;
  const int over_tv = strstr(url, "over-tv=1") != NULL;
  if (tone) nexus_experiment_pcm_tone(&state, add_to_mixer, over_tv, body, sizeof body);
  else display_run_blit_experiment(&state, body, sizeof body);
  reply(client, 200, "text/plain", body);
}

static void reply_cec_off_experiment(int client, const char *path) {
  char url[128] = {0};
  char way_name[32] = {0};
  sscanf(path, "%127s", url);
  const char *query = strstr(url, "variant=");
  if (query) sscanf(query + 8, "%31[^ &]", way_name);
  char body[512];
  const int rc = tv_cec_try_turn_off(way_name, body, sizeof body);
  reply(client, rc ? 400 : 200, "text/plain", body);
}

static void reply_led_experiment(int client, const char *path) {
  char body[512];
  recording_light_led_experiment(path, body, sizeof body);
  reply(client, strncmp(body, "LED REFUSED", 11) ? 200 : 400, "text/plain", body);
}

static void reply_headphones_experiment(int client, const char *path) {
  static char body[4096];
  static pthread_mutex_t body_lock = PTHREAD_MUTEX_INITIALIZER;
  struct player_view view;
  player_read(&view);
  pthread_mutex_lock(&body_lock);
  headphones_experiment_run(path, view.state != UI_PLAYER_IDLE, body, sizeof body);
  reply(client, 200, "text/plain", body);
  pthread_mutex_unlock(&body_lock);
}

static void reply_pad_experiment(int client, const char *path) {
  static char body[8192];
  static pthread_mutex_t body_lock = PTHREAD_MUTEX_INITIALIZER;
  pthread_mutex_lock(&body_lock);
  pad_experiment_run(path, body, sizeof body);
  reply(client, 200, "text/plain", body);
  pthread_mutex_unlock(&body_lock);
}

static void reply_kids_intro_experiment(int client, const char *path) {
  char play[32] = "";
  const char *query = strstr(path, "play=");
  if (query) sscanf(query + 5, "%31[a-z-]", play);
  const int ending = !strcmp(play, "ending");
  const int animation = ending ? UI_KIDS_INTRO_ENDING_ONLY : ui_kids_intro_named(play);
  if (!ending && animation < 0) {
    char body[256] = "Use /experiment/kids-intro?play=NAME. Names: ending";
    for (int i = 0; i < ui_kids_intro_count(); i++) {
      const size_t used = strlen(body);
      snprintf(body + used, sizeof body - used, ", %s", ui_kids_intro_name(i));
    }
    const size_t used = strlen(body);
    snprintf(body + used, sizeof body - used, "\n");
    reply(client, 400, "text/plain", body);
    return;
  }
  if (!kids_menu_controls()) {
    reply(client, 400, "text/plain", "Open the kids menu first: POST /kids-menu/open\n");
    return;
  }
  display_request_kids_intro(animation);
  reply(client, 200, "text/plain", "STARTED. Read the log after 8 seconds: KIDS INTRO SPEED\n");
}

static void reply_still_there_experiment(int client, const char *path) {
  struct ui_still_there_times times;
  if (still_there_experiment_read(path, &times)) {
    reply(client, 400, "text/plain", STILL_THERE_EXPERIMENT_USAGE);
    return;
  }
  display_request_still_there_times(&times);
  reply(client, 200, "text/plain", "OK\n");
}

static void reply_player_calls(int client) {
  char body[VENDOR_CALLS_TEXT];
  vendor_calls_describe(body, sizeof body);
  reply(client, 200, "text/plain", body);
}

static void reply_experiment(int client, const char *path) {
  if (!strncmp(path, "/experiment/player-calls ", 25)) {
    reply_player_calls(client);
    return;
  }
  if (!strncmp(path, "/experiment/cec-off", 19)) {
    reply_cec_off_experiment(client, path);
    return;
  }
  if (display_wanted() && !strncmp(path, "/experiment/led", 15)) {
    reply_led_experiment(client, path);
    return;
  }
  if (display_wanted() && !strncmp(path, "/experiment/bt-audio", 20)) {
    reply_headphones_experiment(client, path);
    return;
  }
  if (!strncmp(path, "/experiment/bt-pad", 18)) {
    reply_pad_experiment(client, path);
    return;
  }
  const int nexus_route = !strncmp(path, "/experiment/pcm-tone ", 21) ||
    !strncmp(path, "/experiment/pcm-tone?", 21) ||
    !strncmp(path, "/experiment/blit ", 17);
  if (display_wanted() && nexus_route) {
    reply_nexus_experiment(client, path);
    return;
  }
  if (display_wanted() && !strncmp(path, "/experiment/intro", 17)) {
    display_request_intro();
    reply(client, 200, "text/plain", "OK\n");
    return;
  }
  if (display_wanted() && !strncmp(path, "/experiment/kids-intro", 22)) {
    reply_kids_intro_experiment(client, path);
    return;
  }
  if (display_wanted() && !strncmp(path, "/experiment/still-there", 23)) {
    reply_still_there_experiment(client, path);
    return;
  }
  reply(client, 404, "text/plain", "Use /experiment/pcm-tone, /experiment/blit, /experiment/cec-off?variant=direct, "
    "/experiment/led?call=NAME&arg=N, /experiment/recording-light[?light=NAME] or "
    "/experiment/bt-audio?step=NAME, /experiment/bt-pad?step=NAME or "
    "/experiment/kids-intro?play=NAME, /experiment/still-there?quiet=N&wait=N or "
    "/experiment/player-calls\n");
}

static void reply_developer(int client, const char *method, const char *path,
  const char *request_text) {
  const size_t keys_length = strlen(DEVELOPER_KEYS_PATH);
  const int on_state = !strncmp(path, "/developer ", 11);
  const int on_keys = !strncmp(path, DEVELOPER_KEYS_PATH " ", keys_length + 1);
  const int on_key = !strncmp(path, DEVELOPER_KEYS_PATH "/", keys_length + 1);
  if (!strcmp(method, "GET") && on_state) reply_developer_state(client, NULL);
  else if (!strcmp(method, "POST") && on_keys) add_developer_key(client, request_text);
  else if (!strcmp(method, "DELETE") && on_key) {
    remove_developer_key(client, path + keys_length + 1);
  }
  else {
    reply_json_error(client, 404,
      "Use GET /developer, POST /developer/keys or DELETE /developer/keys/<id>");
  }
}

static void reply_text_field(int client, const char *method, const char *request_text) {
  if (!strcmp(method, "GET")) {
    char body[512];
    if (text_field_describe(body, sizeof body)) reply(client, 503, "application/json", "{}\n");
    else reply(client, 200, "application/json", body);
    return;
  }
  if (strcmp(method, "POST")) {
    reply_json_error(client, 404, "Use GET /text or POST /text");
    return;
  }
  char *body = read_developer_body(client, request_text);
  const enum text_field_answer answer = text_field_offer(body);
  if (body) memset(body, 0, strlen(body));
  free(body);
  if (answer == TEXT_FIELD_TAKEN) {
    reply(client, 200, "application/json", "{\"result\":\"typed\"}\n");
  }
  else if (answer == TEXT_FIELD_BAD) reply_json_error(client, 400, "Send an id and text");
  else reply_json_error(client, 409, "No text box is open on the TV");
}

static void reply_developer_state(int client, const char *result) {
  char *state = developer_access_json();
  const size_t size = state ? strlen(state) + 64 : 0;
  char *body = state ? malloc(size) : NULL;
  if (!body) {
    free(state);
    reply_json_error(client, 503, "Out of memory");
    return;
  }
  if (result) snprintf(body, size, "{\"result\":\"%s\",%s\n", result, state + 1);
  else snprintf(body, size, "%s\n", state);
  reply(client, 200, "application/json", body);
  free(body);
  free(state);
}

static void reply_json_error(int client, int status, const char *message) {
  cJSON *error = cJSON_CreateObject();
  cJSON_AddStringToObject(error, "error", message);
  char *text = cJSON_PrintUnformatted(error);
  cJSON_Delete(error);
  char body[512];
  snprintf(body, sizeof body, "%s\n", text ? text : "{\"error\":\"Out of memory\"}");
  cJSON_free(text);
  reply(client, status, "application/json", body);
}

static void add_developer_key(int client, const char *request_text) {
  char *body = read_developer_body(client, request_text);
  cJSON *json = body ? cJSON_Parse(body) : NULL;
  free(body);
  const cJSON *key = cJSON_GetObjectItem(json, "key");
  const cJSON *name = cJSON_GetObjectItem(json, "name");
  const enum developer_add_result result = cJSON_IsString(key)
    ? developer_access_add(key->valuestring, cJSON_IsString(name) ? name->valuestring : "")
    : DEVELOPER_INVALID_KEY;
  cJSON_Delete(json);
  if (result == DEVELOPER_ADDED) reply_developer_state(client, "added");
  else if (result == DEVELOPER_ALREADY_ADDED) reply_developer_state(client, "already_added");
  else if (result == DEVELOPER_INVALID_KEY) {
    reply_json_error(client, 400,
      "That is not an SSH public key. Paste the whole line from your .pub file");
  }
  else if (result == DEVELOPER_TOO_MANY) {
    reply_json_error(client, 409, "This box has the most developer keys it can hold. "
      "Remove one first");
  }
  else if (result == DEVELOPER_MODE_OFF) {
    reply_json_error(client, 409, "Turn on SSH access in Settings on the TV first");
  }
  else if (result == DEVELOPER_NOT_READY) {
    reply_json_error(client, 503, "This box has no maintenance SSH key, "
      "so developer keys cannot be turned on");
  }
  else reply_json_error(client, 503, "Could not save the key. Check the recordings disk");
}

static void remove_developer_key(int client, const char *rest) {
  char id[DEVELOPER_ID_HEX + 2] = "";
  sscanf(rest, "%17[0-9a-f]", id);
  if (strlen(id) != DEVELOPER_ID_HEX || rest[DEVELOPER_ID_HEX] != ' ') {
    reply_json_error(client, 404, "No developer key with that id");
    return;
  }
  const enum developer_remove_result result = developer_access_remove(id);
  if (result == DEVELOPER_REMOVED) reply_developer_state(client, "removed");
  else if (result == DEVELOPER_NOT_FOUND) {
    reply_json_error(client, 404, "No developer key with that id");
  }
  else reply_json_error(client, 503, "Could not remove the key. Check the recordings disk");
}

static char *read_developer_body(int client, const char *request_text) {
  return read_body(client, request_text, DEVELOPER_BODY_LIMIT);
}

static char *read_body(int client, const char *request_text, long limit) {
  const char *header_end = strstr(request_text, "\r\n\r\n");
  const char *length_header = strcasestr(request_text, "\r\nContent-Length:");
  if (!header_end || !length_header || length_header > header_end) return NULL;
  const long length = strtol(length_header + 17, NULL, 10);
  if (length <= 0 || length > limit) return NULL;
  char *body = malloc((size_t)length + 1);
  if (!body) return NULL;
  size_t used = strlen(header_end + 4);
  if (used > (size_t)length) used = (size_t)length;
  memcpy(body, header_end + 4, used);
  while (used < (size_t)length) {
    const ssize_t got = recv(client, body + used, (size_t)length - used, 0);
    if (got < 0 && errno == EINTR) continue;
    if (got <= 0) {
      free(body);
      return NULL;
    }
    used += (size_t)got;
  }
  body[used] = 0;
  return body;
}

static void reply_agent(int client, int on_agent, const struct agent_api_call *asked) {
  if (answered_without_screen(client)) return;
  char caller[AGENT_CALLER_SIZE];
  agent_api_caller(asked->body, caller);
  if (!strcmp(asked->method, "GET") &&
    !strncmp(asked->path, AGENT_PICTURE_PATH, strlen(AGENT_PICTURE_PATH))) {
    send_agent_screen(client, caller);
    return;
  }
  const struct agent_api_hooks hooks = {run_agent_request, media_session_facts,
    recording_state_watched_json, clock_for_agents, caller};
  char *body = strcmp(asked->method, "POST") ? NULL : read_developer_body(client, asked->body);
  const struct agent_api_call call = {asked->method, asked->path, body};
  char *json = NULL;
  const int status = on_agent ? agent_api_answer(&call, &hooks, &json)
    : agents_api_answer(&call, &hooks, &json);
  if (body) memset(body, 0, strlen(body));
  free(body);
  reply_text_or_error(client, status, json);
}

static void send_agent_screen(int client, const char *caller) {
  struct agent_request request = {.action = AGENT_COPY_SCREEN};
  snprintf(request.caller, sizeof request.caller, "%s", caller);
  enum ui_agent_answer answer = agent_api_admission(caller);
  char *json = NULL;
  if (answer == UI_AGENT_OK && run_agent_request(&request, &answer)) answer = UI_AGENT_BUSY;
  if (answer == UI_AGENT_OK && display_send_agent_screen(client, &request.copy) == 1) {
    answer = UI_AGENT_BUSY;
  }
  if (answer != UI_AGENT_OK) {
    const int status = agent_api_refusal(answer, &json);
    reply_text_or_error(client, status, json);
  }
  free(request.copy.pixels);
}

static int run_agent_request(struct agent_request *request, enum ui_agent_answer *answer) {
  int result = 0;
  const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_AGENT, NULL, request,
    &result);
  *answer = (enum ui_agent_answer)result;
  return outcome != BOX_REQUEST_DONE;
}

static int64_t clock_for_agents(void) {
  return saved_clock_showable() ? seconds_now() : 0;
}

static void reply_deleted(int client, const char *method, const char *path) {
  char uuid[DELETED_API_UUID];
  const enum deleted_api_action action = deleted_api_action_of(method, path, uuid);
  char *json = NULL;
  const int status = deleted_api_run(action, uuid, settings_keep_deleted(), &json);
  if (json) reply(client, status, "application/json", json);
  else reply_json_error(client, 503, "Out of memory");
  free(json);
}

static void reply_next_airing(int client, const char *method, const char *uuid) {
  char *json = NULL;
  const int status = next_airing_run(method, uuid, &json);
  if (json) reply(client, status, "application/json", json);
  else reply_json_error(client, 503, "Out of memory");
  free(json);
}

static void reply_media(int client, const char *method, const char *path,
  const char *request_text) {
  if (!display_wanted()) {
    reply_json_error(client, 404, "No player");
    return;
  }
  const int reading = !strcmp(method, "GET");
  if (reading && !strncmp(path, "stream?", 7)) {
    serve_media(client, path, request_text);
    return;
  }
  if (reading && !strncmp(path, "places ", 7)) {
    reply_text_or_error(client, 200, media_places_json());
    return;
  }
  if (reading && !strncmp(path, "now ", 4)) {
    reply_text_or_error(client, 200, media_now_json());
    return;
  }
  char *body = strcmp(method, "POST") ? NULL : read_developer_body(client, request_text);
  cJSON *asked = body ? cJSON_Parse(body) : NULL;
  if (body) memset(body, 0, strlen(body));
  free(body);
  int status = 200;
  struct media_target target;
  if (cJSON_IsObject(asked) && !strncmp(path, "list ", 5)) {
    char *text = media_list_json(asked, &status);
    reply_text_or_error(client, status, text);
  } else if (!strncmp(path, "facts ", 6) && !media_target_read(asked, &target)) {
    struct media_facts facts;
    int64_t bytes = 0;
    const enum media_answer answer = media_session_facts(target.place, target.path, &facts, &bytes);
    char *text = answer == MEDIA_OK
      ? media_facts_json(&facts, bytes)
      : media_answer_json(answer, &status);
    reply_text_or_error(client, status, text);
  } else if (cJSON_IsObject(asked) && !strncmp(path, "picture ", 8)) {
    send_media_picture(client, asked);
  } else if (cJSON_IsObject(asked) && !strncmp(path, "play ", 5)) {
    play_media(client, asked);
  } else if (cJSON_IsObject(asked) && !strncmp(path, "control ", 8) && !media_control(asked)) {
    reply(client, 200, "application/json", "{}\n");
  } else {
    reply_json_error(client, 400, "Use GET /media/places or now, "
      "or POST /media/list, facts, play, picture or control");
  }
  cJSON_Delete(asked);
}

static void serve_media(int client, const char *path, const char *request_text) {
  unsigned session = 0;
  unsigned run = 0;
  long long from_ms = 0;
  long long after_ms = 0;
  const int read = sscanf(path, "stream?session=%u&run=%u&from_ms=%lld&after_ms=%lld", &session,
    &run, &from_ms, &after_ms);
  if (read != 4 || from_ms < 0 || after_ms < 0) {
    reply(client, 404, "text/plain", "No stream\n");
    return;
  }
  char range[RANGE_TEXT] = "";
  const char *range_header = strcasestr(request_text, "\r\nRange:");
  if (range_header) sscanf(range_header + 8, " %31[a-z0-9=,-]", range);
  say("MEDIA", "REQUEST SESSION=%u RUN=%u FROM_MS=%lld RANGE=%s", session, run, from_ms, range);
  static const char header[] = "HTTP/1.1 200 OK\r\nContent-Type: video/mp2t\r\n"
    "Connection: close\r\n\r\n";
  struct timeval forever = {0, 0};
  setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &forever, sizeof forever);
  if (send_all(client, header, sizeof header - 1)) return;
  if (media_session_stream(client, session, run, from_ms, after_ms)) {
    say("MEDIA", "STREAM_REFUSED SESSION=%u RUN=%u", session, run);
  }
}

static void reply_own_streams(int client, const char *method, const char *path,
  const char *request_text) {
  static const struct own_streams_hooks hooks = {library_streams_changed, seconds_now,
    play_own_stream, own_stream_logo_save, own_stream_logo_remove, refuse_stream_play, refuse_stream_change};
  if (answered_without_screen(client)) return;
  if (!strcmp(method, "GET") && !strncmp(path, "/live?", 6)) {
    serve_own_stream(client, path);
    return;
  }
  if (!strcmp(method, "GET") && !strncmp(path, "/logo?id=", 9)) {
    send_own_stream_logo(client, path + 9);
    return;
  }
  char *body = strcmp(method, "POST") ? NULL
    : read_body(client, request_text, OWN_STREAMS_BODY_LIMIT);
  char *json = NULL;
  const int status = own_streams_api_run(method, path, body, &hooks, &json);
  if (body) memset(body, 0, strlen(body));
  free(body);
  reply_text_or_error(client, status, json);
}

static char *refuse_stream_play(int *status) {
  if (!kids_locked_on_tv()) return NULL;
  *status = 403;
  return strdup(KIDS_MENU_ANSWER);
}

static char *refuse_stream_change(const char *id, const char *pin, int *status) {
  struct settings_lock_state lock;
  settings_lock_state(settings_lock_clock(), &lock);
  if (!lock.on || !parental_channel_blocked(id)) return NULL;
  if (pin[0]) return pin_check_answer(pin, status);
  *status = 403;
  return parental_api_pin_error("Type the Settings PIN", lock.wait_seconds);
}

static void send_own_stream_logo(int client, const char *query) {
  char id[UI_CHANNEL_UUID_SIZE];
  snprintf(id, sizeof id, "%.*s", (int)strcspn(query, " &"), query);
  size_t size = 0;
  unsigned char *png = own_stream_logo_png(id, &size);
  if (!png) {
    reply_json_error(client, 404, "This stream has no logo");
    return;
  }
  char header[160];
  snprintf(header, sizeof header, "HTTP/1.1 200 OK\r\nContent-Type: image/png\r\n"
    "Content-Length: %u\r\nConnection: close\r\n\r\n", (unsigned)size);
  if (!send_all(client, header, strlen(header))) send_all(client, png, size);
  free(png);
}

static void serve_own_stream(int client, const char *path) {
  unsigned run = 0;
  if (sscanf(path, "/live?run=%u ", &run) != 1) {
    reply(client, 404, "text/plain", "No stream\n");
    return;
  }
  static const char header[] = "HTTP/1.1 200 OK\r\nContent-Type: video/mp2t\r\n"
    "Connection: close\r\n\r\n";
  struct timeval forever = {0, 0};
  setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &forever, sizeof forever);
  if (send_all(client, header, sizeof header - 1)) return;
  if (own_stream_session_serve(client, run)) say("OWN_STREAM", "REFUSED RUN=%u", run);
}

static int64_t seconds_now(void) {
  return (int64_t)time(NULL);
}

static int play_own_stream(const char *id) {
  struct watch_request wanted = {.kind = WATCH_CHANNEL, .number = -1, .tv_wanted = 1};
  snprintf(wanted.uuid, sizeof wanted.uuid, "%s", id);
  for (int attempt = 0; attempt < STREAM_LIST_ATTEMPTS; attempt++) {
    if (attempt) pause_ms(STREAM_LIST_WAIT_MS);
    int answer = 0;
    int woke = 0;
    const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_WATCH, &wanted, &woke,
      &answer);
    if (outcome == BOX_REQUEST_DONE && answer == BOX_CONTROL_OK) return 200;
    if (outcome == BOX_REQUEST_DONE && answer == BOX_CONTROL_KIDS_MENU) return 403;
    if (outcome != BOX_REQUEST_DONE || answer != BOX_CONTROL_NOT_FOUND) return 503;
  }
  return 503;
}

static void play_media(int client, const cJSON *asked) {
  if (kids_locked_on_tv()) {
    reply(client, 403, "application/json", KIDS_MENU_ANSWER);
    return;
  }
  struct media_target target;
  if (media_target_read(asked, &target)) {
    reply_json_error(client, 400, "Say a place and a path");
    return;
  }
  const cJSON *pin = cJSON_GetObjectItemCaseSensitive(asked, "pin");
  const int locked = parental_pin_needed_now();
  if (locked && cJSON_IsString(pin) && pin_check_refused(client, pin->valuestring)) return;
  struct media_facts facts;
  unsigned session = 0;
  int status = 200;
  const enum media_answer answer = media_session_open(target.place, target.path,
    !locked || cJSON_IsString(pin), &session, &facts);
  if (answer == MEDIA_LOCKED) {
    reply_text_or_error(client, 403, parental_api_pin_error("Type the Settings PIN", 0));
    return;
  }
  if (answer != MEDIA_OK || !facts.plays) {
    char *text = answer == MEDIA_OK ? media_facts_json(&facts, 0)
      : media_answer_json(answer, &status);
    reply_text_or_error(client, answer == MEDIA_OK ? 409 : status, text);
    return;
  }
  if (kids_refuses_media(client)) {
    media_session_close(session);
    return;
  }
  const cJSON *from = cJSON_GetObjectItemCaseSensitive(asked, "from_ms");
  const unsigned from_ms = cJSON_IsNumber(from) && from->valuedouble > 0
    ? (unsigned)from->valuedouble
    : 0;
  const unsigned request = player_play_media(session, from_ms);
  if (kids_menu_controls()) {
    player_stop();
    media_session_close(session);
    reply(client, 403, "application/json", KIDS_MENU_ANSWER);
    return;
  }
  char body[64];
  snprintf(body, sizeof body, "{\"request\":%u}\n", request);
  reply(client, 200, "application/json", body);
}

static void send_media_picture(int client, const cJSON *asked) {
  struct media_target target;
  const cJSON *width = cJSON_GetObjectItemCaseSensitive(asked, "width");
  const cJSON *height = cJSON_GetObjectItemCaseSensitive(asked, "height");
  struct picture picture = {0};
  int status = 200;
  const enum media_answer answer = media_target_read(asked, &target) ? MEDIA_NOT_FOUND
    : media_picture_read(target.place, target.path, cJSON_IsNumber(width) ? width->valueint : 1280,
      cJSON_IsNumber(height) ? height->valueint : 720, &picture);
  if (answer != MEDIA_OK) {
    char *text = media_answer_json(answer, &status);
    reply_text_or_error(client, status, text);
    return;
  }
  size_t size = 0;
  unsigned char *bitmap = media_picture_bitmap(&picture, &size);
  picture_free(&picture);
  if (!bitmap) {
    reply_json_error(client, 503, "Out of memory");
    return;
  }
  char header[160];
  snprintf(header, sizeof header, "HTTP/1.1 200 OK\r\nContent-Type: image/bmp\r\n"
    "Content-Length: %u\r\nConnection: close\r\n\r\n", (unsigned)size);
  if (!send_all(client, header, strlen(header))) send_all(client, bitmap, size);
  free(bitmap);
}

static void reply_parental_locked(int client, const char *path) {
  const char *query = path + strlen("/parental/locked?");
  const char *equals = strchr(query, '=');
  const size_t uuid_length = equals ? strcspn(equals + 1, " &") : 0;
  if (!equals || !uuid_length || uuid_length >= UI_CHANNEL_UUID_SIZE) {
    reply_json_error(client, 400, "Use ?channel=<uuid> or ?recording=<uuid>");
    return;
  }
  char kind[16];
  char uuid[UI_CHANNEL_UUID_SIZE];
  snprintf(kind, sizeof kind, "%.*s", (int)(equals - query), query);
  snprintf(uuid, sizeof uuid, "%.*s", (int)uuid_length, equals + 1);
  const int locked = parental_subject_locked(kind, uuid);
  if (locked < 0) {
    reply_json_error(client, 503, "Could not check parental controls");
    return;
  }
  reply(client, 200, "application/json", locked ? "{\"locked\":true}\n" : "{\"locked\":false}\n");
}

static void reply_parental(int client, const char *method, const char *request_text) {
  if (answered_without_screen(client)) return;
  if (!strcmp(method, "GET")) reply_parental_state(client);
  else if (!strcmp(method, "PATCH")) change_parental(client, request_text);
  else reply_json_error(client, 404, "Use GET or PATCH /parental");
}

static void reply_parental_state(int client) {
  struct settings_lock_state lock;
  settings_lock_state(settings_lock_clock(), &lock);
  struct parental_state *state = calloc(1, sizeof *state);
  if (!state) {
    reply_json_error(client, 503, "Out of memory");
    return;
  }
  state->lock_on = lock.on;
  state->wait_seconds = lock.wait_seconds;
  state->limit = parental_limit();
  state->unrated_needs_pin = parental_unrated_needs_pin();
  state->hours = parental_hours();
  state->unlock_minutes = parental_unlock_minutes();
  state->blocked_count = parental_copy_blocked(state->blocked, PARENTAL_BLOCKED_LIMIT);
  reply_text_or_error(client, 200, parental_api_json(state));
  free(state);
}

static void change_parental(int client, const char *request_text) {
  char *body = read_developer_body(client, request_text);
  struct parental_patch patch;
  char problem[200];
  const int unreadable = parental_patch_read(body, &patch, problem, sizeof problem);
  if (body) memset(body, 0, strlen(body));
  free(body);
  if (unreadable) {
    reply_json_error(client, 400, problem);
    return;
  }
  const struct ui_pin_hours hours = parental_patch_hours(&patch, parental_hours());
  if (patch.has_hours && !ui_pin_hours_valid(&hours)) {
    parental_patch_wipe(&patch);
    reply_json_error(client, 400, "pin_from and pin_until must be different times");
    return;
  }
  if (parental_pin_refused(client, &patch)) return;
  int failed = 0;
  const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_PARENTAL, &patch,
    NULL, &failed);
  if (answered_unfinished(client, outcome)) return;
  if (failed) reply_json_error(client, 503, "Could not save parental controls");
  else reply_parental_state(client);
}

static int parental_pin_refused(int client, struct parental_patch *patch) {
  struct settings_lock_state lock;
  settings_lock_state(settings_lock_clock(), &lock);
  const enum parental_gate gate = parental_patch_gate(patch, lock.on);
  if (gate == PARENTAL_GATE_NEEDS_LOCK) {
    reply_json_error(client, 409, "Set a Settings PIN first");
    return 1;
  }
  if (gate == PARENTAL_GATE_OPEN) return 0;
  if (!patch->has_pin) {
    reply_text_or_error(client, 403, parental_api_pin_error("Type the Settings PIN",
      lock.wait_seconds));
    return 1;
  }
  const int refused = pin_check_refused(client, patch->pin);
  parental_patch_wipe(patch);
  return refused;
}

static int pin_check_refused(int client, const char *pin) {
  int status = 200;
  char *refusal = pin_check_answer(pin, &status);
  if (refusal) reply_text_or_error(client, status, refusal);
  return refusal != NULL;
}

static char *pin_check_answer(const char *pin, int *status) {
  int wait_seconds = 0;
  const enum settings_lock_answer answer = settings_lock_check(pin, settings_lock_clock(),
    &wait_seconds);
  if (answer == SETTINGS_LOCK_WRONG) printf("FREETVBOXD SETTINGS_LOCK WRONG_PIN BY=api\n");
  if (answer == SETTINGS_LOCK_WAIT) {
    *status = 429;
    return parental_api_pin_error("Too many wrong PINs. Try again later", wait_seconds);
  }
  if (answer != SETTINGS_LOCK_WRONG) return NULL;
  *status = 403;
  return parental_api_pin_error("Wrong PIN", wait_seconds);
}

static void reply_text_or_error(int client, int status, char *text) {
  if (text) reply(client, status, "application/json", text);
  else reply_json_error(client, 503, "Out of memory");
  cJSON_free(text);
}

static int parental_pin_needed_now(void) {
  struct settings_lock_state lock;
  settings_lock_state(settings_lock_clock(), &lock);
  struct ui_parental parental;
  parental_describe(lock.on, &parental);
  return kids_menu_phone_refused("", NULL) ||
    (ui_parental_active(&parental) && ui_pin_needed_at(&parental.hours, minute_now()));
}

static int live_channel_locked(const char *uuid) {
  return parental_subject_locked("channel", uuid);
}

static int minute_now(void) {
  return saved_clock_showable() ? ui_minute_of_day((int64_t)time(NULL)) : UI_MINUTE_UNKNOWN;
}

static int parental_subject_locked(const char *kind, const char *uuid) {
  if (kids_refuse_phone(kind, uuid)) return 1;
  struct settings_lock_state lock;
  settings_lock_state(settings_lock_clock(), &lock);
  struct ui_parental parental;
  parental_describe(lock.on, &parental);
  if (!ui_parental_active(&parental)) return 0;
  char channel_uuid[UI_CHANNEL_UUID_SIZE] = "";
  int age = -1;
  if (!strcmp(kind, "channel")) {
    snprintf(channel_uuid, sizeof channel_uuid, "%s", uuid);
    age = own_stream_is_id(uuid) ? 0 : tvh_now_age(uuid);
  } else if (!strcmp(kind, "recording")) {
    age = tvh_recording_age(uuid, channel_uuid, sizeof channel_uuid);
  }
  if (own_stream_is_id(channel_uuid)) {
    return ui_parental_stream_reason_at(&parental, parental_channel_blocked(channel_uuid),
      library_channel_radio(channel_uuid), minute_now()) != UI_LOCK_NONE;
  }
  if (age < 0) return -1;
  const struct ui_watch_subject subject = {
    parental_channel_blocked(channel_uuid), ui_rating_from_age(age),
    channel_uuid[0] && library_channel_radio(channel_uuid),
  };
  return ui_parental_reason_at(&parental, subject, minute_now()) != UI_LOCK_NONE;
}

static int kids_refuse_phone(const char *kind, const char *uuid) {
  if (!strcmp(kind, "channel")) return kids_menu_phone_refused(uuid, NULL);
  char title[UI_LONG_TEXT] = "";
  library_recording_title(uuid, title, sizeof title);
  return kids_menu_phone_refused("", title);
}

static void reply_kids_menu(int client, const char *method, const char *path,
  const char *request_text) {
  if (answered_without_screen(client)) return;
  if (!ui_kids_available()) {
    reply_json_error(client, 404, "Not found");
    return;
  }
  enum kids_action action;
  if (!kids_route(method, path, &action)) {
    reply_json_error(client, 404, "Use GET or PATCH /kids-menu, or POST /kids-menu/open, "
      "/kids-menu/leave or /kids-menu/extra-time");
    return;
  }
  struct kids_request *request = calloc(1, sizeof *request);
  if (!request) {
    reply_json_error(client, 503, "Out of memory");
    return;
  }
  char *body = action == KIDS_READ ? NULL : read_developer_body(client, request_text);
  char problem[200];
  const int unreadable = kids_request_read(body, action, request, problem, sizeof problem);
  if (body) memset(body, 0, strlen(body));
  free(body);
  if (unreadable) reply_json_error(client, 400, problem);
  else if (!kids_pin_refused(client, request)) run_kids_request(client, request);
  kids_request_wipe(request);
  free(request);
}

static int kids_route(const char *method, const char *path, enum kids_action *action) {
  const char *rest = path + strlen(KIDS_MENU_PATH);
  const int posts = !strcmp(method, "POST");
  if (*rest == ' ' && !strcmp(method, "GET")) *action = KIDS_READ;
  else if (*rest == ' ' && !strcmp(method, "PATCH")) *action = KIDS_CHANGE;
  else if (posts && !strncmp(rest, "/open ", 6)) *action = KIDS_OPEN;
  else if (posts && !strncmp(rest, "/leave ", 7)) *action = KIDS_LEAVE;
  else if (posts && !strncmp(rest, "/extra-time ", 12)) *action = KIDS_ADD_TIME;
  else return 0;
  return 1;
}

static int kids_pin_refused(int client, struct kids_request *request) {
  struct settings_lock_state lock;
  settings_lock_state(settings_lock_clock(), &lock);
  if (request->action == KIDS_READ || request->action == KIDS_OPEN) return 0;
  if (!lock.on || !kids_action_needs_pin(request->action)) return 0;
  if (!request->has_pin) {
    reply_text_or_error(client, 403, parental_api_pin_error("Type the Settings PIN",
      lock.wait_seconds));
    return 1;
  }
  const int refused = pin_check_refused(client, request->pin);
  request->pin_right = !refused;
  kids_request_wipe(request);
  return refused;
}

static int kids_action_needs_pin(enum kids_action action) {
  if (action == KIDS_CHANGE) return 1;
  struct ui_kids_rules *rules = malloc(sizeof *rules);
  if (!rules) return 1;
  kids_menu_copy(rules);
  const struct ui_pin_hours hours = parental_hours();
  const int needed = ui_kids_leave_needs_pin(rules, &hours, minute_now());
  free(rules);
  return needed;
}

static void run_kids_request(int client, struct kids_request *request) {
  int answer = KIDS_DONE;
  const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_KIDS, NULL, request,
    &answer);
  if (answered_unfinished(client, outcome)) return;
  if (answer == KIDS_PIN_NEEDED) {
    reply_text_or_error(client, 403, parental_api_pin_error("Type the Settings PIN", 0));
    return;
  }
  if (answer != KIDS_DONE) {
    reply_json_error(client, answer == KIDS_SAVE_FAILED ? 503 : 409,
      kids_answer_text((enum kids_answer)answer));
    return;
  }
  struct settings_lock_state lock;
  settings_lock_state(settings_lock_clock(), &lock);
  reply_text_or_error(client, 200, kids_menu_json(request, lock.on, lock.wait_seconds));
}

static int kids_locked_on_tv(void) {
  return kids_menu_controls() && kids_menu_locked();
}

static int kids_refuses_media(int client) {
  if (!kids_menu_controls()) return 0;
  struct kids_request *request = calloc(1, sizeof *request);
  if (!request) {
    reply_json_error(client, 503, "Out of memory");
    return 1;
  }
  int answer = KIDS_DONE;
  request->action = KIDS_MAKE_WAY;
  const enum box_request_outcome outcome = display_run_request(BOX_REQUEST_KIDS, NULL, request,
    &answer);
  free(request);
  if (answered_unfinished(client, outcome)) return 1;
  if (answer == KIDS_DONE) return 0;
  reply(client, 403, "application/json", KIDS_MENU_ANSWER);
  return 1;
}

static int left_kids_for_watching(int client, const char *body) {
  if (!kids_locked_on_tv()) return 0;
  struct kids_request *request = calloc(1, sizeof *request);
  cJSON *json = cJSON_Parse(body);
  const cJSON *pin = cJSON_GetObjectItem(json, "pin");
  int refused = 0;
  if (request && cJSON_IsString(pin)) {
    refused = pin_check_refused(client, pin->valuestring);
    memset(pin->valuestring, 0, strlen(pin->valuestring));
    int answer = KIDS_DONE;
    request->action = KIDS_LEAVE;
    request->pin_right = !refused;
    if (!refused) {
      refused = answered_unfinished(client, display_run_request(BOX_REQUEST_KIDS, NULL, request,
        &answer));
    }
  }
  cJSON_Delete(json);
  free(request);
  return refused;
}

static struct slot *try_claim_slot(const struct request *request, int client) {
  const int from_network = request->lock_only && !box_only_client(client);
  pthread_mutex_lock(&slots_lock);
  if (request->lock_only && !admit_lock_only(from_network)) {
    pthread_mutex_unlock(&slots_lock);
    return NULL;
  }
  for (int i = 0; i < TUNERS; i++) {
    struct slot *slot = &slots[i];
    if (slot->state != IDLE || (request->tuner && request->tuner != slot->tag)) continue;
    if (slot->kept_for_live && client >= 0) continue;
    if (client < 0 && monotonic_ms() < slot->kept_for_recording_until) continue;
    slot->kept_for_live = 0;
    slot->kept_for_recording_until = 0;
    slot->state = TUNING;
    slot->lock_only = request->lock_only;
    slot->checking_signal = request->lock_only;
    slot->asked_from_network = from_network;
    slot->client = client;
    slot->frequency_hz = request->frequency_hz;
    slot->bandwidth_mhz = request->bandwidth_mhz;
    slot->bytes = 0;
    slot->pids = 0;
    pthread_mutex_unlock(&slots_lock);
    return slot;
  }
  pthread_mutex_unlock(&slots_lock);
  return NULL;
}

static int admit_lock_only(int from_network) {
  int running = 0;
  for (int i = 0; i < TUNERS; i++) {
    running += slots[i].checking_signal && slots[i].asked_from_network;
  }
  return lock_gate_admits(&lock_gate, monotonic_ms(), !from_network, running);
}

static struct slot *claim_slot(const struct request *request, int client) {
  const int64_t started = monotonic_ms();
  struct live_takeback_wait wait = live_takeback_wait_start(started, started + CLAIM_WAIT_MS);
  const int for_recording = client >= 0 && !request->lock_only;
  struct outside_stream_wait outside = outside_stream_wait_start(
    started + OUTSIDE_STREAM_GRACE_MS, for_recording && outside_stream_active());
  for (;;) {
    if (nobody_waits(client, request->lock_only)) return NULL;
    struct slot *slot = try_claim_slot(request, client);
    const int waits_for_check = !slot && !request->lock_only && take_back_signal_check_slot();
    if (waits_for_check) {
      wait.deadline = lock_gate_deadline(started, monotonic_ms(), CLAIM_WAIT_MS);
    }
    if (waits_for_check && monotonic_ms() < wait.deadline) {
      pause_ms(50);
      continue;
    }
    if (slot && outside.stopped) outside_stream_note(OUTSIDE_STREAM_FOR_RECORDING);
    if (slot || monotonic_ms() >= wait.deadline) {
      if (wait.asked) end_live_tv_ask();
      return slot;
    }
    if (outside_stream_wait_turn(&outside, monotonic_ms())) {
      const int64_t deadline = take_tuner_from_outside_stream(request, client, &outside);
      if (deadline > wait.deadline) wait.deadline = deadline;
    }
    const int can_take = for_recording && outside.done;
    if (live_takeback_wait_turn(&wait, monotonic_ms(), live_takeback_hold_off_end(), can_take)) {
      live_takeback_wait_answer(&wait, monotonic_ms(), take_tuner_from_live_tv(request, client));
    }
    pause_ms(100);
  }
}

static struct slot *claim_slot_for_signal_check(const struct request *request) {
  struct slot *claimed = NULL;
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < TUNERS && !claimed; i++) {
    if (slot_free_for_signal_check(&slots[i])) claimed = &slots[i];
  }
  if (claimed) {
    claimed->state = TUNING;
    claimed->lock_only = 1;
    claimed->checking_signal = 1;
    claimed->asked_from_network = 0;
    claimed->client = -1;
    claimed->frequency_hz = request->frequency_hz;
    claimed->bandwidth_mhz = request->bandwidth_mhz;
    claimed->bytes = 0;
    claimed->pids = 0;
  }
  pthread_mutex_unlock(&slots_lock);
  return claimed;
}

static int slot_free_for_signal_check(const struct slot *slot) {
  const int64_t now = monotonic_ms();
  return slot->state == IDLE && !slot->kept_for_live && now >= slot->kept_for_recording_until &&
    !lock_gate_stopped(&lock_gate, now);
}

static int tuner_free_for_signal_check(void) {
  int free_tuner = 0;
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < TUNERS; i++) {
    free_tuner |= slots[i].checking_signal || slots[i].state == IDLE;
  }
  pthread_mutex_unlock(&slots_lock);
  return free_tuner;
}

static int take_back_signal_check_slot(void) {
  int checking = 0;
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < TUNERS; i++) checking += slots[i].checking_signal;
  const int taken_back = lock_gate_take_back(&lock_gate, monotonic_ms(), checking);
  pthread_mutex_unlock(&slots_lock);
  return taken_back;
}

static int signal_check_stopped(const struct slot *slot) {
  pthread_mutex_lock(&slots_lock);
  const int stopped = slot->checking_signal && lock_gate_stopped(&lock_gate, monotonic_ms());
  pthread_mutex_unlock(&slots_lock);
  return stopped;
}

struct freetvboxd_signal freetvboxd_check_signal(uint32_t frequency_hz, uint32_t bandwidth_mhz) {
  struct freetvboxd_signal signal = {FREETVBOXD_SIGNAL_NO_TUNER, 0, 0};
  const struct request request = {1, 0, frequency_hz, bandwidth_mhz};
  if (!tuners_ready || !valid_tuning(&request)) return signal;
  struct slot *slot = claim_slot_for_signal_check(&request);
  if (!slot) return signal;
  read_slot_signal(slot, &signal);
  if (signal_check_stopped(slot)) signal.state = FREETVBOXD_SIGNAL_NO_TUNER;
  say("SIGNAL_CHECK", "TUNER=%d FREQUENCY=%u STATE=%d STRENGTH=%d ERRORS=%d", slot->tag,
    frequency_hz, signal.state, signal.strength_percent, signal.errors);
  pthread_mutex_lock(&slots_lock);
  slot->last_error = 0;
  slot->checking_signal = 0;
  slot->state = IDLE;
  pthread_mutex_unlock(&slots_lock);
  return signal;
}

static void read_slot_signal(struct slot *slot, struct freetvboxd_signal *signal) {
  const int locked = tune_and_lock(slot);
  signal->state = locked ? FREETVBOXD_SIGNAL_LOCKED : FREETVBOXD_SIGNAL_NO_LOCK;
  if (!locked) return;
  signal->strength_percent = strength_percent_of(slot);
  if (signal_check_stopped(slot)) return;
  signal->errors = count_errors(slot);
  signal->strength_percent = strength_percent_of(slot);
}

static int strength_percent_of(struct slot *slot) {
  pthread_mutex_lock(&frontend_lock);
  const int strength = DTV_frontend_GetStrength(slot->module);
  pthread_mutex_unlock(&frontend_lock);
  const int percent = strength / SIGNAL_THOUSANDTHS_PER_PERCENT;
  return percent < 0 ? 0 : percent > 100 ? 100 : percent;
}

static int count_errors(struct slot *slot) {
  struct mux *mux = &slot->mux;
  int started = 0;
  if (open_stream(slot, &started)) {
    close_mux(mux, started);
    return FREETVBOXD_SIGNAL_UNREADABLE;
  }
  ts_errors_reset(&slot->errors);
  const int64_t settled_at = monotonic_ms() + SIGNAL_SETTLE_MS;
  const int64_t deadline = settled_at + FREETVBOXD_SIGNAL_SAMPLE_MS;
  unsigned long long bytes = 0;
  unsigned errors = 0;
  while (monotonic_ms() < deadline && !signal_check_stopped(slot)) {
    const void *buffer = NULL;
    word size = 0;
    if (NEXUS_Recpump_GetDataBuffer(mux->pump, &buffer, &size)) break;
    if (!size || !buffer) {
      pause_ms(10);
      continue;
    }
    const unsigned found = ts_errors_feed(&slot->errors, buffer, size);
    if (monotonic_ms() >= settled_at) {
      errors += found;
      bytes += size;
    }
    NEXUS_Recpump_DataReadComplete(mux->pump, size);
  }
  close_mux(mux, 1);
  return bytes ? (int)errors : FREETVBOXD_SIGNAL_UNREADABLE;
}

static void note_stream_errors(uint32_t frequency_hz, struct ts_errors *errors, const void *data,
  size_t size) {
  const unsigned found = ts_errors_feed(errors, data, size);
  if (found) signal_check_note_errors(frequency_hz, found);
}

static int64_t take_tuner_from_outside_stream(const struct request *request, int client,
  struct outside_stream_wait *wait) {
  cJSON *subscriptions = tvh_get_json("/api/status/subscriptions");
  const int recording_waits = subscriptions && !client_gone(client) &&
    subscriptions_record_on(subscriptions, request->frequency_hz);
  int64_t deadline = 0;
  const uint32_t grab_hz = recording_waits && !wait->grab_cut
    ? subscriptions_grab_only_frequency(subscriptions)
    : 0;
  if (grab_hz && cut_guide_grab_on(grab_hz)) {
    deadline = outside_stream_wait_grab_cut(wait, monotonic_ms());
  } else if (recording_waits) {
    deadline = stop_outside_streams(OUTSIDE_STREAM_FOR_RECORDING, subscriptions, wait);
  } else {
    outside_stream_wait_later(wait, monotonic_ms());
  }
  cJSON_Delete(subscriptions);
  return deadline;
}

static int64_t stop_outside_streams_for_tv(struct outside_stream_wait *wait) {
  cJSON *subscriptions = tvh_get_json("/api/status/subscriptions");
  const int64_t deadline = stop_outside_streams(OUTSIDE_STREAM_FOR_TV, subscriptions, wait);
  cJSON_Delete(subscriptions);
  return deadline;
}

static int64_t stop_outside_streams(enum outside_stream_reason reason, const cJSON *subscriptions,
  struct outside_stream_wait *wait) {
  const int stops_all = outside_stream_wait_stops_all(wait);
  int stopped = outside_stream_evict(reason, stops_all ? NULL : subscriptions);
  if (!stopped && wait->stopped) stopped = outside_stream_evict(reason, NULL);
  return outside_stream_wait_answer(wait, monotonic_ms(), stopped);
}

static int take_tuner_from_live_tv(const struct request *request, int client) {
  char channel[LIVE_TAKEBACK_CHANNEL_LIMIT] = "";
  cJSON *subscriptions = client >= 0 && !request->lock_only
    ? tvh_get_json("/api/status/subscriptions")
    : NULL;
  const struct live_takeback_case asked = {
    .from_tvheadend = client >= 0,
    .lock_only = request->lock_only,
    .tv_tuners = live_takeback_tv_tuners(),
    .recording_waits = subscriptions && subscriptions_recording_channel_on(subscriptions,
      request->frequency_hz, channel, sizeof channel),
    .held_off = monotonic_ms() < live_takeback_hold_off_end(),
    .client_gone = client >= 0 && client_gone(client),
    .mux_busy = mux_busy_elsewhere(request->frequency_hz),
  };
  const uint32_t grab_hz = subscriptions ? subscriptions_grab_only_frequency(subscriptions) : 0;
  cJSON_Delete(subscriptions);
  if (!live_takeback_due(&asked)) return 0;
  if (grab_hz && cut_guide_grab_on(grab_hz)) return 1;
  keep_live_slots_for_recording();
  live_takeback_ask(channel);
  say("PREEMPT", "FREQUENCY=%u LIVE_TV CHANNEL=%s", request->frequency_hz, channel);
  return 1;
}

static int mux_busy_elsewhere(uint32_t frequency_hz) {
  int busy = 0;
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < TUNERS; i++) {
    const int state = slots[i].state;
    const int tvheadend_state = state == TUNING || state == STREAMING || state == CLOSING;
    busy |= tvheadend_state && slots[i].frequency_hz == frequency_hz;
  }
  pthread_mutex_unlock(&slots_lock);
  return busy;
}

static int cut_guide_grab_on(uint32_t frequency_hz) {
  struct slot *cut = NULL;
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < TUNERS && !cut; i++) {
    struct slot *slot = &slots[i];
    const int streams = slot->state == STREAMING && !slot->lock_only && slot->client >= 0;
    if (streams && slot->frequency_hz == frequency_hz) cut = slot;
  }
  if (cut) shutdown(cut->client, SHUT_RDWR);
  pthread_mutex_unlock(&slots_lock);
  if (cut) say("PREEMPT", "TUNER=%d FREQUENCY=%u GUIDE_GRAB_FOR_RECORDING", cut->tag, frequency_hz);
  return cut != NULL;
}

static void keep_live_slots_for_recording(void) {
  const int64_t until = monotonic_ms() + LIVE_TV_KEEP_MS;
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < TUNERS; i++) {
    if (slots[i].state == LIVE) slots[i].kept_for_recording_until = until;
  }
  pthread_mutex_unlock(&slots_lock);
}

static void end_live_tv_ask(void) {
  live_takeback_cancel();
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < TUNERS; i++) slots[i].kept_for_recording_until = 0;
  pthread_mutex_unlock(&slots_lock);
}

static void note_tv_tuners(void) {
  int count = 0;
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < TUNERS; i++) count += slots[i].state == LIVE;
  pthread_mutex_unlock(&slots_lock);
  live_takeback_note_tv_tuners(count);
}

static void handle_client(int client) {
  char request_text[REQUEST_LIMIT];
  if (read_request(client, request_text, sizeof request_text)) {
    close(client);
    return;
  }
  char method[8] = "";
  sscanf(request_text, "%7[A-Z] ", method);
  const char *path = request_text + strlen(method) + 1;
  if (!method[0] || request_text[strlen(method)] != ' ') {
    reply(client, 404, "text/plain", "GET only\n");
    close(client);
    return;
  }
  if (box_only_path(path) && !box_only_client(client)) {
    reply(client, 403, "text/plain", "Only from the box itself\n");
    close(client);
    return;
  }
  if (!strncmp(path, "/channels/hidden ", 17)) {
    const size_t size = HIDDEN_CHANNELS_LIMIT * 48;
    char *hidden = malloc(size);
    if (hidden && hidden_channels_describe_json(hidden, size)) {
      reply(client, 200, "application/json", hidden);
    } else {
      reply_json_error(client, 503, "Could not list the hidden channels");
    }
    free(hidden);
    close(client);
    return;
  }
  char airing_uuid[NEXT_AIRING_UUID];
  if (next_airing_route(path, airing_uuid)) {
    reply_next_airing(client, method, airing_uuid);
    close(client);
    return;
  }
  if (!strncmp(path, DELETED_API_PREFIX, strlen(DELETED_API_PREFIX))) {
    reply_deleted(client, method, path);
    close(client);
    return;
  }
  if (!strncmp(path, MEDIA_API_PREFIX, strlen(MEDIA_API_PREFIX))) {
    reply_media(client, method, path + strlen(MEDIA_API_PREFIX), request_text);
    close(client);
    return;
  }
  if (!strncmp(path, OWN_STREAMS_API_PREFIX, strlen(OWN_STREAMS_API_PREFIX)) &&
    strchr(" /", path[strlen(OWN_STREAMS_API_PREFIX)])) {
    reply_own_streams(client, method, path + strlen(OWN_STREAMS_API_PREFIX), request_text);
    close(client);
    return;
  }
  const int on_agent = !strncmp(path, AGENT_API_PREFIX, strlen(AGENT_API_PREFIX));
  if (on_agent || (!strncmp(path, AGENTS_API_PATH, strlen(AGENTS_API_PATH)) &&
    strchr(" /", path[strlen(AGENTS_API_PATH)]))) {
    reply_agent(client, on_agent, &(struct agent_api_call){method, path, request_text});
    close(client);
    return;
  }
  if (!strncmp(path, "/parental/locked?", 17)) {
    reply_parental_locked(client, path);
    close(client);
    return;
  }
  if (!strncmp(path, "/parental ", 10)) {
    reply_parental(client, method, request_text);
    close(client);
    return;
  }
  if (!strncmp(path, KIDS_MENU_PATH, strlen(KIDS_MENU_PATH))) {
    reply_kids_menu(client, method, path, request_text);
    close(client);
    return;
  }
  if (!strncmp(path, "/outside-stream", 15) && (path[15] == '?' || path[15] == ' ')) {
    outside_stream_hold(client, path);
    close(client);
    return;
  }
  if (!strncmp(path, "/developer", 10) && (path[10] == ' ' || path[10] == '/')) {
    reply_developer(client, method, path, request_text);
    close(client);
    return;
  }
  if (!strncmp(path, "/text ", 6)) {
    reply_text_field(client, method, request_text);
    close(client);
    return;
  }
  if (!strncmp(path, "/settings ", 10)) {
    reply_settings(client, method, request_text);
    close(client);
    return;
  }
  if (!strncmp(path, COMPUTER_PAIRING_PATH, strlen(COMPUTER_PAIRING_PATH))) {
    reply_computer_pairing(client, method, path, request_text);
    close(client);
    return;
  }
  if (!strncmp(path, APP_LOGIN_PATH, strlen(APP_LOGIN_PATH))) {
    reply_app_login(client, method, path);
    close(client);
    return;
  }
  if (!strncmp(path, APPS_TUNERS_PATH, strlen(APPS_TUNERS_PATH)) &&
    (path[strlen(APPS_TUNERS_PATH)] == ' ' || path[strlen(APPS_TUNERS_PATH)] == '?')) {
    reply_apps_tuners(client, method, request_text);
    apps_tuners_wipe(request_text, sizeof request_text);
    close(client);
    return;
  }
  if (!strncmp(path, "/settings-lock", 14) && (path[14] == ' ' || path[14] == '/')) {
    reply_settings_lock(client, method, path, request_text);
    close(client);
    return;
  }
  if (reply_control(client, method, path, request_text)) {
    close(client);
    return;
  }
  if (reply_signal_groups(client, method, path) || reply_speed_test(client, method, path)) {
    close(client);
    return;
  }
  if (!strncmp(path, RECORD_BY_TIME_PATH, strlen(RECORD_BY_TIME_PATH))) {
    reply_record_by_time(client, method, path + strlen(RECORD_BY_TIME_PATH), request_text);
    close(client);
    return;
  }
  if (strcmp(method, "GET")) {
    reply(client, 404, "text/plain", "GET only\n");
    close(client);
    return;
  }
  if (!strncmp(path, "/status ", 8)) {
    reply_status(client);
    close(client);
    return;
  }
  if (!strncmp(path, "/install-hold/", 14)) {
    reply_install_hold(client, path + 14);
    close(client);
    return;
  }
  if (!strncmp(path, "/refresh/schedule ", 18)) {
    display_refresh_schedule();
    reply(client, 200, "application/json", "{\"refreshing\":true}\n");
    close(client);
    return;
  }
  if (!strncmp(path, "/schedule/", 10)) {
    reply_schedule(client, path + 10);
    close(client);
    return;
  }
  if (!strncmp(path, "/update ", 8) || !strncmp(path, "/update/", 8)) {
    reply_update(client, path);
    close(client);
    return;
  }
  if (!strncmp(path, "/signal ", 8)) {
    reply_signal(client);
    close(client);
    return;
  }
  if (!strncmp(path, TUNER_SHARING_PATH "?", strlen(TUNER_SHARING_PATH) + 1)) {
    reply_tuner_sharing(client, path);
    close(client);
    return;
  }
  if (!strncmp(path, "/network ", 9)) {
    reply_network(client);
    close(client);
    return;
  }
  if (!strncmp(path, "/wifi/scan ", 11)) {
    reply_wifi_scan(client);
    close(client);
    return;
  }
  if (!strncmp(path, "/power", 6) && (path[6] == ' ' || path[6] == '/')) {
    reply_power(client, path);
    close(client);
    return;
  }
  if (!strncmp(path, "/key/", 5)) {
    reply_key(client, path);
    close(client);
    return;
  }
  if (!strncmp(path, "/overlay/", 9)) {
    reply_overlay(client, path);
    close(client);
    return;
  }
  if (!strncmp(path, "/pair/", 6)) {
    reply_pair(client, path);
    close(client);
    return;
  }
  if (!strncmp(path, "/timeshift/", 11)) {
    serve_timeshift(client, request_text);
    close(client);
    return;
  }
  if (!strncmp(path, "/audio", 6) && (path[6] == ' ' || path[6] == '/')) {
    reply_audio(client, path);
    close(client);
    return;
  }
  if (!strncmp(path, "/experiment/", 12)) {
    reply_experiment(client, path);
    close(client);
    return;
  }
  if (!strncmp(path, "/screenshot-video.bmp ", 22)) {
    if (!display_wanted() || display_send_video_screenshot(client)) {
      reply(client, 404, "text/plain", "No screen to capture\n");
    }
    close(client);
    return;
  }
  if (!strncmp(path, "/screenshot.bmp?shared ", 23)) {
    const int unsent = display_wanted() ? display_send_shared_screenshot(client) : 1;
    if (unsent == DISPLAY_PRIVATE_PAGE) {
      reply_json_error(client, 409, "No picture while a PIN or pairing code is on the TV");
    } else if (unsent == 1) reply(client, 404, "text/plain", "No screen to capture\n");
    close(client);
    return;
  }
  if (!strncmp(path, "/screenshot.bmp ", 16)) {
    if (!display_wanted() || display_send_screenshot(client)) {
      reply(client, 404, "text/plain", "No screen to capture\n");
    }
    close(client);
    return;
  }
  struct request request;
  if (parse_tuning_path(path, &request)) {
    reply(client, 404, "text/plain",
      "Use /mux/<hz>[/<mhz>][?tuner=N], /lock/<hz>[/<mhz>][?tuner=N] or /status\n");
    close(client);
    return;
  }
  struct slot *slot = claim_slot(&request, client);
  if (!slot) {
    reply(client, 503, "text/plain", "All tuners busy\n");
    close(client);
    return;
  }
  stream_worker(slot);
}

static void *connection_worker(void *argument) {
  handle_client((int)(intptr_t)argument);
  leave_connection();
  return NULL;
}

static void start_connection(int client) {
  if (!enter_connection(box_only_client(client))) {
    reply(client, 503, "text/plain", "Busy. Try again\n");
    close(client);
    return;
  }
  pthread_attr_t attributes;
  pthread_attr_init(&attributes);
  pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
  pthread_attr_setstacksize(&attributes, CONNECTION_STACK_BYTES);
  pthread_t thread;
  const int failed = pthread_create(&thread, &attributes, connection_worker,
    (void *)(intptr_t)client);
  pthread_attr_destroy(&attributes);
  if (failed) {
    leave_connection();
    close(client);
  }
}

static int enter_connection(int local) {
  const int limit = CONNECTION_LIMIT + (local ? LOCAL_CONNECTION_RESERVE : 0);
  pthread_mutex_lock(&connections_lock);
  const int room = connections < limit;
  if (room) connections++;
  const int first_refusal = !room && !connections_full;
  connections_full = !room;
  pthread_mutex_unlock(&connections_lock);
  if (first_refusal) say("BUSY", "CONNECTIONS=%d", CONNECTION_LIMIT);
  return room;
}

static void leave_connection(void) {
  pthread_mutex_lock(&connections_lock);
  connections--;
  pthread_mutex_unlock(&connections_lock);
}

static void set_state(struct slot *slot, int state) {
  pthread_mutex_lock(&slots_lock);
  slot->state = state;
  pthread_mutex_unlock(&slots_lock);
}

static void *stream_worker(void *argument) {
  struct slot *slot = argument;
  say("ALLOCATE", "TUNER=%d FREQUENCY=%u BANDWIDTH=%u", slot->tag, slot->frequency_hz,
    slot->bandwidth_mhz);
  const int rc = stream_mux(slot);
  say("RELEASE", "TUNER=%d FREQUENCY=%u RC=%d BYTES=%llu", slot->tag, slot->frequency_hz, rc,
    slot->bytes);
  close(slot->client);
  pthread_mutex_lock(&slots_lock);
  slot->last_error = rc;
  slot->checking_signal = 0;
  slot->client = -1;
  slot->state = IDLE;
  pthread_mutex_unlock(&slots_lock);
  return NULL;
}

static int start_tune(struct slot *slot) {
  if (tuner_layout_is_lost()) {
    say("TUNE_REFUSED", "TUNER=%d REASON=TUNER_LAYOUT_LOST", slot->tag);
    return -1;
  }
  tuner_layout_set_frequency(slot->module, slot->frequency_hz / 1000, slot->bandwidth_mhz);
  const int rc = DTV_frontend_Tune(slot->module);
  if (rc) {
    say("TUNE_FAILED", "TUNER=%d FREQUENCY=%u RC=%d BUS=%u ADDRESS=%x", slot->tag, slot->frequency_hz,
      rc, tuner_layout_bus(slot->module), tuner_layout_demodulator(slot->module));
  }
  return rc;
}

static int tune_and_wait_for_lock(struct slot *slot) {
  if (start_tune(slot)) return 0;
  for (int attempt = 1; attempt <= LOCK_ATTEMPTS; attempt++) {
    if (signal_check_stopped(slot) || nobody_waits(slot->client, slot->lock_only)) return 0;
    const int status = DTV_frontend_GetLockStatus(slot->module);
    if (status == 1) return 1;
    if (status < 0) return 0;
  }
  return 0;
}

static int tune_and_lock(struct slot *slot) {
  note_lock(slot, 0);
  const int locked = slot->lock_only && polls_without_waiting(slot)
    ? lock_beside_other_tuners(slot)
    : lock_alone(slot);
  note_lock(slot, locked);
  return locked;
}

static int polls_without_waiting(const struct slot *slot) {
  return tuner_layout_uses_lock_call(slot->module, (word)(uintptr_t)MXL101SF_HY_LockStatus);
}

static void note_lock(struct slot *slot, int locked) {
  pthread_mutex_lock(&slots_lock);
  slot->has_lock = locked;
  pthread_mutex_unlock(&slots_lock);
}

static int tune_beside(void *argument) {
  pthread_mutex_lock(&frontend_lock);
  wake_tuners_locked("TUNE");
  const int failed = start_tune(argument);
  pthread_mutex_unlock(&frontend_lock);
  return failed;
}

static int locked_now(void *argument) {
  const struct slot *slot = argument;
  const word *module = slot->module;
  word answer[4] = {0};
  pthread_mutex_lock(&frontend_lock);
  HY_MXL101SF_HY_setAddInfo(tuner_layout_bus(module), tuner_layout_demodulator(module),
    tuner_layout_tuner_address(module));
  const int failed = MxLWare_API_GetDemodStatus(DEMOD_STREAM_LOCK, answer);
  pthread_mutex_unlock(&frontend_lock);
  return !failed && answer[DEMOD_LOCKED_WORD] == 1;
}

static int check_stopped(void *argument) {
  return signal_check_stopped(argument);
}

static int lock_beside_other_tuners(struct slot *slot) {
  static const struct lock_search_hooks hooks = {tune_beside, locked_now, check_stopped, pause_ms};
  return lock_search_run(&hooks, slot);
}

static int lock_alone(struct slot *slot) {
  pthread_mutex_lock(&frontend_lock);
  wake_tuners_locked("TUNE");
  const int locked = !signal_check_stopped(slot) && tune_and_wait_for_lock(slot);
  pthread_mutex_unlock(&frontend_lock);
  return locked;
}

static int looks_like_a_buffer_size(word bytes) {
  return bytes >= RECPUMP_SMALLEST_BUFFER && bytes <= RECPUMP_LARGE_BUFFER;
}

static int words_are_empty(const word *settings, int first, int count) {
  for (int i = 0; i < count; i++) if (settings[first + i]) return 0;
  return 1;
}

static void *open_recpump(word *settings) {
  NEXUS_Recpump_GetDefaultOpenSettings(settings);
  const word default_size = settings[RECPUMP_DATA_BUFFER_SIZE];
  if (!looks_like_a_buffer_size(default_size)) {
    say("RECPUMP_USUAL_BUFFER", "WORD=%u", default_size);
    return NEXUS_Recpump_Open(NEXUS_ANY_ID, settings);
  }
  settings[RECPUMP_DATA_BUFFER_SIZE] = RECPUMP_LARGE_BUFFER;
  void *pump = NEXUS_Recpump_Open(NEXUS_ANY_ID, settings);
  if (pump) return pump;
  say("RECPUMP_SMALL_BUFFER", "WANTED=%u USING=%u", RECPUMP_LARGE_BUFFER, default_size);
  settings[RECPUMP_DATA_BUFFER_SIZE] = default_size;
  return NEXUS_Recpump_Open(NEXUS_ANY_ID, settings);
}

static int has_pid(const struct mux *mux, uint16_t pid) {
  for (unsigned i = 0; i < mux->count; i++) if (mux->pids[i] == pid) return 1;
  return 0;
}

static void want_pid(struct mux *mux, uint16_t pid) {
  if (has_pid(mux, pid) || mux->count == MAX_PIDS) return;
  mux->pids[mux->count++] = pid;
}

static void ignore_data_ready(void *context, int param) {
  (void)context;
  (void)param;
}

static const int watched_callback_words[3] = {4, 8, 11};
static const int parser_callback_words[3] = {10, 13, 16};
static const char *const parser_callback_names[3] = {"cc", "tei", "length"};

static void count_parser_callback(void *context, int param) {
  struct mux *mux = context;
  if (param >= 0 && param < 3) __sync_fetch_and_add(&mux->parser_counts[param], 1);
}

static int is_free_for(word value, void (*callback)(void *, int)) {
  return !value || value == (word)(uintptr_t)callback;
}

static int parser_callbacks_fit(const struct mux *mux) {
  void *const band = (void *)(uintptr_t)mux->parser_band;
  if (!nexus_size_fits(NEXUS_SIZE_PARSER_BAND, band)) return 0;
  for (int i = 0; i < 3; i++) {
    const word callback = mux->parser_settings[parser_callback_words[i]];
    if (!is_free_for(callback, count_parser_callback)) return 0;
  }
  return 1;
}

static void watch_parser_band(struct mux *mux) {
  NEXUS_ParserBand_GetSettings(mux->parser_band, mux->parser_settings);
  const unsigned char *flags = (const unsigned char *)mux->parser_settings;
  say("PARSER_BAND", "BAND=%u SOURCE=%u INPUT=%u CC_CHECK=%u TEI_IGNORE=%u", mux->parser_band,
    mux->parser_settings[0], mux->parser_settings[1], flags[24], flags[25]);
  if (!parser_callbacks_fit(mux)) {
    say("PARSER_BAND", "BAND=%u ERROR_COUNTERS=OFF", mux->parser_band);
    return;
  }
  for (int i = 0; i < 3; i++) {
    const int word_index = parser_callback_words[i];
    mux->parser_settings[word_index] = (word)(uintptr_t)count_parser_callback;
    mux->parser_settings[word_index + 1] = (word)(uintptr_t)mux;
    mux->parser_settings[word_index + 2] = (word)i;
  }
  if (NEXUS_ParserBand_SetSettings(mux->parser_band, mux->parser_settings)) {
    say("PARSER_BAND", "BAND=%u SET_FAILED", mux->parser_band);
  }
}

static void count_callback(void *context, int param) {
  struct mux *mux = context;
  if (param >= 0 && param < 3) __sync_fetch_and_add(&mux->callback_counts[param], 1);
}

static void watch_callbacks(struct mux *mux) {
  if (!nexus_size_fits(NEXUS_SIZE_RECPUMP, mux->pump)) return;
  for (int i = 0; i < 3; i++) {
    const int word_index = watched_callback_words[i];
    if (!words_are_empty(mux->pump_settings, word_index, CALLBACK_WORDS)) continue;
    mux->pump_settings[word_index] = (word)(uintptr_t)count_callback;
    mux->pump_settings[word_index + 1] = (word)(uintptr_t)mux;
    mux->pump_settings[word_index + 2] = (word)i;
  }
}

static int open_mux(struct mux *mux, word *module) {
  memset(mux, 0, sizeof *mux);
  mux->parser_band = tuner_layout_parser_band(module);
  if (!mux->parser_band) return 19;
  if (DTV_frontend_ConnectParserBand(module, mux->parser_band)) return 20;
  watch_parser_band(mux);
  return open_pump(mux);
}

static int open_pump(struct mux *mux) {
  mux->pump = open_recpump(mux->open_settings);
  if (!mux->pump) return 21;
  NEXUS_PidChannel_GetDefaultSettings(mux->pid_settings);
  NEXUS_Recpump_GetDefaultAddPidChannelSettings(mux->add_settings);
  NEXUS_Recpump_GetSettings(mux->pump, mux->pump_settings);
  if (words_are_empty(mux->pump_settings, RECPUMP_DATA_READY_CALLBACK, CALLBACK_WORDS)) {
    mux->pump_settings[RECPUMP_DATA_READY_CALLBACK] = (word)(uintptr_t)ignore_data_ready;
  } else {
    say("RECPUMP_SETTINGS", "DATA_READY_WORD=%#x KEPT",
      mux->pump_settings[RECPUMP_DATA_READY_CALLBACK]);
  }
  watch_callbacks(mux);
  return NEXUS_Recpump_SetSettings(mux->pump, mux->pump_settings) ? 27 : 0;
}

static int open_new_channels(struct mux *mux) {
  for (; mux->opened < mux->count; mux->opened++) {
    const unsigned i = mux->opened;
    mux->channels[i] = NEXUS_PidChannel_Open(mux->parser_band, mux->pids[i], mux->pid_settings);
    if (!mux->channels[i]) return 22;
    if (NEXUS_Recpump_AddPidChannel(mux->pump, mux->channels[i], mux->add_settings)) {
      NEXUS_PidChannel_Close(mux->channels[i]);
      mux->channels[i] = NULL;
      return 22;
    }
  }
  return 0;
}

static int add_new_channels(struct mux *mux) {
  if (mux->opened == mux->count) return 0;
  NEXUS_Recpump_Stop(mux->pump);
  const int opened = open_new_channels(mux);
  if (opened) return opened;
  return NEXUS_Recpump_Start(mux->pump) ? 23 : 0;
}

static void close_mux(struct mux *mux, int started) {
  if (!mux->pump) return;
  if (started) NEXUS_Recpump_Stop(mux->pump);
  NEXUS_Recpump_RemoveAllPidChannels(mux->pump);
  for (unsigned i = 0; i < mux->count; i++) {
    if (mux->channels[i]) NEXUS_PidChannel_Close(mux->channels[i]);
  }
  NEXUS_Recpump_Close(mux->pump);
  mux->pump = NULL;
}

static const unsigned char *section_of(const unsigned char *packet) {
  if (!(packet[1] & 0x40)) return NULL;
  const unsigned adaptation = (packet[3] & 0x20) ? 1u + packet[4] : 0u;
  const unsigned pointer_at = 4 + adaptation;
  if (pointer_at >= TS_PACKET) return NULL;
  const unsigned section_at = pointer_at + 1 + packet[pointer_at];
  return section_at + 3 < TS_PACKET ? packet + section_at : NULL;
}

static unsigned section_end(const unsigned char *section, const unsigned char *packet) {
  const unsigned length = 3 + (((section[1] & 0x0f) << 8) | section[2]);
  const unsigned room = (unsigned)(packet + TS_PACKET - section);
  return (length < room ? length : room) - 4;
}

static void read_pat(struct mux *mux, const unsigned char *packet) {
  const unsigned char *section = section_of(packet);
  if (!section || section[0] != 0x00 || mux->pat_seen) return;
  const unsigned end = section_end(section, packet);
  for (unsigned at = 8; at + 4 <= end && mux->programs < MAX_PROGRAMS; at += 4) {
    const unsigned program = (section[at] << 8) | section[at + 1];
    const uint16_t pid = ((section[at + 2] & 0x1f) << 8) | section[at + 3];
    if (program) mux->pmt_pids[mux->programs++] = pid;
  }
  mux->pat_seen = 1;
}

static void read_pmt(struct mux *mux, const unsigned char *packet, uint16_t pid) {
  const unsigned char *section = section_of(packet);
  if (!section || section[0] != 0x02) return;
  for (unsigned p = 0; p < mux->programs; p++) {
    if (mux->pmt_pids[p] != pid || mux->pmt_seen[p]) continue;
    const unsigned end = section_end(section, packet);
    want_pid(mux, ((section[8] & 0x1f) << 8) | section[9]);
    unsigned at = 12 + (((section[10] & 0x0f) << 8) | section[11]);
    while (at + 5 <= end) {
      want_pid(mux, ((section[at + 1] & 0x1f) << 8) | section[at + 2]);
      at += 5 + (((section[at + 3] & 0x0f) << 8) | section[at + 4]);
    }
    mux->pmt_seen[p] = 1;
  }
}

static int all_pmts_seen(const struct mux *mux) {
  if (!mux->pat_seen) return 0;
  for (unsigned p = 0; p < mux->programs; p++) if (!mux->pmt_seen[p]) return 0;
  return 1;
}

static void read_packets(struct mux *mux, const unsigned char *data, word size) {
  for (word i = 0; i < size; i++) {
    if (!mux->partial_size && data[i] != 0x47) continue;
    mux->partial[mux->partial_size++] = data[i];
    if (mux->partial_size < TS_PACKET) continue;
    mux->partial_size = 0;
    const uint16_t pid = ((mux->partial[1] & 0x1f) << 8) | mux->partial[2];
    if (pid == 0) read_pat(mux, mux->partial);
    else read_pmt(mux, mux->partial, pid);
  }
}

static int discover_programs(struct slot *slot) {
  struct mux *mux = &slot->mux;
  const int64_t deadline = monotonic_ms() + DISCOVERY_MS;
  int pmts_requested = 0;
  while (monotonic_ms() < deadline) {
    if (signal_check_stopped(slot)) return 34;
    const void *buffer = NULL;
    word size = 0;
    if (NEXUS_Recpump_GetDataBuffer(mux->pump, &buffer, &size)) return 25;
    if (size && buffer) {
      read_packets(mux, buffer, size);
      NEXUS_Recpump_DataReadComplete(mux->pump, size);
    }
    if (mux->pat_seen && !pmts_requested) {
      for (unsigned p = 0; p < mux->programs; p++) want_pid(mux, mux->pmt_pids[p]);
      const int added = add_new_channels(mux);
      if (added) return added;
      pmts_requested = 1;
    }
    if (pmts_requested && all_pmts_seen(mux)) return 0;
    if (!size) pause_ms(10);
  }
  return mux->pat_seen ? 0 : 28;
}

static int client_gone(int client) {
  struct pollfd check = {client, POLLIN, 0};
  if (poll(&check, 1, 0) <= 0) return 0;
  if (check.revents & (POLLHUP | POLLERR)) return 1;
  char scratch[256];
  return recv(client, scratch, sizeof scratch, MSG_DONTWAIT) == 0;
}

static int send_stream_header(int client) {
  static const char header[] =
    "HTTP/1.1 200 OK\r\nContent-Type: video/mp2t\r\nConnection: close\r\n"
    "Cache-Control: no-store\r\n\r\n";
  struct timeval timeout = {SEND_TIMEOUT_S, 0};
  setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
  return send_all(client, header, sizeof header - 1);
}

static void wall_clock(char *out, size_t size) {
  struct timespec now;
  clock_gettime(CLOCK_REALTIME, &now);
  struct tm local;
  localtime_r(&now.tv_sec, &local);
  const size_t used = strftime(out, size, "%H:%M:%S", &local);
  snprintf(out + used, size - used, ".%03ld", now.tv_nsec / 1000000L);
}

static void report_stall(const struct slot *slot, const char *where, long ms) {
  if (ms < STALL_LOG_MS) return;
  char when[32];
  wall_clock(when, sizeof when);
  say("STALL", "TUNER=%d WHERE=%s MS=%ld AT=%s", slot->tag, where, ms, when);
}

static void report_parser_callbacks(const struct slot *slot, unsigned seen[3]) {
  const struct mux *mux = &slot->mux;
  for (int i = 0; i < 3; i++) {
    const unsigned count = mux->parser_counts[i];
    if (count == seen[i]) continue;
    char when[32];
    wall_clock(when, sizeof when);
    say("PARSER_ERROR", "TUNER=%d KIND=%s COUNT=%u AT=%s", slot->tag, parser_callback_names[i],
      count, when);
    seen[i] = count;
  }
}

static void report_callbacks(const struct slot *slot, unsigned seen[3]) {
  const struct mux *mux = &slot->mux;
  for (int i = 0; i < 3; i++) {
    const unsigned count = mux->callback_counts[i];
    if (count == seen[i]) continue;
    char when[32];
    wall_clock(when, sizeof when);
    say("CALLBACK", "TUNER=%d WORD=%d COUNT=%u AT=%s", slot->tag, watched_callback_words[i], count,
      when);
    seen[i] = count;
  }
}

static int relay(struct slot *slot) {
  struct mux *mux = &slot->mux;
  int64_t last_data = monotonic_ms();
  unsigned callbacks_seen[3] = {0};
  unsigned parser_seen[3] = {0};
  ts_errors_reset(&slot->errors);
  present_programmes_start(&slot->present_programmes);
  int64_t previous_pass = monotonic_ms();
  for (;;) {
    const int64_t pass_started = monotonic_ms();
    report_stall(slot, "loop", pass_started - previous_pass);
    previous_pass = pass_started;
    if (client_gone(slot->client)) return 0;
    report_callbacks(slot, callbacks_seen);
    report_parser_callbacks(slot, parser_seen);
    const void *buffer = NULL;
    word size = 0;
    const int64_t read_started = monotonic_ms();
    const int read_failed = NEXUS_Recpump_GetDataBuffer(mux->pump, &buffer, &size);
    report_stall(slot, "GetDataBuffer", monotonic_ms() - read_started);
    if (read_failed) return 25;
    if (!size || !buffer) {
      if (monotonic_ms() - last_data > STALL_MS) return 33;
      pause_ms(10);
      continue;
    }
    last_data = monotonic_ms();
    const word chunk = size > SEND_CHUNK ? SEND_CHUNK : size;
    const int64_t send_started = monotonic_ms();
    const int send_failed = send_all(slot->client, buffer, chunk);
    report_stall(slot, "send", monotonic_ms() - send_started);
    if (send_failed) return 0;
    note_stream_errors(slot->frequency_hz, &slot->errors, buffer, chunk);
    present_programmes_feed(&slot->present_programmes, buffer, chunk, last_data);
    const int64_t complete_started = monotonic_ms();
    NEXUS_Recpump_DataReadComplete(mux->pump, chunk);
    report_stall(slot, "DataReadComplete", monotonic_ms() - complete_started);
    pthread_mutex_lock(&slots_lock);
    slot->bytes += chunk;
    pthread_mutex_unlock(&slots_lock);
  }
}

void freetvboxd_live_given_up_source(freetvboxd_given_up_fn given_up) {
  live_given_up = given_up;
}

static int nobody_waits(int client, int lock_only) {
  return client < 0 && !lock_only && live_given_up && live_given_up();
}

int freetvboxd_live_claim(uint32_t frequency_hz, uint32_t **module) {
  const struct request request = {0, 0, frequency_hz, DEFAULT_BANDWIDTH_MHZ};
  return start_live_slot(claim_slot(&request, -1), module);
}

int freetvboxd_live_claim_from_guide_grab(uint32_t frequency_hz, uint32_t **module) {
  const struct request request = {0, 0, frequency_hz, DEFAULT_BANDWIDTH_MHZ};
  return start_live_slot(take_slot_from_guide_grab(&request), module);
}

int freetvboxd_live_claim_from_outside_stream(uint32_t frequency_hz, uint32_t **module) {
  if (!outside_stream_active()) return FREETVBOXD_LIVE_BUSY;
  struct outside_stream_wait outside = outside_stream_wait_start(monotonic_ms(), 1);
  int64_t deadline = stop_outside_streams_for_tv(&outside);
  if (!outside.stopped) return FREETVBOXD_LIVE_BUSY;
  const struct request request = {0, 0, frequency_hz, DEFAULT_BANDWIDTH_MHZ};
  struct slot *slot = try_claim_slot(&request, -1);
  while (!slot && monotonic_ms() < deadline && !nobody_waits(-1, 0)) {
    take_back_signal_check_slot();
    if (outside_stream_wait_turn(&outside, monotonic_ms())) {
      const int64_t later = stop_outside_streams_for_tv(&outside);
      if (later > deadline) deadline = later;
    }
    pause_ms(100);
    slot = try_claim_slot(&request, -1);
  }
  if (slot) outside_stream_note(OUTSIDE_STREAM_FOR_TV);
  return start_live_slot(slot, module);
}

static struct slot *take_slot_from_guide_grab(const struct request *request) {
  const int64_t deadline = monotonic_ms() + GUIDE_GRAB_HANDOVER_MS;
  int cut = 0;
  struct slot *slot = try_claim_slot(request, -1);
  while (!slot && monotonic_ms() < deadline && !nobody_waits(-1, 0)) {
    if (!take_back_signal_check_slot() && !cut) cut = cut_guide_grab_stream();
    pause_ms(100);
    slot = try_claim_slot(request, -1);
  }
  release_kept_slots();
  return slot;
}

static int cut_guide_grab_stream(void) {
  pthread_mutex_lock(&slots_lock);
  struct slot *slot = streaming_slot();
  if (slot) {
    slot->kept_for_live = 1;
    shutdown(slot->client, SHUT_RDWR);
  }
  pthread_mutex_unlock(&slots_lock);
  if (slot) say("PREEMPT", "TUNER=%d FREQUENCY=%u GUIDE_GRAB", slot->tag, slot->frequency_hz);
  return slot != NULL;
}

static struct slot *streaming_slot(void) {
  for (int i = 0; i < TUNERS; i++) {
    if (slots[i].state == STREAMING && !slots[i].lock_only) return &slots[i];
  }
  return NULL;
}

static void release_kept_slots(void) {
  pthread_mutex_lock(&slots_lock);
  for (int i = 0; i < TUNERS; i++) slots[i].kept_for_live = 0;
  pthread_mutex_unlock(&slots_lock);
}

static int start_live_slot(struct slot *slot, uint32_t **module) {
  if (!slot) return FREETVBOXD_LIVE_BUSY;
  say("ALLOCATE", "TUNER=%d FREQUENCY=%u LIVE", slot->tag, slot->frequency_hz);
  if (!tune_and_lock(slot)) {
    pthread_mutex_lock(&slots_lock);
    slot->last_error = 9;
    slot->state = IDLE;
    pthread_mutex_unlock(&slots_lock);
    return FREETVBOXD_LIVE_NO_LOCK;
  }
  set_state(slot, LIVE);
  note_tv_tuners();
  *module = slot->module;
  return slot->tag;
}

void freetvboxd_live_release(int tag) {
  if (tag < 1 || tag > TUNERS) return;
  struct slot *slot = &slots[tag - 1];
  say("RELEASE", "TUNER=%d FREQUENCY=%u LIVE", slot->tag, slot->frequency_hz);
  pthread_mutex_lock(&slots_lock);
  slot->last_error = 0;
  slot->state = IDLE;
  pthread_mutex_unlock(&slots_lock);
  note_tv_tuners();
}

struct freetvboxd_tap {
  struct mux mux;
  struct ts_errors errors;
  const void *read_data;
  int tag;
  int started;
};

struct freetvboxd_tap *freetvboxd_tap_open(int tag, const uint16_t *pids, unsigned count) {
  if (tag < 1 || tag > TUNERS) return NULL;
  struct freetvboxd_tap *tap = calloc(1, sizeof *tap);
  if (!tap) return NULL;
  tap->tag = tag;
  struct mux *mux = &tap->mux;
  mux->parser_band = tuner_layout_parser_band(slots[tag - 1].module);
  int rc = mux->parser_band ? open_pump(mux) : 19;
  for (unsigned i = 0; i < count && !rc; i++) want_pid(mux, pids[i]);
  if (!rc) rc = open_new_channels(mux);
  if (!rc) rc = NEXUS_Recpump_Start(mux->pump) ? 23 : 0;
  tap->started = !rc;
  say("TAP_OPEN", "TUNER=%d BAND=%u PIDS=%u RC=%d", tag, mux->parser_band, mux->count, rc);
  if (!rc) return tap;
  close_mux(mux, 0);
  free(tap);
  return NULL;
}

int freetvboxd_tap_add_pids(struct freetvboxd_tap *tap, const uint16_t *pids, unsigned count) {
  for (unsigned i = 0; i < count; i++) want_pid(&tap->mux, pids[i]);
  const int rc = add_new_channels(&tap->mux);
  ts_errors_reset(&tap->errors);
  say("TAP_ADD", "TUNER=%d PIDS=%u RC=%d", tap->tag, tap->mux.count, rc);
  return rc;
}

int freetvboxd_tap_read(struct freetvboxd_tap *tap, const void **data, uint32_t *size) {
  *data = NULL;
  *size = 0;
  const int rc = NEXUS_Recpump_GetDataBuffer(tap->mux.pump, data, size);
  tap->read_data = rc ? NULL : *data;
  return rc;
}

static void note_tap_errors(struct freetvboxd_tap *tap, uint32_t size) {
  const struct slot *slot = &slots[tap->tag - 1];
  const unsigned found = ts_errors_feed(&tap->errors, tap->read_data, size);
  if (!found) return;
  pthread_mutex_lock(&slots_lock);
  const int stream_counts_them = slot->state == STREAMING && !slot->lock_only;
  const uint32_t frequency_hz = slot->frequency_hz;
  pthread_mutex_unlock(&slots_lock);
  if (!stream_counts_them) signal_check_note_errors(frequency_hz, found);
}

void freetvboxd_tap_consumed(struct freetvboxd_tap *tap, uint32_t size) {
  if (tap->read_data) note_tap_errors(tap, size);
  NEXUS_Recpump_DataReadComplete(tap->mux.pump, size);
}

void freetvboxd_tap_close(struct freetvboxd_tap *tap) {
  if (!tap) return;
  close_mux(&tap->mux, tap->started);
  say("TAP_CLOSE", "TUNER=%d", tap->tag);
  free(tap);
}

static int reply_lock(struct slot *slot) {
  const int64_t started = monotonic_ms();
  struct freetvboxd_signal signal = {FREETVBOXD_SIGNAL_NO_LOCK, 0, 0};
  const int locked = tune_and_lock(slot);
  const long ms = (long)(monotonic_ms() - started);
  if (locked) signal.strength_percent = strength_percent_of(slot);
  const int sampled = locked && !slot->asked_from_network;
  if (sampled) signal.errors = count_errors(slot);
  if (signal_check_stopped(slot)) {
    reply(slot->client, 503, "text/plain", "All tuners busy\n");
    return 9;
  }
  char errors[24] = "";
  if (sampled && signal.errors != FREETVBOXD_SIGNAL_UNREADABLE) {
    snprintf(errors, sizeof errors, ",\"errors\":%d", signal.errors);
  }
  char body[200];
  snprintf(body, sizeof body,
    "{\"tuner\":%d,\"frequency\":%u,\"bandwidth\":%u,\"locked\":%s,\"ms\":%ld,"
    "\"strength\":%d%s}\n", slot->tag, slot->frequency_hz, slot->bandwidth_mhz,
    locked ? "true" : "false", ms, signal.strength_percent, errors);
  reply(slot->client, 200, "application/json", body);
  return locked ? 0 : 9;
}

static int open_stream(struct slot *slot, int *started) {
  struct mux *mux = &slot->mux;
  int rc = open_mux(mux, slot->module);
  for (unsigned i = 0; i < PSI_PID_COUNT && !rc; i++) want_pid(mux, psi_pids[i]);
  if (!rc) rc = open_new_channels(mux);
  *started = !rc && !NEXUS_Recpump_Start(mux->pump);
  if (!rc && !*started) rc = 23;
  if (!rc) rc = discover_programs(slot);
  if (!rc) rc = add_new_channels(mux);
  return rc;
}

static int stream_mux(struct slot *slot) {
  struct mux *mux = &slot->mux;
  if (slot->lock_only) return reply_lock(slot);
  if (!tune_and_lock(slot)) {
    reply(slot->client, 503, "text/plain", "No lock\n");
    return 9;
  }
  int started = 0;
  int rc = open_stream(slot, &started);
  if (rc) {
    reply(slot->client, 503, "text/plain", "Tuner setup failed\n");
    close_mux(mux, started);
    return rc;
  }
  pthread_mutex_lock(&slots_lock);
  slot->pids = mux->count;
  pthread_mutex_unlock(&slots_lock);
  say("STREAMING", "TUNER=%d FREQUENCY=%u PROGRAMS=%u PIDS=%u", slot->tag, slot->frequency_hz,
    mux->programs, mux->count);
  set_state(slot, STREAMING);
  rc = send_stream_header(slot->client) ? 0 : relay(slot);
  set_state(slot, CLOSING);
  close_mux(mux, 1);
  return rc;
}

static void say(const char *stage, const char *format, ...) {
  va_list args;
  va_start(args, format);
  fprintf(stdout, "FREETVBOXD %s ", stage);
  vfprintf(stdout, format, args);
  fputc('\n', stdout);
  va_end(args);
}

static void reply_schedule(int client, const char *rest) {
  if (!strncmp(rest, "clashes ", 8)) {
    char *json = schedule_describe_json();
    if (json) reply(client, 200, "application/json", json);
    else reply(client, 500, "text/plain", "No schedule\n");
    free(json);
    return;
  }
  if (!strncmp(rest, "stopping?uuid=", 14)) {
    char uuid[40] = "";
    const size_t length = strspn(rest + 14, "0123456789abcdef");
    if (length < sizeof uuid) memcpy(uuid, rest + 14, length);
    const int noted = uuid[0] && stopped_episodes_note(uuid);
    schedule_forget_clash(uuid);
    reply(client, 200, "application/json", noted ? "{\"noted\":true}\n" : "{\"noted\":false}\n");
    return;
  }
  if (!strncmp(rest, "priority?", 9)) {
    reply_priority_move(client, rest + 9);
    return;
  }
  reply(client, 404, "text/plain", "Use /schedule/clashes, /schedule/priority?id=&step= or /schedule/stopping?uuid=\n");
}

static void reply_record_by_time(int client, const char *method, const char *rest,
  const char *request_text) {
  const int post = !strcmp(method, "POST");
  const int options = !strcmp(method, "GET") && !strncmp(rest, " ", 1);
  const int check = post && !strncmp(rest, "/check ", 7);
  const int create = post && !strncmp(rest, " ", 1);
  if (!options && !check && !create) {
    reply_json_error(client, 404, "Use GET or POST " RECORD_BY_TIME_PATH ", or POST "
      RECORD_BY_TIME_PATH "/check");
    return;
  }
  char *body = post ? read_developer_body(client, request_text) : NULL;
  const struct record_by_time_answer answer = options ? record_by_time_options()
    : check ? record_by_time_check(body) : record_by_time_create(body);
  free(body);
  if (answer.problem) reply_json_error(client, answer.status, answer.problem);
  else reply_built_json(client, answer.json);
}

static void reply_priority_move(int client, const char *query) {
  char id[UI_TEXT] = "";
  int step = 0;
  const char *id_at = strstr(query, "id=");
  const char *step_at = strstr(query, "step=");
  if (id_at) sscanf(id_at + 3, "%63[0-9a-z-]", id);
  if (step_at) step = atoi(step_at + 5);
  if (!id[0] || !step || schedule_move_priority(id, step)) {
    reply(client, 404, "application/json", "{\"moved\":false}\n");
    return;
  }
  reply(client, 200, "application/json", "{\"moved\":true}\n");
}
