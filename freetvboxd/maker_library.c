#define _GNU_SOURCE
#include <dlfcn.h>
#include <link.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "maker_library.h"
#include "struct_size.h"

#define SEGMENT_LIMIT 8
#define SETTINGS_ROOM 1024
#define WORD_BYTES 4

struct segment {
  uint32_t start;
  uint32_t end;
};

struct loaded_library {
  uint32_t base;
  int count;
  struct segment segments[SEGMENT_LIMIT];
};

typedef void *(*handle_fn)(void);

static pthread_once_t read_once = PTHREAD_ONCE_INIT;
static struct maker_library_facts facts;
static struct loaded_library library;
static uint8_t *settop;
static handle_fn handle_calls[MAKER_PLACE_COUNT];

static void read_library(void);
static void find_settop(void);
static void find_handle_calls(void);
static int note_segments(struct dl_phdr_info *info, size_t size, void *context);
static int read_code_word(const struct maker_image *image, uint32_t address, uint32_t *value);
static int find_code(const struct maker_image *image, const char *name, uint32_t *start,
  uint32_t *size);
static void measure_settings(void);
static void fill_settings(void *call, void *bytes);
static int settings_start_the_object(uint32_t bytes);
static uint8_t *settop_at(int offset);
static uint32_t word_at(int offset);

const struct maker_library_facts *maker_library_read(void) {
  pthread_once(&read_once, read_library);
  return &facts;
}

void *maker_function(const char *name) {
  return dlsym(RTLD_DEFAULT, name);
}

void maker_library_report(int names_every_place) {
  const struct maker_library_facts *seen = maker_library_read();
  int counts[MAKER_STATE_COUNT] = {0};
  for (int i = 0; i < MAKER_PLACE_COUNT; i++) counts[seen->places.found[i].state]++;
  printf("FREETVBOXD MAKER_LIBRARY OBJECT=%u CONFIRMED=%d MOVED=%d UNSURE=%d LOST=%d SETTINGS=%u "
    "SETTINGS_FIRST=%d CHANNEL_FACTS=%s CHANNEL_FACTS_BYTES=%d\n", (unsigned)seen->settop_size,
    counts[MAKER_CONFIRMED], counts[MAKER_MOVED], counts[MAKER_UNSURE],
    counts[MAKER_LOST],     (unsigned)seen->settings_bytes, seen->settings_at_the_start,
    maker_state_name(seen->places.mpeg.state), seen->places.mpeg.copied_bytes);
  const char *mismatch = maker_places_mismatch(&seen->places);
  printf("FREETVBOXD MAKER_MISMATCH=%s\n", mismatch ? mismatch : "none");
  printf("FREETVBOXD MAKER_EVENT STATE=%s KIND=%d CODE=%d RAW=%d\n",
    maker_state_name(seen->places.event.state), seen->places.event.kind, seen->places.event.code,
    seen->places.event.raw);
  for (int i = 0; i < MAKER_PLACE_COUNT; i++) {
    const struct maker_finding *found = &seen->places.found[i];
    if (found->state == MAKER_CONFIRMED && !names_every_place) continue;
    printf("FREETVBOXD MAKER_PLACE NAME=%s STATE=%s AT=%d USUAL=%d\n",
      maker_place_name((enum maker_place)i), maker_state_name(found->state), found->offset,
      maker_place_usual((enum maker_place)i));
  }
}

void maker_library_check_running(void) {
  static const enum maker_place handles[] = {MAKER_DISPLAY, MAKER_WINDOW, MAKER_VIDEO_DECODER,
    MAKER_AUDIO_DECODER};
  int agree = 0;
  int asked = 0;
  maker_library_read();
  for (size_t i = 0; i < sizeof handles / sizeof handles[0]; i++) {
    if (!handle_calls[handles[i]]) continue;
    asked++;
    agree += (uintptr_t)handle_calls[handles[i]]() == maker_word(handles[i]);
  }
  int (*const protection)(void) = (int (*)(void))(uintptr_t)maker_function("ys_get_hdcp_mode");
  printf("FREETVBOXD MAKER_RUNNING HANDLES=%d AGREE=%d COPY_PROTECTION=%d BUFFERS=%u\n", asked,
    agree, protection ? protection() : -1, (unsigned)maker_word(MAKER_BUFFER_COUNT));
}

int maker_place_offset(enum maker_place place) {
  const struct maker_library_facts *seen = maker_library_read();
  return maker_place_offset_in(&seen->places, place, seen->settop_size);
}

int maker_place_usable(enum maker_place place) {
  maker_library_read();
  if (handle_calls[place]) return 1;
  const int offset = maker_place_offset(place);
  return offset >= 0 && maker_place_holds(&facts.places, place, word_at(offset));
}

int maker_settings_offset(enum maker_place place) {
  const struct maker_library_facts *seen = maker_library_read();
  const enum maker_state state = seen->places.found[place].state;
  const int is_elsewhere = state == MAKER_LOST ||
    (state == MAKER_MOVED && !seen->settings_at_the_start);
  if (is_elsewhere) return -1;
  const int offset = seen->settings_at_the_start ? seen->places.found[place].offset
    : maker_place_usual(place);
  const int fits = !seen->settings_bytes || (uint32_t)offset + WORD_BYTES <= seen->settings_bytes;
  return fits ? offset : -1;
}

uint32_t maker_word(enum maker_place place) {
  return maker_word_at(place, 0);
}

uint32_t maker_word_at(enum maker_place place, int index) {
  const int offset = maker_place_offset(place);
  return offset < 0 ? 0 : word_at(offset + index * WORD_BYTES);
}

void *maker_handle(enum maker_place place) {
  maker_library_read();
  if (handle_calls[place]) return handle_calls[place]();
  return maker_place_usable(place) ? (void *)(uintptr_t)maker_word(place) : NULL;
}

