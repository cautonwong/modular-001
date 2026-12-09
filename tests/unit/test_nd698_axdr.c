#include "unity.h"

#include <string.h>
#include <time.h>

#include "components/protocol/dl698/nd698_axdr.h"
#include "components/protocol/dl698/nd698_types.h"

#define TM_CAPTURES 4

static struct tm g_tm[TM_CAPTURES];
static unsigned g_tm_count;
static uint32_t g_marks[TM_CAPTURES];

void setUp(void)
{
    memset(g_tm, 0, sizeof(g_tm));
    memset(g_marks, 0, sizeof(g_marks));
    g_tm_count = 0;
}

void tearDown(void)
{
}

/* The wire parser only chooses the struct tm fields; rtc_mktime is an
 * existing platform utility. Capture its input and return queued marks. */
uint32_t rtc_mktime(struct tm *t)
{
    uint32_t mark = 0;

    if (g_tm_count < TM_CAPTURES) {
        g_tm[g_tm_count] = *t;
        mark = g_marks[g_tm_count];
    }
    g_tm_count++;
    return mark;
}

uint16_t buf_to_uint16_msb(uint8_t *buf)
{
    return (uint16_t)(((uint16_t)buf[0] << 8) + buf[1]);
}

uint32_t buf_to_uint32_msb(uint8_t *buf)
{
    return ((uint32_t)buf[0] << 24) | ((uint32_t)buf[1] << 16)
           | ((uint32_t)buf[2] << 8) | (uint32_t)buf[3];
}

void mem_swap_cpy(void *dest, void *src, unsigned short length)
{
    unsigned char *dst = (unsigned char *)dest;
    unsigned char *srcb = (unsigned char *)src;
    unsigned short i;

    for (i = 0; i < length; i++) {
        dst[i] = srcb[length - 1 - i];
    }
}

static uint16_t put_datetime(uint8_t *p, uint16_t year, uint8_t month,
                             uint8_t day, uint8_t hour, uint8_t minute,
                             uint8_t second)
{
    p[0] = ND698_TYPE_DATE_TIME_S;
    p[1] = (uint8_t)(year >> 8);
    p[2] = (uint8_t)year;
    p[3] = month;
    p[4] = day;
    p[5] = hour;
    p[6] = minute;
    p[7] = second;
    return 8;
}

/* Selector 1 event time: selector, RSD OAD 0x201E0200, date_time_s.
 * read_datetime_mark consumes the tag and 7 bytes (YYYY MM DD hh mm ss);
 * the value is 8 bytes, so the cursor lands on 13. */
static void test_selector_1_event_time_mark(void)
{
    uint8_t apdu[] = {
        0x01,
        0x20, 0x1e, 0x02, 0x00,
        0x1c, 0x07, 0xe8, 0x05, 0x04, 0x03, 0x02, 0x01
    };
    nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
    nd698_rsd_info_t rsd;

    g_marks[0] = 0x10203040u;

    TEST_ASSERT_EQUAL_INT(1, nd698_rsd_decode(&cur, 0x301e0200u, &rsd));
    TEST_ASSERT_EQUAL_UINT16((uint16_t)sizeof(apdu), cur.offset);
    TEST_ASSERT_EQUAL_UINT8(1, rsd.select);
    TEST_ASSERT_EQUAL_UINT8(2, rsd.mode);
    TEST_ASSERT_EQUAL_UINT8(0, rsd.last_no);
    TEST_ASSERT_EQUAL_UINT32(0x10203040u, rsd.start_mark);
    TEST_ASSERT_EQUAL_UINT32(0x10203040u, rsd.end_mark);
    TEST_ASSERT_EQUAL_UINT32(0, rsd.interval);
    TEST_ASSERT_EQUAL_UINT32(0, rsd.interval_special);

    /* 2024-05-04 03:02:01 parsed as tm fields, month zero-based. */
    TEST_ASSERT_EQUAL_INT(124, g_tm[0].tm_year);
    TEST_ASSERT_EQUAL_INT(4, g_tm[0].tm_mon);
    TEST_ASSERT_EQUAL_INT(4, g_tm[0].tm_mday);
    TEST_ASSERT_EQUAL_INT(3, g_tm[0].tm_hour);
    TEST_ASSERT_EQUAL_INT(2, g_tm[0].tm_min);
    TEST_ASSERT_EQUAL_INT(1, g_tm[0].tm_sec);
}

