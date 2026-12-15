#include "unity.h"

#include <string.h>
#include <time.h>

/* Include the engine translation unit so the static security_wrap and
 * security_unwrap entries are reachable. The tests fake the ESAM verify and
 * encode ports and pin the response header capacity and the inner APDU
 * bound. */
#include "components/protocol/dl698/nd698_engine.c"

uint32_t rtc_mktime(struct tm *t)
{
    (void)t;
    return 0;
}

static uint16_t fake_out_len;
static uint16_t fake_rn_len;
static uint16_t fake_mechanism_len;
static uint8_t fake_result;
static int fake_encode(void *ctx, const nd_dl698_esam_encode_req_t *req,
                       nd_dl698_esam_encode_rsp_t *rsp)
{
    (void)ctx;
    (void)req;
    rsp->result = fake_result;
    rsp->out_len = fake_out_len;
    rsp->mac_len = 0;
    return 0;
}

static int fake_verify(void *ctx, const nd_dl698_esam_verify_req_t *req,
                       nd_dl698_esam_verify_rsp_t *rsp)
{
    (void)ctx;
    rsp->result = 1;
    rsp->out_len = (fake_out_len != 0u) ? fake_out_len : req->data_len;
    rsp->rn_len = fake_rn_len;
    rsp->apdu_len_add = fake_mechanism_len;
    return 0;
}

static int fake_request_check(void *ctx, const nd_dl698_security_req_t *req)
{
    (void)ctx;
    (void)req;
    return ND_DL698_SEC_ALLOW;
}

static const nd_dl698_security_port_t fake_security_port = {
    .request_check = fake_request_check,
};

static const nd_dl698_esam_port_t fake_port = {
    .verify = fake_verify,
    .encode = fake_encode,
    .report_sign = NULL,
};

static int ack_confirm_calls;
static int ack_write_calls;
static int ack_state_calls;

static int fake_ack_storage(void *ctx,
                            nd_dl698_report_storage_action_t action,
                            uint16_t channel, uint8_t *buffer,
                            uint16_t length)
{
    (void)ctx;
    (void)channel;
    if (action == ND_DL698_REPORT_STORAGE_READ) {
        memset(buffer, 0, length);
        return 0;
    }
    ack_write_calls++;
    return 0;
}

static int fake_ack_list(void *ctx, nd_dl698_report_list_action_t action,
                         uint16_t channel, uint32_t oad, uint8_t variants,
                         nd_dl698_report_list_t *list)
{
    (void)ctx;
    (void)channel;
    (void)oad;
    (void)variants;
    (void)list;
    if (action == ND_DL698_REPORT_LIST_ACTIVE_CONFIRM) {
        ack_confirm_calls++;
        return 1;
    }
    return 0;
}

static int fake_ack_state(void *ctx, nd_dl698_report_state_action_t action,
                          uint32_t mask, const nd_dl698_report_list_t *list)
{
    (void)ctx;
    (void)mask;
    (void)list;
    if (action == ND_DL698_REPORT_STATE_EVENT_OUT) {
        ack_state_calls++;
    }
    return 1;
}

static const nd_dl698_report_port_t fake_ack_report = {
    .state = fake_ack_state,
    .list = fake_ack_list,
    .storage = fake_ack_storage,
};

static nd698_engine_t engine;
static nd698_apdu_work_t work;
static uint8_t apdu_buf[512];
static uint8_t response_buf[512];
static uint8_t scratch[256];

void setUp(void)
{
    memset(&engine, 0, sizeof(engine));
    memset(&work, 0, sizeof(work));
    memset(apdu_buf, 0, sizeof(apdu_buf));
    memset(response_buf, 0, sizeof(response_buf));
    memset(scratch, 0, sizeof(scratch));
    work.apdu = apdu_buf;
    work.apdu_cap = sizeof(apdu_buf);
    work.response = response_buf;
    work.response_cap = sizeof(response_buf);
    engine.bind.work = &work;
    engine.apdu = apdu_buf;
    engine.bind.esam_port = &fake_port;
    engine.bind.scratch = (nd_mut_span_t){ scratch, sizeof(scratch), 0 };
    fake_result = 1;
    fake_out_len = 0;
    fake_rn_len = 16;
    fake_mechanism_len = 17;
}

void tearDown(void)
{
}

static nd698_esam_fields_t wrap_fields(uint8_t security_choice)
{
    nd698_esam_fields_t fields;

    memset(&fields, 0, sizeof(fields));
    fields.raw_security_choice = security_choice;
    fields.raw_verification = 0;
    return fields;
}

