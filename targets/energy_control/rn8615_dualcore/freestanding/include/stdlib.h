#ifndef ND_RN8615_FREESTANDING_STDLIB_H
#define ND_RN8615_FREESTANDING_STDLIB_H

/* The pinned bare-metal RISC-V toolchain ships no C library. The kernel and
 * the two images are freestanding, so this header only provides the null
 * pointer constant and size type the sources expect. */

#include <stddef.h>

#endif
