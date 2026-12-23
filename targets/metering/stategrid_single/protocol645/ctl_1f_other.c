#include "targets/metering/stategrid_single/protocol645/ctl_other.h"

#include <stdbool.h>
#include <stdint.h>

#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl645/nd645_types.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/protocol645/645id_table.h"

#define STATIC_BASE ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16))

signed char Comm_Other(void *instance, uint8_t *p_rx, uint8_t *p_tx, uint8_t *len)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t err = 0, rx_len;
    if (!nd_mb_valid(instance)) {
        *p_tx = RS_ERR_OTHERS;
        return 1;
    }
    (void)Check_para_Pro(instance);
    rx_len = *(p_rx - 1);
    switch (rx_len) {
    case 0x03:
        if (nd_mbase_CoverOpenS_status(m) != EVENT_SET && *(p_rx + 1) == 0x55
            && nd_mbase_key_state(m) == false) return RS_ERR_PASS;
        if (*(p_rx + 1) == 0x55) nd_mbase_factor_mode(m) = true;
        else if (*(p_rx + 1) == 0xAA) nd_mbase_factor_mode(m) = false;
        else err = RS_ERR_OTHERS;
        if (err == 0) {
            nd_set_offset_port(port, STATIC_BASE + nd_mb_offset_factor_mode(),
                               &nd_mbase_factor_mode(m), 1);
        }
        break;
    case 0x04:
        if (para_init(instance) < 0 || meter_clr(instance) == 0)
            err = RS_ERR_OTHERS;
        break;
    default:
        err = RS_ERR_OTHERS;
        break;
    }
    if (err == 0) {
        *len = 0;
        return 0;
    }
    *p_tx = err;
    *len = 1;
    return 1;
}
