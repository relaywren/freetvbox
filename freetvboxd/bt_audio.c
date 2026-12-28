#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
#include "bsa_sizes.h"
#include "bt_audio.h"
#include "bt_bsa.h"
#include "bt_service.h"
#include "monotonic.h"

#define PATH_BYTES 256
#define FOUND_LIMIT 16
#define NAME_BYTES 64
#define RESULT_BYTES 96
#define SCAN_DURATION 8
#define START_WAIT_MS 3000
#define POLL_MS 50
#define TONE_HZ 440
#define TONE_LEVEL 6000
#define DEFAULT_TONE_SECONDS 5
#define DEFAULT_LIVE_SECONDS 30
#define LONGEST_JOB_SECONDS 300
#define PACING_LEAD_MS 100
#define RECEIVE_WAIT_MS 200
#define FEEDING_LATENCY_MS 40
#define AUDIO_VIDEO_MAJOR_CLASS 0x04
#define MAJOR_CLASS_MASK 0x1f
#define FRAME_BYTES (BT_AUDIO_CHANNELS * 2)
#define PACKET_FRAMES (BT_AUDIO_PACKET_BYTES / FRAME_BYTES)
#define PACKET_MS (PACKET_FRAMES * 1000 / BT_AUDIO_RATE)
#define PI 3.14159265f

enum job {
  JOB_NONE,
  JOB_TONE,
  JOB_LIVE,
};

struct found {
  uint8_t address[BT_ADDRESS_BYTES];
  char name[NAME_BYTES];
  int rssi;
  int audio_class;
};

struct audio_state {
  pthread_mutex_t lock;
  char run_directory[PATH_BYTES];
  char data_directory[PATH_BYTES];
  int enabled;
  uint8_t handle;
  uint8_t uipc_channel;
  int scanning;
  struct found found[FOUND_LIMIT];
  int found_count;
  int target_set;
  uint8_t target[BT_ADDRESS_BYTES];
  int opening;
  int connected;
  int open_status;
  int started;
  int start_status;
  int start_rate;
  int delay_tenths_ms;
  enum job job;
  int job_seconds;
  volatile int stop_requested;
  long long pushed_bytes;
  int packets;
  int send_failures;
  int late_packets;
  char result[RESULT_BYTES];
};

static struct audio_state audio = {
  .lock = PTHREAD_MUTEX_INITIALIZER, .open_status = -1, .start_status = -1,
  .delay_tenths_ms = -1, .result = "idle",
};

static int switch_on(void);
static int ensure_enabled(void);
static void start_scan(void);
static void connect_headphones(const char *argument);
static int best_candidate(uint8_t address[BT_ADDRESS_BYTES]);
static void start_job(enum job job, const char *argument);
static void stop_job(void);
static void disconnect_headphones(void);
static void *run_job(void *argument);
static int start_stream(void);
static void stop_stream(void);
static void push_tone(int seconds);
static void forward_live(int seconds);
static void send_packet(uint8_t *packet, uint16_t length);
static void fill_tone(int16_t *samples, int frames, float *phase);
static float sine(float phase);
static void av_event(int event, void *message);
static void discovery_event(int event, void *message);
static void keep_found(const struct bsa_disc_new *found);
static void set_result(const char *format, ...);
static void write_status(void);
static void run_path(char *out, const char *name);
static void say(const char *format, ...);
static void sleep_ms(int ms);

void bt_audio_init(const char *run_directory, const char *data_directory) {
  snprintf(audio.run_directory, sizeof audio.run_directory, "%s", run_directory);
  snprintf(audio.data_directory, sizeof audio.data_directory, "%s", data_directory);
}

int bt_audio_is_command(const char *command) {
  return !strncmp(command, "audio-", 6);
}

