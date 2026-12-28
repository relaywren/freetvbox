#ifndef MAKER_LIBRARY_FILE_H
#define MAKER_LIBRARY_FILE_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "maker_code.h"

#define LIBRARY_PATH "vendor-harvest/home/hybroad/lib/libzebra.so"
#define SECTION_SYMBOLS 11
#define SECTION_RELOCATIONS 9
#define SECTION_NO_BITS 8
#define RELOCATION_GLOBAL_DATA 21
#define SYMBOL_BYTES 16
#define SECTION_BYTES 40

struct maker_library_file {
  uint8_t *file;
  uint8_t *memory;
  uint32_t memory_size;
  const uint8_t *symbols;
  uint32_t symbol_count;
  const char *names;
  struct maker_image image;
};

static uint32_t library_u32(const uint8_t *bytes) {
  uint32_t value;
  memcpy(&value, bytes, sizeof value);
  return value;
}

static uint16_t library_u16(const uint8_t *bytes) {
  uint16_t value;
  memcpy(&value, bytes, sizeof value);
  return value;
}

static const uint8_t *library_symbol(const struct maker_library_file *library, const char *name) {
  for (uint32_t i = 0; i < library->symbol_count; i++) {
    const uint8_t *symbol = library->symbols + i * SYMBOL_BYTES;
    if (library_u16(symbol + 14) && !strcmp(library->names + library_u32(symbol), name)) {
      return symbol;
    }
  }
  return NULL;
}

static int library_word(const struct maker_image *image, uint32_t address, uint32_t *value) {
  const struct maker_library_file *library = image->context;
  if (address & 3 || address > library->memory_size - 4) return -1;
  *value = library_u32(library->memory + address);
  return 0;
}

static int library_function(const struct maker_image *image, const char *name, uint32_t *start,
  uint32_t *size) {
  const uint8_t *symbol = library_symbol(image->context, name);
  if (!symbol) return -1;
  *start = library_u32(symbol + 4);
  *size = library_u32(symbol + 8);
  return 0;
}

static uint8_t *library_file(const char *path) {
  FILE *file = fopen(path, "rb");
  if (!file) return NULL;
  fseek(file, 0, SEEK_END);
  const long size = ftell(file);
  rewind(file);
  uint8_t *bytes = malloc((size_t)size);
  if (bytes && fread(bytes, 1, (size_t)size, file) != (size_t)size) {
    free(bytes);
    bytes = NULL;
  }
  fclose(file);
  return bytes;
}

static int library_open(struct maker_library_file *library, const char *path) {
  memset(library, 0, sizeof *library);
  uint8_t *file = library_file(path);
  if (!file) return -1;
  library->file = file;
  const uint8_t *sections = file + library_u32(file + 32);
  const int count = library_u16(file + 48);
  for (int i = 0; i < count; i++) {
    const uint8_t *section = sections + i * SECTION_BYTES;
    const uint32_t end = library_u32(section + 12) + library_u32(section + 20);
    if (library_u32(section + 12) && end > library->memory_size) library->memory_size = end;
  }
  library->memory = calloc(1, library->memory_size);
  for (int i = 0; i < count; i++) {
    const uint8_t *section = sections + i * SECTION_BYTES;
    const uint32_t type = library_u32(section + 4);
    const uint32_t address = library_u32(section + 12);
    if (type == SECTION_SYMBOLS) {
      const uint8_t *strings = sections + library_u32(section + 24) * SECTION_BYTES;
      library->symbols = file + library_u32(section + 16);
      library->symbol_count = library_u32(section + 20) / SYMBOL_BYTES;
      library->names = (const char *)file + library_u32(strings + 16);
    }
    if (!address || type == SECTION_NO_BITS) continue;
    memcpy(library->memory + address, file + library_u32(section + 16), library_u32(section + 20));
  }
  for (int i = 0; i < count; i++) {
    const uint8_t *section = sections + i * SECTION_BYTES;
    if (library_u32(section + 4) != SECTION_RELOCATIONS) continue;
    const uint8_t *entries = file + library_u32(section + 16);
    for (uint32_t at = 0; at < library_u32(section + 20); at += 8) {
      const uint32_t info = library_u32(entries + at + 4);
      if ((info & 0xff) != RELOCATION_GLOBAL_DATA) continue;
      memcpy(library->memory + library_u32(entries + at),
        library->symbols + (info >> 8) * SYMBOL_BYTES + 4, 4);
    }
  }
  const uint8_t *settop = library_symbol(library, "gSettopParams");
  library->image = (struct maker_image){library_word, library_function,
    settop ? library_u32(settop + 4) : 0, settop ? library_u32(settop + 8) : 0, library};
  return settop ? 0 : -1;
}

#endif
