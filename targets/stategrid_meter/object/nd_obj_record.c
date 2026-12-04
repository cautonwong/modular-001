#include "targets/stategrid_meter/object/nd_obj_record.h"

#include "components/protocol/dl698/nd698_types.h"
#include "domain/events/event_id.h"
#include "targets/stategrid_meter/app/port.h"
#include "targets/stategrid_meter/app/resource_blocks.h"
#include "targets/stategrid_meter/persistence/meter_base_view.h"

/* Record heads moved from mapper_698.c: the first element is the OAD count,
 * the rest are the captured OADs. */
static const uint32_t head_freez[] = { 2, 0x20230200, 0x20210200 };
static const uint32_t head_t0[] = { 5, 0x20220200, 0x201E0200, 0x20200200,
                                    0x20240200, 0x33000200 };
static const uint32_t head_t1[] = { 4, 0x20220200, 0x201E0200, 0x20200200,
                                    0x33000200 };
static const uint32_t head_t3[] = { 6, 0x20220200, 0x201E0200, 0x20200200,
                                    0x20240200, 0x33000200, 0x330C0206 };
static const uint32_t head_t4[] = { 6, 0x20220200, 0x201E0200, 0x20200200,
                                    0x20240200, 0x33000200, 0x33020206 };
static const uint32_t head_t5[] = { 7, 0x20220200, 0x201E0200, 0x20200200,
                                    0x20240200, 0x33000200, 0x33140206,
                                    0x33140207 };
static const uint32_t head_t6[] = { 7, 0x20220200, 0x201E0200, 0x20200200,
                                    0x20240200, 0x33000200, 0x33150206,
                                    0x33150207 };
static const uint32_t head_t7[] = { 9, 0x20220200, 0x201E0200, 0x20200200,
                                    0x20240200, 0x33000200, 0x33100206,
                                    0x33100207, 0x33100208, 0x33100209 };
static const uint32_t head_t8[] = { 6, 0x20220200, 0x201E0200, 0x20200200,
                                    0x20240200, 0x33000200, 0x33110206 };
static const uint32_t head_t9[] = { 7, 0x20220200, 0x201E0200, 0x20200200,
                                    0x20240200, 0x33000200, 0xFFFE0000,
                                    0xFFFE0001 };

#include "targets/stategrid_meter/object/generated/nd_obj_record_table.inc"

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
        return nd_mb_over_current_as_acc_time_ptr(ctx);
    case ND_OBJ_ACC_POWER_OFF_S:
        return nd_mb_power_off_s_acc_time_ptr(ctx);
    case ND_OBJ_ACC_COVER_OPEN_S:
        return nd_mb_cover_open_s_acc_time_ptr(ctx);
    case ND_OBJ_ACC_SWITCH_ERR_S:
        return nd_mb_switch_err_s_acc_time_ptr(ctx);
    case ND_OBJ_ACC_POWER_ABNORMAL_S:
        return nd_mb_power_abnormal_s_acc_time_ptr(ctx);
    case ND_OBJ_ACC_EMU_ERR_S:
        return nd_mb_emu_err_s_acc_time_ptr(ctx);
    case ND_OBJ_ACC_ZERO_LINE_ERR_S:
        return nd_mb_zero_line_err_s_acc_time_ptr(ctx);
    default:
        return NULL;
    }
}