void bt_audio_command(const char *command, int bluetooth_ready) {
  if (!bluetooth_ready) {
    set_result("refused reason=bluetooth_unavailable_or_remote_pairing");
    write_status();
    return;
  }
  if (!switch_on()) {
    set_result("switch_off: create %s/%s to allow headphone tests", audio.data_directory,
      BT_AUDIO_FLAG_FILE);
    write_status();
    return;
  }
  const char *argument = strchr(command, ' ');
  argument = argument ? argument + 1 : "";
  if (!strncmp(command, "audio-scan", 10)) start_scan();
  else if (!strncmp(command, "audio-connect", 13)) connect_headphones(argument);
  else if (!strncmp(command, "audio-tone", 10)) start_job(JOB_TONE, argument);
  else if (!strncmp(command, "audio-live", 10)) start_job(JOB_LIVE, argument);
  else if (!strncmp(command, "audio-stop", 10)) stop_job();
  else if (!strncmp(command, "audio-disconnect", 16)) disconnect_headphones();
  write_status();
}

int bt_audio_owns_address(const uint8_t address[BT_ADDRESS_BYTES]) {
  pthread_mutex_lock(&audio.lock);
  const int owned = audio.target_set && !memcmp(audio.target, address, BT_ADDRESS_BYTES);
  pthread_mutex_unlock(&audio.lock);
  return owned;
}

static int switch_on(void) {
  char path[PATH_BYTES * 2];
  snprintf(path, sizeof path, "%s/%s", audio.data_directory, BT_AUDIO_FLAG_FILE);
  return access(path, F_OK) == 0;
}

static int ensure_enabled(void) {
  if (audio.enabled) return 0;
  if (!bsa_sizes_fit(BSA_PART_SOUND)) {
    set_result("enable_failed request_size");
    return 1;
  }
  static struct bsa_av_enable enable;
  BSA_AvEnableInit(&enable);
  enable.sec_mask = BSA_SEC_AUTHENTICATE | BSA_SEC_ENCRYPT;
  enable.features = 0;
  enable.callback = av_event;
  const uint16_t enable_status = BSA_AvEnable(&enable);
  static struct bsa_av_register registration;
  BSA_AvRegisterInit(&registration);
  registration.channel = BSA_AV_CHANNEL_AUDIO;
  snprintf(registration.service_name, sizeof registration.service_name, "Freetvbox");
  const uint16_t register_status = enable_status == BSA_OK
    ? BSA_AvRegister(&registration)
    : enable_status;
  if (register_status != BSA_OK) {
    say("ENABLE_FAILED enable=%u register=%u", enable_status, register_status);
    set_result("enable_failed enable=%u register=%u", enable_status, register_status);
    return 1;
  }
  const uint8_t opened = UIPC_Open(registration.uipc_channel, NULL);
  const uint8_t blocking = UIPC_Ioctl(registration.uipc_channel, UIPC_WRITE_BLOCK, NULL);
  pthread_mutex_lock(&audio.lock);
  audio.enabled = 1;
  audio.handle = registration.handle;
  audio.uipc_channel = registration.uipc_channel;
  pthread_mutex_unlock(&audio.lock);
  say("ENABLED handle=%u uipc=%u open=%u blocking=%u", registration.handle,
    registration.uipc_channel, opened, blocking);
  return 0;
}

static void start_scan(void) {
  if (ensure_enabled()) return;
  pthread_mutex_lock(&audio.lock);
  const int busy = audio.scanning || audio.job != JOB_NONE;
  if (!busy) {
    audio.scanning = 1;
    audio.found_count = 0;
  }
  pthread_mutex_unlock(&audio.lock);
  if (busy) {
    set_result("scan_refused reason=busy");
    return;
  }
  struct bsa_disc_start request;
  BSA_DiscStartInit(&request);
  request.callback = discovery_event;
  request.nb_devices = 0;
  request.duration = SCAN_DURATION;
  request.mode = BSA_BR_EDR_GENERAL_INQUIRY;
  request.skip_name_request = 0;
  const uint16_t status = BSA_DiscStart(&request);
  say("SCAN status=%u", status);
  if (status == BSA_OK) {
    set_result("scanning");
    return;
  }
  pthread_mutex_lock(&audio.lock);
  audio.scanning = 0;
  pthread_mutex_unlock(&audio.lock);
  set_result("scan_failed status=%u", status);
}

