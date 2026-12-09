#include "unity.h"

#include <string.h>

#include "components/protocol/dl645/nd645_frame.h"
#include "components/protocol/dl645/nd645_request.h"

static const uint8_t tsa[ND645_ADDR_LEN] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 };
static uint8_t wire[ND645_TX_FRAME_MAX];

void setUp(void)
{
}

void tearDown(void)
{
}

static uint16_t make_request(uint8_t ctrl, const uint8_t addr[ND645_ADDR_LEN],
                             const uint8_t *data, uint16_t data_len)
{
    nd_mut_span_t out = { wire, sizeof(wire), 0 };
    uint16_t i;
    uint8_t cs = 0;
    uint16_t total;

    if (ctrl == ND645_LONG_CTRL) {
        wire[0] = ND645_START;
        memcpy(wire + 1, addr, ND645_ADDR_LEN);
        wire[7] = ND645_START;
        wire[8] = ctrl;
        wire[9] = (uint8_t)(data_len & 0xFFu);
        wire[10] = (uint8_t)(data_len >> 8);
        for (i = 0; i < data_len; i++) {
            wire[11 + i] = (uint8_t)(data[i] + ND645_OFFSET);
        }
        total = (uint16_t)(ND645_LONG_OVERHEAD + data_len);
        for (i = 0; i + 2u < total; i++) {
            cs = (uint8_t)(cs + wire[i]);
        }
        wire[total - 2u] = cs;
        wire[total - 1u] = ND645_END;
        return total;
    }
    {
        int length = nd645_frame_tx(out, addr, ctrl, data, data_len, 0);

        if (length <= (int)ND645_PREAMBLE_LEN) {
            return 0;
        }
        memmove(wire, wire + ND645_PREAMBLE_LEN,
                (size_t)(length - (int)ND645_PREAMBLE_LEN));
        return (uint16_t)(length - (int)ND645_PREAMBLE_LEN);
    }
}

static void test_classify_single_general_broadcast_and_none(void)
{
    uint8_t general[ND645_ADDR_LEN] = { 0x01, 0x02, 0x03, 0xAA, 0xAA, 0xAA };
    uint8_t broadcast[ND645_ADDR_LEN] = { 0x99, 0x99, 0x99, 0x99, 0x99, 0x99 };
    uint8_t foreign[ND645_ADDR_LEN] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x07 };

    TEST_ASSERT_EQUAL_UINT8(SA_TYPE_SINGLE645,
                            nd645_request_classify(tsa, tsa));
    TEST_ASSERT_EQUAL_UINT8(SA_TYPE_GENERAL645,
                            nd645_request_classify(general, tsa));
    TEST_ASSERT_EQUAL_UINT8(SA_TYPE_BROADECAST645,
                            nd645_request_classify(broadcast, tsa));
    TEST_ASSERT_EQUAL_UINT8(SA_TYPE_NONE645,
                            nd645_request_classify(foreign, tsa));
}

static void test_wildcard_match_fills_trailing_bytes(void)
{
    uint8_t addr[ND645_ADDR_LEN] = { 0x01, 0x02, 0x03, 0xAA, 0xAA, 0xAA };

    TEST_ASSERT_EQUAL_UINT8(0, nd645_addr_match(addr, tsa, 1));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(tsa, addr, ND645_ADDR_LEN);

    memcpy(addr, (uint8_t[ND645_ADDR_LEN]){ 0xAA, 0x02, 0x03, 0x04, 0x05, 0x06 },
           ND645_ADDR_LEN);
    TEST_ASSERT_EQUAL_UINT8(1, nd645_addr_match(addr, tsa, 1));
    TEST_ASSERT_EQUAL_UINT8(0xAA, addr[0]);
}

