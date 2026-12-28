#include "unity.h"

#include <stdint.h>

#include "infra/drivers/drive/pwm_adc_sync/pwm_adc_sync.h"

typedef struct {
    int write_result;
    int read_result;
    uint32_t writes;
    uint32_t reads;
    uint16_t last_u;
    uint16_t last_v;
    uint16_t last_w;
    uint16_t current_ma;
    uint16_t bus_mv;
    uint16_t temp_c;
} fake_bus_t;

static int fake_write(void *ctx, uint16_t u, uint16_t v, uint16_t w)
{
    fake_bus_t *bus = ctx;
    bus->writes++;
    bus->last_u = u;
    bus->last_v = v;
    bus->last_w = w;
    return bus->write_result;
}

static int fake_read(void *ctx, uint16_t *current, uint16_t *bus_mv,
                     uint16_t *temp)
{
    fake_bus_t *bus = ctx;
    bus->reads++;
    if (bus->read_result != 0) {
        return bus->read_result;
    }
    *current = bus->current_ma;
    *bus_mv = bus->bus_mv;
    *temp = bus->temp_c;
    return 0;
}

static void test_pwm_adc_sync_normal_async_step(void)
{
    fake_bus_t fake = {0};
    fake.current_ma = 120u;
    fake.bus_mv = 24000u;
    fake.temp_c = 35u;
    nd_pwm_adc_sync_config_t config = {
        .bus = {.ctx = &fake, .write_pwm = fake_write,
                .read_adc = fake_read},
    };
    nd_pwm_adc_sync_storage_t storage;
    TEST_ASSERT_NULL(nd_pwm_adc_sync_init(NULL, &config));
    TEST_ASSERT_NULL(nd_pwm_adc_sync_init(&storage, NULL));
    nd_pwm_adc_sync_t *dev = nd_pwm_adc_sync_init(&storage, &config);
    TEST_ASSERT_NOT_NULL(dev);
    TEST_ASSERT_NOT_NULL(nd_pwm_adc_sync_start(dev, 100u, 200u, 300u));
    TEST_ASSERT_NULL(nd_pwm_adc_sync_start(dev, 9u, 9u, 9u));
    uint16_t current = 0u;
    uint16_t mv = 0u;
    uint16_t temp = 0u;
    TEST_ASSERT_EQUAL_INT(0, nd_pwm_adc_sync_step(dev, &current, &mv, &temp));
    TEST_ASSERT_EQUAL_UINT32(1u, fake.writes);
    TEST_ASSERT_EQUAL_UINT32(0u, fake.reads);
    TEST_ASSERT_EQUAL_UINT16(100u, fake.last_u);
    TEST_ASSERT_EQUAL_UINT16(200u, fake.last_v);
    TEST_ASSERT_EQUAL_UINT16(300u, fake.last_w);
    TEST_ASSERT_NULL(nd_pwm_adc_sync_start(dev, 9u, 9u, 9u));
    TEST_ASSERT_EQUAL_INT(1, nd_pwm_adc_sync_step(dev, &current, &mv, &temp));
    TEST_ASSERT_EQUAL_UINT32(1u, fake.writes);
    TEST_ASSERT_EQUAL_UINT32(1u, fake.reads);
    TEST_ASSERT_EQUAL_UINT16(120u, current);
    TEST_ASSERT_EQUAL_UINT16(24000u, mv);
    TEST_ASSERT_EQUAL_UINT16(35u, temp);
    TEST_ASSERT_EQUAL_INT(1, nd_pwm_adc_sync_step(dev, &current, &mv, &temp));
    TEST_ASSERT_EQUAL_UINT32(1u, fake.reads);
}

