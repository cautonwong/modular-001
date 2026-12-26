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

static inline __attribute__((always_inline)) int other_fits(const nd_dl698_object_rsp_t *rsp, uint32_t need)
{
    return (uint32_t)rsp->capacity >= need;
}

#define other_eeprom_addr(id) (((uint32_t)DEV_EEPROM << 24) | \
                               ((uint32_t)mbase_block_parameter << 16) | \
                               (uint32_t)(id))

static inline __attribute__((always_inline)) int other_name(const nd_dl698_object_rsp_t *rsp, uint16_t oi)
{
    if (!other_fits(rsp, 4)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    return (int)stategrid_698_logic_name(rsp->data, oi);
}

/* Legacy device-object-count answer: signed 1, index 0 only. */
static inline __attribute__((always_inline)) int other_one(nd_dl698_object_rsp_t *rsp, uint8_t index)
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

static inline __attribute__((always_inline)) uint8_t other_plc_baud(void *ctx)
{
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t baud = nd_mbase_Baut_plc_neg(m);

    if (baud <= 10) {
        return baud;
    }
    baud = nd_mbase_Baut_plc(m);
    return (baud <= 10) ? baud : DEF_BAUT_PLC;
}

static inline __attribute__((always_inline)) int other_comm(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src,
                      uint8_t attr, uint8_t index, uint16_t oi)
{
    (void)oi;
    uint8_t *p = rsp->data;
    uint32_t need;
    uint8_t is_rs485;
    uint8_t is_plc;

    if (attr == 0x03) {
        return other_one(rsp, index);
    }
    if (attr != 0x02) {
        return -DAR_OTHERS_ERROR;
    }
    if (src == ND_OBJ_SRC_MUL_PORT) {
        if (!other_fits(rsp, 4)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        uint32_to_buf_msb(((uint32_t)TYPE_array << 24) | (1u << 16)
                          | ((uint32_t)TYPE_enum << 8)
                          | nd_mbase_MulPortMode(nd_mb_mbase(ctx)), rsp->data);
        return 4;
    }
    if (src == ND_OBJ_SRC_RELAY_OUT) {
        if (index > 1) {
            return -DAR_OBJECT_UNDEF;
        }
        need = ((index == 0) ? 2u : 0u) + 15u;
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
        {
            struct mbase_control_block_t *m = nd_mb_mbase(ctx);
            *p++ = TYPE_enum;
            *p++ = nd_mbase_relay_true_sta(m);
            *p++ = TYPE_enum;
            *p++ = nd_mbase_relay_ctl_mode(m);
        }
        *p++ = TYPE_enum;
        *p++ = 0;
        return (int)(p - rsp->data);
    }
    is_rs485 = (uint8_t)(src == ND_OBJ_SRC_RS485_MODULE);
    is_plc = (uint8_t)(src == ND_OBJ_SRC_PLC_MODULE);
    if (index > 1) {
        return -DAR_OTHERS_ERROR;
    }
    need = ((index == 0) ? 2u : 0u)
           + (is_plc ? 10u : (is_rs485 ? 17u : 15u));
    if (!other_fits(rsp, need)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0) {
        *p++ = TYPE_array;
        *p++ = 1;
    }
    if (is_rs485 || src == ND_OBJ_SRC_IR_MODULE) {
        const uint8_t *nm = is_rs485 ? other_name_rs485 : other_name_ir;
        uint32_to_buf_lsb(is_rs485 ? 0x050a0302u : 0x050a0202u, p);
        memcpy(p + 4, nm, 4);
        p[8] = nm[4];
        p += 9;
    } else {
        uint16_to_buf_lsb(0x0302u, p);
        p[2] = 0;
        p += 3;
    }
    *p++ = TYPE_COMDCB;
    if (is_rs485) {
        *p++ = nd_mbase_Baut_rs485(nd_mb_mbase(ctx));
    } else if (is_plc) {
        *p++ = other_plc_baud(ctx);
    } else {
        *p++ = 2;
    }
    *p++ = 0x02;
    *p++ = 0x08;
    *p++ = 0x01;
    *p++ = 0x00;
    if (is_plc) {
        *p++ = 0;
    } else if (is_rs485) {
        *p++ = TYPE_enum;
        *p++ = 0;
    }
    return (int)(p - rsp->data);
}

static inline __attribute__((always_inline)) void other_swap4(uint8_t *dst, const uint8_t *src) { mem_swap_cpy(dst, (void *)(uintptr_t)src, 4); }

/* One CSD entry: legacy length 5, 9 and the 0xFF fallback for a display id
 * that does not resolve. */
static inline __attribute__((always_inline)) int other_csd_entry(uint8_t *p, uint16_t capacity, uint8_t *esam,
                           uint8_t len)
{
    uint8_t big = (len == 9);
    uint16_t need = big ? 15u : 10u;

    if (capacity < need) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_structure;
    *p++ = 2;
    *p++ = TYPE_CSD;
    if (big) {
        *p++ = 1;
        other_swap4(p, esam);
        p += 4;
        *p++ = 1;
        other_swap4(p, &esam[4]);
        p += 4;
        *p++ = TYPE_unsigned;
        *p++ = esam[8];
    } else {
        *p++ = 0;
        if (len == 5) {
            other_swap4(p, esam);
        } else {
            uint32_to_buf_lsb(0xFFFFFFFFu, p);
        }
        p += 4;
        *p++ = TYPE_unsigned;
        *p++ = (len == 5) ? esam[4] : 0xFF;
    }
    return (int)need;
}

static inline __attribute__((always_inline)) int other_display(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t oi,
                         uint8_t attr, uint8_t index)
{
    void *port = stategrid_resource_port(ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t esam[OTHER_ESAM_BUF] = { 0 };
    uint8_t *p = rsp->data;
    uint8_t is_auto = (uint8_t)(oi == 0xF300u);
    uint16_t base = is_auto ? (uint16_t)AutoDisplayList
                            : (uint16_t)KeyDisplayList;
    uint8_t num = is_auto ? nd_mbase_lcd_autodis_list_num(m)
                          : nd_mbase_lcd_keydis_list_num(m);
    unsigned int i;
    int n;

    if (attr == 0x02) {
        uint16_t first;
        uint16_t last;

        if (index > 99) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (index != 0) {
            first = (uint16_t)(index - 1);
            last = index;
        } else {
            if (!other_fits(rsp, 2)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            *p++ = TYPE_array;
            *p++ = num;
            first = 0;
            last = num;
        }
        for (i = first; i < last; i++) {
            uint16_t displayid = 0;

            nd_get_index_port(port, other_eeprom_addr((uint16_t)(base + i)),
                              (uint8_t *)&displayid, 2);
            n = other_csd_entry(
                p, (uint16_t)(rsp->capacity - (uint16_t)(p - rsp->data)),
                esam, display_id_to_oad(displayid, esam));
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
        keep = is_auto ? nd_mbase_lcd_autodis_keep_sec(m)
                       : nd_mbase_lcd_keydis_keep_sec(m);
        *p++ = TYPE_long_unsigned;
        uint16_to_buf_msb(keep, p);
        return 3;
    }
    if (attr == 0x04) {
        if (index > 2) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (index == 0) {
            if (!other_fits(rsp, 6)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            uint32_to_buf_lsb(0x00110202u, p);
            p[3] = num;
            uint16_to_buf_lsb(0x6311u, p + 4);
            return 6;
        }
        if (!other_fits(rsp, 2)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_unsigned;
        *p++ = (index == 1) ? num : 99;
        return 2;
    }
    return -DAR_OBJECT_NOT_EXIST;
}

static inline __attribute__((always_inline)) uint32_t other_minutes(uint32_t seconds)
{
    uint32_t q = seconds / 60u;

    return q + ((seconds - q * 60u) != 0u);
}

static uint32_t other_session_minutes(void *ctx, uint8_t client)
{
    uint32_t value = 0;

    if (nd_mb_get_valid(ctx)) {
        int32_t channel = nd_mb_get_current_connect_channel(ctx, client);

        if (channel >= 0 && channel < 4) {
            if (nd_mb_get_connect_status(ctx, (uint16_t)channel, client)) {
                value = (uint32_t)nd_mb_get_esam_connect_timeout(
                    ctx, (uint16_t)channel, client);
            }
        }
    }
    return other_minutes(value);
}

static inline __attribute__((always_inline)) uint8_t *other_put_dlu(uint8_t *p, uint32_t value)
{
    *p++ = TYPE_double_long_unsigned;
    uint32_to_buf_msb(value, p);
    return p + 4;
}

static inline __attribute__((always_inline)) int other_esam(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src,
                      const nd_dl698_object_req_t *req)
{
    void *port = stategrid_resource_port(ctx);
    uint8_t esam[OTHER_ESAM_BUF] = { 0 };
    uint8_t *p = rsp->data;
    uint8_t attr = get_OAD_Attribute(req->oad);
    uint8_t index = get_OAD_Index(req->oad);
    uint32_t value;
    uint8_t i;
    static const struct other_esam_row {
        uint16_t src;
        uint8_t attr;
        uint8_t tag;
        uint8_t payload;
        uint8_t cmd;
    } rows[] = {
        { ND_OBJ_SRC_ESAM_SERIAL, 0x02, TYPE_octet_string, 8, 0x02 },
        { ND_OBJ_SRC_ESAM_VERSION, 0x03, TYPE_octet_string, 5, 0x01 },
        { ND_OBJ_SRC_SESSION_TIMEOUT, 0x05, TYPE_double_long_unsigned, 4, 0x05 },
        { ND_OBJ_SRC_TERMINAL_ADDR, 0x12, TYPE_octet_string, 8, 0x11 },
        { ND_OBJ_SRC_BCAST_COUNTER, 0x13, TYPE_double_long_unsigned, 4, 0x12 },
        { ND_OBJ_SRC_TERM_SESSION_COUNTER, 0x14, TYPE_double_long_unsigned, 4, 0x13 },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_KEY_VER, 0x04, 0, 0, 0 },
        { ND_OBJ_SRC_SESSION_REMAINING, 0x06, 0, 0, 0 },
        { ND_OBJ_SRC_IR_AUTH_REMAINING, 0x0F, 0, 0, 0 },
        { ND_OBJ_SRC_SESSION_COUNTERS, 0x07, 0, 0, 0 },
        { ND_OBJ_SRC_PARAM_IR_AUTHEN_TIME, 0x0E, 0, 0, 0 },
        { ND_OBJ_SRC_AUTH_ON, 0x11, 0, 0, 0 },
        { ND_OBJ_SRC_TERM_SESSION_TIME, 0x15, 0, 0, 0 },
    };
    const struct other_esam_row *row = NULL;

    for (i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        if (rows[i].src == src) {
            row = &rows[i];
            break;
        }
    }
    if (row == NULL || attr != row->attr) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (row->tag != 0) {
        uint8_t prefix = (row->tag == TYPE_octet_string) ? 2u : 1u;

        if (!other_fits(rsp, (uint32_t)prefix + row->payload)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        read_esam_info(ctx, esam, sizeof(esam), row->cmd);
        *p++ = row->tag;
        if (prefix == 2) {
            *p++ = row->payload;
        }
        memcpy(p, esam, row->payload);
        return (int)(prefix + row->payload);
    }
    switch (src) {
    case ND_OBJ_SRC_PARAM_BEFOR_SET_KEY_VER:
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
    case ND_OBJ_SRC_SESSION_REMAINING:
    case ND_OBJ_SRC_IR_AUTH_REMAINING:
        if (!other_fits(rsp, 5)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (src == ND_OBJ_SRC_SESSION_REMAINING) {
            value = other_session_minutes(ctx, 0);
        } else {
            struct mbase_control_block_t *m = nd_mb_mbase(ctx);
            value = CA_TYPE_TER(req->ca)
                        ? nd_mbase_term_auth_timeout(m)
                        : nd_mbase_infrared_auth_timeout(m);
            value = other_minutes(value);
        }
        p = other_put_dlu(p, value);
        return (int)(p - rsp->data);
    case ND_OBJ_SRC_SESSION_COUNTERS:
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
        if (!other_fits(rsp, 5)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_double_long_unsigned;
        nd_get_index_port(port, other_eeprom_addr(IrAuthenTime), p, 4);
        return 5;
    case ND_OBJ_SRC_AUTH_ON:
        if (!other_fits(rsp, 2)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        read_esam_info(ctx, esam, sizeof(esam), 8);
        {
            struct mbase_control_block_t *m = nd_mb_mbase(ctx);
            nd_mbase_AuthOn(m) = esam[0];
            *p++ = TYPE_unsigned;
            *p++ = nd_mbase_AuthOn(m);
        }
        return 2;
    case ND_OBJ_SRC_TERM_SESSION_TIME:
        read_esam_info(ctx, esam, sizeof(esam), 0x14);
        if (index > 2) {
            return -DAR_OTHERS_ERROR;
        }
        if (!other_fits(rsp, (index == 0) ? 12u : 5u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (index == 2) {
            p = other_put_dlu(p, other_session_minutes(ctx, 1));
            return (int)(p - rsp->data);
        }
        if (index == 0) {
            *p++ = TYPE_structure;
            *p++ = 2;
        }
        *p++ = TYPE_double_long_unsigned;
        memcpy(p, esam, 4);
        p += 4;
        if (index == 0) {
            p = other_put_dlu(p, other_session_minutes(ctx, 1));
            return 10;
        }
        return 5;
    default:
        return -DAR_OBJECT_NOT_EXIST;
    }
}

static inline __attribute__((always_inline)) int other_security(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src,
                          uint8_t attr, uint8_t index, uint16_t oi)
{
    (void)oi;
    void *port = stategrid_resource_port(ctx);
    uint8_t exdata[SecurityMode_EXData_LEN] = { 0 };
    uint8_t *p = rsp->data;
    uint8_t count, i;
    uint32_t need;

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
    if (count > (SecurityMode_EXData_LEN - 1u) / 4u) {
        count = (uint8_t)((SecurityMode_EXData_LEN - 1u) / 4u);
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

static inline __attribute__((always_inline)) int other_special(void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src,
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
        memcpy(p, (const uint8_t *)nd_mbase_handler_code(nd_mb_mbase(ctx)), 4);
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
    {
        static const struct { uint8_t src; uint8_t family; } families[] = {
            { ND_OBJ_SRC_NAME, 0 },
            { ND_OBJ_SRC_RS485_MODULE, 1 }, { ND_OBJ_SRC_IR_MODULE, 1 },
            { ND_OBJ_SRC_PLC_MODULE, 1 }, { ND_OBJ_SRC_RELAY_OUT, 1 },
            { ND_OBJ_SRC_MUL_PORT, 1 },
            { ND_OBJ_SRC_AUTO_DISPLAY_LIST, 2 },
            { ND_OBJ_SRC_KEY_DISPLAY_LIST, 2 },
            { ND_OBJ_SRC_AUTO_DISPLAY_KEEP_SEC, 2 },
            { ND_OBJ_SRC_KEY_DISPLAY_KEEP_SEC, 2 },
            { ND_OBJ_SRC_DISPLAY_COUNTS, 2 },
            { ND_OBJ_SRC_ESAM_SERIAL, 3 }, { ND_OBJ_SRC_ESAM_VERSION, 3 },
            { ND_OBJ_SRC_PARAM_BEFOR_SET_KEY_VER, 3 },
            { ND_OBJ_SRC_SESSION_TIMEOUT, 3 },
            { ND_OBJ_SRC_SESSION_REMAINING, 3 },
            { ND_OBJ_SRC_SESSION_COUNTERS, 3 },
            { ND_OBJ_SRC_PARAM_IR_AUTHEN_TIME, 3 },
            { ND_OBJ_SRC_IR_AUTH_REMAINING, 3 },
            { ND_OBJ_SRC_AUTH_ON, 3 }, { ND_OBJ_SRC_TERMINAL_ADDR, 3 },
            { ND_OBJ_SRC_BCAST_COUNTER, 3 },
            { ND_OBJ_SRC_TERM_SESSION_COUNTER, 3 },
            { ND_OBJ_SRC_TERM_SESSION_TIME, 3 },
            { ND_OBJ_SRC_PARAM_SECURITY_MODE, 4 },
            { ND_OBJ_SRC_PARAM_SECURITY_EXDATA, 4 },
            { ND_OBJ_SRC_PARAM_METERWR645_LIST, 5 },
            { ND_OBJ_SRC_MBASE_HANDLER_CODE, 5 },
            { ND_OBJ_SRC_RESET_INFO, 5 },
        };
        uint8_t family = 0xFF;
        for (unsigned int i = 0; i < sizeof(families) / sizeof(families[0]); i++) {
            if (families[i].src == row->src_a) {
                family = families[i].family;
                break;
            }
        }
        if (family == 0) {
            return other_name(rsp, oi);
        }
        if (attr == 0x01u && family <= 4u) {
            return other_name(rsp, oi);
        }
        switch (family) {
        case 1: return other_comm(ctx, rsp, row->src_a, attr, index, oi);
        case 2: return other_display(ctx, rsp, oi, attr, index);
        case 3: return other_esam(ctx, rsp, row->src_a, req);
        case 4: return other_security(ctx, rsp, row->src_a, attr, index, oi);
        case 5: return other_special(ctx, rsp, row->src_a, attr, index);
        default: return -row->dar;
        }
    }
}
