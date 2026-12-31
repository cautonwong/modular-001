#include <stddef.h>
#include <time.h>
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/protocol/dl698/nd698_types.h"
#include "domains/telemetry/events/event_id.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

#include "nd_obj_record_heads.inc"
#include "components/profiles/stategrid_single/object/generated/nd_obj_record_table.inc"

_Static_assert(offsetof(nd_obj_record_addr_t, report_mode) == 6u * sizeof(uint32_t)
                   && sizeof(nd_obj_record_addr_t) == 7u * sizeof(uint32_t),
               "nd_obj_record_addr_t must be 7 contiguous uint32_t fields");

void nd_obj_put_tm(uint8_t *p, const struct tm *t)
{
    uint32_t year = (uint32_t)(t->tm_year + 1900);
    p[0] = TYPE_date_time_s;
    p[1] = (uint8_t)(year >> 8);
    p[2] = (uint8_t)year;
    p[3] = (uint8_t)(t->tm_mon + 1);
    p[4] = (uint8_t)t->tm_mday;
    p[5] = (uint8_t)t->tm_hour;
    p[6] = (uint8_t)t->tm_min;
    p[7] = (uint8_t)t->tm_sec;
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
            it->value = n == 0u ? 0xFFu : *it->p++;
            it->left = n == 0u ? 1u : n;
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
    uint32_t v = 0u;
    uint8_t shift = 0u, c;
    do {
        c = rec_rle_next(it);
        v |= (uint32_t)(c & 0x7Fu) << shift;
        shift = (uint8_t)(shift + 7u);
    } while (c & 0x80u);
    return v;
}

int nd_obj_record_resolve(uint32_t oad, nd_obj_record_addr_t *out)
{
    const nd_obj_record_t *record = nd_obj_record_find(oad);
    if (record == NULL) {
        return -1;
    }
    size_t idx = (size_t)(record - nd_obj_records);
    uint32_t *dst = &out->save;
    for (uint8_t col = 0u; col < 7u; col++) {
        rec_rle_t it = { k_rec_id_stream + k_rec_id_off[col], 0u, 0u };
        uint32_t v = rec_rle_var(&it);
        for (size_t n = idx; n != 0u; n--) {
            uint32_t packed = rec_rle_var(&it);
            v += (uint32_t)((int32_t)(packed >> 1) ^ -(int32_t)(packed & 1u));
        }
        dst[col] = (uint16_t)v;
    }
    uint16_t flags = record->flags;
    if ((flags >> 9) & 1u) {
        uint16_t scheme = get_OAD_Schem(oad);
        out->save = (uint16_t)(out->save + scheme);
        out->seq = (uint16_t)(out->seq + scheme);
    }
    out->save |= ((uint32_t)((flags >> 2) & 0x03u) << 24)
                 | ((uint32_t)((flags >> 4) & 0x1Fu) << 16);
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
    return (uint32_t *)(void *)((uint8_t *)nd_mb_mbase(ctx) + acc_off[kind - 1u]);
}