static void test_decode_unscrambles_the_data(void)
{
    const uint8_t data[6] = { 0x01, 0x02, 0x03, 0x04, 0x12, 0x34 };
    nd645_request_t request;
    uint16_t length = make_request(0x14, tsa, data, sizeof(data));

    memset(&request, 0, sizeof(request));
    nd645_request_decode(&request, wire, length);
    TEST_ASSERT_EQUAL_UINT8(0x14, request.ctrl);
    TEST_ASSERT_EQUAL_UINT16(6, request.data_len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(data, request.data, sizeof(data));
    TEST_ASSERT_EQUAL_HEX32(0x04030201u, request.id);
    TEST_ASSERT_EQUAL_PTR(wire + 10, request.data);
}

/* The legacy decoder unscrambles from offset 10 for every control byte, so a
 * long frame keeps its last data byte scrambled. */
static void test_decode_long_frame_unscrambles_from_offset_ten(void)
{
    uint8_t frame[24];
    nd645_request_t request;
    uint8_t cs = 0;
    uint16_t total;
    uint16_t i;

    memset(frame, 0, sizeof(frame));
    frame[0] = 0x68;
    memcpy(frame + 1, tsa, ND645_ADDR_LEN);
    frame[7] = 0x68;
    frame[8] = 0xFA;
    frame[9] = 3;
    frame[10] = 0;
    frame[11] = (uint8_t)(0x10 + 0x33); /* data[0] */
    frame[12] = (uint8_t)(0x20 + 0x33); /* data[1] */
    frame[13] = (uint8_t)(0x30 + 0x33); /* data[2] */
    total = ND645_LONG_OVERHEAD + 3;
    for (i = 0; i + 2 < total; i++) {
        cs = (uint8_t)(cs + frame[i]);
    }
    frame[total - 2] = cs;
    frame[total - 1] = 0x16;

    memset(&request, 0, sizeof(request));
    nd645_request_decode(&request, frame, total);
    TEST_ASSERT_EQUAL_UINT8(0xFA, request.ctrl);
    TEST_ASSERT_EQUAL_UINT16(3, request.data_len);
    TEST_ASSERT_EQUAL_PTR(frame + 11, request.data);
    TEST_ASSERT_EQUAL_UINT8(0x10, request.data[0]);
    TEST_ASSERT_EQUAL_UINT8(0x20, request.data[1]);
    TEST_ASSERT_EQUAL_UINT8(0x63, request.data[2]);
}

static nd645_route_t route_for(uint8_t ctrl, const uint8_t *data,
                               uint16_t data_len)
{
    nd645_request_t request;
    uint8_t frame_addr[ND645_ADDR_LEN];
    uint16_t length = make_request(ctrl, tsa, data, data_len);

    memset(&request, 0, sizeof(request));
    nd645_request_decode(&request, wire, length);
    memcpy(frame_addr, wire + 1, ND645_ADDR_LEN);
    return nd645_request_route(&request, frame_addr, tsa);
}

static void test_route_maps_every_object_control(void)
{
    static const struct {
        uint8_t ctrl;
        nd_dl645_action_t action;
        uint16_t offset;
        uint8_t readback;
    } cases[] = {
        { 0x01, ND_DL645_UPGRADE_IMAGE_READ, 10, 1 },
        { 0x04, ND_DL645_UPGRADE_IMAGE_WRITE, 10, 1 },
        { 0x03, ND_DL645_SECURITY_AUTHENTICATE, 10, 1 },
        { 0x08, ND_DL645_OTHER_TIME_ADJUST, 0, 0 },
        { 0x11, ND_DL645_READ_DI, 10, 1 },
        { 0x15, ND_DL645_OTHER_WRITE_ADDRESS, 0, 0 },
        { 0x16, ND_DL645_FREEZE_RECORD, 0, 0 },
        { 0x17, ND_DL645_OTHER_SET_BAUD, 0, 0 },
        { 0x1A, ND_DL645_CLEAR_METER, 0, 1 },
        { 0x1B, ND_DL645_CLEAR_EVENTS, 0, 1 },
        { 0x1C, ND_DL645_CONTROL_REMOTE, 0, 1 },
        { 0x1D, ND_DL645_CONTROL_MULTIPORT, 0, 0 },
        { 0x1F, ND_DL645_OTHER_VENDOR, 10, 1 },
        { 0xFA, ND_DL645_UPGRADE_FILE, 11, 1 },
        { 0x60, ND_DL645_READ_CALIBRATION, 10, 1 },
        { 0x61, ND_DL645_WRITE_CALIBRATION, 10, 1 },
    };
    const uint8_t data[4] = { 0x01, 0x02, 0x03, 0x04 };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        nd645_route_t route = route_for(cases[i].ctrl, data, sizeof(data));

        TEST_ASSERT_EQUAL_INT(ND645_DISPATCH_OBJECT, route.dispatch);
        TEST_ASSERT_EQUAL_INT(cases[i].action, route.action);
        TEST_ASSERT_EQUAL_UINT16(cases[i].offset, route.rx_offset);
        TEST_ASSERT_EQUAL_UINT8(cases[i].readback, route.readback);
    }
}

