/* Adversarial bounds fixtures for the 698 ESAM port.
 *
 * Links the real port (dl698_esam_port.c), the legacy chip layer
 * (fr_698_esam.c, esam_pro.c), the wire layer (nd698_esam.c) and the real ESAM
 * driver. Only the meter status view and the board ESAM device are stubs; the
 * chip bus records the staged payload length so a length escape is visible
 * even before ASan fires.
 */

#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/nd698_esam.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_esam_port.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "components/core/ports/meter_base_queries.h"
#include "domains/common/security/security_mode.h"
#include "infra/drivers/security/esam/esam.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/board/board_esam.h"
#include "targets/metering/stategrid_single/security/dl698_esam_port.h"
#include "components/security/esam/io_type.h"
#include "targets/metering/stategrid_single/security/esam_pro.h"

/* Exactly the product cache size from STG_698_APDU_CACHE_SIZE so ASan
 * polices the boundary of the buffer the port shares with the chip layer. */
static uint8_t apdu_cache[2048];
static uint8_t response[2048];
static uint8_t body[2048];
static uint8_t rn[64];
static uint8_t report_random[12];
static uint8_t chip_abnormal;
static stategrid_context_t context;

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

stategrid_board_state_t *stategrid_context_board(void *instance)
{
    (void)instance;
    return NULL;
}

/* Bus model: records the payload length of the last command and answers every
 * command with status 0x9000 and 16 data bytes. */
static uint8_t tx_buf[64];
static uint16_t tx_len;
static uint8_t rx_buf[64];
static uint16_t rx_len;
static uint16_t rx_pos;
static uint16_t chip_payload_len;

static int bus_transfer(void *ctx, uint8_t tx, uint8_t *rx)
{
    (void)ctx;
    if (rx == NULL) {
        if (tx_len < sizeof(tx_buf)) {
            tx_buf[tx_len++] = tx;
        }
        return 0;
    }
    *rx = (rx_pos < rx_len) ? rx_buf[rx_pos] : 0;
    if (rx_pos < rx_len) {
        rx_pos++;
    }
    return 0;
}

static void bus_cs(void *ctx, int high)
{
    (void)ctx;
    if (!high) {
        tx_len = 0;
        rx_pos = 0;
        return;
    }
    if (tx_len >= 8u) {
        uint16_t payload = (uint16_t)(((uint16_t)tx_buf[5] << 8) | tx_buf[6]);
        uint8_t lrc;
        uint16_t i;

        chip_payload_len = payload;
        rx_buf[0] = 0x55;
        rx_buf[1] = 0x90;
        rx_buf[2] = 0x00;
        rx_buf[3] = 0x00;
        rx_buf[4] = 0x10;
        lrc = (uint8_t)(rx_buf[1] ^ rx_buf[2] ^ rx_buf[3] ^ rx_buf[4]);
        for (i = 0; i < 16u; i++) {
            rx_buf[5 + i] = (uint8_t)(0x40u + i);
            lrc = (uint8_t)(lrc ^ rx_buf[5 + i]);
        }
        rx_buf[21] = (uint8_t)~lrc;
        rx_len = 22;
        rx_pos = 0;
    }
    tx_len = 0;
}

static void bus_power(void *ctx, int on)
{
    (void)ctx;
    (void)on;
}

static void bus_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    (void)us;
}

static nd_esam_storage_t esam_storage;

nd_esam_t *board_esam(stategrid_board_state_t *state)
{
    static const nd_esam_config_t config = {
        .bus = { NULL, bus_transfer, bus_cs, bus_power, bus_delay },
    };

    (void)state;
    return nd_esam_init(&esam_storage, &config);
}

uint8_t nd_meter_status_esam_power(void *ctx)
{
    (void)ctx;
    return 1;
}

void nd_meter_status_esam_power_set(void *ctx, uint8_t on,
                                    uint16_t close_delay)
{
    (void)ctx;
    (void)on;
    (void)close_delay;
}

void mac_err_cnt_add(void *instance)
{
    (void)instance;
}

void nd_meter_status_esam_close_delay_set(void *ctx, uint16_t close_delay)
{
    (void)ctx;
    (void)close_delay;
}

void setUp(void)
{
    memset(&context, 0, sizeof(context));
    memset(apdu_cache, 0, sizeof(apdu_cache));
    memset(response, 0, sizeof(response));
    memset(body, 0, sizeof(body));
    memset(rn, 0, sizeof(rn));
    context.apdu_cache = apdu_cache;
    tx_len = 0;
    rx_len = 0;
    rx_pos = 0;
    chip_payload_len = 0;
}

void tearDown(void)
{
}

