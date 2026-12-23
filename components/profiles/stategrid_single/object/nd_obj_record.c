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

typedef struct {
    const uint8_t *p;
    uint8_t left;
    uint8_t value;
} rec_rle_t;

static uint8_t rec_rle_next(rec_rle_t *it)
{
    if (it->left == 0u) {
        uint8_t c = *it->p++;
        if (c == 0xFFu) {
            uint8_t n = *it->p++;
            if (n == 0u) {
                it->value = 0xFFu;
                it->left = 1u;
            } else {
                it->value = *it->p++;
                it->left = n;
            }
        } else {
            it->value = c;
            it->left = 1u;
        }
    }
    it->left--;
    return it->value;
}

static uint32_t rec_rle_var(rec_rle_t *it)
{
    uint32_t v = 0;
    uint8_t shift = 0;
    uint8_t c;

    do {
        c = rec_rle_next(it);
        v |= (uint32_t)(c & 0x7Fu) << shift;
        shift = (uint8_t)(shift + 7u);
    } while (c & 0x80u);
    return v;
}

static uint16_t record_id_at(const nd_obj_record_t *record, uint8_t column)
{
    size_t index = (size_t)(record - nd_obj_records);
    rec_rle_t it = { k_rec_id_stream + k_rec_id_off[column], 0u, 0u };
    uint32_t value = rec_rle_var(&it);

    while (index-- != 0) {
        uint32_t packed = rec_rle_var(&it);
        int32_t delta = (int32_t)(packed >> 1) ^ -(int32_t)(packed & 1u);
        value = (uint32_t)((int32_t)value + delta);
    }
    return (uint16_t)value;
}

static __attribute__((noinline)) uint32_t record_id_addr(
    uint32_t base, const nd_obj_record_t *record, uint8_t column)
{
    uint16_t id = record_id_at(record, column);

    return id ? base + id : 0;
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
    uint16_t flags = record->flags;
    uint8_t save_device = (uint8_t)((flags >> 2) & 0x03u);
    uint8_t save_block = (uint8_t)((flags >> 4) & 0x1Fu);
    save = record_id_at(record, 0);
    seq = record_id_at(record, 2);
    if ((flags >> 9) & 1u) {
        save = (uint16_t)(save + get_OAD_Schem(oad));
        seq = (uint16_t)(seq + get_OAD_Schem(oad));
    }
    out->save = ((uint32_t)save_device << 24) |
                ((uint32_t)save_block << 16) | save;
    parameter_base = ((uint32_t)DEV_EEPROM << 24) |
                     ((uint32_t)mbase_block_parameter << 16);
    /* Capture and sequence are unconditional in get_record_id_info; the
     * other ids only produce an address when they are non-zero. */
    out->capture = parameter_base + record_id_at(record, 1);
    out->seq = parameter_base + seq;
    out->period = record_id_addr(parameter_base, record, 3);
    out->depth = record_id_addr(parameter_base, record, 4);
    out->report_flag = record_id_addr(parameter_base, record, 5);
    out->report_mode = record_id_addr(parameter_base, record, 6);
    return 0;
}

const uint32_t *nd_obj_record_head(const nd_obj_record_t *record)
{
    return record != NULL ? k_record_heads[record->head] : NULL;
}

uint32_t *nd_obj_record_acc_time(void *ctx, const nd_obj_record_t *record)
{
    static const uint16_t acc_off[] = {
        (uint16_t)nd_mbase_offset_CoverOpenS_acc_time(),
        (uint16_t)nd_mbase_offset_EmuErrS_acc_time(),
        (uint16_t)nd_mbase_offset_OverCurrentAS_acc_time(),
        (uint16_t)nd_mbase_offset_PowerAbnormalS_acc_time(),
        (uint16_t)nd_mbase_offset_PowerOffS_acc_time(),
        (uint16_t)nd_mbase_offset_SwitchErrS_acc_time(),
        (uint16_t)nd_mbase_offset_ZeroLineErrS_acc_time(),
    };
    uint8_t kind = (uint8_t)((record->flags >> 10) & 0x07u);

    if (kind == ND_OBJ_ACC_NONE || kind > ND_OBJ_ACC_ZERO_LINE_ERR_S) {
        return NULL;
    }
    return (uint32_t *)((uint8_t *)nd_mb_mbase(ctx) + acc_off[kind - 1u]);
}
