#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include "struct_size.h"

#define FIRST_FILL 0x5a
#define SECOND_FILL 0xa5

static pthread_mutex_t room_lock = PTHREAD_MUTEX_INITIALIZER;
static _Alignas(16) uint8_t first[STRUCT_SIZE_ROOM];
static _Alignas(16) uint8_t second[STRUCT_SIZE_ROOM];

size_t struct_size_written(struct_fill_fn fill, void *context) {
  pthread_mutex_lock(&room_lock);
  memset(first, FIRST_FILL, sizeof first);
  memset(second, SECOND_FILL, sizeof second);
  fill(context, first);
  fill(context, second);
  size_t size = sizeof first;
  while (size && first[size - 1] == FIRST_FILL && second[size - 1] == SECOND_FILL) size--;
  pthread_mutex_unlock(&room_lock);
  return size;
}
