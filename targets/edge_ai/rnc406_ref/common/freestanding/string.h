#ifndef ND_RNC406_FREESTANDING_STRING_H
#define ND_RNC406_FREESTANDING_STRING_H

#include <stddef.h>

/* The four functions the freestanding runtime implements in common/support.c;
 * the upstream kernels include <string.h> for their prototypes. */
void *memcpy(void *destination, const void *source, size_t count);
void *memmove(void *destination, const void *source, size_t count);
void *memset(void *destination, int value, size_t count);
int memcmp(const void *left, const void *right, size_t count);

#endif
