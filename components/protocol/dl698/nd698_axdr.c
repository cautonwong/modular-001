#include "components/protocol/dl698/nd698_axdr.h"
#include <string.h>
#include <time.h>
#include "components/core/utils/utils.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd698_wire.h"
#include "components/services/time_format/time_format.h"

enum { RSD_MARK_1, RSD_NUMBER_1, RSD_MARK_2, RSD_NUMBER_2 };


static inline __attribute__((always_inline)) uint16_t cursor_remaining(const nd698_axdr_cursor_t *cur)
{
    return (cur->offset >= cur->len)
               ? 0
               : (uint16_t)(cur->len - cur->offset);
}

static inline __attribute__((always_inline)) int cursor_has(
    const nd698_axdr_cursor_t *cur, uint32_t need)
{ return ((uint32_t)cur->offset + need) <= cur->len; }

uint16_t nd698_axdr_record_len_get(const uint8_t *data, uint16_t remaining,
                                   uint16_t *rsd_len, uint16_t *rcsd_len)
{
    uint16_t pos, total;
    uint8_t count;
    if (remaining == 0u) return 0;
    if (data[0] == 0u) total = 1u;
    else if (data[0] == 9u) { if (remaining < 2u) return 0; total = 2u; }
    else if (data[0] != 1u && data[0] != 2u) return 0;
    else {
        count = data[0] == 1u ? 1u : 3u;
        pos = 5u;
        while (count--) {
            if (pos >= remaining) return 0;
            uint16_t part = axdr_get_len(data + pos, (uint16_t)(remaining - pos));
            if (part == 0u) return 0;
            pos = (uint16_t)(pos + part);
        }
        total = pos;
    }
    if (rsd_len != NULL) *rsd_len = total;
    remaining = (uint16_t)(remaining - total);
    data += total;
    if (remaining == 0u) return 0;
    count = data[0];
    pos = 1u;
    while (count--) {
        if ((uint16_t)(remaining - pos) < 5u) return 0;
        uint8_t csd = data[pos]; pos = (uint16_t)(pos + 5u);
        if (csd != 1u) continue;
        if (pos >= remaining) return 0;
        uint16_t need = (uint16_t)(1u + data[pos] * 4u);
        if (need > (uint16_t)(remaining - pos)) return 0;
        pos = (uint16_t)(pos + need);
    }
    if (rcsd_len != NULL) *rcsd_len = pos;
    return (uint16_t)(total + pos);
}

uint16_t nd698_axdr_get_octet_string(nd698_axdr_cursor_t *cur,
                                     uint16_t *offset, uint16_t *len_len)
{
    uint16_t len = 0;
    uint8_t form;

    form = axdr_decode(ND698_TYPE_OCTET_STRING, cur->data + cur->offset,
                       cursor_remaining(cur), &len);
    *len_len = form;
    cur->offset = (uint16_t)(cur->offset + form);
    *offset = cur->offset;
    cur->offset = (uint16_t)(cur->offset + len);
    return len;
}

static inline __attribute__((always_inline)) uint32_t dt_buf_to_second(const uint8_t *dt)
{
    struct tm time;

    time.tm_year = (uint8_t)((((uint16_t)dt[0] << 8) | dt[1]) - 1900u);
    time.tm_mon = (uint8_t)(dt[2] - 1u);
    time.tm_mday = dt[3];
    time.tm_hour = dt[4];
    time.tm_min = dt[5];
    time.tm_sec = dt[6];
    return rtc_mktime(&time);
}

/* 698 date_time_s body: YYYY MM DD hh mm ss, 7 bytes, no tag. */
uint8_t nd698_check_datetime_valid(const uint8_t *p)
{
    uint16_t year2 = (uint16_t)((((uint16_t)p[0] << 8) | p[1]) - 2000u);
    uint8_t timer[6];

    timer[0] = p[3];
    timer[1] = p[2];
    timer[2] = (uint8_t)year2;
    timer[3] = p[4];
    timer[4] = p[5];
    timer[5] = p[6];
    if (Date_Format_Check(timer) != 0) {
        return 0;
    }
    return (uint8_t)(Time_Format_Check(&timer[3]) == 0);
}

