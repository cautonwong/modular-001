#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/nd698_record.h"
#include "components/protocol/dl698/nd_dl698_record_port.h"
#include "components/protocol/dl698/nd_dl698_security_port.h"

typedef struct {
    nd_dl698_record_req_t last;
    uint32_t last_rcsd[ND698_REQ_RCSD_MAX + 1];
    uint8_t last_rcsd_n;
    uint16_t calls;
    uint16_t fail_call;
    int dar;
    const uint8_t *package;
    uint16_t package_len;
    uint8_t ignore_capacity;
    uint8_t capture_n;
    uint32_t captures[4];
} fake_record_t;

static int fake_record_read(void *ctx, const nd_dl698_record_req_t *req,
                            nd_dl698_record_rsp_t *rsp)
{
    fake_record_t *fake = ctx;
    uint8_t i;

    fake->last = *req;
    fake->last_rcsd_n = req->rcsd_n;
    for (i = 0; i < req->rcsd_n; i++) {
        fake->last_rcsd[i] = req->rcsd[i];
    }
    fake->calls++;

    if ((fake->fail_call != 0) && (fake->calls == fake->fail_call)) {
        rsp->dar = (int16_t)fake->dar;
        return -1;
    }
    if ((fake->ignore_capacity == 0)
        && (fake->package_len > req->capacity)) {
        rsp->dar = ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
        return -1;
    }
    if ((fake->package_len > 0) && (req->out != NULL)) {
        memcpy(req->out, fake->package, fake->package_len);
    }
    rsp->length = fake->package_len;
    return 0;
}

static int fake_record_captures(void *ctx, uint32_t oad, uint32_t *list,
                                uint16_t capacity)
{
    fake_record_t *fake = ctx;
    uint8_t i;

    (void)oad;
    if (fake->capture_n > capacity) {
        return -1;
    }
    for (i = 0; i < fake->capture_n; i++) {
        list[i] = fake->captures[i];
    }
    return (int)fake->capture_n;
}

static const nd_dl698_record_port_t fake_record_port = {
    .read = fake_record_read,
    .captures = fake_record_captures,
};

static uint32_t g_deny_oad;

static int fake_mode_check(void *ctx, const nd_dl698_security_access_t *access)
{
    (void)ctx;
    if ((g_deny_oad != 0u) && (access->oad == g_deny_oad)) {
        return ND_DL698_SEC_DENY_AUTH;
    }
    return ND_DL698_SEC_ALLOW;
}

static const nd_dl698_security_port_t fake_security_port = {
    .mode_check = fake_mode_check,
    .request_check = NULL,
};

static nd698_request_t make_request(uint8_t choice, const uint8_t *body,
                                    uint16_t body_len)
{
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    req.choice = choice;
    req.piid = 0x11;
    req.header.ca = 0x10;
    req.header.sa = 0x10;
    req.channel = ND698_CHL_RS485_1;
    req.oads.ptr = body;
    req.oads.len = body_len;
    req.security_choice = 0xff;
    req.verification_choice = 0xff;
    return req;
}

static nd698_engine_bind_t make_bind(fake_record_t *record,
                                     nd_mut_span_t scratch)
{
    nd698_engine_bind_t bind;

    memset(&bind, 0, sizeof(bind));
    bind.record_port = &fake_record_port;
    bind.record_ctx = record;
    bind.security_port = &fake_security_port;
    bind.scratch = scratch;
    bind.channel = ND698_CHL_RS485_1;
    return bind;
}

void setUp(void)
{
    g_deny_oad = 0;
}

void tearDown(void) {}

/* GET-Request-Record: OAD, RSD selector 9, RCSD count 0. The protocol asks
 * the record port for the default captures while decoding, echoes the
 * expanded count and CSD/OAD pairs, then appends the flag and package. */
static void test_record_zero_count_echoes_expanded_captures(void)
{
    static const uint8_t body[] = {
        0x50, 0x00, 0x02, 0x00,
        0x09, 0x01,
        0x00
    };
    static const uint8_t package[] = { 0x01, 0xaa };
    static const uint8_t expected[] = {
        0x50, 0x00, 0x02, 0x00,
        0x02, 0x00, 0x20, 0x23, 0x02, 0x00,
        0x00, 0x20, 0x21, 0x02, 0x00,
        0x01,
        0x01, 0xaa
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_record_t record;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&record, 0, sizeof(record));
    record.package = package;
    record.package_len = sizeof(package);
    record.capture_n = 2;
    record.captures[0] = 0x20230200u;
    record.captures[1] = 0x20210200u;
    bind = make_bind(&record, scratch);

    result = nd698_record_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_INT(DAR_SUCCESS, result.dar);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(1, record.calls);
    TEST_ASSERT_EQUAL_UINT8(2, record.last.rcsd_n);
    TEST_ASSERT_EQUAL_HEX32(0x20230200u, record.last_rcsd[0]);
    TEST_ASSERT_EQUAL_HEX32(0x20210200u, record.last_rcsd[1]);
    TEST_ASSERT_EQUAL_HEX32(0x50000200u, record.last.oad);
    TEST_ASSERT_EQUAL_UINT8(9, record.last.selector);
    TEST_ASSERT_EQUAL_UINT8(0, record.last.mode);
    TEST_ASSERT_EQUAL_UINT8(1, record.last.last_no);
    TEST_ASSERT_EQUAL_HEX32(0xffffffffu, record.last.end_mark);
    TEST_ASSERT_EQUAL_UINT16(45, record.last.capacity);
}

