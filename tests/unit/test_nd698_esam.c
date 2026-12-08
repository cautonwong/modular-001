#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/nd698_esam.h"

static nd_dl698_esam_verify_rsp_t verify_rsp;
static nd_dl698_esam_verify_req_t seen_verify;
static nd_dl698_esam_encode_rsp_t encode_rsp;
static nd_dl698_esam_encode_req_t seen_encode;

void setUp(void)
{
    memset(&verify_rsp, 0, sizeof(verify_rsp));
    memset(&seen_verify, 0, sizeof(seen_verify));
    memset(&encode_rsp, 0, sizeof(encode_rsp));
    memset(&seen_encode, 0, sizeof(seen_encode));
}

void tearDown(void)
{
}

static int fake_verify(void *ctx, const nd_dl698_esam_verify_req_t *req,
                       nd_dl698_esam_verify_rsp_t *rsp)
{
    (void)ctx;
    seen_verify = *req;
    *rsp = verify_rsp;
    return 0;
}

static int fake_encode(void *ctx, const nd_dl698_esam_encode_req_t *req,
                       nd_dl698_esam_encode_rsp_t *rsp)
{
    (void)ctx;
    seen_encode = *req;
    *rsp = encode_rsp;
    return 0;
}

static const nd_dl698_esam_port_t fake_port = {
    .verify = fake_verify,
    .encode = fake_encode,
};

static void test_parse_sid_mac_fields(void)
{
    const uint8_t apdu[] = { 0x11, 0x22, 0x33, 0x44, 0x01, 0xaa, 0x02,
                             0xbb, 0xcc };
    nd698_esam_fields_t fields;

    TEST_ASSERT_EQUAL_INT(
        0, nd698_esam_parse((nd_span_t){ apdu, sizeof(apdu) }, 0, 0x01, 0x00,
                            1, 0, &fields));
    TEST_ASSERT_EQUAL_UINT8(ND_DL698_ESAM_SID_MAC, fields.choice);
    TEST_ASSERT_EQUAL_UINT32(0x11223344u, fields.sid);
    TEST_ASSERT_EQUAL_UINT16(1, fields.attach.len);
    TEST_ASSERT_EQUAL_UINT8(0xaa, fields.attach.ptr[0]);
    TEST_ASSERT_EQUAL_UINT16(2, fields.attach_encoded_len);
    TEST_ASSERT_EQUAL_UINT16(2, fields.mac.len);
    TEST_ASSERT_EQUAL_UINT8(0xbb, fields.mac.ptr[0]);
    TEST_ASSERT_EQUAL_UINT16(3, fields.mac_encoded_len);
}

static void test_parse_rn_field(void)
{
    const uint8_t apdu[] = { 0x00, 0x00, 0x00, 0x00, 0x04, 1, 2, 3, 4 };
    nd698_esam_fields_t fields;

    TEST_ASSERT_EQUAL_INT(
        0, nd698_esam_parse((nd_span_t){ apdu, sizeof(apdu) }, 4, 0x00, 0x01,
                            0, 0, &fields));
    TEST_ASSERT_EQUAL_UINT8(ND_DL698_ESAM_RN, fields.choice);
    TEST_ASSERT_EQUAL_UINT16(4, fields.rn.len);
    TEST_ASSERT_EQUAL_UINT8(4, fields.rn.ptr[3]);
    TEST_ASSERT_EQUAL_UINT16(5, fields.rn_encoded_len);
    TEST_ASSERT_EQUAL_UINT16(0, fields.mac.len);
}

static void test_parse_rn_mac_fields(void)
{
    const uint8_t apdu[] = { 0x00, 0x00, 0x00, 0x00, 0x03, 1, 2, 3, 0x04,
                             9, 8, 7, 6 };
    nd698_esam_fields_t fields;

    TEST_ASSERT_EQUAL_INT(
        0, nd698_esam_parse((nd_span_t){ apdu, sizeof(apdu) }, 4, 0x00, 0x02,
                            1, 0, &fields));
    TEST_ASSERT_EQUAL_UINT8(ND_DL698_ESAM_RN_MAC, fields.choice);
    TEST_ASSERT_EQUAL_UINT16(3, fields.rn.len);
    TEST_ASSERT_EQUAL_UINT16(4, fields.mac.len);
    TEST_ASSERT_EQUAL_UINT8(9, fields.mac.ptr[0]);
    TEST_ASSERT_EQUAL_UINT16(4, fields.rn_encoded_len);
    TEST_ASSERT_EQUAL_UINT16(5, fields.mac_encoded_len);
}

