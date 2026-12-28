#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "bt_bond.h"
#include "bsa_sizes.h"
#include "bt_audio.h"
#include "bt_bsa.h"
#include "bt_connect_scan.h"
#include "bt_device_kind.h"
#include "bt_gatt_cache.h"
#include "bt_hid_device.h"
#include "bt_keymap.h"
#include "bt_pad.h"
#include "bt_service.h"
#include "disk_flush.h"
#include "monotonic.h"
#include "remote.h"
#include "voice_clip.h"
#include "voice_link.h"
#include "voice_press.h"

#define BSA_SERVER "/home/hybroad/bin/bsa_server"
#define BT_SHARE "/home/hybroad/share/bluetooth"
#define PATCH_FILE BT_SHARE "/ap6105_usb.hcd"
#define DEVICE_PATH "/dev/btusb0"
#define DEVICE_MAJOR 180
#define DEVICE_MINOR 194
#define BOND_FILE "remote.bond"
#define GATT_CACHE_FILE "remote.gatt"
#define LOCAL_KEYS_FILE "local-keys"
#define VOICE_FLAG_FILE "voice-capture"
#define VOICE_FILE "voice.raw"
#define KEY_LOG_FLAG_FILE "key-log"
#define SERVER_LOG "bsa_server.log"
#define SERVER_PID "bsa_server.pid"
#define PATH_BYTES 256
#define OPEN_ATTEMPTS 30
#define OPEN_RETRY_MS 500
#define STOP_WAIT_MS 3000
#define TICK_MS 50
#define REPEAT_DELAY_MS 500
#define REPEAT_INTERVAL_MS 150
#define REPEAT_LIMIT_MS 30000
#define SCAN_SECONDS 10
#define PAIR_SEARCH_MS 30000
#define PAIR_CONNECT_MS 30000
#define PAIR_ATTEMPTS 3
#define PAIR_RETRY_MS 500
#define PAIR_ATTEMPT_MS 12000
#define HID_SECURITY_FAILED 421
#define NAME_WAIT_MS 1000
#define SCAN_STOP_MS 1000
#define REPORT_EVERY_RESULT 1
#define AFTER_RESTART_VARIABLE "FREETVBOX_BT_AFTER_RESTART"
#define PAIR_AFTER_RESTART "pair"
#define CURE_DELAY_MS 3000
#define OPEN_FILES_LIMIT 256
#define BATTERY_WAIT_MS 10000
#define BATTERY_DELAY_MS 3000
#define CACHE_TRUST_MS 8000
#define CONNECT_SCAN_INTERVAL 48
#define CONNECT_SCAN_WINDOW 48
#define REPORT_LOG_BYTES 16
#define DROP_LOG_LIMIT 5
#define HID_SERVICE_UUID 0x1812
#define BATTERY_SERVICE_UUID 0x180f
#define BATTERY_LEVEL_UUID 0x2a19
#define EIR_BYTES 240
#define NO_RSSI (-1000)
#define HTTP_PORT 9990
#define HTTP_TIMEOUT_MS 500
#define VOICE_LEVEL_INTERVAL_MS 100
#define VOICE_DECODE_TIMEOUT_SECONDS 15

enum pair_phase { PAIR_IDLE, PAIR_SEARCHING, PAIR_CONNECTING, PAIR_READING, PAIR_SAVING };
enum battery_phase { BATTERY_IDLE, BATTERY_WANTED, BATTERY_OPENING, BATTERY_READING };

struct candidate {
  int found;
  int limited;
  int rssi;
  long long seen_at;
  uint8_t address[BT_ADDRESS_BYTES];
  uint8_t address_type;
  char name[BT_NAME_BYTES];
};

struct service {
  pthread_mutex_t lock;
  int available;
  int changed;
  enum pair_phase phase;
  long long deadline;
  int scanning;
  long long scan_stop_at;
  int stack_restarted;
  int stack_suspect;
  long long cure_at;
  int attempts;
  long long open_at;
  long long keyless_bond_at;
  int forget_wanted;
  int old_connected;
  uint8_t old_handle;
  const char *result;
  struct candidate candidate;
  struct bt_bond pending;
  int pending_keys;
  struct bt_bond bond;
  int paired;
  int removed_for_pairing;
  int connected;
  uint8_t handle;
  int battery;
  enum battery_phase battery_phase;
  long long battery_deadline;
  uint16_t battery_conn;
  long long battery_not_before;
  uint8_t client_if;
  struct bt_gatt_cache cache;
  struct bt_gatt_cache capture;
  int cache_loading;
  uint16_t cache_conn;
  uint16_t cache_cursor;
  uint16_t cache_served;
  long long cache_served_at;
  long long link_up_at;
  long long hid_open_at;
  int first_report_pending;
  struct bt_key_state keys;
  enum ui_key held;
  int held_from_pad;
  long long held_since;
  long long next_repeat;
  struct voice_press voice;
  long long voice_level_sent;
};

static struct service bt = {
  .lock = PTHREAD_MUTEX_INITIALIZER, .result = "none", .battery = -1, .held = UI_KEY_NONE,
};
static char run_directory[PATH_BYTES] = BT_RUN_DIRECTORY;
static char data_directory[PATH_BYTES] = BT_DATA_DIRECTORY;
static int control_socket = -1;
static char **program_arguments;
static pid_t server_pid;
static struct voice_clip voice_clip;
static int16_t voice_pcm[VOICE_CLIP_SAMPLES_LIMIT];
static int voice_pcm_count;

static void read_directories(void);
static int seed(int argc, char **argv);
static int watch(void);
static int send_command(const char *command);
static int start_bluetooth(void);
static int battery_requests_fit = 1;
static void load_modules(void);
static void load_module(const char *name);
static void make_device(void);
static void stop_stale_servers(void);
static void stop_process(pid_t pid);
static int start_server(void);
static int open_manager(void);
static int set_up_security(void);
static int enable_controller(void);
static int enable_ble_client(void);
static int enable_hid_host(void);
static void set_background_connect(void);
static void speed_up_connect_scan(void);
static void check_connect_scan(const char *when);
static void load_gatt_cache(void);
static void answer_cache_load(const struct bsa_ble_cl_cache_load_msg *load);
static void keep_cache_chunk(const struct bsa_ble_cl_cache_save_msg *save);
static void keep_captured_cache(const uint8_t address[BT_ADDRESS_BYTES]);
static void drop_gatt_cache(const char *reason);
static void run_cache_trust(long long now);
static void note_link_up(const struct bsa_sec_link_up *link);
static void note_link_down(const struct bsa_sec_link_down *link);
static int remote_owns_link(const uint8_t address[BT_ADDRESS_BYTES]);
static int remote_sent_report(uint8_t handle, const uint8_t address[BT_ADDRESS_BYTES]);
static void note_dropped_report(uint8_t handle, const uint8_t address[BT_ADDRESS_BYTES],
  uint16_t length);
static void note_first_report(const uint8_t *report, uint16_t length);
static long long since(long long start, long long now);
static void restore_bond(void);
static void add_bonded_device(const struct bt_bond *bond);
static void drop_unwanted_device(const uint8_t address[BT_ADDRESS_BYTES]);
static void remove_bonded_device(const uint8_t address[BT_ADDRESS_BYTES]);
static void serve(void);
static void handle_command(const char *command);
static void pair_by_command(void);
static void start_pairing(void);
static int cancel_pairing(const char *result);
static void forget_remote(void);
static void run_forget(void);
static void run_cure(long long now);
static void run_pairing(long long now);
static void start_scan(void);
static void stop_scan(long long now);
static void connect_candidate(void);
static void open_candidate(void);
static int plan_retry(long long now);
static void remove_bond_without_key(void);
static int pairing_connects(void);
static const char *take_after_restart(void);
static int may_restart_stack(void);
static void restart_stack(const char *after);
static void finish_pairing(void);
static void keep_keys(struct bt_bond *fresh, const struct bt_bond *kept);
static void run_battery(long long now);
static void request_battery_read(uint16_t conn_id);
static void run_repeat(long long now);
static void send_state(void);
static int send_ui(const char *message);
static void change_key(enum ui_key key, int pressed, int from_pad);
static void send_pad_key(const char *name, int pressed);
static int send_pad_buttons(uint32_t buttons);
static enum ui_key take_held(int from_pad);
static void send_key(enum ui_key key, int pressed, int from_pad);
static void send_key_over_http(enum ui_key key);
static void manager_event(int event, void *message);
static void security_event(int event, void *message);
static void discovery_event(int event, void *message);
static void hid_event(int event, void *message);
static void ble_event(int event, void *message);
static void hid_report(void *buffer);
static void handle_keys(const uint8_t *report, uint16_t length);
static void keep_voice(const uint8_t *report, uint16_t length);
static void handle_voice(const uint8_t *report, uint16_t length);
static void run_voice(long long now);
static void *decode_voice(void *argument);
static void read_candidate(const struct bsa_disc_new *found, struct candidate *out);
static int flag_present(const char *name);
static int same_address(const uint8_t *a, const uint8_t *b);
static void say(const char *format, ...);
static void data_path(char *out, const char *name);
static void run_path(char *out, const char *name);
static int bind_socket(const char *path);
static void sleep_ms(int ms);

