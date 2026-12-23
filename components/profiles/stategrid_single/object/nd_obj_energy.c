#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Energy family: legacy GET_0_Energy. Attribute 1 answers the logic name,
 * 3/5 the scaler/unit, 2/4 the per-rate energy array or one rate. The rate
 * count is the parameter-block byte the legacy read; a stored 0 or a value
 * above 12 means one rate. Legacy mode 1 (type/length hints) is not part of
 * the object port, so only the value encoding remains. */
static int rate_count(void *ctx)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);
    uint32_t index = get_res(DEV_EEPROM, mbase_block_parameter)
                     + SeasonDay_Para + 3;
    uint8_t stored = 0;
    (void)nd_get_index_port(port, index, &stored, 1);
    if (stored == 0 || stored > 12) {
        return 1;
    }
    return stored + 1;
}
static int64_t energy_value(void *ctx, uint8_t src, uint8_t rate, uint8_t type)
{
    if (src == ND_OBJ_SRC_ACTIVE_ENERGY_SIGNED) {
        return nd_mb_cal_active_energy(ctx, rate, type);
    }
    if (src == ND_OBJ_SRC_ACTIVE_ENERGY_UNSIGNED) {
        return nd_mb_active_energy_tabc(ctx, 0, rate, type, 0);
    }
    if (src == ND_OBJ_SRC_REACTIVE_ENERGY_UNSIGNED) {
        return nd_mb_active_energy_tabc(ctx, 0, rate, type, 1);
    }
    return 0;
}
static uint8_t *put_energy(uint8_t *p, int64_t value, uint8_t attr, int is_signed)
{
    if (attr == 0x02) {
        /* Legacy attr 2 carried the accessor's low 32 bits. */
        int32_t narrow = (int32_t)value;
        *p++ = is_signed ? TYPE_double_long : TYPE_double_long_unsigned;
        uint32_to_buf_msb((uint32_t)narrow, p);
        return p + 4;
    }
    *p++ = is_signed ? TYPE_long64 : TYPE_long64_unsigned;
    uint32_to_buf_msb((uint32_t)((uint64_t)value >> 32), p);
    uint32_to_buf_msb((uint32_t)value, p + 4);
    return p + 8;
}

static __attribute__((noinline)) uint8_t *energy_one(void *ctx,
                                                   const nd_obj_row_t *row,
                                                   uint8_t rate, uint8_t *p)
{
    return put_energy(p, energy_value(ctx, row->src_a, rate,
                                      row->attr == 0x04),
                      row->attr,
                      row->src_a == ND_OBJ_SRC_ACTIVE_ENERGY_SIGNED);
}

static int put_array(void *ctx, const nd_obj_row_t *row, nd_dl698_object_rsp_t *rsp)
{
    int count = rate_count(ctx);
    int width = (row->attr == 0x02) ? 5 : 9;
    uint8_t *p = rsp->data;
    int i;

    if (rsp->capacity < 2 + count * width) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_array;
    *p++ = (uint8_t)count;
    for (i = 0; i < count; i++) {
        p = energy_one(ctx, row, (uint8_t)i, p);
    }
    return (int)(p - rsp->data);
}

static int put_rate(void *ctx, const nd_obj_row_t *row, uint8_t index,
                    nd_dl698_object_rsp_t *rsp)
{
    int count = rate_count(ctx);
    int width = (row->attr == 0x02) ? 5 : 9;
    uint8_t *p;

    if (index == 0 || index > count) {
        return -DAR_OBJECT_UNDEF;
    }
    if (rsp->capacity < width) {
        return -DAR_BUFFER_OVERFLOW;
    }
    p = energy_one(ctx, row, (uint8_t)(index - 1), rsp->data);
    return (int)(p - rsp->data);
}

int nd_obj_get_energy(void *ctx, const nd_obj_row_t *row,
                      const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp)
{
    uint8_t index = (uint8_t)(req->oad & 0xFF);
    uint8_t *p;

    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    switch (row->attr) {
    case 0x01:
        if (rsp->capacity < 4) {
            return -DAR_BUFFER_OVERFLOW;
        }
        return stategrid_698_logic_name(rsp->data, req->oid);
    case 0x03:
    case 0x05:
        if (index != 0) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (rsp->capacity < 3) {
            return -DAR_BUFFER_OVERFLOW;
        }
        p = rsp->data;
        *p++ = TYPE_Scaler_Unit;
        *p++ = (row->attr == 0x03) ? 0xFE : 0xFC;
        *p++ = unit_kWh;
        return 3;
    case 0x02:
    case 0x04:
        if (row->index == 0) {
            return put_array(ctx, row, rsp);
        }
        return put_rate(ctx, row, index, rsp);
    default:
        return -row->dar;
    }
}
