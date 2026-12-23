#include "components/profiles/stategrid_single/include/nd_sg645_record.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "components/core/ports/resource_access.h"
#include "components/core/types/type_def.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/protocol/dl698/nd698_types.h"

#define ND_RECORD_645_EMPTY 300

struct load_rsd_info_t {
    struct rsd_info_t rsd_info;
    uint8_t read_num;
};

#include "generated/nd_sg645_record_table.inc"

static uint16_t get_645record_rate_obj_len(void *instance, uint16_t obj_len)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    if (obj_len & 0x8000u) {
        uint8_t tariff_num = 4;
        uint32_t addr = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16)
                         + SeasonDay_Para + 3);
        nd_get_index_port(port, addr, &tariff_num, 1);
        tariff_num++;
        if (tariff_num > 13) tariff_num = 13;
        uint8_t single_len = ((obj_len & 0x3FFFu) == 52) ? 4 : 8;
        obj_len = (uint16_t)(single_len * tariff_num);
    }
    return obj_len > (8 * 13) ? 0 : obj_len;
}

static const uint8_t k_row_di1[6] = { 0xFF, 0x01, 0x02, 0x03, 0x05, 0x06 };
static const uint8_t k_row_pkgnum[5] = { 0, 1, 3, 12, 255 };

static uint8_t row_di1(const nd_sg645_record_row_t *row)
{
    return k_row_di1[row->di1_pkgnum & 7u];
}

static int row_match(uint32_t di, const nd_sg645_record_row_t *row)
{
    static const uint32_t k_row_masks[3] = { 0xFF000000u, 0xFFFFFF00u, 0xFFFF0000u };
    if ((di & k_row_masks[row->mask_cols & 3u]) != row->value) return 0;
    uint8_t di1 = row_di1(row);
    return di1 == 0xFF || (uint8_t)(di >> 8) == di1;
}

static int guard_check(void *instance, uint32_t ID,
                       const nd_sg645_record_row_t *row)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    union dl645_DI_t d;
    d.di = ID;
    uint8_t d0 = d.elem.di0, d1 = d.elem.di1, d2 = d.elem.di2;
    switch ((row->mark_guard >> 3) & 0x0Fu) {
    case ND_SG645_GUARD_SETTLEMENT: {
        uint8_t temp = 12;
        nd_get_index_port(port,
            ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16)
             + SeasonDay_Para + 3), &temp, 1);
        if (temp > 12) temp = 4;
        if (d0 == 0 || (d0 > 12 && d0 != 0xFF)) return -1;
        if (d1 != 0xFF && d1 > temp) return -1;
        if ((d2 == 0x0B || d2 == 0x0C) && d1 != 0) return -1;
        return (d2 >= 3 && d2 != 0x0B && d2 != 0x0C) ? -1 : 0;
    }
    case ND_SG645_GUARD_OVER_CURRENT:
        if (d2 == 0 || d2 > 1) return -1;
        if (d1 == 0 && (d0 > 2 || d0 == 0)) return -1;
        if (d1 == 4 || d1 == 5 || d1 == 8 || d1 == 9 || d1 == 0x0D
            || d1 == 0x24 || d1 == 0x25 || d1 == 0x28 || d1 == 0x29
            || (d1 >= 0x0F && d1 <= 0x20)
            || (d1 >= 0x2A && d1 != 0xFF)) return -1;
        return 0;
    case ND_SG645_GUARD_SWITCH:
        if (d2 != 0) return -1;
        if (d1 == 0 && d0 != 1) return -1;
        return (d1 >= 0x05 && d1 != 0xFF) ? -1 : 0;
    case ND_SG645_GUARD_PROGRAM_BLOCK:
        return d0 > 10 ? -1 : 0;
    case ND_SG645_GUARD_POWER_OFF:
    case ND_SG645_GUARD_SWITCH_ERR:
    case ND_SG645_GUARD_POWER_ABNORMAL:
        return d1 != 0 ? -1 : 0;
    case ND_SG645_GUARD_HOUR_FREEZE:
        return (d1 > 0x02 && d1 != 0xFF) ? -1 : 0;
    case ND_SG645_GUARD_DAY_FREEZE:
        if (d1 >= 0x03 && d1 != 0x10 && d1 != 0xFF) return -1;
        if (((ID >> 16) == 0x0501 && d0 > 3)
            || (((ID >> 16) == 0x0502 || (ID >> 16) == 0x0503) && d0 > 2)) return -1;
        return 0;
    case ND_SG645_GUARD_TARIFF_BIT3:
        if (!(nd_mbase_metertype(nd_mb_mbase(instance)) & BIT3)) return -1;
        return (d1 >= 0x03 && d1 <= 0x0A) ? -1 : 0;
    case ND_SG645_GUARD_LOAD_COLUMN:
        if (d0 == 0xFF) return -1;
        if ((row_di1(row) == 0x01 || row_di1(row) == 0x02 || row_di1(row) == 0x06)
            && d0 == 0) return -1;
        return d0 > 1 ? -1 : 0;
    default:
        return 0;
    }
}

