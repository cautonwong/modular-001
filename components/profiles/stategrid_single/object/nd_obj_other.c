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

#define OTHER_ESAM_BUF 45u

static const uint8_t k_dev_hdr[3][6] = {
    { 3, 'R', 'S', '4', '8', '5' },
    { 2, 'I', 'N', 'F', 'R', 'A' },
    { 4, 'R', 'E', 'L', 'A', 'Y' },
};
static const uint8_t k_comdcb_tail[4] = { 0x02, 0x08, 0x01, 0x00 };

static uint8_t *put_dev_hdr(uint8_t *p, uint8_t id)
{
    p[0] = 0x02u;
    p[1] = k_dev_hdr[id][0];
    p[2] = 0x0Au;
    p[3] = 0x05u;
    memcpy(p + 4, &k_dev_hdr[id][1], 5u);
    return p + 9;
}

static int other_fits(const nd_dl698_object_rsp_t *rsp, uint32_t need)
{
    return (uint32_t)rsp->capacity >= need;
}

static uint32_t other_minutes(uint32_t seconds)
{
    return (seconds + 59u) / 60u;
}

static uint32_t other_session_minutes(void *ctx, uint8_t client)
{
    uint32_t value = 0u;
    if (nd_mb_get_valid(ctx)) {
        int32_t ch = nd_mb_get_current_connect_channel(ctx, client);
        if (ch >= 0 && ch < 4
            && nd_mb_get_connect_status(ctx, (uint16_t)ch, client)) {
            value = (uint32_t)nd_mb_get_esam_connect_timeout(
                ctx, (uint16_t)ch, client);
        }
    }
    return other_minutes(value);
}

static uint8_t *other_put_dlu(uint8_t *p, uint32_t value)
{
    *p++ = TYPE_double_long_unsigned;
    return p + uint32_to_buf_msb(value, p);
}

