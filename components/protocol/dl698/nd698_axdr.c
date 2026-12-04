#include "components/protocol/dl698/nd698_axdr.h"

#include <string.h>
#include <time.h>

#include "components/core/utils/utils.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/services/time_format/time_format.h"

/* Bytes received but not parsed yet. Bounds every A-XDR read on the APDU. */
static uint16_t cursor_remaining(const nd698_axdr_cursor_t *cur)
{
    if (cur->offset >= cur->len) {
        return 0;
    }
    return (uint16_t)(cur->len - cur->offset);
}

/* axdr_get_len reads a component tag before the payload. Parse a stack copy
 * so the received APDU stays read-only. */
static uint16_t record_component_len(const uint8_t *data, uint16_t remaining,
                                     uint8_t tag)
{
    uint8_t buf[64];
    uint16_t take = remaining < (uint16_t)(sizeof(buf) - 1)
                    ? remaining : (uint16_t)(sizeof(buf) - 1);

    buf[0] = tag;
    memcpy(buf + 1, data, take);
    return axdr_get_len(buf, (uint16_t)(take + 1));
}

uint16_t nd698_axdr_record_len_get(const uint8_t *data, uint16_t remaining,
                                   uint16_t *rsd_len, uint16_t *rcsd_len)
{
    const uint8_t *p = data;
    uint16_t len;

    len = record_component_len(p, remaining, ND698_TYPE_RSD);
    if ((len == 0) || (len > remaining)) {
        return 0;
    }
    p += len;
    remaining = (uint16_t)(remaining - len);
    if (rsd_len != NULL) {
        *rsd_len = len;
    }

    len = record_component_len(p, remaining, ND698_TYPE_RCSD);
    if (len == 0) {
        return 0;
    }
    p += len;

    if (rcsd_len != NULL) {
        *rcsd_len = len;
    }
    return (uint16_t)(p - data);
}

uint16_t nd698_axdr_get_octet_string(nd698_axdr_cursor_t *cur,
                                     uint16_t *offset, uint16_t *len_len)
{
    const uint8_t *apdu = cur->data;
    uint16_t len = 0;

    *len_len = axdr_decode(ND698_TYPE_OCTET_STRING, apdu + cur->offset, (uint16_t)(cur->len > cur->offset ? cur->len - cur->offset : 0), &len);
    cur->offset += *len_len;
    *offset = cur->offset;
    cur->offset += len;
    return len;
}

static uint32_t dt_buf_to_second(const uint8_t *dt)
{
    uint16_t year;
    struct tm time;

    year = (uint16_t)(((uint16_t)dt[0] << 8) | (uint16_t)dt[1]);
    dt += 2;

    time.tm_year = (uint8_t)(year - 1900);
    time.tm_mon = (*dt++) - 1;
    time.tm_mday = *dt++;
    time.tm_hour = *dt++;
    time.tm_min = *dt++;
    time.tm_sec = *dt++;

    return rtc_mktime(&time);
}

/* 698 date_time_s body: YYYY MM DD hh mm ss, 7 bytes, no tag. */
uint8_t nd698_check_datetime_valid(const uint8_t *p)
{
    uint16_t year2 = 0;
    uint8_t timer[6] = { 0 };

    mem_swap_cpy((uint8_t *)&year2, (void *)p, 2);
    year2 = year2 - 2000;
    timer[0] = *(p + 3); /* day */
    timer[1] = *(p + 2); /* month */
    timer[2] = (uint8_t)year2;
    timer[3] = *(p + 4); /* hour */
    timer[4] = *(p + 5); /* min */
    timer[5] = *(p + 6); /* sec */

    if (Date_Format_Check(timer)) {
        return 0;
    }
    if (Time_Format_Check(&timer[3])) {
        return 0;
    }

    return 1;
}

static uint8_t read_u8(nd698_axdr_cursor_t *cur)
{
    return cur->data[cur->offset++];
}

