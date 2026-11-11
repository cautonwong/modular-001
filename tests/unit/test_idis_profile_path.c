#include "unity.h"

#include <string.h>

#include "infra/memory/byte_store.h"
#include "targets/idis_ip_meter/cosem/nd_cosem_classes.h"
#include "targets/idis_ip_meter/cosem/nd_cosem_port.h"
#include "targets/idis_ip_meter/cosem/nd_idis_objects.h"
#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

void setUp(void) {}
void tearDown(void) {}

static int fake_clock_read(void *ctx, nd_dlms_datetime_t *now)
{
    (void)ctx;
    *now = (nd_dlms_datetime_t){
        .year = 2026,
        .month = 11,
        .day = 11,
        .hour = 0,
        .minute = 0,
        .second = 0,
    };
    return 0;
}

static int fake_measurement(void *ctx, nd_measure_quantity_t quantity,
                            uint8_t phase, nd_measurement_value_t *out)
{
    (void)ctx;
    (void)quantity;
    *out = (nd_measurement_value_t){
        .value = 2300 + phase,
        .scaler = -1,
        .unit = 0x1B,
        .phase = phase,
    };
    return 0;
}

static void test_profile_action_capture_and_get(void)
{
    static uint8_t memory[2048];
    nd_byte_store_t store;
    nd_byte_store_init(&store, memory, sizeof(memory));

    nd_clock_port_t clock_port = {.ctx = NULL, .read = fake_clock_read};
    nd_measurement_port_t measurement = {.ctx = NULL,
                                         .read = fake_measurement};
    const nd_capture_object_t captures[] = {
        {ND_IC_CLOCK, ND_OBIS_CLOCK, 2, 0},
        {ND_IC_REGISTER, ND_OBIS_VOLTAGE_L1, 2, 0},
    };
    nd_idis_objects_t objects = {0};
    objects.clock.port = &clock_port;
    objects.reg.measurement = &measurement;
    TEST_ASSERT_EQUAL_INT(
        0, nd_idis_profile_init(&objects.profile, nd_byte_store_port(&store), 0,
                                4, 128, &ND_OBIS_BILLING_PROFILE, &clock_port,
                                captures, 2, 0));
    nd_cosem_port_t port = {
        .ctx = &objects,
        .get = nd_cosem_port_get,
        .set = nd_cosem_port_set,
        .action = nd_cosem_port_action,
    };
    objects.profile.port = &port;

    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&objects, 16,
                                               ND_IC_PROFILE_GENERIC,
                                               &ND_OBIS_BILLING_PROFILE, 2,
                                               NULL, NULL));
    TEST_ASSERT_EQUAL_UINT16(1, nd_profile_store_entries(&objects.profile.store));

    uint8_t buffer[64] = {0};
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_PROFILE_GENERIC,
                                            &ND_OBIS_BILLING_PROFILE, 7, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_size_t(5, out.len);
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[0]);
    TEST_ASSERT_EQUAL_UINT32(1, ((uint32_t)buffer[1] << 24)
                                    | ((uint32_t)buffer[2] << 16)
                                    | ((uint32_t)buffer[3] << 8) | buffer[4]);

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_PROFILE_GENERIC,
                                            &ND_OBIS_BILLING_PROFILE, 2, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_UINT8(0x01, buffer[0]); /* array */
    TEST_ASSERT_EQUAL_UINT8(1, buffer[1]);
    TEST_ASSERT_EQUAL_UINT8(0x02, buffer[2]); /* structure */
    TEST_ASSERT_EQUAL_UINT8(2, buffer[3]);
    TEST_ASSERT_EQUAL_UINT8(0x19, buffer[4]); /* clock */
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[17]); /* voltage register */
}

static void test_profile_on_second_uses_capture_period(void)
{
    static uint8_t memory[2048];
    nd_byte_store_t store;
    nd_byte_store_init(&store, memory, sizeof(memory));
    nd_clock_port_t clock_port = {.ctx = NULL, .read = fake_clock_read};
    const nd_capture_object_t captures[] = {
        {ND_IC_CLOCK, ND_OBIS_CLOCK, 2, 0},
    };
    nd_idis_objects_t objects = {0};
    objects.clock.port = &clock_port;
    TEST_ASSERT_EQUAL_INT(
        0, nd_idis_profile_init(&objects.profile, nd_byte_store_port(&store), 0,
                                4, 128, &ND_OBIS_LOAD_PROFILE_1, &clock_port,
                                captures, 1, 60));
    nd_cosem_port_t port = {
        .ctx = &objects,
        .get = nd_cosem_port_get,
        .set = nd_cosem_port_set,
        .action = nd_cosem_port_action,
    };
    objects.profile.port = &port;

    nd_clock_value_t now = {.time = {.year = 2026, .month = 11, .day = 11,
                                     .hour = 0, .minute = 0, .second = 0}};
    TEST_ASSERT_EQUAL_INT(1, nd_idis_profile_on_second(&objects.profile, &port,
                                                       16, &now));
    now.time.second = 1;
    TEST_ASSERT_EQUAL_INT(0, nd_idis_profile_on_second(&objects.profile, &port,
                                                       16, &now));
    TEST_ASSERT_EQUAL_UINT16(1, nd_profile_store_entries(&objects.profile.store));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_profile_action_capture_and_get);
    RUN_TEST(test_profile_on_second_uses_capture_period);
    return UNITY_END();
}