static void test_wrap_header_uses_three_length_bytes_at_256(void)
{
    nd698_esam_fields_t fields = wrap_fields(1);
    uint16_t len = 10;

    fake_out_len = 256;
    memset(response_buf, 0x5A, 400);
    TEST_ASSERT_EQUAL_INT(1, security_wrap(&engine, &len, &fields));
    TEST_ASSERT_EQUAL_UINT8(ND698_SVC_SECURITY_RESPONSE, response_buf[0]);
    TEST_ASSERT_EQUAL_UINT8(1, response_buf[1]);
    TEST_ASSERT_EQUAL_UINT8(0x82, response_buf[2]);
    TEST_ASSERT_EQUAL_UINT8(0x01, response_buf[3]);
    TEST_ASSERT_EQUAL_UINT8(0x00, response_buf[4]);
    TEST_ASSERT_EQUAL_UINT16(5u + 257u, len);
}

static void test_wrap_rejects_a_length_beyond_the_response_capacity(void)
{
    nd698_esam_fields_t fields = wrap_fields(1);
    uint16_t len = 10;

    fake_out_len = 65535;
    memset(response_buf, 0x5A, 400);
    TEST_ASSERT_EQUAL_INT(0, security_wrap(&engine, &len, &fields));
    TEST_ASSERT_EQUAL_UINT16(10, len);
    TEST_ASSERT_EQUAL_UINT8(0x5A, response_buf[0]);
}

static void unwrap_rn_request(void)
{
    static const uint8_t inner[] = { 0x05, 0x01, 0x07, 0x80,
                                     0x00, 0x04, 0x00, 0x00 };
    uint16_t total;
    uint8_t i;

    apdu_buf[0] = ND698_SVC_SECURITY_REQUEST;
    apdu_buf[1] = 0x00; /* plaintext */
    apdu_buf[2] = (uint8_t)sizeof(inner);
    memcpy(apdu_buf + 3, inner, sizeof(inner));
    total = (uint16_t)(3u + sizeof(inner));
    apdu_buf[total++] = 0x01; /* RN verification */
    apdu_buf[total++] = 0x10; /* 16-byte RN octet */
    for (i = 0; i < 16u; i++) {
        apdu_buf[total++] = i;
    }
    engine.apdu_len = total;
    engine.request.service = ND698_SVC_SECURITY_REQUEST;
    engine.bind.security_port = &fake_security_port;
    engine.bind.esam_port = &fake_port;
    fake_out_len = 0;
}

static void test_unwrap_bounds_the_inner_apdu_to_the_data_unit(void)
{
    uint16_t offset = 0;
    static const uint8_t inner_len = 8;

    unwrap_rn_request();
    TEST_ASSERT_EQUAL_INT(1, security_unwrap(&engine, &offset));
    TEST_ASSERT_EQUAL_UINT16(4, offset);
    TEST_ASSERT_EQUAL_UINT8(ND698_SVC_GET_REQUEST, engine.request.service);
    /* The stored RN length reaches the session for the response encode. */
    TEST_ASSERT_EQUAL_UINT8(16, engine.session.rn_len);
    /* The verification and RN bytes after the data unit are not part of the
     * inner APDU. */
    TEST_ASSERT_EQUAL_UINT16(3u + inner_len, engine.apdu_len);
    TEST_ASSERT_EQUAL_INT(
        0, nd698_request_parse((nd_span_t){ apdu_buf, engine.apdu_len },
                               offset, 0, &engine.request));
}

static void test_unwrap_rejects_a_frame_with_trailing_bytes(void)
{
    uint16_t offset = 0;

    unwrap_rn_request();
    fake_mechanism_len = 16; /* one byte short of the RN octet */
    TEST_ASSERT_EQUAL_INT(0, security_unwrap(&engine, &offset));
    TEST_ASSERT_EQUAL_UINT8(ND698_SVC_SECURITY_RESPONSE, response_buf[0]);
    TEST_ASSERT_EQUAL_UINT8(DAR_HARDWARE_INVALID, response_buf[2]);
}

static void test_report_ack_is_consumed_without_a_response(void)
{
    static const uint8_t report_ack[] = { 0x08, 0x01, 0x01, 0x00,
                                          0x00, 0x00, 0x00 };
    uint8_t response[64];
    uint16_t total = 0;
    uint8_t i;

    apdu_buf[total++] = ND698_SVC_SECURITY_RESPONSE;
    apdu_buf[total++] = 0x00; /* plaintext */
    apdu_buf[total++] = (uint8_t)sizeof(report_ack);
    memcpy(apdu_buf + total, report_ack, sizeof(report_ack));
    total = (uint16_t)(total + sizeof(report_ack));
    apdu_buf[total++] = 0x01; /* RN verification */
    apdu_buf[total++] = 0x10;
    for (i = 0; i < 16u; i++) {
        apdu_buf[total++] = i;
    }
    engine.apdu_len = total;
    engine.bind.security_port = &fake_security_port;
    engine.bind.esam_port = &fake_port;
    fake_mechanism_len = 17; /* the 16-byte RN octet plus its header */
    fake_rn_len = 16;

    handle_request(&engine);
    TEST_ASSERT_EQUAL_INT(
        0, nd698_engine_take_response(
               &engine, (nd_mut_span_t){ response, sizeof(response), 0 }));
}

