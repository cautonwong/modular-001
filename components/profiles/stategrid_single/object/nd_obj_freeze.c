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


/* Freeze family, GET side: legacy GET_5_Frozen. Attribute 1 answers the logic
 * name for a supported record OI, attribute 2 rejects, attribute 3 reads the
 * capture list plus the period/depth tables through the resource port and
 * builds the associated-object array. The capture OAD's scheme bits select
 * the period/depth slot for the minute freeze (OI 0x5002); every other OI
 * uses slot 0. The period/depth tables come back in the same shape get_frozen
 * used, including the count byte the legacy read for non-minute freeze depth. */

#define FROZEN_CAPTURE_MAX 200
#define FROZEN_PERIOD_LEN (1 + 3 * 8)
#define FROZEN_DEPTH_LEN (1 + 2 * 15)
#define FROZEN_ENTRY_LEN 11

#define FROZEN_MODE_SET 0u
#define FROZEN_MODE_ADD_ONE 1u
#define FROZEN_MODE_ADD_MULTI 2u

static int frozen_apply(void *ctx, uint32_t oad, const uint8_t *data,
                        uint16_t len, uint8_t mode);

static int frozen_objects(void *ctx, uint32_t oad,
                          nd_dl698_object_rsp_t *rsp)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);
    const nd_obj_record_t *record = nd_obj_record_find(oad);
    nd_obj_record_addr_t addr;
    uint8_t capture[FROZEN_CAPTURE_MAX];
    uint8_t period[FROZEN_PERIOD_LEN];
    uint8_t depth[FROZEN_DEPTH_LEN];
    uint8_t *p = rsp->data;
    uint8_t num;
    uint8_t maxnum;
    uint8_t scheme;
    int i;

    if (record == NULL || nd_obj_record_resolve(oad, &addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    maxnum = (uint8_t)((record->capture_len - 1) / 4);
    nd_get_index_port(port, addr.capture, capture, sizeof(capture));
    nd_get_index_port(port, addr.period, period, sizeof(period));
    nd_get_index_port(port, addr.depth, depth, sizeof(depth));
    num = capture[0];
    if (rsp->capacity < (uint16_t)(2 + num * FROZEN_ENTRY_LEN)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_array;
    if (num > maxnum) {
        return -DAR_OTHERS_ERROR;
    }
    *p++ = num;
    for (i = 0; i < num; i++) {
        scheme = (uint8_t)((capture[1 + i * 4 + 2] >> 5) & 0x07);
        if ((uint16_t)(oad >> 16) != 0x5002) {
            scheme = 0;
        }
        *p++ = TYPE_structure;
        *p++ = 3;
        *p++ = TYPE_long_unsigned;
        *p++ = period[scheme * 3 + 1];
        *p++ = period[scheme * 3 + 2];
        *p++ = TYPE_OAD;
        memcpy(p, &capture[1 + i * 4], 4);
        p += 4;
        *p++ = TYPE_long_unsigned;
        if ((uint16_t)(oad >> 16) == 0x5002) {
            *p++ = depth[scheme * 2];
            *p++ = depth[scheme * 2 + 1];
        } else {
            *p++ = depth[0];
            *p++ = depth[1];
        }
    }
    return (int)(p - rsp->data);
}

int nd_obj_get_frozen(void *ctx, const nd_obj_row_t *row,
                      const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp)
{
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    switch (row->attr) {
    case 0x01:
        if (nd_obj_record_find(req->oad) == NULL) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (rsp->capacity < 4) {
            return -DAR_BUFFER_OVERFLOW;
        }
        return stategrid_698_logic_name(rsp->data, req->oid);
    case 0x02:
        if (nd_obj_record_find(req->oad) == NULL) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        return -DAR_RW_REJECT;
    case 0x03:
        return frozen_objects(ctx, req->oad, rsp);
    default:
        return -row->dar;
    }
}

/* SET side: legacy SET_5_Frozen. Attribute 3 rewrites the associated-object
 * list; each entry is structure 3 {long_unsigned period, OAD, long_unsigned
 * depth}. The per-OI period bounds, the duplicate-period/duplicate-OAD
 * checks and the depth rules are the legacy ones. Record sizes and addresses
 * come from nd_obj_record; the capture OAD pass/fail is the capture table. */

int nd_obj_set_frozen(void *ctx, const nd_obj_row_t *row,
                      const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp)
{
    (void)rsp;
    if ((req->oad & 0xFF) != 0) {
        return -DAR_RW_REJECT;
    }
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    if (row->attr != 0x03) {
        return -DAR_RW_REJECT;
    }
    return frozen_apply(ctx, req->oad, req->data, req->data_len,
                        FROZEN_MODE_SET);
}

/* ACTION side: legacy ACTION_5_Frozen. Method 3 arms the instant-freeze
 * delay, method 4 appends one capture, method 5 removes one OAD, method 7
 * appends a batch, method 8 clears the list. The list/period/depth bytes and
 * the error precedence are the legacy ones; capture OAD pass/fail comes from
 * the capture table and record sizes/addresses from nd_obj_record. */

typedef struct frozen_tables {
    const nd_obj_record_t *record;
    nd_obj_record_addr_t addr;
    uint8_t capture[FROZEN_CAPTURE_MAX];
    uint8_t period[3 * 8];
    uint8_t depth[FROZEN_DEPTH_LEN];
} frozen_tables_t;

static int frozen_load(void *ctx, uint32_t oad, frozen_tables_t *t)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);

    t->record = nd_obj_record_find(oad);
    if (t->record == NULL || nd_obj_record_resolve(oad, &t->addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    memset(t->capture, 0, sizeof(t->capture));
    memset(t->period, 0, sizeof(t->period));
    memset(t->depth, 0, sizeof(t->depth));
    nd_get_index_port(port, t->addr.capture, t->capture,
                      t->record->capture_len);
    nd_get_index_port(port, t->addr.period, t->period,
                      t->record->period_len);
    nd_get_index_port(port, t->addr.depth, t->depth, t->record->depth_len);
    return 0;
}

static int frozen_store(void *ctx, uint32_t oad, frozen_tables_t *t)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);

    nd_set_index_port(port, t->addr.period, t->period, t->record->period_len);
    nd_set_index_port(port, t->addr.capture, t->capture,
                      t->record->capture_len);
    nd_set_index_port(port, t->addr.depth, t->depth, t->record->depth_len);
    return modify_capture_clr_pro(ctx, oad);
}

