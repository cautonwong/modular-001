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

static const uint8_t k_row_di1[6] = { 0xFFu, 0x01u, 0x02u, 0x03u, 0x05u, 0x06u };
static const uint8_t k_row_pkgnum[5] = { 0u, 1u, 3u, 12u, 255u };

static __attribute__((noinline)) uint8_t sg645_read_tariff(void *instance,
                                                           uint8_t def,
                                                           uint8_t over)
{
    uint8_t t = def;
    sg_param_read(stategrid_resource_port((stategrid_context_t *)instance),
                  (uint16_t)(SeasonDay_Para + 3), &t, 1u);
    return t > 12u ? over : t;
}

static uint16_t get_645record_rate_obj_len(void *instance, uint16_t obj_len)
{
    if (obj_len & 0x8000u) {
        uint8_t tariff_num = (uint8_t)(sg645_read_tariff(instance, 4u, 12u) + 1u);
        uint8_t single_len = ((obj_len & 0x3FFFu) == 52u) ? 4u : 8u;
        obj_len = (uint16_t)(single_len * tariff_num);
    }
    return obj_len > (8u * 13u) ? 0u : obj_len;
}

static uint8_t row_di1(const nd_sg645_record_row_t *row)
{
    return k_row_di1[row->di1_pkgnum & 7u];
}

static int guard_check(void *instance, uint32_t ID,
                       const nd_sg645_record_row_t *row)
{
    uint8_t d0 = (uint8_t)ID, d1 = (uint8_t)(ID >> 8), d2 = (uint8_t)(ID >> 16);
    switch ((row->mark_guard >> 3) & 0x0Fu) {
    case ND_SG645_GUARD_SETTLEMENT: {
        uint8_t temp = sg645_read_tariff(instance, 12u, 4u);
        if (d0 == 0u || (d0 > 12u && d0 != 0xFFu)
            || (d1 != 0xFFu && d1 > temp)) {
            return -1;
        }
        return (d2 == 0x0Bu || d2 == 0x0Cu) ? (d1 != 0u ? -1 : 0)
                                            : (d2 >= 3u ? -1 : 0);
    }
    case ND_SG645_GUARD_OVER_CURRENT: {
        if (d2 != 1u || (d1 == 0u && (uint8_t)(d0 - 1u) > 1u)) {
            return -1;
        }
        if (d1 < 16u) {
            return ((0x5CCFu >> d1) & 1u) ? 0 : -1;
        }
        uint8_t k = (uint8_t)(d1 - 33u);
        return (d1 == 0xFFu || (k < 7u && ((0x67u >> k) & 1u))) ? 0 : -1;
    }
    case ND_SG645_GUARD_SWITCH:
        return (d2 != 0u || (d1 == 0u && d0 != 1u)
                || (d1 >= 0x05u && d1 != 0xFFu))
                   ? -1 : 0;
    case ND_SG645_GUARD_PROGRAM_BLOCK:
        return d0 > 10u ? -1 : 0;
    case ND_SG645_GUARD_POWER_OFF:
    case ND_SG645_GUARD_SWITCH_ERR:
    case ND_SG645_GUARD_POWER_ABNORMAL:
        return d1 != 0u ? -1 : 0;
    case ND_SG645_GUARD_HOUR_FREEZE:
        return (d1 > 0x02u && d1 != 0xFFu) ? -1 : 0;
    case ND_SG645_GUARD_DAY_FREEZE: {
        if (d1 >= 0x03u && d1 != 0x10u && d1 != 0xFFu) {
            return -1;
        }
        uint8_t lim = (d2 == 1u) ? 3u : ((d2 == 2u || d2 == 3u) ? 2u : 0xFFu);
        return d0 > lim ? -1 : 0;
    }
    case ND_SG645_GUARD_TARIFF_BIT3:
        return (!(nd_mbase_metertype(nd_mb_mbase(instance)) & BIT3)
                || (d1 >= 0x03u && d1 <= 0x0Au))
                   ? -1 : 0;
    case ND_SG645_GUARD_LOAD_COLUMN:
        return (d0 > 1u
                || (d0 == 0u && ((0x46u >> row_di1(row)) & 1u)))
                   ? -1 : 0;
    default:
        return 0;
    }
}