static uint32_t read_u32_msb(nd698_axdr_cursor_t *cur)
{
    const uint8_t *p = cur->data + cur->offset;
    uint32_t value = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
                     | ((uint32_t)p[2] << 8) | (uint32_t)p[3];

    cur->offset += 4;
    return value;
}

/* Consume one date_time_s mark; leaves the offset advanced and the caller
 * rolls back to its cache point on failure. */
static int read_datetime_mark(nd698_axdr_cursor_t *cur, uint32_t *mark)
{
    const uint8_t *apdu = cur->data;

    if ((read_u8(cur) != ND698_TYPE_DATE_TIME_S)
        || (0 == nd698_check_datetime_valid(&apdu[cur->offset]))) {
        return 0;
    }
    *mark = dt_buf_to_second(apdu + cur->offset);
    cur->offset += 7;
    return 1;
}

/* Selector 2 carries three consecutive length-prefixed A-XDR values. */
static int selector_2_payload_len(nd698_axdr_cursor_t *cur, uint16_t *total)
{
    const uint8_t *apdu = cur->data;
    uint16_t remain = cursor_remaining(cur);
    uint16_t data_len;
    uint16_t item_len;

    data_len = axdr_get_len(apdu + cur->offset, remain);
    if (data_len == 0) {
        return 0;
    }
    remain = (uint16_t)(remain - data_len);
    item_len = axdr_get_len(apdu + cur->offset + data_len, remain);
    if (item_len == 0) {
        return 0;
    }
    data_len = (uint16_t)(data_len + item_len);
    remain = (uint16_t)(remain - item_len);
    item_len = axdr_get_len(apdu + cur->offset + data_len, remain);
    if (item_len == 0) {
        return 0;
    }
    *total = (uint16_t)(data_len + item_len);
    return 1;
}

/* Protocol search ranges are half-open; the table driver reads them closed. */
static void normalize_search_range(nd698_rsd_info_t *rsd)
{
    if ((rsd->start_mark == 0) && (rsd->end_mark == 0)) {
        rsd->start_mark = 1;
    }
    if (rsd->end_mark > 0) {
        rsd->end_mark--;
    }
}

/* Selector 1, event: one mark or one record number. */
static int decode_rsd_event_selector_1(nd698_axdr_cursor_t *cur,
                                       nd698_rsd_info_t *rsd)
{
    const uint8_t *apdu = cur->data;
    uint32_t rsd_oad;
    uint16_t data_len;
    uint16_t offset_cache;

    rsd_oad = read_u32_msb(cur);

    offset_cache = cur->offset;
    data_len = axdr_get_len(apdu + cur->offset, cursor_remaining(cur));
    if (data_len == 0) {
        return 0;
    }
    offset_cache = (uint16_t)(offset_cache + data_len);
    switch (rsd_oad) {
    case 0x201e0200: /* event occurrence time */
    case 0x20200200: /* event end time */
        if (!read_datetime_mark(cur, &rsd->start_mark)) {
            cur->offset = offset_cache;
            return 0;
        }
        rsd->end_mark = rsd->start_mark;

        if (rsd_oad == 0x201e0200) {
            rsd->mode = 2;
        } else {
            rsd->mode = 3;
        }
        break;

    case 0x20220200: /* event record number */
        if (read_u8(cur) != ND698_TYPE_DOUBLE_LONG_UNSIGNED) {
            cur->offset = offset_cache;
            return 0;
        }

        rsd->start_mark = read_u32_msb(cur);
        rsd->end_mark = rsd->start_mark;
        rsd->mode = 1;
        break;

    default:
        cur->offset += data_len;
        return 0;
    }

    return 1;
}

static uint8_t freeze_non_period_type_judge(uint16_t oi)
{
    if ((oi <= 0x5007) && (oi >= 0x5001) && (oi != 0x5005)) {
        return 0; /* periodic freeze */
    }

    return 1; /* non-periodic freeze */
}

