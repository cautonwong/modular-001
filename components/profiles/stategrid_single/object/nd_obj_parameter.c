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
/* Parameter GET family, moved from GET_4_Parameter. The catalog row selects
 * the source; this file owns the encoding and the parameter-store access.
 *
 * The store ids and lengths below are the GET subset of the legacy
 * parameter_item table (tools/objcat/dl698_parameter.csv, 324 rows). The
 * ids stay the app/port.h symbols; only the rows this family reads move. */
typedef struct {
    uint16_t src;
    uint16_t index;
    uint8_t len;
} param_item_t;
/* Device-info sub-objects of OI 0x4300 (legacy get4300_table). The low 16
 * OAD bits select the row; tag and length describe the wire shape. */
typedef struct {
    uint16_t id;
    uint8_t tag;
    uint8_t len;
    uint16_t index;
} param_get4300_item_t;
#include "nd_obj_parameter_tables.inc"
typedef int (*param_handler_t)(void *ctx, const nd_obj_row_t *row,
                               const nd_dl698_object_req_t *req,
                               nd_dl698_object_rsp_t *rsp);
#define param_addr(index) (((uint32_t)DEV_EEPROM << 24) | \
                        ((uint32_t)mbase_block_parameter << 16) | \
                        (uint32_t)(index))
static const param_item_t *param_item_find(uint16_t src)
{
    unsigned int i;
    for (i = 0; i < sizeof(param_items) / sizeof(param_items[0]); i++) {
        if (param_items[i].src == src) {
            return &param_items[i];
        }
    }
    return NULL;
}
/* offset is an item offset inside the parameter row, matching the legacy
 * index + n addressing the block hook turns into n * len. */
