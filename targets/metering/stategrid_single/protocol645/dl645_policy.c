#include "targets/metering/stategrid_single/protocol645/dl645_policy.h"

#include "targets/metering/stategrid_single/app/channels.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"

/* DIs the infrared channel may read without an infrared authentication. */
static const uint32_t dl645_ir_readable_id[] = {
    0x04000401,
    0x04000402,
    0x04800004,
    0x0400010C,
    0x04000101,
    0x04000102, /* time */
    0x00900200, /* remaining balance */
};

uint8_t nd645_ir_chl_check(void *instance, uint32_t id, uint8_t chl)
{
    uint8_t i;

    if (chl != (uint8_t)chl_ir_698) {
        return 1;
    }
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (((nd_mbase_metertype(m) & F_Password_En) == 0u)
        && (nd_mbase_infrared_auth_timeout(m) == 0u)
        && (nd_mbase_factor_mode(m) == false)) {
        if (0x00000000u == (id & 0xFF0000FFu)) {
            return 1;
        }
        if (id != 0xFFFFFFFFu) {
            uint8_t count = (uint8_t)(sizeof(dl645_ir_readable_id)
                                      / sizeof(dl645_ir_readable_id[0]));

            for (i = 0; i < count; i++) {
                if (id == dl645_ir_readable_id[i]) {
                    return 1;
                }
            }
        }
        return 0;
    }
    return 1;
}

uint8_t nd645_cmp_password(void *instance, const uint8_t entered[4])
{
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if (nd_mbase_factor_mode(m) == true) {
        return 0;
    }
    uint8_t level = entered[0];
    if (level != 0x02u && level != 0x04u) {
        return 1;
    }
    uint8_t *cnt = level == 0x02u
        ? &nd_mbase_Pass02Err_Cnt(ctx->mbase)
        : &nd_mbase_Pass04Err_Cnt(ctx->mbase);
    if (*cnt >= 3u) {
        return 1;
    }
    void *port = stategrid_resource_port(ctx);
    uint8_t stored[4] = { 0, 0, 0, 0 }, all_ff = 0xFFu;
    uint8_t ok = 0;
    if (port != NULL) {
        uint32_t index = ((uint32_t)RES_DEV_EEPROM << 24)
            + ((uint32_t)mbase_block_parameter << 16)
            + (level == 0x02u ? Meter_02Password : Meter_04Password);
        if (nd_get_index_port(port, index, stored, 4) > 0) {
            for (uint8_t i = 1; i < 4; i++) all_ff &= stored[i];
            ok = (all_ff != 0xFFu);
            for (uint8_t i = 1; i < 4 && ok; i++)
                if (entered[i] != stored[i]) ok = 0;
        }
    }
    if (!ok) {
        (*cnt)++;
        return 1;
    }
    *cnt = 0;
    return 0;
}
