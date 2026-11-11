#include "unity.h"

#include "components/protocol/dlms/include/nd_dlms_server.h"
#include "targets/idis_ip_meter/cosem/classes/nd_ic_register.h"
#include "targets/idis_ip_meter/cosem/nd_cosem_classes.h"
#include "targets/idis_ip_meter/cosem/nd_cosem_port.h"
#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

void setUp(void) {}
void tearDown(void) {}

static int fake_voltage(void *ctx, nd_measure_quantity_t quantity,
                        uint8_t phase, nd_measurement_value_t *out)
{
    (void)ctx;
    (void)quantity;
    (void)phase;
    *out = (nd_measurement_value_t){
        .value = 2300,
        .scaler = -1,
        .unit = 0x1B,
        .phase = 1,
        .status = 0,
    };
    return 0;
}

static void test_voltage_l1_value_and_scaler(void)
{
    nd_measurement_port_t measurement = {.ctx = NULL, .read = fake_voltage};
    nd_idis_register_state_t state = {.measurement = &measurement};
    nd_cosem_port_t port = {
        .ctx = &state,
        .get = nd_cosem_port_get,
        .set = nd_cosem_port_set,
        .action = nd_cosem_port_action,
    };
    nd_dlms_server_t server = {.port = &port};
    uint8_t buffer[8] = {0};
    nd_axdr_writer_t out;

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_dlms_server_get(&server, 16, ND_IC_REGISTER,
                                             &ND_OBIS_VOLTAGE_L1, 2, NULL,
                                             &out));
    TEST_ASSERT_EQUAL_size_t(4, out.len);
    TEST_ASSERT_EQUAL_UINT8(0x00, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(0x00, buffer[1]);
    TEST_ASSERT_EQUAL_UINT8(0x08, buffer[2]);
    TEST_ASSERT_EQUAL_UINT8(0xFC, buffer[3]);

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_dlms_server_get(&server, 16, ND_IC_REGISTER,
                                             &ND_OBIS_VOLTAGE_L1, 3, NULL,
                                             &out));
    TEST_ASSERT_EQUAL_size_t(2, out.len);
    TEST_ASSERT_EQUAL_UINT8(0xFF, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(0x1B, buffer[1]);
}

static void test_unknown_register_is_rejected(void)
{
    nd_measurement_port_t measurement = {.ctx = NULL, .read = fake_voltage};
    nd_idis_register_state_t state = {.measurement = &measurement};
    nd_obis_t unknown = {1, 0, 99, 7, 0, 255};
    uint8_t buffer[4];
    nd_axdr_writer_t out;

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_ERR_OBJECT_UNDEFINED,
                          nd_cosem_port_get(&state, 16, ND_IC_REGISTER,
                                            &unknown, 2, NULL, &out));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_voltage_l1_value_and_scaler);
    RUN_TEST(test_unknown_register_is_rejected);
    return UNITY_END();
}