static int get_record_645_id_info(void *instance, uint32_t ID,
                                  struct record_storage_645_id_info_t *info)
{
    const nd_sg645_record_row_t *row = NULL;
    union dl645_DI_t d;
    uint16_t rows = (uint16_t)(sizeof(nd_sg645_record_rows)
                               / sizeof(nd_sg645_record_rows[0]));
    if (!nd_mb_valid(instance)) return -1;
    d.di = ID;
    memset(info, 0, sizeof(*info));
    info->package_num = 1;
    info->mark_para = 0xFF;
    for (uint16_t i = 0; i < rows; i++) {
        if (row_match(ID, &nd_sg645_record_rows[i])) {
            row = &nd_sg645_record_rows[i];
            break;
        }
    }
    if (row == NULL || guard_check(instance, ID, row) < 0) return -1;
    const nd_sg645_colset_t *cs = &k_sg645_colsets[(row->mask_cols >> 2) & 0x1Fu];
    uint8_t package = (uint8_t)(row->di1_pkgnum >> 6);
    info->oad698 = row->record;
    info->rd_645obj = (cs->col_off == 0xFFFFu)
        ? NULL : k_sg645_col_data + cs->col_off;
    info->rd_645obj_len = (cs->lens_off == 0xFFFFu)
        ? NULL : k_sg645_lens_stream + cs->lens_off;
    info->rd_645obj_package_len = (cs->pkg_off == 0xFFFFu)
        ? NULL : k_sg645_lens_stream + cs->pkg_off;
    info->package_type = (package == PACKAGE645_FREEZE && d.elem.di1 != 0xFF)
                         ? PACKAGE645_NORMAL : package;
    info->package_num = k_row_pkgnum[(row->di1_pkgnum >> 3) & 7u];
    uint8_t mark = row->mark_guard & 7u;
    info->mark_bit = (mark == 7u) ? 0xFF : mark;
    if (info->package_type == PACKAGE645_NORMAL && info->package_num == 1
        && ((d.elem.di1 > info->rd_645obj[0] && d.elem.di1 != 0xFF)
            || (d.elem.di0 > 10 && d.elem.di0 != 0xFF))) return -1;
    return get_record_id_info(instance, info->oad698, &info->id_info) < 0 ? -1 : 1;
}

int response_x_byte_err_645(uint8_t *p_tx, uint16_t err, uint8_t errLen,
                            uint8_t *tx_len)
{
    if (errLen > 2) { *tx_len = 0; return -1; }
    p_tx[0] = (uint8_t)err;
    if (errLen == 2) p_tx[1] = (uint8_t)(err >> 8);
    *tx_len = errLen;
    return (int)err;
}

