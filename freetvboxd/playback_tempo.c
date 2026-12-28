#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "maker_library.h"
#include "nexus_sizes.h"
#include "playback_tempo.h"

_Static_assert(sizeof(struct playback_sound) == 12, "the vendor audio trick state is 12 bytes");

int NEXUS_StcChannel_SetRate(void *channel, unsigned increment, unsigned prescale);
int NEXUS_AudioDecoder_SetTrickState(void *decoder, const struct playback_sound *state);
void NEXUS_AudioDecoder_GetTrickState(void *decoder, struct playback_sound *state);

union sound_room {
  struct playback_sound sound;
  uint8_t bytes[NEXUS_SIZE_ROOM];
};

static volatile int tempo_now = PLAYBACK_TEMPO_NORMAL;

#if PLAYBACK_TEMPO_SWITCHED_ON
static const struct playback_sound *in_room(union sound_room *room,
  const struct playback_sound *whole, struct playback_sound sound);

int NEXUS_StcChannel_SetRate(void *channel, unsigned increment, unsigned prescale) {
  static int (*real_set)(void *, unsigned, unsigned);
  if (!real_set) {
    *(void **)&real_set = dlsym(RTLD_NEXT, "NEXUS_StcChannel_SetRate");
    if (!real_set) return -1;
  }
  const int main_clock = maker_can(MAKER_PLAYBACK_SPEED) && channel == maker_handle(MAKER_CLOCK);
  const struct playback_clock asked = {increment, prescale};
  const struct playback_clock used = main_clock ? playback_tempo_clock(tempo_now, asked) : asked;
  return real_set(channel, used.increment, used.prescale);
}

int NEXUS_AudioDecoder_SetTrickState(void *decoder, const struct playback_sound *state) {
  static int (*real_set)(void *, const struct playback_sound *);
  if (!real_set) {
    *(void **)&real_set = dlsym(RTLD_NEXT, "NEXUS_AudioDecoder_SetTrickState");
    if (!real_set) return -1;
  }
  if (!maker_can(MAKER_PLAYBACK_SPEED)) return real_set(decoder, state);
  union sound_room room;
  if (decoder == maker_handle(MAKER_PASSTHROUGH_DECODER)) {
    const struct playback_sound normal = playback_tempo_sound(PLAYBACK_TEMPO_NORMAL, state);
    return real_set(decoder, in_room(&room, state, normal));
  }
  if (decoder != maker_handle(MAKER_AUDIO_DECODER)) return real_set(decoder, state);
  const struct playback_sound used = playback_tempo_sound(tempo_now, state);
  union sound_room held = {0};
  NEXUS_AudioDecoder_GetTrickState(decoder, &held.sound);
  const struct playback_sound now = held.sound;
  if (!playback_tempo_restarts_sound(&now, &used)) {
    return real_set(decoder, in_room(&room, state, used));
  }
  struct playback_sound stopped = now;
  stopped.stopped = 1;
  const int stop_rc = real_set(decoder, in_room(&room, &held.sound, stopped));
  const int start_rc = real_set(decoder, in_room(&room, state, used));
  printf("FREETVBOXD TEMPO SOUND FROM=%u TO=%u STOP_RC=%d START_RC=%d\n", now.rate, used.rate,
    stop_rc, start_rc);
  return start_rc;
}

static const struct playback_sound *in_room(union sound_room *room,
  const struct playback_sound *whole, struct playback_sound sound) {
  const size_t bytes = nexus_size_bytes(NEXUS_SIZE_SOUND_SPEED,
    maker_handle(MAKER_AUDIO_DECODER));
  if (bytes > sizeof sound) memcpy(room->bytes, whole, bytes);
  room->sound = sound;
  return &room->sound;
}
#endif

int playback_tempo(void) {
  return tempo_now;
}

void playback_tempo_use(int percent) {
  if (playback_tempo_known(percent)) tempo_now = percent;
}

unsigned playback_tempo_sound_rate(void) {
  void *decoder = maker_handle(MAKER_AUDIO_DECODER);
  if (!decoder || !maker_can(MAKER_PLAYBACK_SPEED)) return 0;
  union sound_room held = {0};
  NEXUS_AudioDecoder_GetTrickState(decoder, &held.sound);
  return held.sound.rate;
}
