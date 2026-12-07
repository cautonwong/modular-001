#include <string.h>

#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/protocol/dl698/nd698_types.h"
#include "domains/power_control/tariff/tariff.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"

int general_get_4_para(void *ctx, uint32_t id, uint8_t *buf);
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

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

static const param_item_t param_items[] = {
    { ND_OBJ_SRC_PARAM_BEFOR_SET_TIME, BeforSetT_Time, 7 },
    { ND_OBJ_SRC_PARAM_AFTER_SET_TIME, AfterSetT_Time, 7 },
    { ND_OBJ_SRC_PARAM_LOCATION1, Meter_Location1, 10 },
    { ND_OBJ_SRC_PARAM_LOCATION2, Meter_Location2, 10 },
    { ND_OBJ_SRC_PARAM_LOCATION3, Meter_Location3, 5 },
    { ND_OBJ_SRC_SEASONDAY_PARA, SeasonDay_Para, 1 },
    { ND_OBJ_SRC_HOLIDAY_TABLE, HoliDay_Table, 6 },
    { ND_OBJ_SRC_PARAM_BEFOR_SET_SEASON, BeforSet_SeasonT, 114 },
    { ND_OBJ_SRC_SEASON_TABLE0, Season_Table0, 3 },
    { ND_OBJ_SRC_SEASON_TABLE1, Season_Table1, 3 },
    { ND_OBJ_SRC_DAY_TABLE00, Day_Table00, 42 },
    { ND_OBJ_SRC_DAY_TABLE10, Day_Table10, 42 },
    { ND_OBJ_SRC_PARAM_BEFOR_SET_BALANCE, BeforSet_Balance, 20 },
    { ND_OBJ_SRC_BALANCE_TIME, Balance_Time, 2 },
    { ND_OBJ_SRC_PARAM_4013_22, BeforSet_WeekTab, 2 },
    { ND_OBJ_SRC_PARAM_4112_22, BeforSet_ActCom, 3 },
};

/* Device-info sub-objects of OI 0x4300 (legacy get4300_table). The low 16
 * OAD bits select the row; tag and length describe the wire shape. */
typedef struct {
    uint16_t id;
    uint8_t tag;
    uint8_t len;
    uint16_t index;
} param_get4300_item_t;

static const param_get4300_item_t param_get4300_items[] = {
    { 0x0301, TYPE_visible_string, 4, Factory_No },
    { 0x0302, TYPE_visible_string, 4, Version_SoftWare },
    { 0x0303, TYPE_visible_string, 6, Date_SoftWare },
    { 0x0304, TYPE_visible_string, 4, Version_HardWare },
    { 0x0305, TYPE_visible_string, 6, Date_HardWare },
    { 0x0306, TYPE_visible_string, 8, Extend_Info },
    { 0x0400, TYPE_date_time_s, 7, Produced_Date },
    { 0x0700, TYPE_bool, 1, FollowReport_en },
    { 0x0800, TYPE_bool, 1, ActiveReport_en },
    { 0x0900, TYPE_bool, 1, Comm_Master_en },
};

static uint32_t param_addr(uint16_t index)
{
    return ((uint32_t)DEV_EEPROM << 24) |
           ((uint32_t)mbase_block_parameter << 16) | index;
}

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
static int param_read(void *ctx, uint16_t src, uint16_t offset,
                      uint8_t *buf, uint16_t size)
{
    const param_item_t *item = param_item_find(src);
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);

    if (item == NULL) {
        return -1;
    }
    return nd_get_index_port(port,
                             param_addr((uint16_t)(item->index + offset)),
                             buf, size);
}

static uint8_t *put_be16(uint8_t *p, uint16_t value)
{
    mem_swap_cpy(p, &value, 2);
    return p + 2;
}

static int param_logic_name(const nd_dl698_object_req_t *req,
                            nd_dl698_object_rsp_t *rsp)
{
    if (rsp->capacity < 4) {
        return -DAR_BUFFER_OVERFLOW;
    }
    return stategrid_698_logic_name(rsp->data, req->oid);
}