int maker_decoder_places(uint32_t places[2]) {
  if (!maker_library_read()->places.decoder_places_read) return -1;
  int (*const read_places)(uint32_t *, uint32_t *) =
    (int (*)(uint32_t *, uint32_t *))(uintptr_t)maker_function("ys_get_decode_status_pts");
  return read_places ? read_places(&places[0], &places[1]) : -1;
}

int maker_put_word(enum maker_place place, uint32_t value) {
  const int offset = maker_place_offset(place);
  uint8_t *bytes = offset < 0 ? NULL : settop_at(offset);
  if (!bytes || !maker_place_holds(&facts.places, place, maker_word(place))) {
    printf("FREETVBOXD MAKER_PLACE NAME=%s NOT_WRITTEN AT=%d HOLDS=%u\n", maker_place_name(place),
      offset, (unsigned)maker_word(place));
    return -1;
  }
  memcpy(bytes, &value, sizeof value);
  return 0;
}

static void read_library(void) {
  find_settop();
  find_handle_calls();
  const struct maker_image image = {read_code_word, find_code, (uint32_t)(uintptr_t)settop,
    facts.settop_size, NULL};
  maker_places_read(&image, &facts.places);
  measure_settings();
}

static void find_settop(void) {
  Dl_info info;
  const ElfW(Sym) *symbol = NULL;
  uint8_t *found = dlsym(RTLD_DEFAULT, "gSettopParams");
  if (!found || !dladdr1(found, &info, (void **)&symbol, RTLD_DL_SYMENT) || !symbol) return;
  settop = found;
  facts.settop_size = symbol->st_size;
  library.base = (uint32_t)(uintptr_t)info.dli_fbase;
  dl_iterate_phdr(note_segments, NULL);
}

static void find_handle_calls(void) {
  static const struct {
    enum maker_place place;
    const char *name;
  } calls[] = {
    {MAKER_DISPLAY, "yhw_vout_getHybroadNexusDisplayHandle"},
    {MAKER_WINDOW, "yhw_vout_getHybroadNexusWindowHandle"},
    {MAKER_VIDEO_DECODER, "yhw_vout_getHybroadNexusVideoDecoder"},
    {MAKER_AUDIO_DECODER, "yhw_vout_getHybroadNexusAudioDecoder"},
  };
  for (size_t i = 0; i < sizeof calls / sizeof calls[0]; i++) {
    handle_calls[calls[i].place] = (handle_fn)(uintptr_t)maker_function(calls[i].name);
  }
}

static int note_segments(struct dl_phdr_info *info, size_t size, void *context) {
  (void)size;
  (void)context;
  if ((uint32_t)info->dlpi_addr != library.base) return 0;
  for (int i = 0; i < info->dlpi_phnum && library.count < SEGMENT_LIMIT; i++) {
    const ElfW(Phdr) *header = &info->dlpi_phdr[i];
    if (header->p_type != PT_LOAD || !(header->p_flags & PF_R)) continue;
    const uint32_t start = library.base + (uint32_t)header->p_vaddr;
    library.segments[library.count++] = (struct segment){start, start + header->p_memsz};
  }
  return 1;
}

static int read_code_word(const struct maker_image *image, uint32_t address, uint32_t *value) {
  (void)image;
  for (int i = 0; i < library.count; i++) {
    const struct segment *segment = &library.segments[i];
    if (address < segment->start || address > segment->end - WORD_BYTES) continue;
    memcpy(value, (const void *)(uintptr_t)address, sizeof *value);
    return 0;
  }
  return -1;
}

static int find_code(const struct maker_image *image, const char *name, uint32_t *start,
  uint32_t *size) {
  (void)image;
  Dl_info info;
  const ElfW(Sym) *symbol = NULL;
  void *code = maker_function(name);
  if (!code || !dladdr1(code, &info, (void **)&symbol, RTLD_DL_SYMENT) || !symbol) return -1;
  if ((uint32_t)(uintptr_t)info.dli_fbase != library.base) return -1;
  *start = (uint32_t)(uintptr_t)code;
  *size = symbol->st_size;
  return 0;
}

static void measure_settings(void) {
  void *defaults = maker_function("ys_get_default_settings");
  if (!defaults || !settop) return;
  facts.settings_bytes = (uint32_t)struct_size_written(fill_settings, defaults);
  facts.settings_at_the_start = settings_start_the_object(facts.settings_bytes);
}

static void fill_settings(void *call, void *bytes) {
  ((int (*)(void *))(uintptr_t)call)(bytes);
}

static int settings_start_the_object(uint32_t bytes) {
  static uint8_t before[SETTINGS_ROOM];
  static uint8_t copy[STRUCT_SIZE_ROOM];
  int (*const read_settings)(void *) =
    (int (*)(void *))(uintptr_t)maker_function("ys_get_settings");
  if (!read_settings || !bytes || bytes > sizeof before || bytes > facts.settop_size) return 0;
  memcpy(before, settop, bytes);
  for (uint32_t i = 0; i < bytes; i++) settop[i] = (uint8_t)(i * 7 + 1);
  read_settings(copy);
  const int same = !memcmp(copy, settop, bytes);
  memcpy(settop, before, bytes);
  return same;
}

static uint32_t word_at(int offset) {
  const uint8_t *bytes = settop_at(offset);
  uint32_t value = 0;
  if (bytes) memcpy(&value, bytes, sizeof value);
  return value;
}

static uint8_t *settop_at(int offset) {
  const uint32_t size = maker_library_read()->settop_size;
  if (offset < 0 || size < WORD_BYTES || (uint32_t)offset > size - WORD_BYTES) return NULL;
  return settop + offset;
}