/* Security denial still echoes the expanded captures, then flag 0 and DAR. */
static void test_record_zero_count_security_denied_echoes_expanded(void)
{
    static const uint8_t body[] = {
        0x50, 0x00, 0x02, 0x00,
        0x09, 0x01,
        0x00
    };
    static const uint8_t expected[] = {
        0x50, 0x00, 0x02, 0x00,
        0x02, 0x00, 0x20, 0x23, 0x02, 0x00,
        0x00, 0x20, 0x21, 0x02, 0x00,
        0x00, DAR_SECURITY_AUTH_NOT_MATCH
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_record_t record;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&record, 0, sizeof(record));
    record.capture_n = 2;
    record.captures[0] = 0x20230200u;
    record.captures[1] = 0x20210200u;
    bind = make_bind(&record, scratch);
    g_deny_oad = 0x50000200u;

    result = nd698_record_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_INT(DAR_SUCCESS, result.dar);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(0, record.calls);
}

/* A product DAR failure still echoes the expanded captures, then flag 0+dar. */
static void test_record_zero_count_port_dar_echoes_expanded(void)
{
    static const uint8_t body[] = {
        0x50, 0x00, 0x02, 0x00,
        0x09, 0x01,
        0x00
    };
    static const uint8_t expected[] = {
        0x50, 0x00, 0x02, 0x00,
        0x02, 0x00, 0x20, 0x23, 0x02, 0x00,
        0x00, 0x20, 0x21, 0x02, 0x00,
        0x00, 0x06
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_record_t record;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&record, 0, sizeof(record));
    record.capture_n = 2;
    record.captures[0] = 0x20230200u;
    record.captures[1] = 0x20210200u;
    record.fail_call = 1;
    record.dar = DAR_OBJECT_NOT_EXIST;
    bind = make_bind(&record, scratch);

    result = nd698_record_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_INT(DAR_SUCCESS, result.dar);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(1, record.calls);
}

/* An explicit RCSD is echoed as its raw count and CSD/OAD pairs. */
static void test_record_explicit_rcsd_echo(void)
{
    static const uint8_t body[] = {
        0x50, 0x00, 0x02, 0x00,
        0x09, 0x01,
        0x01, 0x00, 0x20, 0x21, 0x02, 0x00
    };
    static const uint8_t package[] = { 0xcc };
    static const uint8_t expected[] = {
        0x50, 0x00, 0x02, 0x00,
        0x01, 0x00, 0x20, 0x21, 0x02, 0x00,
        0x01, 0xcc
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_record_t record;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&record, 0, sizeof(record));
    record.package = package;
    record.package_len = sizeof(package);
    bind = make_bind(&record, scratch);

    result = nd698_record_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT8(1, record.last.rcsd_n);
    TEST_ASSERT_EQUAL_HEX32(0x20210200u, record.last_rcsd[0]);
}

/* 0x50020200 keeps the legacy zero-count rejection: placeholder 0 plus
 * flag 0 and DAR_RW_REJECT (3), and the product is not asked. */
static void test_record_special_oad_zero_count(void)
{
    static const uint8_t body[] = {
        0x50, 0x02, 0x02, 0x00,
        0x09, 0x01,
        0x00
    };
    static const uint8_t expected[] = {
        0x50, 0x02, 0x02, 0x00, 0x00, 0x00, 0x03
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_record_t record;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&record, 0, sizeof(record));
    bind = make_bind(&record, scratch);

    result = nd698_record_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(0, record.calls);
}

/* RSD selector NULL is the legacy RW_REJECT path. */
static void test_record_rsd_null_rejected(void)
{
    static const uint8_t body[] = {
        0x50, 0x00, 0x02, 0x00,
        0x00,
        0x00
    };
    static const uint8_t expected[] = {
        0x50, 0x00, 0x02, 0x00, 0x00, 0x00, 0x03
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_record_t record;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&record, 0, sizeof(record));
    bind = make_bind(&record, scratch);

    result = nd698_record_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(0, record.calls);
}

/* Capture OADs selected through one record OAD must share a scheme number
 * (bits 13..15). The raw capture list is echoed, then flag 0 and RW_REJECT. */