/* A periodic freeze (other than month) searched by a single time point also
 * searches one period forward. */
static int freeze_selector_1_add_period(uint32_t oad, nd698_rsd_info_t *rsd)
{
    uint16_t frz_oi = (uint16_t)((oad & 0xFFFF0000) >> 16);

    if ((1 == freeze_non_period_type_judge(frz_oi)) || (frz_oi == 0x5006)) {
        return -DAR_TYPE_NOT_MATCH;
    }

    rsd->end_mark = 0xFFFFFFFF;
    return 1;
}

static int decode_rsd_freeze_selector_1(nd698_axdr_cursor_t *cur, uint32_t oad,
                                        nd698_rsd_info_t *rsd)
{
    const uint8_t *apdu = cur->data;
    uint32_t rsd_oad;
    uint16_t data_len;
    uint16_t offset_cache;

    rsd_oad = read_u32_msb(cur);

    offset_cache = cur->offset;
    data_len = axdr_get_len(apdu + cur->offset, cursor_remaining(cur));
    if (data_len == 0) {
        return 0;
    }
    offset_cache = (uint16_t)(offset_cache + data_len);

    switch (rsd_oad) {
    case 0x20210200: /* freeze time */
        if (!read_datetime_mark(cur, &rsd->start_mark)) {
            cur->offset = offset_cache;
            return 0;
        }

        rsd->end_mark = rsd->start_mark;
        rsd->mode = 2;
        /* Legacy ignores this result; a non-periodic freeze keeps one point. */
        (void)freeze_selector_1_add_period(oad, rsd);
        break;

    case 0x20230200: /* freeze record number */
        if (read_u8(cur) != ND698_TYPE_DOUBLE_LONG_UNSIGNED) {
            cur->offset = offset_cache;
            return 0;
        }
        rsd->start_mark = read_u32_msb(cur);
        rsd->end_mark = rsd->start_mark;
        rsd->mode = 1;
        break;

    default:
        cur->offset += data_len;
        return 0;
    }

    return 1;
}

static int decode_rsd_freeze_selector_2(nd698_axdr_cursor_t *cur, uint32_t oad,
                                        nd698_rsd_info_t *rsd)
{
    const uint8_t *apdu = cur->data;
    uint16_t value;
    uint8_t tag;
    uint32_t rsd_oad;
    uint16_t oi = ND698_OAD_OI(oad);
    uint16_t data_len;
    uint16_t offset_cache;

    rsd_oad = read_u32_msb(cur);

    offset_cache = cur->offset;
    if (!selector_2_payload_len(cur, &data_len)) {
        return 0;
    }
    offset_cache = (uint16_t)(offset_cache + data_len);

    switch (rsd_oad) {
    case 0x20210200: /* freeze time */
        if (!read_datetime_mark(cur, &rsd->start_mark)
            || !read_datetime_mark(cur, &rsd->end_mark)) {
            cur->offset = offset_cache;
            return 0;
        }
        normalize_search_range(rsd);

        if (apdu[cur->offset] != ND698_TYPE_NULL) {
            /* Periodic freeze interval must match the freeze period unit. */
            if ((oi <= 0x5007) && (oi >= 0x5001) && (oi != 0x5005)) {
                uint8_t unit = apdu[cur->offset + 1];
                /* Only second, minute, hour, day and month intervals. */
                if ((apdu[cur->offset] != ND698_TYPE_TI) || (unit > 5)) {
                    cur->offset = offset_cache;
                    return 0;
                }

                value = (uint16_t)(((uint16_t)apdu[cur->offset + 2] << 8)
                                   | (uint16_t)apdu[cur->offset + 3]);

                if (!(((unit == 1) && (oi == 0x5002))
                      || ((unit == 2) && (oi == 0x5003))
                      || ((unit == 3) && (oi == 0x5004))
                      || ((unit == 4) && (oi == 0x5006))
                      || ((unit == 0) && (oi == 0x5001))
                      || ((unit == 5) && (oi == 0x5007)))) {
                    cur->offset = offset_cache;
                    return 0;
                }

                rsd->interval = nd_dl698_ti_to_second(unit, value);
                rsd->interval_special = 0;
                if ((unit == 4) && (oi == 0x5006) && (value != 0)) {
                    /* Month freeze keeps the month count, not 30-day seconds. */
                    rsd->interval_special = value;
                }
            } else {
                rsd->interval = 0;
                rsd->interval_special = 0;
            }

            cur->offset += 3;
        }

        cur->offset++;

        rsd->mode = 2;
        break;

    case 0x20230200: /* freeze record number range */
        if (read_u8(cur) != ND698_TYPE_DOUBLE_LONG_UNSIGNED) {
            cur->offset = offset_cache;
            return 0;
        }

        rsd->start_mark = read_u32_msb(cur);

        if (read_u8(cur) != ND698_TYPE_DOUBLE_LONG_UNSIGNED) {
            cur->offset = offset_cache;
            return 0;
        }

        rsd->end_mark = read_u32_msb(cur);

        normalize_search_range(rsd);

        tag = read_u8(cur);
        if (tag != ND698_TYPE_NULL) {
            if (tag != ND698_TYPE_DOUBLE_LONG_UNSIGNED) {
                cur->offset = offset_cache;
                return 0;
            }
            rsd->interval = read_u32_msb(cur);
        }

        rsd->mode = 1;

        break;

    default:
        cur->offset += data_len;
        return 0;
    }

    return 1;
}