static void verify_sid_request(uint8_t choice, const uint8_t *attach,
                               uint16_t attach_len, uint8_t *out_mac)
{
    nd_dl698_esam_ctx_t esam;
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;

    esam.instance = &context;
    memset(&req, 0, sizeof(req));
    req.choice = choice;
    req.security_choice = 0;
    req.sid = 0x01020304u;
    req.attach = attach;
    req.attach_len = attach_len;
    req.attach_encoded_len = (uint16_t)(attach_len + 1u);
    req.data = body;
    req.data_len = 8;
    req.out = response;
    req.capacity = sizeof(response);
    if (choice == ND_DL698_ESAM_SID_MAC) {
        req.mac = out_mac;
        req.mac_len = 4;
        req.mac_encoded_len = 5;
    }
    memset(&rsp, 0, sizeof(rsp));
    TEST_ASSERT_EQUAL_INT(0, dl698_esam_port()->verify(&esam, &req, &rsp));
    TEST_ASSERT_EQUAL_INT(-1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(0, chip_payload_len);
}

/* F1/P1: an AttachData prefix of FF FF must not become a 65535-byte transceive
 * from the 2048-byte cache. */
static void test_attach_declared_length_cannot_exceed_staged_bytes(void)
{
    uint8_t attach_ff[2] = { 0xFF, 0xFF };
    uint8_t mac[4] = { 0 };

    verify_sid_request(ND_DL698_ESAM_SID_MAC, attach_ff, sizeof(attach_ff),
                       mac);
    verify_sid_request(ND_DL698_ESAM_SID, attach_ff, sizeof(attach_ff), NULL);
}

static void test_attach_declared_length_within_staged_bytes_is_accepted(void)
{
    uint8_t attach_ok[2] = { 0x00, 0x0C }; /* 8 data + 4 MAC */
    uint8_t mac[4] = { 0 };
    nd_dl698_esam_ctx_t esam;
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;

    esam.instance = &context;
    memset(&req, 0, sizeof(req));
    req.choice = ND_DL698_ESAM_SID_MAC;
    req.security_choice = 0;
    req.sid = 0x01020304u;
    req.attach = attach_ok;
    req.attach_len = sizeof(attach_ok);
    req.attach_encoded_len = 3;
    req.data = body;
    req.data_len = 8;
    req.mac = mac;
    req.mac_len = sizeof(mac);
    req.mac_encoded_len = 5;
    req.out = response;
    req.capacity = sizeof(response);
    memset(&rsp, 0, sizeof(rsp));
    TEST_ASSERT_EQUAL_INT(0, dl698_esam_port()->verify(&esam, &req, &rsp));
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(12, chip_payload_len);
}

static void encode_request(uint8_t verification, uint16_t data_len,
                           uint16_t rn_len, uint8_t from_terminal)
{
    nd_dl698_esam_ctx_t esam;
    nd_dl698_esam_encode_req_t req;
    nd_dl698_esam_encode_rsp_t rsp;
    uint8_t mac[4] = { 0 };

    esam.instance = &context;
    memset(&req, 0, sizeof(req));
    req.security_choice = 0;
    req.verification_choice = verification;
    req.from_terminal = from_terminal;
    req.data = body;
    req.data_len = data_len;
    req.rn = rn;
    req.rn_len = rn_len;
    req.out = response;
    req.capacity = sizeof(response);
    req.mac_out = mac;
    req.mac_capacity = sizeof(mac);
    memset(&rsp, 0, sizeof(rsp));
    TEST_ASSERT_EQUAL_INT(-1, dl698_esam_port()->encode(&esam, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT16(0, chip_payload_len);
}

/* F2: RN plus body must fit the 2048-byte staging cache. */
static void test_encode_rejects_rn_plus_body_beyond_the_cache(void)
{
    memset(rn, 0xA5, sizeof(rn));
    encode_request(ND_SECURITY_AUTH_RN, (uint16_t)(sizeof(body) - 3), 16, 1);
}

/* F3: the terminal SID_MAC header injection needs six bytes after the body. */
static void test_encode_rejects_terminal_sid_mac_header_overflow(void)
{
    encode_request(ND_SECURITY_AUTH_SID_MAC, sizeof(body), 0, 1);
    encode_request(ND_SECURITY_AUTH_SID_MAC, 2043, 0, 1);
}

static void test_encode_accepts_the_exact_terminal_header_boundary(void)
{
    nd_dl698_esam_ctx_t esam;
    nd_dl698_esam_encode_req_t req;
    nd_dl698_esam_encode_rsp_t rsp;
    uint8_t mac[4] = { 0 };

    esam.instance = &context;
    memset(&req, 0, sizeof(req));
    req.security_choice = 0;
    req.verification_choice = ND_SECURITY_AUTH_SID_MAC;
    req.from_terminal = 1;
    req.data = body;
    req.data_len = 2042; /* + 6 header bytes == cache size */
    req.out = response;
    req.capacity = sizeof(response);
    req.mac_out = mac;
    req.mac_capacity = sizeof(mac);
    memset(&rsp, 0, sizeof(rsp));
    TEST_ASSERT_EQUAL_INT(0, dl698_esam_port()->encode(&esam, &req, &rsp));
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(2048, chip_payload_len);
}

/* F2/F3 through the protocol entry point: the response span is the APDU
 * length handed to nd698_esam_encode. */
static void component_encode(uint8_t raw_verification, uint16_t len)
{
    nd_dl698_esam_ctx_t esam;
    nd698_esam_fields_t fields;
    nd_span_t rn_span;
    uint8_t mac[4] = { 0 };
    uint16_t protected_len = 0;

    memset(rn, 0x5A, sizeof(rn));
    esam.instance = &context;
    memset(&fields, 0, sizeof(fields));
    fields.raw_security_choice = 0;
    fields.raw_verification = raw_verification;
    fields.from_terminal = 1;
    rn_span = (nd_span_t){ rn, 16 };
    TEST_ASSERT_EQUAL_INT(
        -1, nd698_esam_encode(dl698_esam_port(), &esam,
                              (nd_mut_span_t){ response, sizeof(response), len },
                              &fields, rn_span, mac, sizeof(mac),
                              &protected_len));
    TEST_ASSERT_EQUAL_UINT16(0, chip_payload_len);
}

static void test_component_encode_rejects_oversize_sid_mac(void)
{
    component_encode(ND_SECURITY_AUTH_SID_MAC, 2045);
}

static void test_component_encode_rejects_oversize_rn(void)
{
    component_encode(ND_SECURITY_AUTH_RN, 2045);
}

/* F4: the report body is signed in full, not truncated to eight bits. */
static void test_report_sign_uses_the_full_body_length(void)
{
    nd_dl698_esam_ctx_t esam;
    nd_dl698_esam_sign_req_t req;
    nd_dl698_esam_sign_rsp_t rsp;
    uint8_t mac[4] = { 0 };

    esam.instance = &context;
    memset(&req, 0, sizeof(req));
    memset(&rsp, 0, sizeof(rsp));
    memset(body, 0x33, 300);
    req.data = body;
    req.data_len = 300;
    req.mac_out = mac;
    req.mac_capacity = sizeof(mac);
    TEST_ASSERT_EQUAL_INT(0, dl698_esam_port()->report_sign(&esam, &req, &rsp));
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(300, chip_payload_len);
}

static void test_small_encode_still_reaches_the_chip(void)
{
    nd_dl698_esam_ctx_t esam;
    nd_dl698_esam_encode_req_t req;
    nd_dl698_esam_encode_rsp_t rsp;
    uint8_t mac[4] = { 0 };

    esam.instance = &context;
    memset(&req, 0, sizeof(req));
    memset(body, 0x11, 16);
    req.security_choice = 0;
    req.verification_choice = ND_SECURITY_AUTH_SID_MAC;
    req.from_terminal = 0;
    req.data = body;
    req.data_len = 16;
    req.out = response;
    req.capacity = sizeof(response);
    req.mac_out = mac;
    req.mac_capacity = sizeof(mac);
    memset(&rsp, 0, sizeof(rsp));
    TEST_ASSERT_EQUAL_INT(0, dl698_esam_port()->encode(&esam, &req, &rsp));
    TEST_ASSERT_EQUAL_INT(1, rsp.result);
    TEST_ASSERT_EQUAL_UINT16(16, chip_payload_len);
}


/* F5: a truncated 698 key-update ACTION body must fail closed instead of
 * walking offsets past the APDU. */
static void test_key_update_truncated_frames_fail_closed(void)
{
    uint8_t len_only[1] = { 0x02 };
    uint8_t short_data[2] = { 0x02, 0xAA };
    uint8_t short_sid[6] = { 0x02, 0xAA, 0xBB, 0x80, 0x01, 0x02 };
    uint8_t attach_over[10] = {
        0x02, 0xAA, 0xBB, 0x80, 0x01, 0x02, 0x03, 0x04, 0xFE, 0x00
    };
    uint8_t mac_cut[10] = {
        0x02, 0xAA, 0xBB, 0x80, 0x01, 0x02, 0x03, 0x04, 0x00, 0x80
    };

    TEST_ASSERT_EQUAL_INT(-1, esam_key_updata(&context, NULL, 0));
    TEST_ASSERT_EQUAL_INT(-1, esam_key_updata(&context, len_only,
                                              sizeof(len_only)));
    TEST_ASSERT_EQUAL_INT(-1, esam_key_updata(&context, short_data,
                                              sizeof(short_data)));
    TEST_ASSERT_EQUAL_INT(-1, esam_key_updata(&context, short_sid,
                                              sizeof(short_sid)));
    TEST_ASSERT_EQUAL_INT(-1, esam_key_updata(&context, attach_over,
                                              sizeof(attach_over)));
    TEST_ASSERT_EQUAL_INT(-1, esam_key_updata(&context, mac_cut,
                                              sizeof(mac_cut)));
    TEST_ASSERT_EQUAL_UINT16(0, tx_len);
    TEST_ASSERT_EQUAL_UINT16(0, chip_payload_len);
}

static void test_key_update_well_formed_frame_reaches_the_chip(void)
{
    uint8_t frame[32] = {
        0x02, 0xAA, 0xBB,                   /* 2-byte key blob */
        0x80, 0x01, 0x02, 0x03, 0x04,       /* SID tag + 4 bytes */
        0x00,                               /* empty AttachData */
        0x80, 0x00, 0x00, 0x00, 0x00        /* MAC tag + 4 bytes */
    };

    TEST_ASSERT_EQUAL_INT(14, esam_key_updata(&context, frame, sizeof(frame)));
    TEST_ASSERT_TRUE(chip_payload_len > 0);
}

/* F8: the dispersion factor and RN are staged back to back; the RN must not
 * clobber the factor and no stale cache byte may reach the chip. */
static void test_software_check_stages_dispersion_then_rn(void)
{
    uint8_t key[8];
    uint8_t random[16];
    uint8_t data[4] = { 0x11, 0x22, 0x33, 0x44 };
    uint8_t out[16];
    uint16_t i;
    uint16_t length;

    memset(key, 0xAA, sizeof(key));
    memset(random, 0xBB, sizeof(random));
    memset(out, 0, sizeof(out));
    memset(apdu_cache, 0xDD, sizeof(apdu_cache));
    length = software_esam_check(&context, key, random, data, 0x0A,
                                 sizeof(data), out);
    TEST_ASSERT_TRUE(length > 0);
    TEST_ASSERT_EQUAL_UINT16(28, chip_payload_len); /* 8 + 16 + 4 */
    for (i = 0; i < 8u; i++) {
        TEST_ASSERT_EQUAL_HEX8(0xAA, tx_buf[7 + i]);
    }
    for (i = 0; i < 16u; i++) {
        TEST_ASSERT_EQUAL_HEX8(0xBB, tx_buf[7 + 8 + i]);
    }
    for (i = 0; i < 4u; i++) {
        TEST_ASSERT_EQUAL_HEX8(data[i], tx_buf[7 + 24 + i]);
    }
}

/* F7: a power-off wipes the shared APDU cache even when the legacy caller
 * passes no staging buffer. */
static void test_power_off_wipes_the_shared_cache(void)
{
    struct esam_698_data_t param = {0};

    memset(apdu_cache, 0x99, sizeof(apdu_cache));
    TEST_ASSERT_EQUAL_INT(0, esam_pro_handle(&context, 0,
                                             esam_type_poweroff_cmd,
                                             (void *)&param));
    for (size_t i = 0; i < 32u; i++) {
        TEST_ASSERT_EQUAL_HEX8(0x00, apdu_cache[i]);
    }
}

int main(void)

{
    UNITY_BEGIN();
    RUN_TEST(test_attach_declared_length_cannot_exceed_staged_bytes);
    RUN_TEST(test_attach_declared_length_within_staged_bytes_is_accepted);
    RUN_TEST(test_encode_rejects_rn_plus_body_beyond_the_cache);
    RUN_TEST(test_encode_rejects_terminal_sid_mac_header_overflow);
    RUN_TEST(test_encode_accepts_the_exact_terminal_header_boundary);
    RUN_TEST(test_component_encode_rejects_oversize_sid_mac);
    RUN_TEST(test_component_encode_rejects_oversize_rn);
    RUN_TEST(test_report_sign_uses_the_full_body_length);
    RUN_TEST(test_small_encode_still_reaches_the_chip);
    RUN_TEST(test_key_update_truncated_frames_fail_closed);
    RUN_TEST(test_key_update_well_formed_frame_reaches_the_chip);
    RUN_TEST(test_software_check_stages_dispersion_then_rn);
    RUN_TEST(test_power_off_wipes_the_shared_cache);
    return UNITY_END();
}
