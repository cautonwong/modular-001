#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Variable family SET/ACTION: legacy SET_2_Variable and ACTION_2_Variable.
 * Attribute 4 stores the 2015 follow-report mode word in the meter base and
 * the static EEPROM block, attribute 5 writes the report-mode enum through
 * the record's report-mode address, and method 127 clears the per-channel
 * report state bits with &= ~mask. The generated switch already matched
 * OI/attribute/index and the port registers the programming record, so
 * success returns the consumed wire length and writes no response bytes.
 * The legacy meter-invalid -1 is the model's DAR_OTHERS_ERROR, as in the GET
 * slice. */

static int variable_set_mode(void *ctx, const nd_dl698_object_req_t *req)
{
    void *port;
    uint32_t offset;

    if ((req->data_len < 6) || (req->data[0] != TYPE_bit_string)
        || (req->data[1] != 32)) {
        return -DAR_TYPE_NOT_MATCH;
    }
    mem_swap_cpy(&nd_mbase_report_2015mode(nd_mb_mbase(ctx)), (uint8_t *)req->data + 2, 4);
    port = stategrid_resource_port(ctx);
    offset = get_res(DEV_EEPROM, mbase_block_static_eprom)
             + nd_mb_offset_report_2015mode();
    (void)nd_set_offset_port(port, offset,
                             (uint8_t *)&nd_mbase_report_2015mode(nd_mb_mbase(ctx)), 4);
    report_2015mode_set_from_698(ctx);
    stategrid_event_out_check(ctx);
    return 6;
}

static int variable_set_report_mode(void *ctx,
                                    const nd_dl698_object_req_t *req)
{
    void *port = stategrid_resource_port(ctx);
    nd_obj_record_addr_t addr;
    uint8_t value;

    if (((uint8_t)req->oad != 0) || (req->data_len < 2)
        || (req->data[0] != TYPE_enum)) {
        return -DAR_OTHERS_ERROR;
    }
    if (nd_obj_record_resolve(req->oad, &addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    value = req->data[1];
    if (value > 1) {
        return -DAR_OTHERS_ERROR;
    }
    if (nd_set_index_port(port, addr.report_mode, &value, 1) <= 0) {
        return -DAR_OTHERS_ERROR;
    }
    stategrid_event_out_check(ctx);
    return 2;
}

static int variable_action_confirm(void *ctx,
                                   const nd_dl698_object_req_t *req)
{
    uint8_t channel = (req->channel < FR_698_CHL_NUM) ? req->channel : 0;
    uint32_t mask;

    if ((req->data_len < 6) || (req->data[0] != TYPE_bit_string)
        || (req->data[1] != 32)) {
        return -DAR_TYPE_NOT_MATCH;
    }
    mask = buf_to_uint32_msb((uint8_t *)req->data + 2);
    (nd_mbase_report_2015state(nd_mb_mbase(ctx)))[channel] &= ~mask;
    (void)report_stat_reset_from_698(ctx, mask);
    stategrid_event_out_check(ctx);
    return 6;
}

int nd_obj_set_variable(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    (void)rsp;
    if (!nd_mb_valid(ctx)) return -DAR_OTHERS_ERROR;
    if (req->oid != 0x2015u) return -DAR_RW_REJECT;
    switch (row->attr) {
    case 0x04:
        return variable_set_mode(ctx, req);
    case 0x05:
        return variable_set_report_mode(ctx, req);
    default:
        return -row->dar;
    }
}

int nd_obj_action_variable(void *ctx, const nd_obj_row_t *row,
                           const nd_dl698_object_req_t *req,
                           nd_dl698_object_rsp_t *rsp)
{
    (void)rsp;
    if (!nd_mb_valid(ctx)) return -DAR_OTHERS_ERROR;
    if (req->oid != 0x2015u) return -DAR_RW_REJECT;
    switch (row->attr) {
    case 0x7F:
        return variable_action_confirm(ctx, req);
    default:
        return -row->dar;
    }
}
