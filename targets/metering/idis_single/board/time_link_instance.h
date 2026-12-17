#ifndef ND_TARGET_TIME_LINK_INSTANCE_H
#define ND_TARGET_TIME_LINK_INSTANCE_H

#include "infra/soc/v85xxp/v8500/time_link.h"

struct nd_idis_board_state;

/* One timer table per product instance, owned by the board state. */
struct ndv_time_link *nd_idis_board_time_link(struct nd_idis_board_state *state);

#endif
