#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "resource_ids.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "cpu_surport.h"
#include "components/profiles/stategrid_single/include/display_applications.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/core/utils/utils.h"

int SET_F10103XX(void *instance, uint32_t id, uint8_t *buf, void *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t count, maxnum, offset, index, i;
    uint8_t tempbuf[SecurityMode_EXData_LEN + 1] = {0};
    uint8_t *p = buf, *Ptmp = tempbuf;
    uint32_t s_index;
    (void)ctx;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    index = (uint8_t)(id & 0x000000FFu);
    maxnum = (SecurityMode_EXData_LEN - 1) / 4;
    if (index > maxnum) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0) {
        count = p[1];
        if (p[0] != TYPE_array || count > maxnum) {
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
        *Ptmp++ = count;
        for (i = 0; i < count; i++) {
            if (p[0] != TYPE_structure || p[1] != 2 || p[2] != TYPE_OI || p[5] != TYPE_long_unsigned) {
                return -DAR_OTHERS_ERROR;
            }
            *Ptmp++ = p[4];
            *Ptmp++ = p[3];
            *Ptmp++ = p[7];
            *Ptmp++ = p[6];
            p += 8;
        }
        s_index = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16) + SecurityMode_EXData);
        nd_set_index_port(port, s_index, tempbuf, SecurityMode_EXData_LEN);
    } else {
        if (p[0] != TYPE_structure || p[1] != 2 || p[2] != TYPE_OI || p[5] != TYPE_long_unsigned) {
            return DAR_OTHERS_ERROR;
        }
        s_index = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16) + SecurityMode_EXData);
        nd_get_index_port(port, s_index, tempbuf, SecurityMode_EXData_LEN);
        offset = 1 + (index - 1) * 4;
        tempbuf[offset++] = p[4];
        tempbuf[offset++] = p[3];
        tempbuf[offset++] = p[7];
        tempbuf[offset++] = p[6];
        nd_set_index_port(port, s_index, tempbuf, SecurityMode_EXData_LEN);
    }
    return (p - buf);
}