static int get_record_645_id_info(
    void *instance, uint32_t ID, struct record_storage_645_id_info_t *info)
{
    static const uint32_t k_row_masks[3] = {
        0xFF000000u, 0xFFFFFF00u, 0xFFFF0000u
    };
    const nd_sg645_record_row_t *row = NULL;
    uint8_t di0 = (uint8_t)ID, di1 = (uint8_t)(ID >> 8);
    if (!nd_mb_valid(instance)) {
        return -1;
    }
    for (uint8_t i = 0u;
         i < (uint8_t)(sizeof(nd_sg645_record_rows) / sizeof(nd_sg645_record_rows[0]));
         i++) {
        const nd_sg645_record_row_t *r = &nd_sg645_record_rows[i];
        uint32_t val = ((uint32_t)r->v3 << 24) | ((uint32_t)r->v2 << 16)
                       | ((uint32_t)r->v1 << 8);
        uint8_t rdi1 = row_di1(r);
        if ((ID & k_row_masks[r->mask_cols & 3u]) == val
            && (rdi1 == 0xFFu || di1 == rdi1)) {
            row = r;
            break;
        }
    }
    if (row == NULL || guard_check(instance, ID, row) < 0) {
        return -1;
    }
    const nd_sg645_colset_t *cs = &k_sg645_colsets[(row->mask_cols >> 2) & 0x1Fu];
    uint8_t package = (uint8_t)(row->di1_pkgnum >> 6);
    uint16_t oi = row->rec_oi;
    info->oad698 = ((uint32_t)oi << 16)
                   | (oi == 0x3005u ? 0x0700u : (oi == 0xFF31u ? 0u : 0x0200u));
    info->rd_645obj = (cs->col_off == 0xFFu) ? NULL : k_sg645_col_data + cs->col_off;
    info->rd_645obj_len = (cs->lens_off == 0xFFu) ? NULL : k_sg645_lens_stream + cs->lens_off;
    info->rd_645obj_package_len = (cs->pkg_off == 0xFFu) ? NULL : k_sg645_lens_stream + cs->pkg_off;
    info->package_type = (package == PACKAGE645_FREEZE && di1 != 0xFFu)
                             ? PACKAGE645_NORMAL : package;
    info->package_num = k_row_pkgnum[(row->di1_pkgnum >> 3) & 7u];
    if (info->package_type == PACKAGE645_NORMAL && info->package_num == 1u
        && ((di1 > info->rd_645obj[0] && di1 != 0xFFu)
            || (di0 > 10u && di0 != 0xFFu))) {
        return -1;
    }
    return get_record_id_info(instance, info->oad698, &info->id_info) < 0 ? -1 : 1;
}

int response_x_byte_err_645(uint8_t *p_tx, uint16_t err, uint8_t errLen,
                            uint8_t *tx_len)
{
    if (errLen > 2u) {
        *tx_len = 0u;
        return -1;
    }
    p_tx[0] = (uint8_t)err;
    if (errLen == 2u) {
        p_tx[1] = (uint8_t)(err >> 8);
    }
    *tx_len = errLen;
    return (int)err;
}