static void test_route_gates_follow_the_legacy_address_rules(void)
{
    uint8_t broadcast[ND645_ADDR_LEN] = { 0x99, 0x99, 0x99, 0x99, 0x99, 0x99 };
    uint8_t general[ND645_ADDR_LEN] = { 0x01, 0x02, 0x03, 0xAA, 0xAA, 0xAA };
    uint8_t all_aa[ND645_ADDR_LEN] = { 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA };
    uint8_t data[4] = { 0x00, 0x01, 0x00, 0xA8 };
    nd645_request_t request;
    nd645_route_t route;
    uint16_t length = make_request(0x11, broadcast, data, sizeof(data));

    memset(&request, 0, sizeof(request));
    nd645_request_decode(&request, wire, length);
    route = nd645_request_route(&request, wire + 1, tsa);
    TEST_ASSERT_EQUAL_INT(ND645_DISPATCH_SILENT, route.dispatch);

    length = make_request(0x13, all_aa, data, sizeof(data));
    nd645_request_decode(&request, wire, length);
    route = nd645_request_route(&request, wire + 1, tsa);
    TEST_ASSERT_EQUAL_INT(ND645_DISPATCH_SILENT, route.dispatch);

    memset(data, 0, sizeof(data));
    length = make_request(0x13, all_aa, data, 0);
    nd645_request_decode(&request, wire, length);
    route = nd645_request_route(&request, wire + 1, tsa);
    TEST_ASSERT_EQUAL_INT(ND645_DISPATCH_ADDRESS, route.dispatch);

    memcpy(data, (uint8_t[4]){ 0x00, 0x01, 0x00, 0xA8 }, 4);
    length = make_request(0x14, general, data, sizeof(data));
    nd645_request_decode(&request, wire, length);
    route = nd645_request_route(&request, wire + 1, tsa);
    TEST_ASSERT_EQUAL_INT(ND645_DISPATCH_OBJECT, route.dispatch);
    TEST_ASSERT_EQUAL_INT(ND_DL645_WRITE_DI, route.action);

    memcpy(data, (uint8_t[4]){ 0x00, 0x01, 0x00, 0x04 }, 4);
    length = make_request(0x14, general, data, sizeof(data));
    nd645_request_decode(&request, wire, length);
    route = nd645_request_route(&request, wire + 1, tsa);
    TEST_ASSERT_EQUAL_INT(ND645_DISPATCH_SILENT, route.dispatch);
}

static void test_route_follow_and_unknown_control(void)
{
    const uint8_t data[5] = { 1, 2, 3, 4, 1 };
    nd645_route_t route = route_for(0x12, data, sizeof(data));

    TEST_ASSERT_EQUAL_INT(ND645_DISPATCH_FOLLOW, route.dispatch);

    route = route_for(0x99, data, sizeof(data));
    TEST_ASSERT_EQUAL_INT(ND645_DISPATCH_OBJECT, route.dispatch);
    TEST_ASSERT_EQUAL_INT(0, route.action);
}

/* A short frame carries no four-byte id; the decoder must not read past the
 * received length, and an impossible wire length is refused outright. */
static void test_decode_bounds_the_id_and_the_wire_length(void)
{
    uint8_t frame[12] = { 0 };
    nd645_request_t req;

    memset(&req, 0xA5, sizeof(req));
    frame[0] = 0x68;
    frame[7] = 0x68;
    frame[8] = 0x13;
    frame[9] = 0;
    nd645_request_decode(&req, frame, sizeof(frame));
    TEST_ASSERT_EQUAL_UINT16(0, req.data_len);
    TEST_ASSERT_EQUAL_HEX32(0, req.id);

    memset(&req, 0xA5, sizeof(req));
    frame[8] = 0x11;
    frame[9] = 200;
    nd645_request_decode(&req, frame, sizeof(frame));
    TEST_ASSERT_EQUAL_UINT16(0, req.data_len);
    TEST_ASSERT_EQUAL_HEX32(0, req.id);
}

/* The long form starts its data at offset 11: a 12-byte frame with a
 * data_len of 2 used to pass the offset-10 check and read buf[11]. */
static void test_decode_long_ctrl_length_must_fit_the_data_offset(void)
{
    uint8_t frame[12] = { 0 };
    nd645_request_t req;

    memset(&req, 0xA5, sizeof(req));
    frame[0] = 0x68;
    frame[7] = 0x68;
    frame[8] = 0xFA;
    frame[9] = 2;
    frame[10] = 0;
    nd645_request_decode(&req, frame, sizeof(frame));
    TEST_ASSERT_EQUAL_UINT16(0, req.data_len);
    TEST_ASSERT_EQUAL_HEX32(0, req.id);
    TEST_ASSERT_NULL(req.data);

    /* data_len 1 fits: 1 + 11 == 12. */
    memset(&req, 0xA5, sizeof(req));
    frame[9] = 1;
    nd645_request_decode(&req, frame, sizeof(frame));
    TEST_ASSERT_EQUAL_UINT16(1, req.data_len);
    TEST_ASSERT_EQUAL_PTR(frame + 11, req.data);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_classify_single_general_broadcast_and_none);
    RUN_TEST(test_wildcard_match_fills_trailing_bytes);
    RUN_TEST(test_decode_unscrambles_the_data);
    RUN_TEST(test_decode_long_frame_unscrambles_from_offset_ten);
    RUN_TEST(test_decode_bounds_the_id_and_the_wire_length);
    RUN_TEST(test_decode_long_ctrl_length_must_fit_the_data_offset);
    RUN_TEST(test_route_maps_every_object_control);
    RUN_TEST(test_route_gates_follow_the_legacy_address_rules);
    RUN_TEST(test_route_follow_and_unknown_control);
    return UNITY_END();
}
