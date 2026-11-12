#include "infra/security/esam/esam_status.h"
#include "targets/stategrid_meter/meter_record.h"
#include "nidavellir.h"
#include "kernel/legacy_control_block.h"
#include "infra/kernel/resource_blocks.h"
#include <stddef.h>

static struct mbase_control_block_t *mb(struct instance_t *instance)
{
    return (struct mbase_control_block_t *)get_pipeline_ctx(instance,
                                                             pid_meter_base);
}

void nd_esam_status_chip_abnormal_set(struct instance_t *instance,
                                      uint8_t abnormal)
{
    struct mbase_control_block_t *block = mb(instance);

    if (block != NULL)
    {
        block->esam_chip_abnormal = abnormal;
    }
}

void nd_esam_status_key_state_set(struct instance_t *instance, uint8_t state)
{
    struct mbase_control_block_t *block = mb(instance);

    if (block != NULL)
    {
        block->key_state = state;
    }
}

void nd_esam_status_auth_on_set(struct instance_t *instance, uint8_t on)
{
    struct mbase_control_block_t *block = mb(instance);

    if (block != NULL)
    {
        block->AuthOn = on;
    }
}

int nd_esam_status_meter_no_update(struct instance_t *instance,
                                   const uint8_t *meter_no)
{
    struct mbase_control_block_t *block = mb(instance);
    uint32_t addr;
    int i;

    if (block == NULL || meter_no == NULL)
    {
        return 0;
    }
    for (i = 0; i < 6; i++)
    {
        if (block->meterNo[i] != meter_no[i])
        {
            break;
        }
    }
    if (i == 6)
    {
        return 0;
    }
    for (i = 0; i < 6; i++)
    {
        block->meterNo[i] = meter_no[i];
    }
    addr = ((uint32_t)(RES_DEV_EEPROM << 24)
            + ((uint32_t)mbase_block_static_eprom << 16)
            + nd_mbase_offset_meterNo());
    nd_set_offset(instance, addr, block->meterNo, 6);
    return 1;
}

int nd_esam_status_auth_pending(struct instance_t *instance)
{
    struct mbase_control_block_t *block = mb(instance);

    return block != NULL
           && (block->term_auth_timeout != 0
               || block->infrared_auth_timeout != 0
               || block->auth_timeout_645 != 0);
}