static int param_rtc(void *ctx, nd_dl698_object_rsp_t *rsp)
{
    uint8_t temp[7];
    uint8_t *p = rsp->data;

    if (rsp->capacity < 8) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_date_time_s;
    rtc_get_from_tm(ctx, temp);
    *p++ = temp[6];
    *p++ = temp[5];
    *p++ = temp[4];
    *p++ = temp[3];
    *p++ = temp[2];
    *p++ = temp[1];
    *p++ = temp[0];
    return (int)(p - rsp->data);
}

static int param_limit(void *ctx, const nd_obj_row_t *row,
                       nd_dl698_object_rsp_t *rsp)
{
    uint8_t *p = rsp->data;

    switch (row->index) {
    case 0:
        if (rsp->capacity < 8) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 2;
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_Limit_T_Min(nd_mb_mbase(ctx)));
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_Limit_T_Max(nd_mb_mbase(ctx)));
        return (int)(p - rsp->data);
    case 1:
        if (rsp->capacity < 3) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_Limit_T_Min(nd_mb_mbase(ctx)));
        return (int)(p - rsp->data);
    case 2:
        if (rsp->capacity < 3) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_Limit_T_Max(nd_mb_mbase(ctx)));
        return (int)(p - rsp->data);
    default:
        return -row->dar;
    }
}

static int param_before_after_time(void *ctx, uint16_t src,
                                   nd_dl698_object_rsp_t *rsp)
{
    if (rsp->capacity < 8) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = TYPE_date_time_s;
    param_read(ctx, src, 0, &rsp->data[1], 7);
    return 8;
}

static int param_location(void *ctx, const nd_obj_row_t *row,
                          nd_dl698_object_rsp_t *rsp)
{
    const param_item_t *item;
    uint8_t *p = rsp->data;

    if (row->index == 0) {
        if (rsp->capacity < 27) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 3;
        param_read(ctx, ND_OBJ_SRC_PARAM_LOCATION1, 0, p, 10);
        p += 10;
        param_read(ctx, ND_OBJ_SRC_PARAM_LOCATION2, 0, p, 10);
        p += 10;
        param_read(ctx, ND_OBJ_SRC_PARAM_LOCATION3, 0, p, 5);
        p += 5;
        return (int)(p - rsp->data);
    }
    item = param_item_find(row->src_a);
    if (item == NULL || row->index > 3) {
        return -row->dar;
    }
    if (rsp->capacity < item->len) {
        return -DAR_BUFFER_OVERFLOW;
    }
    param_read(ctx, row->src_a, 0, p, item->len);
    return item->len;
}

static int param_lcd(void *ctx, const nd_obj_row_t *row,
                     nd_dl698_object_rsp_t *rsp)
{
    uint8_t *p = rsp->data;

    if (row->index == 0) {
        if (rsp->capacity < 19) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 7;
        *p++ = TYPE_unsigned;
        *p++ = nd_mbase_lcd_poweron_all_dis_time(nd_mb_mbase(ctx));
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_backlight_key_time(nd_mb_mbase(ctx)));
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_lcd_checkdis_keep_sec(nd_mb_mbase(ctx)));
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_lcd_nopower_key_keep_sec(nd_mb_mbase(ctx)));
        *p++ = TYPE_unsigned;
        *p++ = nd_mbase_energy_point(nd_mb_mbase(ctx));
        *p++ = TYPE_unsigned;
        *p++ = nd_mbase_power_point(nd_mb_mbase(ctx));
        *p++ = TYPE_unsigned;
        *p++ = nd_mbase_lcd_12_mean(nd_mb_mbase(ctx));
        return (int)(p - rsp->data);
    }
    switch (row->index) {
    case 1:
        if (rsp->capacity < 2) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_unsigned;
        *p++ = nd_mbase_lcd_poweron_all_dis_time(nd_mb_mbase(ctx));
        return (int)(p - rsp->data);
    case 2:
        if (rsp->capacity < 3) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_backlight_key_time(nd_mb_mbase(ctx)));
        return (int)(p - rsp->data);
    case 3:
        if (rsp->capacity < 3) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_lcd_checkdis_keep_sec(nd_mb_mbase(ctx)));
        return (int)(p - rsp->data);
    case 4:
        if (rsp->capacity < 3) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_long_unsigned;
        p = put_be16(p, nd_mbase_lcd_nopower_key_keep_sec(nd_mb_mbase(ctx)));
        return (int)(p - rsp->data);
    case 5:
        if (rsp->capacity < 2) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_unsigned;
        *p++ = nd_mbase_energy_point(nd_mb_mbase(ctx));
        return (int)(p - rsp->data);
    case 6:
        if (rsp->capacity < 2) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_unsigned;
        *p++ = nd_mbase_power_point(nd_mb_mbase(ctx));
        return (int)(p - rsp->data);
    case 7:
        if (rsp->capacity < 2) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_unsigned;
        *p++ = nd_mbase_lcd_12_mean(nd_mb_mbase(ctx));
        return (int)(p - rsp->data);
    default:
        return -row->dar;
    }
}