static void test_parse_sid_field(void)
{
    const uint8_t apdu[] = { 0xde, 0xad, 0xbe, 0xef, 0x02, 0x55, 0x66 };
    nd698_esam_fields_t fields;

    TEST_ASSERT_EQUAL_INT(
        0, nd698_esam_parse((nd_span_t){ apdu, sizeof(apdu) }, 0, 0x01, 0x03,
                            0, 0, &fields));
    TEST_ASSERT_EQUAL_UINT8(ND_DL698_ESAM_SID, fields.choice);
    TEST_ASSERT_EQUAL_UINT32(0xdeadbeefu, fields.sid);
    TEST_ASSERT_EQUAL_UINT16(2, fields.attach.len);
    TEST_ASSERT_EQUAL_UINT16(3, fields.attach_encoded_len);
    TEST_ASSERT_EQUAL_UINT16(0, fields.mac.len);
}

static void test_parse_rejects_truncated_octet(void)
{
    const uint8_t apdu[] = { 0x00, 0x00, 0x00, 0x00, 0x05, 1, 2 };
    nd698_esam_fields_t fields;

    TEST_ASSERT_EQUAL_INT(
        -1, nd698_esam_parse((nd_span_t){ apdu, sizeof(apdu) }, 4, 0x00, 0x01,
                             0, 0, &fields));
}

static void test_parse_rejects_short_sid(void)
{
    const uint8_t apdu[] = { 0x00, 0x01 };
    nd698_esam_fields_t fields;

    TEST_ASSERT_EQUAL_INT(
        -1, nd698_esam_parse((nd_span_t){ apdu, sizeof(apdu) }, 4, 0x01, 0x00,
                             0, 0, &fields));
}

static nd698_esam_fields_t make_fields(uint8_t verification)
{
    nd698_esam_fields_t fields;

    memset(&fields, 0, sizeof(fields));
    fields.choice = (verification == 0u) ? ND_DL698_ESAM_SID_MAC
                    : ((verification == 1u) ? ND_DL698_ESAM_RN
                                            : ((verification == 2u)
                                                   ? ND_DL698_ESAM_RN_MAC
                                                   : ND_DL698_ESAM_SID));
    fields.raw_security_choice = 0x01;
    fields.raw_verification = verification;
    fields.from_terminal = 1;
    fields.report_response = 0;
    fields.sid = 0x12345678u;
    fields.attach = (nd_span_t){ NULL, 0 };
    fields.rn = (nd_span_t){ NULL, 0 };
    fields.mac = (nd_span_t){ NULL, 0 };
    return fields;
}