/* Selector 1 event record number: 0x20220200 then tagged double_long.
 * Tag (1) + 4-byte value (4) after the selector and RSD OAD = 10 bytes. */
static void test_selector_1_event_record_number(void)
{
    uint8_t apdu[] = {
        0x01,
        0x20, 0x22, 0x02, 0x00,
        0x06, 0x00, 0x00, 0x00, 0x2a
    };
    nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
    nd698_rsd_info_t rsd;

    TEST_ASSERT_EQUAL_INT(1, nd698_rsd_decode(&cur, 0x301e0200u, &rsd));
    TEST_ASSERT_EQUAL_UINT16((uint16_t)sizeof(apdu), cur.offset);
    TEST_ASSERT_EQUAL_UINT8(1, rsd.select);
    TEST_ASSERT_EQUAL_UINT8(1, rsd.mode);
    TEST_ASSERT_EQUAL_UINT32(42, rsd.start_mark);
    TEST_ASSERT_EQUAL_UINT32(42, rsd.end_mark);
}

static uint16_t build_freeze_time(uint8_t *apdu, uint8_t unit, uint16_t value)
{
    uint16_t n = 0;

    apdu[n++] = 0x02;
    apdu[n++] = 0x20;
    apdu[n++] = 0x21;
    apdu[n++] = 0x02;
    apdu[n++] = 0x00;
    n = (uint16_t)(n + put_datetime(apdu + n, 2024, 1, 1, 0, 0, 0));
    n = (uint16_t)(n + put_datetime(apdu + n, 2024, 1, 2, 0, 0, 0));
    apdu[n++] = ND698_TYPE_TI;
    apdu[n++] = unit;
    apdu[n++] = (uint8_t)(value >> 8);
    apdu[n++] = (uint8_t)value;
    return n;
}

/* Selector 2 freeze time: two date_time_s marks, then TI. Normalize closes
 * the end mark (end > 0 -> end - 1). The interval constants come from
 * nd_dl698_ti_to_second: 60, 3600, 86400, 30 days and 365 days. */
static void test_selector_2_freeze_time_ti_units(void)
{
    static const struct {
        uint32_t oad;
        uint8_t unit;
        uint16_t value;
        uint32_t interval;
        uint32_t interval_special;
    } cases[] = {
        { 0x50010200u, 0, 5, 5, 0 },
        { 0x50020200u, 1, 3, 180, 0 },
        { 0x50030200u, 2, 4, 14400, 0 },
        { 0x50040200u, 3, 2, 172800, 0 },
        { 0x50060200u, 4, 2, 5184000, 2 },
        { 0x50070200u, 5, 1, 31536000, 0 }
    };
    uint8_t apdu[32];
    uint16_t n;

    for (unsigned i = 0; i < (unsigned)(sizeof(cases) / sizeof(cases[0]));
         i++) {
        nd698_axdr_cursor_t cur = { apdu, 0, 0 };
        nd698_rsd_info_t rsd;

        memset(apdu, 0, sizeof(apdu));
        n = build_freeze_time(apdu, cases[i].unit, cases[i].value);
        cur.len = n;
        g_tm_count = 0;
        g_marks[0] = 0x01020304u;
        g_marks[1] = 0x05060708u;

        TEST_ASSERT_EQUAL_INT(1, nd698_rsd_decode(&cur, cases[i].oad, &rsd));
        TEST_ASSERT_EQUAL_UINT16(n, cur.offset);
        TEST_ASSERT_EQUAL_UINT8(2, rsd.select);
        TEST_ASSERT_EQUAL_UINT8(2, rsd.mode);
        TEST_ASSERT_EQUAL_UINT32(0x01020304u, rsd.start_mark);
        TEST_ASSERT_EQUAL_UINT32(0x05060707u, rsd.end_mark);
        TEST_ASSERT_EQUAL_UINT32(cases[i].interval, rsd.interval);
        TEST_ASSERT_EQUAL_UINT32(cases[i].interval_special,
                                 rsd.interval_special);

        TEST_ASSERT_EQUAL_INT(124, g_tm[0].tm_year);
        TEST_ASSERT_EQUAL_INT(0, g_tm[0].tm_mon);
        TEST_ASSERT_EQUAL_INT(1, g_tm[0].tm_mday);
        TEST_ASSERT_EQUAL_INT(2, g_tm[1].tm_mday);
    }
}

