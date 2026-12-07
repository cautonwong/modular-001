#ifndef ND_DOMAIN_COMMON_SECURE_WIPE_H
#define ND_DOMAIN_COMMON_SECURE_WIPE_H

#include <stddef.h>

/* Zero len bytes at ptr through a volatile pointer so the stores cannot be
 * elided as dead, then emit a compiler barrier. NULL and zero length are
 * no-ops. */
void nd_secure_wipe(void *ptr, size_t len);

#endif