/* Legacy writes five counters even though the catalog format symbol is
 * STRUCT6_U8; the acceptance corpus pins the five-counter body. */
static int param_seasonday(void *ctx, const nd_obj_row_t *row,
                           const nd_dl698_object_req_t *req,
                           nd_dl698_object_rsp_t *rsp)
{
    uint8_t *p = rsp->data;

    (void)row;
    uint8_t i;
    uint8_t index = (uint8_t)(req->oad & 0xFF);

    if (index == 0) {
        if (rsp->capacity < 12) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 5;
        for (i = 0; i < 5; i++) {
            *p++ = TYPE_unsigned;
            param_read(ctx, ND_OBJ_SRC_SEASONDAY_PARA, i, p, 1);
            p++;
        }
        return (int)(p - rsp->data);
    }
    if (index > 5) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (rsp->capacity < 2) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_unsigned;
    param_read(ctx, ND_OBJ_SRC_SEASONDAY_PARA, (uint16_t)(index - 1), p, 1);
    p++;
    return (int)(p - rsp->data);
}

static int param_holiday(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    uint8_t temp[6];

    (void)row;
    uint8_t *p = rsp->data;
    uint8_t num;
    uint8_t i;
    uint8_t index = (uint8_t)(req->oad & 0xFF);

    if (index > ND_TARIFF_MAX_HOLIDAYS) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (index == 0) {
        param_read(ctx, ND_OBJ_SRC_SEASONDAY_PARA, 4, &num, 1);
        if (num > ND_TARIFF_MAX_HOLIDAYS) {
            num = ND_TARIFF_MAX_HOLIDAYS;
        }
        if ((uint32_t)rsp->capacity < 2u + (uint32_t)num * 10u) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = num;
        for (i = 0; i < num; i++) {
            param_read(ctx, ND_OBJ_SRC_HOLIDAY_TABLE, i, temp, 6);
            *p++ = TYPE_structure;
            *p++ = 2;
            *p++ = TYPE_date;
            memcpy(p, temp, 5);
            p += 5;
            *p++ = TYPE_unsigned;
            *p++ = temp[5];
        }
        return (int)(p - rsp->data);
    }
    if (rsp->capacity < 10) {
        return -DAR_BUFFER_OVERFLOW;
    }
    param_read(ctx, ND_OBJ_SRC_HOLIDAY_TABLE, (uint16_t)(index - 1),
               temp, 6);
    *p++ = TYPE_structure;
    *p++ = 2;
    *p++ = TYPE_date;
    memcpy(p, temp, 5);
    p += 5;
    *p++ = TYPE_unsigned;
    *p++ = temp[5];
    return (int)(p - rsp->data);
}