int SET_f_Other(void *instance, uint32_t id, uint8_t *buf, void *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t oad = (uint16_t)(id >> 16);
    uint16_t displayid;
    uint8_t index = (uint8_t)(id & 0x000000FFu);
    uint8_t attribute = (uint8_t)((id & 0x00001F00u) >> 8);
    uint8_t i, num = 0, tempbuf[10] = {0}, Sequ = 0;
    uint8_t *p = buf;
    uint32_t displayoad1, displayoad2, s_index;
    uint16_t len = 0;
    (void)ctx;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    switch (oad) {
    case 0xF100:
        if (attribute == 0x0E) {
            p++;
            s_index = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16) + IrAuthenTime);
            nd_set_index_port(port, s_index, p, 4);
            return ((p + 4) - buf);
        }
        if ((attribute >= 2 && attribute <= 8) || (attribute >= 15 && attribute <= 21)) {
            return -DAR_RW_REJECT;
        }
        break;
    case 0xF101:
        if (attribute == 0x02) {
            if (nd_mbase_factor_mode(nd_mb_mbase(instance)) == false) {
                return -DAR_RW_REJECT;
            }
            p++;
            tempbuf[0] = *p++;
            s_index = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16) + SecurityMode_En);
            nd_set_index_port(port, s_index, &tempbuf[0], 1);
            return (p - buf);
        }
        if (attribute == 0x03) {
            return SET_F10103XX(instance, id, buf, ctx);
        }
        break;
    case 0xF201:
    case 0xF202:
    case 0xF205:
    case 0xF207:
    case 0xF209:
        return -DAR_RW_REJECT;
    case 0xF300:
    case 0xF301:
        switch (attribute) {
        case 0x02:
            if (index == 0) {
                num = *(p + 1);
                p += 2;
            } else {
                num = 1;
            }
            for (i = 0; i < num; i++) {
                p += 3;
                if (*p++ == 0) {
                    len = 4;
                } else {
                    len = 8;
                }
                mem_swap_cpy((uint8_t *)&displayoad1, p, 4);
                p += 4;
                if (len == 8) {
                    p++;
                    mem_swap_cpy((uint8_t *)&displayoad2, p, 4);
                    p += 4;
                }
                p++;
                Sequ = *p++;
                displayid = display_oad_to_id((uint8_t *)&displayoad1, (uint8_t *)&displayoad2, Sequ, len);
                if (displayid == 0) {
                    return -DAR_OTHERS_ERROR;
                }
                s_index = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16) +
                           (oad == 0xF300 ? AutoDisplayList : KeyDisplayList) +
                           (index > 0 ? (index - 1) : i));
                nd_set_index_port(port, s_index, (uint8_t *)&displayid, 2);
            }
            return (p - buf);
        case 0x04:
            if (index == 0x00 || index == 0x02) {
                return -DAR_RW_REJECT;
            }
            if (index == 0x01) {
                p++;
                if (p[0] > 99) {
                    return -DAR_RW_REJECT;
                }
                if (oad == 0xF300) {
                    nd_mbase_lcd_autodis_list_num(nd_mb_mbase(instance)) = *p++;
                    s_index = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + nd_mb_offset_lcd_autodis_list_num());
                    nd_set_offset_port(port, s_index, (uint8_t *)&nd_mbase_lcd_autodis_list_num(nd_mb_mbase(instance)), 1);
                } else {
                    nd_mbase_lcd_keydis_list_num(nd_mb_mbase(instance)) = *p++;
                    s_index = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + nd_mb_offset_lcd_keydis_list_num());
                    nd_set_offset_port(port, s_index, (uint8_t *)&nd_mbase_lcd_keydis_list_num(nd_mb_mbase(instance)), 1);
                }
                return (p - buf);
            }
            return -DAR_OTHERS_ERROR;
        case 0x03:
            if (index != 0x00 && index != 0x01) {
                return -DAR_OTHERS_ERROR;
            }
            p++;
            if (oad == 0xF300) {
                mem_swap_cpy((unsigned char *)&displayid, p, 2);
                if (displayid < 5 || displayid > 20) {
                    return -DAR_BUFFER_OVERFLOW;
                }
                mem_swap_cpy((unsigned char *)&nd_mbase_lcd_autodis_keep_sec(nd_mb_mbase(instance)), p, 2);
                s_index = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + nd_mb_offset_lcd_autodis_keep_sec());
                nd_set_offset_port(port, s_index, (uint8_t *)&nd_mbase_lcd_autodis_keep_sec(nd_mb_mbase(instance)), 2);
            } else {
                mem_swap_cpy((unsigned char *)&nd_mbase_lcd_keydis_keep_sec(nd_mb_mbase(instance)), p, 2);
                s_index = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + nd_mb_offset_lcd_keydis_keep_sec());
                nd_set_offset_port(port, s_index, (uint8_t *)&nd_mbase_lcd_keydis_keep_sec(nd_mb_mbase(instance)), 2);
            }
            p += 2;
            return (p - buf);
        default:
            return -DAR_OTHERS_ERROR;
        }
    case 0xFFFF:
        if (attribute == 0x02) {
            tempbuf[0] = *p++;
            if ((tempbuf[0] == 0xAA && nd_mbase_CoverOpenS_status(nd_mb_mbase(instance)) == EVENT_SET) || tempbuf[0] == 0xFB) {
                nd_mbase_factor_mode(nd_mb_mbase(instance)) = true;
            } else if (tempbuf[0] == 0x00) {
                nd_mbase_factor_mode(nd_mb_mbase(instance)) = false;
            } else {
                return -DAR_OTHERS_ERROR;
            }
            s_index = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + nd_mb_offset_factor_mode());
            nd_set_offset_port(port, s_index, (uint8_t *)&nd_mbase_factor_mode(nd_mb_mbase(instance)), sizeof(nd_mbase_factor_mode(nd_mb_mbase(instance))));
            return (p - buf);
        }
        break;
    default:
        break;
    }
    return -DAR_RW_REJECT;
}
