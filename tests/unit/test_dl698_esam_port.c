#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/fr_698_esam.h"
#include "components/protocol/dl698/nd698_types.h"
#include "domains/common/status.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/security/dl698_esam_port.h"

/* Linker fakes for the product chip layer and the meter-base view. */

static struct esam_698_input_t seen_input;
static int chip_calls;
static int chip_status;
static uint8_t chip_data[64];
static uint16_t chip_data_len;
static uint8_t chip_mac[4];
static int report_check_result;
static int report_check_calls;
static uint8_t report_random[12];
static uint8_t chip_abnormal;
static stategrid_context_t context;
static struct mbase_control_block_t block;
static uint8_t cache[cache_max];

int fr_698_handle_esam(void *instance, struct esam_698_input_t *input,
                       struct esam_698_output_t *output)
{
    (void)instance;
    seen_input = *input;
    chip_calls++;
    if (chip_status != 0x9000) {
        output->esam_err_no = chip_status;
        return -1;
    }
    output->esam_err_no = 0x9000;
    if ((output->data != NULL) && (chip_data_len != 0u)) {
        uint16_t length = chip_data_len;

        if (length > output->data_len) {
            length = output->data_len;
        }
        memcpy(output->data, chip_data, length);
        output->data_len = length;
    }
    if ((output->MAC_data != NULL)
        && (input->verification_choice == 2u)) {
        memcpy(output->MAC_data, chip_mac, 4);
        output->MAC_len = 4;
    }
    return 0;
}

int check_upreport_esam_rn_mac(void *instance,
                               struct esam_698_input_t *input,
                               struct esam_698_output_t *output)
{
    (void)instance;
    (void)output;
    report_check_calls++;
    seen_input = *input;
    return report_check_result;
}

static uint16_t last_report_len;

uint8_t get_upreport_esam_rn_mac(void *instance, uint8_t *apdu,
                                 uint16_t apdu_len, uint8_t *dst)
{
    (void)instance;
    (void)apdu;
    last_report_len = apdu_len;
    memset(dst, 0x5A, 16);
    return 0;
}

uint8_t *nd_mb_report_random_data_ptr(void *instance)
{
    (void)instance;
    return report_random;
}

uint8_t *nd_mb_esam_chip_abnormal_ptr(void *instance)
{
    (void)instance;
    return &chip_abnormal;
}

void setUp(void)
{
    memset(&context, 0, sizeof(context));
    memset(&block, 0, sizeof(block));
    context.mbase = &block;
    memset(&seen_input, 0, sizeof(seen_input));
    memset(chip_data, 0, sizeof(chip_data));
    memset(chip_mac, 0, sizeof(chip_mac));
    memset(report_random, 0, sizeof(report_random));
    context.apdu_cache = cache;
    chip_calls = 0;
    chip_status = 0x9000;
    chip_data_len = 0;
    report_check_result = 1;
    report_check_calls = 0;
    last_report_len = 0;
    chip_abnormal = ND_STATUS_RESET;
}

void tearDown(void)
{
}

static nd_dl698_esam_ctx_t esam_ctx(void)
{
    nd_dl698_esam_ctx_t esam;

    esam.instance = &context;
    return esam;
}

static void make_request(nd_dl698_esam_verify_req_t *req, uint8_t choice)
{
    memset(req, 0, sizeof(*req));
    req->choice = choice;
    req->security_choice = 1;
    req->from_terminal = 0;
    req->sid = 0x01020304u;
    req->out = chip_data; /* caller-owned output region */
    req->capacity = sizeof(chip_data);
    req->mac_out = chip_mac;
    req->mac_capacity = sizeof(chip_mac);
}

static const nd_dl698_esam_port_t *port(void)
{
    return dl698_esam_port();
}

static void verify(const nd_dl698_esam_verify_req_t *req,
                   nd_dl698_esam_verify_rsp_t *rsp)
{
    nd_dl698_esam_ctx_t esam = esam_ctx();

    memset(rsp, 0, sizeof(*rsp));
    TEST_ASSERT_EQUAL_INT(0, port()->verify(&esam, req, rsp));
}

