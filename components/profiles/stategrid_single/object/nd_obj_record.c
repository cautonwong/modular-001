#include "components/profiles/stategrid_single/object/nd_obj_record.h"

#include "components/protocol/dl698/nd698_types.h"
#include "domains/telemetry/events/event_id.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Record heads moved from mapper_698.c: the first element is the OAD count,
 * the rest are the captured OADs. */
#include "nd_obj_record_heads.inc"

#include "components/profiles/stategrid_single/object/generated/nd_obj_record_table.inc"

const nd_obj_record_t *nd_obj_record_find(uint32_t oad)
{
    return nd_obj_record_lookup((uint16_t)(oad >> 16));
}

int nd_obj_record_resolve(uint32_t oad, nd_obj_record_addr_t *out)
{
    const nd_obj_record_t *record = nd_obj_record_find(oad);
    uint32_t parameter_base;
    uint16_t save;
    uint16_t seq;

    if (record == NULL) {
        return -1;
    }
    save = record->save_id;
    seq = record->seq_id;
    if (record->scheme) {
        save = (uint16_t)(save + get_OAD_Schem(oad));
        seq = (uint16_t)(seq + get_OAD_Schem(oad));
    }
    out->save = ((uint32_t)record->save_device << 24) |
                ((uint32_t)record->save_block << 16) | save;
    parameter_base = ((uint32_t)DEV_EEPROM << 24) |
                     ((uint32_t)mbase_block_parameter << 16);
    /* Capture and sequence are unconditional in get_record_id_info; the
     * other ids only produce an address when they are non-zero. */
    out->capture = parameter_base + record->capture_id;
    out->seq = parameter_base + seq;
    out->period = record->period_id ? parameter_base + record->period_id : 0;
    out->depth = record->depth_id ? parameter_base + record->depth_id : 0;
    out->report_flag = (record->report_flag_id
                        ? parameter_base + record->report_flag_id : 0);
    out->report_mode = (record->report_mode_id
                        ? parameter_base + record->report_mode_id : 0);
    return 0;
}

uint32_t *nd_obj_record_acc_time(void *ctx, const nd_obj_record_t *record)
{
    switch (record->acc_time) {
    case ND_OBJ_ACC_OVER_CURRENT_AS:
        return &nd_mbase_OverCurrentAS_acc_time(nd_mb_mbase(ctx));
    case ND_OBJ_ACC_POWER_OFF_S:
        return &nd_mbase_PowerOffS_acc_time(nd_mb_mbase(ctx));
    case ND_OBJ_ACC_COVER_OPEN_S:
        return &nd_mbase_CoverOpenS_acc_time(nd_mb_mbase(ctx));
    case ND_OBJ_ACC_SWITCH_ERR_S:
        return &nd_mbase_SwitchErrS_acc_time(nd_mb_mbase(ctx));
    case ND_OBJ_ACC_POWER_ABNORMAL_S:
        return &nd_mbase_PowerAbnormalS_acc_time(nd_mb_mbase(ctx));
    case ND_OBJ_ACC_EMU_ERR_S:
        return &nd_mbase_EmuErrS_acc_time(nd_mb_mbase(ctx));
    case ND_OBJ_ACC_ZERO_LINE_ERR_S:
        return &nd_mbase_ZeroLineErrS_acc_time(nd_mb_mbase(ctx));
    default:
        return NULL;
    }
}