static uint32_t interval_basic(uint8_t *src, struct rsd_info_t *rsd)
{
    uint8_t *p = src;
    if (rsd->mode == 0x01)
        return (*src == TYPE_double_long_unsigned) ? buf_to_uint32_msb(src + 1) : 0xFFFFFFFFu;
    if (rsd->mode == 0x02) p = src + 5;
    else if (rsd->mode == 0x03) {
        p = src + 10;
        if (p[1] == 0xFF) p = src + 6;
    } else return 0xFFFFFFFFu;
    if (*p != TYPE_date_time_s || rsd->interval_special > 0) return 0xFFFFFFFFu;
    return buf_to_uint32_msb(p + 1);
}

static int event_acc_number_times_DI_check(unsigned long ID)
{
    if (0x03300000u == (ID & 0xFFFF00FFu)) return 1;
    switch (ID) {
    case 0x03350000u: case 0x03360000u: case 0x03370000u:
    case 0x1E000001u: case 0x1D000001u: case 0x03110000u:
    case 0x19010001u: case 0x19020001u: case 0x19030001u:
        return 1;
    case 0x19010002u: case 0x19020002u: case 0x19030002u:
        return 2;
    default:
        return -1;
    }
}

static uint8_t get_freeze_mode(void *instance, uint8_t di2)
{
    static const uint16_t mode_offsets[] = {
        TimeFroze_Mode, InsFroze_Mode, AppointFroze_Mode, HourFroze_Mode, DayFroze_Mode
    };
    static const uint8_t mode_map[] = { 0, 1, 2, 2, 3, 2, 4, 2, 4, 2, 2 };
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t mode;
    if (di2 >= sizeof(mode_map)) return 0xFF;
    if (nd_get_index_e2p_port(port, &mode, mbase_block_parameter,
                              mode_offsets[mode_map[di2]], 1) < 0) mode = 0xFF;
    return mode;
}

static uint8_t get_freeze_shift_value(uint8_t index)
{
    static const uint8_t shifts[13] = {
        0xFF, 0x01, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0xFF
    };
    return index < sizeof(shifts) ? shifts[index] : 0;
}

static int freeze_mode_check_single_item(void *instance, uint32_t ID)
{
    union dl645_DI_t d;
    d.di = ID;
    uint8_t mode = get_freeze_mode(instance, d.elem.di2);
    uint8_t index = d.elem.di1;
    if (d.elem.di2 == 8) { if (index == 2) index = 0x0C; }
    else if (index == 0x10) index = 0x0B;
    return (mode & get_freeze_shift_value(index)) ? 1 : -1;
}

static int package01(void *instance, uint8_t *des, uint8_t *src,
                     uint32_t *req, uint32_t *rsrc, uint8_t mode,
                     uint16_t *caplen)
{
    return nd_record_package_01_dialect(instance, des, src, req, rsrc, caplen,
                                        mode, 1);
}

static int get_package_01_len_645(void *instance, uint8_t *des, uint8_t *src,
                                  uint32_t *req, uint32_t *rsrc, uint16_t *caplen)
{
    return package01(instance, des, src, req, rsrc, 0, caplen);
}

static int record_package_01_645(void *instance, uint8_t *des, uint8_t *src,
                                 uint32_t *req, uint32_t *rsrc, uint16_t *caplen)
{
    return package01(instance, des, src, req, rsrc, 1, caplen);
}

static int record_response_null_645(void *instance, uint8_t *des, uint8_t *src,
                                    uint32_t *req, uint32_t *rsrc,
                                    uint16_t *caplen, uint32_t ID)
{
    union dl645_DI_t d;
    d.di = ID;
    int len = get_package_01_len_645(instance, des, src, req, rsrc, caplen);
    if (len < 0 || len > 544) return -1;
    memset(des, RECORED_FILL_NO_DATA_645, (size_t)len);
    if (d.elem.di3 == 0x05 && d.elem.di2 <= 7 && d.elem.di2 != 4
        && (d.elem.di1 == 0x10 || d.elem.di1 == 0xFF) && len > 18)
        memset(des + len - 18, 0xFF, 18);
    return len;
}

