#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "645id_table.h"
#include <stddef.h>
#include <stdbool.h>
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

int read_00( void *instance, unsigned long ID , uint8_t *p_rx, uint8_t* p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t IDL0 = (uint8_t)(ID & 0xFF);
    uint8_t IDL1 = (uint8_t)((ID >> 8) & 0xFF);
    uint16_t IDH = (uint16_t)(ID >> 16);
    uint8_t data[100] = {0};
    uint8_t fv = 0;
    uint32_t oad698;

    switch (IDH) {
    case 0x0000: oad698 = 0x00000200; break;
    case 0x0001: oad698 = 0x00100200; break;
    case 0x0002: oad698 = 0x00200200; break;
    case 0x000B:
    case 0x000C: oad698 = 0x20310200; break;
    default: return -1;
    }
    if (IDL1 == 0xFF) {
        oad698 &= 0xFFFFFF00u;
    } else if (IDH == 0x0000 || IDH == 0x0001 || IDH == 0x0002) {
        uint32_t s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + SeasonDay_Para + 3);
        nd_get_index_port(port, s_index, &fv, 1);
        if (IDL1 > fv) return -1;
        oad698 |= (uint32_t)(IDL1 + 1);
    }
    if (IDL0 != 0) return 0;
    nd_sg698_read_oad(instance, oad698, data, 9);
    uint8_t count = (IDL1 == 0xFF) ? data[1] : 1;
    for (uint8_t i = 0; i < count; i++) {
        uint32_t temp;
        uint8_t *src = (IDL1 == 0xFF) ? data + 2 + 5 * i + 1 : data + 1;
        mem_swap_cpy((uint8_t *)&temp, src, 4);
        if (IDH == 0x0000 || IDH == 0x0003 || IDH == 0x0004) {
            HEX_BCD_Signed((int32_t)temp, p_tx + i * 4, 4);
        } else {
            HEX_BCD(p_tx + i * 4, temp);
        }
    }
    return (int)(count * 4);
}
