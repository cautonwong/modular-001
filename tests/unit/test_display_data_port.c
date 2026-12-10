#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "targets/metering/stategrid_single/app/display/display_data_port.h"

static uint32_t display_oad;
static uint16_t display_capacity;
static uint8_t display_fill;
static int display_result;

static uint32_t record_oad;
static uint32_t capture_oad;
static uint8_t record_last_no;
static uint16_t record_bufsize;

int nd_sg698_read_oad(void *ctx, uint32_t oad, uint8_t *buf,
                      uint16_t capacity)
{
    (void)ctx;
    display_oad = oad;
    display_capacity = capacity;
    if (display_result > 0) {
        memset(buf, display_fill, (size_t)display_result);
    }
    return display_result;
}

int stategrid_dl698_read_record_data(void *instance, uint8_t *buf,
                                       uint32_t Record_oad,
                                       uint32_t capture_oad_in,
                                       uint8_t last_no, uint16_t bufsize)
{
    (void)instance;
    (void)buf;
    record_oad = Record_oad;
    capture_oad = capture_oad_in;
    record_last_no = last_no;
    record_bufsize = bufsize;
    return 10;
}

void setUp(void)
{
    display_oad = 0;
    display_capacity = 0;
    display_fill = 0;
    display_result = 9;
    record_oad = 0;
    capture_oad = 0;
    record_last_no = 0;
    record_bufsize = 0;
}

void tearDown(void)
{
}

static void test_current_energy_maps_direction_and_tariff(void)
{
    uint8_t out[9];
    const nd_display_data_port_t *port = nd_display_data_port();

    display_fill = 0xAA;
    TEST_ASSERT_EQUAL_INT(9, port->energy((void *)0x1234,
                                          ND_DISPLAY_ENERGY_COMBINED, 3, out));
    TEST_ASSERT_EQUAL_HEX32(0x00000403, display_oad);
    TEST_ASSERT_EQUAL_UINT16(32, display_capacity);
    TEST_ASSERT_EQUAL_HEX8(0xAA, out[0]);

    TEST_ASSERT_EQUAL_INT(9, port->energy(NULL,
                                          ND_DISPLAY_ENERGY_FORWARD, 5, out));
    TEST_ASSERT_EQUAL_HEX32(0x00100405, display_oad);

    TEST_ASSERT_EQUAL_INT(9, port->energy(NULL,
                                          ND_DISPLAY_ENERGY_REVERSE, 0, out));
    TEST_ASSERT_EQUAL_HEX32(0x00200400, display_oad);
}

static void test_settlement_maps_direction_tariff_and_month(void)
{
    uint8_t out[20];
    const nd_display_data_port_t *port = nd_display_data_port();

    TEST_ASSERT_EQUAL_INT(10, port->settlement(NULL,
                                               ND_DISPLAY_ENERGY_FORWARD, 2, 4,
                                               out, 20));
    TEST_ASSERT_EQUAL_HEX32(0x50050200, record_oad);
    TEST_ASSERT_EQUAL_HEX32(0x00100402, capture_oad);
    TEST_ASSERT_EQUAL_UINT8(4, record_last_no);
    TEST_ASSERT_EQUAL_UINT16(20, record_bufsize);
}

static void test_identity_maps_each_item(void)
{
    static const struct {
        nd_display_identity_t item;
        uint32_t oad;
    } cases[] = {
        { ND_DISPLAY_ID_METER_ADDRESS, 0x40010200 },
        { ND_DISPLAY_ID_METER_NUMBER, 0x40020200 },
        { ND_DISPLAY_ID_CUSTOMER_NUMBER, 0x40030200 },
        { ND_DISPLAY_ID_METER_CONSTANT, 0x41090200 },
    };
    uint8_t out[10];
    const nd_display_data_port_t *port = nd_display_data_port();
    size_t i;

    display_result = 10;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        TEST_ASSERT_EQUAL_INT(10, port->identity(NULL, cases[i].item, out));
        TEST_ASSERT_EQUAL_HEX32(cases[i].oad, display_oad);
        TEST_ASSERT_EQUAL_UINT16(64, display_capacity);
    }
}

static void test_unknown_identity_item_is_rejected(void)
{
    uint8_t out[10];
    const nd_display_data_port_t *port = nd_display_data_port();

    display_oad = 0;
    TEST_ASSERT_EQUAL_INT(-1, port->identity(NULL, ND_DISPLAY_ID_NONE, out));
    TEST_ASSERT_EQUAL_HEX32(0, display_oad);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_current_energy_maps_direction_and_tariff);
    RUN_TEST(test_settlement_maps_direction_tariff_and_month);
    RUN_TEST(test_identity_maps_each_item);
    RUN_TEST(test_unknown_identity_item_is_rejected);
    return UNITY_END();
}
