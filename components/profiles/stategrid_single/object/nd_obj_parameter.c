#include <string.h>
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/protocol/dl698/nd698_types.h"
#include "domains/power_control/tariff/tariff.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

int general_get_4_para(void *ctx, uint32_t id, uint8_t *buf);

typedef struct {
    uint8_t src;
    uint8_t len;
    uint16_t index;
} param_item_t;

typedef struct {
    uint16_t id;
    uint8_t tag;
    uint8_t len;
    uint16_t index;
} param_get4300_item_t;

/* Table initializer order is { src, index, len }, so keep struct order matching. */
#undef param_item_t
typedef struct {
    uint16_t src;
    uint16_t index;
    uint8_t len;
} param_item_t_tbl;
#define param_item_t param_item_t_tbl
#include "nd_obj_parameter_tables.inc"
#undef param_item_t

static const param_item_t_tbl *param_item_find(uint16_t src)
{
    for (uint8_t i = 0u; i < ND_OBJ_PARAM_ITEM_COUNT; i++) {
        if (param_items[i].src == src) {
            return &param_items[i];
        }
    }
    return NULL;
}

static int param_read(void *ctx, uint16_t src, uint16_t off, uint8_t *buf,
                      uint16_t size)
{
    const param_item_t_tbl *item = param_item_find(src);
    if (item == NULL) {
        return -1;
    }
    return sg_param_read(stategrid_resource_port((stategrid_context_t *)ctx),
                         (uint16_t)(item->index + off), buf, size);
}

static uint8_t param_read_u8(void *ctx, uint16_t src, uint16_t off,
                             uint8_t max_value)
{
    uint8_t value = max_value;
    param_read(ctx, src, off, &value, 1u);
    return value > max_value ? max_value : value;
}

static uint8_t *param_put_unsigned_fields(uint8_t *p, const uint8_t *vals,
                                          uint8_t count)
{
    *p++ = TYPE_structure;
    *p++ = count;
    for (uint8_t i = 0u; i < count; i++) {
        *p++ = TYPE_unsigned;
        *p++ = vals[i];
    }
    return p;
}

static int param_item_read(
    void *ctx, const nd_obj_row_t *row, nd_dl698_object_rsp_t *rsp)
{
    const param_item_t_tbl *item = param_item_find(row->src_a);
    if (item == NULL) {
        return -row->dar;
    }
    if (rsp->capacity < item->len) {
        return -DAR_BUFFER_OVERFLOW;
    }
    sg_param_read(stategrid_resource_port((stategrid_context_t *)ctx),
                  item->index, rsp->data, item->len);
    return item->len;
}

typedef struct {
    uint8_t num_off;
    uint8_t max_num;
    uint8_t elem_len;
    uint8_t fields;
    uint8_t tag;
    uint8_t read_len;
} param_rows_t;

static __attribute__((noinline)) int param_rows(
    void *ctx, nd_dl698_object_rsp_t *rsp, uint8_t index,
    const param_rows_t *def, uint16_t src)
{
    uint8_t temp[6];
    uint8_t *p = rsp->data;
    uint8_t first, count;

    if (index > def->max_num) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (index == 0u) {
        uint8_t num = def->num_off != 0xFFu
                          ? param_read_u8(ctx, ND_OBJ_SRC_SEASONDAY_PARA,
                                          def->num_off, def->max_num)
                          : def->max_num;
        if ((uint32_t)rsp->capacity < 2u + (uint32_t)num * def->elem_len) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = def->tag;
        *p++ = num;
        first = 0u;
        count = num;
    } else {
        if (rsp->capacity < def->elem_len) {
            return -DAR_BUFFER_OVERFLOW;
        }
        first = (uint8_t)(index - 1u);
        count = 1u;
    }
    for (uint8_t i = 0u; i < count; i++) {
        param_read(ctx, src, (uint16_t)(first + i), temp, def->read_len);
        if (def->fields == 0u) {
            *p++ = TYPE_unsigned;
            *p++ = temp[0];
        } else if (def->fields == 1u) {
            *p++ = TYPE_structure;
            *p++ = 2u;
            *p++ = TYPE_date;
            memcpy(p, temp, 5u);
            p += 5;
            *p++ = TYPE_unsigned;
            *p++ = temp[5];
        } else {
            p = param_put_unsigned_fields(p, temp, def->fields);
        }
    }
    return (int)(p - rsp->data);
}

