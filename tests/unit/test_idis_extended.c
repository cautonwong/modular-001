#include "unity.h"

#include "targets/idis_ip_meter/cosem/nd_cosem_classes.h"
#include "targets/idis_ip_meter/cosem/nd_cosem_port.h"
#include "targets/idis_ip_meter/cosem/nd_idis_objects.h"

static nd_idis_objects_t objects;

void setUp(void)
{
    objects = (nd_idis_objects_t){0};
    objects.max_demand[0] = (nd_idis_extended_state_t){
        .value = 1234,
        .status = 4,
        .capture_time = {.year = 2026, .month = 11, .day = 11},
    };
    objects.max_demand[19] = (nd_idis_extended_state_t){.value = 20};
}

void tearDown(void) {}

static void test_max_demand_attributes(void)
{
    const nd_obis_t first = {1, 0, 1, 6, 0, 255};
    uint8_t buffer[16];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16,
                                            ND_IC_EXTENDED_REGISTER, &first, 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[0]);
    TEST_ASSERT_EQUAL_UINT32(1234, ((uint32_t)buffer[1] << 24)
                                     | ((uint32_t)buffer[2] << 16)
                                     | ((uint32_t)buffer[3] << 8) | buffer[4]);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16,
                                            ND_IC_EXTENDED_REGISTER, &first, 3,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(27, buffer[5]);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16,
                                            ND_IC_EXTENDED_REGISTER, &first, 4,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(4, buffer[1]);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16,
                                            ND_IC_EXTENDED_REGISTER, &first, 5,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(0x09, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(12, buffer[1]);
}

static void test_last_max_demand_index(void)
{
    const nd_obis_t last = {4, 0, 4, 6, 4, 255};
    uint8_t buffer[8];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16,
                                            ND_IC_EXTENDED_REGISTER, &last, 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT32(20, ((uint32_t)buffer[1] << 24)
                                     | ((uint32_t)buffer[2] << 16)
                                     | ((uint32_t)buffer[3] << 8) | buffer[4]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_max_demand_attributes);
    RUN_TEST(test_last_max_demand_index);
    return UNITY_END();
}