static int param_season(void *ctx, const nd_dl698_object_req_t *req,
                        const nd_obj_row_t *row, nd_dl698_object_rsp_t *rsp)
{
    uint8_t temp[3];
    uint8_t *p = rsp->data;
    uint16_t base;
    uint8_t num;
    uint8_t i;

    /* 0x40152200 is the programming-event snapshot: an opaque block, and
     * the legacy answers 114 bytes even when the block header is invalid. */
    if (req->oad == 0x40152200u) {
        int ret;

        if (rsp->capacity < 114) {
            return -DAR_BUFFER_OVERFLOW;
        }
        ret = param_read(ctx, ND_OBJ_SRC_PARAM_BEFOR_SET_SEASON, 0,
                         rsp->data, 114);
        if (ret < 0 || rsp->data[1] > ND_TARIFF_MAX_SEASONS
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
    if (row->index > ND_TARIFF_MAX_SEASONS) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (row->index == 0) {
        param_read(ctx, ND_OBJ_SRC_SEASONDAY_PARA, 0, &num, 1);
        if (num > ND_TARIFF_MAX_SEASONS) {
            num = ND_TARIFF_MAX_SEASONS;
        }
        if ((uint32_t)rsp->capacity < 2u + (uint32_t)num * 8u) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = num;
        for (i = 0; i < num; i++) {
            param_read(ctx, base, i, temp, 3);
            *p++ = TYPE_structure;
            *p++ = 3;
            *p++ = TYPE_unsigned;
            *p++ = temp[0];
            *p++ = TYPE_unsigned;
            *p++ = temp[1];
            *p++ = TYPE_unsigned;
            *p++ = temp[2];
        }
        return (int)(p - rsp->data);
    }
    if (rsp->capacity < 8) {
        return -DAR_BUFFER_OVERFLOW;
    }
    param_read(ctx, base, (uint16_t)(row->index - 1), temp, 3);
    *p++ = TYPE_structure;
    *p++ = 3;
    *p++ = TYPE_unsigned;
    *p++ = temp[0];
    *p++ = TYPE_unsigned;
    *p++ = temp[1];
    *p++ = TYPE_unsigned;
    *p++ = temp[2];
    return (int)(p - rsp->data);
}

static int param_day(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    uint8_t temp[ND_TARIFF_MAX_PERIODS * 3];
    uint8_t counts[ND_TARIFF_MAX_DAY_TABLES];
    uint8_t num;
    uint8_t i;
    uint8_t j;
    uint16_t total;
    uint16_t base = row->src_a;
    uint8_t *p = rsp->data;
    uint8_t index = (uint8_t)(req->oad & 0xFF);

    if (index > ND_TARIFF_MAX_DAY_TABLES) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (index == 0) {
        param_read(ctx, ND_OBJ_SRC_SEASONDAY_PARA, 1, &num, 1);
        if (num > ND_TARIFF_MAX_DAY_TABLES) {
            num = ND_TARIFF_MAX_DAY_TABLES;
        }
        total = 2;
        for (j = 0; j < num; j++) {
            param_read(ctx, ND_OBJ_SRC_SEASONDAY_PARA, 2, &counts[j], 1);
            if (counts[j] > ND_TARIFF_MAX_PERIODS) {
                counts[j] = ND_TARIFF_MAX_PERIODS;
            }
            total = (uint16_t)(total + 2 + (uint16_t)counts[j] * 8);
        }
        if (rsp->capacity < total) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = num;
        for (j = 0; j < num; j++) {
            *p++ = TYPE_array;
            *p++ = counts[j];
            param_read(ctx, base, j, temp, (uint16_t)(counts[j] * 3));
            for (i = 0; i < counts[j]; i++) {
                *p++ = TYPE_structure;
                *p++ = 3;
                *p++ = TYPE_unsigned;
                *p++ = temp[i * 3];
                *p++ = TYPE_unsigned;
                *p++ = temp[i * 3 + 1];
                *p++ = TYPE_unsigned;
                *p++ = temp[i * 3 + 2];
            }
        }
        return (int)(p - rsp->data);
    }
    param_read(ctx, ND_OBJ_SRC_SEASONDAY_PARA, 2, &num, 1);
    if (num > ND_TARIFF_MAX_PERIODS) {
        num = ND_TARIFF_MAX_PERIODS;
    }
    if ((uint32_t)rsp->capacity < 2u + (uint32_t)num * 8u) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_array;
    *p++ = num;
    param_read(ctx, base, (uint16_t)(index - 1), temp,
               (uint16_t)(num * 3));
    for (i = 0; i < num; i++) {
        *p++ = TYPE_structure;
        *p++ = 3;
        *p++ = TYPE_unsigned;
        *p++ = temp[i * 3];
        *p++ = TYPE_unsigned;
        *p++ = temp[i * 3 + 1];
        *p++ = TYPE_unsigned;
        *p++ = temp[i * 3 + 2];
    }
    return (int)(p - rsp->data);
}

static int param_balance(void *ctx, const nd_dl698_object_req_t *req,
                         const nd_obj_row_t *row, nd_dl698_object_rsp_t *rsp)
{
    uint8_t temp[2];
    uint8_t *p = rsp->data;
    uint8_t i;

    /* 0x41162200 is the programming-event snapshot of the settlement days. */
    if (req->oad == 0x41162200u) {
        if (rsp->capacity < 20) {
            return -DAR_BUFFER_OVERFLOW;
        }
        param_read(ctx, ND_OBJ_SRC_PARAM_BEFOR_SET_BALANCE, 0, p, 20);
        return 20;
    }
    if (row->index == 0) {
        if (rsp->capacity < 20) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = 3;
        for (i = 0; i < 3; i++) {
            param_read(ctx, ND_OBJ_SRC_BALANCE_TIME, i, temp, 2);
            *p++ = TYPE_structure;
            *p++ = 2;
            *p++ = TYPE_unsigned;
            *p++ = temp[0];
            *p++ = TYPE_unsigned;
            *p++ = temp[1];
        }
        return (int)(p - rsp->data);
    }
    if (row->index > 3) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (rsp->capacity < 6) {
        return -DAR_BUFFER_OVERFLOW;
    }
    param_read(ctx, ND_OBJ_SRC_BALANCE_TIME, (uint16_t)(row->index - 1), temp,
               2);
    *p++ = TYPE_structure;
    *p++ = 2;
    *p++ = TYPE_unsigned;
    *p++ = temp[0];
    *p++ = TYPE_unsigned;
    *p++ = temp[1];
    return (int)(p - rsp->data);
}

static void param_connect_channel(const nd_dl698_object_req_t *req,
                                  uint8_t *channel, uint8_t *client)
{
    *channel = 0;
    if (req != NULL && req->channel < FR_698_CHL_NUM) {
        *channel = req->channel;
    }
    *client = (req != NULL && CA_TYPE_TER(req->ca)) ? 1 : 0;
}

static void param_connect_current(void *ctx, const nd_dl698_object_req_t *req,
                                  stg698_connect_t *connect)
{
    stategrid_context_t *context = ctx;
    uint8_t channel;
    uint8_t client;

    param_connect_channel(req, &channel, &client);
    if ((nd_mbase_connect_timeout(nd_mb_mbase(context)))[channel][client] != 0) {
        *connect = nd_sg_profile_connect(context);
    } else {
        *connect = stategrid_698_default_connect(channel);
    }
}

/* Element i of the seven-member CONNECT structure. Indexes 1..3 all answer
 * the client APDU size (legacy quirk); element 6 is the connect timeout. */
static uint8_t *param_connect_element(uint8_t element, uint8_t *p,
                                      const stg698_connect_t *connect)
{
    uint16_t v16;
    uint32_t v32;

    switch (element) {
    case 0:
        *p++ = TYPE_long_unsigned;
        v16 = connect->pro_ver;
        mem_swap_cpy(p, &v16, 2);
        return p + 2;
    case 1:
    case 2:
    case 3:
        *p++ = TYPE_long_unsigned;
        v16 = connect->client_apdu_size;
        mem_swap_cpy(p, &v16, 2);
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
        mem_swap_cpy(p, &v32, 4);
        return p + 4;
    default:
        return p;
    }
}

static int param_connect(void *ctx, const nd_dl698_object_req_t *req,
                         const nd_obj_row_t *row,
                         nd_dl698_object_rsp_t *rsp)
{
    stg698_connect_t connect;
    uint8_t temp[19];
    uint8_t *p = rsp->data;
    uint8_t element;
    uint8_t i;

    if (row->index == 0) {
        if (rsp->capacity < 48) {
            return -DAR_BUFFER_OVERFLOW;
        }
        param_connect_current(ctx, req, &connect);
        *p++ = TYPE_structure;
        *p++ = 7;
        for (i = 0; i < 7; i++) {
            p = param_connect_element(i, p, &connect);
        }
        return (int)(p - rsp->data);
    }
    element = (uint8_t)(row->index - 1);
    if (element > 6) {
        return -DAR_OBJECT_UNDEF;
    }
    param_connect_current(ctx, req, &connect);
    p = param_connect_element(element, temp, &connect);
    if (rsp->capacity < (uint16_t)(p - temp)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    memcpy(rsp->data, temp, (size_t)(p - temp));
    return (int)(p - temp);
}

static int param_client_addr(void *ctx, const nd_dl698_object_req_t *req,
                             nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *context = ctx;
    uint8_t channel;
    uint8_t client;

    if (rsp->capacity < 2) {
        return -DAR_BUFFER_OVERFLOW;
    }
    param_connect_channel(req, &channel, &client);
    rsp->data[0] = TYPE_unsigned;
    rsp->data[1] = ((nd_mbase_connect_timeout(nd_mb_mbase(context)))[channel][client] != 0)
                       ? (nd_mbase_clientaddr(nd_mb_mbase(context)))[channel]
                       : 0;
    return 2;
}

static int param_connect_mode(void *ctx, const nd_dl698_object_req_t *req,
                              nd_dl698_object_rsp_t *rsp)
{
    stg698_connect_t connect;

    if (rsp->capacity < 2) {
        return -DAR_BUFFER_OVERFLOW;
    }
    param_connect_current(ctx, req, &connect);
    if (connect.connect_mode > 3) {
        connect.connect_mode = 0;
    }
    rsp->data[0] = TYPE_enum;
    rsp->data[1] = connect.connect_mode;
    return 2;
}

static const param_get4300_item_t *param_get4300_find(uint16_t id)
{
    unsigned int i;

    for (i = 0; i < sizeof(param_get4300_items) /
                    sizeof(param_get4300_items[0]); i++) {
        if (param_get4300_items[i].id == id) {
            return &param_get4300_items[i];
        }
    }
    return NULL;
}

static int param_get4300_protocol_list(void *ctx,
                                       const nd_dl698_object_req_t *req,
                                       nd_dl698_object_rsp_t *rsp)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);
    uint8_t temp[76];
    uint8_t maxlen = (76 - 1) / 3;
    uint8_t index = (uint8_t)(req->oad & 0xFFu);
    uint8_t count;
    uint8_t len;
    uint8_t i;
    uint16_t total;
    uint8_t *p = rsp->data;

    nd_get_index_port(port, param_addr(Protocol_List), temp, 76);
    count = temp[0];
    if (index > count || count > 3) {
        return -DAR_OTHERS_ERROR;
    }
    if (index == 0) {
        total = 2;
        for (i = 0; i < count; i++) {
            len = (uint8_t)(temp[1 + i * maxlen] + 1);
            if (len > maxlen) {
                return -DAR_OTHERS_ERROR;
            }
            total = (uint16_t)(total + 1 + len);
        }
        if (rsp->capacity < total) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = count;
        for (i = 0; i < count; i++) {
            len = (uint8_t)(temp[1 + i * maxlen] + 1);
            *p++ = TYPE_visible_string;
            ndv_memcopy(p, &temp[1 + i * maxlen], len);
            p += len;
        }
        return (int)(p - rsp->data);
    }
    len = (uint8_t)(temp[1 + (index - 1) * maxlen] + 1);
    if (len > maxlen) {
        return -DAR_OTHERS_ERROR;
    }
    if (rsp->capacity < (uint16_t)(1 + len)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_visible_string;
    ndv_memcopy(p, &temp[1 + (index - 1) * maxlen], len);
    p += len;
    return (int)(p - rsp->data);
}

static int param_get4300_report_channel(void *ctx,
                                        nd_dl698_object_rsp_t *rsp)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);
    uint8_t temp[13];
    uint8_t num;
    uint8_t i;
    int16_t ret;
    uint8_t *p = rsp->data;

    ret = nd_get_index_port(port, param_addr(Report_channel), temp, 13);
    num = temp[0];
    if (ret < 0) {
        num = 0;
    }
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
        *p++ = TYPE_OAD;
        mem_swap_cpy(p, &temp[4 * i + 1], 4);
        p += 4;
    }
    return (int)(p - rsp->data);
}

