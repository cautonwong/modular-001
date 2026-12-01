#include "unity.h"

#include <string.h>

#include "application/adapters/dl698/nd_dl698_object_port.h"
#include "targets/stategrid_meter/app/display/display_data_port.h"

static uint32_t energy_id;
static uint8_t energy_mode;
static void *energy_ctx;
static int energy_result;

static uint32_t record_oad;
static uint32_t capture_oad;
static uint8_t record_last_no;
static uint16_t record_bufsize;

static uint32_t parameter_id;
static nd_dl698_object_req_t parameter_req;
static nd_dl698_object_rsp_t *parameter_rsp;
static int parameter_result;

int GET_0_Energy(void *instance, uint32_t id, uint8_t *buf, uint8_t mode,
                 void *ctx)
{
    (void)instance;
    energy_id = id;
    energy_mode = mode;
    energy_ctx = ctx;
    if (energy_result > 0) {
        memset(buf, 0xAA, (size_t)energy_result);
    }
    return energy_result;
}

int GET_4_Parameter(void *instance, uint32_t id, uint8_t *buf,
                    nd_dl698_object_rsp_t *rsp)
{
    (void)instance;
    parameter_id = id;
    parameter_rsp = rsp;
    if (rsp != NULL && rsp->req != NULL) {
        parameter_req = *rsp->req;
    }
    if (parameter_result > 0) {
        memset(buf, 0xBB, (size_t)parameter_result);
    }
    return parameter_result;
}

int read_record_data_form_698_protocol(void *instance, uint8_t *buf,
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
    energy_id = 0;
    energy_mode = 0xFF;
    energy_ctx = (void *)1;
    energy_result = 9;
    record_oad = 0;
    capture_oad = 0;
    record_last_no = 0;
    record_bufsize = 0;
    parameter_id = 0;
    memset(&parameter_req, 0, sizeof(parameter_req));
    parameter_rsp = NULL;
    parameter_result = 10;
}

void tearDown(void)
{
}

static void test_current_energy_maps_direction_and_tariff(void)
{
    uint8_t out[9];
    const nd_display_data_port_t *port = nd_display_data_port();

    TEST_ASSERT_EQUAL_INT(9, port->energy((void *)0x1234,
                                          ND_DISPLAY_ENERGY_COMBINED, 3, out));
    TEST_ASSERT_EQUAL_HEX32(0x00000403, energy_id);
    TEST_ASSERT_EQUAL_UINT8(0, energy_mode);
    TEST_ASSERT_NULL(energy_ctx);
    TEST_ASSERT_EQUAL_HEX8(0xAA, out[0]);

    TEST_ASSERT_EQUAL_INT(9, port->energy(NULL,
                                          ND_DISPLAY_ENERGY_FORWARD, 5, out));
    TEST_ASSERT_EQUAL_HEX32(0x00100405, energy_id);

    TEST_ASSERT_EQUAL_INT(9, port->energy(NULL,
                                          ND_DISPLAY_ENERGY_REVERSE, 0, out));
    TEST_ASSERT_EQUAL_HEX32(0x00200400, energy_id);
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

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        TEST_ASSERT_EQUAL_INT(10, port->identity(NULL, cases[i].item, out));
        TEST_ASSERT_EQUAL_HEX32(cases[i].oad, parameter_id);
        TEST_ASSERT_EQUAL_HEX32(cases[i].oad, parameter_req.oad);
        TEST_ASSERT_EQUAL_HEX16((uint16_t)(cases[i].oad >> 16),
                                parameter_req.oid);
        TEST_ASSERT_EQUAL_INT(ND_DL698_ACCESS_GET, parameter_req.access);
        TEST_ASSERT_EQUAL_HEX8(0xFF, parameter_req.ca);
        TEST_ASSERT_EQUAL_UINT8(1, parameter_req.no_context);
        TEST_ASSERT_NOT_NULL(parameter_rsp);
    }
}

static void test_unknown_identity_item_is_rejected(void)
{
    uint8_t out[10];
    const nd_display_data_port_t *port = nd_display_data_port();

    parameter_id = 0;
    TEST_ASSERT_EQUAL_INT(-1, port->identity(NULL, ND_DISPLAY_ID_NONE, out));
    TEST_ASSERT_EQUAL_HEX32(0, parameter_id);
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