static void test_record_rcsd_scheme_mismatch(void)
{
    static const uint8_t body[] = {
        0x50, 0x02, 0x02, 0x00,
        0x09, 0x01,
        0x02,
        0x00, 0x20, 0x21, 0x22, 0x00, /* scheme 1 */
        0x00, 0x20, 0x21, 0x42, 0x00  /* scheme 2 */
    };
    static const uint8_t expected[] = {
        0x50, 0x02, 0x02, 0x00,
        0x02, 0x00, 0x20, 0x21, 0x22, 0x00, 0x00, 0x20, 0x21, 0x42, 0x00,
        0x00, 0x03
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_record_t record;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&record, 0, sizeof(record));
    bind = make_bind(&record, scratch);

    result = nd698_record_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(0, record.calls);
}

/* A failed product read writes flag 0 and the positive DAR, then stops. */
static void test_record_port_dar(void)
{
    static const uint8_t body[] = {
        0x50, 0x00, 0x02, 0x00,
        0x09, 0x01,
        0x00
    };
    static const uint8_t expected[] = {
        0x50, 0x00, 0x02, 0x00, 0x00, 0x00, 0x06
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_record_t record;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&record, 0, sizeof(record));
    record.dar = ND_DL698_RECORD_DAR_OBJECT_NOT_EXIST;
    record.fail_call = 1;
    bind = make_bind(&record, scratch);

    result = nd698_record_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(1, record.calls);
}

/* A port that reports more package bytes than its capacity is turned into
 * DAR_BUFFER_OVERFLOW instead of overrunning the response. */
static void test_record_port_length_overflow(void)
{
    static const uint8_t body[] = {
        0x50, 0x00, 0x02, 0x00,
        0x09, 0x01,
        0x00
    };
    static const uint8_t package[] = { 0, 0, 0, 0, 0, 0 };
    static const uint8_t expected[] = {
        0x50, 0x00, 0x02, 0x00, 0x00, 0x00, 0x08
    };
    uint8_t out_buf[14];
    uint8_t scratch_buf[16];
    fake_record_t record;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&record, 0, sizeof(record));
    record.package = package;
    record.package_len = sizeof(package);
    record.ignore_capacity = 1;
    bind = make_bind(&record, scratch);

    result = nd698_record_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
}

/* GET-Request-RecordList: the engine writes count 2; the first item succeeds,
 * the second product read fails and stops the list before the third item. */
static void test_record_list_stops_on_port_error(void)
{
    static const uint8_t body[] = {
        0x02,
        0x50, 0x00, 0x02, 0x00, 0x09, 0x01, 0x00,
        0x30, 0x1b, 0x02, 0x00, 0x09, 0x01, 0x00,
        0x30, 0x1b, 0x02, 0x00, 0x09, 0x01, 0x00
    };
    static const uint8_t package[] = { 0x01 };
    static const uint8_t expected[] = {
        0x50, 0x00, 0x02, 0x00, 0x00, 0x01, 0x01,
        0x30, 0x1b, 0x02, 0x00, 0x00, 0x00, 0x06
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_record_t record;
    nd698_request_t req = make_request(4, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&record, 0, sizeof(record));
    record.package = package;
    record.package_len = sizeof(package);
    record.dar = ND_DL698_RECORD_DAR_OBJECT_NOT_EXIST;
    record.fail_call = 2;
    bind = make_bind(&record, scratch);

    result = nd698_record_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(2, record.calls);
}

/* Selector 2 by record number: the half-open protocol range is normalized to
 * the closed table range (end 10 -> 9) and passed through to the port. */
static void test_record_selector_two_numbers(void)
{
    static const uint8_t body[] = {
        0x30, 0x1b, 0x02, 0x00,
        0x02, 0x20, 0x22, 0x02, 0x00,
        0x06, 0x00, 0x00, 0x00, 0x01,
        0x06, 0x00, 0x00, 0x00, 0x0a,
        0x00,
        0x00
    };
    static const uint8_t package[] = { 0x01 };
    static const uint8_t expected[] = {
        0x30, 0x1b, 0x02, 0x00, 0x00, 0x01, 0x01
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_record_t record;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&record, 0, sizeof(record));
    record.package = package;
    record.package_len = sizeof(package);
    bind = make_bind(&record, scratch);

    result = nd698_record_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT8(2, record.last.selector);
    TEST_ASSERT_EQUAL_UINT8(1, record.last.mode);
    TEST_ASSERT_EQUAL_HEX32(1u, record.last.start_mark);
    TEST_ASSERT_EQUAL_HEX32(9u, record.last.end_mark);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_record_zero_count_echoes_expanded_captures);
    RUN_TEST(test_record_zero_count_security_denied_echoes_expanded);
    RUN_TEST(test_record_zero_count_port_dar_echoes_expanded);
    RUN_TEST(test_record_explicit_rcsd_echo);
    RUN_TEST(test_record_special_oad_zero_count);
    RUN_TEST(test_record_rsd_null_rejected);
    RUN_TEST(test_record_rcsd_scheme_mismatch);
    RUN_TEST(test_record_port_dar);
    RUN_TEST(test_record_port_length_overflow);
    RUN_TEST(test_record_list_stops_on_port_error);
    RUN_TEST(test_record_selector_two_numbers);
    return UNITY_END();
}