static void connect_headphones(const char *argument) {
  if (ensure_enabled()) return;
  uint8_t address[BT_ADDRESS_BYTES];
  const int given = *argument && !bt_address_parse(argument, address);
  if (!given && best_candidate(address)) {
    set_result("connect_refused reason=no_headphones_found (scan first or give an address)");
    return;
  }
  pthread_mutex_lock(&audio.lock);
  memcpy(audio.target, address, BT_ADDRESS_BYTES);
  audio.target_set = 1;
  audio.opening = 1;
  audio.connected = 0;
  audio.open_status = -1;
  const uint8_t handle = audio.handle;
  pthread_mutex_unlock(&audio.lock);
  struct bsa_av_open request;
  BSA_AvOpenInit(&request);
  memcpy(request.bd_addr, address, BT_ADDRESS_BYTES);
  request.handle = handle;
  request.use_rc = 0;
  request.sec_mask = BSA_SEC_AUTHENTICATE | BSA_SEC_ENCRYPT;
  const uint16_t status = BSA_AvOpen(&request);
  char text[18];
  bt_address_format(address, text, sizeof text);
  say("CONNECT %s status=%u", text, status);
  if (status == BSA_OK) {
    set_result("connecting %s", text);
    return;
  }
  pthread_mutex_lock(&audio.lock);
  audio.opening = 0;
  pthread_mutex_unlock(&audio.lock);
  set_result("connect_failed status=%u", status);
}

static int best_candidate(uint8_t address[BT_ADDRESS_BYTES]) {
  pthread_mutex_lock(&audio.lock);
  int best = -1;
  for (int i = 0; i < audio.found_count; i++) {
    const struct found *found = &audio.found[i];
    if (!found->audio_class) continue;
    if (best < 0 || found->rssi > audio.found[best].rssi) best = i;
  }
  if (best >= 0) memcpy(address, audio.found[best].address, BT_ADDRESS_BYTES);
  pthread_mutex_unlock(&audio.lock);
  return best < 0;
}

static void start_job(enum job job, const char *argument) {
  const int asked = atoi(argument);
  const int fallback = job == JOB_TONE ? DEFAULT_TONE_SECONDS : DEFAULT_LIVE_SECONDS;
  const int seconds = asked > 0 && asked <= LONGEST_JOB_SECONDS ? asked : fallback;
  pthread_mutex_lock(&audio.lock);
  const int ready = audio.connected && audio.job == JOB_NONE;
  if (ready) {
    audio.job = job;
    audio.job_seconds = seconds;
    audio.stop_requested = 0;
    audio.pushed_bytes = 0;
    audio.packets = 0;
    audio.send_failures = 0;
    audio.late_packets = 0;
  }
  const int connected = audio.connected;
  pthread_mutex_unlock(&audio.lock);
  if (!ready) {
    set_result("stream_refused reason=%s", connected ? "busy" : "not_connected");
    return;
  }
  pthread_t thread;
  if (pthread_create(&thread, NULL, run_job, NULL)) {
    pthread_mutex_lock(&audio.lock);
    audio.job = JOB_NONE;
    pthread_mutex_unlock(&audio.lock);
    set_result("stream_failed reason=thread errno=%d", errno);
    return;
  }
  pthread_detach(thread);
  set_result("%s_starting seconds=%d", job == JOB_TONE ? "tone" : "live", seconds);
}

static void stop_job(void) {
  audio.stop_requested = 1;
  set_result("stop_requested");
}

static void disconnect_headphones(void) {
  pthread_mutex_lock(&audio.lock);
  const int busy = audio.job != JOB_NONE;
  const uint8_t handle = audio.handle;
  const int enabled = audio.enabled;
  pthread_mutex_unlock(&audio.lock);
  if (busy) {
    audio.stop_requested = 1;
    set_result("disconnect_refused reason=stream_running (stopping it; try again)");
    return;
  }
  if (!enabled) {
    set_result("disconnect_refused reason=not_enabled");
    return;
  }
  struct bsa_av_close request;
  BSA_AvCloseInit(&request);
  request.handle = handle;
  const uint16_t status = BSA_AvClose(&request);
  say("DISCONNECT status=%u", status);
  set_result("disconnecting status=%u", status);
}