static void test_verify_forwards_request_and_length(void)
{
    uint8_t data[8] = { 0 };
    uint8_t mac[16] = { 0 };
    uint8_t rn_store[64] = { 0 };
    nd698_esam_fields_t fields = make_fields(0x02);
    const uint8_t rn[3] = { 1, 2, 3 };
    const uint8_t mac_in[4] = { 4, 5, 6, 7 };
    nd698_result_t result;
    uint16_t response_len = 0;
    uint16_t rn_len = 0;
    uint16_t apdu_len_add = 0;

    fields.rn = (nd_span_t){ rn, sizeof(rn) };
    fields.rn_encoded_len = 4;
    fields.mac = (nd_span_t){ mac_in, sizeof(mac_in) };
    fields.mac_encoded_len = 5;
    verify_rsp.result = 1;
    verify_rsp.out_len = 3;
    verify_rsp.rn_len = 3;
    verify_rsp.apdu_len_add = 9;

    result = nd698_esam_verify(&fake_port, NULL, &fields,
                               (nd_mut_span_t){ data, sizeof(data), 0 }, mac,
                               sizeof(mac), rn_store, sizeof(rn_store),
                               &response_len, &rn_len, &apdu_len_add);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(3, response_len);
    TEST_ASSERT_EQUAL_UINT16(3, rn_len);
    TEST_ASSERT_EQUAL_UINT16(9, apdu_len_add);
    TEST_ASSERT_EQUAL_UINT8(ND_DL698_ESAM_RN_MAC, seen_verify.choice);
    TEST_ASSERT_EQUAL_UINT8(1, seen_verify.security_choice);
    TEST_ASSERT_EQUAL_UINT8(1, seen_verify.from_terminal);
    TEST_ASSERT_EQUAL_UINT32(0x12345678u, seen_verify.sid);
    TEST_ASSERT_TRUE(seen_verify.rn == rn);
    TEST_ASSERT_EQUAL_UINT16(4, seen_verify.rn_encoded_len);
    TEST_ASSERT_TRUE(seen_verify.mac == mac_in);
    TEST_ASSERT_EQUAL_UINT16(5, seen_verify.mac_encoded_len);
    TEST_ASSERT_TRUE(seen_verify.out == data);
    TEST_ASSERT_TRUE(seen_verify.mac_out == mac);
    TEST_ASSERT_TRUE(seen_verify.rn_store == rn_store);
}

static void test_verify_maps_silent_and_error(void)
{
    uint8_t data[4] = { 0 };
    uint8_t mac[16] = { 0 };
    uint8_t rn_store[64] = { 0 };
    nd698_esam_fields_t fields = make_fields(0x01);
    nd698_result_t result;
    uint16_t response_len = 0;
    uint16_t rn_len = 0;
    uint16_t apdu_len_add = 0;
    unsigned i;

    memset(rn_store, 0xA5, sizeof(rn_store));
    verify_rsp.result = 0;
    result = nd698_esam_verify(&fake_port, NULL, &fields,
                               (nd_mut_span_t){ data, sizeof(data), 0 }, mac,
                               sizeof(mac), rn_store, sizeof(rn_store),
                               &response_len, &rn_len, &apdu_len_add);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_SILENT, result.status);
    TEST_ASSERT_EQUAL_UINT16(0, rn_len);
    TEST_ASSERT_EQUAL_UINT16(0, apdu_len_add);
    for (i = 0; i < sizeof(rn_store); i++) {
        TEST_ASSERT_EQUAL_UINT8(0x00, rn_store[i]);
    }

    memset(rn_store, 0xA5, sizeof(rn_store));
    verify_rsp.result = -1;
    result = nd698_esam_verify(&fake_port, NULL, &fields,
                               (nd_mut_span_t){ data, sizeof(data), 0 }, mac,
                               sizeof(mac), rn_store, sizeof(rn_store),
                               &response_len, &rn_len, &apdu_len_add);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_ERROR, result.status);
    TEST_ASSERT_EQUAL_INT(DAR_UNAUTHORIZED, result.dar);
    for (i = 0; i < sizeof(rn_store); i++) {
        TEST_ASSERT_EQUAL_UINT8(0x00, rn_store[i]);
    }
}

static void test_encode_appends_mac_tail(void)
{
    uint8_t apdu[32] = { 'a', 'b', 'c' };
    uint8_t mac[16] = { 0xde, 0xad, 0xbe, 0xef };
    nd698_esam_fields_t fields = make_fields(0x00);
    uint16_t data_len = 0;
    int length;

    encode_rsp.result = 1;
    encode_rsp.out_len = 3;
    encode_rsp.mac_len = 4;
    length = nd698_esam_encode(&fake_port, NULL,
                               (nd_mut_span_t){ apdu, sizeof(apdu), 3 },
                               &fields, (nd_span_t){ NULL, 0 }, mac,
                               sizeof(mac), &data_len);
    TEST_ASSERT_EQUAL_INT(10, length);
    TEST_ASSERT_EQUAL_UINT16(3, data_len);
    TEST_ASSERT_EQUAL_UINT8('c', apdu[2]);
    TEST_ASSERT_EQUAL_UINT8(0x01, apdu[3]);
    TEST_ASSERT_EQUAL_UINT8(0x00, apdu[4]);
    TEST_ASSERT_EQUAL_UINT8(0x04, apdu[5]);
    TEST_ASSERT_EQUAL_UINT8(0xde, apdu[6]);
    TEST_ASSERT_EQUAL_UINT8(0xef, apdu[9]);
    TEST_ASSERT_EQUAL_UINT8(1, seen_encode.from_terminal);
}

