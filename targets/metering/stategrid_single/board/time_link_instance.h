#ifndef ND_TARGET_TIME_LINK_INSTANCE_H
#define ND_TARGET_TIME_LINK_INSTANCE_H

#include "infra/soc/v85xxp/v8500/time_link.h"
#include "targets/metering/stategrid_single/board/board_state.h"

/* One timer table per product instance, owned by the board aggregate. The
 * root accessor keeps the call sites' lvalue spelling. */
struct ndv_time_link *ndv_time_link_root(void);
#define ndv_time_link_instance (*ndv_time_link_root())

#endif
