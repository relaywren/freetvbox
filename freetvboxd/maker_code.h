#ifndef MAKER_CODE_H
#define MAKER_CODE_H

#include <stddef.h>
#include <stdint.h>

#define MAKER_ACCESS_LIMIT 160
#define MAKER_ANSWER_LIMIT 16
#define MAKER_STORE 0x10
#define MAKER_INDEXED 0x20

struct maker_image {
  int (*word)(const struct maker_image *image, uint32_t address, uint32_t *value);
  int (*function)(const struct maker_image *image, const char *name, uint32_t *start,
    uint32_t *size);
  uint32_t settop;
  uint32_t settop_size;
  const void *context;
};

struct maker_access {
  uint32_t offset;
  uint8_t kind;
};

struct maker_reading {
  int count;
  uint32_t copied_bytes;
  int answer_count;
  uint32_t answers[MAKER_ANSWER_LIMIT];
  struct maker_access accesses[MAKER_ACCESS_LIMIT];
};

int maker_code_read(const struct maker_image *image, const char *name,
  struct maker_reading *reading);

#endif