static int param_read(void *ctx, uint32_t key, uint8_t *buf, uint16_t size)
{
    const param_item_t *item = param_item_find((uint16_t)(key >> 16));
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);
    if (item == NULL) {
        return -1;
    }
    return nd_get_index_port(port,
                             param_addr((uint16_t)(item->index
                                                   + (uint16_t)key)),
                             buf, size);
}
static inline __attribute__((always_inline)) uint8_t *put_be16(uint8_t *p, uint16_t value)
{
    uint16_to_buf_msb(value, p);
    return p + 2;
}
static uint8_t *param_put_unsigned_fields(uint8_t *p, const uint8_t *vals,
                                           unsigned int count)
{
    *p++ = TYPE_structure;
    *p++ = count;
    for (unsigned int i = 0; i < count; i++) {
        *p++ = TYPE_unsigned;
        *p++ = vals[i];
    }
    return p;
}
static inline __attribute__((always_inline)) int param_logic_name(void *ctx, const nd_obj_row_t *row,
                            const nd_dl698_object_req_t *req,
                            nd_dl698_object_rsp_t *rsp)
{
    (void)ctx;
    (void)row;
    if (rsp->capacity < 4) {
        return -DAR_BUFFER_OVERFLOW;
    }
    return stategrid_698_logic_name(rsp->data, req->oid);
}
static inline __attribute__((always_inline)) int param_rtc(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    uint8_t temp[7];
    (void)row;
    (void)req;
    uint8_t *p = rsp->data;
    if (rsp->capacity < 8) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_date_time_s;
    rtc_get_from_tm(ctx, temp);
    mem_swap_cpy(p, temp, 7);
    p += 7;
    return (int)(p - rsp->data);
}
static inline __attribute__((always_inline)) int param_limit(void *ctx, const nd_obj_row_t *row,
                       const nd_dl698_object_req_t *req,
                       nd_dl698_object_rsp_t *rsp)
{
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t *p = rsp->data;
    (void)req;
    if (row->index > 2) {
        return -row->dar;
    }
    if (rsp->capacity < ((row->index == 0) ? 8u : 3u)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (row->index == 0) {
        *p++ = TYPE_structure;
        *p++ = 2;
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_Limit_T_Min(m));
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_Limit_T_Max(m));
    } else {
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, (row->index == 2) ? nd_mbase_Limit_T_Max(m)
                                          : nd_mbase_Limit_T_Min(m));
    }
    return (int)(p - rsp->data);
}
static inline __attribute__((always_inline)) int param_before_after_time(void *ctx, const nd_obj_row_t *row,
                                   const nd_dl698_object_req_t *req,
                                   nd_dl698_object_rsp_t *rsp)
{
    (void)req;
    if (rsp->capacity < 8) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = TYPE_date_time_s;
    param_read(ctx, ((uint32_t)(row->src_a) << 16) | (uint32_t)(0),
               &rsp->data[1], 7);
    return 8;
}
static inline __attribute__((always_inline)) int param_item_read(
    void *ctx, const nd_obj_row_t *row, const nd_dl698_object_req_t *req,
    nd_dl698_object_rsp_t *rsp)
{
    const param_item_t *item = param_item_find(row->src_a);
    (void)req;
    if (item == NULL) {
        return -row->dar;
    }
    if (rsp->capacity < item->len) {
        return -DAR_BUFFER_OVERFLOW;
    }
    param_read(ctx, ((uint32_t)(row->src_a) << 16) | (uint32_t)(0), rsp->data, item->len);
    return item->len;
}
static inline __attribute__((always_inline)) int param_location(void *ctx, const nd_obj_row_t *row,
                          const nd_dl698_object_req_t *req,
                          nd_dl698_object_rsp_t *rsp)
{
    static const struct {
        uint16_t src;
        uint8_t len;
    } fields[3] = {
        { ND_OBJ_SRC_PARAM_LOCATION1, 10 },
        { ND_OBJ_SRC_PARAM_LOCATION2, 10 },
        { ND_OBJ_SRC_PARAM_LOCATION3, 5 },
    };
    uint8_t *p = rsp->data;
    if (row->index == 0) {
        if (rsp->capacity < 27) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 3;
        for (unsigned int i = 0; i < 3; i++) {
            param_read(ctx, ((uint32_t)(fields[i].src) << 16), p,
                       fields[i].len);
            p += fields[i].len;
        }
        return (int)(p - rsp->data);
    }
    if (row->index > 3) {
        return -row->dar;
    }
    return param_item_read(ctx, row, req, rsp);
}
static inline __attribute__((always_inline)) int param_lcd(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    (void)req;
    typedef struct {
        uint16_t off;
        uint8_t len;
        uint8_t tag;
    } lcd_field_t;
    static const lcd_field_t fields[7] = {
        { (uint16_t)nd_mbase_offset_lcd_poweron_all_dis_time(), 1, TYPE_unsigned },
        { (uint16_t)nd_mbase_offset_backlight_key_time(), 2, TYPE_long_unsigned },
        { (uint16_t)nd_mbase_offset_lcd_checkdis_keep_sec(), 2, TYPE_long_unsigned },
        { (uint16_t)nd_mbase_offset_lcd_nopower_key_keep_sec(), 2, TYPE_long_unsigned },
        { (uint16_t)nd_mbase_offset_energy_point(), 1, TYPE_unsigned },
        { (uint16_t)nd_mbase_offset_power_point(), 1, TYPE_unsigned },
        { (uint16_t)nd_mbase_offset_lcd_12_mean(), 1, TYPE_unsigned },
    };
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t *p = rsp->data;
    uint8_t first;
    uint8_t count;
    unsigned int i;
    if (row->index > 7) {
        return -row->dar;
    }
    if (row->index == 0) {
        if (rsp->capacity < 19) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 7;
        first = 0;
        count = 7;
    } else {
        first = (uint8_t)(row->index - 1);
        if (rsp->capacity < (uint16_t)(1u + fields[first].len)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        count = 1;
    }
    for (i = 0; i < count; i++) {
        const lcd_field_t *f = &fields[first + i];
        const uint8_t *src = (const uint8_t *)m + f->off;
        *p++ = f->tag;
        if (f->len == 1u) {
            *p++ = src[0];
        } else {
            p[0] = src[1];
            p[1] = src[0];
            p += 2;
        }
    }
    return (int)(p - rsp->data);
}
typedef struct {
    uint8_t num_off;
    uint8_t max_num;
    uint8_t elem_len;
    uint8_t fields;
    uint8_t tag;
    uint8_t read_len;
} param_rows_t;
static __attribute__((noinline)) int param_rows(void *ctx,
                                                nd_dl698_object_rsp_t *rsp,
                                                uint8_t index,
                                                const param_rows_t *def,
                                                uint16_t src)
{
    uint8_t temp[6];
    uint8_t *p = rsp->data;
    uint8_t num;
    uint8_t first;
    uint8_t count;
    uint8_t read_len;
    unsigned int i;
    if (index > def->max_num) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (index == 0) {
        num = def->max_num;
        if (def->num_off != 0xFFu) {
            param_read(ctx, ((uint32_t)(ND_OBJ_SRC_SEASONDAY_PARA) << 16) | (uint32_t)(def->num_off), &num, 1);
            if (num > def->max_num) {
                num = def->max_num;
            }
        }
        if ((uint32_t)rsp->capacity < 2u + (uint32_t)num * def->elem_len) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = def->tag;
        *p++ = num;
        first = 0;
        count = num;
    } else {
        if (rsp->capacity < def->elem_len) {
            return -DAR_BUFFER_OVERFLOW;
        }
        first = (uint8_t)(index - 1);
        count = 1;
    }
    read_len = def->read_len;
    for (i = 0; i < count; i++) {
        param_read(ctx, ((uint32_t)(src) << 16) | (uint32_t)((uint16_t)(first + i)), temp, read_len);
        if (def->fields == 0) {
            *p++ = TYPE_unsigned;
            *p++ = temp[0];
        } else if (def->fields == 1) {
            *p++ = TYPE_structure;
            *p++ = 2;
            *p++ = TYPE_date;
            memcpy(p, temp, 5);
            p += 5;
            *p++ = TYPE_unsigned;
            *p++ = temp[5];
        } else {
            p = param_put_unsigned_fields(p, temp, def->fields);
        }
    }
    return (int)(p - rsp->data);
}
static inline __attribute__((always_inline)) int param_seasonday(void *ctx, const nd_obj_row_t *row,
                           const nd_dl698_object_req_t *req,
                           nd_dl698_object_rsp_t *rsp)
{
    static const param_rows_t def = { 0xFF, 5, 2, 0, TYPE_structure, 1 };
    (void)row;
    return param_rows(ctx, rsp, (uint8_t)(req->oad & 0xFF), &def,
                      ND_OBJ_SRC_SEASONDAY_PARA);
}
static inline __attribute__((always_inline)) int param_holiday(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    static const param_rows_t def = {
        4, ND_TARIFF_MAX_HOLIDAYS, 10, 1, TYPE_array, 6
    };
    (void)row;
    return param_rows(ctx, rsp, (uint8_t)(req->oad & 0xFF), &def,
                      ND_OBJ_SRC_HOLIDAY_TABLE);
}
static inline __attribute__((always_inline)) int param_season(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    static const param_rows_t def = {
        0, ND_TARIFF_MAX_SEASONS, 8, 3, TYPE_array, 3
    };
    uint16_t base;
    /* 0x40152200 is the programming-event snapshot: an opaque block, and
     * the legacy answers 114 bytes even when the block header is invalid. */
    if (req->oad == 0x40152200u) {
        if (rsp->capacity < 114) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (param_read(ctx, ((uint32_t)(ND_OBJ_SRC_PARAM_BEFOR_SET_SEASON) << 16) | (uint32_t)(0),
                       rsp->data, 114) < 0
            || rsp->data[1] > ND_TARIFF_MAX_SEASONS
            || rsp->data[0] != TYPE_array) {
            rsp->data[0] = 0;
        }
        return 114;
    }
    if (row->src_a == ND_OBJ_SRC_PARAM_BEFOR_SET_SEASON) {
        base = (req->oid == 0x4015) ? ND_OBJ_SRC_SEASON_TABLE1
                                    : ND_OBJ_SRC_SEASON_TABLE0;
    } else {
        base = row->src_a;
    }
    return param_rows(ctx, rsp, row->index, &def, base);
}
static inline __attribute__((always_inline)) uint8_t *param_day_table(
    void *ctx, uint8_t *p, uint16_t base, uint16_t index,
    unsigned int count, uint8_t *temp)
{
    unsigned int i;
    param_read(ctx, ((uint32_t)(base) << 16) | (uint32_t)(index), temp, (uint16_t)(count * 3));
    for (i = 0; i < count; i++) {
        p = param_put_unsigned_fields(p, &temp[i * 3], 3);
    }
    return p;
}
static inline __attribute__((always_inline)) int param_day(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    uint8_t temp[ND_TARIFF_MAX_PERIODS * 3];
    uint8_t counts[ND_TARIFF_MAX_DAY_TABLES];
    uint8_t tables;
    uint8_t wrap;
    uint16_t start;
    unsigned int j;
    uint16_t total = 2;
    uint16_t base = row->src_a;
    uint8_t *p = rsp->data;
    uint8_t index = (uint8_t)(req->oad & 0xFF);

    if (index > ND_TARIFF_MAX_DAY_TABLES) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (index == 0) {
        param_read(ctx, ((uint32_t)(ND_OBJ_SRC_SEASONDAY_PARA) << 16) | (uint32_t)(1), &tables, 1);
        if (tables > ND_TARIFF_MAX_DAY_TABLES) {
            tables = ND_TARIFF_MAX_DAY_TABLES;
        }
        for (j = 0; j < tables; j++) {
            param_read(ctx, ((uint32_t)(ND_OBJ_SRC_SEASONDAY_PARA) << 16) | (uint32_t)(2), &counts[j], 1);
            if (counts[j] > ND_TARIFF_MAX_PERIODS) {
                counts[j] = ND_TARIFF_MAX_PERIODS;
            }
            total = (uint16_t)(total + 2 + (uint16_t)counts[j] * 8);
        }
        if (rsp->capacity < total) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = tables;
        wrap = 1;
        start = 0;
    } else {
        param_read(ctx, ((uint32_t)(ND_OBJ_SRC_SEASONDAY_PARA) << 16) | (uint32_t)(2), &counts[0], 1);
        if (counts[0] > ND_TARIFF_MAX_PERIODS) {
            counts[0] = ND_TARIFF_MAX_PERIODS;
        }
        if ((uint32_t)rsp->capacity < 2u + (uint32_t)counts[0] * 8u) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = counts[0];
        tables = 1;
        wrap = 0;
        start = (uint16_t)(index - 1);
    }
    for (j = 0; j < tables; j++) {
        if (wrap) {
            *p++ = TYPE_array;
            *p++ = counts[j];
        }
        p = param_day_table(ctx, p, base, (uint16_t)(start + j), counts[j],
                            temp);
    }
    return (int)(p - rsp->data);
}

static inline __attribute__((always_inline)) int param_balance(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    static const param_rows_t def = { 0xFF, 3, 6, 2, TYPE_array, 2 };

    /* 0x41162200 is the programming-event snapshot of the settlement days. */
    if (req->oad == 0x41162200u) {
        if (rsp->capacity < 20) {
            return -DAR_BUFFER_OVERFLOW;
        }
        param_read(ctx, ((uint32_t)(ND_OBJ_SRC_PARAM_BEFOR_SET_BALANCE) << 16) | (uint32_t)(0), rsp->data, 20);
        return 20;
    }
    return param_rows(ctx, rsp, row->index, &def, ND_OBJ_SRC_BALANCE_TIME);
}

static inline __attribute__((always_inline)) void param_connect_channel(
    const nd_dl698_object_req_t *req, uint8_t *channel, uint8_t *client)
{
    *channel = 0;
    if (req != NULL && req->channel < FR_698_CHL_NUM) {
        *channel = req->channel;
    }
    *client = (req != NULL && CA_TYPE_TER(req->ca)) ? 1 : 0;
}

static stg698_connect_t param_connect_current(
    void *ctx, const nd_dl698_object_req_t *req)
{
    stategrid_context_t *context = ctx;
    uint8_t channel;
    uint8_t client;

    param_connect_channel(req, &channel, &client);
    if ((nd_mbase_connect_timeout(nd_mb_mbase(context)))[channel][client] != 0) {
        return nd_sg_profile_connect(context);
    }
    return stategrid_698_default_connect(channel);
}

/* Element i of the seven-member CONNECT structure. Indexes 1..3 all answer
 * the client APDU size (legacy quirk); element 6 is the connect timeout. */
static inline __attribute__((always_inline)) uint8_t *param_connect_element(
    uint8_t element, uint8_t *p, const stg698_connect_t *connect)
{
    uint16_t v16;
    uint32_t v32;

    switch (element) {
    case 0: case 1: case 2: case 3:
        *p++ = TYPE_long_unsigned;
        v16 = (element == 0) ? connect->pro_ver : connect->client_apdu_size;
        p[0] = (uint8_t)(v16 >> 8);
        p[1] = (uint8_t)v16;
        return p + 2;
    case 4:
        *p++ = TYPE_bit_string;
        *p++ = 0x40;
        memcpy(p, connect->protocal_conformance, 8);
        return p + 8;
    case 5:
        *p++ = TYPE_bit_string;
        *p++ = 0x81;
        *p++ = 0x80;
        memcpy(p, connect->function_conformance, 16);
        return p + 16;
    case 6:
        *p++ = TYPE_double_long_unsigned;
        v32 = connect->connect_time;
        uint32_to_buf_msb(v32, p);
        return p + 4;
    default:
        return p;
    }
}

static inline __attribute__((always_inline)) int param_connect(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    static const uint8_t element_len[7] = { 3, 3, 3, 3, 10, 19, 5 };
    stg698_connect_t connect;
    uint8_t *p = rsp->data;
    uint8_t first = 0;
    uint8_t count = 7;
    uint16_t need = 48;

    if (row->index != 0) {
        if (row->index > 7) {
            return -DAR_OBJECT_UNDEF;
        }
        first = (uint8_t)(row->index - 1);
        count = 1;
        need = element_len[first];
    }
    if (rsp->capacity < need) {
        return -DAR_BUFFER_OVERFLOW;
    }
    connect = param_connect_current(ctx, req);
    if (row->index == 0) {
        *p++ = TYPE_structure;
        *p++ = 7;
    }
    for (unsigned int i = 0; i < count; i++) {
        p = param_connect_element((uint8_t)(first + i), p, &connect);
    }
    return (int)(p - rsp->data);
}

static inline __attribute__((always_inline)) int param_client_addr(void *ctx, const nd_obj_row_t *row,
                             const nd_dl698_object_req_t *req,
                             nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *context = ctx;
    struct mbase_control_block_t *m;
    uint8_t channel;
    uint8_t client;
    (void)row;

    if (rsp->capacity < 2) {
        return -DAR_BUFFER_OVERFLOW;
    }
    param_connect_channel(req, &channel, &client);
    m = nd_mb_mbase(context);
    rsp->data[0] = TYPE_unsigned;
    rsp->data[1] = ((nd_mbase_connect_timeout(m))[channel][client] != 0)
                       ? (nd_mbase_clientaddr(m))[channel] : 0;
    return 2;
}

static inline __attribute__((always_inline)) int param_connect_mode(void *ctx, const nd_obj_row_t *row,
                              const nd_dl698_object_req_t *req,
                              nd_dl698_object_rsp_t *rsp)
{
    stg698_connect_t connect;
    (void)row;

    if (rsp->capacity < 2) {
        return -DAR_BUFFER_OVERFLOW;
    }
    connect = param_connect_current(ctx, req);
    if (connect.connect_mode > 3) {
        connect.connect_mode = 0;
    }
    rsp->data[0] = TYPE_enum;
    rsp->data[1] = connect.connect_mode;
    return 2;
}

static const param_get4300_item_t param_descriptor_item = {
    0x0200u, TYPE_visible_string, 32u, Device_descriptor
};

static inline __attribute__((always_inline)) int param_get4300_protocol_list(
    void *port, const nd_dl698_object_req_t *req,
    nd_dl698_object_rsp_t *rsp)
{
    uint8_t temp[76];
    uint8_t *p = rsp->data;
    uint8_t index = (uint8_t)(req->oad & 0xFFu);
    uint8_t count;
    uint8_t first;
    uint8_t n;
    uint8_t lens[3];
    unsigned int i;
    uint16_t total;

    uint8_t *entry;

    nd_get_index_port(port, param_addr(Protocol_List), temp, 76);
    count = temp[0];
    if (index > count || count > 3) {
        return -DAR_OTHERS_ERROR;
    }
    first = (index == 0) ? 0u : (uint8_t)(index - 1);
    n = (index == 0) ? count : 1u;
    total = (index == 0) ? 2u : 1u;
    entry = &temp[1 + first * 25];
    for (i = 0; i < n; i++, entry += 25) {
        lens[i] = (uint8_t)(entry[0] + 1);
        if (lens[i] > 25) {
            return -DAR_OTHERS_ERROR;
        }
        total = (uint16_t)(total + 1 + lens[i]);
    }
    if (rsp->capacity < total) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0) {
        *p++ = TYPE_array;
        *p++ = count;
    }
    entry = &temp[1 + first * 25];
    for (i = 0; i < n; i++, entry += 25) {
        *p++ = TYPE_visible_string;
        ndv_memcopy(p, entry, lens[i]);
        p += lens[i];
    }
    return (int)(p - rsp->data);
}