static int event_acc_number_times_DI_check(uint32_t id)
{
    uint8_t d0 = (uint8_t)id, d1 = (uint8_t)(id >> 8);
    uint8_t d2 = (uint8_t)(id >> 16), d3 = (uint8_t)(id >> 24);
    if (d3 == 0x03u) {
        if (d2 == 0x30u && d0 == 0u) {
            return 1;
        }
        if (d1 == 0u && d0 == 0u && (d2 == 0x11u || (uint8_t)(d2 - 0x35u) <= 2u)) {
            return 1;
        }
    } else if (d3 == 0x19u && (uint8_t)(d2 - 1u) <= 2u) {
        return (d1 == 0u && (d0 == 1u || d0 == 2u)) ? (int)d0 : -1;
    } else if ((d3 == 0x1Du || d3 == 0x1Eu) && d2 == 0u && d1 == 0u && d0 == 1u) {
        return 1;
    }
    return -1;
}

static uint8_t get_freeze_mode(void *instance, uint8_t di2)
{
    static const uint8_t mode_map[] = { 0, 1, 2, 2, 3, 2, 4, 2, 4, 2, 2 };
    uint8_t mode = 0xFFu;
    if (di2 < sizeof(mode_map)
        && sg_param_read(stategrid_resource_port((stategrid_context_t *)instance),
                         (uint16_t)(TimeFroze_Mode + mode_map[di2]),
                         &mode, 1u) < 0) {
        mode = 0xFFu;
    }
    return mode;
}

static uint8_t get_freeze_shift_value(uint8_t index)
{
    static const uint8_t shifts[13] = {
        0xFF, 0x01, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0xFF
    };
    return index < sizeof(shifts) ? shifts[index] : 0u;
}

static __attribute__((noinline)) int sg645_log_seek(
    void *port, uint32_t save_idx, uint8_t *buf, uint32_t start, uint32_t end,
    struct circular_info_t *ci)
{
    memset(ci, 0, sizeof(*ci));
    ci->start_mark = start;
    ci->end_mark = end;
    ci->mode = 2u;
    return nd_log_output_port(port, save_idx, buf, 1u, ci);
}

static __attribute__((noinline)) void sg645_fill_cols(
    const struct record_storage_645_id_info_t *info, uint8_t first,
    uint8_t count, uint32_t *req, uint16_t *caplen)
{
    req[0] = count;
    caplen[0] = nd_sg645_lens_at(info->rd_645obj_len, 0u);
    for (uint8_t i = 0u; i < count; i++) {
        uint8_t col = (uint8_t)(first + i);
        req[1u + i] = nd_sg645_col_oad(info->rd_645obj, col);
        caplen[1u + i] = nd_sg645_lens_at(info->rd_645obj_len, col);
    }
}

static int sg645_cols_valid(const struct record_storage_645_id_info_t *info)
{
    return info->rd_645obj_len != NULL && info->rd_645obj != NULL
           && info->rd_645obj[0] != 0u && info->rd_645obj[0] <= 50u;
}

static int record_data_package645_packageAA(
    void *instance, uint8_t *dest, uint8_t *src, uint16_t datalen,
    uint32_t ID, const struct record_storage_645_id_info_t *info)
{
    uint8_t *p = dest, *ps = src;
    if (info->package_num == 0u || info->package_num > 50u
        || info->rd_645obj_package_len == NULL) {
        return -1;
    }
    uint8_t mode = get_freeze_mode(instance, (uint8_t)(ID >> 16));
    for (uint8_t i = 0u; i < info->package_num; i++) {
        uint16_t raw = nd_sg645_lens_at(info->rd_645obj_package_len, i);
        uint16_t slen = get_645record_rate_obj_len(instance, raw);
        if (datalen < slen) {
            return -1;
        }
        datalen = (uint16_t)(datalen - slen);
        uint16_t dlen = (!(mode & get_freeze_shift_value(i)) || (raw & BIT14))
                            ? 0u : slen;
        ndv_memcopy(p, ps, dlen);
        p += dlen;
        ps += slen;
        *p++ = 0xAAu;
    }
    return (int)(p - dest);
}

