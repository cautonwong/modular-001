#include <time.h>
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
void nd_obj_put_tm(uint8_t *p, const struct tm *t)
{
    uint32_t year = (uint32_t)(t->tm_year + 1900);
    p[0] = TYPE_date_time_s; p[1] = (uint8_t)(year >> 8); p[2] = (uint8_t)year;
    p[3] = (uint8_t)(t->tm_mon + 1); p[4] = (uint8_t)t->tm_mday;
    p[5] = (uint8_t)t->tm_hour; p[6] = (uint8_t)t->tm_min; p[7] = (uint8_t)t->tm_sec;
}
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

int nd_obj_record_resolve(uint32_t oad, nd_obj_record_addr_t *out)
{
    const nd_obj_record_t *record = nd_obj_record_find(oad);
    uint32_t parameter_base;
    uint32_t ids[7];
    uint16_t save;
    uint16_t seq;
    unsigned int col;

    if (record == NULL) {
        return -1;
    }
    uint16_t flags = record->flags;
    uint8_t save_device = (uint8_t)((flags >> 2) & 0x03u);
    uint8_t save_block = (uint8_t)((flags >> 4) & 0x1Fu);
    for (col = 0; col < 7; col++) {
        ids[col] = record_id_at(record, (uint8_t)col);
    }
    save = (uint16_t)ids[0];
    seq = (uint16_t)ids[2];
    if ((flags >> 9) & 1u) {
        uint16_t scheme = get_OAD_Schem(oad);
        save = (uint16_t)(save + scheme);
        seq = (uint16_t)(seq + scheme);
    }
    out->save = ((uint32_t)save_device << 24) |
                ((uint32_t)save_block << 16) | save;
    parameter_base = ((uint32_t)DEV_EEPROM << 24) |
                     ((uint32_t)mbase_block_parameter << 16);
    out->capture = parameter_base + ids[1];
    out->seq = parameter_base + seq;
    out->period = ids[3] ? parameter_base + ids[3] : 0;
    out->depth = ids[4] ? parameter_base + ids[4] : 0;
    out->report_flag = ids[5] ? parameter_base + ids[5] : 0;
    out->report_mode = ids[6] ? parameter_base + ids[6] : 0;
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
