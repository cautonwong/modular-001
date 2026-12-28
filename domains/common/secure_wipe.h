#ifndef ND_DOMAIN_COMMON_SECURE_WIPE_H
#define ND_DOMAIN_COMMON_SECURE_WIPE_H

#include <stddef.h>

/* Zero len bytes at ptr through a volatile pointer so the stores cannot be
 * elided as dead, then emit a compiler barrier. NULL and zero length are
 * no-ops. */
void nd_secure_wipe(void *ptr, size_t len);

/* Constant-time equality for fixed-length secrets. Returns 1 when len bytes
 * match, 0 otherwise; a zero length matches and NULL never matches a non-zero
 * length. The loop has no data-dependent early exit. */
int nd_consttime_eq(const void *a, const void *b, size_t len);

#endif