static void test_pwm_adc_sync_bus_errors_and_bounds(void)
{
    fake_bus_t fake = {0};
    nd_pwm_adc_sync_config_t config = {
        .bus = {.ctx = &fake, .write_pwm = fake_write,
                .read_adc = fake_read},
    };
    nd_pwm_adc_sync_storage_t storage;
    nd_pwm_adc_sync_t *dev = nd_pwm_adc_sync_init(&storage, &config);
    TEST_ASSERT_NOT_NULL(dev);
    TEST_ASSERT_NULL(nd_pwm_adc_sync_start(NULL, 0u, 0u, 0u));
    TEST_ASSERT_NULL(nd_pwm_adc_sync_start(dev, 1001u, 0u, 0u));
    TEST_ASSERT_NULL(nd_pwm_adc_sync_start(dev, 0u, 1001u, 0u));
    TEST_ASSERT_NULL(nd_pwm_adc_sync_start(dev, 0u, 0u, 1001u));
    TEST_ASSERT_EQUAL_INT(-1, nd_pwm_adc_sync_step(NULL, NULL, NULL, NULL));
    TEST_ASSERT_NOT_NULL(nd_pwm_adc_sync_start(dev, 1u, 2u, 3u));
    fake.write_result = -1;
    TEST_ASSERT_EQUAL_INT(-1, nd_pwm_adc_sync_step(dev, NULL, NULL, NULL));
    fake.write_result = 0;
    TEST_ASSERT_NOT_NULL(nd_pwm_adc_sync_start(dev, 1u, 2u, 3u));
    TEST_ASSERT_EQUAL_INT(0, nd_pwm_adc_sync_step(dev, NULL, NULL, NULL));
    fake.read_result = -1;
    TEST_ASSERT_EQUAL_INT(-1, nd_pwm_adc_sync_step(dev, NULL, NULL, NULL));
    fake.read_result = 0;
    TEST_ASSERT_NOT_NULL(nd_pwm_adc_sync_start(dev, 4u, 5u, 6u));
    TEST_ASSERT_EQUAL_INT(0, nd_pwm_adc_sync_step(dev, NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(1, nd_pwm_adc_sync_step(dev, NULL, NULL, NULL));
}

static void test_pwm_adc_sync_trip_zero(void)
{
    fake_bus_t fake = {0};
    nd_pwm_adc_sync_config_t config = {
        .bus = {.ctx = &fake, .write_pwm = fake_write,
                .read_adc = fake_read},
    };
    nd_pwm_adc_sync_storage_t storage;
    nd_pwm_adc_sync_t *dev = nd_pwm_adc_sync_init(&storage, &config);
    TEST_ASSERT_NOT_NULL(dev);
    TEST_ASSERT_NOT_NULL(nd_pwm_adc_sync_start(dev, 900u, 800u, 700u));
    TEST_ASSERT_EQUAL_INT(0, nd_pwm_adc_sync_step(dev, NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_UINT32(1u, fake.writes);
    TEST_ASSERT_EQUAL_INT(0, nd_pwm_adc_sync_trip_zero(dev));
    TEST_ASSERT_EQUAL_UINT32(2u, fake.writes);
    TEST_ASSERT_EQUAL_UINT16(0u, fake.last_u);
    TEST_ASSERT_EQUAL_UINT16(0u, fake.last_v);
    TEST_ASSERT_EQUAL_UINT16(0u, fake.last_w);
    TEST_ASSERT_EQUAL_INT(1, nd_pwm_adc_sync_tripped(dev));
    TEST_ASSERT_NULL(nd_pwm_adc_sync_start(dev, 100u, 100u, 100u));
    TEST_ASSERT_EQUAL_INT(-1, nd_pwm_adc_sync_step(dev, NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(-1, nd_pwm_adc_sync_clear_trip(NULL));
    TEST_ASSERT_EQUAL_INT(0, nd_pwm_adc_sync_clear_trip(dev));
    TEST_ASSERT_EQUAL_INT(0, nd_pwm_adc_sync_tripped(dev));
    TEST_ASSERT_NOT_NULL(nd_pwm_adc_sync_start(dev, 100u, 200u, 300u));
    fake.write_result = -1;
    TEST_ASSERT_EQUAL_INT(-1, nd_pwm_adc_sync_trip_zero(dev));
    TEST_ASSERT_EQUAL_INT(1, nd_pwm_adc_sync_tripped(dev));
    TEST_ASSERT_EQUAL_INT(-1, nd_pwm_adc_sync_trip_zero(NULL));
    TEST_ASSERT_EQUAL_INT(0, nd_pwm_adc_sync_tripped(NULL));
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_pwm_adc_sync_normal_async_step);
    RUN_TEST(test_pwm_adc_sync_bus_errors_and_bounds);
    RUN_TEST(test_pwm_adc_sync_trip_zero);
    return UNITY_END();
}