static int record_data_package645_packageAA(void *instance, uint8_t *dest,
                                     uint8_t *src, uint16_t datalen,
                                     uint32_t ID,
                                     struct record_storage_645_id_info_t *info)
{
    union dl645_DI_t d;
    d.di = ID;
    uint8_t *p = dest, *ps = src;
    if (info->package_num == 0 || info->package_num > 50
        || info->rd_645obj_package_len == NULL) return -1;
    uint8_t mode = get_freeze_mode(instance, d.elem.di2);
    for (uint8_t i = 0; i < info->package_num; i++) {
        uint16_t slen = get_645record_rate_obj_len(instance,
            nd_sg645_lens_at(info->rd_645obj_package_len, i));
        uint16_t dlen = slen;
        if (!(mode & get_freeze_shift_value(i))
            || (nd_sg645_lens_at(info->rd_645obj_package_len, i) & BIT14)) dlen = 0;
        ndv_memcopy(p, ps, dlen);
        p += dlen; ps += slen; *p++ = 0xAA;
        if (datalen < slen) return -1;
        datalen = (uint16_t)(datalen - slen);
    }
    return (int)(p - dest);
}

static int load_response_fill_645(void *instance, uint8_t *des, uint8_t *src_buf,
                                  uint32_t *req, uint32_t *rsrc, uint16_t *caplen,
                                  uint32_t ID, struct circular_info_t fill);

static int record_package_common(void *instance, uint32_t ID, uint8_t *buf,
                                 struct rsd_info_t *rsd,
                                 struct record_storage_645_id_info_t *info,
                                 uint32_t *req, uint16_t *caplen,
                                 struct load_rsd_info_t *lrsd,
                                 struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *ptr = nd_sg_profile_scratch(instance) + 500;
    uint32_t rsrc[50] = { 0 };
    uint16_t one_len = 0, len = 0, number = 0;
    struct circular_info_t ci = { 0 };

    ci.start_mark = rsd->start_mark;
    ci.end_mark = rsd->end_mark;
    ci.mode = rsd->mode;
    if (rsd->select == 1 || rsd->select == 2) {
        (void)nd_log_output_port(port, info->id_info.save_index, ptr, 1, &ci);
        if (rsd->select == 1 && (rsd->mode == 2 || rsd->mode == 3)
            && ci.valid_num > 1) ci.valid_num = 1;
    }
    if (ci.unit_size > (cache_max - 500)) return -DAR_BUFFER_OVERFLOW;
    get_capture_list(instance, info->oad698, rsrc, 3);
    for (uint16_t i = 0; i < lrsd->read_num; i++) {
        if (number == 0) {
            ptr[0] = 0x1C;
            uint32_to_buf_msb(ci.start_mark, &ptr[1]);
            len = (uint16_t)record_change_format_645(instance, buf + len, ptr,
                    0x20210200, 0x20210200, RFC_READ);
            if (len > 5) return -DAR_BUFFER_OVERFLOW;
        }
        v85xxp_clear_watchdog();
        if (nd_log_output_port(port, info->id_info.save_index, ptr,
                               ci.unit_size, &ci) < 0) return -DAR_BUFFER_OVERFLOW;
        if (one_len == 0)
            one_len = (uint16_t)get_package_01_len_645(instance, buf + len, ptr,
                                                       req, rsrc, caplen);
        if ((uint16_t)(len + one_len) > (cache_max - 500)) return -DAR_BUFFER_OVERFLOW;
        if (rsd->interval_special) rsd->interval = rsd->interval_special;
        if (rsd->interval > 0) {
            if (interval_basic(ptr, rsd) == ci.start_mark) {
                one_len = (uint16_t)record_package_01_645(instance, buf + len, ptr,
                                                           req, rsrc, caplen);
            } else {
                one_len = (uint16_t)load_response_fill_645(instance, buf + len, ptr,
                                                            req, rsrc, caplen, ID, ci);
            }
            len = (uint16_t)(len + one_len); number++;
            ci.start_mark += rsd->interval;
        } else {
            uint8_t check_result = select_record_time_check(ptr, 0, rsd);
            if (check_result > 0) {
                if (check_result == 1 && number >= 1) len = (uint16_t)(len - one_len);
                one_len = (uint16_t)record_package_01_645(instance, buf + len, ptr,
                                                           req, rsrc, caplen);
                len = (uint16_t)(len + one_len); number++;
            }
        }
        ci.curr_num = 0; ci.valid_num = 0;
    }
    if (ctx && number) {
        ctx->first_segment_MaxLen = (uint8_t)(((MAX_READ_DATAFILED_LEN - 9) / one_len)
                                              * one_len + 9);
        ctx->follow_segment_MaxLen = (uint8_t)(((MAX_READ_DATAFILED_LEN - 5) / one_len)
                                               * one_len + 5);
        if (ctx->first_segment_MaxLen < 100 || ctx->follow_segment_MaxLen < 100
            || ctx->first_segment_MaxLen > MAX_READ_DATAFILED_LEN
            || ctx->follow_segment_MaxLen > MAX_READ_DATAFILED_LEN) {
            ctx->first_segment_MaxLen = MAX_READ_DATAFILED_LEN;
            ctx->follow_segment_MaxLen = MAX_READ_DATAFILED_LEN;
        }
    }
    return (int)len;
}