int bt_service_main(int argc, char **argv) {
  program_arguments = argv;
  setvbuf(stdout, NULL, _IOLBF, 0);
  signal(SIGPIPE, SIG_IGN);
  read_directories();
  bt_audio_init(run_directory, data_directory);
  const struct bt_pad_sinks pad_sinks = {send_pad_key, send_pad_buttons, send_ui};
  bt_pad_init(run_directory, data_directory, remote_owns_link, &pad_sinks);
  if (argc > 1 && !strcmp(argv[1], "seed")) return seed(argc, argv);
  if (argc > 1 && !strcmp(argv[1], "watch")) return watch();
  if (argc > 2 && !strcmp(argv[1], "send")) return send_command(argv[2]);
  mkdir(run_directory, 0755);
  mkdir(data_directory, 0755);
  char path[PATH_BYTES];
  run_path(path, BT_CONTROL_SOCKET);
  control_socket = bind_socket(path);
  if (control_socket < 0) {
    say("CONTROL_SOCKET_FAILED errno=%d", errno);
    return 1;
  }
  pthread_mutex_lock(&bt.lock);
  data_path(path, BOND_FILE);
  bt.paired = bt_bond_read(path, &bt.bond) == 0;
  const char *after_restart = take_after_restart();
  const int pair_again = after_restart && !strcmp(after_restart, PAIR_AFTER_RESTART);
  bt.stack_restarted = pair_again;
  if (after_restart && !pair_again) bt.result = after_restart;
  pthread_mutex_unlock(&bt.lock);
  load_gatt_cache();
  send_pad_buttons(0);
  if (!bsa_sizes_fit(BSA_PART_CORE) || start_bluetooth()) {
    say("UNAVAILABLE");
    if (after_restart) return 3;
  } else {
    pthread_mutex_lock(&bt.lock);
    bt.available = 1;
    pthread_mutex_unlock(&bt.lock);
    restore_bond();
    bt_pad_restore();
    say("READY paired=%d", bt.paired);
    if (pair_again) start_pairing();
  }
  send_state();
  bt_pad_publish();
  serve();
  return 0;
}

static void read_directories(void) {
  const char *run = getenv("FREETVBOX_BT_RUN");
  const char *data = getenv("FREETVBOX_BT_DATA");
  if (run && *run) snprintf(run_directory, sizeof run_directory, "%s", run);
  if (data && *data) snprintf(data_directory, sizeof data_directory, "%s", data);
}

static int seed(int argc, char **argv) {
  if (argc < 3) {
    fprintf(stderr, "usage: %s seed <security.raw> [descriptor.raw]\n", BT_PROGRAM_NAME);
    return 2;
  }
  static uint8_t security[64 * 1024];
  static uint8_t descriptor[4096];
  FILE *file = fopen(argv[2], "rb");
  if (!file) return 1;
  const size_t security_size = fread(security, 1, sizeof security, file);
  fclose(file);
  size_t descriptor_size = 0;
  if (argc > 3 && (file = fopen(argv[3], "rb"))) {
    descriptor_size = fread(descriptor, 1, sizeof descriptor, file);
    fclose(file);
  }
  struct bt_bond bond;
  if (bt_bond_from_capture(security, security_size, descriptor_size ? descriptor : NULL,
    descriptor_size, &bond)) {
    fprintf(stderr, "no usable bond in %s\n", argv[2]);
    return 1;
  }
  mkdir(data_directory, 0755);
  char path[PATH_BYTES];
  data_path(path, BOND_FILE);
  if (bt_bond_write(path, &bond)) return 1;
  char address[18];
  bt_address_format(bond.address, address, sizeof address);
  printf("SEEDED %s keys=%02x descriptor=%u\n", address, bond.key_mask, bond.descriptor_length);
  return 0;
}

static int watch(void) {
  mkdir(run_directory, 0755);
  char path[PATH_BYTES];
  run_path(path, BT_UI_SOCKET);
  const int listener = bind_socket(path);
  if (listener < 0) return 1;
  send_command("hello");
  char message[BT_MESSAGE_BYTES];
  for (;;) {
    const ssize_t got = recv(listener, message, sizeof message - 1, 0);
    if (got <= 0) continue;
    message[got] = 0;
    printf("%s\n", message);
    fflush(stdout);
  }
}

static int send_command(const char *command) {
  const int sender = socket(AF_UNIX, SOCK_DGRAM, 0);
  if (sender < 0) return 1;
  struct sockaddr_un address = {.sun_family = AF_UNIX};
  snprintf(address.sun_path, sizeof address.sun_path, "%s/%s", run_directory, BT_CONTROL_SOCKET);
  const ssize_t sent = sendto(sender, command, strlen(command), 0, (struct sockaddr *)&address,
    sizeof address);
  close(sender);
  return sent < 0;
}

static int start_bluetooth(void) {
  load_modules();
  make_device();
  stop_stale_servers();
  if (access(DEVICE_PATH, R_OK | W_OK) || start_server()) return 1;
  if (open_manager()) return 1;
  if (set_up_security() || enable_controller()) return 1;
  speed_up_connect_scan();
  enable_ble_client();
  set_background_connect();
  return enable_hid_host();
}

static void load_modules(void) {
  load_module("btusb");
  load_module("bthid");
}

static void load_module(const char *name) {
  char path[PATH_BYTES];
  snprintf(path, sizeof path, "/sys/module/%s", name);
  if (!access(path, F_OK)) return;
  char command[PATH_BYTES * 2];
  snprintf(command, sizeof command, "insmod %s/%s.ko", BT_SHARE, name);
  say("MODULE_LOAD %s status=%d", name, system(command));
}

static void make_device(void) {
  if (!access(DEVICE_PATH, F_OK)) return;
  char command[PATH_BYTES];
  snprintf(command, sizeof command, "mknod %s c %d %d", DEVICE_PATH, DEVICE_MAJOR, DEVICE_MINOR);
  const int status = system(command);
  if (status) say("DEVICE_FAILED status=%d", status);
  chmod(DEVICE_PATH, 0666);
}

static void stop_stale_servers(void) {
  char own_directory[PATH_MAX];
  if (!realpath(run_directory, own_directory)) return;
  for (pid_t pid = 2; pid < 32768; pid++) {
    char path[64];
    char name[32] = "";
    snprintf(path, sizeof path, "/proc/%d/comm", pid);
    FILE *file = fopen(path, "r");
    if (!file) continue;
    const int read = fscanf(file, "%31s", name) == 1;
    fclose(file);
    if (!read || strcmp(name, "bsa_server")) continue;
    char cwd[PATH_BYTES] = "";
    snprintf(path, sizeof path, "/proc/%d/cwd", pid);
    const ssize_t length = readlink(path, cwd, sizeof cwd - 1);
    if (length <= 0) continue;
    cwd[length] = 0;
    if (strcmp(cwd, own_directory)) continue;
    say("STALE_SERVER pid=%d", pid);
    stop_process(pid);
  }
}

static void stop_process(pid_t pid) {
  kill(pid, SIGTERM);
  for (int waited = 0; waited < STOP_WAIT_MS; waited += 100) {
    if (kill(pid, 0)) return;
    waitpid(pid, NULL, WNOHANG);
    sleep_ms(100);
  }
  kill(pid, SIGKILL);
}