static inline __attribute__((always_inline)) int param_get4300_report_channel(
    void *port, nd_dl698_object_rsp_t *rsp)
{
    uint8_t temp[13];
    uint8_t num;
    unsigned int i;
    uint8_t *p = rsp->data;

    num = (nd_get_index_port(port, param_addr(Report_channel), temp, 13) < 0)
              ? 0u : temp[0];
    /* The legacy loop read past its 13-byte buffer for num > 3; the block
     * holds three OAD slots, so the count is clamped instead. */
    if (num > 3) {
        num = 3;
    }
    if ((uint32_t)rsp->capacity < 2u + (uint32_t)num * 5u) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_array;
    *p++ = num;
    for (i = 0; i < num; i++) {
        const uint8_t *entry = &temp[1 + i * 4];

        *p++ = TYPE_OAD;
        mem_swap_cpy(p, (void *)(uintptr_t)entry, 4);
        p += 4;
    }
    return (int)(p - rsp->data);
}

static inline __attribute__((always_inline)) uint8_t *param_4300_put(
    void *port, uint8_t *p, const param_get4300_item_t *item, uint8_t tag)
{
    *p++ = tag;
    if (tag == TYPE_visible_string) {
        *p++ = item->len;
    }
    nd_get_index_port(port, param_addr(item->index), p, item->len);
    return p + item->len;
}

