#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "maker_library.h"
#include "picture_shape.h"
#include "video_capture.h"

typedef uint32_t word;

int NEXUS_VideoDecoder_GetStatus(void *decoder, void *status);
void *NEXUS_VideoDecoder_CreateStripedSurface(void *decoder);
void NEXUS_VideoDecoder_DestroyStripedSurface(void *decoder, void *striped_surface);
void NEXUS_StripedSurface_GetCreateSettings(void *striped_surface, void *settings);
void NEXUS_VideoWindow_GetSettings(void *window, void *settings);
void NEXUS_Display_GetSettings(void *display, void *settings);
void NEXUS_VideoFormat_GetInfo(word format, void *info);
void NEXUS_Surface_GetCreateSettings(void *surface, void *settings);
void NEXUS_Surface_GetDefaultCreateSettings(void *settings);
void *NEXUS_Surface_Create(const void *settings);
int NEXUS_Surface_GetMemory(void *surface, void *memory);
void NEXUS_Surface_Flush(void *surface);
void *NEXUS_Platform_GetFramebufferHeap(unsigned index);
int NEXUS_Graphics2D_DestripeToSurface(void *graphics, void *striped_surface, void *target_surface,
  const void *target_rect);
int NEXUS_Graphics2D_Checkpoint(void *graphics, const void *callback);
void NEXUS_Surface_Destroy(void *surface);

#define OPAQUE_SETTINGS_BYTES 1024
#define SURFACE_PIXEL_FORMAT 0
#define SURFACE_WIDTH 8
#define SURFACE_HEIGHT 10
#define SURFACE_HEAP 44
#define SURFACE_MEMORY_BUFFER 0
#define SURFACE_MEMORY_PITCH 4
#define STRIPED_WIDTH 4
#define STRIPED_HEIGHT 8
#define DECODER_STARTED 0
#define NEXUS_RECT_BYTES 8
#define WINDOW_POSITION 0
#define DISPLAY_FORMAT 12
#define FORMAT_WIDTH 8
#define FORMAT_HEIGHT 12
#define GRAPHICS2D_QUEUE_FULL 0x01010004
#define BLIT_ATTEMPTS 50
#define BLIT_RETRY_US 20000
#define BLIT_WAIT_US 5000
#define BLIT_WAIT_ATTEMPTS 200
#define MAX_SOURCES 4

struct screen_rect {
  int x;
  int y;
  int width;
  int height;
};

static pthread_mutex_t capture_lock = PTHREAD_MUTEX_INITIALIZER;
static void *target_surface;
static uint8_t *target_pixels;
static unsigned target_pitch;
static struct video_capture_source sources[MAX_SOURCES];
static int source_count;

static int capture_into_target(void *template_surface, int screen_width, int screen_height,
  struct screen_rect *rect);
static int capture_sources(int screen_width, int screen_height, struct screen_rect *rect);
static int capture_source(const struct video_capture_source *source, int screen_width,
  int screen_height);
static void clear_target(int height);
static struct screen_rect shaped_rect(struct screen_rect window, enum picture_shown shown);
static void crop_to_fill(const struct screen_rect *rect);
static int ensure_target(void *template_surface, int width, int height);
static struct screen_rect window_rect_on_screen(int screen_width, int screen_height);
static struct screen_rect display_rect_on_screen(struct screen_rect rect, int screen_width,
  int screen_height);
static struct screen_rect display_size(int screen_width, int screen_height);
static struct screen_rect clamp_rect(struct screen_rect rect, int screen_width, int screen_height);
static int create_target(void *template_surface, int width, int height);
static int decoder_started(void *decoder);
static struct screen_rect striped_size(void *striped_surface);
static int destripe_into_target(void *graphics, void *striped_surface,
  const struct screen_rect *rect);
static int wait_for_blits(void *graphics);
static void log_capture(const struct screen_rect *picture, const struct screen_rect *rect,
  int destripe, int waited);
static void put_handle(uint8_t *settings, int offset, void *handle);
static void put_u16(uint8_t *settings, int offset, unsigned value);
static void put_word(uint8_t *settings, int offset, word value);
static void put_rect(uint8_t *settings, int offset, const struct screen_rect *rect);
static word read_word(const uint8_t *settings, int offset);
static int read_s16(const uint8_t *settings, int offset);
static unsigned read_u16(const uint8_t *settings, int offset);