static int start_server(void) {
  char log_path[PATH_BYTES];
  char keys_path[PATH_BYTES];
  run_path(log_path, SERVER_LOG);
  data_path(keys_path, LOCAL_KEYS_FILE);
  const pid_t parent = getpid();
  server_pid = fork();
  if (server_pid < 0) return 1;
  if (server_pid == 0) {
    prctl(PR_SET_PDEATHSIG, SIGTERM);
    if (getppid() != parent) _exit(1);
    if (chdir(run_directory)) _exit(1);
    const int output = open(log_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (output >= 0) {
      dup2(output, 1);
      dup2(output, 2);
      close(output);
    }
    execl(BSA_SERVER, "bsa_server", "-d", DEVICE_PATH, "-all=0", "-p", PATCH_FILE, "-k",
      keys_path, (char *)NULL);
    _exit(127);
  }
  char pid_path[PATH_BYTES];
  run_path(pid_path, SERVER_PID);
  FILE *file = fopen(pid_path, "w");
  if (file) {
    fprintf(file, "%d\n", server_pid);
    fclose(file);
  }
  say("SERVER_STARTED pid=%d", server_pid);
  return 0;
}

static int open_manager(void) {
  for (int attempt = 0; attempt < OPEN_ATTEMPTS; attempt++) {
    sleep_ms(OPEN_RETRY_MS);
    if (waitpid(server_pid, NULL, WNOHANG) == server_pid) {
      say("SERVER_EXITED");
      return 1;
    }
    struct bsa_mgt_open request;
    BSA_MgtOpenInit(&request);
    snprintf(request.uipc_path, sizeof request.uipc_path, "%s/", run_directory);
    request.callback = manager_event;
    if (BSA_MgtOpen(&request) == BSA_OK) return 0;
  }
  say("MANAGER_OPEN_FAILED");
  return 1;
}

static int set_up_security(void) {
  struct bsa_sec_set_security request;
  BSA_SecSetSecurityInit(&request);
  request.io_cap = BSA_IO_CAP_NONE;
  request.callback = security_event;
  const uint16_t status = BSA_SecSetSecurity(&request);
  if (status != BSA_OK) say("SECURITY_FAILED status=%u", status);
  return status != BSA_OK;
}

static int enable_controller(void) {
  static struct bsa_dm_set_config request;
  BSA_DmSetConfigInit(&request);
  request.enable = 1;
  request.discoverable = 0;
  request.connectable = 1;
  const uint16_t status = BSA_DmSetConfig(&request);
  if (status != BSA_OK) say("ENABLE_FAILED status=%u", status);
  return status != BSA_OK;
}

static int enable_ble_client(void) {
  battery_requests_fit = bsa_sizes_fit(BSA_PART_BLE);
  if (!battery_requests_fit) return 1;
  struct bsa_dummy enable;
  BSA_BleEnableInit(&enable);
  const uint16_t enabled = BSA_BleEnable(&enable);
  struct bsa_ble_cl_register request;
  BSA_BleClAppRegisterInit(&request);
  request.uuid.len = 2;
  request.uuid.uu.uuid16 = HID_SERVICE_UUID;
  request.callback = ble_event;
  const uint16_t status = BSA_BleClAppRegister(&request);
  pthread_mutex_lock(&bt.lock);
  bt.client_if = request.client_if;
  pthread_mutex_unlock(&bt.lock);
  say("BLE_CLIENT enable=%u register=%u client=%u", enabled, status, request.client_if);
  return status != BSA_OK;
}

static int enable_hid_host(void) {
  struct bsa_hh_enable request;
  BSA_HhEnableInit(&request);
  request.sec_mask = BSA_SEC_NONE;
  request.callback = hid_event;
  const uint16_t status = BSA_HhEnable(&request);
  if (status != BSA_OK) {
    say("HID_HOST_FAILED status=%u", status);
    return 1;
  }
  UIPC_Open(request.uipc_channel, hid_report);
  return 0;
}

static void set_background_connect(void) {
  static struct bsa_dm_set_config request;
  BSA_DmSetConfigInit(&request);
  request.config_mask = BSA_CONFIG_BLE_BACKGROUND;
  request.ble_bg_conn_type = BSA_BLE_BACKGROUND_AUTO;
  say("BACKGROUND_CONNECT status=%u", BSA_DmSetConfig(&request));
}

static void speed_up_connect_scan(void) {
  char path[64];
  snprintf(path, sizeof path, "/proc/%d/mem", (int)server_pid);
  const struct bt_connect_scan wanted = {CONNECT_SCAN_INTERVAL, CONNECT_SCAN_WINDOW};
  struct bt_connect_scan now;
  const enum bt_connect_scan_status status = bt_connect_scan_set(path, wanted, &now);
  say("CONNECT_SCAN %s interval=%u window=%u", bt_connect_scan_status_name(status), now.interval,
    now.window);
}

static void check_connect_scan(const char *when) {
  char path[64];
  snprintf(path, sizeof path, "/proc/%d/mem", (int)server_pid);
  struct bt_connect_scan now;
  const enum bt_connect_scan_status status = bt_connect_scan_read(path, &now);
  say("CONNECT_SCAN_CHECK %s %s interval=%u window=%u", when, bt_connect_scan_status_name(status),
    now.interval, now.window);
}

static void load_gatt_cache(void) {
  char path[PATH_BYTES];
  data_path(path, GATT_CACHE_FILE);
  static struct bt_gatt_cache cache;
  const int read = bt_gatt_cache_read(path, &cache) == 0;
  pthread_mutex_lock(&bt.lock);
  const int usable = read && bt.paired && bt_gatt_cache_complete(&cache, bt.bond.address);
  if (usable) bt.cache = cache;
  else memset(&bt.cache, 0, sizeof bt.cache);
  pthread_mutex_unlock(&bt.lock);
  say("GATT_CACHE attrs=%u", usable ? cache.count : 0);
}

static void answer_cache_load(const struct bsa_ble_cl_cache_load_msg *load) {
  static struct bsa_ble_cl_cache_load reply;
  BSA_BleClCacheLoadInit(&reply);
  memcpy(reply.bd_addr, load->bd_addr, BT_ADDRESS_BYTES);
  reply.conn_id = load->conn_id;
  const long long now = monotonic_ms();
  pthread_mutex_lock(&bt.lock);
  const int usable = bt.phase == PAIR_IDLE && bt.paired &&
    same_address(load->bd_addr, bt.bond.address) &&
    bt_gatt_cache_complete(&bt.cache, load->bd_addr);
  if (!bt.cache_loading || bt.cache_conn != load->conn_id) bt.cache_cursor = 0;
  const struct bt_gatt_chunk chunk = usable
    ? bt_gatt_cache_chunk(&bt.cache, bt.cache_cursor)
    : (struct bt_gatt_chunk){0, 0, NULL};
  if (chunk.count) memcpy(reply.attr, chunk.attrs, (size_t)chunk.count * BT_GATT_ATTR_BYTES);
  reply.num_attr = chunk.count;
  reply.more = chunk.more ? BSA_BLE_CL_CACHE_MORE : 0;
  bt.cache_cursor = (uint16_t)(bt.cache_cursor + chunk.count);
  bt.cache_loading = chunk.more;
  bt.cache_conn = load->conn_id;
  const uint16_t served = bt.cache_cursor;
  if (!chunk.more) bt.cache_served = served;
  if (!chunk.more && served && !bt.hid_open_at) bt.cache_served_at = now;
  const long long after_link = since(bt.link_up_at, now);
  pthread_mutex_unlock(&bt.lock);
  const uint16_t status = BSA_BleClCacheLoad(&reply);
  if (chunk.more && status == BSA_OK) return;
  say("CACHE_LOAD conn=%u attrs=%u status=%u after_link=%lldms", load->conn_id, served, status,
    after_link);
}

static void keep_cache_chunk(const struct bsa_ble_cl_cache_save_msg *save) {
  pthread_mutex_lock(&bt.lock);
  const int ours = bt.phase == PAIR_IDLE
    ? bt.paired && same_address(save->bd_addr, bt.bond.address)
    : same_address(save->bd_addr, bt.pending.address);
  if (ours) {
    bt_gatt_cache_add(&bt.capture, save->bd_addr, save->attr_index, save->num_attr, save->attr);
  }
  const int broken = bt.capture.broken;
  pthread_mutex_unlock(&bt.lock);
  say("CACHE_SAVE index=%u attrs=%u kept=%d broken=%d", save->attr_index, save->num_attr, ours,
    broken);
}

static void keep_captured_cache(const uint8_t address[BT_ADDRESS_BYTES]) {
  static struct bt_gatt_cache captured;
  pthread_mutex_lock(&bt.lock);
  const int complete = bt_gatt_cache_complete(&bt.capture, address);
  if (complete) {
    captured = bt.capture;
    bt.cache = captured;
  }
  memset(&bt.capture, 0, sizeof bt.capture);
  pthread_mutex_unlock(&bt.lock);
  if (!complete) return;
  char path[PATH_BYTES];
  data_path(path, GATT_CACHE_FILE);
  say("CACHE_KEPT attrs=%u write=%d", captured.count, bt_gatt_cache_write(path, &captured));
}

static void drop_gatt_cache(const char *reason) {
  pthread_mutex_lock(&bt.lock);
  const int had = bt.cache.count > 0;
  memset(&bt.cache, 0, sizeof bt.cache);
  memset(&bt.capture, 0, sizeof bt.capture);
  bt.cache_served_at = 0;
  bt.cache_loading = 0;
  pthread_mutex_unlock(&bt.lock);
  char path[PATH_BYTES];
  data_path(path, GATT_CACHE_FILE);
  const int removed = unlink(path) == 0;
  if (had || removed) say("CACHE_DROPPED %s", reason);
}

static void run_cache_trust(long long now) {
  pthread_mutex_lock(&bt.lock);
  const int untrusted = bt.cache_served_at && now - bt.cache_served_at > CACHE_TRUST_MS;
  pthread_mutex_unlock(&bt.lock);
  if (untrusted) drop_gatt_cache("no_hid_open");
}

static void restore_bond(void) {
  pthread_mutex_lock(&bt.lock);
  const int paired = bt.paired;
  static struct bt_bond bond;
  bond = bt.bond;
  pthread_mutex_unlock(&bt.lock);
  if (!paired) return;
  add_bonded_device(&bond);
  check_connect_scan("bond_added");
}

static void add_bonded_device(const struct bt_bond *bond) {
  static struct bsa_sec_add_dev security;
  BSA_SecAddDeviceInit(&security);
  memcpy(security.bd_addr, bond->address, BT_ADDRESS_BYTES);
  snprintf(security.bd_name, sizeof security.bd_name, "%s", bond->name);
  security.is_trusted = 1;
  security.io_cap = BSA_IO_CAP_NONE;
  security.ble_addr_type = bond->address_type;
  security.device_type = bond->device_type;
  security.ble_link_key_present = 1;
  memcpy(security.le_penc_key, bond->penc, sizeof bond->penc);
  memcpy(security.le_pcsrk_key, bond->pcsrk, sizeof bond->pcsrk);
  memcpy(security.le_lcsrk_key, bond->lcsrk, sizeof bond->lcsrk);
  memcpy(security.le_pid_key, bond->pid, sizeof bond->pid);
  memcpy(security.le_lenc_key, bond->lenc, sizeof bond->lenc);
  const uint16_t security_status = BSA_SecAddDevice(&security);
  uint8_t handle = 0;
  const uint16_t hid_status = bt_hid_add(bond, NULL, &handle);
  char address[18];
  bt_address_format(bond->address, address, sizeof address);
  say("BOND_ADDED %s security=%u hid=%u handle=%u", address, security_status, hid_status,
    handle);
}

static void drop_unwanted_device(const uint8_t address[BT_ADDRESS_BYTES]) {
  say("UNWANTED_LINK add=%u", bt_hid_add_address(address));
  remove_bonded_device(address);
}

static void remove_bonded_device(const uint8_t address[BT_ADDRESS_BYTES]) {
  const uint16_t hid_status = bt_hid_remove(address);
  const uint16_t security_status = bt_hid_remove_key(address);
  char text[18];
  bt_address_format(address, text, sizeof text);
  say("BOND_REMOVED %s hid=%u security=%u", text, hid_status, security_status);
}

static void serve(void) {
  for (;;) {
    struct pollfd waiting = {.fd = control_socket, .events = POLLIN};
    if (poll(&waiting, 1, TICK_MS) > 0) {
      char command[BT_MESSAGE_BYTES];
      const ssize_t got = recv(control_socket, command, sizeof command - 1, 0);
      if (got > 0) {
        command[got] = 0;
        handle_command(command);
      }
    }
    const long long now = monotonic_ms();
    run_forget();
    run_pairing(now);
    run_cure(now);
    run_battery(now);
    run_cache_trust(now);
    run_repeat(now);
    run_voice(now);
    bt_pad_tick(now);
    pthread_mutex_lock(&bt.lock);
    const int changed = bt.changed;
    bt.changed = 0;
    pthread_mutex_unlock(&bt.lock);
    if (changed) send_state();
  }
}

static void handle_command(const char *command) {
  say("COMMAND %s", command);
  if (bt_audio_is_command(command)) {
    pthread_mutex_lock(&bt.lock);
    const int ready = bt.available && bt.phase == PAIR_IDLE;
    pthread_mutex_unlock(&bt.lock);
    bt_audio_command(command, ready);
    return;
  }
  if (bt_pad_is_command(command)) {
    pthread_mutex_lock(&bt.lock);
    const int available = bt.available;
    const int remote_pairing = bt.phase != PAIR_IDLE;
    pthread_mutex_unlock(&bt.lock);
    bt_pad_command(command, available, remote_pairing);
    return;
  }
  if (!strcmp(command, "hello")) bt_pad_publish();
  if (!strcmp(command, "pair")) pair_by_command();
  else if (!strcmp(command, "cancel")) cancel_pairing("none");
  else if (!strcmp(command, "forget")) forget_remote();
  send_state();
}

static void pair_by_command(void) {
  pthread_mutex_lock(&bt.lock);
  const int idle = bt.available && bt.phase == PAIR_IDLE;
  if (idle) bt.stack_restarted = 0;
  const int suspect = idle && bt.stack_suspect;
  pthread_mutex_unlock(&bt.lock);
  if (suspect && may_restart_stack()) restart_stack(PAIR_AFTER_RESTART);
  start_pairing();
}

static void start_pairing(void) {
  pthread_mutex_lock(&bt.lock);
  const int ready = bt.available && bt.phase == PAIR_IDLE;
  if (ready) {
    bt.phase = PAIR_SEARCHING;
    bt.open_at = 0;
    bt.keyless_bond_at = 0;
    bt.deadline = monotonic_ms() + PAIR_SEARCH_MS;
    bt.result = "none";
    memset(&bt.candidate, 0, sizeof bt.candidate);
    bt.candidate.rssi = NO_RSSI;
  }
  pthread_mutex_unlock(&bt.lock);
  if (!ready) return;
  bt_pad_stop_scan("remote_pairing");
  start_scan();
}

static int cancel_pairing(const char *result) {
  pthread_mutex_lock(&bt.lock);
  if (bt.phase == PAIR_SAVING) {
    pthread_mutex_unlock(&bt.lock);
    return 0;
  }
  const int scanning = bt.scanning;
  const int restore = bt.removed_for_pairing;
  bt.removed_for_pairing = 0;
  static struct bt_bond kept;
  kept = bt.bond;
  const int opened = bt.phase == PAIR_READING;
  uint8_t address[BT_ADDRESS_BYTES];
  memcpy(address, bt.pending.address, sizeof address);
  const enum ui_key held = opened ? take_held(0) : UI_KEY_NONE;
  if (opened) {
    memset(&bt.keys, 0, sizeof bt.keys);
    bt.connected = bt.old_connected;
    bt.handle = bt.old_connected ? bt.old_handle : bt.handle;
    bt.old_connected = 0;
  }
  if (restore) {
    bt.stack_suspect = 1;
    bt.cure_at = monotonic_ms() + CURE_DELAY_MS;
  }
  bt.phase = PAIR_IDLE;
  bt.scanning = 0;
  bt.result = result;
  bt.changed = 1;
  pthread_mutex_unlock(&bt.lock);
  if (scanning) {
    struct bsa_dummy request;
    BSA_DiscAbortInit(&request);
    BSA_DiscAbort(&request);
  }
  if (held != UI_KEY_NONE) send_key(held, 0, 0);
  if (opened) drop_unwanted_device(address);
  if (restore) add_bonded_device(&kept);
  say("PAIRING_ENDED result=%s", result);
  return 1;
}

static void forget_remote(void) {
  if (!cancel_pairing("none")) {
    pthread_mutex_lock(&bt.lock);
    bt.forget_wanted = 1;
    pthread_mutex_unlock(&bt.lock);
    return;
  }
  pthread_mutex_lock(&bt.lock);
  bt.forget_wanted = 0;
  bt.cure_at = 0;
  const enum ui_key held = take_held(0);
  memset(&bt.keys, 0, sizeof bt.keys);
  const int paired = bt.paired;
  uint8_t address[BT_ADDRESS_BYTES];
  memcpy(address, bt.bond.address, sizeof address);
  bt.paired = 0;
  bt.connected = 0;
  bt.battery = -1;
  memset(&bt.bond, 0, sizeof bt.bond);
  const int available = bt.available;
  pthread_mutex_unlock(&bt.lock);
  if (held != UI_KEY_NONE) send_key(held, 0, 0);
  char path[PATH_BYTES];
  data_path(path, BOND_FILE);
  unlink(path);
  drop_gatt_cache("forget");
  disk_flush(path);
  if (paired && available) remove_bonded_device(address);
}

static void run_forget(void) {
  pthread_mutex_lock(&bt.lock);
  const int due = bt.forget_wanted && bt.phase != PAIR_SAVING;
  pthread_mutex_unlock(&bt.lock);
  if (!due) return;
  forget_remote();
  send_state();
}

static void run_cure(long long now) {
  pthread_mutex_lock(&bt.lock);
  const int due = bt.cure_at && now >= bt.cure_at && bt.phase == PAIR_IDLE && !bt.connected &&
    !bt.voice.decoding;
  const char *result = bt.result;
  pthread_mutex_unlock(&bt.lock);
  if (!due || bt_pad_is_busy()) return;
  pthread_mutex_lock(&bt.lock);
  bt.cure_at = 0;
  pthread_mutex_unlock(&bt.lock);
  restart_stack(result);
}

static void run_pairing(long long now) {
  pthread_mutex_lock(&bt.lock);
  const enum pair_phase phase = bt.phase;
  const struct candidate candidate = bt.candidate;
  const int expired = phase != PAIR_IDLE && now >= bt.deadline;
  const int scanning = bt.scanning;
  const int timed_out = expired && !(phase == PAIR_SEARCHING && candidate.found);
  if (timed_out && phase == PAIR_CONNECTING) bt.stack_suspect = 1;
  const int open_again = phase == PAIR_CONNECTING && bt.open_at && now >= bt.open_at;
  const int bond_leaves = phase == PAIR_SEARCHING && bt.keyless_bond_at &&
    now >= bt.keyless_bond_at;
  pthread_mutex_unlock(&bt.lock);
  if (timed_out) {
    cancel_pairing(phase == PAIR_SEARCHING ? "not_found" : "failed");
    return;
  }
  if (open_again) open_candidate();
  if (phase != PAIR_SEARCHING) return;
  if (bond_leaves) remove_bond_without_key();
  if (candidate.found && !scanning) {
    connect_candidate();
    return;
  }
  const int name_settled = candidate.name[0] || now - candidate.seen_at >= NAME_WAIT_MS;
  const int chosen = candidate.found && ((candidate.limited && name_settled) || expired);
  if (chosen) stop_scan(now);
  if (!scanning) start_scan();
}

static void start_scan(void) {
  struct bsa_disc_start request;
  BSA_DiscStartInit(&request);
  request.callback = discovery_event;
  request.nb_devices = 0;
  request.duration = SCAN_SECONDS;
  request.mode = BSA_BLE_GENERAL_INQUIRY;
  request.skip_name_request = 1;
  request.update = REPORT_EVERY_RESULT;
  pthread_mutex_lock(&bt.lock);
  bt.scanning = 1;
  bt.scan_stop_at = 0;
  pthread_mutex_unlock(&bt.lock);
  const uint16_t status = BSA_DiscStart(&request);
  if (status == BSA_OK) return;
  say("SCAN_FAILED status=%u", status);
  pthread_mutex_lock(&bt.lock);
  bt.scanning = 0;
  pthread_mutex_unlock(&bt.lock);
}

static void stop_scan(long long now) {
  pthread_mutex_lock(&bt.lock);
  const int asked = bt.scan_stop_at != 0;
  if (!asked) bt.scan_stop_at = now;
  if (now - bt.scan_stop_at >= SCAN_STOP_MS) bt.scanning = 0;
  pthread_mutex_unlock(&bt.lock);
  if (asked) return;
  struct bsa_dummy request;
  BSA_DiscAbortInit(&request);
  say("SCAN_STOP status=%u", BSA_DiscAbort(&request));
}

static void connect_candidate(void) {
  pthread_mutex_lock(&bt.lock);
  bt.phase = PAIR_CONNECTING;
  bt.changed = 1;
  bt.deadline = monotonic_ms() + PAIR_CONNECT_MS;
  bt.attempts = 0;
  pthread_mutex_unlock(&bt.lock);
  open_candidate();
}

static void open_candidate(void) {
  pthread_mutex_lock(&bt.lock);
  if (bt.phase != PAIR_CONNECTING) {
    pthread_mutex_unlock(&bt.lock);
    return;
  }
  bt.attempts++;
  const int attempt = bt.attempts;
  bt.open_at = 0;
  memset(&bt.pending, 0, sizeof bt.pending);
  bt.pending_keys = 0;
  memcpy(bt.pending.address, bt.candidate.address, BT_ADDRESS_BYTES);
  bt.pending.address_type = bt.candidate.address_type;
  bt.pending.device_type = BT_DEVICE_TYPE_BLE;
  snprintf(bt.pending.name, sizeof bt.pending.name, "%s",
    bt.candidate.name[0] ? bt.candidate.name : "Bluetooth remote");
  uint8_t address[BT_ADDRESS_BYTES];
  memcpy(address, bt.candidate.address, sizeof address);
  const int same_remote = bt.paired && same_address(bt.bond.address, address);
  bt.removed_for_pairing |= same_remote;
  pthread_mutex_unlock(&bt.lock);
  if (same_remote) remove_bonded_device(address);
  else say("OLD_KEY_REMOVED status=%u", bt_hid_remove_key(address));
  drop_gatt_cache("pairing");
  char text[18];
  bt_address_format(address, text, sizeof text);
  const struct bt_hid_open_status status = bt_hid_open(address);
  say("PAIR_CONNECT %s status=%u first=%u attempt=%d", text, status.last, status.first, attempt);
  if (status.last == BSA_OK) return;
  pthread_mutex_lock(&bt.lock);
  bt.stack_suspect = 1;
  pthread_mutex_unlock(&bt.lock);
  if (may_restart_stack()) restart_stack(PAIR_AFTER_RESTART);
  cancel_pairing("failed");
}

static int plan_retry(long long now) {
  const int again = bt.attempts < PAIR_ATTEMPTS && now + PAIR_ATTEMPT_MS <= bt.deadline;
  if (again) bt.open_at = now + PAIR_RETRY_MS;
  return again;
}

static void remove_bond_without_key(void) {
  pthread_mutex_lock(&bt.lock);
  bt.keyless_bond_at = 0;
  bt.removed_for_pairing = 1;
  uint8_t address[BT_ADDRESS_BYTES];
  memcpy(address, bt.bond.address, sizeof address);
  pthread_mutex_unlock(&bt.lock);
  remove_bonded_device(address);
}

static int pairing_connects(void) {
  return bt.phase == PAIR_CONNECTING || bt.phase == PAIR_READING || bt.phase == PAIR_SAVING;
}

static const char *take_after_restart(void) {
  const char *value = getenv(AFTER_RESTART_VARIABLE);
  if (!value) return NULL;
  const char *after = !strcmp(value, PAIR_AFTER_RESTART) ? PAIR_AFTER_RESTART
    : !strcmp(value, "failed") ? "failed"
    : "none";
  unsetenv(AFTER_RESTART_VARIABLE);
  return after;
}

static int may_restart_stack(void) {
  pthread_mutex_lock(&bt.lock);
  const int restarted = bt.stack_restarted;
  pthread_mutex_unlock(&bt.lock);
  const int pad_open = bt_pad_is_open();
  if (restarted || pad_open) say("STACK_KEPT restarted=%d pad_open=%d", restarted, pad_open);
  return !restarted && !pad_open;
}

static void restart_stack(const char *after) {
  pthread_mutex_lock(&bt.lock);
  bt.stack_restarted = 1;
  const enum ui_key held = take_held(0);
  pthread_mutex_unlock(&bt.lock);
  if (held != UI_KEY_NONE) send_key(held, 0, 0);
  say("STACK_RESTART after=%s", after);
  for (int fd = 3; fd < OPEN_FILES_LIMIT; fd++) fcntl(fd, F_SETFD, FD_CLOEXEC);
  setenv(AFTER_RESTART_VARIABLE, after, 1);
  execv(program_arguments[0], program_arguments);
  unsetenv(AFTER_RESTART_VARIABLE);
  say("STACK_RESTART_FAILED errno=%d", errno);
}

static void finish_pairing(void) {
  char path[PATH_BYTES];
  data_path(path, BOND_FILE);
  pthread_mutex_lock(&bt.lock);
  if (bt.phase != PAIR_READING) {
    pthread_mutex_unlock(&bt.lock);
    return;
  }
  bt.phase = PAIR_SAVING;
  static struct bt_bond fresh;
  fresh = bt.pending;
  const int had_other = bt.paired && !same_address(bt.bond.address, fresh.address);
  if (bt.paired && !had_other && !(fresh.key_mask & BT_KEY_PENC)) keep_keys(&fresh, &bt.bond);
  uint8_t old_address[BT_ADDRESS_BYTES];
  memcpy(old_address, bt.bond.address, sizeof old_address);
  pthread_mutex_unlock(&bt.lock);
  const int saved = bt_bond_usable(&fresh) && bt_bond_write(path, &fresh) == 0;
  if (!saved) {
    say("PAIR_SAVE_FAILED keys=%02x", fresh.key_mask);
    pthread_mutex_lock(&bt.lock);
    bt.phase = PAIR_READING;
    pthread_mutex_unlock(&bt.lock);
    cancel_pairing("failed");
    return;
  }
  if (had_other) remove_bonded_device(old_address);
  keep_captured_cache(fresh.address);
  pthread_mutex_lock(&bt.lock);
  bt.bond = fresh;
  bt.paired = 1;
  bt.removed_for_pairing = 0;
  bt.stack_suspect = 0;
  bt.cure_at = 0;
  bt.old_connected = 0;
  bt.phase = PAIR_IDLE;
  bt.result = "paired";
  bt.battery_phase = BATTERY_WANTED;
  bt.changed = 1;
  pthread_mutex_unlock(&bt.lock);
  say("PAIRED %s", fresh.name);
}

static void keep_keys(struct bt_bond *fresh, const struct bt_bond *kept) {
  fresh->key_mask = kept->key_mask;
  fresh->address_type = kept->address_type;
  memcpy(fresh->penc, kept->penc, sizeof fresh->penc);
  memcpy(fresh->pid, kept->pid, sizeof fresh->pid);
  memcpy(fresh->pcsrk, kept->pcsrk, sizeof fresh->pcsrk);
  memcpy(fresh->lcsrk, kept->lcsrk, sizeof fresh->lcsrk);
  memcpy(fresh->lenc, kept->lenc, sizeof fresh->lenc);
}

static void run_battery(long long now) {
  if (!battery_requests_fit) return;
  pthread_mutex_lock(&bt.lock);
  const enum battery_phase phase = bt.battery_phase;
  if (phase != BATTERY_IDLE && phase != BATTERY_WANTED && now >= bt.battery_deadline) {
    bt.battery_phase = BATTERY_IDLE;
  }
  struct bsa_ble_cl_connect request;
  BSA_BleClConnectInit(&request);
  request.client_if = bt.client_if;
  memcpy(request.bd_addr, bt.bond.address, BT_ADDRESS_BYTES);
  request.is_direct = 1;
  const int start = phase == BATTERY_WANTED && bt.connected && bt.phase == PAIR_IDLE &&
    now >= bt.battery_not_before;
  if (start) {
    bt.battery_phase = BATTERY_OPENING;
    bt.battery_deadline = now + BATTERY_WAIT_MS;
  }
  pthread_mutex_unlock(&bt.lock);
  if (start) say("BATTERY_CONNECT status=%u", BSA_BleClConnect(&request));
}

static void request_battery_read(uint16_t conn_id) {
  struct bsa_ble_cl_read request;
  BSA_BleClReadInit(&request);
  request.conn_id = conn_id;
  request.char_id.srvc_id.id.uuid.len = 2;
  request.char_id.srvc_id.id.uuid.uu.uuid16 = BATTERY_SERVICE_UUID;
  request.char_id.srvc_id.is_primary = 1;
  request.char_id.char_id.uuid.len = 2;
  request.char_id.char_id.uuid.uu.uuid16 = BATTERY_LEVEL_UUID;
  request.descr = 0;
  say("BATTERY_READ status=%u", BSA_BleClRead(&request));
}

static void run_repeat(long long now) {
  pthread_mutex_lock(&bt.lock);
  const enum ui_key held = bt.held;
  const int from_pad = bt.held_from_pad;
  int due = held != UI_KEY_NONE && now >= bt.next_repeat;
  const int expired = due && now - bt.held_since > REPEAT_LIMIT_MS;
  if (expired) {
    bt.held = UI_KEY_NONE;
    due = 0;
  }
  if (due) bt.next_repeat = now + REPEAT_INTERVAL_MS;
  pthread_mutex_unlock(&bt.lock);
  if (due) send_key(held, 1, from_pad);
  if (expired) send_key(held, 0, from_pad);
}

static void send_state(void) {
  char message[BT_MESSAGE_BYTES];
  char address[18] = "";
  pthread_mutex_lock(&bt.lock);
  if (bt.paired) bt_address_format(bt.bond.address, address, sizeof address);
  snprintf(message, sizeof message,
    "state available=%d pairing=%d connecting=%d result=%s paired=%d connected=%d battery=%d "
    "voice=%d address=%s name=%s",
    bt.available, bt.phase != PAIR_IDLE, pairing_connects(), bt.result, bt.paired,
    bt.paired && bt.connected, bt.battery,
    bt.paired && bt_descriptor_has_voice(bt.bond.descriptor, bt.bond.descriptor_length), address,
    bt.paired ? bt.bond.name : "");
  pthread_mutex_unlock(&bt.lock);
  send_ui(message);
}

static int send_ui(const char *message) {
  static int sender = -1;
  if (sender < 0) sender = socket(AF_UNIX, SOCK_DGRAM, 0);
  if (sender < 0) return 0;
  struct sockaddr_un address = {.sun_family = AF_UNIX};
  snprintf(address.sun_path, sizeof address.sun_path, "%s/%s", run_directory, BT_UI_SOCKET);
  if (sendto(sender, message, strlen(message), MSG_DONTWAIT, (struct sockaddr *)&address,
    sizeof address) >= 0) return 1;
  char name[16];
  if (!strncmp(message, "key ", 4) && sscanf(message + 4, "%15s", name) == 1) {
    send_key_over_http(bt_keymap_key_by_name(name));
  }
  return 0;
}

static void change_key(enum ui_key key, int pressed, int from_pad) {
  const long long now = monotonic_ms();
  pthread_mutex_lock(&bt.lock);
  if (pressed && bt_keymap_repeats(key)) {
    bt.held = key;
    bt.held_from_pad = from_pad;
    bt.held_since = now;
    bt.next_repeat = now + REPEAT_DELAY_MS;
  } else if ((pressed && !from_pad) || bt.held == key) {
    bt.held = UI_KEY_NONE;
  }
  pthread_mutex_unlock(&bt.lock);
  send_key(key, pressed, from_pad);
}

static void send_pad_key(const char *name, int pressed) {
  const enum ui_key key = bt_keymap_key_by_name(name);
  if (key != UI_KEY_NONE) change_key(key, pressed, 1);
}

static int send_pad_buttons(uint32_t buttons) {
  char message[32];
  snprintf(message, sizeof message, "%s%x", BT_PAD_BUTTONS_MESSAGE, buttons);
  return send_ui(message);
}

static enum ui_key take_held(int from_pad) {
  const enum ui_key held = bt.held_from_pad == from_pad ? bt.held : UI_KEY_NONE;
  if (held != UI_KEY_NONE) bt.held = UI_KEY_NONE;
  return held;
}

static void send_key(enum ui_key key, int pressed, int from_pad) {
  char message[32];
  snprintf(message, sizeof message, "%s %s%s", pressed ? "key" : "keyup", bt_keymap_name(key),
    from_pad ? " pad" : "");
  send_ui(message);
}

static void send_key_over_http(enum ui_key key) {
  const uint32_t code = remote_fetch_code(key);
  if (!code) return;
  const int connection = socket(AF_INET, SOCK_STREAM, 0);
  if (connection < 0) return;
  struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons(HTTP_PORT)};
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  struct timeval timeout = {.tv_usec = HTTP_TIMEOUT_MS * 1000};
  setsockopt(connection, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
  setsockopt(connection, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
  if (!connect(connection, (struct sockaddr *)&address, sizeof address)) {
    char request[96];
    const int length = snprintf(request, sizeof request,
      "GET /key/0x%x HTTP/1.0\r\nHost: localhost\r\n\r\n", code);
    if (send(connection, request, (size_t)length, 0) == length) {
      char reply[64];
      recv(connection, reply, sizeof reply, 0);
    }
  }
  close(connection);
}

static void manager_event(int event, void *message) {
  (void)message;
  if (event != BSA_MGT_DISCONNECT_EVT) return;
  say("SERVER_DISCONNECTED");
  _exit(3);
}

static void security_event(int event, void *message) {
  union bsa_sec_msg *security = message;
  if (event == BSA_SEC_SP_CFM_REQ_EVT) {
    struct bsa_sec_cfm_reply reply;
    BSA_SecSpCfmReplyInit(&reply);
    memcpy(reply.bd_addr, security->cfm_req.bd_addr, BT_ADDRESS_BYTES);
    reply.accept = 1;
    reply.is_ble = security->cfm_req.is_ble;
    say("CONFIRM_ACCEPT status=%u", BSA_SecSpCfmReply(&reply));
    return;
  }
  if (event == BSA_SEC_LINK_UP_EVT) {
    note_link_up(&security->link_up);
    return;
  }
  if (event == BSA_SEC_LINK_DOWN_EVT) {
    note_link_down(&security->link_down);
    return;
  }
  bt_pad_security_event(event, message);
  pthread_mutex_lock(&bt.lock);
  const long long link_up_at = bt.hid_open_at ? 0 : bt.link_up_at;
  pthread_mutex_unlock(&bt.lock);
  if (link_up_at) {
    say("SECURITY_EVENT id=%d after_link=%lldms", event, since(link_up_at, monotonic_ms()));
  }
  pthread_mutex_lock(&bt.lock);
  const int for_pending = bt.phase == PAIR_CONNECTING &&
    same_address(security->link.bd_addr, bt.pending.address);
  if (event == BSA_SEC_BLE_KEY_EVT && for_pending) {
    bt_bond_add_key(&bt.pending, security->ble_key.key_type, security->ble_key.key_value);
    bt.pending_keys++;
  }
  pthread_mutex_unlock(&bt.lock);
  if (event == BSA_SEC_AUTH_CMPL_EVT) {
    say("AUTH_DONE success=%u reason=%u", security->auth_cmpl.success,
      security->auth_cmpl.fail_reason);
  }
  if (event == BSA_SEC_BLE_KEY_EVT) say("BLE_KEY type=%u", security->ble_key.key_type);
}

static void discovery_event(int event, void *message) {
  pthread_mutex_lock(&bt.lock);
  if (event == BSA_DISC_CMPL_EVT) {
    bt.scanning = 0;
    pthread_mutex_unlock(&bt.lock);
    return;
  }
  const int searching = bt.phase == PAIR_SEARCHING;
  pthread_mutex_unlock(&bt.lock);
  if (event != BSA_DISC_NEW_EVT || !searching) return;
  struct candidate found;
  read_candidate(message, &found);
  if (!found.found) return;
  pthread_mutex_lock(&bt.lock);
  const int same = bt.candidate.found && same_address(found.address, bt.candidate.address);
  const int better = same || !bt.candidate.found || (found.limited && !bt.candidate.limited) ||
    (found.limited == bt.candidate.limited && found.rssi > bt.candidate.rssi);
  const int news = better && (!same || (found.name[0] && !bt.candidate.name[0]) ||
    (found.limited && !bt.candidate.limited));
  found.seen_at = same ? bt.candidate.seen_at : monotonic_ms();
  if (same && !found.name[0]) memcpy(found.name, bt.candidate.name, sizeof found.name);
  if (same && bt.candidate.limited) found.limited = 1;
  if (better) bt.candidate = found;
  pthread_mutex_unlock(&bt.lock);
  if (!news) return;
  char address[18];
  bt_address_format(found.address, address, sizeof address);
  say("REMOTE_SEEN %s limited=%d rssi=%d name=%s", address, found.limited, found.rssi,
    found.name);
}

static void hid_event(int event, void *message) {
  if (bt_pad_hid_event(event, message)) return;
  union bsa_hh_msg *hid = message;
  char address[18] = "";
  if (event == BSA_HH_OPEN_EVT) {
    bt_address_format(hid->open.bd_addr, address, sizeof address);
    const long long now = monotonic_ms();
    pthread_mutex_lock(&bt.lock);
    const int pairing = bt.phase == PAIR_CONNECTING &&
      same_address(hid->open.bd_addr, bt.pending.address);
    const int known = bt.paired && same_address(hid->open.bd_addr, bt.bond.address);
    const int opened = hid->open.status == BSA_OK;
    const long long after_link = since(bt.link_up_at, now);
    const uint16_t cache_served = bt.cache_served;
    const int again = pairing && !opened && plan_retry(now);
    const int lost_its_key = known && bt.phase == PAIR_SEARCHING &&
      hid->open.status == HID_SECURITY_FAILED;
    if (lost_its_key) bt.keyless_bond_at = now + PAIR_RETRY_MS;
    const int served_cache_failed = known && !opened && bt.cache_served_at;
    if (pairing && opened) {
      bt.phase = PAIR_READING;
      bt.pending.sub_class = hid->open.sub_class;
      bt.pending.attr_mask = hid->open.attr_mask;
    }
    if (opened && pairing) {
      bt.old_connected = bt.connected && !known;
      bt.old_handle = bt.handle;
    }
    if (opened && known && bt.cure_at) {
      bt.cure_at = 0;
      bt.stack_suspect = 0;
    }
    if (opened && (pairing || known)) {
      bt.connected = 1;
      bt.handle = hid->open.handle;
      bt.hid_open_at = now;
      if (known) {
        bt.battery_phase = BATTERY_WANTED;
        bt.battery_not_before = now + BATTERY_DELAY_MS;
        bt.cache_served_at = 0;
      }
      bt.changed = 1;
    }
    pthread_mutex_unlock(&bt.lock);
    say("HID_OPEN %s status=%u handle=%u le=%u after_link=%lldms cache=%u", address,
      hid->open.status, hid->open.handle, hid->open.le_hid, after_link, cache_served);
    if (served_cache_failed) drop_gatt_cache("hid_open_failed");
    if (known && opened) keep_captured_cache(hid->open.bd_addr);
    if (pairing && opened) say("HID_KEPT status=%u", bt_hid_add_address(hid->open.bd_addr));
    pthread_mutex_lock(&bt.lock);
    const int reading = bt.phase == PAIR_READING &&
      same_address(hid->open.bd_addr, bt.pending.address);
    const int still_bonded = bt.paired && same_address(hid->open.bd_addr, bt.bond.address);
    pthread_mutex_unlock(&bt.lock);
    if (opened && !reading && !still_bonded) drop_unwanted_device(hid->open.bd_addr);
    if (again) say("PAIR_AGAIN_SOON");
    if (pairing && !opened && !again) cancel_pairing("failed");
    if (pairing && opened && reading) {
      struct bsa_hh_handle request;
      BSA_HhGetDscpInfoInit(&request);
      request.handle = hid->open.handle;
      say("DESCRIPTOR_REQUEST status=%u", BSA_HhGetDscpInfo(&request));
    }
    return;
  }
  if (event == BSA_HH_GET_DSCPINFO_EVT) {
    pthread_mutex_lock(&bt.lock);
    const int reading = bt.phase == PAIR_READING && hid->dscpinfo.handle == bt.handle;
    const uint16_t length = hid->dscpinfo.dscpdata.length;
    if (reading && length <= BT_DESCRIPTOR_BYTES) {
      memcpy(bt.pending.descriptor, hid->dscpinfo.dscpdata.data, length);
      bt.pending.descriptor_length = length;
    }
    pthread_mutex_unlock(&bt.lock);
    say("DESCRIPTOR status=%u length=%u", hid->dscpinfo.status, length);
    if (reading) finish_pairing();
    return;
  }
  if (event == BSA_HH_CLOSE_EVT || event == BSA_HH_VC_UNPLUG_EVT) {
    say("HID_CLOSE status=%u handle=%u", hid->close.status, hid->close.handle);
    pthread_mutex_lock(&bt.lock);
    if (hid->close.handle == bt.old_handle) bt.old_connected = 0;
    const int ours = bt.connected && hid->close.handle == bt.handle;
    const enum ui_key held = ours ? take_held(0) : UI_KEY_NONE;
    if (ours) {
      bt.connected = 0;
      memset(&bt.keys, 0, sizeof bt.keys);
      bt.changed = 1;
    }
    pthread_mutex_unlock(&bt.lock);
    if (held != UI_KEY_NONE) send_key(held, 0, 0);
    if (ours) check_connect_scan("hid_close");
  }
}

static void ble_event(int event, void *message) {
  union bsa_ble_msg *ble = message;
  if (event == BSA_BLE_CL_CACHE_LOAD_EVT) {
    answer_cache_load(&ble->cache_load);
    return;
  }
  if (event == BSA_BLE_CL_CACHE_SAVE_EVT) {
    keep_cache_chunk(&ble->cache_save);
    return;
  }
  if (event == BSA_BLE_CL_OPEN_EVT) {
    pthread_mutex_lock(&bt.lock);
    const int ours = bt.battery_phase == BATTERY_OPENING && ble->open.status == BSA_OK;
    if (ours) {
      bt.battery_phase = BATTERY_READING;
      bt.battery_conn = ble->open.conn_id;
    }
    if (!ours && bt.battery_phase == BATTERY_OPENING) bt.battery_phase = BATTERY_IDLE;
    pthread_mutex_unlock(&bt.lock);
    say("BATTERY_OPEN status=%u conn=%u", ble->open.status, ble->open.conn_id);
    if (ours) request_battery_read(ble->open.conn_id);
    return;
  }
  if (event == BSA_BLE_CL_READ_EVT) {
    pthread_mutex_lock(&bt.lock);
    const int ours = bt.battery_phase == BATTERY_READING && ble->read.conn_id == bt.battery_conn;
    const int level = ble->read.status == BSA_OK && ble->read.len > 0 ? ble->read.value[0] : -1;
    if (ours) {
      bt.battery_phase = BATTERY_IDLE;
      if (level >= 0 && level <= 100) bt.battery = level;
      bt.changed = 1;
    }
    pthread_mutex_unlock(&bt.lock);
    say("BATTERY status=%u level=%d", ble->read.status, level);
    if (!ours) return;
    struct bsa_ble_cl_close request;
    BSA_BleClCloseInit(&request);
    request.conn_id = ble->read.conn_id;
    BSA_BleClClose(&request);
  }
}

static void hid_report(void *buffer) {
  const uint8_t *bytes = buffer;
  uint16_t length = 0;
  memcpy(&length, bytes + BSA_BT_HDR_BYTES + BSA_HH_REPORT_LENGTH, sizeof length);
  const uint8_t *report = bytes + BSA_BT_HDR_BYTES + BSA_HH_REPORT_DATA;
  const uint8_t handle = bytes[BSA_BT_HDR_BYTES + BSA_HH_REPORT_HANDLE];
  const uint8_t *address = bytes + BSA_BT_HDR_BYTES + BSA_HH_REPORT_ADDRESS;
  if (bt_pad_claims_report(handle, address)) {
    bt_pad_report(bytes, report, length);
    GKI_freebuf(buffer);
    return;
  }
  if (bt_pad_is_open() && !remote_sent_report(handle, address)) {
    note_dropped_report(handle, address, length);
    GKI_freebuf(buffer);
    return;
  }
  note_first_report(report, length);
  if (length && report[0] == BT_REPORT_VOICE) {
    keep_voice(report, length);
    handle_voice(report, length);
  } else {
    handle_keys(report, length);
  }
  GKI_freebuf(buffer);
}

static void note_link_up(const struct bsa_sec_link_up *link) {
  char address[18];
  bt_address_format(link->bd_addr, address, sizeof address);
  if (bt_audio_owns_address(link->bd_addr)) {
    say("HEADPHONES_LINK_UP %s type=%u", address, link->link_type);
    return;
  }
  if (!remote_owns_link(link->bd_addr)) {
    say("OTHER_LINK_UP %s type=%u", address, link->link_type);
    return;
  }
  pthread_mutex_lock(&bt.lock);
  bt.link_up_at = monotonic_ms();
  bt.hid_open_at = 0;
  bt.first_report_pending = 1;
  bt.cache_loading = 0;
  bt.cache_served = 0;
  const enum ui_key held = take_held(0);
  memset(&bt.keys, 0, sizeof bt.keys);
  pthread_mutex_unlock(&bt.lock);
  if (held != UI_KEY_NONE) send_key(held, 0, 0);
  say("LINK_UP %s type=%u", address, link->link_type);
}

static void note_link_down(const struct bsa_sec_link_down *link) {
  char address[18];
  bt_address_format(link->bd_addr, address, sizeof address);
  if (bt_audio_owns_address(link->bd_addr)) {
    say("HEADPHONES_LINK_DOWN %s status=%u", address, link->status);
    return;
  }
  if (!remote_owns_link(link->bd_addr)) {
    say("OTHER_LINK_DOWN %s status=%u", address, link->status);
    return;
  }
  const long long now = monotonic_ms();
  pthread_mutex_lock(&bt.lock);
  const long long after_link = since(bt.link_up_at, now);
  const int served_unconfirmed = bt.cache_served_at != 0;
  bt.link_up_at = 0;
  bt.first_report_pending = 0;
  bt.cache_loading = 0;
  pthread_mutex_unlock(&bt.lock);
  say("LINK_DOWN %s status=%u after_link=%lldms", address, link->status, after_link);
  if (served_unconfirmed) drop_gatt_cache("link_down");
}

static int remote_sent_report(uint8_t handle, const uint8_t address[BT_ADDRESS_BYTES]) {
  pthread_mutex_lock(&bt.lock);
  const int sent = bt.connected && (handle == bt.handle ||
    (bt.paired && same_address(address, bt.bond.address)));
  pthread_mutex_unlock(&bt.lock);
  return sent;
}

static void note_dropped_report(uint8_t handle, const uint8_t address[BT_ADDRESS_BYTES],
  uint16_t length) {
  static int dropped;
  if (++dropped > DROP_LOG_LIMIT) return;
  char text[18];
  bt_address_format(address, text, sizeof text);
  say("REPORT_DROPPED handle=%u address=%s length=%u count=%d", handle, text, length, dropped);
}

static int remote_owns_link(const uint8_t address[BT_ADDRESS_BYTES]) {
  pthread_mutex_lock(&bt.lock);
  const struct bt_remote_link remote = {
    .paired = bt.paired, .bond_address = bt.bond.address,
    .pairing = pairing_connects(),
    .pending_address = bt.pending.address,
  };
  const int owned = bt_link_is_remote(address, &remote);
  pthread_mutex_unlock(&bt.lock);
  return owned;
}

static void note_first_report(const uint8_t *report, uint16_t length) {
  const long long now = monotonic_ms();
  pthread_mutex_lock(&bt.lock);
  const int first = bt.first_report_pending;
  bt.first_report_pending = 0;
  const long long after_link = since(bt.link_up_at, now);
  const long long after_open = since(bt.hid_open_at, now);
  pthread_mutex_unlock(&bt.lock);
  if (!first) return;
  char bytes[2 * REPORT_LOG_BYTES + 1] = "";
  const int shown = length < REPORT_LOG_BYTES ? length : REPORT_LOG_BYTES;
  const int digits_possible = length && report[0] == BT_REPORT_KEYBOARD;
  for (int i = 0; i < shown && !digits_possible; i++) snprintf(bytes + 2 * i, 3, "%02x", report[i]);
  say("FIRST_REPORT after_link=%lldms after_hid_open=%lldms length=%u bytes=%s", after_link,
    after_open, length, digits_possible ? "keyboard" : bytes);
}

static void handle_keys(const uint8_t *report, uint16_t length) {
  struct bt_key_change changes[BT_CHANGE_LIMIT];
  pthread_mutex_lock(&bt.lock);
  const int count = bt_keymap_report(&bt.keys, report, length, changes, BT_CHANGE_LIMIT);
  pthread_mutex_unlock(&bt.lock);
  for (int i = 0; i < count; i++) {
    const enum ui_key key = bt_keymap_key(changes[i].page, changes[i].usage);
    if (key == UI_KEY_NONE) {
      if (changes[i].pressed) {
        say("UNKNOWN_KEY page=0x%02x usage=0x%04x", changes[i].page, changes[i].usage);
      }
      continue;
    }
    if (!changes[i].pressed) {
      if (flag_present(KEY_LOG_FLAG_FILE)) say("KEYUP %s", bt_keymap_name(key));
      change_key(key, 0, 0);
      continue;
    }
    if (flag_present(KEY_LOG_FLAG_FILE)) {
      say("KEY %s page=0x%02x usage=0x%04x", bt_keymap_name(key), changes[i].page,
        changes[i].usage);
    }
    bt_pad_note_remote_key(bt_keymap_name(key));
    change_key(key, 1, 0);
  }
}

static void keep_voice(const uint8_t *report, uint16_t length) {
  if (!flag_present(VOICE_FLAG_FILE)) return;
  char path[PATH_BYTES];
  run_path(path, VOICE_FILE);
  FILE *file = fopen(path, "ab");
  if (!file) return;
  const uint32_t at_ms = (uint32_t)monotonic_ms();
  fwrite(&at_ms, sizeof at_ms, 1, file);
  fwrite(&length, sizeof length, 1, file);
  fwrite(report, length, 1, file);
  fclose(file);
}

static void handle_voice(const uint8_t *report, uint16_t length) {
  const long long now = monotonic_ms();
  int level = VOICE_CLIP_NO_LEVEL;
  pthread_mutex_lock(&bt.lock);
  const enum voice_press_report kind = voice_press_report(&bt.voice, now);
  const int starting = kind == VOICE_PRESS_START;
  if (starting) {
    voice_clip_start(&voice_clip);
    bt.voice_level_sent = 0;
  }
  const int taking = kind != VOICE_PRESS_SKIP && !bt.voice.full;
  const enum voice_clip_add added = taking
    ? voice_clip_add_report(&voice_clip, report, length, &level)
    : VOICE_CLIP_IGNORED;
  if (added == VOICE_CLIP_FULL || added == VOICE_CLIP_SPEECH_ENDED) {
    voice_press_mark_full(&bt.voice);
  }
  const int level_due = level != VOICE_CLIP_NO_LEVEL &&
    now - bt.voice_level_sent >= VOICE_LEVEL_INTERVAL_MS;
  if (level_due) bt.voice_level_sent = now;
  const int frames = voice_clip.frames;
  pthread_mutex_unlock(&bt.lock);
  if (added == VOICE_CLIP_SPEECH_ENDED) say("VOICE_PAUSE_END frames=%d", frames);
  if (starting) {
    say("VOICE_START");
    send_ui("voice listening");
  }
  if (level_due) {
    char message[32];
    snprintf(message, sizeof message, "voice level %d", level);
    send_ui(message);
  }
}

static void run_voice(long long now) {
  pthread_mutex_lock(&bt.lock);
  const int ended = voice_press_ended(&bt.voice, now, VOICE_CLIP_GAP_MS);
  int first = 0;
  int count = 0;
  int frames = 0;
  int bad_frames = 0;
  if (ended) {
    frames = voice_clip.frames;
    bad_frames = voice_clip.bad_frames;
    count = voice_clip_finish(&voice_clip, &first);
    if (count) {
      memcpy(voice_pcm, voice_clip.pcm + first, (size_t)count * sizeof *voice_pcm);
      voice_pcm_count = count;
      bt.voice.decoding = 1;
    }
  }
  pthread_mutex_unlock(&bt.lock);
  if (!ended) return;
  say("VOICE_END frames=%d bad=%d speech_samples=%d from=%d", frames, bad_frames, count, first);
  if (!count) {
    send_ui("voice nospeech");
    return;
  }
  send_ui("voice working");
  pthread_t thread;
  if (pthread_create(&thread, NULL, decode_voice, NULL) == 0) {
    pthread_detach(thread);
    return;
  }
  pthread_mutex_lock(&bt.lock);
  bt.voice.decoding = 0;
  pthread_mutex_unlock(&bt.lock);
  send_ui("voice failed");
}

static void *decode_voice(void *argument) {
  (void)argument;
  char path[PATH_BYTES];
  run_path(path, VOICE_SOCKET_NAME);
  char text[VOICE_TEXT_BYTES];
  const long long started = monotonic_ms();
  const enum voice_link_result result = voice_link_decode(path, voice_pcm, voice_pcm_count,
    VOICE_DECODE_TIMEOUT_SECONDS, text, sizeof text);
  say("VOICE_TEXT result=%d ms=%lld text=\"%s\"", result, monotonic_ms() - started, text);
  char message[BT_MESSAGE_BYTES];
  if (result == VOICE_LINK_TEXT) snprintf(message, sizeof message, "voice text %s", text);
  else snprintf(message, sizeof message, "voice %s",
    result == VOICE_LINK_UNREACHABLE ? "unavailable" : "failed");
  pthread_mutex_lock(&bt.lock);
  bt.voice.decoding = 0;
  pthread_mutex_unlock(&bt.lock);
  send_ui(message);
  return NULL;
}

static void read_candidate(const struct bsa_disc_new *found, struct candidate *out) {
  memset(out, 0, sizeof *out);
  struct bt_eir_info eir;
  bt_eir_read(found->eir_data, EIR_BYTES, &eir);
  out->found = bt_remote_candidate(&eir, found->class_of_device, found->device_type);
  out->limited = (eir.flags & BT_EIR_FLAG_LIMITED) != 0;
  out->rssi = found->rssi;
  out->address_type = found->ble_addr_type;
  memcpy(out->address, found->bd_addr, BT_ADDRESS_BYTES);
  snprintf(out->name, sizeof out->name, "%s", eir.name);
  if (!out->name[0]) snprintf(out->name, sizeof out->name, "%.*s", BT_NAME_BYTES - 1, found->name);
}

static int flag_present(const char *name) {
  char path[PATH_BYTES];
  data_path(path, name);
  return access(path, F_OK) == 0;
}

static int same_address(const uint8_t *a, const uint8_t *b) {
  return !memcmp(a, b, BT_ADDRESS_BYTES);
}

static void say(const char *format, ...) {
  char text[BT_MESSAGE_BYTES];
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(text, sizeof text, format, arguments);
  va_end(arguments);
  struct timespec now;
  clock_gettime(CLOCK_REALTIME, &now);
  struct tm local;
  localtime_r(&now.tv_sec, &local);
  printf("%02d:%02d:%02d.%03ld FREETVBOX_BT %s\n", local.tm_hour, local.tm_min, local.tm_sec,
    now.tv_nsec / 1000000, text);
}

static void data_path(char *out, const char *name) {
  snprintf(out, PATH_BYTES, "%s/%s", data_directory, name);
}

static void run_path(char *out, const char *name) {
  snprintf(out, PATH_BYTES, "%s/%s", run_directory, name);
}

static int bind_socket(const char *path) {
  const int listener = socket(AF_UNIX, SOCK_DGRAM, 0);
  if (listener < 0) return -1;
  struct sockaddr_un address = {.sun_family = AF_UNIX};
  snprintf(address.sun_path, sizeof address.sun_path, "%s", path);
  unlink(path);
  if (bind(listener, (struct sockaddr *)&address, sizeof address)) {
    close(listener);
    return -1;
  }
  chmod(path, 0600);
  return listener;
}

static long long since(long long start, long long now) {
  return start ? now - start : -1;
}

static void sleep_ms(int ms) {
  usleep((useconds_t)ms * 1000);
}
