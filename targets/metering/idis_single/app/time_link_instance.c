#include "targets/metering/idis_single/board/time_link_instance.h"

#include "targets/metering/idis_single/board/board_state.h"

/* The hardware timer table is board state, not a writable global. */
struct ndv_time_link *nd_idis_board_time_link(nd_idis_board_state_t *state)
{
    return state != NULL ? &state->time_link : NULL;
}
