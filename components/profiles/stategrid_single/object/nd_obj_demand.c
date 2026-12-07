#include <string.h>

#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/demand_adapter.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Demand family: legacy GET_1_Demand. Attribute 1 answers the logic name,
 * attribute 3 the scaler/unit, attribute 2 the six-member demand structure
 * from the demand adapter. The OAD index is the adapter's business (the
 * interval and sliding objects differ only there); other indexes make the
 * adapter return NULL, which answers DAR 6. Raw values are 0.1 W, the
 * scaler is -1, and a zero maximum/start time encodes as a zero date. */

static uint8_t *put_u32(uint8_t *p, uint32_t value)
{
    mem_swap_cpy(p, (uint8_t *)&value, 4);
    return p + 4;
}

static uint8_t *put_time(uint8_t *p, uint32_t seconds)
{
    struct tm time;

    *p++ = TYPE_date_time_s;
    if (seconds == 0) {
        memset(p, 0, 7);
        return p + 7;
    }
    rtc_localtime(seconds, &time);
    *p++ = (uint8_t)((time.tm_year + 1900) >> 8);
    *p++ = (uint8_t)(time.tm_year + 1900);
    *p++ = (uint8_t)(time.tm_mon + 1);
    *p++ = (uint8_t)time.tm_mday;
    *p++ = (uint8_t)time.tm_hour;
    *p++ = (uint8_t)time.tm_min;
    *p++ = (uint8_t)time.tm_sec;
    return p;
}

int nd_obj_get_demand(void *ctx, const nd_obj_row_t *row,
                      const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *context = (stategrid_context_t *)ctx;
    const nd_demand_view_t *view;
    uint8_t *p = rsp->data;

    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    switch (row->attr) {
    case 0x01:
        if (rsp->capacity < 4) {
            return -DAR_BUFFER_OVERFLOW;
        }
        return stategrid_698_logic_name(rsp->data, req->oid);
    case 0x02:
        view = nd_demand_adapter_view(nd_sg_profile_demand(context), req->oad);
        if (view == NULL) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (rsp->capacity < 38) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 6;
        *p++ = TYPE_double_long_unsigned;
        p = put_u32(p, view->value);
        *p++ = TYPE_double_long_unsigned;
        p = put_u32(p, view->fee_value);
        *p++ = TYPE_double_long_unsigned;
        p = put_u32(p, view->max_value);
        *p++ = TYPE_double_long_unsigned;
        p = put_u32(p, view->max_fee_value);
        p = put_time(p, view->max_time);
        p = put_time(p, view->start_time);
        return (int)(p - rsp->data);
    case 0x03:
        if (rsp->capacity < 3) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_Scaler_Unit;
        *p++ = 0xFF; /* -1: raw unit is 0.1 W */
        *p++ = unit_W;
        return (int)(p - rsp->data);
    default:
        return -row->dar;
    }
}
