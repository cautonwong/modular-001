#include "unity.h"

#include <string.h>
#include <time.h>

#include "components/protocol/dl698/nd698_request.h"

/* nd698_axdr links rtc_mktime for TI conversion; the request parser only
 * touches the calendar helpers. */
uint32_t rtc_mktime(struct tm *t)
{
    (void)t;
    return 0;
}

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_get_normal_parses_oad_and_empty_tag(void)
{
    const uint8_t apdu[] = { ND698_SVC_GET_REQUEST, 1, 0x42, 0x00, 0x00,
                             0x01, 0x00, 0x00 };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(0, nd698_request_parse(
                                 (nd_span_t){ apdu, sizeof(apdu) }, 1, 1000,
                                 &req));
    TEST_ASSERT_EQUAL_UINT8(1, req.choice);
    TEST_ASSERT_EQUAL_UINT8(0x42, req.piid);
    TEST_ASSERT_EQUAL_UINT16(1, req.oad_count);
    TEST_ASSERT_EQUAL_UINT16(4, req.oads.len);
    TEST_ASSERT_EQUAL_UINT8(0x00, req.oads.ptr[0]);
    TEST_ASSERT_EQUAL_UINT16(1, req.time_tag.len);
    TEST_ASSERT_EQUAL_UINT8(0, req.header.time_tag_valid);
}

static void test_get_list_counts_oads(void)
{
    const uint8_t apdu[] = { ND698_SVC_GET_REQUEST, 2, 0x43, 2,
                             0x00, 0x00, 0x01, 0x00,
                             0x40, 0x00, 0x02, 0x00, 0x00 };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(0, nd698_request_parse(
                                 (nd_span_t){ apdu, sizeof(apdu) }, 1, 1000,
                                 &req));
    TEST_ASSERT_EQUAL_UINT16(2, req.oad_count);
    TEST_ASSERT_EQUAL_UINT16(9, req.oads.len);
    TEST_ASSERT_EQUAL_UINT8(2, req.oads.ptr[0]);
}

static void test_get_record_parses_rsd_rcsd(void)
{
    const uint8_t apdu[] = {
        ND698_SVC_GET_REQUEST, 3, 0x44,
        0x00, 0x00, 0x01, 0x00,
        0x01, 0x20, 0x1e, 0x02, 0x00,
        0x1c, 0x07, 0xe8, 0x05, 0x04, 0x03, 0x02, 0x01,
        0x02,
        0x00, 0x20, 0x21, 0x02, 0x00,
        0x00, 0x20, 0x23, 0x02, 0x00,
        0x00
    };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(0, nd698_request_parse(
                                 (nd_span_t){ apdu, sizeof(apdu) }, 1, 1000,
                                 &req));
    TEST_ASSERT_EQUAL_UINT16(1, req.oad_count);
    TEST_ASSERT_EQUAL_UINT16(28, req.oads.len);
}

static void test_set_normal_parses_value_length(void)
{
    const uint8_t apdu[] = { ND698_SVC_SET_REQUEST, 1, 0x45,
                             0x00, 0x00, 0x01, 0x00,
                             0x11, 0x05, 0x00 };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_SET_REQUEST;
    TEST_ASSERT_EQUAL_INT(0, nd698_request_parse(
                                 (nd_span_t){ apdu, sizeof(apdu) }, 1, 1000,
                                 &req));
    TEST_ASSERT_EQUAL_UINT16(1, req.oad_count);
    TEST_ASSERT_EQUAL_UINT16(6, req.oads.len);
}

static void test_release_parses_tag(void)
{
    const uint8_t apdu[] = { ND698_SVC_RELEASE_REQUEST, 0x46, 0x00 };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_RELEASE_REQUEST;
    TEST_ASSERT_EQUAL_INT(0, nd698_request_parse(
                                 (nd_span_t){ apdu, sizeof(apdu) }, 1, 1000,
                                 &req));
    TEST_ASSERT_EQUAL_UINT8(0x46, req.piid);
    TEST_ASSERT_EQUAL_UINT16(1, req.time_tag.len);
    TEST_ASSERT_EQUAL_UINT8(0, req.header.time_tag_valid);
}

static void test_release_rejects_length_mismatch(void)
{
    const uint8_t apdu[] = { ND698_SVC_RELEASE_REQUEST, 0x46, 0x00, 0x00 };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_RELEASE_REQUEST;
    TEST_ASSERT_EQUAL_INT(-1, nd698_request_parse(
                                  (nd_span_t){ apdu, sizeof(apdu) }, 1, 1000,
                                  &req));
}

/* The legacy contract, pinned by ACC-LC-004, keeps a concrete future tag
 * valid: the tag is the intended execution time, not a lower bound. */