static int other_comm(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src,
                      uint8_t attr, uint8_t index)
{
    uint8_t *p = rsp->data;
    if (attr == 0x03u) {
        if (index != 0u) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 2u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        p[0] = TYPE_unsigned;
        p[1] = 1u;
        return 2;
    }
    if (attr != 0x02u) {
        return -DAR_OTHERS_ERROR;
    }
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    if (src == ND_OBJ_SRC_MUL_PORT) {
        if (!other_fits(rsp, 4u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        p[0] = TYPE_array;
        p[1] = 1u;
        p[2] = TYPE_enum;
        p[3] = nd_mbase_MulPortMode(m);
        return 4;
    }
    uint8_t is_relay = (uint8_t)(src == ND_OBJ_SRC_RELAY_OUT);
    uint8_t is_rs485 = (uint8_t)(src == ND_OBJ_SRC_RS485_MODULE);
    uint8_t is_plc = (uint8_t)(src == ND_OBJ_SRC_PLC_MODULE);
    if (index > 1u) {
        return is_relay ? -DAR_OBJECT_UNDEF : -DAR_OTHERS_ERROR;
    }
    uint32_t need = (index == 0u ? 2u : 0u)
                    + (is_plc ? 10u : (is_rs485 ? 17u : 15u));
    if (!other_fits(rsp, need)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0u) {
        *p++ = TYPE_array;
        *p++ = 1u;
    }
    if (is_relay) {
        p = put_dev_hdr(p, 2u);
        p[0] = TYPE_enum; p[1] = nd_mbase_relay_true_sta(m);
        p[2] = TYPE_enum; p[3] = nd_mbase_relay_ctl_mode(m);
        p[4] = TYPE_enum; p[5] = 0u;
        return (int)(p + 6 - rsp->data);
    }
    if (is_plc) {
        p[0] = 0x02u; p[1] = 0x03u; p[2] = 0u;
        p += 3;
    } else {
        p = put_dev_hdr(p, is_rs485 ? 0u : 1u);
    }
    uint8_t baud = 2u;
    if (is_rs485) {
        baud = nd_mbase_Baut_rs485(m);
    } else if (is_plc) {
        baud = nd_mbase_Baut_plc_neg(m);
        if (baud > 10u) {
            baud = nd_mbase_Baut_plc(m);
            if (baud > 10u) {
                baud = DEF_BAUT_PLC;
            }
        }
    }
    *p++ = TYPE_COMDCB;
    *p++ = baud;
    memcpy(p, k_comdcb_tail, 4u);
    p += 4;
    if (is_plc) {
        *p++ = 0u;
    } else if (is_rs485) {
        *p++ = TYPE_enum;
        *p++ = 0u;
    }
    return (int)(p - rsp->data);
}

static __attribute__((noinline)) int other_display(
    void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t oi,
    uint8_t attr, uint8_t index)
{
    void *port = stategrid_resource_port(ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t esam[OTHER_ESAM_BUF];
    uint8_t *p = rsp->data;
    uint8_t is_auto = (uint8_t)(oi == 0xF300u);
    uint8_t num = is_auto ? nd_mbase_lcd_autodis_list_num(m)
                          : nd_mbase_lcd_keydis_list_num(m);

    if (attr == 0x02u) {
        if (index > 99u) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        uint16_t first = index ? (uint16_t)(index - 1u) : 0u;
        uint16_t last = index ? (uint16_t)index : (uint16_t)num;
        if (index == 0u) {
            if (!other_fits(rsp, 2u)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            *p++ = TYPE_array;
            *p++ = num;
        }
        uint16_t base = is_auto ? (uint16_t)AutoDisplayList
                                : (uint16_t)KeyDisplayList;
        for (uint16_t i = first; i < last; i++) {
            uint16_t displayid = 0u;
            sg_param_read(port, (uint16_t)(base + i), (uint8_t *)&displayid, 2u);
            uint8_t len = display_id_to_oad(displayid, esam);
            uint8_t big = (uint8_t)(len == 9u);
            uint16_t need = big ? 15u : 10u;
            if ((uint16_t)(rsp->capacity - (uint16_t)(p - rsp->data)) < need) {
                return -DAR_BUFFER_OVERFLOW;
            }
            *p++ = TYPE_structure;
            *p++ = 2u;
            *p++ = TYPE_CSD;
            *p++ = big;
            if (big) {
                mem_swap_cpy(p, esam, 4u); p += 4;
                *p++ = 1u;
                mem_swap_cpy(p, esam + 4, 4u); p += 4;
            } else {
                if (len == 5u) {
                    mem_swap_cpy(p, esam, 4u);
                } else {
                    memset(p, 0xFF, 4u);
                }
                p += 4;
            }
            *p++ = TYPE_unsigned;
            *p++ = (len == 5u || big) ? esam[len - 1u] : 0xFFu;
        }
        return (int)(p - rsp->data);
    }
    if (attr == 0x03u) {
        if (index != 0u) {
            return -DAR_OTHERS_ERROR;
        }
        if (!other_fits(rsp, 3u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_long_unsigned;
        uint16_to_buf_msb(is_auto ? nd_mbase_lcd_autodis_keep_sec(m)
                                  : nd_mbase_lcd_keydis_keep_sec(m), p);
        return 3;
    }
    if (attr == 0x04u) {
        if (index > 2u) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, index == 0u ? 6u : 2u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (index == 0u) {
            p[0] = TYPE_structure; p[1] = 2u;
            p[2] = TYPE_unsigned; p[3] = num;
            p[4] = TYPE_unsigned; p[5] = 99u;
            return 6;
        }
        p[0] = TYPE_unsigned;
        p[1] = index == 1u ? num : 99u;
        return 2;
    }
    return -DAR_OBJECT_NOT_EXIST;
}

static __attribute__((noinline)) int other_esam(
    void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src,
    const nd_dl698_object_req_t *req)
{
    static const struct {
        uint8_t src;
        uint8_t attr;
        uint8_t tag;
        uint8_t payload;
        uint8_t cmd;
    } k_rows[13] = {
        { ND_OBJ_SRC_ESAM_SERIAL, 0x02, TYPE_octet_string, 8, 0x02 },
        { ND_OBJ_SRC_ESAM_VERSION, 0x03, TYPE_octet_string, 5, 0x01 },
        { ND_OBJ_SRC_SESSION_TIMEOUT, 0x05, TYPE_double_long_unsigned, 4, 0x05 },
        { ND_OBJ_SRC_TERMINAL_ADDR, 0x12, TYPE_octet_string, 8, 0x11 },
        { ND_OBJ_SRC_BCAST_COUNTER, 0x13, TYPE_double_long_unsigned, 4, 0x12 },
        { ND_OBJ_SRC_TERM_SESSION_COUNTER, 0x14, TYPE_double_long_unsigned, 4, 0x13 },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_KEY_VER, 0x04, 0, 0, 1 },
        { ND_OBJ_SRC_SESSION_REMAINING, 0x06, 0, 0, 2 },
        { ND_OBJ_SRC_IR_AUTH_REMAINING, 0x0F, 0, 0, 2 },
        { ND_OBJ_SRC_SESSION_COUNTERS, 0x07, 0, 0, 3 },
        { ND_OBJ_SRC_PARAM_IR_AUTHEN_TIME, 0x0E, 0, 0, 4 },
        { ND_OBJ_SRC_AUTH_ON, 0x11, 0, 0, 5 },
        { ND_OBJ_SRC_TERM_SESSION_TIME, 0x15, 0, 0, 6 },
    };
    void *port = stategrid_resource_port(ctx);
    uint8_t esam[OTHER_ESAM_BUF] = { 0 };
    uint8_t *p = rsp->data;
    uint8_t attr = get_OAD_Attribute(req->oad);
    uint8_t index = get_OAD_Index(req->oad);
    uint8_t idx = 0u;

    while (idx < 13u && k_rows[idx].src != src) {
        idx++;
    }
    if (idx >= 13u || attr != k_rows[idx].attr) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (k_rows[idx].tag != 0u) {
        uint8_t pref = k_rows[idx].tag == TYPE_octet_string ? 2u : 1u;
        if (!other_fits(rsp, (uint32_t)pref + k_rows[idx].payload)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        read_esam_info(ctx, esam, sizeof(esam), k_rows[idx].cmd);
        *p++ = k_rows[idx].tag;
        if (pref == 2u) {
            *p++ = k_rows[idx].payload;
        }
        memcpy(p, esam, k_rows[idx].payload);
        return (int)(pref + k_rows[idx].payload);
    }
    static const uint8_t k_need[6] = { 18u, 5u, 17u, 5u, 2u, 12u };
    uint8_t cmd = k_rows[idx].cmd;
    if (cmd == 6u) {
        read_esam_info(ctx, esam, sizeof(esam), 0x14);
        if (index > 2u) {
            return -DAR_OTHERS_ERROR;
        }
    }
    uint8_t need = (cmd == 6u && index != 0u) ? 5u : k_need[cmd - 1u];
    if (!other_fits(rsp, need)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    switch (cmd) {
    case 1:
        if (get_OAD_Schem(req->oad)) {
            sg_param_read(port, BeforSet_KeyVer, p, 18u);
            return 18;
        }
        p[0] = TYPE_octet_string;
        p[1] = 16u;
        read_esam_info(ctx, esam, sizeof(esam), 0x04);
        memcpy(p + 2, esam, 16u);
        return 18;
    case 2: {
        uint32_t val;
        if (src == ND_OBJ_SRC_SESSION_REMAINING) {
            val = other_session_minutes(ctx, 0u);
        } else {
            struct mbase_control_block_t *m = nd_mb_mbase(ctx);
            val = other_minutes(CA_TYPE_TER(req->ca)
                                    ? nd_mbase_term_auth_timeout(m)
                                    : nd_mbase_infrared_auth_timeout(m));
        }
        return (int)(other_put_dlu(p, val) - rsp->data);
    }
    case 3:
        read_esam_info(ctx, esam, sizeof(esam), 0x06);
        *p++ = TYPE_structure;
        *p++ = 3u;
        for (uint8_t i = 0u; i < 3u; i++) {
            *p++ = TYPE_double_long_unsigned;
            memcpy(p, &esam[i * 4u], 4u);
            p += 4;
        }
        return 17;
    case 4:
        *p++ = TYPE_double_long_unsigned;
        sg_param_read(port, IrAuthenTime, p, 4u);
        return 5;
    case 5:
        read_esam_info(ctx, esam, sizeof(esam), 8);
        nd_mbase_AuthOn(nd_mb_mbase(ctx)) = esam[0];
        p[0] = TYPE_unsigned;
        p[1] = esam[0];
        return 2;
    case 6:
        if (index == 2u) {
            return (int)(other_put_dlu(p, other_session_minutes(ctx, 1u)) - rsp->data);
        }
        if (index == 0u) {
            *p++ = TYPE_structure;
            *p++ = 2u;
        }
        *p++ = TYPE_double_long_unsigned;
        memcpy(p, esam, 4u);
        p += 4;
        if (index == 0u) {
            p = other_put_dlu(p, other_session_minutes(ctx, 1u));
            return 10;
        }
        return 5;
    default:
        return -DAR_OBJECT_NOT_EXIST;
    }
}

static int other_security(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src,
                          uint8_t attr, uint8_t index)
{
    void *port = stategrid_resource_port(ctx);
    uint8_t exdata[SecurityMode_EXData_LEN] = { 0 };
    uint8_t *p = rsp->data;

    if (src == ND_OBJ_SRC_PARAM_SECURITY_MODE) {
        if (attr != 0x02u) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!other_fits(rsp, 2u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_enum;
        sg_param_read(port, SecurityMode_En, p, 1u);
        return 2;
    }
    if (attr != 0x03u) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (index != 0u) {
        return -DAR_OTHERS_ERROR;
    }
    sg_param_read(port, SecurityMode_EXData, exdata, (uint16_t)sizeof(exdata));
    uint8_t count = exdata[0];
    if (count > (SecurityMode_EXData_LEN - 1u) / 4u) {
        count = (uint8_t)((SecurityMode_EXData_LEN - 1u) / 4u);
    }
    if (!other_fits(rsp, 2u + (uint32_t)count * 8u)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_array;
    *p++ = count;
    for (uint8_t i = 0u; i < count; i++) {
        const uint8_t *e = &exdata[1u + i * 4u];
        *p++ = TYPE_structure; *p++ = 2u;
        *p++ = TYPE_OI; *p++ = e[1]; *p++ = e[0];
        *p++ = TYPE_long_unsigned; *p++ = e[3]; *p++ = e[2];
    }
    return (int)(p - rsp->data);
}

int nd_obj_get_other(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    static const struct {
        uint8_t src;
        uint8_t family;
    } k_fam[] = {
        { ND_OBJ_SRC_NAME, 0 },
        { ND_OBJ_SRC_RS485_MODULE, 1 }, { ND_OBJ_SRC_IR_MODULE, 1 },
        { ND_OBJ_SRC_PLC_MODULE, 1 }, { ND_OBJ_SRC_RELAY_OUT, 1 },
        { ND_OBJ_SRC_MUL_PORT, 1 },
        { ND_OBJ_SRC_AUTO_DISPLAY_LIST, 2 }, { ND_OBJ_SRC_KEY_DISPLAY_LIST, 2 },
        { ND_OBJ_SRC_AUTO_DISPLAY_KEEP_SEC, 2 },
        { ND_OBJ_SRC_KEY_DISPLAY_KEEP_SEC, 2 }, { ND_OBJ_SRC_DISPLAY_COUNTS, 2 },
        { ND_OBJ_SRC_ESAM_SERIAL, 3 }, { ND_OBJ_SRC_ESAM_VERSION, 3 },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_KEY_VER, 3 },
        { ND_OBJ_SRC_SESSION_TIMEOUT, 3 }, { ND_OBJ_SRC_SESSION_REMAINING, 3 },
        { ND_OBJ_SRC_SESSION_COUNTERS, 3 },
        { ND_OBJ_SRC_PARAM_IR_AUTHEN_TIME, 3 },
        { ND_OBJ_SRC_IR_AUTH_REMAINING, 3 }, { ND_OBJ_SRC_AUTH_ON, 3 },
        { ND_OBJ_SRC_TERMINAL_ADDR, 3 }, { ND_OBJ_SRC_BCAST_COUNTER, 3 },
        { ND_OBJ_SRC_TERM_SESSION_COUNTER, 3 },
        { ND_OBJ_SRC_TERM_SESSION_TIME, 3 },
        { ND_OBJ_SRC_PARAM_SECURITY_MODE, 4 },
        { ND_OBJ_SRC_PARAM_SECURITY_EXDATA, 4 },
        { ND_OBJ_SRC_PARAM_METERWR645_LIST, 5 },
        { ND_OBJ_SRC_MBASE_HANDLER_CODE, 5 }, { ND_OBJ_SRC_RESET_INFO, 5 },
    };
    uint16_t oi = get_OAD_OI(req->oad);
    uint8_t attr = get_OAD_Attribute(req->oad);
    uint8_t index = get_OAD_Index(req->oad);
    uint8_t fam = 0xFFu;

    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    for (uint8_t i = 0u; i < sizeof(k_fam) / sizeof(k_fam[0]); i++) {
        if (k_fam[i].src == row->src_a) {
            fam = k_fam[i].family;
            break;
        }
    }
    if (fam == 0u || (attr == 0x01u && fam <= 4u)) {
        return other_fits(rsp, 4u)
                   ? (int)stategrid_698_logic_name(rsp->data, oi)
                   : -DAR_BUFFER_OVERFLOW;
    }
    switch (fam) {
    case 1: return other_comm(ctx, rsp, row->src_a, attr, index);
    case 2: return other_display(ctx, rsp, oi, attr, index);
    case 3: return other_esam(ctx, rsp, row->src_a, req);
    case 4: return other_security(ctx, rsp, row->src_a, attr, index);
    case 5:
        if (row->src_a == ND_OBJ_SRC_PARAM_METERWR645_LIST) {
            if ((uint8_t)(attr | index) != 0u) {
                return -DAR_OBJECT_NOT_EXIST;
            }
            if (!other_fits(rsp, 52u)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            sg_param_read(stategrid_resource_port(ctx), MeterWr645_List,
                          rsp->data, 52u);
            return 52;
        }
        if (row->src_a == ND_OBJ_SRC_MBASE_HANDLER_CODE) {
            if (attr != 0u || index != 1u) {
                return -DAR_OBJECT_NOT_EXIST;
            }
            if (!other_fits(rsp, 4u)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            memcpy(rsp->data, nd_mbase_handler_code(nd_mb_mbase(ctx)), 4u);
            return 4;
        }
        return -DAR_OBJECT_NOT_EXIST;
    default:
        return -row->dar;
    }
}
