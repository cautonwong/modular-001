#include <string.h>
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/object/nd_obj_freeze.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "components/profiles/stategrid_single/object/nd_obj_meter_type.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

#define FROZEN_CAPTURE_MAX 200u
#define FROZEN_DEPTH_LEN (1u + 2u * 15u)
#define FROZEN_ENTRY_LEN 11u
#define FROZEN_MODE_SET 0u
#define FROZEN_MODE_ADD_ONE 1u
#define FROZEN_MODE_ADD_MULTI 2u

typedef struct {
    const nd_obj_record_t *record;
    nd_obj_record_addr_t addr;
    uint8_t capture[FROZEN_CAPTURE_MAX];
    uint8_t period[3 * 8];
    uint8_t depth[FROZEN_DEPTH_LEN];
} frozen_tables_t;

static uint8_t frozen_maxnum(const nd_obj_record_t *record)
{
    return (uint8_t)((record->capture_len - 1u) >> 2);
}

static int frozen_load(void *ctx, uint32_t oad, frozen_tables_t *t, int load)
{
    memset(t, 0, sizeof(*t));
    t->record = nd_obj_record_find(oad);
    if (t->record == NULL || nd_obj_record_resolve(oad, &t->addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (load) {
        void *port = stategrid_resource_port((stategrid_context_t *)ctx);
        sg_param_read(port, (uint16_t)t->addr.capture, t->capture,
                      t->record->capture_len);
        sg_param_read(port, (uint16_t)t->addr.period, t->period,
                      t->record->period_len);
        sg_param_read(port, (uint16_t)t->addr.depth, t->depth,
                      t->record->depth_len);
    }
    return 0;
}

static int frozen_store(void *ctx, uint32_t oad, frozen_tables_t *t,
                        int store_depth)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    sg_param_write(port, (uint16_t)t->addr.period, t->period,
                   t->record->period_len);
    sg_param_write(port, (uint16_t)t->addr.capture, t->capture,
                   t->record->capture_len);
    if (store_depth) {
        sg_param_write(port, (uint16_t)t->addr.depth, t->depth,
                       t->record->depth_len);
    }
    return modify_capture_clr_pro(ctx, oad);
}

int nd_obj_get_frozen(void *ctx, const nd_obj_row_t *row,
                      const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp)
{
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    if (row->attr == 0x03u) {
        frozen_tables_t t;
        uint8_t *p = rsp->data;
        uint8_t is_minute = (uint8_t)((uint16_t)(req->oad >> 16) == 0x5002u);

        if (frozen_load(ctx, req->oad, &t, 1) < 0) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        uint8_t num = t.capture[0];
        if (rsp->capacity < (uint16_t)(2u + num * FROZEN_ENTRY_LEN)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        if (num > frozen_maxnum(t.record)) {
            return -DAR_OTHERS_ERROR;
        }
        *p++ = num;
        const uint8_t *cap = t.capture + 1;
        for (uint8_t i = 0u; i < num; i++, cap += 4) {
            uint8_t scheme = is_minute ? (uint8_t)((cap[2] >> 5) & 0x07u) : 0u;
            *p++ = TYPE_structure;
            *p++ = 3u;
            *p++ = TYPE_long_unsigned;
            *p++ = t.period[scheme * 3u + 1u];
            *p++ = t.period[scheme * 3u + 2u];
            *p++ = TYPE_OAD;
            memcpy(p, cap, 4u);
            p += 4;
            *p++ = TYPE_long_unsigned;
            *p++ = t.depth[scheme * 2u];
            *p++ = t.depth[scheme * 2u + 1u];
        }
        return (int)(p - rsp->data);
    }
    if (row->attr == 0x01u || row->attr == 0x02u) {
        if (nd_obj_record_find(req->oad) == NULL) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (row->attr == 0x02u) {
            return -DAR_RW_REJECT;
        }
        return rsp->capacity < 4u ? -DAR_BUFFER_OVERFLOW
                                  : (int)stategrid_698_logic_name(rsp->data, req->oid);
    }
    return -row->dar;
}

static int frozen_apply(void *ctx, uint32_t oad, const uint8_t *data,
                        uint16_t len, uint8_t mode)
{
    frozen_tables_t t;
    const uint8_t *p = data;
    uint16_t oi = (uint16_t)(oad >> 16);
    uint8_t is_set = (uint8_t)(mode == FROZEN_MODE_SET);
    uint8_t is_one = (uint8_t)(mode == FROZEN_MODE_ADD_ONE);
    uint8_t is_multi = (uint8_t)(mode == FROZEN_MODE_ADD_MULTI);
    uint8_t num = 1u;
    uint16_t rem = len;

    if (frozen_load(ctx, oad, &t, !is_set) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    uint8_t maxnum = frozen_maxnum(t.record);
    if (!is_one) {
        if (len < 2u || p[0] != TYPE_array) {
            return -DAR_OTHERS_ERROR;
        }
        num = p[1];
        p += 2;
        rem = (uint16_t)(len - 2u);
        if (is_set) {
            if (num > maxnum) {
                return -DAR_OTHERS_ERROR;
            }
        } else if (num > maxnum || t.capture[0] > maxnum - num) {
            return -DAR_BUFFER_OVERFLOW;
        }
    }
    for (uint8_t i = 0u; i < num; i++, p += 13) {
        if (rem < 13u || p[0] != TYPE_structure || p[1] != 3u
            || p[2] != TYPE_long_unsigned || p[5] != TYPE_OAD
            || p[10] != TYPE_long_unsigned) {
            return is_set ? -DAR_TYPE_NOT_MATCH : -DAR_OTHERS_ERROR;
        }
        rem = (uint16_t)(rem - 13u);
        uint16_t period_value = buf_to_uint16_msb((uint8_t *)(uintptr_t)p + 3);
        uint32_t capture_oad = buf_to_uint32_msb((uint8_t *)(uintptr_t)p + 6);
        uint16_t depth_value = buf_to_uint16_msb((uint8_t *)(uintptr_t)p + 11);
        uint8_t scheme = (uint8_t)((capture_oad >> 13) & 0x07u);
        uint8_t poff = (uint8_t)(scheme * 3u);
        uint8_t doff = (oi == 0x5002u) ? (uint8_t)(scheme * 2u) : 0u;

        if ((!is_multi
             && nd_obj_oi_meter_type_valid(ctx, (uint16_t)(capture_oad >> 16)) < 0)
            || !nd_sg698_oad_supported(ctx, capture_oad)) {
            return -DAR_RW_REJECT;
        }
        if (is_one) {
            uint16_t cls = (uint16_t)(0xF000u & (capture_oad >> 16));
            if (cls >= 0x8000u && cls != 0xF000u) {
                return -DAR_RW_REJECT;
            }
            if (t.capture[0] >= maxnum) {
                return -DAR_OTHERS_ERROR;
            }
        }
        if (period_check1(oi, &period_value) != 1
            || !period_check2(scheme, period_value, t.period)) {
            return -DAR_OTHERS_ERROR;
        }
        if (!capture_check(capture_oad, t.capture)) {
            return is_multi ? -DAR_OTHERS_ERROR : -DAR_RW_REJECT;
        }
        uint16_to_buf_msb(period_value, t.period + poff + 1u);
        t.period[poff]++;
        uint32_to_buf_msb(capture_oad, t.capture + t.capture[0] * 4u + 1u);
        t.capture[0]++;
        if ((oi != 0x5002u && scheme != 0u)
            || ((!is_set || i != 0u) && t.period[poff] > 1u
                && depth_value != buf_to_uint16_msb(t.depth + doff))) {
            return -DAR_OTHERS_ERROR;
        }
        uint16_to_buf_msb(depth_value, t.depth + doff);
    }
    nd_freeze_key_t key;
    if (nd_obj_freeze_key(oad, &key) < 0
        || nd_freeze_record_size_sectors(ctx, key, t.capture, t.depth) <= 0) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (frozen_store(ctx, oad, &t, 1) < 0 && !is_set) {
        return -DAR_OTHERS_ERROR;
    }
    return is_one ? 13 : (int)(2u + num * 13u);
}

int nd_obj_set_frozen(void *ctx, const nd_obj_row_t *row,
                      const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp)
{
    (void)rsp;
    if ((req->oad & 0xFFu) != 0u || row->attr != 0x03u) {
        return -DAR_RW_REJECT;
    }
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    return frozen_apply(ctx, req->oad, req->data, req->data_len, FROZEN_MODE_SET);
}

int nd_obj_action_frozen(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    (void)rsp;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    switch (row->attr) {
    case 3:
        if ((uint16_t)(req->oad >> 16) != 0x5000u) {
            return -DAR_OBJECT_UNDEF;
        }
        if (req->data_len < 3u || req->data[0] != TYPE_long_unsigned) {
            return -DAR_TYPE_NOT_MATCH;
        }
        nd_mbase_trigger_insfreeze_delay_sec(nd_mb_mbase(ctx)) =
            buf_to_uint16_msb((uint8_t *)(uintptr_t)req->data + 1);
        return 1;
    case 4:
        return frozen_apply(ctx, req->oad, req->data, req->data_len, FROZEN_MODE_ADD_ONE);
    case 5:
    case 8: {
        frozen_tables_t t;
        int is_del_all = (row->attr == 8);
        if (is_del_all && (req->data_len < 1u || req->data[0] != TYPE_null)) {
            return -DAR_TYPE_NOT_MATCH;
        }
        if (frozen_load(ctx, req->oad, &t, !is_del_all) < 0) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!is_del_all) {
            if (req->data_len < 5u || req->data[0] != TYPE_OAD) {
                return -DAR_OTHERS_ERROR;
            }
            uint32_t cap_oad = buf_to_uint32_msb((uint8_t *)(uintptr_t)req->data + 1);
            uint8_t num = t.capture[0];
            uint8_t scheme = (uint8_t)((cap_oad >> 13) & 0x07u);
            if (num >= frozen_maxnum(t.record) || num == 0u
                || ((uint16_t)(req->oad >> 16) != 0x5002u && scheme != 0u)) {
                return -DAR_OTHERS_ERROR;
            }
            uint8_t idx = 0u;
            while (idx < num
                   && buf_to_uint32_msb(t.capture + 1u + idx * 4u) != cap_oad) {
                idx++;
            }
            if (idx >= num) {
                return -DAR_OTHERS_ERROR;
            }
            t.period[scheme * 3u]--;
            size_t off = (size_t)(1u + idx * 4u);
            size_t mv = (size_t)t.record->capture_len - off;
            if (mv > 4u) {
                memmove(t.capture + off, t.capture + off + 4u, mv - 4u);
            }
            memset(t.capture + t.record->capture_len - 4u, 0, 4u);
            t.capture[0]--;
        }
        return frozen_store(ctx, req->oad, &t, is_del_all) < 0
                   ? -DAR_OTHERS_ERROR : (is_del_all ? 1 : 5);
    }
    case 7:
        return frozen_apply(ctx, req->oad, req->data, req->data_len, FROZEN_MODE_ADD_MULTI);
    default:
        return -row->dar;
    }
}