int video_capture_take(void *template_surface, int screen_width, int screen_height,
  struct video_capture *capture) {
  pthread_mutex_lock(&capture_lock);
  struct screen_rect rect;
  const int rc = capture_into_target(template_surface, screen_width, screen_height, &rect);
  if (rc) {
    pthread_mutex_unlock(&capture_lock);
    return rc;
  }
  capture->pixels = target_pixels;
  capture->pitch = target_pitch;
  capture->x = rect.x;
  capture->y = rect.y;
  capture->width = rect.width;
  capture->height = rect.height;
  return 0;
}

void video_capture_release(void) {
  pthread_mutex_unlock(&capture_lock);
}

void video_capture_hold(void) {
  pthread_mutex_lock(&capture_lock);
}

void video_capture_let_go(void) {
  pthread_mutex_unlock(&capture_lock);
}

void video_capture_use_sources(const struct video_capture_source *chosen, int count) {
  pthread_mutex_lock(&capture_lock);
  source_count = count < 0 ? 0 : count > MAX_SOURCES ? MAX_SOURCES : count;
  for (int i = 0; i < source_count; i++) sources[i] = chosen[i];
  pthread_mutex_unlock(&capture_lock);
}

static int capture_into_target(void *template_surface, int screen_width, int screen_height,
  struct screen_rect *rect) {
  void *graphics = maker_handle(MAKER_GRAPHICS);
  void *decoder = maker_handle(MAKER_VIDEO_DECODER);
  if (!graphics || !template_surface || !maker_can(MAKER_VIDEO_SCREENSHOT)) return 1;
  if (ensure_target(template_surface, screen_width, screen_height)) return 2;
  if (source_count) return capture_sources(screen_width, screen_height, rect);
  if (!decoder) return 1;
  void *striped_surface = decoder_started(decoder)
    ? NEXUS_VideoDecoder_CreateStripedSurface(decoder)
    : NULL;
  if (!striped_surface) {
    printf("FREETVBOXD VIDEO CAPTURE NONE\n");
    fflush(stdout);
    return 3;
  }
  const enum picture_shown shown = picture_shape_shown();
  *rect = shaped_rect(window_rect_on_screen(screen_width, screen_height), shown);
  const struct screen_rect picture = striped_size(striped_surface);
  const int destripe = destripe_into_target(graphics, striped_surface, rect);
  const int waited = destripe ? destripe : wait_for_blits(graphics);
  NEXUS_VideoDecoder_DestroyStripedSurface(decoder, striped_surface);
  NEXUS_Surface_Flush(target_surface);
  if (!waited && shown == PICTURE_SHOWN_FILL) crop_to_fill(rect);
  log_capture(&picture, rect, destripe, waited);
  return waited ? 4 : 0;
}

static int capture_sources(int screen_width, int screen_height, struct screen_rect *rect) {
  clear_target(screen_height);
  int captured = 0;
  for (int i = 0; i < source_count; i++) {
    captured += !capture_source(&sources[i], screen_width, screen_height);
  }
  NEXUS_Surface_Flush(target_surface);
  *rect = (struct screen_rect){0, 0, screen_width, screen_height};
  return captured ? 0 : 3;
}

static int capture_source(const struct video_capture_source *source, int screen_width,
  int screen_height) {
  void *graphics = maker_handle(MAKER_GRAPHICS);
  void *striped_surface = decoder_started(source->decoder)
    ? NEXUS_VideoDecoder_CreateStripedSurface(source->decoder)
    : NULL;
  if (!striped_surface) {
    printf("FREETVBOXD VIDEO CAPTURE SOURCE=%p NONE\n", source->decoder);
    fflush(stdout);
    return 1;
  }
  const struct screen_rect shown = {source->x, source->y, source->width, source->height};
  const struct screen_rect rect = display_rect_on_screen(shown, screen_width, screen_height);
  const struct screen_rect picture = striped_size(striped_surface);
  const int destripe = destripe_into_target(graphics, striped_surface, &rect);
  const int waited = destripe ? destripe : wait_for_blits(graphics);
  NEXUS_VideoDecoder_DestroyStripedSurface(source->decoder, striped_surface);
  log_capture(&picture, &rect, destripe, waited);
  return waited ? 4 : 0;
}

static void clear_target(int height) {
  memset(target_pixels, 0, (size_t)target_pitch * (size_t)height);
  NEXUS_Surface_Flush(target_surface);
}

static struct screen_rect shaped_rect(struct screen_rect window, enum picture_shown shown) {
  if (shown != PICTURE_SHOWN_BARS) return window;
  const struct pip_rect slot = {window.x, window.y, window.width, window.height};
  const struct pip_rect bars = picture_bars_rect(slot);
  return (struct screen_rect){bars.x, bars.y, bars.width, bars.height};
}

