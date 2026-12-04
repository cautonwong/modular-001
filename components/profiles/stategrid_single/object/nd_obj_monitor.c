#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Monitor family: legacy GET_6_Collection, GET_e_Monitor and
 * GET_7_Aggregate. The two voltage objects write only the array header and
 * the type tag; bytes 3..4 of the 5-byte response stay untouched (the
 * ARR1_U16_STALE2 quirk the oracle pins). The aggregate class always
 * answers DAR 6 after the meter-base validity check. */

static int monitor_arr1(uint16_t tag, nd_dl698_object_rsp_t *rsp)
{
    if (rsp->capacity < 5) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = 0x01; /* array */
    rsp->data[1] = 0x01; /* one single-phase element */
    rsp->data[2] = (uint8_t)tag;
    return 5;
}

static int monitor_voltage(void *ctx, const nd_obj_row_t *row,
                           const nd_dl698_object_req_t *req,
                           nd_dl698_object_rsp_t *rsp)
{
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    if (row->attr != 0x02 || (req->oad & 0xFF) != row->index) {
        return -row->dar;
    }
    switch (row->src_a) {
    case ND_OBJ_SRC_COLLECTION_VOLTAGE:
    case ND_OBJ_SRC_MONITOR_VOLTAGE:
        return monitor_arr1(TYPE_long_unsigned, rsp);
    default:
        return -row->dar;
    }
}

int nd_obj_get_collection(void *ctx, const nd_obj_row_t *row,
                          const nd_dl698_object_req_t *req,
                          nd_dl698_object_rsp_t *rsp)
{
    return monitor_voltage(ctx, row, req, rsp);
}

int nd_obj_get_monitor(void *ctx, const nd_obj_row_t *row,
                       const nd_dl698_object_req_t *req,
                       nd_dl698_object_rsp_t *rsp)
{
    return monitor_voltage(ctx, row, req, rsp);
}

int nd_obj_get_aggregate(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    (void)req;
    (void)rsp;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    return -row->dar;
}
