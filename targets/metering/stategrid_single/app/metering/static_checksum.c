#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/core/utils/utils.h"

uint32_t do_checksum(uint8_t *buf, uint16_t len)
{
    uint16_t i, checksum = 0xA5A5;

    for (i = 0; i < len; i++)
    {
        checksum += *(buf+i);
    }
    return checksum;
}


uint32_t do_block_static_checksum(void *instance)
{
    uint8_t *buff;
    uint16_t len;
    struct mbase_control_block_t* mbase_cb;

    mbase_cb = ((stategrid_context_t *)instance)->mbase;

    buff = (uint8_t *)mbase_cb + nd_mbase_offset_static_section_start() + 1;

    len = (uint16_t)(nd_mbase_offset_static_chksum()
                     - nd_mbase_offset_static_section_start() - 1);

    return do_checksum(buff, len);
}
