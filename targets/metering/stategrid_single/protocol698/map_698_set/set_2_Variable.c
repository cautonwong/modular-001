#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "port.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/core/utils/utils.h"

int SET_2_Variable(void *instance, uint32_t id, uint8_t* buf, void *ctx)
{    
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t oad;
    uint8_t attribute;
    uint8_t* p = buf;
    uint32_t s_index = 0;

    
    if(!nd_mb_valid(instance))
    {
        return -1;
    }

    oad = (unsigned short)((id & 0xFFFF0000) >> 16);
//    index = (unsigned char)(id & 0x000000FF);
    attribute = (unsigned char)((id & 0x00001F00) >> 8);
    
    switch (oad)
    {
        case 0x2015:// 跟随上报模式字
            if(attribute == 0x04)
            {
                if ((p[0] != TYPE_bit_string) || (p[1] != 32))
                {
                    return -DAR_TYPE_NOT_MATCH;
                }   
                p += 2;
                mem_swap_cpy((uint8_t*)&nd_mbase_report_2015mode(nd_mb_mbase(instance)), p,  4); 
                p += 4;

                s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                nd_mb_offset_report_2015mode());
                nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_report_2015mode(nd_mb_mbase(instance)), 4);

                report_2015mode_set_from_698(instance);

                stategrid_event_out_check(instance);
                return (p-buf);
            }
            else if(attribute == 0x05) //上报方式
            {
                return fr_set_event_report_flag_mode(instance, 0x20150200, p, 1);
            }
            break;
       
        default:
            break;
    }

    return -DAR_RW_REJECT;
}