static int record_data_package645(void *instance, uint32_t ID, uint8_t *buf,
                           struct rsd_info_t *rsd, uint32_t *req,
                           uint16_t *caplen, uint8_t package_type, void *ctx)
{
    (void)package_type;
    (void)ctx;
    struct record_storage_645_id_info_t info;
    uint32_t zero_rsrc[1] = { 0 };
    uint8_t *scratch = nd_sg_profile_scratch(instance) + 500;
    if (get_record_645_id_info(instance, ID, &info) < 0) return -2;
    int r = nd_record_645_package(instance, scratch, info.oad698,
                                  (uint16_t)rsd->last_no, &req[1],
                                  (uint8_t)req[0], caplen, buf);
    if (r == -ND_RECORD_645_EMPTY)
        return record_response_null_645(instance, buf, scratch, req, zero_rsrc,
                                        caplen, ID);
    return r;
}

static int load_search_copy_first_time(void *instance, uint8_t *buf,
                                       struct load_rsd_info_t *lrsd,
                                       struct record_storage_645_id_info_t *info)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct circular_info_t ci = { 0 };
    uint8_t *ptr = buf, tmp[100];
    uint32_t cur_sec, end_sec, tmp_sec;

    ci.end_mark = 0xFFFFFFFFu;
    ci.mode = 2;
    if (nd_log_output_port(port, info->id_info.save_index, ptr, 1, &ci) < 0
        || ci.valid_num == 0) return -1;
    nd_log_output_port(port, info->id_info.save_index, ptr, ci.unit_size, &ci);
    uint32_t first_sec = buf_to_uint32_msb(ptr + CIRCULAR_OFFSET_TIME);
    int orig = record_change_format_645(instance, tmp, ptr + 4 + CIRCULAR_OFFSET_SEQUENCE,
                                        0x20210200, 0x20210200, RFC_READ);
    if (orig > 5) return -1;
    cur_sec = rtc_mktime(nd_sg_profile_time_mut((stategrid_context_t *)instance));
    end_sec = lrsd->rsd_info.end_mark;
    if (end_sec > cur_sec) end_sec = cur_sec;
    tmp_sec = (first_sec > lrsd->rsd_info.start_mark)
              ? first_sec : lrsd->rsd_info.start_mark;
    if (tmp_sec > cur_sec) return -1;
    uint32_t interval = lrsd->rsd_info.interval;
    uint32_t rem = tmp_sec % interval;
    lrsd->rsd_info.start_mark = tmp_sec + (rem ? (interval - rem) : 0);
    if (lrsd->rsd_info.start_mark > cur_sec) return -1;
    lrsd->rsd_info.end_mark = end_sec;
    uint32_t span = end_sec - lrsd->rsd_info.start_mark;
    lrsd->read_num = (uint8_t)(span / interval + ((span % interval) != 0));
    if (lrsd->read_num == 0) return -1;
    memset(&ci, 0, sizeof(ci));
    ci.start_mark = lrsd->rsd_info.start_mark;
    ci.end_mark = end_sec;
    ci.mode = 2;
    if (nd_log_output_port(port, info->id_info.save_index, ptr, 1, &ci) < 0) return -1;
    ndv_memcopy(ptr, tmp, (uint16_t)orig);
    return orig;
}

