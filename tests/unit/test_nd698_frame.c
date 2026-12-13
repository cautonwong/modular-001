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

static void test_rx_accepts_addresses_up_to_sixteen_bytes(void)
{
    for (uint8_t addr_len = 6; addr_len <= 16; addr_len++) {
        uint8_t addr[16];
        uint8_t buffer[64];
        nd_mut_span_t out = { buffer, sizeof(buffer), 0 };
        nd698_tx_frame_t tx;
        nd698_rx_frame_t rx;
        nd698_rx_event_t event = ND698_RX_EV_NEED_MORE;
        uint8_t apdu = 0xAA;

        for (uint8_t i = 0; i < addr_len; i++) {
            addr[i] = (uint8_t)(0x10u + i);
        }
        memset(&tx, 0, sizeof(tx));
        TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_begin(
                                     &tx, out, addr, addr_len,
                                     (uint8_t)(addr_len - 1u), 0x10, 0x43, 1));
        TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_apdu(
                                     &tx, (nd_span_t){ &apdu, 1 }));
        TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_finish(&tx));

        memset(&rx, 0, sizeof(rx));
        nd698_frame_rx_reset(&rx);
        for (uint16_t i = 4; i < tx.length; i++) {
            event = nd698_frame_rx_step(&rx, buffer[i]);
        }
        TEST_ASSERT_EQUAL_INT(ND698_RX_EV_FRAME_OK, event);
        TEST_ASSERT_EQUAL_UINT8(addr_len - 1u, rx.addr_len);
        TEST_ASSERT_EQUAL_HEX8_ARRAY(addr, rx.addr, addr_len);
    }
}

static void test_rx_rejects_a_frame_too_short_for_its_address(void)
{
    /* L=11 cannot hold SA len 15: the address field alone needs 16 bytes. */
    const uint8_t head[] = { 0x68, 0x0B, 0x00, 0x43, 0x0F };
    nd698_rx_frame_t rx;
    nd698_rx_event_t event = ND698_RX_EV_NEED_MORE;

    memset(&rx, 0, sizeof(rx));
    nd698_frame_rx_reset(&rx);
    for (size_t i = 0; i < sizeof(head); i++) {
        event = nd698_frame_rx_step(&rx, head[i]);
    }
    TEST_ASSERT_EQUAL_INT(ND698_RX_EV_REJECT, event);
    TEST_ASSERT_EQUAL_INT(ND698_RX_ERR_LENGTH, rx.err);
}

static void test_tx_rejects_an_address_beyond_its_capacity(void)
{
    uint8_t buffer[64];
    nd_mut_span_t out = { buffer, sizeof(buffer), 0 };
    nd698_tx_frame_t tx;
    uint8_t addr[17] = { 0 };

    memset(&tx, 0, sizeof(tx));
    TEST_ASSERT_EQUAL_INT(-1, nd698_frame_tx_begin(&tx, out, addr, 17, 0,
                                                   0x10, 0x43, 0));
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

static void test_rx_accepts_extended_logic_address_frame(void)
{
    /* SA bit 5 set: one LA byte follows SA and L includes it. */
    static const uint8_t frame[] = {
        0x68, 0x18, 0x00, 0x43, 0x25, 0x01, 0x11, 0x22, 0x33,
        0x44, 0x55, 0x66, 0x10, 0x50, 0xcf, 0x05, 0x01, 0x01,
        0x00, 0x10, 0x02, 0x00, 0x00, 0xfe, 0x19, 0x16
    };
    nd698_rx_frame_t rx;
    nd698_rx_event_t event = ND698_RX_EV_NEED_MORE;

    memset(&rx, 0, sizeof(rx));
    nd698_frame_rx_reset(&rx);
    for (size_t i = 0; i < sizeof(frame); i++) {
        event = nd698_frame_rx_step(&rx, frame[i]);
    }
    TEST_ASSERT_EQUAL_INT(ND698_RX_EV_FRAME_OK, event);
    TEST_ASSERT_EQUAL_UINT8(0x01, rx.la);
    TEST_ASSERT_EQUAL_UINT8(5, rx.addr_len);
    TEST_ASSERT_EQUAL_UINT8(0x11, rx.addr[0]);
}

/* Independent bit-by-bit reference for the reflected 0x8408 polynomial. */
static uint16_t crc16_reference(uint16_t crc, uint8_t byte)
{
    crc = (uint16_t)(crc ^ byte);
    for (uint8_t bit = 0; bit < 8; bit++) {
        crc = (crc & 1u) ? (uint16_t)((crc >> 1) ^ 0x8408u)
                         : (uint16_t)(crc >> 1);
    }
    return crc;
}

static void test_crc16_matches_the_bitwise_reference(void)
{
    static const uint16_t initial[] = {0xFFFFu, 0x0000u, 0x1234u, 0xABCDu};

    for (size_t state = 0; state < sizeof(initial) / sizeof(initial[0]);
         state++) {
        for (unsigned value = 0; value <= 0xFFu; value++) {
            TEST_ASSERT_EQUAL_UINT16(
                crc16_reference(initial[state], (uint8_t)value),
                nd698_crc16(initial[state], (uint8_t)value));
        }
        uint16_t table = initial[state];
        uint16_t reference = initial[state];
        for (unsigned value = 0; value < 128u; value++) {
            table = nd698_crc16(table, (uint8_t)value);
            reference = crc16_reference(reference, (uint8_t)value);
        }
        TEST_ASSERT_EQUAL_UINT16(reference, table);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crc16_matches_the_bitwise_reference);
    RUN_TEST(test_rx_accepts_canonical_frame);
    RUN_TEST(test_rx_reports_header_ok_before_payload);
    RUN_TEST(test_rx_rejects_bad_hcs);
    RUN_TEST(test_rx_accepts_addresses_up_to_sixteen_bytes);
    RUN_TEST(test_rx_rejects_a_frame_too_short_for_its_address);
    RUN_TEST(test_rx_accepts_extended_logic_address_frame);
    RUN_TEST(test_tx_builds_head_and_tail);
    RUN_TEST(test_tx_scrambles_apdu_when_flag_set);
    RUN_TEST(test_tx_rejects_an_address_beyond_its_capacity);
    return UNITY_END();
}