/* Selector 2 event end time: same layout, null interval byte, mode 3. */
static void test_selector_2_event_end_time_null_interval(void)
{
    uint8_t apdu[32] = { 0 };
    uint16_t n = 0;
    nd698_axdr_cursor_t cur;
    nd698_rsd_info_t rsd;

    apdu[n++] = 0x02;
    apdu[n++] = 0x20;
    apdu[n++] = 0x20;
    apdu[n++] = 0x02;
    apdu[n++] = 0x00;
    n = (uint16_t)(n + put_datetime(apdu + n, 2024, 1, 1, 0, 0, 0));
    n = (uint16_t)(n + put_datetime(apdu + n, 2024, 1, 2, 0, 0, 0));
    apdu[n++] = ND698_TYPE_NULL;

    cur.data = apdu;
    cur.len = n;
    cur.offset = 0;
    g_marks[0] = 0x01020304u;
    g_marks[1] = 0x05060708u;

    TEST_ASSERT_EQUAL_INT(1, nd698_rsd_decode(&cur, 0x301e0200u, &rsd));
    TEST_ASSERT_EQUAL_UINT16(n, cur.offset);
    TEST_ASSERT_EQUAL_UINT8(3, rsd.mode);
    TEST_ASSERT_EQUAL_UINT32(0x01020304u, rsd.start_mark);
    TEST_ASSERT_EQUAL_UINT32(0x05060707u, rsd.end_mark);
    TEST_ASSERT_EQUAL_UINT32(0, rsd.interval);
}

/* Selector 9 last-N: selector plus count; open-ended range, mode 0. */
static void test_selector_9_last_n(void)
{
    uint8_t apdu[] = { 0x09, 0x05 };
    nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
    nd698_rsd_info_t rsd;

    TEST_ASSERT_EQUAL_INT(1, nd698_rsd_decode(&cur, 0x50040200u, &rsd));
    TEST_ASSERT_EQUAL_UINT16(2, cur.offset);
    TEST_ASSERT_EQUAL_UINT8(9, rsd.select);
    TEST_ASSERT_EQUAL_UINT8(0, rsd.mode);
    TEST_ASSERT_EQUAL_UINT8(5, rsd.last_no);
    TEST_ASSERT_EQUAL_UINT32(0, rsd.start_mark);
    TEST_ASSERT_EQUAL_UINT32(0xffffffffu, rsd.end_mark);
}

/* Selector 0 is the empty selection and keeps the legacy reject DAR. */
static void test_selector_zero_and_unknown_reject(void)
{
    uint8_t apdu0[] = { 0x00, 0xaa };
    uint8_t apdu3[] = { 0x03 };
    nd698_axdr_cursor_t cur = { apdu0, (uint16_t)sizeof(apdu0), 0 };
    nd698_rsd_info_t rsd;

    TEST_ASSERT_EQUAL_INT(-DAR_RW_REJECT,
                          nd698_rsd_decode(&cur, 0x301e0200u, &rsd));
    TEST_ASSERT_EQUAL_UINT16(1, cur.offset);
    TEST_ASSERT_EQUAL_UINT8(0, rsd.select);
    TEST_ASSERT_EQUAL_UINT8(0, rsd.mode);

    cur.data = apdu3;
    cur.len = (uint16_t)sizeof(apdu3);
    cur.offset = 0;
    TEST_ASSERT_EQUAL_INT(-DAR_RW_REJECT,
                          nd698_rsd_decode(&cur, 0x301e0200u, &rsd));
    TEST_ASSERT_EQUAL_UINT16(1, cur.offset);
}

