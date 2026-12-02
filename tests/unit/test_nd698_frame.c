#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/nd698_frame.h"

/* Canonical 25-byte frame from the protocol corpus. */
static const uint8_t canonical[] = {
    0x68, 0x17, 0x00, 0x43, 0x05, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x10, 0x26, 0xF6, 0x05, 0x01,
    0x00, 0x60, 0x12, 0x02, 0x00, 0x00, 0x10, 0x85,
    0x16
};

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_rx_accepts_canonical_frame(void)
{
    nd698_rx_frame_t rx;
    nd698_rx_event_t event = ND698_RX_EV_NEED_MORE;

    memset(&rx, 0, sizeof(rx));
    nd698_frame_rx_reset(&rx);
    for (size_t i = 0; i < sizeof(canonical); i++) {
        event = nd698_frame_rx_step(&rx, canonical[i]);
        if (i + 1 < sizeof(canonical)) {
            TEST_ASSERT_NOT_EQUAL_INT(ND698_RX_EV_FRAME_OK, event);
        }
    }
    TEST_ASSERT_EQUAL_INT(ND698_RX_EV_FRAME_OK, event);
    TEST_ASSERT_EQUAL_UINT16(0x17, rx.frame_len);
    TEST_ASSERT_EQUAL_UINT8(0x43, rx.ctrl);
    TEST_ASSERT_EQUAL_UINT8(0x05, rx.sa);
}

static void test_rx_reports_header_ok_before_payload(void)
{
    nd698_rx_frame_t rx;
    nd698_rx_event_t event = ND698_RX_EV_NEED_MORE;

    memset(&rx, 0, sizeof(rx));
    nd698_frame_rx_reset(&rx);
    for (size_t i = 0; i < 14; i++) {
        event = nd698_frame_rx_step(&rx, canonical[i]);
    }
    TEST_ASSERT_EQUAL_INT(ND698_RX_EV_HEADER_OK, event);
    TEST_ASSERT_EQUAL_INT(ND698_RX_PAYLOAD, rx.phase);

    event = nd698_frame_rx_step(&rx, canonical[14]);
    TEST_ASSERT_EQUAL_INT(ND698_RX_EV_NEED_MORE, event);
}

static void test_rx_rejects_bad_hcs(void)
{
    nd698_rx_frame_t rx;
    uint8_t frame[sizeof(canonical)];
    nd698_rx_event_t event = ND698_RX_EV_NEED_MORE;

    memcpy(frame, canonical, sizeof(frame));
    frame[11] ^= 0x01;
    memset(&rx, 0, sizeof(rx));
    nd698_frame_rx_reset(&rx);
    for (size_t i = 0; i < sizeof(frame); i++) {
        event = nd698_frame_rx_step(&rx, frame[i]);
        if (event == ND698_RX_EV_REJECT) {
            break;
        }
    }
    TEST_ASSERT_EQUAL_INT(ND698_RX_EV_REJECT, event);
    TEST_ASSERT_EQUAL_INT(ND698_RX_HEADER, rx.phase);
    TEST_ASSERT_EQUAL_INT(ND698_RX_ERR_HCS_LO, rx.err);
}

/* HCS 0x875b and FCS 0x0f47 are derived independently from CRC-16/X-25
 * over the header bytes 0a 00 c1 00 05 00 and the header plus HCS. */
static void test_tx_builds_head_and_tail(void)
{
    static const uint8_t expected[] = {
        0xfe, 0xfe, 0xfe, 0xfe, 0x68, 0x0a, 0x00, 0xc1,
        0x00, 0x05, 0x00, 0x5b, 0x87, 0x47, 0x0f, 0x16
    };
    uint8_t buffer[32] = { 0 };
    nd_mut_span_t out = { buffer, sizeof(buffer), 0 };
    nd698_tx_frame_t tx;
    uint8_t addr[1] = { 0x05 };

    memset(&tx, 0, sizeof(tx));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_begin(&tx, out, addr, 1, 0, 0,
                                                  0x41, 0));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_finish(&tx));
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), tx.length);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, buffer, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(0, out.len);
}

static void test_tx_scrambles_apdu_when_flag_set(void)
{
    uint8_t buffer[32] = { 0 };
    nd_mut_span_t out = { buffer, sizeof(buffer), 0 };
    nd698_tx_frame_t tx;
    uint8_t addr[1] = { 0x05 };
    uint8_t apdu[2] = { 0x01, 0x02 };

    memset(&tx, 0, sizeof(tx));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_begin(&tx, out, addr, 1, 0, 0,
                                                  0x4b, sizeof(apdu)));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_apdu(&tx,
                                                 (nd_span_t){ apdu, 2 }));
    TEST_ASSERT_EQUAL_UINT8(0x34, buffer[13]);
    TEST_ASSERT_EQUAL_UINT8(0x35, buffer[14]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rx_accepts_canonical_frame);
    RUN_TEST(test_rx_reports_header_ok_before_payload);
    RUN_TEST(test_rx_rejects_bad_hcs);
    RUN_TEST(test_tx_builds_head_and_tail);
    RUN_TEST(test_tx_scrambles_apdu_when_flag_set);
    return UNITY_END();
}
