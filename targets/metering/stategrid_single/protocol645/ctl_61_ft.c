#include "targets/metering/stategrid_single/protocol645/645id_table.h"

#include <stdint.h>

#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/protocol/dl645/nd645_types.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"

signed char ft_adj_set_meter(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                             uint8_t *len)
{
    uint8_t addr = *p_rx, buf[30] = { 0 };
    (void)len;
    if (!nd_mb_valid(instance)) {
        *p_tx = RS_ERR_OTHERS;
        return 1;
    }
    buf[4] = addr;
    switch (addr) {
    case 0x02: case 0x03: case 0x05: case 0x0A:
    case 0x0E: case 0x0F: case 0x17:
        mem_swap_cpy(buf, p_rx + 1, 2);
        break;
    case 0x07:
        buf[0] = p_rx[1];
        break;
    default:
        *p_tx = RS_ERR_OTHERS;
        return -1;
    }
    return rn8209c_set(instance, buf) == 1 ? 0 : 1;
}

signed char ft_adj_get_meter(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                             uint8_t *len)
{
    uint8_t buf[5] = { 0 };
    if (!nd_mb_valid(instance)) {
        *p_tx = RS_ERR_OTHERS;
        return 1;
    }
    uint8_t err = rn8209c_get(instance, p_rx, buf);
    if (err != 0) mem_swap_cpy(p_tx + 1, &buf[1], err);
    *len = 5;
    return err == 0 ? -1 : 0;
}