static int record_package_common(
    void *instance, uint32_t ID, uint8_t *buf,
    struct record_storage_645_id_info_t *info, uint32_t *req,
    uint16_t *caplen, uint32_t *rsrc, struct load_rsd_info_t *lrsd,
    struct circular_info_t *ci, struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *ptr = nd_sg_profile_scratch(instance) + 500;
    uint16_t one_len = 0u, len = 0u, number = 0u;
    struct rsd_info_t *rsd = &lrsd->rsd_info;
    uint8_t di1 = (uint8_t)(ID >> 8);

    rsrc[0] = 0u;
    if (ci->unit_size > (cache_max - 500u)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    get_capture_list(instance, info->oad698, rsrc, 3u);
    if (lrsd->read_num != 0u) {
        ptr[0] = 0x1Cu;
        uint32_to_buf_msb(ci->start_mark, &ptr[1]);
        len = (uint16_t)record_change_format_645(
            instance, buf, ptr, 0x20210200u, 0x20210200u, RFC_READ);
        if (len > 5u) {
            return -DAR_BUFFER_OVERFLOW;
        }
    }
    for (uint16_t i = 0u; i < lrsd->read_num; i++) {
        v85xxp_clear_watchdog();
        if (nd_log_output_port(port, info->id_info.save_index, ptr,
                               ci->unit_size, ci) < 0) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (one_len == 0u) {
            one_len = (uint16_t)nd_record_package_01_dialect(
                instance, buf + len, ptr, req, rsrc, caplen, 0u, 1u);
        }
        if ((uint16_t)(len + one_len) > (cache_max - 500u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        uint32_t ts = (ptr[5] == TYPE_date_time_s) ? buf_to_uint32_msb(ptr + 6)
                                                   : 0xFFFFFFFFu;
        uint8_t fill_ff = 0u;
        if (ts != ci->start_mark) {
            if (di1 == 0x06u || di1 == 0x07u) {
                struct circular_info_t fci;
                if (sg645_log_seek(port, info->id_info.save_index, ptr, 0u,
                                   ci->start_mark, &fci) >= 0) {
                    fci.curr_num = (uint16_t)(fci.valid_num - 1u);
                    nd_log_output_port(port, info->id_info.save_index, ptr,
                                       fci.unit_size, &fci);
                }
            } else {
                fill_ff = 1u;
            }
        }
        int n = fill_ff
                    ? (int)one_len
                    : nd_record_package_01_dialect(
                          instance, buf + len, ptr, req, rsrc, caplen, 1u, 1u);
        if (ts != ci->start_mark && (n < 0 || n > 544)) {
            n = 0;
        } else if (fill_ff) {
            memset(buf + len, 0xFF, (size_t)n);
        }
        one_len = (uint16_t)n;
        len = (uint16_t)(len + one_len);
        number++;
        ci->start_mark += rsd->interval;
        ci->curr_num = 0u;
        ci->valid_num = 0u;
    }
    if (ctx != NULL && number != 0u && one_len > 0u) {
        uint8_t first = (uint8_t)(((MAX_READ_DATAFILED_LEN - 9u) / one_len) * one_len + 9u);
        uint8_t follow = (uint8_t)(((MAX_READ_DATAFILED_LEN - 5u) / one_len) * one_len + 5u);
        if (first < 100u || follow < 100u
            || first > MAX_READ_DATAFILED_LEN || follow > MAX_READ_DATAFILED_LEN) {
            first = follow = MAX_READ_DATAFILED_LEN;
        }
        ctx->first_segment_MaxLen = first;
        ctx->follow_segment_MaxLen = follow;
    }
    return (int)len;
}

static int load_search_copy_first_time(
    void *instance, uint8_t *buf, struct load_rsd_info_t *lrsd,
    struct record_storage_645_id_info_t *info, struct circular_info_t *ci)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    if (sg645_log_seek(port, info->id_info.save_index, buf, 0u, 0xFFFFFFFFu,
                       ci) < 0
        || ci->valid_num == 0u) {
        return -1;
    }
    nd_log_output_port(port, info->id_info.save_index, buf, ci->unit_size, ci);
    uint32_t first_sec = buf_to_uint32_msb(buf + CIRCULAR_OFFSET_TIME);
    uint32_t cur_sec = rtc_mktime(nd_sg_profile_time_mut((stategrid_context_t *)instance));
    uint32_t end_sec = lrsd->rsd_info.end_mark;
    if (end_sec > cur_sec) {
        end_sec = cur_sec;
    }
    uint32_t tmp_sec = (first_sec > lrsd->rsd_info.start_mark)
                           ? first_sec : lrsd->rsd_info.start_mark;
    if (tmp_sec > cur_sec) {
        return -1;
    }
    uint32_t interval = lrsd->rsd_info.interval;
    uint32_t rem = tmp_sec % interval;
    lrsd->rsd_info.start_mark = tmp_sec + (rem ? (interval - rem) : 0u);
    if (lrsd->rsd_info.start_mark > cur_sec) {
        return -1;
    }
    lrsd->rsd_info.end_mark = end_sec;
    uint32_t span = end_sec - lrsd->rsd_info.start_mark;
    lrsd->read_num = (uint8_t)(span / interval + ((span % interval) != 0u));
    if (lrsd->read_num == 0u
        || sg645_log_seek(port, info->id_info.save_index, buf,
                          lrsd->rsd_info.start_mark, end_sec, ci) < 0) {
        return -1;
    }
    return 5;
}

static void load_scheme(void *instance, uint32_t req, uint32_t *src,
                        uint8_t *scheme, uint32_t *period,
                        struct record_storage_645_id_info_t *info)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t period_buf[1 + 3 * 8];
    uint8_t no = 0u;
    src[0] = 0u;
    for (uint8_t i = 0u; i < 8u; i++) {
        get_capture_list(instance, info->oad698 + ((uint32_t)i << 13), src, 2u);
        for (uint32_t k = 1u; k <= src[0]; k++) {
            if (check_capture_exist(req, ignore_OAD_Schem(src[k]))) {
                no = i;
            }
        }
    }
    sg_param_read(port, (uint16_t)info->id_info.period_index, period_buf,
                  sizeof(period_buf));
    uint32_t p = buf_to_uint16_msb(&period_buf[no * 3u + 1u]) * 60u;
    *period = p != 0u ? p : 900u;
    *scheme = no;
}

int nd_sg645_read_05(void *instance, unsigned long ID, uint8_t *p_rx,
                     uint8_t *p_tx, uint8_t *tx_len)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct record_storage_645_id_info_t info;
    uint32_t req[51];
    uint16_t caplen[51];
    uint8_t *ptr = nd_sg_profile_scratch(instance);
    uint8_t *p_err = p_tx - 4;
    uint8_t last_no, cycles = 1u, err_code;
    uint8_t di0 = (uint8_t)ID, di1 = (uint8_t)(ID >> 8);
    uint8_t di2 = (uint8_t)(ID >> 16), di3 = (uint8_t)(ID >> 24);

    (void)p_rx;
    if (get_record_645_id_info(instance, (uint32_t)ID, &info) <= 0) {
        err_code = RS_ERR_ID;
        goto err_ret;
    }
    if (di3 != 0x05u && di3 != 0x00u) {
        int ret = event_acc_number_times_DI_check((uint32_t)ID);
        if (ret > 0) {
            uint32_t seq = 0u;
            if (ret == 1) {
                sg_param_read(port, (uint16_t)info.id_info.sequence_index,
                              (uint8_t *)&seq, 4u);
            } else if (info.id_info.acc_time != NULL) {
                seq = *info.id_info.acc_time / 60u;
            }
            if (seq > 999999u) {
                seq = 999999u;
            }
            HEX_BCD(p_tx, seq);
            *tx_len = 7u;
            return 0;
        }
    }
    last_no = di0;
    if (di3 == 0u) {
        uint8_t temp = sg645_read_tariff(instance, 12u, 4u);
        uint32_t oad;
        req[0] = 1u;
        if (di2 == 0x0Bu || di2 == 0x0Cu) {
            oad = 0x20310200u;
            caplen[1] = 4u;
        } else {
            oad = 0x00000200u + ((uint32_t)di2 << 20);
            if (di1 == 0xFFu) {
                caplen[1] = (uint16_t)((temp + 1u) * 4u);
            } else {
                oad += (uint32_t)di1 + 1u;
                caplen[1] = 4u;
            }
        }
        req[1] = oad;
        if (di0 == 0xFFu) {
            cycles = 12u;
            last_no = 1u;
        }
    } else {
        if (!sg645_cols_valid(&info)) {
            err_code = RS_ERR_OTHERS;
            goto err_ret;
        }
        req[0] = 0u;
        if (di1 == 0xFFu || (di3 != 0x05u && info.package_num == 0u)) {
            sg645_fill_cols(&info, 1u, info.rd_645obj[0], req, caplen);
        } else if (di3 == 0x05u) {
            sg645_fill_cols(&info,
                            (uint8_t)(di1 == 0x10u ? 12u : di1 + 1u),
                            (uint8_t)(di1 == 0x10u ? 2u : 1u),
                            req, caplen);
        } else if (info.package_num == 1u) {
            sg645_fill_cols(&info, di1, 1u, req, caplen);
            if (di0 == 0xFFu) {
                cycles = 10u;
                last_no = 1u;
            }
        }
    }
    int total = 0;
    if (cycles == 12u && di3 == 0u) {
        nd_sg698_read_oad(instance, req[1], ptr, 9u);
        uint32_t tmp = buf_to_uint32_msb(ptr + 1);
        if (di2 == 0u || di2 == 3u || di2 == 4u) {
            HEX_BCD_Signed((int32_t)tmp, p_tx, 4);
        } else {
            HEX_BCD(p_tx, tmp);
        }
        total += 4;
        p_tx += 4;
    }
    for (uint8_t i = 0u; i < cycles; i++) {
        uint8_t *scratch = ptr + 500;
        int data_len = nd_record_645_package(instance, scratch, info.oad698,
                                             (uint16_t)last_no, &req[1],
                                             (uint8_t)req[0], caplen, ptr);
        if (data_len == -ND_RECORD_645_EMPTY) {
            uint32_t zero_rsrc[1] = { 0u };
            data_len = nd_record_package_01_dialect(
                instance, ptr, scratch, req, zero_rsrc, caplen, 0u, 1u);
            if (data_len < 0 || data_len > 544) {
                data_len = -1;
            } else {
                memset(ptr, RECORED_FILL_NO_DATA_645, (size_t)data_len);
                if (di3 == 0x05u && di2 <= 7u && di2 != 4u
                    && (di1 == 0x10u || di1 == 0xFFu) && data_len > 18) {
                    memset(ptr + data_len - 18, 0xFF, 18u);
                }
            }
        }
        if (data_len < 0) {
            err_code = (uint8_t)(-data_len);
            goto err_ret;
        }
        if (info.package_type == PACKAGE645_FREEZE) {
            data_len = record_data_package645_packageAA(
                instance, p_tx, ptr, (uint16_t)data_len, (uint32_t)ID, &info);
            if (data_len < 0) {
                err_code = (uint8_t)(-data_len);
                goto err_ret;
            }
        } else {
            if (di3 == 0x05u) {
                uint8_t idx = di1;
                if (di2 == 8u) {
                    if (idx == 2u) {
                        idx = 0x0Cu;
                    }
                } else if (idx == 0x10u) {
                    idx = 0x0Bu;
                }
                if (!(get_freeze_mode(instance, di2)
                      & get_freeze_shift_value(idx))) {
                    err_code = RS_ERR_ID;
                    goto err_ret;
                }
            }
            ndv_memcopy(p_tx, ptr, (uint16_t)data_len);
        }
        total += data_len;
        p_tx += data_len;
        last_no++;
    }
    *tx_len = (uint8_t)(total + 4);
    return 0;
err_ret:
    return response_x_byte_err_645(p_err, err_code, 1u, tx_len);
}

