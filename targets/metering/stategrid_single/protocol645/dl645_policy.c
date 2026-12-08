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

static uint32_t password_index(void *instance, uint8_t level)
{
    uint32_t index = ((uint32_t)RES_DEV_EEPROM << 24)
                     + ((uint32_t)mbase_block_parameter << 16);

    (void)instance;
    if (level == 0x02u) {
        index += Meter_02Password;
    } else if (level == 0x04u) {
        index += Meter_04Password;
    }
    return index;
}

static uint8_t password_matches(const uint8_t entered[4],
                                const uint8_t stored[4])
{
    uint8_t i;

    for (i = 1; i < 4; i++) {
        if (entered[i] != stored[i]) {
            return 1;
        }
    }
    return 0;
}

static uint8_t password_check(void *instance, const uint8_t entered[4])
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t stored[4] = { 0, 0, 0, 0 };

    if (port == NULL) {
        return 1;
    }
    nd_get_index_port(port, password_index(instance, entered[0]), stored, 4);
    return password_matches(entered, stored);
}

uint8_t nd645_ir_chl_check(void *instance, uint32_t id, uint8_t chl)
{
    uint8_t i;

    if (chl != (uint8_t)chl_ir_698) {
        return 1;
    }
    if (((nd_mbase_metertype(nd_mb_mbase(instance)) & F_Password_En) == 0u)
        && (nd_mbase_infrared_auth_timeout(nd_mb_mbase(instance)) == 0u)
        && (nd_mbase_factor_mode(nd_mb_mbase(instance)) == false)) {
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

    if (nd_mbase_factor_mode(nd_mb_mbase(instance)) == true) {
        return 0;
    }
    if ((entered[0] == 0x02u) && (nd_mbase_Pass02Err_Cnt(ctx->mbase) < 3u)) {
        if (password_check(instance, entered) == 1u) {
            nd_mbase_Pass02Err_Cnt(ctx->mbase)++;
            return 1;
        }
        nd_mbase_Pass02Err_Cnt(ctx->mbase) = 0;
        return 0;
    }
    if ((entered[0] == 0x04u) && (nd_mbase_Pass04Err_Cnt(ctx->mbase) < 3u)) {
        if (password_check(instance, entered) == 1u) {
            nd_mbase_Pass04Err_Cnt(ctx->mbase)++;
            return 1;
        }
        nd_mbase_Pass04Err_Cnt(ctx->mbase) = 0;
        return 0;
    }
    return 1;
}
