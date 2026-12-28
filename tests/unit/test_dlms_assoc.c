#include "unity.h"

#include <string.h>

#include "components/protocol/dlms/include/nd_cosem_port.h"
#include "components/protocol/dlms/include/nd_dlms_apdu.h"
#include "components/protocol/dlms/include/nd_dlms_assoc.h"
#include "components/protocol/dlms/include/nd_dlms_security.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_dlms.h"

void setUp(void) {}
void tearDown(void) {}

static nd_dlms_aarq_t aarq(uint8_t auth)
{
    return (nd_dlms_aarq_t){
        .client_sap = 16,
        .auth = auth,
        .security_policy = 0,
        .security_suite = 0,
        .max_rx_pdu = 1224,
        .max_tx_pdu = 1224,
        .client_system_title = {0},
    };
}

static void test_none_auth_associates_directly(void)
{
    nd_dlms_security_ctx_t security = {0};
    nd_dlms_assoc_t assoc;
    nd_dlms_aarq_t request = aarq(ND_DLMS_AUTH_NONE);

    TEST_ASSERT_EQUAL_INT(0, nd_dlms_assoc_init(&assoc, &security));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_IDLE, assoc.state);
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_assoc_begin(&assoc, &request));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_ASSOCIATED, assoc.state);
    TEST_ASSERT_TRUE(nd_dlms_assoc_can_access(&assoc, 16));
    TEST_ASSERT_FALSE(nd_dlms_assoc_can_access(&assoc, 1));
}

static void test_hls_waits_for_verification(void)
{
    nd_dlms_security_ctx_t security = {0};
    nd_dlms_assoc_t assoc;
    nd_dlms_aarq_t request = aarq(ND_DLMS_AUTH_HLS_GMAC);

    TEST_ASSERT_EQUAL_INT(0, nd_dlms_assoc_init(&assoc, &security));
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_assoc_begin(&assoc, &request));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_HLS_CHALLENGE, assoc.state);
    TEST_ASSERT_FALSE(nd_dlms_assoc_can_access(&assoc, 16));
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_assoc_hls_verify(&assoc, 1));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_ASSOCIATED, assoc.state);
    TEST_ASSERT_TRUE(nd_dlms_assoc_can_access(&assoc, 16));
}

static void test_hls_rejection_returns_to_idle(void)
{
    nd_dlms_security_ctx_t security = {0};
    nd_dlms_assoc_t assoc;
    nd_dlms_aarq_t request = aarq(ND_DLMS_AUTH_HLS_SHA256);

    TEST_ASSERT_EQUAL_INT(0, nd_dlms_assoc_init(&assoc, &security));
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_assoc_begin(&assoc, &request));
    TEST_ASSERT_EQUAL_INT(-1, nd_dlms_assoc_hls_verify(&assoc, 0));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_IDLE, assoc.state);
}

static void test_release_and_invalid_request(void)
{
    nd_dlms_security_ctx_t security = {0};
    nd_dlms_assoc_t assoc;
    nd_dlms_aarq_t request = aarq(ND_DLMS_AUTH_NONE);

    TEST_ASSERT_EQUAL_INT(0, nd_dlms_assoc_init(&assoc, &security));
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_assoc_begin(&assoc, &request));
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_assoc_release(&assoc));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_RELEASED, assoc.state);
    TEST_ASSERT_FALSE(nd_dlms_assoc_can_access(&assoc, 16));

    request.auth = 99;
    TEST_ASSERT_EQUAL_INT(-1, nd_dlms_assoc_begin(&assoc, &request));
}

static void test_frame_counter_rejects_replay(void)
{
    nd_dlms_security_ctx_t security = {0};

    TEST_ASSERT_EQUAL_INT(0, nd_dlms_security_accept_fc(&security, 0, 0));
    TEST_ASSERT_EQUAL_INT(-1, nd_dlms_security_accept_fc(&security, 0, 0));
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_security_accept_fc(&security, 1, 0));
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_security_accept_fc(&security, 5, 1));
    TEST_ASSERT_EQUAL_INT(-1, nd_dlms_security_accept_fc(&security, 4, 1));
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_security_accept_fc(&security, 6, 0));
}

static void test_tx_counter_increments(void)
{
    nd_dlms_security_ctx_t security = {0};
    uint32_t fc = 0xFFFFu;

    TEST_ASSERT_EQUAL_INT(0, nd_dlms_security_next_tx(&security, &fc));
    TEST_ASSERT_EQUAL_UINT32(0, fc);
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_security_next_tx(&security, &fc));
    TEST_ASSERT_EQUAL_UINT32(1, fc);
    TEST_ASSERT_EQUAL_UINT32(2, security.fc_tx);

    /* The counter stops before 0xFFFFFFFF instead of repeating a nonce. */
    security.fc_tx = UINT32_MAX - 1u;
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_security_next_tx(&security, &fc));
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX - 1u, fc);
    TEST_ASSERT_EQUAL_INT(-1, nd_dlms_security_next_tx(&security, &fc));
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, security.fc_tx);
    TEST_ASSERT_EQUAL_INT(-1, nd_dlms_security_next_tx(&security, &fc));
}

