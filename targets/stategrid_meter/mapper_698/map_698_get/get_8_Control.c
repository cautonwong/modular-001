#include "targets/stategrid_meter/persistence/meter_record.h"
#include "components/protocol/dl698/nd698_types.h"
#include "targets/stategrid_meter/persistence/meter_base_view.h"
#include "port.h"
#include "targets/stategrid_meter/app/meter_flags.h"
#include "targets/stategrid_meter/app/resource_blocks.h"
#include "targets/stategrid_meter/app/stategrid_context.h"
#include "components/core/types/utils.h"

#define		F_RemoteRelayOn  	    0x01	//保电

int GET_8_Control(void *instance, uint32_t id, uint8_t* buf, void *ctx)
{    
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t oad;
    uint8_t index,attribute;
    uint8_t* p=buf;
    uint32_t addr = 0;
    
    if(!nd_mb_valid(instance))
    {
        return -DAR_OTHERS_ERROR;
    }
    
    oad = (unsigned short)((id & 0xFFFF0000) >> 16);
    index = (unsigned char)(id & 0x000000FF);
    attribute = (unsigned char)((id & 0x00001F00) >> 8);
    
    switch (oad)
    {
        case 0x8000://遥控
            switch(attribute)
            {
                case 1:
                {
                    p += stategrid_698_logic_name(p, oad);
                    return (p-buf);
                }
                break;
                case 0x02://配置参数
                    switch(index)
                    {
                        case 0x00:
                            *p++ = TYPE_structure;
                            *p++ = 2;
                            *p++ = TYPE_double_long_unsigned;
                            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + ImaxProtectValue);
                            nd_get_index_port(port, addr, p, 4); 
                            p = p + 4;
                            *p++ = TYPE_long_unsigned;
                            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + ImaxProtectTime);
                            nd_get_index_port(port, addr, p, 2); 
                            p = p + 2;
                            return (p-buf);
                            break;
                        case 0x01:
                            *p++ = TYPE_double_long_unsigned;
                            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + ImaxProtectValue);
                            nd_get_index_port(port, addr, p, 4); 
                            p = p + 4;
                            return (p-buf);
                        case 0x02:
                            *p++ = TYPE_long_unsigned;
                            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + ImaxProtectTime);
                            nd_get_index_port(port, addr, p, 2); 
                            p = p + 2;
                            return (p-buf);
                        default:
                            break;
                    }
                case 0x04://告警状态
                    *p++ = TYPE_bit_string;
                    *p++ = 8;
                    if((nd_mb_sta(instance) & F_RemoteAlarm) == F_RemoteAlarm)
                        *p++ = 0x80;
                    else
                        *p++ = 0;
                    return (p-buf);
                case 0x05://命令状态
                    *p++ = TYPE_bit_string;
                    *p++ = 8;
                    if((nd_mb_sta(instance) & REMOTE_CMD_REALAY_OFF_STA) != 0)
                        *p++ = 0x80;
                    else
                        *p++ = 0;
                    return (p-buf);
                default:
                    return -DAR_OBJECT_NOT_EXIST;
                    break;
            }
        case 0x8001://保电
            if(attribute == 1)
            {
                p += stategrid_698_logic_name(p, oad);
                return (p-buf);
            }

            if((attribute != 0x02) || (index != 0x00))  return -DAR_OBJECT_NOT_EXIST;
            *p++ = TYPE_enum;
            if(nd_mb_sta(instance) & F_RemoteRelayOn)//保电
                *p++ = 1;
            else
                *p++ = 0;
            return (p-buf);
            break;
        default:
            break;
    }
    return -DAR_OBJECT_NOT_EXIST;
}