static int param_snapshot(
    void *ctx, nd_dl698_object_rsp_t *rsp, uint16_t src, uint16_t len,
    uint8_t validate)
{
    if (rsp->capacity < len) {
        return -DAR_BUFFER_OVERFLOW;
    }
    int rc = param_read(ctx, src, 0u, rsp->data, len);
    if (validate && (rc < 0 || rsp->data[1] > ND_TARIFF_MAX_SEASONS
                     || rsp->data[0] != TYPE_array)) {
        rsp->data[0] = 0u;
    }
    return (int)len;
}

static void param_connect_channel(const nd_dl698_object_req_t *req,
                                  uint8_t *channel, uint8_t *client)
{
    *channel = (req != NULL && req->channel < FR_698_CHL_NUM) ? req->channel : 0u;
    *client = (req != NULL && CA_TYPE_TER(req->ca)) ? 1u : 0u;
}

static stg698_connect_t param_connect_current(
    void *ctx, const nd_dl698_object_req_t *req)
{
    uint8_t channel, client;
    param_connect_channel(req, &channel, &client);
    if (nd_mbase_connect_timeout(nd_mb_mbase(ctx))[channel][client] != 0u) {
        return nd_sg_profile_connect((stategrid_context_t *)ctx);
    }
    return stategrid_698_default_connect(channel);
}

static __attribute__((noinline)) uint8_t *param_4300_put(
    void *port, uint8_t *p, const param_get4300_item_t *item)
{
    *p++ = item->tag;
    if (item->tag == TYPE_visible_string) {
        *p++ = item->len;
    }
    sg_param_read(port, item->index, p, item->len);
    return p + item->len;
}

static __attribute__((noinline)) int param_get4300(
    void *ctx, const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    static const param_get4300_item_t k_desc = {
        0x0200u, TYPE_visible_string, 32u, Device_descriptor
    };
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    uint16_t idl = (uint16_t)req->oad;
    uint8_t *p = rsp->data;
    const param_get4300_item_t *item = (idl == 0x0200u) ? &k_desc : NULL;

    for (uint8_t i = 0u; i < ND_OBJ_PARAM_4300_ITEM_COUNT && item == NULL; i++) {
        if (param_get4300_items[i].id == idl) {
            item = &param_get4300_items[i];
        }
    }
    if (item != NULL) {
        uint16_t need = (uint16_t)(1u + item->len
                                   + (item->tag == TYPE_visible_string));
        return rsp->capacity < need ? -DAR_BUFFER_OVERFLOW
                                    : (int)(param_4300_put(port, p, item) - p);
    }
    if (idl == 0x0300u) {
        if (rsp->capacity < 2u) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 6u;
        for (uint8_t i = 0u; i < 6u; i++) {
            item = &param_get4300_items[i];
            if ((uint32_t)(p - rsp->data) + 2u + item->len > rsp->capacity) {
                return -DAR_BUFFER_OVERFLOW;
            }
            p = param_4300_put(port, p, item);
        }
        return (int)(p - rsp->data);
    }
    if (idl == 0x0500u) {
        if (rsp->capacity < 2u) {
            return -DAR_BUFFER_OVERFLOW;
        }
        p[0] = TYPE_array;
        p[1] = 0u;
        return 2;
    }
    if ((idl & 0xFF00u) == 0x0600u) {
        uint8_t temp[76];
        uint8_t index = (uint8_t)req->oad;
        sg_param_read(port, Protocol_List, temp, 76u);
        uint8_t count = temp[0];
        if (index > count || count > 3u) {
            return -DAR_OTHERS_ERROR;
        }
        uint8_t first = index == 0u ? 0u : (uint8_t)(index - 1u);
        uint8_t n = index == 0u ? count : 1u;
        uint16_t total = index == 0u ? 2u : 1u;
        uint8_t *entry = &temp[1u + first * 25u];
        for (uint8_t i = 0u; i < n; i++, entry += 25) {
            if (entry[0] >= 25u) {
                return -DAR_OTHERS_ERROR;
            }
            total = (uint16_t)(total + 2u + entry[0]);
        }
        if (rsp->capacity < total) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (index == 0u) {
            *p++ = TYPE_array;
            *p++ = count;
        }
        entry = &temp[1u + first * 25u];
        for (uint8_t i = 0u; i < n; i++, entry += 25) {
            uint8_t len = (uint8_t)(entry[0] + 1u);
            *p++ = TYPE_visible_string;
            memcpy(p, entry, len);
            p += len;
        }
        return (int)(p - rsp->data);
    }
    if (idl == 0x0A00u) {
        uint8_t temp[13];
        uint8_t num = sg_param_read(port, Report_channel, temp, 13u) < 0 ? 0u : temp[0];
        if (num > 3u) {
            num = 3u;
        }
        if ((uint32_t)rsp->capacity < 2u + (uint32_t)num * 5u) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = num;
        for (uint8_t i = 0u; i < num; i++) {
            *p++ = TYPE_OAD;
            mem_swap_cpy(p, &temp[1u + i * 4u], 4u);
            p += 4;
        }
        return (int)(p - rsp->data);
    }
    return -DAR_HARDWARE_INVALID;
}