static int load_response_fill_645(void *instance, uint8_t *des, uint8_t *src_buf,
                                  uint32_t *req, uint32_t *rsrc, uint16_t *caplen,
                                  uint32_t ID, struct circular_info_t fill)
{
    union dl645_DI_t d;
    struct record_storage_645_id_info_t info;
    struct circular_info_t ci = { 0 };
    uint8_t *p = des;
    d.di = ID;
    if (get_record_645_id_info(instance, ID, &info) < 0) return 0;
    if (d.elem.di1 == 0x06 || d.elem.di1 == 0x07) {
        void *port = stategrid_resource_port((stategrid_context_t *)instance);
        ci.end_mark = fill.start_mark;
        ci.mode = 2;
        if (nd_log_output_port(port, info.id_info.save_index, src_buf, 1, &ci) < 0) {
            ci.valid_num = 0;
        } else {
            ci.curr_num = (uint16_t)(ci.valid_num - 1);
            nd_log_output_port(port, info.id_info.save_index, src_buf, ci.unit_size, &ci);
        }
        int len = record_package_01_645(instance, p, src_buf, req, rsrc, caplen);
        if (len < 0 || len > 544) return 0;
        p += len;
    } else {
        int len = get_package_01_len_645(instance, p, src_buf, req, rsrc, caplen);
        if (len < 0 || len > 544) return 0;
        memset(p, 0xFF, (size_t)len);
        p += len;
    }
    return (int)(p - des);
}

static int load_scheme(void *instance, uint32_t req, uint8_t *scheme,
                       uint32_t *period, struct record_storage_645_id_info_t *info)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t src[50] = { 0 };
    uint8_t period_buf[1 + 3 * 8];
    uint8_t no = 0;
    for (uint8_t i = 0; i < 8; i++) {
        get_capture_list(instance, info->oad698 + (i << 13), src, 2);
        for (uint8_t k = 1; k <= src[0]; k++) {
            if (check_capture_exist(req, ignore_OAD_Schem(src[k]))) no = i;
        }
    }
    nd_get_index_port(port, info->id_info.period_index, period_buf, sizeof(period_buf));
    uint32_t p = buf_to_uint16_msb(&period_buf[no * 3 + 1]) * 60u;
    if (p == 0) p = 900;
    *period = p;
    *scheme = no;
    return 1;
}

static void all_columns(const struct record_storage_645_id_info_t *info,
                        uint32_t *req, uint16_t *caplen)
{
    uint8_t n = info->rd_645obj[0];
    req[0] = n;
    for (uint8_t ci = 1; ci <= n; ci++) req[ci] = nd_sg645_col_oad(info->rd_645obj, ci);
    for (uint8_t i = 0; i <= n; i++) caplen[i] = nd_sg645_lens_at(info->rd_645obj_len, i);
}

static void one_column(const struct record_storage_645_id_info_t *info,
                       uint8_t idx, uint32_t *req, uint16_t *caplen)
{
    req[0] = 1;
    req[1] = nd_sg645_col_oad(info->rd_645obj, idx);
    caplen[1] = nd_sg645_lens_at(info->rd_645obj_len, idx);
}

