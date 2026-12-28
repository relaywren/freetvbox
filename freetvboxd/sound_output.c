#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "monotonic.h"
#include "sound_clips.h"
#include "sound_cues.h"
#include "sound_mix.h"
#include "sound_output.h"
#include "sound_queue.h"
#include "volume.h"

int ymm_audio_PCMOpen(void **handle, int sample_rate, int bits_per_sample, int channels);
int ymm_audio_PCMGetBuffer(void *handle, void **buffer, size_t *bytes);
int ymm_audio_PCMReadComplete(void *handle, size_t bytes);
int ymm_audio_PCMClose(void *handle);
int ymm_audio_PCMSetBufferSize(void *handle, int bytes);
int NEXUS_AudioPlayback_GetStatus(void *playback, void *status);

#define FIFO_BYTES 16384
#define DEFAULT_FIFO_BYTES 0
#define DEVICE_TARGET_MS 40
#define INTRO_LEAD_MS 20
#define FEED_INTERVAL_MS 5
#define IDLE_CLOSE_MS 8000
#define OPEN_RETRY_MS 5000
#define WAKE_CHECK_MS 1000
#define CHUNK_FRAMES 1024u
#define BYTES_PER_FRAME 4u
#define STATUS_WORDS 256
#define STATUS_QUEUED_WORD 10
#define STATUS_FIFO_WORD 11
#define FIFO_SANE_BYTES (1024u * 1024u)
#define ENGINE_STALE_MS 200
#define ENGINE_SILENCE_MS 1000
#define SOFT_END_MS 120

struct device_status {
  int rc;
  uint32_t queued_bytes;
  uint32_t fifo_bytes;
};