static inline __attribute__((always_inline)) int param_get4300(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);
    (void)row;
    const param_get4300_item_t *item;
    uint16_t idl = (uint16_t)(req->oad & 0xFFFFu);
    uint16_t needed;
    uint8_t *p = rsp->data;
    unsigned int i;

    item = NULL;
    for (const param_get4300_item_t *it = param_get4300_items;
         it != &param_get4300_items[ND_OBJ_PARAM_4300_ITEM_COUNT]; it++) {
        if (it->id == idl) {
            item = it;
            break;
        }
    }
    if (item == NULL && idl == 0x0200u) {
        item = &param_descriptor_item;
    }
    if (item != NULL) {
        needed = (uint16_t)(1u + item->len
                            + (item->tag == TYPE_visible_string));
        if (rsp->capacity < needed) {
            return -DAR_BUFFER_OVERFLOW;
        }
        p = param_4300_put(port, p, item, item->tag);
        return (int)(p - rsp->data);
    }
    if (idl == 0x0300u) {
        if (rsp->capacity < 2) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 6;
        for (i = 0; i < 6u; i++) {
            item = &param_get4300_items[i];
            if ((uint32_t)(p - rsp->data) + 2u + item->len > rsp->capacity) {
                return -DAR_BUFFER_OVERFLOW;
            }
            p = param_4300_put(port, p, item, TYPE_visible_string);
        }
        return (int)(p - rsp->data);
    }
    if (idl == 0x0500u) {
        if (rsp->capacity < 2) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = 0;
        return 2;
    }
    if ((idl & 0xFF00u) == 0x0600u) {
        return param_get4300_protocol_list(port, req, rsp);
    }
    if (idl == 0x0A00u) {
        return param_get4300_report_channel(port, rsp);
    }
    return -DAR_HARDWARE_INVALID;
}