/* Selector 1 freeze time extends only periodic freeze OIs. 0x5004 (day) is
 * periodic, 0x5005 is non-periodic and 0x5006 (month) is excluded; the
 * legacy code ignores frz_selector_1_add_period's negative return. */
static void test_selector_1_freeze_period_judgement(void)
{
    uint8_t apdu[] = {
        0x01,
        0x20, 0x21, 0x02, 0x00,
        0x1c, 0x07, 0xe8, 0x05, 0x04, 0x03, 0x02, 0x01
    };
    static const struct {
        uint32_t oad;
        uint32_t end_mark;
    } cases[] = {
        { 0x50040200u, 0xffffffffu },
        { 0x50050200u, 0x10203040u },
        { 0x50060200u, 0x10203040u }
    };

    for (unsigned i = 0; i < (unsigned)(sizeof(cases) / sizeof(cases[0]));
         i++) {
        nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
        nd698_rsd_info_t rsd;

        g_tm_count = 0;
        g_marks[0] = 0x10203040u;

        TEST_ASSERT_EQUAL_INT(1, nd698_rsd_decode(&cur, cases[i].oad, &rsd));
        TEST_ASSERT_EQUAL_UINT16((uint16_t)sizeof(apdu), cur.offset);
        TEST_ASSERT_EQUAL_UINT8(2, rsd.mode);
        TEST_ASSERT_EQUAL_UINT32(0x10203040u, rsd.start_mark);
        TEST_ASSERT_EQUAL_UINT32(cases[i].end_mark, rsd.end_mark);
    }
}

/* RCSD: count then per entry one CSD byte and a 4-byte OAD. */
static void test_rcsd_two_oads(void)
{
    uint8_t apdu[] = {
        0x02,
        0x00, 0x20, 0x21, 0x02, 0x00,
        0x00, 0x20, 0x23, 0x02, 0x00
    };
    nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
    uint32_t rcsd[ND698_REQ_RCSD_MAX + 1];

    TEST_ASSERT_EQUAL_INT(1, nd698_rcsd_decode(&cur, 0x301e0200u, rcsd));
    TEST_ASSERT_EQUAL_UINT16((uint16_t)sizeof(apdu), cur.offset);
    TEST_ASSERT_EQUAL_UINT32(2, rcsd[0]);
    TEST_ASSERT_EQUAL_UINT32(0x20210200u, rcsd[1]);
    TEST_ASSERT_EQUAL_UINT32(0x20230200u, rcsd[2]);
}

/* More than ND698_REQ_RCSD_MAX (30) requested captures is a reject. */
static void test_rcsd_rejects_over_max(void)
{
    uint8_t apdu[] = { 31 };
    nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
    uint32_t rcsd[ND698_REQ_RCSD_MAX + 1];

    TEST_ASSERT_EQUAL_INT(-DAR_RW_REJECT,
                          nd698_rcsd_decode(&cur, 0x301e0200u, rcsd));
    TEST_ASSERT_EQUAL_UINT16(1, cur.offset);
}

/* An empty RCSD on 0x50020200 is the legacy all-select rejection. */
static void test_rcsd_empty_on_all_select_oad_rejects(void)
{
    uint8_t apdu[] = { 0 };
    nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
    uint32_t rcsd[ND698_REQ_RCSD_MAX + 1];

    TEST_ASSERT_EQUAL_INT(-DAR_RW_REJECT,
                          nd698_rcsd_decode(&cur, 0x50020200u, rcsd));
    TEST_ASSERT_EQUAL_UINT16(1, cur.offset);
}

/* record_default_capture_list: a zero RCSD count on a non-0x50020200 OAD is
 * not an error. The decoder returns count 0 and the target record
 * implementation expands its own default capture list, so the package bytes
 * match the legacy get_capture_list expansion. */
