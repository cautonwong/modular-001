#include <string.h>

#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/parameter_port.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "components/profiles/stategrid_single/include/display_applications.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Other-class GET family, moved from GET_f_Other. The catalog row selects the
 * source; this file owns the legacy wire layouts and the EEPROM/ESAM reads.
 * The legacy class handled OIs outside the 0x3xxx/0x4xxx/0x5xxx/0x6xxx
 * groups (0xF100/0xF101/0xF2xx/0xF3xx) plus the 0xFFFE extension OADs. */

#define OTHER_ESAM_BUF 45

static const uint8_t other_name_rs485[5] = { 'R', 'S', '4', '8', '5' };
static const uint8_t other_name_ir[5] = { 'I', 'N', 'F', 'R', 'A' };
static const uint8_t other_name_relay[5] = { 'R', 'E', 'L', 'A', 'Y' };

static int other_fits(const nd_dl698_object_rsp_t *rsp, uint32_t need)
{
    return (uint32_t)rsp->capacity >= need;
}

static uint32_t other_eeprom_addr(uint16_t id)
{
    return ((uint32_t)DEV_EEPROM << 24)
           | ((uint32_t)mbase_block_parameter << 16) | id;
}

static int other_name(const nd_dl698_object_rsp_t *rsp, uint16_t oi)
{
    if (!other_fits(rsp, 4)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    return (int)stategrid_698_logic_name(rsp->data, oi);
}

/* Legacy device-object-count answer: signed 1, index 0 only. */
static int other_one(nd_dl698_object_rsp_t *rsp, uint8_t index)
{
    if (index != 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (!other_fits(rsp, 2)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = TYPE_unsigned;
    rsp->data[1] = 1;
    return 2;
}

static uint8_t other_plc_baud(void *ctx)
{
    uint8_t baud = DEF_BAUT_PLC;

    if (nd_mbase_Baut_plc_neg(nd_mb_mbase(ctx)) <= 10) {
        baud = nd_mbase_Baut_plc_neg(nd_mb_mbase(ctx));
    } else if (nd_mbase_Baut_plc(nd_mb_mbase(ctx)) <= 10) {
        baud = nd_mbase_Baut_plc(nd_mb_mbase(ctx));
    }
    return baud;
}

static int other_module(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src,
                        uint8_t attr, uint8_t index, uint16_t oi)
{
    uint8_t *p = rsp->data;
    uint32_t need;

    if (attr == 0x01) {
        return other_name(rsp, oi);
    }
    if (attr == 0x03) {
        return other_one(rsp, index);
    }
    if (attr != 0x02) {
        return -DAR_OTHERS_ERROR;
    }
    if (index > 1) {
        return -DAR_OTHERS_ERROR;
    }
    need = ((index == 0) ? 2u : 0u) + 2u + 6u;
    need += (src == ND_OBJ_SRC_PLC_MODULE) ? 1u : 7u;
    need += (src == ND_OBJ_SRC_RS485_MODULE) ? 2u
          : ((src == ND_OBJ_SRC_PLC_MODULE) ? 1u : 0u);
    if (!other_fits(rsp, need)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0) {
        *p++ = TYPE_array;
        *p++ = 1;
    }
    *p++ = TYPE_structure;
    if (src == ND_OBJ_SRC_RS485_MODULE) {
        *p++ = 3;
        *p++ = TYPE_visible_string;
        *p++ = 5;
        memcpy(p, other_name_rs485, 5);
        p += 5;
    } else if (src == ND_OBJ_SRC_IR_MODULE) {
        *p++ = 2;
        *p++ = TYPE_visible_string;
        *p++ = 5;
        memcpy(p, other_name_ir, 5);
        p += 5;
    } else {
        *p++ = 3;
        *p++ = 0;
    }
    *p++ = TYPE_COMDCB;
    if (src == ND_OBJ_SRC_RS485_MODULE) {
        *p++ = nd_mbase_Baut_rs485(nd_mb_mbase(ctx));
    } else if (src == ND_OBJ_SRC_IR_MODULE) {
        *p++ = 2;
    } else {
        *p++ = other_plc_baud(ctx);
    }
    *p++ = 0x02;
    *p++ = 0x08;
    *p++ = 0x01;
    *p++ = 0x00;
    if (src == ND_OBJ_SRC_PLC_MODULE) {
        *p++ = 0;
    } else if (src == ND_OBJ_SRC_RS485_MODULE) {
        *p++ = TYPE_enum;
        *p++ = 0;
    }
    return (int)(p - rsp->data);
}

static int other_relay(void *ctx, nd_dl698_object_rsp_t *rsp, uint8_t attr,
                       uint8_t index, uint16_t oi)
{
    uint8_t *p = rsp->data;
    uint32_t need;

    if (attr == 0x01) {
        return other_name(rsp, oi);
    }
    if (attr == 0x03) {
        return other_one(rsp, index);
    }
    if (attr != 0x02) {
        return -DAR_OTHERS_ERROR;
    }
    if (index > 1) {
        return -DAR_OBJECT_UNDEF;
    }
    need = ((index == 0) ? 2u : 0u) + 2u + 7u + 2u + 2u + 2u;
    if (!other_fits(rsp, need)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0) {
        *p++ = TYPE_array;
        *p++ = 1;
    }
    *p++ = TYPE_structure;
    *p++ = 4;
    *p++ = TYPE_visible_string;
    *p++ = 5;
    memcpy(p, other_name_relay, 5);
    p += 5;
    *p++ = TYPE_enum;
    *p++ = nd_mbase_relay_true_sta(nd_mb_mbase(ctx));
    *p++ = TYPE_enum;
    *p++ = nd_mbase_relay_ctl_mode(nd_mb_mbase(ctx));
    *p++ = TYPE_enum;
    *p++ = 0;
    return (int)(p - rsp->data);
}

static int other_multiport(void *ctx, nd_dl698_object_rsp_t *rsp, uint8_t attr,
                           uint8_t index, uint16_t oi)
{
    if (attr == 0x01) {
        return other_name(rsp, oi);
    }
    if (attr == 0x03) {
        return other_one(rsp, index);
    }
    if (attr != 0x02) {
        return -DAR_OTHERS_ERROR;
    }
    if (!other_fits(rsp, 4)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = TYPE_array;
    rsp->data[1] = 1;
    rsp->data[2] = TYPE_enum;
    rsp->data[3] = nd_mbase_MulPortMode(nd_mb_mbase(ctx));
    return 4;
}

/* One CSD entry: legacy length 5, 9 and the 0xFF fallback for a display id
 * that does not resolve. */
static int other_csd_entry(uint8_t *p, uint16_t capacity, uint8_t *esam,
                           uint8_t len)
{
    if (len == 5) {
        if (capacity < 10) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 2;
        *p++ = TYPE_CSD;
        *p++ = 0;
        mem_swap_cpy(p, esam, 4);
        p += 4;
        *p++ = TYPE_unsigned;
        *p++ = esam[4];
        return 10;
    }
    if (len == 9) {
        if (capacity < 15) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 2;
        *p++ = TYPE_CSD;
        *p++ = 1;
        mem_swap_cpy(p, esam, 4);
        p += 4;
        *p++ = 1;
        mem_swap_cpy(p, &esam[4], 4);
        p += 4;
        *p++ = TYPE_unsigned;
        *p++ = esam[8];
        return 15;
    }
    if (capacity < 10) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_structure;
    *p++ = 2;
    *p++ = TYPE_CSD;
    *p++ = 0;
    memset(p, 0xFF, 4);
    p += 4;
    *p++ = TYPE_unsigned;
    *p++ = 0xFF;
    return 10;
}

static int other_display(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t oi,
                         uint8_t attr, uint8_t index)
{
    void *port = stategrid_resource_port(ctx);
    uint8_t esam[OTHER_ESAM_BUF] = { 0 };
    uint8_t *p = rsp->data;
    uint16_t base = (oi == 0xF300u) ? (uint16_t)AutoDisplayList
                                    : (uint16_t)KeyDisplayList;
    uint8_t num = (oi == 0xF300u) ? nd_mbase_lcd_autodis_list_num(nd_mb_mbase(ctx))
                                  : nd_mbase_lcd_keydis_list_num(nd_mb_mbase(ctx));
    uint16_t i;
    int n;

    if (attr == 0x01) {
        return other_name(rsp, oi);
    }
    if (attr == 0x02) {
        if (index > 99) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (index != 0) {
            uint16_t displayid = 0;
            uint8_t len;

            nd_get_index_port(port,
                              other_eeprom_addr(
                                  (uint16_t)(base + index - 1)),
                              (uint8_t *)&displayid, 2);
            len = display_id_to_oad(displayid, esam);
            n = other_csd_entry(p, rsp->capacity, esam, len);
            return n;
        }
        if (!other_fits(rsp, 2)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = num;
        for (i = 0; i < num; i++) {
            uint16_t displayid = 0;
            uint8_t len;

            nd_get_index_port(port, other_eeprom_addr((uint16_t)(base + i)),
                              (uint8_t *)&displayid, 2);
            len = display_id_to_oad(displayid, esam);
            n = other_csd_entry(
                p, (uint16_t)(rsp->capacity - (uint16_t)(p - rsp->data)),
                esam, len);
            if (n < 0) {
                return n;
            }
            p += n;
        }
        return (int)(p - rsp->data);
    }
    if (attr == 0x03) {
        uint16_t keep;

        if (index != 0) {
            return -DAR_OTHERS_ERROR;
        }
        if (!other_fits(rsp, 3)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        keep = (oi == 0xF300u) ? nd_mbase_lcd_autodis_keep_sec(nd_mb_mbase(ctx))
                               : nd_mbase_lcd_keydis_keep_sec(nd_mb_mbase(ctx));
        *p++ = TYPE_long_unsigned;
        mem_swap_cpy(p, &keep, 2);
        p += 2;
        return (int)(p - rsp->data);
    }
    if (attr == 0x04) {
        switch (index) {
        case 0x00:
            if (!other_fits(rsp, 6)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            *p++ = TYPE_structure;
            *p++ = 2;
            *p++ = TYPE_unsigned;
            *p++ = num;
            *p++ = TYPE_unsigned;
            *p++ = 99;
            return 6;
        case 0x01:
            if (!other_fits(rsp, 2)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            *p++ = TYPE_unsigned;
            *p++ = num;
            return 2;
        case 0x02:
            if (!other_fits(rsp, 2)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            *p++ = TYPE_unsigned;
            *p++ = 99;
            return 2;
        default:
            return -DAR_OBJECT_NOT_EXIST;
        }
    }
    return -DAR_OBJECT_NOT_EXIST;
}

static uint32_t other_minutes(uint32_t seconds)
{
    if ((seconds % 60u) != 0u) {
        return (seconds / 60u) + 1u;
    }
    return seconds / 60u;
}

static int other_esam(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src,
                      const nd_dl698_object_req_t *req)
{
    void *port = stategrid_resource_port(ctx);
    uint8_t esam[OTHER_ESAM_BUF] = { 0 };
    uint8_t *p = rsp->data;
    uint8_t attr = get_OAD_Attribute(req->oad);
    uint8_t index = get_OAD_Index(req->oad);
    uint32_t value;
    uint8_t i;

    if (attr == 0x01) {
        return other_name(rsp, req->oid);
    }
    switch (src) {
    case ND_OBJ_SRC_ESAM_SERIAL:
        if (attr != 0x02) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 10)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_octet_string;
        *p++ = 8;
        read_esam_info(ctx, esam, sizeof(esam), 0x02);
        memcpy(p, esam, 8);
        return 10;
    case ND_OBJ_SRC_ESAM_VERSION:
        if (attr != 0x03) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 7)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_octet_string;
        *p++ = 5;
        read_esam_info(ctx, esam, sizeof(esam), 0x01);
        memcpy(p, esam, 5);
        return 7;
    case ND_OBJ_SRC_PARAM_BEFOR_SET_KEY_VER:
        if (attr != 0x04) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 18)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (get_OAD_Schem(req->oad)) {
            nd_get_index_port(port, other_eeprom_addr(BeforSet_KeyVer),
                              p, 18);
            return 18;
        }
        *p++ = TYPE_octet_string;
        *p++ = 16;
        read_esam_info(ctx, esam, sizeof(esam), 0x04);
        memcpy(p, esam, 16);
        return 18;
    case ND_OBJ_SRC_SESSION_TIMEOUT:
        if (attr != 0x05) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 5)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_double_long_unsigned;
        read_esam_info(ctx, esam, sizeof(esam), 0x05);
        memcpy(p, esam, 4);
        return 5;
    case ND_OBJ_SRC_SESSION_REMAINING:
        if (attr != 0x06) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 5)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        value = stategrid_698_connect_status(ctx, 0)
                    ? stategrid_698_esam_timeout(ctx, 0) : 0u;
        value = other_minutes(value);
        *p++ = TYPE_double_long_unsigned;
        mem_swap_cpy(p, &value, 4);
        return 5;
    case ND_OBJ_SRC_SESSION_COUNTERS:
        if (attr != 0x07) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 17)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        read_esam_info(ctx, esam, sizeof(esam), 0x06);
        *p++ = TYPE_structure;
        *p++ = 3;
        for (i = 0; i < 3; i++) {
            *p++ = TYPE_double_long_unsigned;
            memcpy(p, &esam[i * 4], 4);
            p += 4;
        }
        return 17;
    case ND_OBJ_SRC_PARAM_IR_AUTHEN_TIME:
        if (attr != 0x0E) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 5)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_double_long_unsigned;
        nd_get_index_port(port, other_eeprom_addr(IrAuthenTime), p, 4);
        return 5;
    case ND_OBJ_SRC_IR_AUTH_REMAINING:
        if (attr != 0x0F) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 5)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        value = CA_TYPE_TER(req->ca) ? nd_mbase_term_auth_timeout(nd_mb_mbase(ctx))
                                     : nd_mbase_infrared_auth_timeout(nd_mb_mbase(ctx));
        value = other_minutes(value);
        *p++ = TYPE_double_long_unsigned;
        mem_swap_cpy(p, &value, 4);
        return 5;
    case ND_OBJ_SRC_AUTH_ON:
        if (attr != 0x11) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 2)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        read_esam_info(ctx, esam, sizeof(esam), 8);
        memcpy(&nd_mbase_AuthOn(nd_mb_mbase(ctx)), esam, 1);
        *p++ = TYPE_unsigned;
        *p++ = nd_mbase_AuthOn(nd_mb_mbase(ctx));
        return 2;
    case ND_OBJ_SRC_TERMINAL_ADDR:
        if (attr != 0x12) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 10)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_octet_string;
        *p++ = 8;
        read_esam_info(ctx, esam, sizeof(esam), 0x11);
        memcpy(p, esam, 8);
        return 10;
    case ND_OBJ_SRC_BCAST_COUNTER:
        if (attr != 0x13) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 5)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_double_long_unsigned;
        read_esam_info(ctx, esam, sizeof(esam), 0x12);
        memcpy(p, esam, 4);
        return 5;
    case ND_OBJ_SRC_TERM_SESSION_COUNTER:
        if (attr != 0x14) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 5)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_double_long_unsigned;
        read_esam_info(ctx, esam, sizeof(esam), 0x13);
        memcpy(p, esam, 4);
        return 5;
    case ND_OBJ_SRC_TERM_SESSION_TIME:
        if (attr != 0x15) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        read_esam_info(ctx, esam, sizeof(esam), 0x14);
        if (index == 0) {
            if (!other_fits(rsp, 10)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            *p++ = TYPE_structure;
            *p++ = 2;
            *p++ = TYPE_double_long_unsigned;
            memcpy(p, esam, 4);
            p += 4;
            value = stategrid_698_connect_status(ctx, 1)
                        ? stategrid_698_esam_timeout(ctx, 1) : 0u;
            value = other_minutes(value);
            *p++ = TYPE_double_long_unsigned;
            mem_swap_cpy(p, &value, 4);
            return 10;
        }
        if (index == 1) {
            if (!other_fits(rsp, 5)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            *p++ = TYPE_double_long_unsigned;
            memcpy(p, esam, 4);
            return 5;
        }
        if (index == 2) {
            if (!other_fits(rsp, 5)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            value = stategrid_698_connect_status(ctx, 1)
                        ? stategrid_698_esam_timeout(ctx, 1) : 0u;
            value = other_minutes(value);
            *p++ = TYPE_double_long_unsigned;
            mem_swap_cpy(p, &value, 4);
            return 5;
        }
        return -DAR_OTHERS_ERROR;
    default:
        return -DAR_OBJECT_NOT_EXIST;
    }
}

static int other_security(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src,
                          uint8_t attr, uint8_t index, uint16_t oi)
{
    void *port = stategrid_resource_port(ctx);
    uint8_t exdata[SecurityMode_EXData_LEN] = { 0 };
    uint8_t *p = rsp->data;
    uint8_t count, i;
    uint32_t need;

    if (attr == 0x01) {
        return other_name(rsp, oi);
    }
    if (src == ND_OBJ_SRC_PARAM_SECURITY_MODE) {
        if (attr != 0x02) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 2)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_enum;
        nd_get_index_port(port, other_eeprom_addr(SecurityMode_En), p, 1);
        return 2;
    }
    if (attr != 0x03) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (index != 0) {
        return -DAR_OTHERS_ERROR;
    }
    nd_get_index_port(port, other_eeprom_addr(SecurityMode_EXData), exdata,
                      (uint16_t)sizeof(exdata));
    count = exdata[0];
    if (count == 0) {
        if (!other_fits(rsp, 2)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = 0;
        return 2;
    }
    if (((uint32_t)count * 4u) > SecurityMode_EXData_LEN) {
        count = (uint8_t)(SecurityMode_EXData_LEN / 4);
    }
    need = 2u + (uint32_t)count * 8u;
    if (!other_fits(rsp, need)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_array;
    *p++ = count;
    for (i = 0; i < count; i++) {
        const uint8_t *entry = &exdata[1 + i * 4];

        *p++ = TYPE_structure;
        *p++ = 2;
        *p++ = TYPE_OI;
        *p++ = entry[1];
        *p++ = entry[0];
        *p++ = TYPE_long_unsigned;
        *p++ = entry[3];
        *p++ = entry[2];
    }
    return (int)(p - rsp->data);
}

static int other_special(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src,
                         uint8_t attr, uint8_t index)
{
    void *port = stategrid_resource_port(ctx);
    uint8_t *p = rsp->data;

    if (src == ND_OBJ_SRC_PARAM_METERWR645_LIST) {
        if ((attr != 0x00) || (index != 0x00)) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 52)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        nd_get_index_port(port, other_eeprom_addr(MeterWr645_List), p, 52);
        return 52;
    }
    if (src == ND_OBJ_SRC_MBASE_HANDLER_CODE) {
        if ((attr != 0x00) || (index != 0x01)) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 4)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        memcpy(p, (nd_mbase_handler_code(nd_mb_mbase(ctx))), 4);
        return 4;
    }
#if RESET_INFO
    if (attr != 0x02) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (!other_fits(rsp, 5)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    p[0] = TYPE_double_long_unsigned;
    if (index == 1) {
        mem_swap_cpy(&p[1], &resetinfo_file, 4);
    } else if (index == 2) {
        mem_swap_cpy(&p[1], &resetinfo_line, 4);
    } else {
        memset(&p[1], 0, 4);
    }
    return 5;
#else
    /* RESET_INFO is 0 in app_config.h, so the legacy 0xFFFF case compiled
     * out and the OAD fell through to DAR_OBJECT_NOT_EXIST. */
    return -DAR_OBJECT_NOT_EXIST;
#endif
}

int nd_obj_get_other(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    uint16_t oi = get_OAD_OI(req->oad);
    uint8_t attr = get_OAD_Attribute(req->oad);
    uint8_t index = get_OAD_Index(req->oad);

    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    switch (row->src_a) {
    case ND_OBJ_SRC_NAME:
        return other_name(rsp, oi);
    case ND_OBJ_SRC_RS485_MODULE:
    case ND_OBJ_SRC_IR_MODULE:
    case ND_OBJ_SRC_PLC_MODULE:
        return other_module(ctx, rsp, row->src_a, attr, index, oi);
    case ND_OBJ_SRC_RELAY_OUT:
        return other_relay(ctx, rsp, attr, index, oi);
    case ND_OBJ_SRC_MUL_PORT:
        return other_multiport(ctx, rsp, attr, index, oi);
    case ND_OBJ_SRC_AUTO_DISPLAY_LIST:
    case ND_OBJ_SRC_KEY_DISPLAY_LIST:
    case ND_OBJ_SRC_AUTO_DISPLAY_KEEP_SEC:
    case ND_OBJ_SRC_KEY_DISPLAY_KEEP_SEC:
    case ND_OBJ_SRC_DISPLAY_COUNTS:
        return other_display(ctx, rsp, oi, attr, index);
    case ND_OBJ_SRC_ESAM_SERIAL:
    case ND_OBJ_SRC_ESAM_VERSION:
    case ND_OBJ_SRC_PARAM_BEFOR_SET_KEY_VER:
    case ND_OBJ_SRC_SESSION_TIMEOUT:
    case ND_OBJ_SRC_SESSION_REMAINING:
    case ND_OBJ_SRC_SESSION_COUNTERS:
    case ND_OBJ_SRC_PARAM_IR_AUTHEN_TIME:
    case ND_OBJ_SRC_IR_AUTH_REMAINING:
    case ND_OBJ_SRC_AUTH_ON:
    case ND_OBJ_SRC_TERMINAL_ADDR:
    case ND_OBJ_SRC_BCAST_COUNTER:
    case ND_OBJ_SRC_TERM_SESSION_COUNTER:
    case ND_OBJ_SRC_TERM_SESSION_TIME:
        return other_esam(ctx, rsp, row->src_a, req);
    case ND_OBJ_SRC_PARAM_SECURITY_MODE:
    case ND_OBJ_SRC_PARAM_SECURITY_EXDATA:
        return other_security(ctx, rsp, row->src_a, attr, index, oi);
    case ND_OBJ_SRC_PARAM_METERWR645_LIST:
    case ND_OBJ_SRC_MBASE_HANDLER_CODE:
    case ND_OBJ_SRC_RESET_INFO:
        return other_special(ctx, rsp, row->src_a, attr, index);
    default:
        return -row->dar;
    }
}
