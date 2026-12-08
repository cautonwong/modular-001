#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/nd698_security.h"
#include "domains/common/security/security_mode.h"
#include "domains/common/security/security_request.h"

static int request_result;
static int mode_result;
static nd_dl698_security_req_t seen_req;
static nd_dl698_security_access_t seen_access;
static uint8_t mode_scratch;

void setUp(void)
{
    request_result = ND_DL698_SEC_ALLOW;
    mode_result = ND_DL698_SEC_ALLOW;
    memset(&seen_req, 0, sizeof(seen_req));
    memset(&seen_access, 0, sizeof(seen_access));
    mode_scratch = 0;
}

void tearDown(void)
{
}

static int fake_request_check(void *ctx, const nd_dl698_security_req_t *req)
{
    (void)ctx;
    seen_req = *req;
    return request_result;
}

static int fake_mode_check(void *ctx, const nd_dl698_security_access_t *access)
{
    (void)ctx;
    seen_access = *access;
    return mode_result;
}

static const nd_dl698_security_port_t fake_port = {
    .mode_check = fake_mode_check,
    .request_check = fake_request_check,
};

static void test_parse_short_form_header(void)
{
    const uint8_t apdu[] = { 0x00, 0x05, 1, 2, 3, 4, 5, 0x02 };
    nd698_security_wire_t wire;

    TEST_ASSERT_EQUAL_INT(
        0, nd698_security_parse((nd_span_t){ apdu, sizeof(apdu) }, 0, &wire));
    TEST_ASSERT_EQUAL_UINT8(0x00, wire.raw_choice);
    TEST_ASSERT_EQUAL_UINT16(5, wire.data.len);
    TEST_ASSERT_EQUAL_UINT8(1, wire.data.ptr[0]);
    TEST_ASSERT_EQUAL_UINT8(0x02, wire.raw_verification);
    TEST_ASSERT_EQUAL_UINT16(8, wire.encoded_len);
}

static void test_parse_long_form_header(void)
{
    uint8_t apdu[5 + 0x82 + 2];
    nd698_security_wire_t wire;

    apdu[0] = 0x01;
    apdu[1] = 0x82;
    apdu[2] = 0x00;
    apdu[3] = 0x83;
    memset(apdu + 4, 0xaa, 0x83);
    apdu[4 + 0x83] = 0x03;
    TEST_ASSERT_EQUAL_INT(
        0, nd698_security_parse((nd_span_t){ apdu, sizeof(apdu) }, 0, &wire));
    TEST_ASSERT_EQUAL_UINT8(0x01, wire.raw_choice);
    TEST_ASSERT_EQUAL_UINT16(0x83, wire.data.len);
    TEST_ASSERT_EQUAL_UINT8(0x03, wire.raw_verification);
    TEST_ASSERT_EQUAL_UINT16((uint16_t)(1 + 3 + 0x83 + 1), wire.encoded_len);
}

static void test_parse_rejects_truncated_payload(void)
{
    const uint8_t apdu[] = { 0x00, 0x05, 1, 2 };
    nd698_security_wire_t wire;

    TEST_ASSERT_EQUAL_INT(
        -1, nd698_security_parse((nd_span_t){ apdu, sizeof(apdu) }, 0, &wire));
}

static void test_parse_rejects_bad_verification(void)
{
    const uint8_t apdu[] = { 0x00, 0x05, 1, 2, 3, 4, 5, 0x04 };
    nd698_security_wire_t wire;

    TEST_ASSERT_EQUAL_INT(
        -1, nd698_security_parse((nd_span_t){ apdu, sizeof(apdu) }, 0, &wire));
}

static void test_parse_rejects_invalid_length_form(void)
{
    const uint8_t apdu[] = { 0x00, 0x83, 0x00, 0x00 };
    nd698_security_wire_t wire;

    TEST_ASSERT_EQUAL_INT(
        -1, nd698_security_parse((nd_span_t){ apdu, sizeof(apdu) }, 0, &wire));
}

static nd698_security_wire_t make_wire(const uint8_t *data, uint16_t len)
{
    nd698_security_wire_t wire;

    wire.raw_choice = 0x00;
    wire.raw_verification = 0x02;
    wire.data = (nd_span_t){ data, len };
    wire.encoded_len = 0;
    return wire;
}

