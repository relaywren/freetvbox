#ifndef STRUCT_SIZE_H
#define STRUCT_SIZE_H

#include <stddef.h>

#define STRUCT_SIZE_ROOM 4096

typedef void (*struct_fill_fn)(void *context, void *bytes);

size_t struct_size_written(struct_fill_fn fill, void *context);

#endif