int nd_sg645_read_06(void *instance, unsigned long ID, uint8_t *p_rx,
                     uint8_t *p_tx, uint8_t *tx_len, struct context_645_t *ctx)
{
    struct record_storage_645_id_info_t info;
    uint32_t req[6];
    uint16_t caplen[6];
    uint32_t rsrc[50];
    struct load_rsd_info_t lrsd;
    uint8_t *ptr = nd_sg_profile_scratch(instance);
    uint8_t *p_err = p_tx - 4;
    uint8_t scheme = 0u;
    uint32_t period = 900u;
    uint8_t di0 = (uint8_t)ID, err_code;

    if (get_record_645_id_info(instance, (uint32_t)ID, &info) <= 0) {
        err_code = RS_ERR_ID;
        goto err_ret;
    }
    if (!sg645_cols_valid(&info) || info.rd_645obj[0] > 5u) {
        err_code = RS_ERR_OTHERS;
        goto err_ret;
    }
    if (di0 == 0xFFu) {
        sg645_fill_cols(&info, 1u, info.rd_645obj[0], req, caplen);
    } else if (info.package_num == 1u || info.package_num == 0xFFu) {
        sg645_fill_cols(&info, (uint8_t)(di0 + (info.package_num == 0xFFu)), 1u,
                        req, caplen);
    } else {
        err_code = RS_ERR_OTHERS;
        goto err_ret;
    }
    load_scheme(instance, req[1], rsrc, &scheme, &period, &info);
    uint32_t smask = (uint32_t)scheme << 13;
    info.oad698 |= smask;
    get_record_id_info(instance, info.oad698, &info.id_info);
    for (uint32_t i = 1u; i <= req[0]; i++) {
        req[i] |= smask;
    }
    uint8_t *pr = p_rx + 4;
    uint8_t read_num = *pr++;
    if (read_num > 99u) {
        read_num = 99u;
    }
    struct tm tm_search = { 0 };
    _Static_assert(offsetof(struct tm, tm_year) - offsetof(struct tm, tm_min)
                       == 4u * sizeof(int),
                   "struct tm min..year must be contiguous ints");
    int *tf = &tm_search.tm_min;
    for (uint8_t i = 0u; i < 5u; i++) {
        tf[i] = BCD_BYTE(*pr++);
    }
    tm_search.tm_mon -= 1;
    tm_search.tm_year += 100;
    if (!rtc_tm_valid(&tm_search)) {
        err_code = RS_ERR_OTHERS;
        goto err_ret;
    }
    uint32_t start = rtc_mktime(&tm_search);
    lrsd.rsd_info.start_mark = start;
    lrsd.rsd_info.end_mark = start + read_num * period;
    lrsd.rsd_info.interval = period;
    struct circular_info_t ci;
    if (load_search_copy_first_time(instance, ptr + 500, &lrsd, &info, &ci) < 0) {
        *tx_len = 0u;
        return 0;
    }
    int data_len = record_package_common(instance, (uint32_t)ID, ptr, &info,
                                         req, caplen, rsrc, &lrsd, &ci, ctx);
    if (data_len < 0) {
        err_code = (uint8_t)(-data_len);
        goto err_ret;
    }
    ndv_memcopy(p_tx, ptr, (uint16_t)data_len);
    *tx_len = (uint8_t)(data_len + 4);
    return 0;
err_ret:
    return response_x_byte_err_645(p_err, err_code, 1u, tx_len);
}
