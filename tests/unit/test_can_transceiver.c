#include "unity.h"
#include <stdint.h>
#include "infra/drivers/comm/can_transceiver/can_transceiver.h"

typedef struct { uint32_t txns; uint8_t last_mode; uint8_t dlc; uint8_t status; int fail; } fake_t;
static int fm(void *ctx, uint8_t mode) { fake_t *f = ctx; f->txns++; f->last_mode = mode; return f->fail ? -1 : 0; }
static int ff(void *ctx, const uint8_t *frame, uint8_t dlc) { fake_t *f = ctx; (void)frame; f->txns++; f->dlc = dlc; return f->fail ? -1 : 0; }
static int fs(void *ctx, uint8_t *status) { fake_t *f = ctx; f->txns++; if (f->fail) return -1; *status = f->status; return 0; }

static void test_can_mode_frame_fault_and_busy(void)
{
    fake_t fake = {0}; nd_can_xcvr_bus_t bus = {.ctx = &fake, .set_mode = fm, .write_frame = ff, .read_status = fs};
    nd_can_xcvr_storage_t storage;
    TEST_ASSERT_NULL(nd_can_xcvr_init(NULL, &bus));
    nd_can_xcvr_t *dev = nd_can_xcvr_init(&storage, &bus);
    TEST_ASSERT_NOT_NULL(dev);
    TEST_ASSERT_NULL(nd_can_xcvr_start(dev, 3u, NULL, 0u));
    TEST_ASSERT_NULL(nd_can_xcvr_start(dev, ND_CAN_MODE_NORMAL, NULL, 1u));
    uint8_t frame[8] = {1,2,3,4,5,6,7,8};
    TEST_ASSERT_NULL(nd_can_xcvr_start(dev, ND_CAN_MODE_NORMAL, frame, 9u));
    TEST_ASSERT_NOT_NULL(nd_can_xcvr_start(dev, ND_CAN_MODE_SILENT, NULL, 0u));
    TEST_ASSERT_NULL(nd_can_xcvr_start(dev, ND_CAN_MODE_NORMAL, frame, 2u));
    TEST_ASSERT_EQUAL_INT(1, nd_can_xcvr_step(dev));
    TEST_ASSERT_EQUAL_UINT8(ND_CAN_MODE_SILENT, fake.last_mode);
    TEST_ASSERT_EQUAL_UINT32(1u, fake.txns);
    TEST_ASSERT_NOT_NULL(nd_can_xcvr_start(dev, ND_CAN_MODE_NORMAL, frame, 8u));
    TEST_ASSERT_EQUAL_INT(0, nd_can_xcvr_step(dev));
    TEST_ASSERT_EQUAL_INT(0, nd_can_xcvr_step(dev));
    TEST_ASSERT_EQUAL_INT(1, nd_can_xcvr_step(dev));
    TEST_ASSERT_EQUAL_UINT8(8u, fake.dlc);
    fake.status = ND_CAN_STATUS_TXD_TIMEOUT;
    TEST_ASSERT_NOT_NULL(nd_can_xcvr_start(dev, ND_CAN_MODE_NORMAL, frame, 3u));
    TEST_ASSERT_EQUAL_INT(0, nd_can_xcvr_step(dev));
    TEST_ASSERT_EQUAL_INT(0, nd_can_xcvr_step(dev));
    TEST_ASSERT_EQUAL_INT(-1, nd_can_xcvr_step(dev));
    TEST_ASSERT_EQUAL_INT(1, nd_can_xcvr_fault_latched(dev));
    TEST_ASSERT_NULL(nd_can_xcvr_start(dev, ND_CAN_MODE_NORMAL, frame, 1u));
    TEST_ASSERT_EQUAL_INT(0, nd_can_xcvr_clear_fault(dev));
    TEST_ASSERT_EQUAL_INT(0, nd_can_xcvr_fault_latched(dev));
    fake.status = 0u; fake.fail = 1;
    TEST_ASSERT_NOT_NULL(nd_can_xcvr_start(dev, ND_CAN_MODE_NORMAL, NULL, 0u));
    TEST_ASSERT_EQUAL_INT(-1, nd_can_xcvr_step(dev));
    fake.fail = 0;
    TEST_ASSERT_NOT_NULL(nd_can_xcvr_start(dev, ND_CAN_MODE_NORMAL, NULL, 0u));
    TEST_ASSERT_EQUAL_INT(1, nd_can_xcvr_step(dev));
}
void setUp(void) {} void tearDown(void) {}
int main(void) { UNITY_BEGIN(); RUN_TEST(test_can_mode_frame_fault_and_busy); return UNITY_END(); }