static inline __attribute__((always_inline)) uint8_t read_u8(nd698_axdr_cursor_t *cur)
{
    return cur->data[cur->offset++];
}

static inline __attribute__((always_inline)) uint32_t read_u32_msb(nd698_axdr_cursor_t *cur)
{
    const uint8_t *p = cur->data + cur->offset;

    cur->offset = (uint16_t)(cur->offset + 4u);
    return nd698_read_u32_be(p);
}

static inline __attribute__((always_inline)) int read_datetime_mark(nd698_axdr_cursor_t *cur, uint32_t *mark)
{
    if (!cursor_has(cur, 8u)) {
        return 0;
    }
    if ((read_u8(cur) != ND698_TYPE_DATE_TIME_S)
        || (nd698_check_datetime_valid(cur->data + cur->offset) == 0u)) {
        return 0;
    }
    *mark = dt_buf_to_second(cur->data + cur->offset);
    cur->offset = (uint16_t)(cur->offset + 7u);
    return 1;
}

/* Selector 2 carries three consecutive length-prefixed A-XDR values. */
static int selector_2_payload_len(nd698_axdr_cursor_t *cur, uint16_t *total)
{
    uint16_t remaining = cursor_remaining(cur);
    uint16_t at = 0, item;
    uint8_t i = 3u;

    do {
        item = axdr_get_len(cur->data + cur->offset + at, remaining);
        if (item == 0u) {
            return 0;
        }
        at = (uint16_t)(at + item);
        remaining = (uint16_t)(remaining - item);
    } while (--i != 0u);
    *total = at;
    return 1;
}

/* Protocol search ranges are half-open; the table driver reads them closed. */
static inline __attribute__((always_inline)) void normalize_search_range(nd698_rsd_info_t *rsd)
{
    if ((rsd->start_mark == 0u) && (rsd->end_mark == 0u)) {
        rsd->start_mark = 1;
    }
    if (rsd->end_mark > 0u) {
        rsd->end_mark--;
    }
}

static inline __attribute__((always_inline)) uint8_t freeze_periodic(uint16_t oi)
{ return (uint8_t)(((uint16_t)(oi - 0x5001u) <= 6u) && (oi != 0x5005u)); }

/* A periodic freeze searched by one time point also searches one period. */
static inline __attribute__((always_inline)) void freeze_add_period(uint32_t oad, nd698_rsd_info_t *rsd)
{
    uint16_t oi = ND698_OAD_OI(oad);

    if ((freeze_periodic(oi) != 0u) && (oi != 0x5006u)) {
        rsd->end_mark = 0xffffffffu;
    }
}

static inline __attribute__((always_inline)) int decode_marks(nd698_axdr_cursor_t *cur, nd698_rsd_info_t *rsd,
                        uint8_t count, uint8_t mode, uint8_t freeze,
                        uint32_t oad)
{
    for (uint8_t i = 0; i < count; i++) {
        uint32_t mark;

        if (!read_datetime_mark(cur, &mark)) {
            return 0;
        }
        if (i == 0u) {
            rsd->start_mark = mark; rsd->end_mark = mark;
        } else {
            rsd->end_mark = mark;
        }
    }
    if (count > 1u) {
        normalize_search_range(rsd);
    }
    rsd->mode = mode;
    if ((freeze != 0u) && (count == 1u)) {
        freeze_add_period(oad, rsd);
    }
    return 1;
}

static inline __attribute__((always_inline)) int decode_numbers(nd698_axdr_cursor_t *cur, nd698_rsd_info_t *rsd,
                          uint8_t range)
{
    for (uint8_t i = 0; i <= range; i++) {
        if (!cursor_has(cur, 5u)) {
            return 0;
        }
        if (read_u8(cur) != ND698_TYPE_DOUBLE_LONG_UNSIGNED) {
            return 0;
        }
        if (i == 0u) {
            rsd->start_mark = read_u32_msb(cur);
            if (range == 0u) {
                rsd->end_mark = rsd->start_mark;
            }
        } else {
            rsd->end_mark = read_u32_msb(cur);
            normalize_search_range(rsd);
        }
    }
    rsd->mode = 1;
    return 1;
}