static int decode_rsd_event_selector_2(nd698_axdr_cursor_t *cur,
                                       nd698_rsd_info_t *rsd)
{
    const uint8_t *apdu = cur->data;
    uint16_t value = 0;
    uint8_t tag;
    uint16_t data_len;
    uint32_t rsd_oad;
    uint16_t offset_cache;

    rsd_oad = read_u32_msb(cur);

    offset_cache = cur->offset;
    if (!selector_2_payload_len(cur, &data_len)) {
        return 0;
    }
    offset_cache = (uint16_t)(offset_cache + data_len);

    switch (rsd_oad) {
    case 0x201e0200: /* event occurrence time */
    case 0x20200200: /* event end time */
        if (!read_datetime_mark(cur, &rsd->start_mark)
            || !read_datetime_mark(cur, &rsd->end_mark)) {
            cur->offset = offset_cache;
            return 0;
        }
        normalize_search_range(rsd);

        if (apdu[cur->offset] != ND698_TYPE_NULL) {
            uint8_t unit;
            value = (uint16_t)(((uint16_t)apdu[cur->offset + 2] << 8)
                               | (uint16_t)apdu[cur->offset + 3]);

            unit = apdu[cur->offset + 1];
            rsd->interval = nd_dl698_ti_to_second(unit, value);
            cur->offset += 4;
        } else {
            cur->offset += 1;
        }

        rsd->mode = 2;

        if (rsd_oad == 0x20200200) {
            rsd->mode = 3;
        }

        break;

    case 0x20220200: /* event record number range */
        if (read_u8(cur) != ND698_TYPE_DOUBLE_LONG_UNSIGNED) {
            cur->offset = offset_cache;
            return 0;
        }

        rsd->start_mark = read_u32_msb(cur);

        if (read_u8(cur) != ND698_TYPE_DOUBLE_LONG_UNSIGNED) {
            cur->offset = offset_cache;
            return 0;
        }

        rsd->end_mark = read_u32_msb(cur);

        normalize_search_range(rsd);

        tag = read_u8(cur);
        if (tag != ND698_TYPE_NULL) {
            if (tag != ND698_TYPE_DOUBLE_LONG_UNSIGNED) {
                cur->offset = offset_cache;
                return 0;
            }

            rsd->interval = read_u32_msb(cur);
        }

        rsd->mode = 1;

        break;

    default:
        cur->offset += data_len;
        return 0;
    }

    return 1;
}

