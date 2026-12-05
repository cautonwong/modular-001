#include <string.h>

#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Variable family: legacy GET_2_Variable. The generated switch already
 * matched OI and attribute and, where the catalog has several rows for one
 * attribute, the index; this file owns the encoding and the remaining legacy
 * index rules. Attribute 1 is the logic name, attribute 3 the legacy
 * scaler/unit table moved here verbatim, and attribute 2 the meter-base
 * value. Array rows repeat one scalar value except 0x2014, whose elements are
 * the seven run-state words. Run-state words copy in host order exactly as
 * the legacy did; every other value is byte-swapped. The six record OIs
 * answer only a no-context request. */

static const struct {
    uint16_t oi;
    int8_t convert;
    uint8_t unit;
} variable_scalers[] = {
    { 0x2000, -1, unit_V },
    { 0x2001, -3, unit_A },
    { 0x2004, -1, unit_W },
    { 0x2006, -1, unit_VA },
    { 0x2007, -1, unit_W },
    { 0x200A, -3, unit_undefined },
    { 0x200F, -2, unit_Hz },
    { 0x2010, -1, unit_tempture },
    { 0x2011, -2, unit_V },
    { 0x2013, 0, unit_minute },
    { 0x2014, 0, unit_undefined },
    { 0x2015, 0, 0 },
    { 0x2031, -2, unit_kWh },
    { 0x2040, 0, unit_undefined },
    { 0x2041, 0, unit_undefined },
};

/* A-XDR scalar as the legacy wrote it: tag, then the storage bytes reversed. */
static uint8_t *put_be(uint8_t *p, uint8_t tag, uint8_t *raw, uint16_t len)
{
    *p++ = tag;
    mem_swap_cpy(p, raw, len);
    return p + len;
}

/* Copies the meter-base storage bytes the legacy idbuf pointed at. The wire
 * length always comes from the row format, so a uint32 store read as a
 * 16-bit type contributes its low two bytes on this little-endian target. */
static void variable_measurement(void *ctx, uint8_t src, uint8_t *raw)
{
    int32_t s32;
    uint32_t u32;
    uint16_t u16;

    switch (src) {
    case ND_OBJ_SRC_VOLTAGE_AC:
        u32 = nd_mbase_voltage_ac(nd_mb_mbase(ctx));
        memcpy(raw, &u32, 4);
        break;
    case ND_OBJ_SRC_CURRENT_L:
        s32 = nd_mbase_current_l(nd_mb_mbase(ctx));
        memcpy(raw, &s32, 4);
        break;
    case ND_OBJ_SRC_CURRENT_N:
        s32 = nd_mbase_current_n(nd_mb_mbase(ctx));
        memcpy(raw, &s32, 4);
        break;
    case ND_OBJ_SRC_ACTIVE_POWER:
        s32 = nd_mbase_active_power(nd_mb_mbase(ctx));
        memcpy(raw, &s32, 4);
        break;
    case ND_OBJ_SRC_APPARENT_POWER:
        u32 = nd_mbase_apparent_power(nd_mb_mbase(ctx));
        memcpy(raw, &u32, 4);
        break;
    case ND_OBJ_SRC_ACTIVE_AVG_POWER:
        s32 = nd_mbase_active_avg_power(nd_mb_mbase(ctx));
        memcpy(raw, &s32, 4);
        break;
    case ND_OBJ_SRC_POWER_FACTOR:
        s32 = nd_mbase_power_factor(nd_mb_mbase(ctx));
        memcpy(raw, &s32, 4);
        break;
    case ND_OBJ_SRC_FREQUENCY:
        u32 = nd_mbase_frequency(nd_mb_mbase(ctx));
        memcpy(raw, &u32, 4);
        break;
    case ND_OBJ_SRC_TEMPERATURE:
        s32 = nd_mbase_temperature(nd_mb_mbase(ctx));
        memcpy(raw, &s32, 4);
        break;
    case ND_OBJ_SRC_VOLTAGE_BATTERY:
        u32 = nd_mbase_voltage_battery(nd_mb_mbase(ctx));
        memcpy(raw, &u32, 4);
        break;
    case ND_OBJ_SRC_MONTH_ENERGY:
        u32 = nd_mbase_MonthEnegery(nd_mb_mbase(ctx));
        memcpy(raw, &u32, 4);
        break;
    case ND_OBJ_SRC_CMD_DOSTATE:
        u16 = nd_mbase_cmd_dostate(nd_mb_mbase(ctx));
        memcpy(raw, &u16, 2);
        break;
    case ND_OBJ_SRC_CMD_ERRSTATE:
        u16 = nd_mbase_cmd_errstate(nd_mb_mbase(ctx));
        memcpy(raw, &u16, 2);
        break;
    default:
        memset(raw, 0, 4);
        break;
    }
}