static void crop_to_fill(const struct screen_rect *rect) {
  uint8_t *first = target_pixels + (size_t)rect->y * target_pitch + (size_t)rect->x * 4;
  const size_t row_bytes = (size_t)rect->width * 4;
  for (int i = 0; i < rect->height / 2; i++) {
    const int bottom = rect->height - 1 - i;
    memmove(first + (size_t)i * target_pitch,
      first + (size_t)picture_fill_source_row(i, rect->height) * target_pitch, row_bytes);
    memmove(first + (size_t)bottom * target_pitch,
      first + (size_t)picture_fill_source_row(bottom, rect->height) * target_pitch, row_bytes);
  }
}

static int ensure_target(void *template_surface, int width, int height) {
  if (target_surface) return 0;
  const int rc = create_target(template_surface, width, height);
  if (rc) printf("FREETVBOXD VIDEO CAPTURE TARGET RC=%d\n", rc);
  return rc;
}

static int create_target(void *template_surface, int width, int height) {
  _Alignas(8) uint8_t template_settings[OPAQUE_SETTINGS_BYTES] = {0};
  _Alignas(8) uint8_t settings[OPAQUE_SETTINGS_BYTES] = {0};
  NEXUS_Surface_GetCreateSettings(template_surface, template_settings);
  NEXUS_Surface_GetDefaultCreateSettings(settings);
  put_word(settings, SURFACE_PIXEL_FORMAT, read_word(template_settings, SURFACE_PIXEL_FORMAT));
  put_u16(settings, SURFACE_WIDTH, (unsigned)width);
  put_u16(settings, SURFACE_HEIGHT, (unsigned)height);
  put_handle(settings, SURFACE_HEAP, NEXUS_Platform_GetFramebufferHeap(0));
  void *surface = NEXUS_Surface_Create(settings);
  if (!surface) return 1;
  _Alignas(8) uint8_t memory[OPAQUE_SETTINGS_BYTES] = {0};
  const int mapped = !NEXUS_Surface_GetMemory(surface, memory);
  uint8_t *pixels = (uint8_t *)(uintptr_t)read_word(memory, SURFACE_MEMORY_BUFFER);
  const unsigned pitch = read_word(memory, SURFACE_MEMORY_PITCH);
  if (!mapped || !pixels || pitch < (unsigned)width * 4) {
    NEXUS_Surface_Destroy(surface);
    return 2;
  }
  target_surface = surface;
  target_pixels = pixels;
  target_pitch = pitch;
  printf("FREETVBOXD VIDEO CAPTURE TARGET FORMAT=%u PITCH=%u\n",
    read_word(settings, SURFACE_PIXEL_FORMAT), target_pitch);
  return 0;
}

static struct screen_rect window_rect_on_screen(int screen_width, int screen_height) {
  _Alignas(8) uint8_t settings[OPAQUE_SETTINGS_BYTES] = {0};
  NEXUS_VideoWindow_GetSettings(maker_handle(MAKER_WINDOW), settings);
  const struct screen_rect window = {
    read_s16(settings, WINDOW_POSITION),
    read_s16(settings, WINDOW_POSITION + 2),
    (int)read_u16(settings, WINDOW_POSITION + 4),
    (int)read_u16(settings, WINDOW_POSITION + 6),
  };
  const struct screen_rect full = {0, 0, screen_width, screen_height};
  if (window.width <= 0 || window.height <= 0) return full;
  return display_rect_on_screen(window, screen_width, screen_height);
}

static struct screen_rect display_rect_on_screen(struct screen_rect window, int screen_width,
  int screen_height) {
  const struct screen_rect display = display_size(screen_width, screen_height);
  const struct screen_rect scaled = {
    window.x * screen_width / display.width,
    window.y * screen_height / display.height,
    window.width * screen_width / display.width,
    window.height * screen_height / display.height,
  };
  return clamp_rect(scaled, screen_width, screen_height);
}

static struct screen_rect display_size(int screen_width, int screen_height) {
  _Alignas(8) uint8_t settings[OPAQUE_SETTINGS_BYTES] = {0};
  _Alignas(8) uint8_t info[OPAQUE_SETTINGS_BYTES] = {0};
  void *display = maker_handle(MAKER_DISPLAY);
  const struct screen_rect screen = {0, 0, screen_width, screen_height};
  if (!display) return screen;
  NEXUS_Display_GetSettings(display, settings);
  NEXUS_VideoFormat_GetInfo(read_word(settings, DISPLAY_FORMAT), info);
  const struct screen_rect size = {
    0, 0, (int)read_word(info, FORMAT_WIDTH), (int)read_word(info, FORMAT_HEIGHT),
  };
  return size.width > 0 && size.height > 0 ? size : screen;
}