static void test_rcsd_zero_count_is_deferred_to_target(void)
{
    uint8_t apdu[] = { 0 };
    nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
    uint32_t rcsd[ND698_REQ_RCSD_MAX + 1];

    TEST_ASSERT_EQUAL_INT(1, nd698_rcsd_decode(&cur, 0x40000200u, rcsd));
    TEST_ASSERT_EQUAL_UINT32(0, rcsd[0]);
    TEST_ASSERT_EQUAL_UINT16(1, cur.offset);
}

/* Freeze OI 0x5002 OADs must share one scheme: (oad >> 13) & 7.
 * 0x50042000 is scheme 1 and 0x50044000 is scheme 2, so the list is
 * rejected. */
static void test_rcsd_rejects_mixed_scheme(void)
{
    uint8_t apdu[] = {
        0x02,
        0x00, 0x50, 0x04, 0x20, 0x00,
        0x00, 0x50, 0x04, 0x40, 0x00
    };
    nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
    uint32_t rcsd[ND698_REQ_RCSD_MAX + 1];

    TEST_ASSERT_EQUAL_INT(-DAR_RW_REJECT,
                          nd698_rcsd_decode(&cur, 0x50020200u, rcsd));
}

/* record_len_get parses the tagless wire pair by prepending each component
 * tag for axdr_get_len. RSD selector 1 event time is selector + 4-byte RSD
 * OAD + 8-byte date_time_s = 13; RCSD is count + 2 * (CSD + OAD) = 11. */
static void test_record_len_get_rsd_rcsd_pair(void)
{
    uint8_t apdu[] = {
        0x01,
        0x20, 0x1e, 0x02, 0x00,
        0x1c, 0x07, 0xe8, 0x05, 0x04, 0x03, 0x02, 0x01,
        0x02,
        0x00, 0x20, 0x21, 0x02, 0x00,
        0x00, 0x20, 0x23, 0x02, 0x00
    };
    uint16_t rsd_len = 0;
    uint16_t rcsd_len = 0;

    TEST_ASSERT_EQUAL_UINT16(24,
                             nd698_axdr_record_len_get(apdu,
                                                       (uint16_t)sizeof(apdu),
                                                       &rsd_len, &rcsd_len));
    TEST_ASSERT_EQUAL_UINT16(13, rsd_len);
    TEST_ASSERT_EQUAL_UINT16(11, rcsd_len);
}

/* Octet string: 0x81 length form is 2 bytes, then the payload. */
static void test_get_octet_string(void)
{
    uint8_t apdu[] = { 0x81, 0x03, 0xaa, 0xbb, 0xcc };
    nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
    uint16_t offset = 0;
    uint16_t len_len = 0;

    TEST_ASSERT_EQUAL_UINT16(3,
                             nd698_axdr_get_octet_string(&cur, &offset,
                                                         &len_len));
    TEST_ASSERT_EQUAL_UINT16(2, len_len);
    TEST_ASSERT_EQUAL_UINT16(2, offset);
    TEST_ASSERT_EQUAL_UINT16(5, cur.offset);
}

/* date_time_s validity: day/month/year-2000 go to Date_Format_Check, hour,
 * minute and second go to Time_Format_Check. */
static void test_datetime_valid(void)
{
    uint8_t valid[] = { 0x07, 0xe8, 0x05, 0x04, 0x03, 0x02, 0x01 };
    uint8_t bad_month[] = { 0x07, 0xe8, 0x0d, 0x04, 0x03, 0x02, 0x01 };
    uint8_t bad_hour[] = { 0x07, 0xe8, 0x05, 0x04, 0x18, 0x02, 0x01 };

    TEST_ASSERT_EQUAL_UINT8(1, nd698_check_datetime_valid(valid));
    TEST_ASSERT_EQUAL_UINT8(0, nd698_check_datetime_valid(bad_month));
    TEST_ASSERT_EQUAL_UINT8(0, nd698_check_datetime_valid(bad_hour));
}

/* A non-TI third value is not an interval, even when the total payload is
 * long enough to read four bytes; the decoder must not advance misaligned
 * into the RCSD field. */