static void test_sid_mac_verifies_through_the_chip(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;
    const uint8_t attach[2] = { 1, 2 };
    const uint8_t mac[4] = { 9, 8, 7, 6 };

    chip_data[0] = 0x85;
    chip_data[1] = 0x01;
    chip_data_len = 2;
    make_request(&req, ND_DL698_ESAM_SID_MAC);
    req.attach = attach;
    req.attach_len = sizeof(attach);
    req.attach_encoded_len = 3;
    req.mac = mac;
    req.mac_len = sizeof(mac);
    req.mac_encoded_len = 5;

    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(2, rsp.out_len);
    TEST_ASSERT_EQUAL_UINT16(4u + 3u + 5u, rsp.apdu_len_add);
    TEST_ASSERT_EQUAL_INT(1, chip_calls);
    TEST_ASSERT_EQUAL_UINT8(1, seen_input.cmd_type);
    TEST_ASSERT_EQUAL_UINT32(0x01020304u, seen_input.sid_id);
    TEST_ASSERT_EQUAL_UINT16(2, seen_input.AttachData_len);
    TEST_ASSERT_EQUAL_PTR(attach, seen_input.AttachData);
    TEST_ASSERT_EQUAL_UINT8(4, seen_input.MAC_len);
    TEST_ASSERT_EQUAL_PTR(mac, seen_input.MAC_data);
    TEST_ASSERT_EQUAL_UINT8(0x85, chip_data[0]);
}

static void test_sid_mac_rejects_chip_failure(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;

    make_request(&req, ND_DL698_ESAM_SID_MAC);
    chip_status = 0x6985;
    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(-1, rsp.result);
}

static void test_sid_verifies_through_the_chip(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;

    chip_data[0] = 0x85;
    chip_data_len = 1;
    make_request(&req, ND_DL698_ESAM_SID);
    req.attach_encoded_len = 1;

    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(5, rsp.apdu_len_add);
    TEST_ASSERT_EQUAL_UINT8(4, seen_input.cmd_type);
    TEST_ASSERT_EQUAL_UINT8(0, seen_input.MAC_len);

    chip_status = 0x6985;
    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(-1, rsp.result);
}

static void test_rn_stores_the_nonce_without_a_chip_call(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;
    uint8_t rn[16];
    uint8_t store[64];
    unsigned i;

    for (i = 0; i < sizeof(rn); i++) {
        rn[i] = (uint8_t)i;
    }
    make_request(&req, ND_DL698_ESAM_RN);
    req.rn = rn;
    req.rn_len = sizeof(rn);
    req.rn_encoded_len = 17;
    req.rn_store = store;
    req.rn_store_capacity = sizeof(store);

    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(16, rsp.rn_len);
    TEST_ASSERT_EQUAL_UINT16(17, rsp.apdu_len_add);
    TEST_ASSERT_EQUAL_INT(0, chip_calls);
    TEST_ASSERT_EQUAL_INT(0, report_check_calls);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(rn, store, sizeof(rn));
}

