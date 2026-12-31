#include "targets/metering/stategrid_single/app/tariff_lookup.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/core/ports/resource_access.h"


static int eeprom_read(void *ctx, uint16_t id, uint8_t *buffer, size_t length)
{
    void *port = ctx;

    return sg_param_read(port, id, buffer,
                             (uint16_t)length) < 0
               ? -1
               : 0;
}

static int eeprom_write(void *ctx, uint16_t id, const uint8_t *buffer, size_t length)
{
    void *port = ctx;

    return sg_param_write(port, id, buffer,
                             (uint16_t)length) < 0
               ? -1
               : 0;
}

int tariff_lookup_reload(void *instance)
{
    stategrid_board_state_t *board = stategrid_board_root();
    (void)instance;
    nd_parameter_store_t store = {
        instance, eeprom_read, eeprom_write};

    return tariff_lookup_load(&board->app.tariff_table,
                              &board->app.tariff_last_period, &store);
}
