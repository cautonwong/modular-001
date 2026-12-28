#include "unity.h"
#include <stdint.h>
#include "infra/drivers/metering/ads1115/ads1115.h"

typedef struct { uint32_t txns, writes, reads; uint8_t reg; uint16_t status; int16_t result; int fail; } fake_t;
static int fw(void *ctx, uint8_t addr, uint8_t reg, uint16_t value) { fake_t *f = ctx; (void)addr; (void)value; f->txns++; f->writes++; f->reg = reg; return f->fail ? -1 : 0; }
static int fr(void *ctx, uint8_t addr, uint8_t reg, uint16_t *value) { fake_t *f = ctx; (void)addr; f->txns++; f->reads++; f->reg = reg; if (f->fail) return -1; *value = (reg == 0x01u) ? f->status : (uint16_t)f->result; return 0; }

static void test_ads1115_poll_timeout_and_ready(void)
{
    fake_t fake = {0}; nd_ads1115_bus_t bus = {.ctx = &fake, .write_reg16 = fw, .read_reg16 = fr};
    nd_ads1115_storage_t storage;
    TEST_ASSERT_NULL(nd_ads1115_init(NULL, &bus));
    nd_ads1115_t *dev = nd_ads1115_init(&storage, &bus);
    TEST_ASSERT_NOT_NULL(dev);
    TEST_ASSERT_NULL(nd_ads1115_start(dev, 0x47u, 0u, 0u, 1u));
    TEST_ASSERT_NULL(nd_ads1115_start(dev, 0x4Cu, 0u, 0u, 1u));
    TEST_ASSERT_NULL(nd_ads1115_start(dev, 0x48u, 4u, 0u, 1u));
    TEST_ASSERT_NULL(nd_ads1115_start(dev, 0x48u, 0u, 6u, 1u));
    TEST_ASSERT_NULL(nd_ads1115_start(dev, 0x48u, 0u, 0u, 0u));
    TEST_ASSERT_NULL(nd_ads1115_start(dev, 0x48u, 0u, 0u, 17u));
    TEST_ASSERT_NOT_NULL(nd_ads1115_start(dev, 0x48u, 3u, 5u, 2u));
    TEST_ASSERT_NULL(nd_ads1115_start(dev, 0x48u, 0u, 0u, 1u));
    uint32_t before = fake.txns;
    TEST_ASSERT_EQUAL_INT(0, nd_ads1115_step(dev, NULL));
    TEST_ASSERT_EQUAL_UINT32(1u, fake.txns - before);
    TEST_ASSERT_EQUAL_UINT8(0x01u, fake.reg);
    int16_t result = 0;
    fake.status = 0u;
    TEST_ASSERT_EQUAL_INT(0, nd_ads1115_step(dev, &result));
    TEST_ASSERT_EQUAL_UINT8(1u, nd_ads1115_polls(dev));
    TEST_ASSERT_EQUAL_INT(-1, nd_ads1115_step(dev, &result));
    TEST_ASSERT_EQUAL_UINT8(2u, nd_ads1115_polls(dev));
    fake.status = 0x8000u; fake.result = -1234;
    TEST_ASSERT_NOT_NULL(nd_ads1115_start(dev, 0x4Bu, 1u, 2u, 4u));
    TEST_ASSERT_EQUAL_INT(0, nd_ads1115_step(dev, NULL));
    TEST_ASSERT_EQUAL_INT(0, nd_ads1115_step(dev, NULL));
    TEST_ASSERT_EQUAL_INT(1, nd_ads1115_step(dev, &result));
    TEST_ASSERT_EQUAL_INT16(-1234, result);
    fake.fail = 1;
    TEST_ASSERT_NOT_NULL(nd_ads1115_start(dev, 0x48u, 0u, 0u, 1u));
    TEST_ASSERT_EQUAL_INT(-1, nd_ads1115_step(dev, NULL));
    fake.fail = 0;
    TEST_ASSERT_NOT_NULL(nd_ads1115_start(dev, 0x48u, 0u, 0u, 1u));
    TEST_ASSERT_EQUAL_INT(0, nd_ads1115_step(dev, NULL));
}
void setUp(void) {} void tearDown(void) {}
int main(void) { UNITY_BEGIN(); RUN_TEST(test_ads1115_poll_timeout_and_ready); return UNITY_END(); }