static void test_request_check_maps_deny_results(void)
{
    const uint8_t data[8] = { 0x05, 0, 1, 0xf1, 0x01, 0x02, 0x03, 0x00 };
    nd698_security_wire_t wire = make_wire(data, sizeof(data));
    nd698_result_t result;

    request_result = ND_DL698_SEC_DENY_RW;
    result = nd698_security_request_check(&fake_port, NULL, &wire,
                                          ND698_SVC_GET_REQUEST,
                                          ND698_SA_SINGLE, 1, 0);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_ERROR, result.status);
    TEST_ASSERT_EQUAL_INT(DAR_RW_REJECT, result.dar);

    request_result = ND_DL698_SEC_DENY_AUTH;
    result = nd698_security_request_check(&fake_port, NULL, &wire,
                                          ND698_SVC_GET_REQUEST,
                                          ND698_SA_SINGLE, 1, 0);
    TEST_ASSERT_EQUAL_INT(DAR_SECURITY_AUTH_NOT_MATCH, result.dar);

    request_result = ND_DL698_SEC_DENY_AUTH_FAILED;
    result = nd698_security_request_check(&fake_port, NULL, &wire,
                                          ND698_SVC_GET_REQUEST,
                                          ND698_SA_SINGLE, 1, 0);
    TEST_ASSERT_EQUAL_INT(DAR_SECURITY_AUTH_FAILED, result.dar);

    request_result = ND_DL698_SEC_DENY_OTHER;
    result = nd698_security_request_check(&fake_port, NULL, &wire,
                                          ND698_SVC_GET_REQUEST,
                                          ND698_SA_SINGLE, 1, 0);
    TEST_ASSERT_EQUAL_INT(DAR_UNAUTHORIZED, result.dar);
}

static void test_request_check_builds_dto_and_allow(void)
{
    const uint8_t data[8] = { ND698_SVC_GET_REQUEST, 0, 1, 0xf1, 0x01, 0x02,
                              0x03, 0x00 };
    nd698_security_wire_t wire = make_wire(data, sizeof(data));
    nd698_result_t result;

    result = nd698_security_request_check(&fake_port, NULL, &wire,
                                          ND698_SVC_GET_REQUEST,
                                          ND698_SA_GROUP, 1, 1);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_CHOICE_PLAIN, seen_req.security_choice);
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_AUTH_RN_MAC,
                            seen_req.verification_choice);
    TEST_ASSERT_EQUAL_UINT8(1, seen_req.client_index);
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_SA_GROUP, seen_req.sa_type);
    TEST_ASSERT_EQUAL_UINT8(1, seen_req.channel_is_ir);
    TEST_ASSERT_EQUAL_UINT8(1, seen_req.get_request);
    TEST_ASSERT_EQUAL_UINT8(0, seen_req.report_response);
    TEST_ASSERT_EQUAL_UINT32(0xf1010203u, seen_req.oad);
}

static void test_request_check_flags_report_response(void)
{
    const uint8_t data[8] = { ND698_SVC_REPORT_RESPONSE, 0, 1, 0, 0, 0, 0, 0 };
    nd698_security_wire_t wire = make_wire(data, sizeof(data));

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK,
                          nd698_security_request_check(
                              &fake_port, NULL, &wire,
                              ND698_SVC_SECURITY_RESPONSE, ND698_SA_SINGLE, 0,
                              0)
                              .status);
    TEST_ASSERT_EQUAL_UINT8(1, seen_req.report_response);
}

static void test_request_check_silent_status(void)
{
    const uint8_t data[8] = { 0x05, 0, 1, 0, 0, 0, 0, 0 };
    nd698_security_wire_t wire = make_wire(data, sizeof(data));

    request_result = ND_DL698_SEC_SILENT;
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_SILENT,
                          nd698_security_request_check(
                              &fake_port, NULL, &wire,
                              ND698_SVC_GET_REQUEST, ND698_SA_SINGLE, 0, 0)
                              .status);
}