static int param_get4300(void *ctx, const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);
    const param_get4300_item_t *item;
    uint16_t idl = (uint16_t)(req->oad & 0xFFFFu);
    uint32_t used;
    uint16_t needed;
    uint8_t *p = rsp->data;
    uint8_t i;

    item = param_get4300_find(idl);
    if (item != NULL) {
        needed = (uint16_t)(item->tag == TYPE_visible_string
                                ? 2 + item->len : 1 + item->len);
        if (rsp->capacity < needed) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = item->tag;
        if (item->tag == TYPE_visible_string) {
            *p++ = item->len;
        }
        nd_get_index_port(port, param_addr(item->index), p, item->len);
        p += item->len;
        return (int)(p - rsp->data);
    }
    if (idl == 0x0200u) {
        if (rsp->capacity < 34) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_visible_string;
        *p++ = 32;
        nd_get_index_port(port, param_addr(Device_descriptor), p, 32);
        return (int)(p + 32 - rsp->data);
    }
    if (idl == 0x0300u) {
        if (rsp->capacity < 2) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 6;
        for (i = 1; i <= 6; i++) {
            item = param_get4300_find((uint16_t)(0x0300u + i));
            if (item == NULL) {
                continue;
            }
            used = (uint32_t)(p - rsp->data);
            if (used + 2u + item->len > rsp->capacity) {
                return -DAR_BUFFER_OVERFLOW;
            }
            *p++ = TYPE_visible_string;
            *p++ = item->len;
            nd_get_index_port(port, param_addr(item->index), p, item->len);
            p += item->len;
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
        return param_get4300_protocol_list(ctx, req, rsp);
    }
    if (idl == 0x0A00u) {
        return param_get4300_report_channel(ctx, rsp);
    }
    return -DAR_HARDWARE_INVALID;
}