/* check_oad from the mapper: OI classes 8..E are rejected. */
static int frozen_oad_class_ok(uint32_t oad)
{
    uint16_t val = (uint16_t)(0xF000 & (oad >> 16));

    return (val >= 0x8000 && val != 0xF000) ? 0 : 1;
}

static uint8_t frozen_maxnum(const nd_obj_record_t *record)
{
    return (uint8_t)((record->capture_len - 1) / 4);
}

static int frozen_delete_one(void *ctx, uint32_t oad, const uint8_t *data,
                             uint16_t len)
{
    frozen_tables_t t;
    uint16_t oi = (uint16_t)(oad >> 16);
    uint32_t capture_oad;
    uint8_t scheme;
    uint8_t index;
    uint8_t num;
    uint8_t maxnum;
    int rc;

    rc = frozen_load(ctx, oad, &t);
    if (rc < 0) {
        return rc;
    }
    if (len < 5 || data[0] != TYPE_OAD) {
        return -DAR_OTHERS_ERROR;
    }
    capture_oad = buf_to_uint32_msb((uint8_t *)data + 1);
    num = t.capture[0];
    maxnum = frozen_maxnum(t.record);
    if (num >= maxnum || num == 0) {
        return -DAR_OTHERS_ERROR;
    }
    scheme = (uint8_t)((capture_oad >> 13) & 0x07);
    if (oi != 0x5002 && scheme != 0) {
        return -DAR_OTHERS_ERROR;
    }
    for (index = 0; index < num; index++) {
        if (buf_to_uint32_msb(t.capture + 1 + index * 4) == capture_oad) {
            break;
        }
    }
    if (index >= num) {
        return -DAR_OTHERS_ERROR;
    }
    t.period[scheme * 3]--;
    {
        size_t move_len =
            (size_t)t.record->capture_len - (size_t)(1 + index * 4);
        if (move_len > 4u) {
            memmove(t.capture + 1 + index * 4, t.capture + 5 + index * 4,
                    move_len - 4u);
        }
        memset(t.capture + t.record->capture_len - 4, 0, 4);
    }
    t.capture[0]--;
    {
        void *port =
            stategrid_resource_port((stategrid_context_t *)ctx);
        nd_set_index_port(port, t.addr.period, t.period,
                          t.record->period_len);
        nd_set_index_port(port, t.addr.capture, t.capture,
                          t.record->capture_len);
        if (modify_capture_clr_pro(ctx, oad) < 0) {
            return -DAR_OTHERS_ERROR;
        }
    }
    return 5;
}

