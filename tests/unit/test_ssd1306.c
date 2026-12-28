#include "unity.h"
#include <stdint.h>
#include "infra/drivers/display/ssd1306/ssd1306.h"

typedef struct { uint32_t txns, cmds, data; uint8_t last_len; int fail; } fake_t;
static int fc(void *ctx, uint8_t cmd) { fake_t *f = ctx; (void)cmd; f->txns++; f->cmds++; return f->fail ? -1 : 0; }
static int fd(void *ctx, const uint8_t *data, uint8_t len) { fake_t *f = ctx; (void)data; f->txns++; f->data++; f->last_len = len; return f->fail ? -1 : 0; }

static void test_ssd1306_chunks_and_bounds(void)
{
    fake_t fake = {0}; nd_ssd1306_bus_t bus = {.ctx = &fake, .write_cmd = fc, .write_data = fd};
    nd_ssd1306_storage_t storage;
    TEST_ASSERT_NULL(nd_ssd1306_init(NULL, &bus));
    nd_ssd1306_t *dev = nd_ssd1306_init(&storage, &bus);
    TEST_ASSERT_NOT_NULL(dev);
    uint8_t data[20];
    for (uint8_t i = 0u; i < 20u; i++) data[i] = i;
    TEST_ASSERT_NULL(nd_ssd1306_start(dev, 8u, 0u, data, 1u));
    TEST_ASSERT_NULL(nd_ssd1306_start(dev, 0u, 128u, data, 1u));
    TEST_ASSERT_NULL(nd_ssd1306_start(dev, 0u, 120u, data, 9u));
    TEST_ASSERT_NULL(nd_ssd1306_start(dev, 0u, 0u, NULL, 1u));
    TEST_ASSERT_NOT_NULL(nd_ssd1306_start(dev, 2u, 16u, data, 20u));
    TEST_ASSERT_NULL(nd_ssd1306_start(dev, 2u, 0u, data, 1u));
    int rc = 0;
    while ((rc = nd_ssd1306_step(dev)) == 0) { TEST_ASSERT_EQUAL_UINT32(1u, fake.txns); fake.txns = 0u; }
    TEST_ASSERT_EQUAL_INT(1, rc);
    fake.txns = 0u;
    TEST_ASSERT_EQUAL_INT(1, nd_ssd1306_step(dev));
    TEST_ASSERT_EQUAL_UINT32(0u, fake.txns);
    TEST_ASSERT_EQUAL_UINT32(3u, fake.cmds);
    TEST_ASSERT_EQUAL_UINT32(2u, fake.data);
    TEST_ASSERT_EQUAL_UINT8(4u, fake.last_len);
    fake.fail = 1;
    TEST_ASSERT_NOT_NULL(nd_ssd1306_start(dev, 0u, 0u, data, 2u));
    TEST_ASSERT_EQUAL_INT(-1, nd_ssd1306_step(dev));
    fake.fail = 0;
    TEST_ASSERT_NOT_NULL(nd_ssd1306_start(dev, 0u, 0u, data, 2u));
    TEST_ASSERT_EQUAL_INT(0, nd_ssd1306_step(dev));
}
void setUp(void) {} void tearDown(void) {}
int main(void) { UNITY_BEGIN(); RUN_TEST(test_ssd1306_chunks_and_bounds); return UNITY_END(); }