static void test_concrete_future_time_tag_stays_valid(void)
{
    const uint8_t apdu[] = { ND698_SVC_GET_REQUEST, 1, 0x42, 0x00, 0x00,
                             0x01, 0x00, 0x01, 0x07, 0xd0, 0x01, 0x02,
                             0x00, 0x01, 0x00, 0x00, 0x00, 0x0a };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(0, nd698_request_parse(
                                 (nd_span_t){ apdu, sizeof(apdu) }, 1, 1000,
                                 &req));
    TEST_ASSERT_EQUAL_UINT16(11, req.time_tag.len);
    TEST_ASSERT_EQUAL_UINT8(1, req.header.time_tag_valid);
}

/* A wildcard date has no position on the clock; its underflowed conversion
 * must not pass as a far-future tag. */
static void test_wildcard_time_tag_is_invalid(void)
{
    const uint8_t apdu[] = { ND698_SVC_GET_REQUEST, 1, 0x42, 0x00, 0x00,
                             0x01, 0x00, 0x01, 0xff, 0xff, 0xff, 0xff,
                             0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(0, nd698_request_parse(
                                 (nd_span_t){ apdu, sizeof(apdu) }, 1,
                                 0xfffeae80u, &req));
    TEST_ASSERT_EQUAL_UINT8(2, req.header.time_tag_valid);
}

static void test_past_time_tag_is_invalid(void)
{
    const uint8_t apdu[] = { ND698_SVC_GET_REQUEST, 1, 0x42, 0x00, 0x00,
                             0x01, 0x00, 0x01, 0x07, 0xd0, 0x01, 0x02,
                             0x00, 0x01, 0x00, 0x00, 0x00, 0x0a };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(0, nd698_request_parse(
                                 (nd_span_t){ apdu, sizeof(apdu) }, 1,
                                 0xffffffffu, &req));
    TEST_ASSERT_EQUAL_UINT8(2, req.header.time_tag_valid);
}

static void test_get_list_rejects_truncated_count_form(void)
{
    const uint8_t form_81[] = { ND698_SVC_GET_REQUEST, 2, 0x43, 0x81 };
    const uint8_t form_82[] = { ND698_SVC_GET_REQUEST, 2, 0x43, 0x82, 0x01 };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(-1, nd698_request_parse(
                                  (nd_span_t){ form_81, sizeof(form_81) }, 1,
                                  1000, &req));
    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(-1, nd698_request_parse(
                                  (nd_span_t){ form_82, sizeof(form_82) }, 1,
                                  1000, &req));
}

static void test_get_record_rejects_short_body(void)
{
    const uint8_t apdu[] = { ND698_SVC_GET_REQUEST, 3, 0x44,
                             0x00, 0x00, 0x01, 0x00, 0x01, 0x00 };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(-1, nd698_request_parse(
                                  (nd_span_t){ apdu, sizeof(apdu) }, 1, 1000,
                                  &req));
}

static void test_get_list_rejects_out_of_range_count(void)
{
    /* Count 256 encodes as 0x82 0x01 0x00; the legacy cast to uint8_t made
     * it zero and accepted a list with no items. */
    const uint8_t count_256[] = { ND698_SVC_GET_REQUEST, 0x02, 0x01,
                                  0x82, 0x01, 0x00, 0x00 };
    const uint8_t count_0[] = { ND698_SVC_GET_REQUEST, 0x02, 0x01,
                                0x00, 0x00 };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(-1, nd698_request_parse(
                                  (nd_span_t){ count_256, sizeof(count_256) },
                                  1, 1000, &req));
    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(-1, nd698_request_parse(
                                  (nd_span_t){ count_0, sizeof(count_0) },
                                  1, 1000, &req));
}

/* 128 list items would need an A-XDR long-form response count; the request
 * is refused instead of emitting a 0x80 count byte. */
static void test_get_list_rejects_128_items(void)
{
    const uint8_t count_128[] = { ND698_SVC_GET_REQUEST, 0x02, 0x01,
                                  0x81, 0x80 };
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    TEST_ASSERT_EQUAL_INT(-1, nd698_request_parse(
                                  (nd_span_t){ count_128, sizeof(count_128) },
                                  1, 1000, &req));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_get_normal_parses_oad_and_empty_tag);
    RUN_TEST(test_get_list_counts_oads);
    RUN_TEST(test_get_record_parses_rsd_rcsd);
    RUN_TEST(test_set_normal_parses_value_length);
    RUN_TEST(test_release_parses_tag);
    RUN_TEST(test_release_rejects_length_mismatch);
    RUN_TEST(test_concrete_future_time_tag_stays_valid);
    RUN_TEST(test_wildcard_time_tag_is_invalid);
    RUN_TEST(test_past_time_tag_is_invalid);
    RUN_TEST(test_get_record_rejects_short_body);
    RUN_TEST(test_get_list_rejects_truncated_count_form);
    RUN_TEST(test_get_list_rejects_out_of_range_count);
    RUN_TEST(test_get_list_rejects_128_items);
    return UNITY_END();
}
