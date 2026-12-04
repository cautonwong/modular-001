#ifndef ND_TARGET_TIME_LINK_INSTANCE_H
#define ND_TARGET_TIME_LINK_INSTANCE_H

#include "infra/soc/v85xxp/v8500/time_link.h"

/* One timer table per product instance, owned by the board and passed to the
 * SysTick registration and every caller. */
extern struct ndv_time_link ndv_time_link_instance;

#endif