static int variable_battery_time(void *ctx, nd_dl698_object_rsp_t *rsp)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);
    uint32_t seconds = 0;
    uint32_t address;
    uint8_t *p = rsp->data;

    if (rsp->capacity < 5) {
        return -DAR_BUFFER_OVERFLOW;
    }
    address = get_res(DEV_EEPROM, mbase_block_parameter) + Bat_UseTime;
    nd_get_index_port(port, address, (uint8_t *)&seconds, 4);
    seconds /= 60;
    *p++ = TYPE_double_long_unsigned;
    mem_swap_cpy(p, &seconds, 4);
    return 5;
}

static int variable_report_state(void *ctx, const nd_dl698_object_req_t *req,
                                 nd_dl698_object_rsp_t *rsp)
{
    uint8_t channel = (req->channel < FR_698_CHL_NUM) ? req->channel : 0;
    uint8_t *p = rsp->data;

    if (rsp->capacity < 6) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_bit_string;
    *p++ = 32;
    p += uint32_to_buf_msb((nd_mbase_report_2015state(nd_mb_mbase(ctx)))[channel], p);
    return (int)(p - rsp->data);
}

static int variable_report_2015_mode(void *ctx, nd_dl698_object_rsp_t *rsp)
{
    uint8_t *p = rsp->data;

    if (rsp->capacity < 6) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_bit_string;
    *p++ = 32;
    p += uint32_to_buf_msb(nd_mbase_report_2015mode(nd_mb_mbase(ctx)), p);
    return (int)(p - rsp->data);
}