static void test_inner_error_of_a_secured_request_is_protected(void)
{
    static const uint8_t inner[] = { 0x05, 0x09, 0x01, 0x02,
                                     0x03, 0x04, 0x05, 0x06 };
    uint8_t response[64];
    uint16_t total = 0;
    uint8_t i;
    int len;

    apdu_buf[total++] = ND698_SVC_SECURITY_REQUEST;
    apdu_buf[total++] = 0x00;
    apdu_buf[total++] = (uint8_t)sizeof(inner);
    memcpy(apdu_buf + total, inner, sizeof(inner));
    total = (uint16_t)(total + sizeof(inner));
    apdu_buf[total++] = 0x01; /* RN verification */
    apdu_buf[total++] = 0x10;
    for (i = 0; i < 16u; i++) {
        apdu_buf[total++] = i;
    }
    engine.apdu_len = total;
    engine.bind.security_port = &fake_security_port;
    engine.bind.esam_port = &fake_port;
    fake_out_len = sizeof(inner); /* the fake keeps the protected APDU */
    fake_mechanism_len = 17;
    fake_rn_len = 16;

    handle_request(&engine);
    len = nd698_engine_take_response(
        &engine, (nd_mut_span_t){ response, sizeof(response), 0 });
    TEST_ASSERT_TRUE(len > 0);
    TEST_ASSERT_EQUAL_UINT8(ND698_SVC_SECURITY_RESPONSE, response[0]);
    TEST_ASSERT_EQUAL_UINT8(0x00, response[1]);
    TEST_ASSERT_EQUAL_UINT8(sizeof(inner), response[2]);
}

static void test_wrapped_report_ack_dispatches_to_report_response(void)
{
    static const uint8_t report_ack[] = { 0x08, 0x01, 0x01, 0x01,
                                          0x33, 0x20, 0x02, 0x00 };
    uint8_t response[64];
    uint16_t total = 0;
    uint8_t i;

    ack_confirm_calls = 0;
    ack_write_calls = 0;
    ack_state_calls = 0;
    engine.bind.channel = ND698_CHL_PLC;
    engine.bind.report_port = &fake_ack_report;
    apdu_buf[total++] = ND698_SVC_SECURITY_RESPONSE;
    apdu_buf[total++] = 0x00; /* plaintext */
    apdu_buf[total++] = (uint8_t)sizeof(report_ack);
    memcpy(apdu_buf + total, report_ack, sizeof(report_ack));
    total = (uint16_t)(total + sizeof(report_ack));
    apdu_buf[total++] = 0x01; /* RN verification */
    apdu_buf[total++] = 0x10;
    for (i = 0; i < 16u; i++) {
        apdu_buf[total++] = i;
    }
    engine.apdu_len = total;
    engine.bind.security_port = &fake_security_port;
    engine.bind.esam_port = &fake_port;
    fake_out_len = sizeof(report_ack);
    fake_mechanism_len = 17;
    fake_rn_len = 16;

    handle_request(&engine);
    TEST_ASSERT_EQUAL_INT(
        0, nd698_engine_take_response(
               &engine, (nd_mut_span_t){ response, sizeof(response), 0 }));
    TEST_ASSERT_EQUAL_INT(1, ack_confirm_calls);
    TEST_ASSERT_EQUAL_INT(1, ack_write_calls);
    TEST_ASSERT_EQUAL_INT(1, ack_state_calls);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_wrap_header_uses_three_length_bytes_at_256);
    RUN_TEST(test_wrap_rejects_a_length_beyond_the_response_capacity);
    RUN_TEST(test_unwrap_bounds_the_inner_apdu_to_the_data_unit);
    RUN_TEST(test_unwrap_rejects_a_frame_with_trailing_bytes);
    RUN_TEST(test_report_ack_is_consumed_without_a_response);
    RUN_TEST(test_wrapped_report_ack_dispatches_to_report_response);
    RUN_TEST(test_inner_error_of_a_secured_request_is_protected);
    return UNITY_END();
}