static void *run_job(void *argument) {
  (void)argument;
  pthread_mutex_lock(&audio.lock);
  const enum job job = audio.job;
  const int seconds = audio.job_seconds;
  pthread_mutex_unlock(&audio.lock);
  if (!start_stream()) {
    if (job == JOB_TONE) push_tone(seconds);
    else forward_live(seconds);
    stop_stream();
  }
  pthread_mutex_lock(&audio.lock);
  audio.job = JOB_NONE;
  const long long pushed = audio.pushed_bytes;
  const int failures = audio.send_failures;
  const int late = audio.late_packets;
  const int was_streaming = !strncmp(audio.result, "streaming", 9);
  pthread_mutex_unlock(&audio.lock);
  say("STREAM_DONE job=%d bytes=%lld send_failures=%d late=%d", job, pushed, failures, late);
  if (was_streaming) {
    set_result("stream_done bytes=%lld send_failures=%d late_packets=%d", pushed, failures, late);
  }
  write_status();
  return NULL;
}

static int start_stream(void) {
  pthread_mutex_lock(&audio.lock);
  audio.started = 0;
  audio.start_status = -1;
  const uint8_t channel = audio.uipc_channel;
  pthread_mutex_unlock(&audio.lock);
  struct bsa_av_start request;
  BSA_AvStartInit(&request);
  request.media_feeding.format = BSA_AV_CODEC_PCM;
  request.media_feeding.cfg.pcm.sampling_freq = BT_AUDIO_RATE;
  request.media_feeding.cfg.pcm.num_channel = BT_AUDIO_CHANNELS;
  request.media_feeding.cfg.pcm.bit_per_sample = 16;
  request.feeding_mode = BSA_AV_FEEDING_ASYNCHRONOUS;
  request.latency = FEEDING_LATENCY_MS;
  request.uipc_channel = channel;
  const uint16_t status = BSA_AvStart(&request);
  say("START status=%u", status);
  if (status != BSA_OK) {
    set_result("start_failed status=%u", status);
    return 1;
  }
  for (int waited = 0; waited < START_WAIT_MS; waited += POLL_MS) {
    pthread_mutex_lock(&audio.lock);
    const int answered = audio.start_status >= 0;
    const int started = audio.started;
    pthread_mutex_unlock(&audio.lock);
    if (answered && started) {
      set_result("streaming");
      write_status();
      return 0;
    }
    if (answered) break;
    sleep_ms(POLL_MS);
  }
  set_result("start_not_confirmed status=%d", audio.start_status);
  stop_stream();
  return 1;
}

static void stop_stream(void) {
  struct bsa_av_stop request;
  BSA_AvStopInit(&request);
  request.pause = 0;
  request.uipc_channel = audio.uipc_channel;
  say("STOP status=%u", BSA_AvStop(&request));
}

static void push_tone(int seconds) {
  static int16_t samples[PACKET_FRAMES * BT_AUDIO_CHANNELS];
  float phase = 0;
  const long long started = monotonic_ms();
  const int packets = seconds * 1000 / PACKET_MS;
  for (int sent = 0; sent < packets && !audio.stop_requested; sent++) {
    fill_tone(samples, PACKET_FRAMES, &phase);
    send_packet((uint8_t *)samples, sizeof samples);
    const long long due = started + (long long)(sent + 1) * PACKET_MS - PACING_LEAD_MS;
    const long long now = monotonic_ms();
    if (due > now) sleep_ms((int)(due - now));
  }
}