int nd_sg645_read_05(void *instance, unsigned long ID, uint8_t *p_rx, uint8_t *p_tx,
            uint8_t *tx_len)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    union dl645_DI_t d;
    struct record_storage_645_id_info_t info;
    uint32_t req[51] = { 0 };
    uint16_t caplen[51] = { 0 };
    struct rsd_info_t rsd;
    uint8_t *ptr = nd_sg_profile_scratch(instance);
    uint8_t *p_err = p_tx - 4;
    uint8_t last_no, cycles = 1, temp = 12;
    uint32_t seq = 0;

    (void)p_rx;
    d.di = ID;
    if (get_record_645_id_info(instance, ID, &info) <= 0)
        return response_x_byte_err_645(p_err, RS_ERR_ID, 1, tx_len);
    if (d.elem.di3 != 0x05 && d.elem.di3 != 0x00) {
        int ret = event_acc_number_times_DI_check(ID);
        if (ret == 1 || ret == 2) {
            if (ret == 1) nd_get_index_port(port, info.id_info.sequence_index, (uint8_t *)&seq, 4);
            else if (info.id_info.acc_time != NULL) seq = *info.id_info.acc_time / 60u;
            if (seq > 999999u) seq = 999999u;
            HEX_BCD(p_tx, seq);
            *tx_len = 7;
            return 0;
        }
    }
    last_no = d.elem.di0;
    if (d.elem.di3 == 0) {
        nd_get_index_port(port,
            ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16)
             + SeasonDay_Para + 3), &temp, 1);
        if (temp > 12) temp = 4;
        uint32_t oad;
        if (d.elem.di2 == 0x0B || d.elem.di2 == 0x0C) {
            oad = 0x20310200u; req[0] = 1; caplen[1] = 4;
        } else {
            oad = 0x00000200u + ((uint32_t)(d.elem.di2 << 4) << 16);
            req[0] = 1;
            if (d.elem.di1 == 0xFF) caplen[1] = (uint16_t)((temp + 1) * 4);
            else { oad += ((uint32_t)d.elem.di1 + 1); caplen[1] = 4; }
        }
        req[1] = oad;
        if (d.elem.di0 == 0xFF) { cycles = 12; last_no = 1; }
    } else {
        if (!info.rd_645obj_len || !info.rd_645obj || info.rd_645obj[0] > 50)
            return response_x_byte_err_645(p_err, RS_ERR_OTHERS, 1, tx_len);
        if (d.elem.di1 == 0xFF) all_columns(&info, req, caplen);
        else if (d.elem.di3 == 0x05) {
            uint8_t idx = d.elem.di1;
            if (d.elem.di1 == 0x10) {
                req[0] = 2;
                req[1] = nd_sg645_col_oad(info.rd_645obj, 12);
                req[2] = nd_sg645_col_oad(info.rd_645obj, 13);
                caplen[1] = nd_sg645_lens_at(info.rd_645obj_len, 12);
                caplen[2] = nd_sg645_lens_at(info.rd_645obj_len, 13);
            } else one_column(&info, (uint8_t)(idx + 1), req, caplen);
        } else if (info.package_num == 1) {
            one_column(&info, d.elem.di1, req, caplen);
            if (d.elem.di0 == 0xFF) { cycles = 10; last_no = 1; }
        } else if (info.package_num == 0) all_columns(&info, req, caplen);
    }
    memset(&rsd, 0, sizeof(rsd));
    rsd.select = 9; rsd.last_no = last_no; rsd.end_mark = 0xFFFFFFFFu;
    int total = 0;
    if (cycles == 0 || cycles > 12) cycles = 1;
    else if (cycles == 12 && d.elem.di3 == 0) {
        nd_sg698_read_oad(instance, req[1], ptr, 9);
        uint32_t tmp;
        mem_swap_cpy((uint8_t *)&tmp, ptr + 1, 4);
        if (d.elem.di2 == 0 || d.elem.di2 == 3 || d.elem.di2 == 4)
            HEX_BCD_Signed((int32_t)tmp, p_tx, 4);
        else HEX_BCD(p_tx, tmp);
        total += 4; p_tx += 4;
    }
    for (uint8_t i = 0; i < cycles; i++) {
        int data_len = record_data_package645(instance, ID, ptr, &rsd, req,
                                              caplen, info.package_type, NULL);
        if (data_len < 0)
            return response_x_byte_err_645(p_err, (uint8_t)(-data_len), 1, tx_len);
        if (info.package_type == PACKAGE645_FREEZE) {
            data_len = record_data_package645_packageAA(instance, p_tx, ptr,
                                                        (uint16_t)data_len, ID, &info);
            if (data_len < 0)
                return response_x_byte_err_645(p_err, (uint8_t)(-data_len), 1, tx_len);
        } else {
            if (d.elem.di3 == 0x05 && freeze_mode_check_single_item(instance, ID) < 0)
                return response_x_byte_err_645(p_err, RS_ERR_ID, 1, tx_len);
            ndv_memcopy(p_tx, ptr, (uint16_t)data_len);
        }
        total += data_len; p_tx += data_len; rsd.last_no++;
    }
    *tx_len = (uint8_t)(total + 4);
    return 0;
}