static int variable_report_flag(void *ctx, const nd_dl698_object_req_t *req,
                                nd_dl698_object_rsp_t *rsp)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);
    nd_obj_record_addr_t addr;
    uint8_t value = 0;
    uint8_t *p = rsp->data;

    if (rsp->capacity < 2) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (nd_obj_record_resolve(req->oad, &addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (addr.report_mode != 0) {
        nd_get_index_port(port, addr.report_mode, &value, 1);
    }
    if (value == 0xFF) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    *p++ = TYPE_enum;
    *p++ = value;
    return 2;
}

static int variable_now(void *ctx, nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *context = (stategrid_context_t *)ctx;
    uint32_t year;
    uint8_t *p = rsp->data;

    if (rsp->capacity < 8) {
        return -DAR_BUFFER_OVERFLOW;
    }
    year = (uint32_t)(nd_sg_profile_time(context)->tm_year + 1900);
    *p++ = TYPE_date_time_s;
    *p++ = (uint8_t)(year >> 8);
    *p++ = (uint8_t)year;
    *p++ = (uint8_t)(nd_sg_profile_time(context)->tm_mon + 1);
    *p++ = (uint8_t)nd_sg_profile_time(context)->tm_mday;
    *p++ = (uint8_t)nd_sg_profile_time(context)->tm_hour;
    *p++ = (uint8_t)nd_sg_profile_time(context)->tm_min;
    *p++ = (uint8_t)nd_sg_profile_time(context)->tm_sec;
    return (int)(p - rsp->data);
}

static int variable_value(void *ctx, const nd_obj_row_t *row,
                          const nd_dl698_object_req_t *req,
                          nd_dl698_object_rsp_t *rsp)
{
    uint8_t raw[4];
    uint8_t *p = rsp->data;
    uint8_t i;

    switch (row->format) {
    case ND_OBJ_FMT_ARR1_U16:
        if (rsp->capacity < 5) {
            return -DAR_BUFFER_OVERFLOW;
        }
        variable_measurement(ctx, row->src_a, raw);
        *p++ = TYPE_array;
        *p++ = 1;
        p = put_be(p, TYPE_long_unsigned, raw, 2);
        return (int)(p - rsp->data);
    case ND_OBJ_FMT_ARR1_I32:
        if (rsp->capacity < 7) {
            return -DAR_BUFFER_OVERFLOW;
        }
        variable_measurement(ctx, row->src_a, raw);
        *p++ = TYPE_array;
        *p++ = 1;
        p = put_be(p, TYPE_double_long, raw, 4);
        return (int)(p - rsp->data);
    case ND_OBJ_FMT_ARR2_I32:
        if (rsp->capacity < 12) {
            return -DAR_BUFFER_OVERFLOW;
        }
        variable_measurement(ctx, row->src_a, raw);
        *p++ = TYPE_array;
        *p++ = 2;
        for (i = 0; i < 2; i++) {
            p = put_be(p, TYPE_double_long, raw, 4);
        }
        return (int)(p - rsp->data);
    case ND_OBJ_FMT_ARR2_I16:
        if (rsp->capacity < 8) {
            return -DAR_BUFFER_OVERFLOW;
        }
        variable_measurement(ctx, row->src_a, raw);
        *p++ = TYPE_array;
        *p++ = 2;
        for (i = 0; i < 2; i++) {
            p = put_be(p, TYPE_long, raw, 2);
        }
        return (int)(p - rsp->data);
    case ND_OBJ_FMT_ARR7_BIT16:
        if (rsp->capacity < 30) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = 7;
        for (i = 1; i < 8; i++) {
            *p++ = TYPE_bit_string;
            *p++ = 16;
            memcpy(p, &(nd_mbase_run_state(nd_mb_mbase(ctx)))[i], 2);
            p += 2;
        }
        return (int)(p - rsp->data);
    case ND_OBJ_FMT_U16:
        if (rsp->capacity < 3) {
            return -DAR_BUFFER_OVERFLOW;
        }
        variable_measurement(ctx, row->src_a, raw);
        p = put_be(p, TYPE_long_unsigned, raw, 2);
        return (int)(p - rsp->data);
    case ND_OBJ_FMT_I16:
        if (rsp->capacity < 3) {
            return -DAR_BUFFER_OVERFLOW;
        }
        variable_measurement(ctx, row->src_a, raw);
        p = put_be(p, TYPE_long, raw, 2);
        return (int)(p - rsp->data);
    case ND_OBJ_FMT_I32:
        if (rsp->capacity < 5) {
            return -DAR_BUFFER_OVERFLOW;
        }
        variable_measurement(ctx, row->src_a, raw);
        p = put_be(p, TYPE_double_long, raw, 4);
        return (int)(p - rsp->data);
    case ND_OBJ_FMT_U32:
        if (row->src_a == ND_OBJ_SRC_PARAM_BAT_USE_TIME) {
            return variable_battery_time(ctx, rsp);
        }
        if (rsp->capacity < 5) {
            return -DAR_BUFFER_OVERFLOW;
        }
        variable_measurement(ctx, row->src_a, raw);
        p = put_be(p, TYPE_double_long_unsigned, raw, 4);
        return (int)(p - rsp->data);
    case ND_OBJ_FMT_BIT16:
        if (rsp->capacity < 4) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_bit_string;
        *p++ = 16;
        if (row->src_a == ND_OBJ_SRC_RUN_STATE) {
            memcpy(p, &(nd_mbase_run_state(nd_mb_mbase(ctx)))[row->src_b], 2);
        } else {
            variable_measurement(ctx, row->src_a, raw);
            mem_swap_cpy(p, raw, 2);
        }
        p += 2;
        return (int)(p - rsp->data);
    case ND_OBJ_FMT_BIT32:
        return variable_report_state(ctx, req, rsp);
    case ND_OBJ_FMT_U32_ONES:
        if (!req->no_context) {
            return -row->dar;
        }
        if (rsp->capacity < 5) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_double_long_unsigned;
        memset(p, 0xFF, 4);
        p += 4;
        return (int)(p - rsp->data);
    case ND_OBJ_FMT_DATETIME_S:
        if (!req->no_context) {
            return -row->dar;
        }
        return variable_now(ctx, rsp);
    case ND_OBJ_FMT_NULL:
        if (!req->no_context) {
            return -row->dar;
        }
        if (rsp->capacity < 1) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p = TYPE_null;
        return 1;
    default:
        return -row->dar;
    }
}

static int variable_scaler(uint16_t oi, nd_dl698_object_rsp_t *rsp)
{
    size_t i;
    uint8_t *p = rsp->data;

    if (rsp->capacity < 3) {
        return -DAR_BUFFER_OVERFLOW;
    }
    for (i = 0; i < sizeof(variable_scalers) / sizeof(variable_scalers[0]);
         i++) {
        if (variable_scalers[i].oi == oi) {
            *p++ = TYPE_Scaler_Unit;
            *p++ = (uint8_t)variable_scalers[i].convert;
            *p++ = variable_scalers[i].unit;
            return (int)(p - rsp->data);
        }
    }
    return -DAR_OBJECT_NOT_EXIST;
}

/* The generated switch filters the index only where the catalog has several
 * rows for one attribute; the legacy rejected every other out-of-range index
 * itself. Logic names ignored the index, and the legacy read the two 0x2015
 * BIT32 attributes (report state and mode) without one. */
static int variable_index_ok(const nd_obj_row_t *row, uint16_t oi, uint8_t index)
{
    if (row->attr == 0x01) {
        return 1;
    }
    if ((oi == 0x2015) && (row->format == ND_OBJ_FMT_BIT32)) {
        return 1;
    }
    return index == row->index;
}

int nd_obj_get_variable(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    uint8_t index = (uint8_t)req->oad;

    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    if ((row->attr == 0x05) && (index != 0)) {
        return -DAR_OTHERS_ERROR;
    }
    if (!variable_index_ok(row, req->oid, index)) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    switch (row->attr) {
    case 0x01:
        if (rsp->capacity < 4) {
            return -DAR_BUFFER_OVERFLOW;
        }
        return stategrid_698_logic_name(rsp->data, req->oid);
    case 0x02:
        return variable_value(ctx, row, req, rsp);
    case 0x03:
        return variable_scaler(req->oid, rsp);
    case 0x04:
        if (row->format == ND_OBJ_FMT_BIT32) {
            return variable_report_2015_mode(ctx, rsp);
        }
        return variable_value(ctx, row, req, rsp);
    case 0x05:
        return variable_report_flag(ctx, req, rsp);
    default:
        return -row->dar;
    }
}