static void forward_live(int seconds) {
  char path[PATH_BYTES * 2];
  run_path(path, BT_AUDIO_SOCKET);
  const int receiver = socket(AF_UNIX, SOCK_DGRAM, 0);
  struct sockaddr_un address = {.sun_family = AF_UNIX};
  snprintf(address.sun_path, sizeof address.sun_path, "%s", path);
  unlink(path);
  if (receiver < 0 || bind(receiver, (struct sockaddr *)&address, sizeof address)) {
    set_result("live_failed reason=socket errno=%d", errno);
    if (receiver >= 0) close(receiver);
    return;
  }
  static uint8_t packet[BT_AUDIO_PACKET_BYTES];
  const long long deadline = monotonic_ms() + (long long)seconds * 1000;
  while (!audio.stop_requested && monotonic_ms() < deadline) {
    struct pollfd waiting = {.fd = receiver, .events = POLLIN};
    if (poll(&waiting, 1, RECEIVE_WAIT_MS) <= 0) continue;
    const ssize_t got = recv(receiver, packet, sizeof packet, 0);
    if (got > 0) send_packet(packet, (uint16_t)got);
  }
  close(receiver);
  unlink(path);
}

static void send_packet(uint8_t *packet, uint16_t length) {
  const long long before = monotonic_ms();
  const int sent = UIPC_Send(audio.uipc_channel, 0, packet, length) == 1;
  const int late = monotonic_ms() - before > PACKET_MS * 4;
  pthread_mutex_lock(&audio.lock);
  if (sent) audio.pushed_bytes += length;
  else audio.send_failures++;
  audio.late_packets += late;
  audio.packets++;
  pthread_mutex_unlock(&audio.lock);
}

static void fill_tone(int16_t *samples, int frames, float *phase) {
  const float step = 2 * PI * TONE_HZ / BT_AUDIO_RATE;
  for (int frame = 0; frame < frames; frame++) {
    const int16_t value = (int16_t)(sine(*phase) * TONE_LEVEL);
    samples[frame * 2] = value;
    samples[frame * 2 + 1] = value;
    *phase += step;
    if (*phase >= 2 * PI) *phase -= 2 * PI;
  }
}

static float sine(float phase) {
  const int negative = phase > PI;
  const float x = negative ? phase - PI : phase;
  const float product = x * (PI - x);
  const float value = 16 * product / (5 * PI * PI - 4 * product);
  return negative ? -value : value;
}

static void av_event(int event, void *message) {
  const union bsa_av_msg *av = message;
  pthread_mutex_lock(&audio.lock);
  if (event == BSA_AV_OPEN_EVT) {
    audio.opening = 0;
    audio.open_status = av->open.status;
    audio.connected = av->open.status == BSA_OK;
  } else if (event == BSA_AV_CLOSE_EVT) {
    audio.connected = 0;
    audio.started = 0;
  } else if (event == BSA_AV_START_EVT) {
    audio.start_status = av->start.status;
    audio.started = av->start.status == BSA_OK;
    audio.start_rate = av->start.media_feeding.cfg.pcm.sampling_freq;
  } else if (event == BSA_AV_STOP_EVT) {
    audio.started = 0;
  } else if (event == BSA_AV_DELAY_EVT) {
    audio.delay_tenths_ms = av->delay.delay;
  }
  pthread_mutex_unlock(&audio.lock);
  if (event == BSA_AV_OPEN_EVT) {
    char text[18];
    bt_address_format(av->open.bd_addr, text, sizeof text);
    say("OPENED %s status=%u", text, av->open.status);
    set_result(av->open.status == BSA_OK ? "connected %s" : "connect_failed %s", text);
  } else if (event == BSA_AV_CLOSE_EVT) {
    say("CLOSED status=%u", av->close.status);
    set_result("disconnected");
  } else if (event == BSA_AV_START_EVT) {
    say("STARTED status=%u", av->start.status);
  } else if (event == BSA_AV_DELAY_EVT) {
    say("DELAY_REPORT tenths_ms=%u", av->delay.delay);
  } else {
    say("EVENT %d", event);
  }
  write_status();
}