static void test_mode_check_passes_raw_choices_and_scratch(void)
{
    const uint8_t data[8] = { 0x05, 0, 1, 0, 0, 0, 0, 0 };
    nd698_security_wire_t wire = make_wire(data, sizeof(data));
    nd698_result_t result;

    wire.raw_choice = 0x01;
    wire.raw_verification = 0x03;
    result = nd698_security_mode_check(&fake_port, NULL, &wire, 1, 0xf1000b00u,
                                       1, 1, &mode_scratch);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT8(0x01, seen_access.security_choice);
    TEST_ASSERT_EQUAL_UINT8(0x03, seen_access.verification_choice);
    TEST_ASSERT_EQUAL_UINT8(1, seen_access.cmd);
    TEST_ASSERT_EQUAL_UINT32(0xf1000b00u, seen_access.oad);
    TEST_ASSERT_EQUAL_UINT8(1, seen_access.client_index);
    TEST_ASSERT_EQUAL_UINT8(1, seen_access.channel_is_ir);
    TEST_ASSERT_TRUE(seen_access.scratch == &mode_scratch);
}

static void test_missing_port_denies(void)
{
    const uint8_t data[8] = { 0x05, 0, 1, 0, 0, 0, 0, 0 };
    nd698_security_wire_t wire = make_wire(data, sizeof(data));
    nd698_result_t request;
    nd698_result_t mode;

    request = nd698_security_request_check(NULL, NULL, &wire,
                                           ND698_SVC_GET_REQUEST,
                                           ND698_SA_SINGLE, 0, 0);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_ERROR, request.status);
    TEST_ASSERT_EQUAL_INT(DAR_UNAUTHORIZED, request.dar);

    mode = nd698_security_mode_check(NULL, NULL, &wire, 0, 0, 0, 0, NULL);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_ERROR, mode.status);
    TEST_ASSERT_EQUAL_INT(DAR_SECURITY_AUTH_NOT_MATCH, mode.dar);
}

static void test_parse_rejects_invalid_choice(void)
{
    const uint8_t apdu[] = { 0x02, 0x05, 1, 2, 3, 4, 5, 0x02 };
    nd698_security_wire_t wire;

    TEST_ASSERT_EQUAL_INT(
        -1, nd698_security_parse((nd_span_t){ apdu, sizeof(apdu) }, 0, &wire));
}

static void test_request_check_rejects_none_choice(void)
{
    nd_security_request_t request;

    memset(&request, 0, sizeof(request));
    request.security_choice = ND_SECURITY_CHOICE_NONE;
    TEST_ASSERT_EQUAL_INT(ND_SECURITY_REQUEST_DENIED,
                          nd_security_request_check(&request));
}

static void test_mode_check_rejects_unknown_choice(void)
{
    TEST_ASSERT_EQUAL_INT(
        ND_SECURITY_DENY_AUTH,
        nd_security_mode_check(0xFFFFu, ND_SECURITY_CMD_ACTION, 0x02u,
                               ND_SECURITY_AUTH_RN));
}

static void test_mode_check_keeps_the_plain_none_branch(void)
{
    /* Unwrapped plaintext requests carry NONE as the engine sentinel and
     * still follow the GET_PLAIN word. */
    TEST_ASSERT_EQUAL_INT(
        ND_SECURITY_NEED_PLAIN_CHECK,
        nd_security_mode_check(0x8000u, ND_SECURITY_CMD_GET,
                               ND_SECURITY_CHOICE_NONE,
                               ND_SECURITY_AUTH_RN));
    TEST_ASSERT_EQUAL_INT(
        ND_SECURITY_DENY_AUTH,
        nd_security_mode_check(0x0000u, ND_SECURITY_CMD_GET,
                               ND_SECURITY_CHOICE_NONE,
                               ND_SECURITY_AUTH_RN));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parse_short_form_header);
    RUN_TEST(test_parse_long_form_header);
    RUN_TEST(test_parse_rejects_truncated_payload);
    RUN_TEST(test_parse_rejects_bad_verification);
    RUN_TEST(test_parse_rejects_invalid_length_form);
    RUN_TEST(test_parse_rejects_invalid_choice);
    RUN_TEST(test_request_check_rejects_none_choice);
    RUN_TEST(test_mode_check_rejects_unknown_choice);
    RUN_TEST(test_mode_check_keeps_the_plain_none_branch);
    RUN_TEST(test_request_check_maps_deny_results);
    RUN_TEST(test_request_check_builds_dto_and_allow);
    RUN_TEST(test_request_check_flags_report_response);
    RUN_TEST(test_request_check_silent_status);
    RUN_TEST(test_mode_check_passes_raw_choices_and_scratch);
    RUN_TEST(test_missing_port_denies);
    return UNITY_END();
}