int nd_obj_get_parameter(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    static const struct {
        uint8_t src;
        uint8_t kind;
    } k_map[] = {
        { ND_OBJ_SRC_NAME, 0 }, { ND_OBJ_SRC_RTC, 1 },
        { ND_OBJ_SRC_LIMIT_T_MIN, 2 }, { ND_OBJ_SRC_LIMIT_T_MAX, 2 },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_TIME, 3 },
        { ND_OBJ_SRC_PARAM_AFTER_SET_TIME, 3 },
        { ND_OBJ_SRC_MBASE_TSA, 4 }, { ND_OBJ_SRC_MBASE_METER_NO, 4 },
        { ND_OBJ_SRC_PARAM_LOCATION1, 5 }, { ND_OBJ_SRC_PARAM_LOCATION2, 5 },
        { ND_OBJ_SRC_PARAM_LOCATION3, 5 },
        { ND_OBJ_SRC_LCD_STRUCT, 6 },
        { ND_OBJ_SRC_LCD_POWERON_ALL_DIS_TIME, 6 },
        { ND_OBJ_SRC_LCD_BACKLIGHT_KEY_TIME, 6 },
        { ND_OBJ_SRC_LCD_CHECKDIS_KEEP_SEC, 6 },
        { ND_OBJ_SRC_LCD_NOPOWER_KEY_KEEP_SEC, 6 },
        { ND_OBJ_SRC_ENERGY_POINT, 6 }, { ND_OBJ_SRC_POWER_POINT, 6 },
        { ND_OBJ_SRC_LCD_12_MEAN, 6 },
        { ND_OBJ_SRC_SEASONDAY_PARA, 7 }, { ND_OBJ_SRC_HOLIDAY_TABLE, 8 },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_SEASON, 9 },
        { ND_OBJ_SRC_SEASON_TABLE0, 9 }, { ND_OBJ_SRC_SEASON_TABLE1, 9 },
        { ND_OBJ_SRC_DAY_TABLE00, 10 }, { ND_OBJ_SRC_DAY_TABLE10, 10 },
        { ND_OBJ_SRC_PARAM_4013_22, 11 }, { ND_OBJ_SRC_PARAM_4112_22, 11 },
        { ND_OBJ_SRC_MBASE_ACTIVE_ENERGY_CAL_WORD, 12 },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_BALANCE, 13 },
        { ND_OBJ_SRC_BALANCE_TIME, 13 }, { ND_OBJ_SRC_GET4300_PARA, 14 },
        { ND_OBJ_SRC_CONNECT, 15 }, { ND_OBJ_SRC_CONNECT_PRO_VER, 15 },
        { ND_OBJ_SRC_CONNECT_CLIENT_APDU, 15 },
        { ND_OBJ_SRC_CONNECT_CONFORMANCE, 15 },
        { ND_OBJ_SRC_CONNECT_FUNCTION, 15 }, { ND_OBJ_SRC_CONNECT_TIMEOUT, 15 },
        { ND_OBJ_SRC_CONNECT_ELEMENT7, 15 },
        { ND_OBJ_SRC_CLIENT_ADDR, 16 }, { ND_OBJ_SRC_CONNECT_MODE, 17 },
    };
    static const param_rows_t k_rows[4] = {
        { 0xFF, 5, 2, 0, TYPE_structure, 1 },
        { 4, ND_TARIFF_MAX_HOLIDAYS, 10, 1, TYPE_array, 6 },
        { 0, ND_TARIFF_MAX_SEASONS, 8, 3, TYPE_array, 3 },
        { 0xFF, 3, 6, 2, TYPE_array, 2 },
    };
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t *p = rsp->data;
    uint8_t kind = 0xFFu;

    if (m == NULL) {
        return -DAR_OTHERS_ERROR;
    }
    for (uint8_t i = 0u; i < sizeof(k_map) / sizeof(k_map[0]); i++) {
        if (k_map[i].src == row->src_a) {
            kind = k_map[i].kind;
            break;
        }
    }
    switch (kind) {
    case 0:
        return rsp->capacity < 4u ? -DAR_BUFFER_OVERFLOW
                                  : (int)stategrid_698_logic_name(p, req->oid);
    case 1:
    case 3: {
        if (rsp->capacity < 8u) {
            return -DAR_BUFFER_OVERFLOW;
        }
        p[0] = TYPE_date_time_s;
        if (kind == 1u) {
            uint8_t temp[7];
            rtc_get_from_tm(ctx, temp);
            mem_swap_cpy(p + 1, temp, 7u);
        } else {
            param_read(ctx, row->src_a, 0u, p + 1, 7u);
        }
        return 8;
    }
    case 2: {
        if (row->index > 2u) {
            return -row->dar;
        }
        if (rsp->capacity < (row->index == 0u ? 8u : 3u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (row->index == 0u) {
            *p++ = TYPE_structure;
            *p++ = 2u;
        }
        for (uint8_t i = 0u; i < 2u; i++) {
            if (row->index == (uint8_t)(2u - i)) {
                continue;
            }
            *p++ = TYPE_long_unsigned;
            p += uint16_to_buf_msb(i == 0u ? nd_mbase_Limit_T_Min(m)
                                           : nd_mbase_Limit_T_Max(m), p);
        }
        return (int)(p - rsp->data);
    }
    case 4:
        if (rsp->capacity < 8u) {
            return -DAR_BUFFER_OVERFLOW;
        }
        p[0] = TYPE_octet_string;
        p[1] = 6u;
        if (row->src_a == ND_OBJ_SRC_MBASE_TSA) {
            mem_swap_cpy(p + 2, nd_mbase_tsa(m), 6u);
        } else {
            memcpy(p + 2, nd_mbase_meterNo(m), 6u);
        }
        return 8;
    case 5:
        if (row->index == 0u) {
            void *port = stategrid_resource_port((stategrid_context_t *)ctx);
            if (rsp->capacity < 27u) {
                return -DAR_BUFFER_OVERFLOW;
            }
            *p++ = TYPE_structure;
            *p++ = 3u;
            for (uint8_t i = 0u; i < 3u; i++) {
                const param_item_t_tbl *it = &param_items[i + 2u];
                sg_param_read(port, it->index, p, it->len);
                p += it->len;
            }
            return (int)(p - rsp->data);
        }
        return row->index > 3u ? -row->dar : param_item_read(ctx, row, rsp);
    case 6: {
        static const uint16_t k_lcd[7] = {
            (uint16_t)nd_mbase_offset_lcd_poweron_all_dis_time(),
            (uint16_t)(nd_mbase_offset_backlight_key_time() | 0x8000u),
            (uint16_t)(nd_mbase_offset_lcd_checkdis_keep_sec() | 0x8000u),
            (uint16_t)(nd_mbase_offset_lcd_nopower_key_keep_sec() | 0x8000u),
            (uint16_t)nd_mbase_offset_energy_point(),
            (uint16_t)nd_mbase_offset_power_point(),
            (uint16_t)nd_mbase_offset_lcd_12_mean(),
        };
        if (row->index > 7u) {
            return -row->dar;
        }
        uint8_t first = row->index == 0u ? 0u : (uint8_t)(row->index - 1u);
        uint8_t count = row->index == 0u ? 7u : 1u;
        uint16_t need = row->index == 0u ? 19u : (uint16_t)(2u + (k_lcd[first] >> 15));
        if (rsp->capacity < need) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (row->index == 0u) {
            *p++ = TYPE_structure;
            *p++ = 7u;
        }
        for (uint8_t i = 0u; i < count; i++) {
            uint16_t desc = k_lcd[first + i];
            uint8_t is2 = (uint8_t)(desc >> 15);
            uint8_t len = (uint8_t)(1u + is2);
            *p++ = is2 ? TYPE_long_unsigned : TYPE_unsigned;
            mem_swap_cpy(p, (uint8_t *)m + (desc & 0x7FFFu), len);
            p += len;
        }
        return (int)(p - rsp->data);
    }
    case 7:
        return param_rows(ctx, rsp, (uint8_t)req->oad, &k_rows[0],
                          ND_OBJ_SRC_SEASONDAY_PARA);
    case 8:
        return param_rows(ctx, rsp, (uint8_t)req->oad, &k_rows[1],
                          ND_OBJ_SRC_HOLIDAY_TABLE);
    case 9: {
        if (req->oad == 0x40152200u) {
            return param_snapshot(ctx, rsp, ND_OBJ_SRC_PARAM_BEFOR_SET_SEASON,
                                  114u, 1u);
        }
        uint16_t base = row->src_a == ND_OBJ_SRC_PARAM_BEFOR_SET_SEASON
                            ? (req->oid == 0x4015u ? ND_OBJ_SRC_SEASON_TABLE1
                                                   : ND_OBJ_SRC_SEASON_TABLE0)
                            : row->src_a;
        return param_rows(ctx, rsp, row->index, &k_rows[2], base);
    }
    case 10: {
        uint8_t temp[ND_TARIFF_MAX_PERIODS * 3];
        uint8_t index = (uint8_t)req->oad;
        if (index > ND_TARIFF_MAX_DAY_TABLES) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        uint8_t wrap = (uint8_t)(index == 0u);
        uint8_t tables = wrap ? param_read_u8(ctx, ND_OBJ_SRC_SEASONDAY_PARA,
                                              1u, ND_TARIFF_MAX_DAY_TABLES)
                              : 1u;
        uint8_t per = param_read_u8(ctx, ND_OBJ_SRC_SEASONDAY_PARA, 2u,
                                    ND_TARIFF_MAX_PERIODS);
        uint16_t total = (uint16_t)(2u + (uint16_t)tables
                                         * ((wrap ? 2u : 0u) + (uint16_t)per * 8u));
        if (rsp->capacity < total) {
            return -DAR_BUFFER_OVERFLOW;
        }
        uint16_t start = wrap ? 0u : (uint16_t)(index - 1u);
        *p++ = TYPE_array;
        *p++ = wrap ? tables : per;
        for (uint8_t j = 0u; j < tables; j++) {
            if (wrap) {
                *p++ = TYPE_array;
                *p++ = per;
            }
            param_read(ctx, row->src_a, (uint16_t)(start + j), temp,
                       (uint16_t)(per * 3u));
            for (uint8_t i = 0u; i < per; i++) {
                p = param_put_unsigned_fields(p, &temp[i * 3u], 3u);
            }
        }
        return (int)(p - rsp->data);
    }
    case 11:
        return param_item_read(ctx, row, rsp);
    case 12:
        if (rsp->capacity < 3u) {
            return -DAR_BUFFER_OVERFLOW;
        }
        p[0] = 0x04u;
        p[1] = 0x08u;
        p[2] = nd_mbase_active_energy_cal_word(m);
        return 3;
    case 13:
        if (req->oad == 0x41162200u) {
            return param_snapshot(ctx, rsp, ND_OBJ_SRC_PARAM_BEFOR_SET_BALANCE,
                                  20u, 0u);
        }
        return param_rows(ctx, rsp, row->index, &k_rows[3],
                          ND_OBJ_SRC_BALANCE_TIME);
    case 14:
        return param_get4300(ctx, req, rsp);
    case 15: {
        static const uint8_t k_elen[7] = { 3, 3, 3, 3, 10, 19, 5 };
        uint8_t first = 0u, count = 7u;
        uint16_t need = 48u;
        if (row->index != 0u) {
            if (row->index > 7u) {
                return -DAR_OBJECT_UNDEF;
            }
            first = (uint8_t)(row->index - 1u);
            count = 1u;
            need = k_elen[first];
        }
        if (rsp->capacity < need) {
            return -DAR_BUFFER_OVERFLOW;
        }
        stg698_connect_t c = param_connect_current(ctx, req);
        if (row->index == 0u) {
            *p++ = TYPE_structure;
            *p++ = 7u;
        }
        for (uint8_t i = 0u; i < count; i++) {
            uint8_t el = (uint8_t)(first + i);
            if (el <= 3u) {
                *p++ = TYPE_long_unsigned;
                p += uint16_to_buf_msb(el == 0u ? c.pro_ver : c.client_apdu_size, p);
            } else if (el == 4u) {
                *p++ = TYPE_bit_string;
                *p++ = 0x40u;
                memcpy(p, c.protocal_conformance, 8u);
                p += 8;
            } else if (el == 5u) {
                *p++ = TYPE_bit_string;
                *p++ = 0x81u;
                *p++ = 0x80u;
                memcpy(p, c.function_conformance, 16u);
                p += 16;
            } else if (el == 6u) {
                *p++ = TYPE_double_long_unsigned;
                p += uint32_to_buf_msb(c.connect_time, p);
            }
        }
        return (int)(p - rsp->data);
    }
    case 16:
    case 17: {
        if (rsp->capacity < 2u) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (kind == 16u) {
            uint8_t channel, client;
            param_connect_channel(req, &channel, &client);
            p[0] = TYPE_unsigned;
            p[1] = nd_mbase_connect_timeout(m)[channel][client] != 0u
                       ? nd_mbase_clientaddr(m)[channel] : 0u;
        } else {
            stg698_connect_t c = param_connect_current(ctx, req);
            p[0] = TYPE_enum;
            p[1] = c.connect_mode > 3u ? 0u : c.connect_mode;
        }
        return 2;
    }
    default:
        return -row->dar;
    }
}

int nd_obj_get_parameter_general(void *ctx, const nd_obj_row_t *row,
                                 const nd_dl698_object_req_t *req,
                                 nd_dl698_object_rsp_t *rsp)
{
    (void)row;
    int r = general_get_4_para(ctx, req->oad, rsp->data);
    return r == -1 ? -DAR_OBJECT_NOT_EXIST : r;
}
