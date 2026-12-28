#include "unity.h"
#include <stdint.h>
#include "infra/drivers/io/pca9555/pca9555.h"

typedef struct { uint32_t writes, reads; uint8_t reg; uint8_t byte; uint8_t low; int fail; } fake_t;
static int fw(void *ctx, uint8_t addr, uint8_t reg, const uint8_t *data, uint16_t len)
{ fake_t *f = ctx; (void)addr; f->writes++; f->reg = reg; if (f->fail) return -1; if (len == 1u) f->byte = data[0]; return 0; }
static int fr(void *ctx, uint8_t addr, uint8_t reg, uint8_t *data, uint16_t len)
{ fake_t *f = ctx; (void)addr; f->reads++; f->reg = reg; if (f->fail) return -1; if (len == 1u) *data = (reg == 0x00u) ? f->low : f->byte; return 0; }

static void test_pca9555_async_and_bounds(void)
{
    fake_t fake = {0}; nd_pca9555_bus_t bus = {.ctx = &fake, .write_reg = fw, .read_reg = fr};
    nd_pca9555_storage_t storage;
    TEST_ASSERT_NULL(nd_pca9555_init(NULL, &bus));
    TEST_ASSERT_NULL(nd_pca9555_init(&storage, NULL));
    nd_pca9555_t *dev = nd_pca9555_init(&storage, &bus);
    TEST_ASSERT_NOT_NULL(dev);
    TEST_ASSERT_NULL(nd_pca9555_start(dev, 0x1Fu, ND_PCA9555_OP_CONFIG, 0x1234u));
    TEST_ASSERT_NULL(nd_pca9555_start(dev, 0x28u, ND_PCA9555_OP_CONFIG, 0x1234u));
    TEST_ASSERT_NOT_NULL(nd_pca9555_start(dev, 0x20u, ND_PCA9555_OP_CONFIG, 0x1234u));
    TEST_ASSERT_NULL(nd_pca9555_start(dev, 0x20u, ND_PCA9555_OP_CONFIG, 0u));
    uint32_t before = fake.writes;
    TEST_ASSERT_EQUAL_INT(0, nd_pca9555_step(dev));
    TEST_ASSERT_EQUAL_UINT32(1u, fake.writes - before);
    TEST_ASSERT_EQUAL_UINT8(0x34u, fake.byte);
    before = fake.writes;
    TEST_ASSERT_EQUAL_INT(1, nd_pca9555_step(dev));
    TEST_ASSERT_EQUAL_UINT32(1u, fake.writes - before);
    TEST_ASSERT_EQUAL_UINT8(0x12u, fake.byte);
    fake.low = 0xCDu; fake.byte = 0xABu;
    TEST_ASSERT_NOT_NULL(nd_pca9555_start(dev, 0x27u, ND_PCA9555_OP_READ_IN, 0u));
    TEST_ASSERT_EQUAL_INT(0, nd_pca9555_step(dev));
    TEST_ASSERT_EQUAL_INT(1, nd_pca9555_step(dev));
    TEST_ASSERT_EQUAL_UINT16(0xABCDu, nd_pca9555_input(dev));
    fake.fail = 1;
    TEST_ASSERT_NOT_NULL(nd_pca9555_start(dev, 0x20u, ND_PCA9555_OP_WRITE_OUT, 0u));
    TEST_ASSERT_EQUAL_INT(-1, nd_pca9555_step(dev));
    fake.fail = 0;
    TEST_ASSERT_NOT_NULL(nd_pca9555_start(dev, 0x20u, ND_PCA9555_OP_WRITE_OUT, 0x55AAu));
    TEST_ASSERT_EQUAL_INT(0, nd_pca9555_step(dev));
    TEST_ASSERT_EQUAL_INT(1, nd_pca9555_step(dev));
}
void setUp(void) {} void tearDown(void) {}
int main(void) { UNITY_BEGIN(); RUN_TEST(test_pca9555_async_and_bounds); return UNITY_END(); }