static void discovery_event(int event, void *message) {
  if (event == BSA_DISC_NEW_EVT) {
    keep_found(message);
    return;
  }
  if (event != BSA_DISC_CMPL_EVT) return;
  pthread_mutex_lock(&audio.lock);
  audio.scanning = 0;
  const int count = audio.found_count;
  pthread_mutex_unlock(&audio.lock);
  set_result("scan_done found=%d", count);
  write_status();
}

static void keep_found(const struct bsa_disc_new *found) {
  const int audio_class = (found->class_of_device[1] & MAJOR_CLASS_MASK) ==
    AUDIO_VIDEO_MAJOR_CLASS;
  pthread_mutex_lock(&audio.lock);
  int slot = 0;
  while (slot < audio.found_count &&
    memcmp(audio.found[slot].address, found->bd_addr, BT_ADDRESS_BYTES)) {
    slot++;
  }
  if (slot < FOUND_LIMIT) {
    struct found *kept = &audio.found[slot];
    memcpy(kept->address, found->bd_addr, BT_ADDRESS_BYTES);
    if (found->name[0]) snprintf(kept->name, sizeof kept->name, "%s", found->name);
    kept->rssi = found->rssi;
    kept->audio_class = audio_class;
    if (slot == audio.found_count) audio.found_count++;
  }
  pthread_mutex_unlock(&audio.lock);
  char text[18];
  bt_address_format(found->bd_addr, text, sizeof text);
  say("SEEN %s audio=%d rssi=%d name=%s", text, audio_class, found->rssi, found->name);
}

static void set_result(const char *format, ...) {
  char text[RESULT_BYTES];
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(text, sizeof text, format, arguments);
  va_end(arguments);
  pthread_mutex_lock(&audio.lock);
  snprintf(audio.result, sizeof audio.result, "%s", text);
  pthread_mutex_unlock(&audio.lock);
}

static void write_status(void) {
  char path[PATH_BYTES * 2];
  char temporary[PATH_BYTES * 2 + 8];
  run_path(path, BT_AUDIO_STATUS_FILE);
  snprintf(temporary, sizeof temporary, "%s.new", path);
  FILE *file = fopen(temporary, "w");
  if (!file) return;
  pthread_mutex_lock(&audio.lock);
  char target[18] = "none";
  if (audio.target_set) bt_address_format(audio.target, target, sizeof target);
  fprintf(file, "result=%s\nenabled=%d scanning=%d found=%d\n", audio.result, audio.enabled,
    audio.scanning, audio.found_count);
  fprintf(file, "target=%s opening=%d connected=%d open_status=%d\n", target, audio.opening,
    audio.connected, audio.open_status);
  fprintf(file, "started=%d start_status=%d start_rate=%d delay_report_tenths_ms=%d\n",
    audio.started, audio.start_status, audio.start_rate, audio.delay_tenths_ms);
  fprintf(file, "job=%d packets=%d bytes=%lld send_failures=%d late_packets=%d\n", audio.job,
    audio.packets, audio.pushed_bytes, audio.send_failures, audio.late_packets);
  for (int i = 0; i < audio.found_count; i++) {
    char text[18];
    bt_address_format(audio.found[i].address, text, sizeof text);
    fprintf(file, "device %s audio=%d rssi=%d name=%s\n", text, audio.found[i].audio_class,
      audio.found[i].rssi, audio.found[i].name);
  }
  pthread_mutex_unlock(&audio.lock);
  if (fclose(file) == 0) rename(temporary, path);
}

static void run_path(char *out, const char *name) {
  snprintf(out, PATH_BYTES * 2, "%s/%s", audio.run_directory, name);
}

static void say(const char *format, ...) {
  char text[BT_MESSAGE_BYTES];
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(text, sizeof text, format, arguments);
  va_end(arguments);
  printf("FREETVBOX_BT AUDIO %s\n", text);
}

static void sleep_ms(int ms) {
  struct timespec wait = {ms / 1000, (long)(ms % 1000) * 1000000};
  while (nanosleep(&wait, &wait) && errno == EINTR) {}
}