static void test_idis_lls_checks_password(void)
{
    nd_idis_dlms_t dlms;
    nd_dlms_aarq_t request = aarq(ND_DLMS_AUTH_LLS);
    uint8_t pdu[128];
    size_t length = 0;

    nd_idis_dlms_init(&dlms, NULL);
    memcpy(dlms.security.hls_secret, "SECRET_PW", 8);
    request.max_rx_pdu = 512;
    request.max_tx_pdu = 512;
    request.auth_value_len = 8;

    memcpy(request.auth_value, "WRONG_PW", 8);
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_apdu_encode_aarq(&request, pdu, sizeof(pdu),
                                                      &length));
    TEST_ASSERT_EQUAL_INT(ND_ERR_ACCESS_DENIED,
                          nd_idis_dlms_aarq(&dlms, pdu, length, 16));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_IDLE, dlms.assoc.state);
    TEST_ASSERT_EQUAL_UINT8(0, dlms.associated);
    TEST_ASSERT_FALSE(nd_dlms_assoc_can_access(&dlms.assoc, 16));

    memcpy(request.auth_value, "SECRET_PW", 8);
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_apdu_encode_aarq(&request, pdu, sizeof(pdu),
                                                      &length));
    TEST_ASSERT_EQUAL_INT(ND_OK, nd_idis_dlms_aarq(&dlms, pdu, length, 16));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_ASSOCIATED, dlms.assoc.state);
    TEST_ASSERT_EQUAL_UINT8(1, dlms.associated);
    TEST_ASSERT_TRUE(nd_dlms_assoc_can_access(&dlms.assoc, 16));
}

static void test_idis_lls_rejects_short_prefix(void)
{
    nd_idis_dlms_t dlms;
    nd_dlms_aarq_t request = aarq(ND_DLMS_AUTH_LLS);
    uint8_t pdu[128];
    size_t length = 0;
    static const uint8_t prefix_pdu[] = {
        0x60, 0x19,
        0xA1, 0x09, 0x06, 0x07, 0x60, 0x85, 0x74, 0x05, 0x08, 0x01, 0x01,
        0x8B, 0x07, 0x60, 0x85, 0x74, 0x05, 0x08, 0x02, 0x01,
        0xAC, 0x03, 0x80, 0x01, 'S',
    };

    nd_idis_dlms_init(&dlms, NULL);
    memcpy(dlms.security.hls_secret, "SECRET_PW", 8);
    TEST_ASSERT_EQUAL_INT(ND_ERR_ACCESS_DENIED,
                          nd_idis_dlms_aarq(&dlms, prefix_pdu,
                                            sizeof(prefix_pdu), 16));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_IDLE, dlms.assoc.state);
    TEST_ASSERT_EQUAL_UINT8(0, dlms.associated);

    /* A one-byte configured secret must not match an eight-byte value that
     * only carries that byte as a zero-padded prefix either. */
    nd_idis_dlms_init(&dlms, NULL);
    dlms.security.hls_secret[0] = 'S';
    request.max_rx_pdu = 512;
    request.max_tx_pdu = 512;
    request.auth_value_len = 8;
    memset(request.auth_value, 0, sizeof(request.auth_value));
    request.auth_value[0] = 'S';
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_apdu_encode_aarq(&request, pdu, sizeof(pdu),
                                                      &length));
    TEST_ASSERT_EQUAL_INT(ND_ERR_ACCESS_DENIED,
                          nd_idis_dlms_aarq(&dlms, pdu, length, 16));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_IDLE, dlms.assoc.state);
    TEST_ASSERT_EQUAL_UINT8(0, dlms.associated);
}

static void test_idis_hls_failure_stays_unassociated(void)
{
    nd_idis_dlms_t dlms;
    nd_dlms_aarq_t request = aarq(ND_DLMS_AUTH_HLS_GMAC);
    uint8_t pdu[128];
    size_t length = 0;

    nd_idis_dlms_init(&dlms, NULL);
    request.max_rx_pdu = 512;
    request.max_tx_pdu = 512;
    request.auth_value_len = 8;
    memset(request.auth_value, 0xAA, 8);
    TEST_ASSERT_EQUAL_INT(0, nd_dlms_apdu_encode_aarq(&request, pdu, sizeof(pdu),
                                                      &length));
    TEST_ASSERT_EQUAL_INT(ND_OK, nd_idis_dlms_aarq(&dlms, pdu, length, 16));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_HLS_CHALLENGE, dlms.assoc.state);
    TEST_ASSERT_EQUAL_UINT8(0, dlms.associated);

    TEST_ASSERT_EQUAL_INT(ND_ERR_ACCESS_DENIED,
                          nd_idis_dlms_hls_verify(&dlms, 0));
    TEST_ASSERT_EQUAL_INT(ND_DLMS_ASSOC_IDLE, dlms.assoc.state);
    TEST_ASSERT_EQUAL_UINT8(0, dlms.associated);
    TEST_ASSERT_FALSE(nd_dlms_assoc_can_access(&dlms.assoc, 16));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_none_auth_associates_directly);
    RUN_TEST(test_hls_waits_for_verification);
    RUN_TEST(test_hls_rejection_returns_to_idle);
    RUN_TEST(test_release_and_invalid_request);
    RUN_TEST(test_frame_counter_rejects_replay);
    RUN_TEST(test_tx_counter_increments);
    RUN_TEST(test_idis_lls_checks_password);
    RUN_TEST(test_idis_lls_rejects_short_prefix);
    RUN_TEST(test_idis_hls_failure_stays_unassociated);
    return UNITY_END();
}
