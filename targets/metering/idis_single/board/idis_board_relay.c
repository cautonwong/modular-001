#include <stdbool.h>
#include <stdint.h>

#include "infra/soc/v85xxp/v8500/nd_v8500_relay.h"
#include "targets/metering/idis_single/board/board_state.h"
#include "targets/metering/idis_single/board/relay_config.h"

uint8_t Magnetic_hold_relay_Init(struct nd_idis_board_state *state)
{
    return state != NULL ? nd_v8500_relay_init(&state->time_link) : false;
}

uint8_t Magnetic_hold_relay_connect(struct nd_idis_board_state *state)
{
    return nd_v8500_relay_connect(&state->time_link);
}

uint8_t Magnetic_hold_relay_disconnect(struct nd_idis_board_state *state)
{
    return nd_v8500_relay_disconnect(&state->time_link);
}
