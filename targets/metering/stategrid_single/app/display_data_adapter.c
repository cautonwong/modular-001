#include "targets/metering/stategrid_single/app/display/display_data_port.h"

#include <string.h>

#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

/* Every OAD the display needs is built here, at the protocol boundary. */
static uint32_t display_energy_oad(nd_display_energy_dir_t direction,
                                   uint8_t tariff)
{
    switch (direction) {
    case ND_DISPLAY_ENERGY_FORWARD:
        return 0x00100400u + tariff;
    case ND_DISPLAY_ENERGY_REVERSE:
        return 0x00200400u + tariff;
    case ND_DISPLAY_ENERGY_COMBINED:
    default:
        return 0x00000400u + tariff;
    }
}

static int display_energy(void *ctx, nd_display_energy_dir_t direction,
                          uint8_t tariff, uint8_t *out)
{
    return nd_sg698_read_oad(ctx, display_energy_oad(direction, tariff),
                             out, 32);
}

static int display_settlement(void *ctx, nd_display_energy_dir_t direction,
                              uint8_t tariff, uint8_t months_ago,
                              uint8_t *out, uint16_t capacity)
{
    return stategrid_dl698_read_record_data(
        ctx, out, 0x50050200u, display_energy_oad(direction, tariff),
        months_ago, capacity);
}

static int display_identity(void *ctx, nd_display_identity_t item,
                            uint8_t *out)
{
    uint32_t oad;

    switch (item) {
    case ND_DISPLAY_ID_METER_ADDRESS:
        oad = 0x40010200u;
        break;
    case ND_DISPLAY_ID_METER_NUMBER:
        oad = 0x40020200u;
        break;
    case ND_DISPLAY_ID_CUSTOMER_NUMBER:
        oad = 0x40030200u;
        break;
    case ND_DISPLAY_ID_METER_CONSTANT:
        oad = 0x41090200u;
        break;
    default:
        return -1;
    }

    return nd_sg698_read_oad(ctx, oad, out, 64);
}

static const nd_display_data_port_t display_data_table = {
    .energy = display_energy,
    .settlement = display_settlement,
    .identity = display_identity,
};

const nd_display_data_port_t *nd_display_data_port(void)
{
    return &display_data_table;
}