static void test_rn_clamps_the_store_to_its_capacity(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;
    uint8_t rn[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    uint8_t store[4] = { 0 };

    make_request(&req, ND_DL698_ESAM_RN);
    req.rn = rn;
    req.rn_len = sizeof(rn);
    req.rn_store = store;
    req.rn_store_capacity = sizeof(store);

    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(4, rsp.rn_len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(rn, store, 4);
}

static void test_report_ack_verifies_and_fails_silently(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;
    uint8_t rn[16] = { 0 };

    make_request(&req, ND_DL698_ESAM_RN);
    req.report_response = 1;
    req.rn = rn;
    req.rn_len = sizeof(rn);
    req.rn_store = cache;
    req.rn_store_capacity = 64;

    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_INT(1, report_check_calls);
    TEST_ASSERT_EQUAL_UINT16(16, seen_input.RN_Data_len);
    TEST_ASSERT_EQUAL_UINT8(4, seen_input.MAC_len);
    TEST_ASSERT_EQUAL_PTR(rn + 1, seen_input.MAC_data);

    report_check_result = -1;
    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(0, rsp.result); /* silent, not an error */

    /* An abnormal chip is not an ack: the failed check stays failed. */
    nd_mbase_esam_chip_abnormal(&block) = ND_STATUS_SET;
    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(0, rsp.result);
}

static void test_rn_mac_compares_the_chip_mac(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;
    uint8_t rn[16] = { 1 };
    uint8_t mac[4] = { 0xAA, 0xBB, 0xCC, 0xDD };

    chip_mac[0] = 0xAA;
    chip_mac[1] = 0xBB;
    chip_mac[2] = 0xCC;
    chip_mac[3] = 0xDD;
    make_request(&req, ND_DL698_ESAM_RN_MAC);
    req.security_choice = 0;
    req.rn = rn;
    req.rn_len = sizeof(rn);
    req.rn_encoded_len = 17;
    req.mac = mac;
    req.mac_len = sizeof(mac);
    req.mac_encoded_len = 5;
    req.rn_store = cache;
    req.rn_store_capacity = 64;

    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(0, rsp.out_len);
    TEST_ASSERT_EQUAL_UINT8(4, rsp.mac_len);
    TEST_ASSERT_EQUAL_UINT16(17u + 5u, rsp.apdu_len_add);
    TEST_ASSERT_EQUAL_UINT8(3, seen_input.cmd_type);
    TEST_ASSERT_EQUAL_UINT16(16, seen_input.RN_Data_len);

    mac[3] = 0x00;
    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(-1, rsp.result);
    /* The failed compare must not leave the chip MAC in the caller buffer. */
    TEST_ASSERT_EACH_EQUAL_UINT8(0x00, chip_mac, sizeof(chip_mac));
}

static void test_rn_mac_rejects_first_byte_and_length_mismatch(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;
    uint8_t rn[16] = { 1 };
    uint8_t mac[4] = { 0x00, 0xBB, 0xCC, 0xDD };

    chip_mac[0] = 0xAA;
    chip_mac[1] = 0xBB;
    chip_mac[2] = 0xCC;
    chip_mac[3] = 0xDD;
    make_request(&req, ND_DL698_ESAM_RN_MAC);
    req.security_choice = 0;
    req.rn = rn;
    req.rn_len = sizeof(rn);
    req.rn_encoded_len = 17;
    req.mac = mac;
    req.mac_len = sizeof(mac);
    req.mac_encoded_len = 5;
    req.rn_store = cache;
    req.rn_store_capacity = 64;

    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(-1, rsp.result);
    TEST_ASSERT_EACH_EQUAL_UINT8(0x00, chip_mac, sizeof(chip_mac));

    mac[0] = 0xAA;
    memcpy(chip_mac, mac, sizeof(mac));
    req.mac_len = 3;
    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(-1, rsp.result);
    TEST_ASSERT_EACH_EQUAL_UINT8(0x00, chip_mac, sizeof(chip_mac));
}

static void test_rn_mac_ciphertext_returns_the_plaintext(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;
    uint8_t rn[16] = { 1 };
    uint8_t mac[4] = { 0xAA, 0xBB, 0xCC, 0xDD };
    uint8_t out[8] = { 0 };

    chip_data[0] = 0x85;
    chip_data[1] = 0x01;
    chip_data_len = 2;
    chip_mac[0] = 0xAA;
    chip_mac[1] = 0xBB;
    chip_mac[2] = 0xCC;
    chip_mac[3] = 0xDD;
    make_request(&req, ND_DL698_ESAM_RN_MAC);
    req.security_choice = 1;
    req.rn = rn;
    req.rn_len = sizeof(rn);
    req.mac = mac;
    req.mac_len = sizeof(mac);
    req.out = out;
    req.capacity = sizeof(out);
    req.rn_store = cache;
    req.rn_store_capacity = 64;

    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(2, rsp.out_len);
    TEST_ASSERT_EQUAL_UINT8(0x85, out[0]);
}

static void test_tampered_ciphertext_is_rejected_and_wiped(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;
    uint8_t rn[16] = { 1 };
    uint8_t cipher[2] = { 0x10, 0x20 };
    uint8_t mac[4] = { 0xAA, 0xBB, 0xCC, 0xDD };
    uint8_t out[8];
    unsigned i;

    chip_data[0] = 0x85;
    chip_data[1] = 0x01;
    chip_data_len = 2;
    memcpy(chip_mac, mac, sizeof(mac));
    make_request(&req, ND_DL698_ESAM_RN_MAC);
    req.security_choice = 1;
    req.data = cipher;
    req.data_len = sizeof(cipher);
    req.rn = rn;
    req.rn_len = sizeof(rn);
    req.mac = mac;
    req.mac_len = sizeof(mac);
    req.out = out;
    req.capacity = sizeof(out);
    req.rn_store = cache;
    req.rn_store_capacity = 64;

    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT8(0x85, out[0]);

    /* A flipped ciphertext byte makes the chip compute a different MAC. */
    cipher[0] ^= 0xFF;
    chip_mac[0] ^= 0xFF;
    memset(out, 0xA5, sizeof(out));
    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(-1, rsp.result);
    for (i = 0; i < sizeof(out); i++) {
        TEST_ASSERT_EQUAL_UINT8(0x00, out[i]);
    }
}

static void test_rn_mac_chip_failure_wipes_the_output(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;
    uint8_t rn[16] = { 1 };
    uint8_t mac[4] = { 0 };
    uint8_t out[8];
    unsigned i;

    make_request(&req, ND_DL698_ESAM_RN_MAC);
    req.security_choice = 1;
    req.rn = rn;
    req.rn_len = sizeof(rn);
    req.mac = mac;
    req.mac_len = sizeof(mac);
    req.out = out;
    req.capacity = sizeof(out);
    req.rn_store = cache;
    req.rn_store_capacity = 64;
    memset(out, 0xA5, sizeof(out));
    chip_status = 0x6985;

    verify(&req, &rsp);
    TEST_ASSERT_EQUAL_INT(-1, rsp.result);
    for (i = 0; i < sizeof(out); i++) {
        TEST_ASSERT_EQUAL_UINT8(0x00, out[i]);
    }
}

static void test_rejects_arguments_it_cannot_serve(void)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;

    make_request(&req, ND_DL698_ESAM_RN_MAC);
    req.mac_out = NULL;
    TEST_ASSERT_EQUAL_INT(-1, port()->verify(NULL, &req, &rsp));

    req.mac_out = chip_mac;
    req.choice = 4;
    TEST_ASSERT_EQUAL_INT(-1, port()->verify(&(nd_dl698_esam_ctx_t){ &context },
                                             &req, &rsp));

    make_request(&req, ND_DL698_ESAM_SID_MAC);
    req.out = NULL;
    req.capacity = 0;
    TEST_ASSERT_EQUAL_INT(-1, port()->verify(&(nd_dl698_esam_ctx_t){ &context },
                                             &req, &rsp));
}

static void test_report_sign_writes_only_the_four_mac_bytes(void)
{
    nd_dl698_esam_sign_req_t req;
    nd_dl698_esam_sign_rsp_t rsp;
    nd_dl698_esam_ctx_t esam = esam_ctx();
    uint8_t out[8] = { 0 };

    memset(&req, 0, sizeof(req));
    req.data = (const uint8_t *)"abc";
    req.data_len = 3;
    req.mac_out = out;
    req.mac_capacity = sizeof(out);
    memset(&rsp, 0, sizeof(rsp));
    TEST_ASSERT_EQUAL_INT(0, port()->report_sign(&esam, &req, &rsp));
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(4, rsp.mac_len);
    TEST_ASSERT_EQUAL_UINT8(0x5A, out[0]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[4]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[7]);
    TEST_ASSERT_EQUAL_UINT16(3, last_report_len);

    /* The report body is not truncated to eight bits. */
    req.data_len = 300;
    TEST_ASSERT_EQUAL_INT(0, port()->report_sign(&esam, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT16(300, last_report_len);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_sid_mac_verifies_through_the_chip);
    RUN_TEST(test_sid_mac_rejects_chip_failure);
    RUN_TEST(test_sid_verifies_through_the_chip);
    RUN_TEST(test_rn_stores_the_nonce_without_a_chip_call);
    RUN_TEST(test_rn_clamps_the_store_to_its_capacity);
    RUN_TEST(test_report_ack_verifies_and_fails_silently);
    RUN_TEST(test_rn_mac_compares_the_chip_mac);
    RUN_TEST(test_rn_mac_rejects_first_byte_and_length_mismatch);
    RUN_TEST(test_rn_mac_ciphertext_returns_the_plaintext);
    RUN_TEST(test_tampered_ciphertext_is_rejected_and_wiped);
    RUN_TEST(test_rn_mac_chip_failure_wipes_the_output);
    RUN_TEST(test_rejects_arguments_it_cannot_serve);
    RUN_TEST(test_report_sign_writes_only_the_four_mac_bytes);
    return UNITY_END();
}
