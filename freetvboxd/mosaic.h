#ifndef FREETVBOX_MOSAIC_H
#define FREETVBOX_MOSAIC_H

#include <stdint.h>
#include "picture_shape_rules.h"
#include "pip_rules.h"

struct mosaic_tile_spec {
  uint32_t band;
  uint16_t video_pid;
  uint16_t audio_pid;
  uint16_t pcr_pid;
  uint32_t video_codec;
  uint32_t audio_codec;
  struct pip_size size;
};

struct mosaic_place {
  struct pip_rect rect;
  int zorder;
};

int mosaic_display_size(int *width, int *height);
int mosaic_open(const struct mosaic_tile_spec specs[PIP_PICTURES],
  const struct mosaic_place places[PIP_PICTURES]);
int mosaic_restart_tile(int tile, const struct mosaic_tile_spec *spec);
int mosaic_move(const struct mosaic_place places[PIP_PICTURES]);
int mosaic_sound(int tile);
int mosaic_sound_lost(void);
void mosaic_silence(void);
void mosaic_tear_down(void);
int mosaic_restore_main_decoder(void);
void mosaic_maker_places(uint32_t places[2]);
int mosaic_main_decoder_status(void *status);
struct picture_facts mosaic_main_decoder_picture(void);
int mosaic_is_open(void);
struct pip_size mosaic_tile_size(int tile);
uint32_t mosaic_tile_pts(int tile);
enum picture_source mosaic_tile_source(int tile);
const char *mosaic_failed_at(void);

#endif
