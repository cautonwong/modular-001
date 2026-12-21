#include <stdbool.h>
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include <string.h>
#include "components/protocol/dl698/nd698_types.h"
#include "port.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/core/utils/utils.h"

int period_check1(uint16_t oi, uint16_t *capture_period)
{
    uint16_t *ptr = capture_period;

    switch (oi) {
    case 0x5000:
    case 0x5005:
    case 0x5008:
    case 0x5009:
    case 0x500A:
    case 0x500B:
    case 0x5011:
        return (ptr[0] == 0 || ptr[0] == 1);
    case 0x5001:
    case 0x5002:
        if (ptr[0] > 60) return false;
        break;
    case 0x5003:
        if (ptr[0] > 24) return false;
        break;
    case 0x5004:
        if (ptr[0] > 28) return false;
        break;
    case 0x5006:
        if (ptr[0] > 12) return DAR_OTHERS_ERROR;
        break;
    default:
        return false;
    }
    if (ptr[0] == 0) {
        ptr[0] = 1;
    }
    return true;
}

int period_check2(uint8_t scheme, uint16_t period, uint8_t *period_buf)
{
    uint8_t *tmp = period_buf;

    for (uint8_t i = 0; i < 8; i++) {
        uint16_t value = buf_to_uint16_msb(tmp + 1);
        if (tmp[0] != 0 && (i == scheme ? period != value : period == value)) {
            return false;
        }
        tmp += 3;
    }
    return true;
}

uint8_t capture_check(uint32_t oad, uint8_t *oad_buf)
{
    uint8_t count = oad_buf[0];
    uint8_t *tmp = oad_buf + 1;

    for (uint8_t i = 0; i < count; i++) {
        if (buf_to_uint32_msb(tmp) == oad) {
            return false;
        }
        tmp += 4;
    }
    return true;
}

static int set_frozen_capture(void *instance, uint32_t id, uint8_t *buf, uint8_t *dar)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t i, num, maxnum, scheme, offset;
    uint8_t tempbuf[200], period_buf[3 * 8], depth_buf[1 + 2 * 15];
    uint8_t *p = buf;
    uint16_t period, depth, OI, CaptureLen, PeriodLen, DepthLen;
    uint32_t CaptureId, PeriodId, DepthId;
    uint32_t oad;
    uint8_t *apdu_cache = ((stategrid_context_t *)instance)->apdu_cache;
    struct record_storage_id_info_t record_id_info;
    int ret;

    ret = get_record_id_info(instance, id, &record_id_info);
    if (ret <= 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    CaptureId = record_id_info.capture_index;
    PeriodId = record_id_info.period_index;
    DepthId = record_id_info.depth_index;
    CaptureLen = record_id_info.capture_len;
    PeriodLen = record_id_info.period_len;
    DepthLen = record_id_info.depth_len;
    maxnum = (CaptureLen - 1) / 4;
    OI = (uint16_t)(id >> 16);
    memset(period_buf, 0, sizeof(period_buf));
    memset(depth_buf, 0, sizeof(depth_buf));
    memset(tempbuf, 0, sizeof(tempbuf));

    if (*p++ != TYPE_array) {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }
    num = *p++;
    if (num > maxnum) {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }
    for (i = 0; i < num; i++) {
        if (p[0] != TYPE_structure || p[1] != 3 || p[2] != TYPE_long_unsigned || p[5] != TYPE_OAD || p[10] != TYPE_long_unsigned) {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_TYPE_NOT_MATCH;
        }
        p += 3;
        period = buf_to_uint16_msb(p);
        p += 3;
        oad = buf_to_uint32_msb(p);
        p += 5;
        depth = buf_to_uint16_msb(p);
        p += 2;
        scheme = (uint8_t)((oad >> 13) & 0x07);
        if (nd_obj_oi_meter_type_valid(instance, get_OAD_OI(oad)) < 0 || nd_size(instance, apdu_cache, ignore_OAD_Schem(oad)) < 0) {
            return -DAR_RW_REJECT;
        }
        if (true != period_check1(OI, &period) || true != period_check2(scheme, period, period_buf)) {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }
        offset = scheme * 3;
        uint16_to_buf_msb(period, period_buf + offset + 1);
        period_buf[offset]++;
        if (false == capture_check(oad, tempbuf)) {
            *dar = DAR_RW_REJECT;
            return -DAR_RW_REJECT;
        }
        tempbuf[0]++;
        offset = i * 4;
        uint32_to_buf_msb(oad, tempbuf + offset + 1);
        if (0x5002 == OI) {
            offset = scheme * 2;
            if (i != 0 && period_buf[scheme * 3] > 1 && depth != buf_to_uint16_msb(depth_buf + offset)) {
                *dar = DAR_OTHERS_ERROR;
                return -DAR_OTHERS_ERROR;
            }
        } else {
            if (0 != scheme || (i != 0 && period_buf[0] > 1 && depth != buf_to_uint16_msb(depth_buf))) {
                *dar = DAR_OTHERS_ERROR;
                return -DAR_OTHERS_ERROR;
            }
            offset = 0;
        }
        uint16_to_buf_msb(depth, depth_buf + offset);
    }
    if (freeze_record_size_sectors(instance, tempbuf, depth_buf, id) <= 0) {
        return -DAR_BUFFER_OVERFLOW;
    }
    nd_set_index_port(port, PeriodId, period_buf, PeriodLen);
    nd_set_index_port(port, CaptureId, tempbuf, CaptureLen);
    nd_set_index_port(port, DepthId, depth_buf, DepthLen);
    ret = modify_capture_clr_pro(instance, id);
    (void)ret;
    *dar = DAR_SUCCESS;
    return (p - buf);
}

int SET_5_Frozen(void *instance, uint32_t id, uint8_t *buf, void *ctx)
{
    uint8_t dar = DAR_SUCCESS;
    (void)ctx;

    if (get_OAD_Index(id) != 0) {
        return -DAR_RW_REJECT;
    }
    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    if ((id & 0x00001F00u) != 0x00000300u) {
        return -DAR_RW_REJECT;
    }
    return set_frozen_capture(instance, id, buf, &dar);
}