/* One trailing interval: a freeze validates the unit against its period OI,
 * an event range reads the unit without validation. NULL means none. */
static inline __attribute__((always_inline)) int decode_interval(nd698_axdr_cursor_t *cur, nd698_rsd_info_t *rsd,
                           uint16_t oi, uint8_t freeze)
{
    static const uint16_t period_oi[6] = { 0x5001u, 0x5002u, 0x5003u, 0x5004u, 0x5006u, 0x5007u };
    const uint8_t *p = cur->data + cur->offset;
    uint16_t value; uint8_t unit;

    if (!cursor_has(cur, 1u)) {
        return 0;
    }
    if (p[0] == ND698_TYPE_NULL) {
        cur->offset++;
        return 1;
    }
    /* The third RSD value is a TI interval or NULL; a short non-TI value
     * would otherwise leave the cursor misaligned inside the RCSD field. */
    if (p[0] != ND698_TYPE_TI) {
        return 0;
    }
    if (!cursor_has(cur, 4u)) {
        return 0;
    }
    unit = p[1];
    value = (uint16_t)(((uint16_t)p[2] << 8) | p[3]);
    cur->offset = (uint16_t)(cur->offset + 4u);
    if (freeze == 0u) {
        rsd->interval = nd_dl698_ti_to_second(unit, value);
        return 1;
    }
    if (freeze_periodic(oi) == 0u) {
        rsd->interval = 0;
        rsd->interval_special = 0;
        return 1;
    }
    if ((unit > 5u) || (period_oi[unit] != oi)) {
        return 0;
    }
    rsd->interval = nd_dl698_ti_to_second(unit, value);
    if ((oi == 0x5006u) && (value != 0u)) {
        rsd->interval_special = value;
    }
    return 1;
}

/* Skip a selection the table does not know, exactly as the legacy handlers
 * did after reading the RSD OAD. */
static inline __attribute__((always_inline)) void skip_payload(nd698_axdr_cursor_t *cur, uint8_t selector)
{
    uint16_t len = 0;

    if (selector == 1u) {
        len = axdr_get_len(cur->data + cur->offset, cursor_remaining(cur));
    } else if (!selector_2_payload_len(cur, &len)) {
        return;
    }
    cur->offset = (uint16_t)(cur->offset + len);
}

static inline __attribute__((always_inline)) int decode_body(nd698_axdr_cursor_t *cur, uint32_t oad,
                       uint8_t shape, uint8_t mode, uint8_t freeze,
                       nd698_rsd_info_t *rsd)
{
    uint16_t len;
    uint16_t end;
    uint8_t tag;
    int ok;

    if (shape < RSD_MARK_2) {
        len = axdr_get_len(cur->data + cur->offset, cursor_remaining(cur));
        if (len == 0u) {
            return 0;
        }
    } else if (!selector_2_payload_len(cur, &len)) {
        return 0;
    }
    end = (uint16_t)(cur->offset + len);

    if ((shape & 1u) == 0u) {
        uint8_t count = (uint8_t)(shape >= RSD_MARK_2 ? 2u : 1u);

        ok = decode_marks(cur, rsd, count, mode, freeze, oad);
        if ((count == 2u) && (ok != 0)) {
            ok = decode_interval(cur, rsd, ND698_OAD_OI(oad), freeze);
        }
    } else {
        uint8_t range = (uint8_t)(shape == RSD_NUMBER_2 ? 1u : 0u);

        ok = decode_numbers(cur, rsd, range);
        if ((range != 0u) && (ok != 0)) {
            tag = read_u8(cur);
            if (tag != ND698_TYPE_NULL) {
                if (tag != ND698_TYPE_DOUBLE_LONG_UNSIGNED) {
                    ok = 0;
                } else {
                    rsd->interval = read_u32_msb(cur);
                }
            }
        }
    }
    if (ok == 0) {
        cur->offset = end;
    }
    return ok;
}

