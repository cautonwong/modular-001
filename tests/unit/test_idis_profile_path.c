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
    nd_idis_profile_config_t config = {
        .ln = ND_OBIS_BILLING_PROFILE,
        .store = nd_byte_store_port(&store),
        .base_offset = 0,
        .capacity = 4,
        .slot_size = 128,
        .clock = &clock_port,
        .capture_count = 2,
        .capture_period = 0,
    };
    config.captures[0] = captures[0];
    config.captures[1] = captures[1];
    TEST_ASSERT_EQUAL_INT(0, nd_idis_profiles_init(&objects.profiles, &config, 1));
    nd_cosem_port_t port = {
        .ctx = &objects,
        .get = nd_cosem_port_get,
        .set = nd_cosem_port_set,
        .action = nd_cosem_port_action,
    };
    nd_idis_profiles_bind_port(&objects.profiles, &port);

    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&objects, 16,
                                               ND_IC_PROFILE_GENERIC,
                                               &ND_OBIS_BILLING_PROFILE, 2,
                                               NULL, NULL));
    TEST_ASSERT_EQUAL_UINT16(1, nd_profile_store_entries(&objects.profiles.items[0].store));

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
    nd_idis_profile_config_t config = {
        .ln = ND_OBIS_LOAD_PROFILE_1,
        .store = nd_byte_store_port(&store),
        .base_offset = 0,
        .capacity = 4,
        .slot_size = 128,
        .clock = &clock_port,
        .capture_count = 1,
        .capture_period = 60,
    };
    config.captures[0] = captures[0];
    TEST_ASSERT_EQUAL_INT(0, nd_idis_profiles_init(&objects.profiles, &config, 1));
    nd_cosem_port_t port = {
        .ctx = &objects,
        .get = nd_cosem_port_get,
        .set = nd_cosem_port_set,
        .action = nd_cosem_port_action,
    };
    nd_idis_profiles_bind_port(&objects.profiles, &port);

    nd_clock_value_t now = {.time = {.year = 2026, .month = 11, .day = 11,
                                     .hour = 0, .minute = 0, .second = 0}};
    TEST_ASSERT_EQUAL_INT(1, nd_idis_profiles_on_second(&objects.profiles, &port,
                                                       16, &now));
    now.time.second = 1;
    TEST_ASSERT_EQUAL_INT(0, nd_idis_profiles_on_second(&objects.profiles, &port,
                                                       16, &now));
    TEST_ASSERT_EQUAL_UINT16(1, nd_profile_store_entries(&objects.profiles.items[0].store));
}

static void test_multiple_profiles_are_independent(void)
{
    static uint8_t memory[4096];
    nd_byte_store_t store;
    nd_byte_store_init(&store, memory, sizeof(memory));
    nd_clock_port_t clock_port = {.ctx = NULL, .read = fake_clock_read};
    const nd_capture_object_t captures[] = {
        {ND_IC_CLOCK, ND_OBIS_CLOCK, 2, 0},
    };
    nd_idis_profile_config_t configs[2] = {
        {.ln = ND_OBIS_BILLING_PROFILE,
         .store = nd_byte_store_port(&store),
         .base_offset = 0,
         .capacity = 2,
         .slot_size = 128,
         .clock = &clock_port,
         .capture_count = 1,
         .capture_period = 0},
        {.ln = ND_OBIS_LOAD_PROFILE_1,
         .store = nd_byte_store_port(&store),
         .base_offset = 1024,
         .capacity = 2,
         .slot_size = 128,
         .clock = &clock_port,
         .capture_count = 1,
         .capture_period = 0},
    };
    configs[0].captures[0] = captures[0];
    configs[1].captures[0] = captures[0];

    nd_idis_objects_t objects = {0};
    objects.clock.port = &clock_port;
    TEST_ASSERT_EQUAL_INT(0, nd_idis_profiles_init(&objects.profiles, configs, 2));
    nd_cosem_port_t port = {
        .ctx = &objects,
        .get = nd_cosem_port_get,
        .set = nd_cosem_port_set,
        .action = nd_cosem_port_action,
    };
    nd_idis_profiles_bind_port(&objects.profiles, &port);

    nd_idis_profile_state_t *billing =
        nd_idis_profiles_find(&objects.profiles, &ND_OBIS_BILLING_PROFILE);
    nd_idis_profile_state_t *lp =
        nd_idis_profiles_find(&objects.profiles, &ND_OBIS_LOAD_PROFILE_1);
    TEST_ASSERT_NOT_NULL(billing);
    TEST_ASSERT_NOT_NULL(lp);
    nd_clock_value_t now = {.time = {.year = 2026, .month = 11, .day = 11}};
    TEST_ASSERT_EQUAL_INT(ND_OK, nd_idis_profile_capture(billing, &port, 16, &now));
    TEST_ASSERT_EQUAL_UINT16(1, nd_profile_store_entries(&billing->store));
    TEST_ASSERT_EQUAL_UINT16(0, nd_profile_store_entries(&lp->store));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_profile_action_capture_and_get);
    RUN_TEST(test_profile_on_second_uses_capture_period);
    RUN_TEST(test_multiple_profiles_are_independent);
    return UNITY_END();
}