static void test_selector_2_non_ti_interval_rejects(void)
{
    uint8_t apdu[32] = { 0 };
    uint16_t n = 0;
    nd698_axdr_cursor_t cur;
    nd698_rsd_info_t rsd;

    apdu[n++] = 0x02;
    apdu[n++] = 0x20;
    apdu[n++] = 0x20;
    apdu[n++] = 0x02;
    apdu[n++] = 0x00;
    n = (uint16_t)(n + put_datetime(apdu + n, 2024, 1, 1, 0, 0, 0));
    n = (uint16_t)(n + put_datetime(apdu + n, 2024, 1, 2, 0, 0, 0));
    apdu[n++] = 0x03; /* BOOL, not TI */
    apdu[n++] = 0x01;
    apdu[n++] = 0x00; /* RCSD count, so the payload is four bytes longer */

    cur.data = apdu;
    cur.len = n;
    cur.offset = 0;
    TEST_ASSERT_EQUAL_INT(0, nd698_rsd_decode(&cur, 0x301e0200u, &rsd));
    /* The cursor lands on the RSD payload end; the RCSD count follows. */
    TEST_ASSERT_EQUAL_UINT16((uint16_t)(n - 1u), cur.offset);
}

/* A truncated RCSD entry fails closed instead of reading past the span. */
static void test_rcsd_truncated_entry_rejects(void)
{
    uint8_t apdu[] = { 0x01, 0x00, 0x20, 0x21 };
    nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
    uint32_t rcsd[ND698_REQ_RCSD_MAX + 1];

    TEST_ASSERT_EQUAL_INT(-DAR_RW_REJECT,
                          nd698_rcsd_decode(&cur, 0x301e0200u, rcsd));
}

/* ROAD entries carry a sub-OAD list after the column OAD; the walker skips
 * it whole so the next entry stays aligned. */
static void test_rcsd_road_skips_sub_oads(void)
{
    uint8_t apdu[] = {
        0x01,
        0x01, 0x50, 0x02, 0x02, 0x00, /* CSD 1 (ROAD), OAD 0x50020200 */
        0x01,                         /* one sub-OAD */
        0x00, 0x10, 0x02, 0x00
    };
    nd698_axdr_cursor_t cur = { apdu, (uint16_t)sizeof(apdu), 0 };
    uint32_t rcsd[ND698_REQ_RCSD_MAX + 1];

    TEST_ASSERT_EQUAL_INT(1, nd698_rcsd_decode(&cur, 0x301e0200u, rcsd));
    TEST_ASSERT_EQUAL_UINT16((uint16_t)sizeof(apdu), cur.offset);
    TEST_ASSERT_EQUAL_UINT32(1, rcsd[0]);
    TEST_ASSERT_EQUAL_UINT32(0x50020200u, rcsd[1]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_selector_1_event_time_mark);
    RUN_TEST(test_selector_1_event_record_number);
    RUN_TEST(test_selector_2_freeze_time_ti_units);
    RUN_TEST(test_selector_2_event_end_time_null_interval);
    RUN_TEST(test_selector_2_non_ti_interval_rejects);
    RUN_TEST(test_selector_9_last_n);
    RUN_TEST(test_selector_zero_and_unknown_reject);
    RUN_TEST(test_selector_1_freeze_period_judgement);
    RUN_TEST(test_rcsd_two_oads);
    RUN_TEST(test_rcsd_rejects_over_max);
    RUN_TEST(test_rcsd_empty_on_all_select_oad_rejects);
    RUN_TEST(test_rcsd_zero_count_is_deferred_to_target);
    RUN_TEST(test_rcsd_rejects_mixed_scheme);
    RUN_TEST(test_rcsd_truncated_entry_rejects);
    RUN_TEST(test_rcsd_road_skips_sub_oads);
    RUN_TEST(test_record_len_get_rsd_rcsd_pair);
    RUN_TEST(test_get_octet_string);
    RUN_TEST(test_datetime_valid);
    return UNITY_END();
}