int nd_obj_get_parameter(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    switch (row->src_a) {
    case ND_OBJ_SRC_NAME:
        return param_logic_name(req, rsp);
    case ND_OBJ_SRC_RTC:
        return param_rtc(ctx, rsp);
    case ND_OBJ_SRC_LIMIT_T_MIN:
    case ND_OBJ_SRC_LIMIT_T_MAX:
        return param_limit(ctx, row, rsp);
    case ND_OBJ_SRC_PARAM_BEFOR_SET_TIME:
    case ND_OBJ_SRC_PARAM_AFTER_SET_TIME:
        return param_before_after_time(ctx, row->src_a, rsp);
    case ND_OBJ_SRC_MBASE_TSA:
        if (rsp->capacity < 8) {
            return -DAR_BUFFER_OVERFLOW;
        }
        rsp->data[0] = TYPE_octet_string;
        rsp->data[1] = 6;
        mem_swap_cpy(&rsp->data[2], (nd_mbase_tsa(nd_mb_mbase(ctx))), 6);
        return 8;
    case ND_OBJ_SRC_MBASE_METER_NO:
        if (rsp->capacity < 8) {
            return -DAR_BUFFER_OVERFLOW;
        }
        rsp->data[0] = TYPE_octet_string;
        rsp->data[1] = 6;
        memcpy(&rsp->data[2], (nd_mbase_meterNo(nd_mb_mbase(ctx))), 6);
        return 8;
    case ND_OBJ_SRC_PARAM_LOCATION1:
    case ND_OBJ_SRC_PARAM_LOCATION2:
    case ND_OBJ_SRC_PARAM_LOCATION3:
        return param_location(ctx, row, rsp);
    case ND_OBJ_SRC_LCD_STRUCT:
    case ND_OBJ_SRC_LCD_POWERON_ALL_DIS_TIME:
    case ND_OBJ_SRC_LCD_BACKLIGHT_KEY_TIME:
    case ND_OBJ_SRC_LCD_CHECKDIS_KEEP_SEC:
    case ND_OBJ_SRC_LCD_NOPOWER_KEY_KEEP_SEC:
    case ND_OBJ_SRC_ENERGY_POINT:
    case ND_OBJ_SRC_POWER_POINT:
    case ND_OBJ_SRC_LCD_12_MEAN:
        return param_lcd(ctx, row, rsp);
    case ND_OBJ_SRC_SEASONDAY_PARA:
        return param_seasonday(ctx, row, req, rsp);
    case ND_OBJ_SRC_HOLIDAY_TABLE:
        return param_holiday(ctx, row, req, rsp);
    case ND_OBJ_SRC_PARAM_BEFOR_SET_SEASON:
    case ND_OBJ_SRC_SEASON_TABLE0:
    case ND_OBJ_SRC_SEASON_TABLE1:
        return param_season(ctx, req, row, rsp);
    case ND_OBJ_SRC_DAY_TABLE00:
    case ND_OBJ_SRC_DAY_TABLE10:
        return param_day(ctx, row, req, rsp);
    case ND_OBJ_SRC_PARAM_4013_22:
    case ND_OBJ_SRC_PARAM_4112_22: {
        const param_item_t *item = param_item_find(row->src_a);

        if (item == NULL) {
            return -row->dar;
        }
        if (rsp->capacity < item->len) {
            return -DAR_BUFFER_OVERFLOW;
        }
        param_read(ctx, row->src_a, 0, rsp->data, item->len);
        return item->len;
    }
    case ND_OBJ_SRC_MBASE_ACTIVE_ENERGY_CAL_WORD:
        if (rsp->capacity < 3) {
            return -DAR_BUFFER_OVERFLOW;
        }
        rsp->data[0] = 0x04;
        rsp->data[1] = 0x08;
        rsp->data[2] = nd_mbase_active_energy_cal_word(nd_mb_mbase(ctx));
        return 3;
    case ND_OBJ_SRC_PARAM_BEFOR_SET_BALANCE:
    case ND_OBJ_SRC_BALANCE_TIME:
        return param_balance(ctx, req, row, rsp);
    case ND_OBJ_SRC_GET4300_PARA:
        return param_get4300(ctx, req, rsp);
    case ND_OBJ_SRC_CONNECT:
    case ND_OBJ_SRC_CONNECT_PRO_VER:
    case ND_OBJ_SRC_CONNECT_CLIENT_APDU:
    case ND_OBJ_SRC_CONNECT_CONFORMANCE:
    case ND_OBJ_SRC_CONNECT_FUNCTION:
    case ND_OBJ_SRC_CONNECT_TIMEOUT:
    case ND_OBJ_SRC_CONNECT_ELEMENT7:
        return param_connect(ctx, req, row, rsp);
    case ND_OBJ_SRC_CLIENT_ADDR:
        return param_client_addr(ctx, req, rsp);
    case ND_OBJ_SRC_CONNECT_MODE:
        return param_connect_mode(ctx, req, rsp);
    default:
        return -row->dar;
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