static int frozen_delete_all(void *ctx, uint32_t oad, const uint8_t *data,
                             uint16_t len)
{
    frozen_tables_t t;
    int rc;

    if (len < 1 || data[0] != TYPE_null) {
        return -DAR_TYPE_NOT_MATCH;
    }
    rc = frozen_load(ctx, oad, &t);
    if (rc < 0) {
        return rc;
    }
    memset(t.capture, 0, sizeof(t.capture));
    memset(t.period, 0, sizeof(t.period));
    memset(t.depth, 0, sizeof(t.depth));
    if (frozen_store(ctx, oad, &t) < 0) {
        return -DAR_OTHERS_ERROR;
    }
    return 1;
}

static int frozen_apply(void *ctx, uint32_t oad, const uint8_t *data,
                        uint16_t len, uint8_t mode)
{
    frozen_tables_t t;
    void *port =
        stategrid_resource_port((stategrid_context_t *)ctx);
    const uint8_t *p = data;
    uint16_t oi = (uint16_t)(oad >> 16);
    uint8_t num;
    uint8_t maxnum;
    uint8_t i;
    uint8_t scheme;
    uint16_t period_value;
    uint16_t depth_value;
    uint32_t capture_oad;
    int rc;

    t.record = nd_obj_record_find(oad);
    if (t.record == NULL || nd_obj_record_resolve(oad, &t.addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    maxnum = frozen_maxnum(t.record);
    memset(t.capture, 0, sizeof(t.capture));
    memset(t.period, 0, sizeof(t.period));
    memset(t.depth, 0, sizeof(t.depth));
    if (mode != FROZEN_MODE_SET) {
        nd_get_index_port(port, t.addr.capture, t.capture,
                          t.record->capture_len);
        nd_get_index_port(port, t.addr.period, t.period,
                          t.record->period_len);
        nd_get_index_port(port, t.addr.depth, t.depth, t.record->depth_len);
    }
    if (mode == FROZEN_MODE_SET || mode == FROZEN_MODE_ADD_MULTI) {
        if (len < 2 || p[0] != TYPE_array) {
            return -DAR_OTHERS_ERROR;
        }
        num = p[1];
        p += 2;
        if (mode == FROZEN_MODE_SET) {
            if (num > maxnum) {
                return -DAR_OTHERS_ERROR;
            }
        } else if (num > maxnum || t.capture[0] > maxnum - num) {
            return -DAR_BUFFER_OVERFLOW;
        }
    } else {
        if (len < 13 || p[0] != TYPE_structure || p[1] != 3
                || p[2] != TYPE_long_unsigned || p[5] != TYPE_OAD
                || p[10] != TYPE_long_unsigned) {
            return -DAR_OTHERS_ERROR;
        }
        num = 1;
    }
    for (i = 0; i < num; i++) {
        if (mode != FROZEN_MODE_ADD_ONE
            && len < (uint16_t)(2 + (i + 1) * 13)) {
            return (mode == FROZEN_MODE_SET) ? -DAR_TYPE_NOT_MATCH
                                             : -DAR_OTHERS_ERROR;
        }
        if (p[0] != TYPE_structure || p[1] != 3
                || p[2] != TYPE_long_unsigned || p[5] != TYPE_OAD
                || p[10] != TYPE_long_unsigned) {
            return (mode == FROZEN_MODE_SET) ? -DAR_TYPE_NOT_MATCH
                                            : -DAR_OTHERS_ERROR;
        }
        period_value = buf_to_uint16_msb((uint8_t *)p + 3);
        capture_oad = buf_to_uint32_msb((uint8_t *)p + 6);
        depth_value = buf_to_uint16_msb((uint8_t *)p + 11);
        p += 13;
        scheme = (uint8_t)((capture_oad >> 13) & 0x07);
        if (mode == FROZEN_MODE_SET) {
            if (nd_obj_oi_meter_type_valid(ctx,
                                           (uint16_t)(capture_oad >> 16)) < 0
                || !nd_sg698_oad_supported(ctx, capture_oad)) {
                return -DAR_RW_REJECT;
            }
        } else if (mode == FROZEN_MODE_ADD_ONE) {
            if (nd_obj_oi_meter_type_valid(ctx,
                                           (uint16_t)(capture_oad >> 16)) < 0
                || !nd_sg698_oad_supported(ctx, capture_oad)
                || !frozen_oad_class_ok(capture_oad)) {
                return -DAR_RW_REJECT;
            }
            if (t.capture[0] >= maxnum) {
                return -DAR_OTHERS_ERROR;
            }
        } else if (!nd_sg698_oad_supported(ctx, capture_oad)) {
            return -DAR_RW_REJECT;
        }
        rc = period_check1(oi, &period_value);
        if (rc != 1 || !period_check2(scheme, period_value, t.period)) {
            return -DAR_OTHERS_ERROR;
        }
        if (!capture_check(capture_oad, t.capture)) {
            return (mode == FROZEN_MODE_ADD_MULTI) ? -DAR_OTHERS_ERROR
                                                   : -DAR_RW_REJECT;
        }
        (void)uint16_to_buf_msb(period_value, t.period + scheme * 3 + 1);
        t.period[scheme * 3]++;
        (void)uint32_to_buf_msb(capture_oad,
                                t.capture + t.capture[0] * 4 + 1);
        t.capture[0]++;
        if (oi == 0x5002) {
            if ((mode != FROZEN_MODE_SET || i != 0)
                && t.period[scheme * 3] > 1
                && depth_value != buf_to_uint16_msb(t.depth + scheme * 2)) {
                return -DAR_OTHERS_ERROR;
            }
            (void)uint16_to_buf_msb(depth_value, t.depth + scheme * 2);
        } else {
            if (scheme != 0
                || ((mode != FROZEN_MODE_SET || i != 0) && t.period[0] > 1
                    && depth_value != buf_to_uint16_msb(t.depth))) {
                return -DAR_OTHERS_ERROR;
            }
            (void)uint16_to_buf_msb(depth_value, t.depth);
        }
    }
    {
        nd_freeze_key_t key;
        if (nd_obj_freeze_key(oad, &key) < 0
                || nd_freeze_record_size_sectors(ctx, key, t.capture,
                                                t.depth) <= 0) {
            return -DAR_BUFFER_OVERFLOW;
        }
    }
    if (frozen_store(ctx, oad, &t) < 0 && mode != FROZEN_MODE_SET) {
        return -DAR_OTHERS_ERROR;
    }
    return (mode == FROZEN_MODE_ADD_ONE) ? 13 : (int)(2 + num * 13);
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
        if ((uint16_t)(req->oad >> 16) != 0x5000) {
            return -DAR_OBJECT_UNDEF;
        }
        if (req->data_len < 1 || req->data[0] != TYPE_long_unsigned) {
            return -DAR_TYPE_NOT_MATCH;
        }
        nd_mbase_trigger_insfreeze_delay_sec(nd_mb_mbase(ctx)) =
            buf_to_uint16_msb((uint8_t *)req->data + 1);
        return 1;
    case 4:
        return frozen_apply(ctx, req->oad, req->data, req->data_len,
                        FROZEN_MODE_ADD_ONE);
    case 5:
        return frozen_delete_one(ctx, req->oad, req->data, req->data_len);
    case 7:
        return frozen_apply(ctx, req->oad, req->data, req->data_len,
                        FROZEN_MODE_ADD_MULTI);
    case 8:
        return frozen_delete_all(ctx, req->oad, req->data, req->data_len);
    default:
        return -row->dar;
    }
}