static void test_encode_appends_empty_tail(void)
{
    uint8_t apdu[8] = { 'x', 'y' };
    uint8_t mac[16] = { 0 };
    nd698_esam_fields_t fields = make_fields(0x01);
    uint16_t data_len = 0;
    int length;

    encode_rsp.result = 1;
    encode_rsp.out_len = 2;
    encode_rsp.mac_len = 0;
    length = nd698_esam_encode(&fake_port, NULL,
                               (nd_mut_span_t){ apdu, sizeof(apdu), 2 },
                               &fields, (nd_span_t){ NULL, 0 }, mac,
                               sizeof(mac), &data_len);
    TEST_ASSERT_EQUAL_INT(3, length);
    TEST_ASSERT_EQUAL_UINT16(2, data_len);
    TEST_ASSERT_EQUAL_UINT8(0x00, apdu[2]);
}

static void test_encode_rejects_tail_overflow(void)
{
    uint8_t apdu[8] = { 'x' };
    uint8_t mac[16] = { 0 };
    nd698_esam_fields_t fields = make_fields(0x00);
    uint16_t data_len = 0;

    encode_rsp.result = 1;
    encode_rsp.out_len = 1;
    encode_rsp.mac_len = 4;
    TEST_ASSERT_EQUAL_INT(
        -1, nd698_esam_encode(&fake_port, NULL,
                              (nd_mut_span_t){ apdu, 6, 1 }, &fields,
                              (nd_span_t){ NULL, 0 }, mac, sizeof(mac),
                              &data_len));
}

static void test_encode_rejects_port_failure(void)
{
    uint8_t apdu[8] = { 'x' };
    uint8_t mac[16] = { 0 };
    nd698_esam_fields_t fields = make_fields(0x00);
    uint16_t data_len = 0;

    encode_rsp.result = -1;
    TEST_ASSERT_EQUAL_INT(
        -1, nd698_esam_encode(&fake_port, NULL,
                              (nd_mut_span_t){ apdu, sizeof(apdu), 1 },
                              &fields, (nd_span_t){ NULL, 0 }, mac,
                              sizeof(mac), &data_len));
}

static void test_verify_null_port_wipes_rn_store(void)
{
    uint8_t data[4] = { 0 };
    uint8_t mac[16] = { 0 };
    uint8_t rn_store[64];
    nd698_esam_fields_t fields = make_fields(0x01);
    nd698_result_t result;
    uint16_t response_len = 0;
    uint16_t rn_len = 0;
    uint16_t apdu_len_add = 0;
    unsigned i;

    memset(rn_store, 0xA5, sizeof(rn_store));
    result = nd698_esam_verify(NULL, NULL, &fields,
                               (nd_mut_span_t){ data, sizeof(data), 0 }, mac,
                               sizeof(mac), rn_store, sizeof(rn_store),
                               &response_len, &rn_len, &apdu_len_add);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_ERROR, result.status);
    for (i = 0; i < sizeof(rn_store); i++) {
        TEST_ASSERT_EQUAL_UINT8(0x00, rn_store[i]);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parse_sid_mac_fields);
    RUN_TEST(test_parse_rn_field);
    RUN_TEST(test_parse_rn_mac_fields);
    RUN_TEST(test_parse_sid_field);
    RUN_TEST(test_parse_rejects_truncated_octet);
    RUN_TEST(test_parse_rejects_short_sid);
    RUN_TEST(test_verify_forwards_request_and_length);
    RUN_TEST(test_verify_maps_silent_and_error);
    RUN_TEST(test_verify_null_port_wipes_rn_store);
    RUN_TEST(test_encode_appends_mac_tail);
    RUN_TEST(test_encode_appends_empty_tail);
    RUN_TEST(test_encode_rejects_tail_overflow);
    RUN_TEST(test_encode_rejects_port_failure);
    return UNITY_END();
}