int nd_sg645_read_06(void *instance, unsigned long ID, uint8_t *p_rx, uint8_t *p_tx,
            uint8_t *tx_len, struct context_645_t *ctx)
{
    union dl645_DI_t d;
    struct record_storage_645_id_info_t info;
    uint32_t req[51] = { 0 };
    uint16_t caplen[51] = { 0 };
    struct load_rsd_info_t lrsd;
    uint8_t *ptr = nd_sg_profile_scratch(instance);
    uint8_t *p_err = p_tx - 4;
    uint8_t scheme = 0;
    uint32_t period = 900;

    d.di = ID;
    memset(&lrsd, 0, sizeof(lrsd));
    if (get_record_645_id_info(instance, ID, &info) <= 0)
        return response_x_byte_err_645(p_err, RS_ERR_ID, 1, tx_len);
    if (!info.rd_645obj_len || !info.rd_645obj || info.rd_645obj[0] > 50)
        return response_x_byte_err_645(p_err, RS_ERR_OTHERS, 1, tx_len);
    if (d.elem.di0 == 0xFF) all_columns(&info, req, caplen);
    else if (info.package_num == 1) one_column(&info, d.elem.di0, req, caplen);
    else if (info.package_num == 0xFF) one_column(&info, (uint8_t)(d.elem.di0 + 1), req, caplen);
    else return response_x_byte_err_645(p_err, RS_ERR_OTHERS, 1, tx_len);
    load_scheme(instance, req[1], &scheme, &period, &info);
    info.oad698 |= ((uint32_t)scheme << 13);
    get_record_id_info(instance, info.oad698, &info.id_info);
    for (uint8_t i = 1; i <= req[0]; i++) req[i] |= ((uint32_t)scheme << 13);
    uint8_t *pr = p_rx + 4;
    uint8_t read_num = *pr++;
    if (read_num > 99) read_num = 99;
    struct tm tm_search = { 0 };
    tm_search.tm_min = BCD_BYTE(*pr++);
    tm_search.tm_hour = BCD_BYTE(*pr++);
    tm_search.tm_mday = BCD_BYTE(*pr++);
    tm_search.tm_mon = BCD_BYTE(*pr++) - 1;
    tm_search.tm_year = BCD_BYTE(*pr++) + 100;
    if (!rtc_tm_valid(&tm_search))
        return response_x_byte_err_645(p_err, RS_ERR_OTHERS, 1, tx_len);
    uint32_t start = rtc_mktime(&tm_search);
    lrsd.rsd_info.select = 2;
    lrsd.rsd_info.start_mark = start;
    lrsd.rsd_info.end_mark = start + read_num * period;
    lrsd.rsd_info.interval = period;
    lrsd.rsd_info.mode = 2;
    if (load_search_copy_first_time(instance, ptr, &lrsd, &info) < 0) {
        *tx_len = 0;
        return 0;
    }
    int data_len = record_package_common(instance, ID, ptr, &lrsd.rsd_info, &info,
                                         req, caplen, &lrsd, ctx);
    if (data_len < 0)
        return response_x_byte_err_645(p_err, (uint8_t)(-data_len), 1, tx_len);
    ndv_memcopy(p_tx, ptr, (uint16_t)data_len);
    *tx_len = (uint8_t)(data_len + 4);
    return 0;
}