static struct screen_rect clamp_rect(struct screen_rect rect, int screen_width, int screen_height) {
  if (rect.x < 0) rect.width += rect.x;
  if (rect.y < 0) rect.height += rect.y;
  if (rect.x < 0) rect.x = 0;
  if (rect.y < 0) rect.y = 0;
  if (rect.x + rect.width > screen_width) rect.width = screen_width - rect.x;
  if (rect.y + rect.height > screen_height) rect.height = screen_height - rect.y;
  if (rect.width > 0 && rect.height > 0) return rect;
  const struct screen_rect full = {0, 0, screen_width, screen_height};
  return full;
}

static int decoder_started(void *decoder) {
  _Alignas(8) uint8_t status[OPAQUE_SETTINGS_BYTES] = {0};
  if (NEXUS_VideoDecoder_GetStatus(decoder, status)) return 0;
  return status[DECODER_STARTED] != 0;
}

static struct screen_rect striped_size(void *striped_surface) {
  _Alignas(8) uint8_t settings[OPAQUE_SETTINGS_BYTES] = {0};
  NEXUS_StripedSurface_GetCreateSettings(striped_surface, settings);
  const struct screen_rect size = {
    0, 0, (int)read_word(settings, STRIPED_WIDTH), (int)read_word(settings, STRIPED_HEIGHT),
  };
  return size;
}

static int destripe_into_target(void *graphics, void *striped_surface,
  const struct screen_rect *rect) {
  _Alignas(8) uint8_t target_rect[NEXUS_RECT_BYTES] = {0};
  put_rect(target_rect, 0, rect);
  int rc = GRAPHICS2D_QUEUE_FULL;
  for (int attempt = 0; attempt < BLIT_ATTEMPTS && rc == GRAPHICS2D_QUEUE_FULL; attempt++) {
    if (attempt) usleep(BLIT_RETRY_US);
    rc = NEXUS_Graphics2D_DestripeToSurface(graphics, striped_surface, target_surface, target_rect);
  }
  return rc;
}

static int wait_for_blits(void *graphics) {
  int rc = NEXUS_Graphics2D_Checkpoint(graphics, NULL);
  for (int attempt = 0; attempt < BLIT_WAIT_ATTEMPTS && rc; attempt++) {
    usleep(BLIT_WAIT_US);
    rc = NEXUS_Graphics2D_Checkpoint(graphics, NULL);
  }
  return rc;
}

static void log_capture(const struct screen_rect *picture, const struct screen_rect *rect,
  int destripe, int waited) {
  printf("FREETVBOXD VIDEO CAPTURE PICTURE=%dx%d RECT=%d,%d,%dx%d DESTRIPE=%#x WAIT=%#x\n",
    picture->width, picture->height, rect->x, rect->y, rect->width, rect->height,
    (unsigned)destripe, (unsigned)waited);
  fflush(stdout);
}

static void put_handle(uint8_t *settings, int offset, void *handle) {
  put_word(settings, offset, (word)(uintptr_t)handle);
}

static void put_u16(uint8_t *settings, int offset, unsigned value) {
  const uint16_t narrow = (uint16_t)value;
  memcpy(settings + offset, &narrow, sizeof narrow);
}

static void put_word(uint8_t *settings, int offset, word value) {
  memcpy(settings + offset, &value, sizeof value);
}

static void put_rect(uint8_t *settings, int offset, const struct screen_rect *rect) {
  put_u16(settings, offset, (unsigned)rect->x);
  put_u16(settings, offset + 2, (unsigned)rect->y);
  put_u16(settings, offset + 4, (unsigned)rect->width);
  put_u16(settings, offset + 6, (unsigned)rect->height);
}

static word read_word(const uint8_t *settings, int offset) {
  word value;
  memcpy(&value, settings + offset, sizeof value);
  return value;
}

static int read_s16(const uint8_t *settings, int offset) {
  int16_t value;
  memcpy(&value, settings + offset, sizeof value);
  return value;
}

static unsigned read_u16(const uint8_t *settings, int offset) {
  uint16_t value;
  memcpy(&value, settings + offset, sizeof value);
  return value;
}