static inline __attribute__((always_inline)) int param_octet6(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    (void)req;
    if (rsp->capacity < 8) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = TYPE_octet_string;
    rsp->data[1] = 6;
    if (row->src_a == ND_OBJ_SRC_MBASE_TSA) {
        mem_swap_cpy(&rsp->data[2], (nd_mbase_tsa(nd_mb_mbase(ctx))), 6);
    } else {
        memcpy(&rsp->data[2], (nd_mbase_meterNo(nd_mb_mbase(ctx))), 6);
    }
    return 8;
}

static inline __attribute__((always_inline)) int param_cal_word(void *ctx, const nd_obj_row_t *row,
                          const nd_dl698_object_req_t *req,
                          nd_dl698_object_rsp_t *rsp)
{
    (void)row;
    (void)req;
    if (rsp->capacity < 3) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = 0x04;
    rsp->data[1] = 0x08;
    rsp->data[2] = nd_mbase_active_energy_cal_word(nd_mb_mbase(ctx));
    return 3;
}

int nd_obj_get_parameter(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    static const struct { uint8_t src; uint8_t kind; } map[] = {
        { ND_OBJ_SRC_NAME, 0 }, { ND_OBJ_SRC_RTC, 1 },
        { ND_OBJ_SRC_LIMIT_T_MIN, 2 }, { ND_OBJ_SRC_LIMIT_T_MAX, 2 },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_TIME, 3 },
        { ND_OBJ_SRC_PARAM_AFTER_SET_TIME, 3 },
        { ND_OBJ_SRC_MBASE_TSA, 4 }, { ND_OBJ_SRC_MBASE_METER_NO, 4 },
        { ND_OBJ_SRC_PARAM_LOCATION1, 5 },
        { ND_OBJ_SRC_PARAM_LOCATION2, 5 },
        { ND_OBJ_SRC_PARAM_LOCATION3, 5 },
        { ND_OBJ_SRC_LCD_STRUCT, 6 },
        { ND_OBJ_SRC_LCD_POWERON_ALL_DIS_TIME, 6 },
        { ND_OBJ_SRC_LCD_BACKLIGHT_KEY_TIME, 6 },
        { ND_OBJ_SRC_LCD_CHECKDIS_KEEP_SEC, 6 },
        { ND_OBJ_SRC_LCD_NOPOWER_KEY_KEEP_SEC, 6 },
        { ND_OBJ_SRC_ENERGY_POINT, 6 }, { ND_OBJ_SRC_POWER_POINT, 6 },
        { ND_OBJ_SRC_LCD_12_MEAN, 6 },
        { ND_OBJ_SRC_SEASONDAY_PARA, 7 },
        { ND_OBJ_SRC_HOLIDAY_TABLE, 8 },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_SEASON, 9 },
        { ND_OBJ_SRC_SEASON_TABLE0, 9 }, { ND_OBJ_SRC_SEASON_TABLE1, 9 },
        { ND_OBJ_SRC_DAY_TABLE00, 10 }, { ND_OBJ_SRC_DAY_TABLE10, 10 },
        { ND_OBJ_SRC_PARAM_4013_22, 11 }, { ND_OBJ_SRC_PARAM_4112_22, 11 },
        { ND_OBJ_SRC_MBASE_ACTIVE_ENERGY_CAL_WORD, 12 },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_BALANCE, 13 },
        { ND_OBJ_SRC_BALANCE_TIME, 13 },
        { ND_OBJ_SRC_GET4300_PARA, 14 },
        { ND_OBJ_SRC_CONNECT, 15 },
        { ND_OBJ_SRC_CONNECT_PRO_VER, 15 },
        { ND_OBJ_SRC_CONNECT_CLIENT_APDU, 15 },
        { ND_OBJ_SRC_CONNECT_CONFORMANCE, 15 },
        { ND_OBJ_SRC_CONNECT_FUNCTION, 15 },
        { ND_OBJ_SRC_CONNECT_TIMEOUT, 15 },
        { ND_OBJ_SRC_CONNECT_ELEMENT7, 15 },
        { ND_OBJ_SRC_CLIENT_ADDR, 16 },
        { ND_OBJ_SRC_CONNECT_MODE, 17 },
    };
    uint8_t kind = 0xFF;

    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    for (unsigned int i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        if (map[i].src == row->src_a) { kind = map[i].kind; break; }
    }
    switch (kind) {
    case 0: return param_logic_name(ctx, row, req, rsp);
    case 1: return param_rtc(ctx, row, req, rsp);
    case 2: return param_limit(ctx, row, req, rsp);
    case 3: return param_before_after_time(ctx, row, req, rsp);
    case 4: return param_octet6(ctx, row, req, rsp);
    case 5: return param_location(ctx, row, req, rsp);
    case 6: return param_lcd(ctx, row, req, rsp);
    case 7: return param_seasonday(ctx, row, req, rsp);
    case 8: return param_holiday(ctx, row, req, rsp);
    case 9: return param_season(ctx, row, req, rsp);
    case 10: return param_day(ctx, row, req, rsp);
    case 11: return param_item_read(ctx, row, req, rsp);
    case 12: return param_cal_word(ctx, row, req, rsp);
    case 13: return param_balance(ctx, row, req, rsp);
    case 14: return param_get4300(ctx, row, req, rsp);
    case 15: return param_connect(ctx, row, req, rsp);
    case 16: return param_client_addr(ctx, row, req, rsp);
    case 17: return param_connect_mode(ctx, row, req, rsp);
    default: return -row->dar;
    }
}

int nd_obj_get_parameter_general(void *ctx, const nd_obj_row_t *row,
                                 const nd_dl698_object_req_t *req,
                                 nd_dl698_object_rsp_t *rsp)
{
    int r;

    (void)row;
    r = general_get_4_para(ctx, req->oad, rsp->data);
    if (r == -1) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    return r;
}
