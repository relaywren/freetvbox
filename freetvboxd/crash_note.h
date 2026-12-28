#ifndef CRASH_NOTE_H
#define CRASH_NOTE_H

#include <stddef.h>
#include <stdint.h>

#define CRASH_NOTE_TEXT 256

struct crash_place {
  uintptr_t at;
  uintptr_t from;
};

void crash_note_start(void);
void crash_note_text(int signal, const struct crash_place *place, char *out, size_t size);

#endif
