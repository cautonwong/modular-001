#include <stdint.h>

#include "components/core/ports/resource_access.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Control family, GET side: legacy GET_8_Control. OI 0x8000 answers the logic
 * name, the Imax protection pair from the parameter block, and the remote
 * alarm/command bit strings; OI 0x8001 answers the relay-protect enum.
 * Attribute 2 index 3 keeps the legacy fall-through to the attribute-4 alarm
 * answer. The EEPROM bytes pass through unchanged. */

#define IMAX_ADDR(id) \
    (get_res(DEV_EEPROM, mbase_block_parameter) + (uint32_t)(id))

static int control_imax(void *ctx, const nd_obj_row_t *row,
                        nd_dl698_object_rsp_t *rsp)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);
    uint8_t *p = rsp->data;

    switch (row->format) {
    case ND_OBJ_FMT_STRUCT2_IMAX:
        if (rsp->capacity < 10) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 2;
        *p++ = TYPE_double_long_unsigned;
        nd_get_index_port(port, IMAX_ADDR(ImaxProtectValue), p, 4);
        p += 4;
        *p++ = TYPE_long_unsigned;
        nd_get_index_port(port, IMAX_ADDR(ImaxProtectTime), p, 2);
        p += 2;
        break;
    case ND_OBJ_FMT_U32:
        if (rsp->capacity < 5) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_double_long_unsigned;
        nd_get_index_port(port, IMAX_ADDR(ImaxProtectValue), p, 4);
        p += 4;
        break;
    case ND_OBJ_FMT_U16:
        if (rsp->capacity < 3) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_long_unsigned;
        nd_get_index_port(port, IMAX_ADDR(ImaxProtectTime), p, 2);
        p += 2;
        break;
    default:
        return -row->dar;
    }
    return (int)(p - rsp->data);
}

static int control_bit_string(uint8_t value, nd_dl698_object_rsp_t *rsp)
{
    if (rsp->capacity < 3) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = TYPE_bit_string;
    rsp->data[1] = 8;
    rsp->data[2] = value;
    return 3;
}

static uint8_t control_alarm_value(void *ctx)
{
    uint8_t status = nd_mbase_sta(nd_mb_mbase(ctx));

    return (status & F_RemoteAlarm) == F_RemoteAlarm ? 0x80 : 0x00;
}

static uint8_t control_command_value(void *ctx)
{
    uint8_t status = nd_mbase_sta(nd_mb_mbase(ctx));

    return (status & REMOTE_CMD_REALAY_OFF_STA) != 0 ? 0x80 : 0x00;
}

int nd_obj_get_control(void *ctx, const nd_obj_row_t *row,
                       const nd_dl698_object_req_t *req,
                       nd_dl698_object_rsp_t *rsp)
{
    uint8_t attr = (uint8_t)((req->oad >> 8) & 0x1F); /* get_OAD_Attribute */
    uint8_t index = (uint8_t)(req->oad & 0xFF);
    uint8_t status;

    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    if (row->attr != attr) {
        return -row->dar;
    }
    switch (attr) {
    case 0x01:
        if (rsp->capacity < 4) {
            return -DAR_BUFFER_OVERFLOW;
        }
        return stategrid_698_logic_name(rsp->data, req->oid);
    case 0x02:
        /* The legacy attr-2 default fell through to the attr-4 alarm answer,
         * so the index-3 bit-string row covers every higher index. */
        if (index != row->index
                && (row->format != ND_OBJ_FMT_BIT8 || index < row->index)) {
            return -row->dar;
        }
        switch (row->format) {
        case ND_OBJ_FMT_STRUCT2_IMAX:
        case ND_OBJ_FMT_U32:
        case ND_OBJ_FMT_U16:
            return control_imax(ctx, row, rsp);
        case ND_OBJ_FMT_BIT8:
            return control_bit_string(control_alarm_value(ctx), rsp);
        case ND_OBJ_FMT_ENUM:
            if (rsp->capacity < 2) {
                return -DAR_BUFFER_OVERFLOW;
            }
            status = nd_mbase_sta(nd_mb_mbase(ctx));
            rsp->data[0] = TYPE_enum;
            rsp->data[1] = (status & F_RemoteRelayOn) != 0 ? 1 : 0;
            return 2;
        default:
            return -row->dar;
        }
    case 0x04:
        return control_bit_string(control_alarm_value(ctx), rsp);
    case 0x05:
        return control_bit_string(control_command_value(ctx), rsp);
    default:
        return -row->dar;
    }
}