static int decode_rsd_selector_9(nd698_axdr_cursor_t *cur,
                                 nd698_rsd_info_t *rsd)
{
    rsd->last_no = read_u8(cur);

    rsd->start_mark = 0;
    rsd->end_mark = 0xffffffffU;
    rsd->mode = 0;

    return 1;
}

int nd698_rsd_decode(nd698_axdr_cursor_t *cur, uint32_t oad,
                     nd698_rsd_info_t *rsd)
{
    int ret = -DAR_RW_REJECT;
    uint8_t oad_type = (uint8_t)(oad >> 28);

    memset(rsd, 0, sizeof(*rsd));
    rsd->select = read_u8(cur);

    switch (rsd->select) {
    case 0: /* NULL */
        break;

    case 1:
        if (oad_type == 5) { /* freeze */
            ret = decode_rsd_freeze_selector_1(cur, oad, rsd);
        } else { /* event */
            ret = decode_rsd_event_selector_1(cur, rsd);
        }
        break;

    case 2:
        if (oad_type == 5) {
            ret = decode_rsd_freeze_selector_2(cur, oad, rsd);
        } else {
            ret = decode_rsd_event_selector_2(cur, rsd);
        }
        break;

    case 9:
        ret = decode_rsd_selector_9(cur, rsd);
        break;

    default:
        break;
    }

    return ret;
}

int nd698_rcsd_decode(nd698_axdr_cursor_t *cur, uint32_t oad,
                      uint32_t *rcsd_list)
{
    uint8_t i;
    uint8_t schem_no = 0xFF;

    /* RCSD count. */
    rcsd_list[0] = read_u8(cur);

    if (rcsd_list[0] > ND698_REQ_RCSD_MAX) {
        return -DAR_RW_REJECT;
    }

    if (rcsd_list[0] == 0) {
        if (0x50020200 == oad) {
            return -DAR_RW_REJECT;
        }
        /* The legacy all-select hook is target policy, not wire decode; the
         * caller expands rcsd_list[0] == 0 into its capture set. */
        return 1;
    }

    for (i = 0; i < rcsd_list[0]; i++) {
        uint32_t rcsd_oad;

        (void)read_u8(cur); /* CSD is not interpreted here. */
        rcsd_oad = read_u32_msb(cur);
        rcsd_list[1 + i] = rcsd_oad;

        if ((oad & 0xFFFF0000) == 0x50020000) {
            if ((schem_no == 0xFF)
                && (0x20210200 != rcsd_list[1 + i])
                && (0x20230200 != rcsd_list[1 + i])) {
                schem_no = ND698_OAD_SCHEM(rcsd_list[1 + i]);
            }

            if ((schem_no == 0xFF)
                && ((uint32_t)(i + 1) == rcsd_list[0])) {
                schem_no = ND698_OAD_SCHEM(rcsd_list[1 + i]);
            }

            if ((schem_no != 0xFF)
                && (schem_no != ND698_OAD_SCHEM(rcsd_list[1 + i]))
                && (0x20210200 != rcsd_list[1 + i])
                && (0x20230200 != rcsd_list[1 + i])) {
                schem_no = 0x55;
            }
        }
    }

    if (schem_no == 0x55) {
        return -DAR_RW_REJECT;
    }

    return 1;
}

uint8_t nd698_axdr_put_oid(uint8_t *buf, uint16_t oi)
{
    uint8_t *p = buf;

    *p++ = ND698_TYPE_OCTET_STRING;
    *p++ = 2;
    *p++ = (uint8_t)(oi >> 8);
    *p++ = (uint8_t)oi;
    return (uint8_t)(p - buf);
}
