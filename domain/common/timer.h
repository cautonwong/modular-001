#ifndef ND_COMMON_TIMER_H
#define ND_COMMON_TIMER_H

#include <stdint.h>

#define ND_TIMER_MULTIFUNCTION_PORT 6

/* Consumer-owned timer capability, cardinality 1: the board timer is the only
 * implementation, so it is linked directly. */
void nd_timer_start_one(void *ctx, uint8_t timer_id, uint32_t count);

#endif