int nd698_rsd_decode(nd698_axdr_cursor_t *cur, uint32_t oad,
                     nd698_rsd_info_t *rsd)
{
    uint8_t freeze = (uint8_t)((oad >> 28) == 5u);
    uint32_t rsd_oad;
    uint8_t selector;

    *rsd = (nd698_rsd_info_t){ 0 };
    selector = read_u8(cur);
    rsd->select = selector;
    if (selector == 0u) {
        return -DAR_RW_REJECT;
    }
    if (selector == 9u) {
        rsd->last_no = read_u8(cur);
        rsd->end_mark = 0xffffffffu;
        return 1;
    }
    if ((selector != 1u) && (selector != 2u)) {
        return -DAR_RW_REJECT;
    }
    rsd_oad = read_u32_msb(cur);
    if ((rsd_oad & 0x0000ffffu) == 0x00000200u) {
        uint16_t oi = (uint16_t)(rsd_oad >> 16);
        if ((oi >= 0x201eu) && (oi <= 0x2023u)) {
            static const uint8_t rows[6] = {
                2u, 0xFFu, 3u, 0x0Au, 0x05u, 0x0Du
            };
            uint8_t row = rows[oi - 0x201eu];
            if ((row != 0xFFu) && (((row >> 3) & 1u) == freeze)) {
                return decode_body(cur, oad,
                                   (uint8_t)(((row & 4u) != 0u
                                              ? RSD_NUMBER_1 : RSD_MARK_1)
                                             + (uint8_t)(selector - 1u) * 2u),
                                   (uint8_t)(row & 3u), freeze, rsd);
            }
        }
    }
    skip_payload(cur, selector);
    return 0;
}

int nd698_rcsd_decode(nd698_axdr_cursor_t *cur, uint32_t oad,
                      uint32_t *rcsd_list)
{
    uint8_t count;
    uint8_t i;

    if (!cursor_has(cur, 1u)) {
        rcsd_list[0] = 0u;
        return -DAR_RW_REJECT;
    }
    count = read_u8(cur);
    rcsd_list[0] = count;
    if (count > ND698_REQ_RCSD_MAX) {
        return -DAR_RW_REJECT;
    }
    if (count == 0u) {
        return (0x50020200u == oad) ? -DAR_RW_REJECT : 1;
    }
    for (i = 0; i < count; i++) {
        uint32_t rcsd_oad;
        uint8_t csd;

        if (!cursor_has(cur, 5u)) {
            return -DAR_RW_REJECT;
        }
        csd = read_u8(cur);
        rcsd_oad = read_u32_msb(cur);
        rcsd_list[1 + i] = rcsd_oad;
        if (csd == 1u) {
            /* ROAD: a sub-OAD list follows the column OAD; skip it whole so
             * the next entry starts on its own CSD. */
            uint8_t subs;

            if (!cursor_has(cur, 1u)) {
                return -DAR_RW_REJECT;
            }
            subs = read_u8(cur);
            if (!cursor_has(cur, (uint32_t)subs * 4u)) {
                return -DAR_RW_REJECT;
            }
            cur->offset = (uint16_t)(cur->offset + (uint16_t)subs * 4u);
        }
    }
    if ((oad & 0xFFFF0000u) == 0x50020000u) {
        uint8_t schem_no = 0xFFu;

        for (i = 0; i < count; i++) {
            uint32_t r = rcsd_list[1 + i];
            uint8_t schem;

            if ((r == 0x20210200u) || (r == 0x20230200u)) {
                continue;
            }
            schem = ND698_OAD_SCHEM(r);
            if (schem_no == 0xFFu) {
                schem_no = schem;
            } else if (schem_no != schem) {
                return -DAR_RW_REJECT;
            }
        }
    }
    return 1;
}

uint8_t nd698_axdr_put_oid(uint8_t *buf, uint16_t oi)
{
    buf[0] = ND698_TYPE_OCTET_STRING;
    buf[1] = 2;
    buf[2] = (uint8_t)(oi >> 8);
    buf[3] = (uint8_t)oi;
    return 4;
}