struct intro {
  enum sound_intro_state state;
  struct sound_clip clip;
  int start_wanted;
  int64_t first_heard_us;
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static pthread_cond_t device_changed = PTHREAD_COND_INITIALIZER;
static struct sound_mixer mixer;
static struct sound_pack *pack;
static struct sound_cues cues;
static uint32_t cue_random = 0x9e3779b9u;
static unsigned holds;
static int thread_running;
static int device_busy;
static void *device;
static int status_works;
static int64_t last_active_ms;
static int64_t retry_after_ms;
static int64_t engine_driven_ms;
static struct intro intro;
static int64_t intro_heard_until_us;
static int64_t held_at_ms;
static uint32_t fifo_frames;
static struct sound_queue queue;
static int16_t chunk[CHUNK_FRAMES * 2];

static void *output_thread(void *argument);
static int audible(void);
static int turned_up(void);
static void play_due_cue(void);
static uint32_t next_random(void);
static void retire_stale_engine(void);
static int wants_device(void);
static int intro_waiting(void);
static int intro_in_use(void);
static int intro_ends_softly(void);
static int enough_queued(void);
static void start_intro_when_wanted(void);
static void note_intro_heard(void);
static void wait_for_work(void);
static void open_device(void);
static void *open_with_fifo(int fifo_bytes);
static void close_device(void);
static void feed_device(void);
static uint32_t frames_wanted(void *handle, size_t room, int keep_short);
static void learn_queue(uint32_t room_frames);
static struct device_status read_status(void *handle);
static const struct sound_clip *clip_named(const char *name);
static const struct music_song *song_named(const char *name);

void sound_output_start(void) {
  pthread_mutex_lock(&lock);
  if (thread_running) {
    pthread_mutex_unlock(&lock);
    return;
  }
  sound_engine_use(&mixer.engine, clip_named("engine-on"), clip_named("engine-off"),
    clip_named("squeal"));
  sound_cues_reset(&cues);
  pthread_t thread;
  thread_running = !pthread_create(&thread, NULL, output_thread, NULL);
  if (thread_running) pthread_detach(thread);
  pthread_mutex_unlock(&lock);
  printf("FREETVBOXD SOUND THREAD STARTED=%d\n", thread_running);
}

void sound_output_play(const char *name) {
  if (!name || !audible()) return;
  pthread_mutex_lock(&lock);
  const struct sound_clip *from_pack = sound_pack_effect(pack, name);
  const struct sound_clip *clip = from_pack ? from_pack : clip_named(name);
  if (clip && !holds) {
    sound_mixer_play(&mixer, clip);
    sound_cues_effect_started(&cues, monotonic_ms(), sound_clip_ms(clip));
    pthread_cond_signal(&wake);
  }
  pthread_mutex_unlock(&lock);
}

int sound_output_cue(const char *name, int big) {
  if (!name || !audible()) return 0;
  pthread_mutex_lock(&lock);
  int first = 0;
  const int takes = sound_pack_takes(pack, name, &first);
  const int take = holds ? -1 : sound_cues_pick(&cues, name, takes, monotonic_ms(),
    next_random(), big);
  const int slot = sound_cue_slot_of(name);
  if (take >= 0 && slot == SOUND_CUE_ANNOUNCER) {
    sound_cues_wait(&cues, first + take, monotonic_ms(), sound_mixer_effects_left_ms(&mixer));
  } else if (take >= 0) {
    sound_mixer_play_cue(&mixer, &pack->clips[first + take], slot);
  }
  if (take >= 0) pthread_cond_signal(&wake);
  pthread_mutex_unlock(&lock);
  return take >= 0;
}

struct sound_pack *sound_output_use_pack(struct sound_pack *next) {
  pthread_mutex_lock(&lock);
  struct sound_pack *previous = pack;
  if (previous) sound_mixer_forget_clips(&mixer, previous->clips, previous->count);
  pack = next;
  sound_cues_reset(&cues);
  pthread_mutex_unlock(&lock);
  return previous;
}

void sound_output_engine(const struct sound_engine_drive *drive) {
  const int heard = audible();
  pthread_mutex_lock(&lock);
  engine_driven_ms = monotonic_ms();
  if (holds) sound_engine_silence(&mixer.engine);
  else if (heard) sound_engine_drive(&mixer.engine, drive);
  else sound_engine_stop(&mixer.engine);
  pthread_cond_signal(&wake);
  pthread_mutex_unlock(&lock);
}

void sound_output_attach_game(struct sound_ring *ring) {
  pthread_mutex_lock(&lock);
  sound_mixer_attach(&mixer, ring);
  pthread_cond_signal(&wake);
  pthread_mutex_unlock(&lock);
}

void sound_output_detach_game(void) {
  pthread_mutex_lock(&lock);
  printf("FREETVBOXD SOUND GAME_DETACH UNDERRUNS=%u DROPS=%u\n", mixer.stream.underruns,
    mixer.stream.drops);
  sound_mixer_detach(&mixer);
  mixer.stream.underruns = 0;
  mixer.stream.drops = 0;
  pthread_mutex_unlock(&lock);
}

void sound_output_pause_game(int paused) {
  pthread_mutex_lock(&lock);
  sound_mixer_pause(&mixer, paused);
  pthread_cond_signal(&wake);
  pthread_mutex_unlock(&lock);
}

void sound_output_music(const char *song) {
  const struct music_song *found = song ? song_named(song) : NULL;
  pthread_mutex_lock(&lock);
  if (found) sound_music_play(&mixer.music, found);
  else if (holds) sound_music_start(&mixer.music, NULL);
  else sound_music_stop(&mixer.music);
  pthread_cond_signal(&wake);
  pthread_mutex_unlock(&lock);
  printf("FREETVBOXD SOUND MUSIC SONG=%s\n", found ? found->name : "none");
}

void sound_output_pause_music(int paused) {
  pthread_mutex_lock(&lock);
  sound_music_pause(&mixer.music, paused);
  if (paused) sound_cues_cancel(&cues);
  pthread_cond_signal(&wake);
  pthread_mutex_unlock(&lock);
}

int sound_output_intro_prepare(const struct sound_clip *clip) {
  if (!clip || !turned_up()) return 0;
  pthread_mutex_lock(&lock);
  const int refused = !thread_running || monotonic_ms() < retry_after_ms;
  intro.state = refused ? SOUND_INTRO_SILENT : SOUND_INTRO_OPENING;
  intro.clip = *clip;
  intro.start_wanted = 0;
  pthread_cond_signal(&wake);
  pthread_mutex_unlock(&lock);
  return !refused;
}

void sound_output_intro_start(void) {
  pthread_mutex_lock(&lock);
  if (intro_waiting()) intro.start_wanted = 1;
  pthread_mutex_unlock(&lock);
}

enum sound_intro_state sound_output_intro_state(int *starts_in_ms) {
  pthread_mutex_lock(&lock);
  const enum sound_intro_state state = intro.state;
  const int64_t left_us = intro.first_heard_us - monotonic_us();
  pthread_mutex_unlock(&lock);
  *starts_in_ms = state == SOUND_INTRO_PLAYING ? (int)(left_us / 1000) : 0;
  return state;
}

void sound_output_intro_stop(void) {
  pthread_mutex_lock(&lock);
  intro.state = SOUND_INTRO_SILENT;
  sound_mixer_end_intro(&mixer, SOUND_INTRO_FADE_FRAMES);
  pthread_mutex_unlock(&lock);
}

void sound_output_hold(enum sound_hold reason, int held) {
  pthread_mutex_lock(&lock);
  const unsigned before = holds;
  if (held) holds |= reason;
  else holds &= ~(unsigned)reason;
  if (held) sound_mixer_silence_voices(&mixer);
  if (held) sound_cues_cancel(&cues);
  if (held) intro.state = SOUND_INTRO_SILENT;
  if (held) sound_mixer_end_intro(&mixer, SOUND_TAIL_FRAMES);
  if (held) held_at_ms = monotonic_ms();
  pthread_cond_signal(&wake);
  while (held && device_busy) pthread_cond_wait(&device_changed, &lock);
  const unsigned after = holds;
  pthread_mutex_unlock(&lock);
  if (before != after) printf("FREETVBOXD SOUND HOLDS=%u\n", after);
}

static void *output_thread(void *argument) {
  (void)argument;
  pthread_mutex_lock(&lock);
  for (;;) {
    retire_stale_engine();
    play_due_cue();
    if (!device) {
      wait_for_work();
      open_device();
      continue;
    }
    const int idle = monotonic_ms() - last_active_ms > IDLE_CLOSE_MS;
    if ((holds && !intro_ends_softly()) || idle) {
      close_device();
      continue;
    }
    feed_device();
    pthread_mutex_unlock(&lock);
    usleep(FEED_INTERVAL_MS * 1000);
    pthread_mutex_lock(&lock);
  }
  return NULL;
}

static void play_due_cue(void) {
  const int clip = sound_cues_take_due(&cues, monotonic_ms());
  if (clip >= 0 && pack && clip < pack->count) {
    sound_mixer_play_cue(&mixer, &pack->clips[clip], SOUND_CUE_ANNOUNCER);
  }
}

static int turned_up(void) {
  int level = 0;
  int muted = 0;
  int silenced = 0;
  volume_read(&level, &muted, &silenced);
  return !muted && level;
}

static int audible(void) {
  int level = 0;
  int muted = 0;
  int silenced = 0;
  volume_read(&level, &muted, &silenced);
  return !muted && !silenced && level;
}

static uint32_t next_random(void) {
  cue_random = cue_random * 1664525u + 1013904223u;
  return cue_random >> 8;
}

static void retire_stale_engine(void) {
  if (!sound_engine_active(&mixer.engine)) return;
  const int64_t quiet_ms = monotonic_ms() - engine_driven_ms;
  if (quiet_ms > ENGINE_SILENCE_MS) sound_engine_silence(&mixer.engine);
  else if (quiet_ms > ENGINE_STALE_MS) sound_engine_stop(&mixer.engine);
}

static int wants_device(void) {
  retire_stale_engine();
  const int retrying = monotonic_ms() < retry_after_ms;
  return !holds && !retrying && (sound_mixer_active(&mixer) || sound_cues_waiting(&cues) ||
    intro_waiting());
}

static int intro_waiting(void) {
  return intro.state == SOUND_INTRO_OPENING || intro.state == SOUND_INTRO_READY;
}

static int intro_in_use(void) {
  return intro_waiting() || sound_mixer_intro_playing(&mixer) ||
    monotonic_us() < intro_heard_until_us;
}

static int intro_ends_softly(void) {
  const int heard = sound_mixer_intro_playing(&mixer) || monotonic_us() < intro_heard_until_us;
  return heard && monotonic_ms() - held_at_ms < SOFT_END_MS;
}

static int enough_queued(void) {
  return sound_queue_frames(&queue, monotonic_us()) >=
    sound_frames_for_ms(SOUND_OUTPUT_RATE, INTRO_LEAD_MS);
}

static void wait_for_work(void) {
  while (!wants_device()) {
    struct timespec deadline;
    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_sec += WAKE_CHECK_MS / 1000;
    pthread_cond_timedwait(&wake, &lock, &deadline);
  }
}

static void open_device(void) {
  device_busy = 1;
  pthread_mutex_unlock(&lock);
  const int64_t asked_ms = monotonic_ms();
  void *handle = open_with_fifo(FIFO_BYTES);
  if (!handle) handle = open_with_fifo(DEFAULT_FIFO_BYTES);
  const struct device_status status = handle ? read_status(handle) : (struct device_status){0};
  pthread_mutex_lock(&lock);
  status_works = !status.rc && status.fifo_bytes > 0 && status.fifo_bytes <= FIFO_SANE_BYTES &&
    status.queued_bytes <= status.fifo_bytes;
  const int fifo_sane = status.fifo_bytes > 0 && status.fifo_bytes <= FIFO_SANE_BYTES;
  fifo_frames = (fifo_sane ? status.fifo_bytes : FIFO_BYTES) / BYTES_PER_FRAME;
  sound_queue_forget(&queue);
  printf("FREETVBOXD SOUND OPEN OK=%d STATUS_RC=%d FIFO_BYTES=%u QUEUED_BYTES=%u PACED=%d "
    "OPEN_MS=%lld\n", handle != NULL, status.rc, status.fifo_bytes, status.queued_bytes,
    status_works, (long long)(monotonic_ms() - asked_ms));
  device = handle;
  last_active_ms = monotonic_ms();
  if (handle) return;
  device_busy = 0;
  intro.state = SOUND_INTRO_SILENT;
  retry_after_ms = monotonic_ms() + OPEN_RETRY_MS;
  sound_mixer_silence_voices(&mixer);
  pthread_cond_broadcast(&device_changed);
}

static void *open_with_fifo(int fifo_bytes) {
  ymm_audio_PCMSetBufferSize(NULL, fifo_bytes);
  void *handle = NULL;
  const int rc = ymm_audio_PCMOpen(&handle, SOUND_OUTPUT_RATE, 16, 2);
  if (!rc && handle) return handle;
  printf("FREETVBOXD SOUND OPEN_FAILED FIFO_REQUEST=%d RC=%d\n", fifo_bytes, rc);
  return NULL;
}

static void close_device(void) {
  void *handle = device;
  sound_mixer_drop_intro(&mixer);
  intro_heard_until_us = 0;
  pthread_mutex_unlock(&lock);
  const int rc = ymm_audio_PCMClose(handle);
  pthread_mutex_lock(&lock);
  device = NULL;
  device_busy = 0;
  printf("FREETVBOXD SOUND CLOSE RC=%d HOLDS=%u UNDERRUNS=%u DROPS=%u\n", rc, holds,
    mixer.stream.underruns, mixer.stream.drops);
  pthread_cond_broadcast(&device_changed);
}

static void feed_device(void) {
  void *handle = device;
  const int keep_short = intro_in_use();
  pthread_mutex_unlock(&lock);
  void *buffer = NULL;
  size_t room = 0;
  const int rc = ymm_audio_PCMGetBuffer(handle, &buffer, &room);
  const uint32_t frames = rc || !buffer ? 0 : frames_wanted(handle, room, keep_short);
  pthread_mutex_lock(&lock);
  const int intro_opens = !holds && intro.state == SOUND_INTRO_OPENING;
  if (intro_opens && enough_queued()) intro.state = SOUND_INTRO_READY;
  if (intro_waiting()) last_active_ms = monotonic_ms();
  if (!frames) return;
  start_intro_when_wanted();
  const int intro_was_playing = sound_mixer_intro_playing(&mixer);
  sound_mixer_render(&mixer, chunk, frames);
  if (sound_mixer_active(&mixer)) last_active_ms = monotonic_ms();
  pthread_mutex_unlock(&lock);
  memcpy(buffer, chunk, frames * BYTES_PER_FRAME);
  ymm_audio_PCMReadComplete(handle, frames * BYTES_PER_FRAME);
  pthread_mutex_lock(&lock);
  const int filled = !status_works && !keep_short && frames == room / BYTES_PER_FRAME;
  if (filled) sound_queue_set(&queue, monotonic_us(), fifo_frames);
  else sound_queue_wrote(&queue, monotonic_us(), frames);
  if (intro_was_playing) note_intro_heard();
}

static void note_intro_heard(void) {
  intro_heard_until_us = sound_queue_next_heard_us(&queue, monotonic_us());
  if (sound_mixer_intro_playing(&mixer)) return;
  printf("FREETVBOXD SOUND INTRO END HEARD_MS=%lld DRY=%u HOLDS=%u\n",
    (long long)((intro_heard_until_us - intro.first_heard_us) / 1000), queue.dry, holds);
}

static void start_intro_when_wanted(void) {
  const int ready = intro.state == SOUND_INTRO_READY && intro.start_wanted;
  if (!ready || sound_mixer_intro_playing(&mixer)) return;
  const int64_t now_us = monotonic_us();
  sound_mixer_play_intro(&mixer, &intro.clip);
  intro.first_heard_us = sound_queue_next_heard_us(&queue, now_us);
  intro.state = SOUND_INTRO_PLAYING;
  queue.dry = 0;
  printf("FREETVBOXD SOUND INTRO START CLIP=%s QUEUE_MS=%lld PACED=%d\n", intro.clip.name,
    (long long)((intro.first_heard_us - now_us) / 1000), status_works);
}

static uint32_t frames_wanted(void *handle, size_t room, int keep_short) {
  uint32_t frames = (uint32_t)(room / BYTES_PER_FRAME);
  if (!queue.known) learn_queue(frames);
  if (frames > CHUNK_FRAMES) frames = CHUNK_FRAMES;
  if (!status_works && !keep_short) return frames;
  const struct device_status status = status_works ? read_status(handle)
    : (struct device_status){0};
  if (status.rc || status.queued_bytes > status.fifo_bytes) return frames;
  if (status_works) {
    sound_queue_set(&queue, monotonic_us(), status.queued_bytes / BYTES_PER_FRAME);
  }
  const uint32_t queued = sound_queue_frames(&queue, monotonic_us());
  const uint32_t target = sound_frames_for_ms(SOUND_OUTPUT_RATE, DEVICE_TARGET_MS);
  if (queued >= target) return 0;
  return target - queued < frames ? target - queued : frames;
}

static void learn_queue(uint32_t room_frames) {
  const uint32_t queued = room_frames < fifo_frames ? fifo_frames - room_frames : 0;
  sound_queue_set(&queue, monotonic_us(), queued);
}

static struct device_status read_status(void *handle) {
  uint32_t words[STATUS_WORDS] = {0};
  void *playback = *(void **)handle;
  const int rc = playback ? NEXUS_AudioPlayback_GetStatus(playback, words) : -1;
  return (struct device_status){rc, words[STATUS_QUEUED_WORD], words[STATUS_FIFO_WORD]};
}

static const struct sound_clip *clip_named(const char *name) {
  if (!name) return NULL;
  for (int i = 0; i < sound_clip_count; i++) {
    if (!strcmp(sound_clips[i].name, name)) return &sound_clips[i];
  }
  return NULL;
}

static const struct music_song *song_named(const char *name) {
  for (int i = 0; i < music_song_count; i++) {
    if (!strcmp(music_songs[i].name, name)) return &music_songs[i];
  }
  return NULL;
}
