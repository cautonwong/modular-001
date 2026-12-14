#ifndef ND_RNC406_FREESTANDING_STDLIB_H
#define ND_RNC406_FREESTANDING_STDLIB_H

#include <stddef.h>

/* Declaration-only freestanding shim. The RNC406 images never allocate from
 * a heap (static allocation only); this header exists because the upstream
 * kernels include <stdlib.h> unconditionally. */
void *malloc(size_t bytes);
void free(void *pointer);
void *calloc(size_t count, size_t bytes);
void *realloc(void *pointer, size_t bytes);
void abort(void);

#endif
