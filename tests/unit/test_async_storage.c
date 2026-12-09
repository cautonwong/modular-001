#include "unity.h"

#include <string.h>

#include "domains/common/power_fsm.h"
#include "infra/drivers/security/esam/esam.h"
#include "infra/drivers/storage/eeprom/eeprom.h"
#include "infra/drivers/storage/mx25l3206e/mx25l3206e.h"

static uint8_t eeprom_memory[256];
static uint16_t eeprom_writes;
static int eeprom_write_fails;

void setUp(void) {}
void tearDown(void) {}

static int eeprom_read(void *ctx, uint8_t device, uint16_t addr, uint8_t *buf,
                       uint16_t len)
{
    (void)ctx;
    (void)device;
    memcpy(buf, eeprom_memory + addr, len);
    return 0;
}

static int eeprom_write(void *ctx, uint8_t device, uint16_t addr,
                        const uint8_t *buf, uint16_t len)
{
    (void)ctx;
    (void)device;
    eeprom_writes++;
    if (eeprom_write_fails) {
        return -1;
    }
    memcpy(eeprom_memory + addr, buf, len);
    return 0;
}

static void eeprom_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    (void)us;
}

static const nd_eeprom_config_t eeprom_config = {
    .bus = {
        .write = eeprom_write,
        .read = eeprom_read,
        .delay_us = eeprom_delay,
    },
    .device_address = 0xA0,
    .page_size = 16u,
    .size = sizeof(eeprom_memory),
    .page_write_ms = 3u,
};

static uint8_t mx_memory[4096];
static uint8_t mx_status;
static uint8_t mx_wren;
static int mx_program_pending;
static uint32_t mx_program_addr;
static uint16_t mx_transfers;
static uint8_t mx_cs;

static int mx_select(void *ctx, int active)
{
    (void)ctx;
    mx_cs = (uint8_t)(active != 0);
    return 0;
}

static uint32_t mx_address(const uint8_t *tx)
{
    return ((uint32_t)tx[1] << 16) | ((uint32_t)tx[2] << 8) | tx[3];
}

static int mx_transfer(void *ctx, const uint8_t *tx, uint16_t tx_len,
                       uint8_t *rx, uint16_t rx_len)
{
    (void)ctx;
    uint32_t addr;

    if (!mx_cs) {
        return -1;
    }
    mx_transfers++;
    if (mx_program_pending) {
        memcpy(mx_memory + mx_program_addr, tx, tx_len);
        mx_program_pending = 0;
        return 0;
    }
    if (tx == NULL || tx_len == 0u) {
        return -1;
    }
    switch (tx[0]) {
    case 0x06:
        mx_wren = 1u;
        break;
    case 0x05:
        if (rx == NULL || rx_len < 1u) {
            return -1;
        }
        rx[0] = mx_status;
        break;
    case 0x02:
        if (!mx_wren) {
            return -1;
        }
        mx_wren = 0u;
        mx_program_pending = 1;
        mx_program_addr = mx_address(tx);
        break;
    case 0x03:
        addr = mx_address(tx);
        if (rx == NULL || addr + rx_len > sizeof(mx_memory)) {
            return -1;
        }
        memcpy(rx, mx_memory + addr, rx_len);
        break;
    case 0x20:
        addr = mx_address(tx) & ~(ND_MX25L3206E_SECTOR_SIZE - 1u);
        memset(mx_memory + addr, 0xFF, ND_MX25L3206E_SECTOR_SIZE);
        break;
    default:
        return -1;
    }
    return 0;
}

static void mx_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    (void)us;
}

static const nd_mx25l3206e_config_t mx_config = {
    .bus = {
        .select = mx_select,
        .transfer = mx_transfer,
        .delay_us = mx_delay,
    },
    .size = sizeof(mx_memory),
};

static void reset_eeprom(void)
{
    memset(eeprom_memory, 0xFF, sizeof(eeprom_memory));
    eeprom_writes = 0u;
    eeprom_write_fails = 0;
}

static void reset_mx(void)
{
    memset(mx_memory, 0xFF, sizeof(mx_memory));
    mx_status = 0u;
    mx_wren = 0u;
    mx_program_pending = 0;
    mx_program_addr = 0u;
    mx_transfers = 0u;
    mx_cs = 0u;
}

static void test_eeprom_async_waits_without_bus_access(void)
{
    nd_eeprom_storage_t storage;
    nd_eeprom_async_storage_t async_storage;
    nd_eeprom_t *dev;
    nd_eeprom_async_t *op;
    static const uint8_t data[4] = {1u, 2u, 3u, 4u};
    uint16_t writes_before;

    reset_eeprom();
    dev = nd_eeprom_init(&storage, &eeprom_config);
    TEST_ASSERT_NOT_NULL(dev);
    op = nd_eeprom_write_start(dev, &async_storage, 0u, data, sizeof(data),
                               0u);
    TEST_ASSERT_NOT_NULL(op);
    TEST_ASSERT_EQUAL_INT(0, nd_eeprom_write_step(dev, op, 0u));
    TEST_ASSERT_EQUAL_INT(0, nd_eeprom_write_step(dev, op, 0u));
    TEST_ASSERT_TRUE(nd_eeprom_async_waiting(op));
    writes_before = eeprom_writes;
    TEST_ASSERT_EQUAL_INT(0, nd_eeprom_write_step(dev, op, 1u));
    TEST_ASSERT_EQUAL_UINT16(writes_before, eeprom_writes);
    TEST_ASSERT_EQUAL_INT(0, nd_eeprom_write_step(dev, op, 2u));
    TEST_ASSERT_EQUAL_UINT16(writes_before, eeprom_writes);
    TEST_ASSERT_EQUAL_INT(0, nd_eeprom_write_step(dev, op, 3u));
    TEST_ASSERT_EQUAL_INT(1, nd_eeprom_write_step(dev, op, 3u));
    TEST_ASSERT_EQUAL_UINT16(1u, eeprom_memory[0]);
    TEST_ASSERT_EQUAL_UINT16(1u, eeprom_writes);
}

static void test_eeprom_async_fails_closed_after_retries(void)
{
    nd_eeprom_storage_t storage;
    nd_eeprom_async_storage_t async_storage;
    nd_eeprom_t *dev;
    nd_eeprom_async_t *op;
    static const uint8_t data[4] = {1u, 2u, 3u, 4u};
    int result = 0;
    uint32_t now;

    reset_eeprom();
    eeprom_write_fails = 1;
    dev = nd_eeprom_init(&storage, &eeprom_config);
    op = nd_eeprom_write_start(dev, &async_storage, 0u, data, sizeof(data),
                               0u);
    TEST_ASSERT_NOT_NULL(op);
    for (now = 0u; now < 64u && result == 0; now++) {
        result = nd_eeprom_write_step(dev, op, now);
    }
    TEST_ASSERT_EQUAL_INT(-1, result);
    TEST_ASSERT_EQUAL_INT(-1, nd_eeprom_write_step(dev, op, 100u));
}

static void test_mx_async_write_programs_and_verifies(void)
{
    nd_mx25l3206e_storage_t storage;
    nd_mx25l3206e_async_storage_t async_storage;
    nd_mx25l3206e_t *dev;
    nd_mx25l3206e_async_t *op;
    static const uint8_t data[8] = {9u, 8u, 7u, 6u, 5u, 4u, 3u, 2u};
    int result = 0;
    uint32_t now;

    reset_mx();
    dev = nd_mx25l3206e_init(&storage, &mx_config);
    TEST_ASSERT_NOT_NULL(dev);
    op = nd_mx25l3206e_write_start(dev, &async_storage, 0u, data,
                                   sizeof(data), 0u);
    TEST_ASSERT_NOT_NULL(op);
    for (now = 0u; now < 32u && result == 0; now++) {
        result = nd_mx25l3206e_async_step(dev, op, now);
    }
    TEST_ASSERT_EQUAL_INT(1, result);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(data, mx_memory, sizeof(data));
}

static void test_mx_mid_erase_brownout_abort_stops_the_job(void)
{
    nd_mx25l3206e_storage_t storage;
    nd_mx25l3206e_async_storage_t async_storage;
    nd_mx25l3206e_t *dev;
    nd_mx25l3206e_async_t *op;
    nd_power_fsm_storage_t power_storage;
    nd_power_fsm_t *power;
    nd_power_event_t brownout = {.kind = ND_POWER_EVENT_BROWNOUT};
    nd_power_effects_t effects;
    uint16_t transfers_before;

    reset_mx();
    mx_status = 0x01u; /* erase never completes inside the test */
    dev = nd_mx25l3206e_init(&storage, &mx_config);
    op = nd_mx25l3206e_erase_start(dev, &async_storage, 0u,
                                   ND_MX25L3206E_SECTOR_SIZE, 0u);
    TEST_ASSERT_NOT_NULL(op);
    TEST_ASSERT_EQUAL_INT(0, nd_mx25l3206e_async_step(dev, op, 0u));
    TEST_ASSERT_EQUAL_INT(0, nd_mx25l3206e_async_step(dev, op, 1u));
    TEST_ASSERT_EQUAL_INT(0, nd_mx25l3206e_async_step(dev, op, 2u));
    TEST_ASSERT_TRUE(nd_mx25l3206e_async_waiting(op));

    power = nd_power_fsm_init(&power_storage);
    TEST_ASSERT_NOT_NULL(power);
    effects = nd_power_fsm_dispatch(power, &brownout, 1);
    TEST_ASSERT_TRUE((effects & ND_POWER_EFFECT_GATE_NONESSENTIAL) != 0u);
    TEST_ASSERT_TRUE((effects & ND_POWER_EFFECT_COMMIT_DELTA) != 0u);

    nd_mx25l3206e_async_abort(op);
    transfers_before = mx_transfers;
    TEST_ASSERT_EQUAL_INT(-1, nd_mx25l3206e_async_step(dev, op, 3u));
    TEST_ASSERT_EQUAL_UINT16(transfers_before, mx_transfers);
}

static uint16_t esam_calls;

static int esam_transfer(void *ctx, uint8_t tx, uint8_t *rx)
{
    (void)ctx;
    (void)tx;
    esam_calls++;
    if (rx != NULL) {
        *rx = 0xFFu;
    }
    return 0;
}

static void esam_cs(void *ctx, int high)
{
    (void)ctx;
    (void)high;
}

static void esam_power(void *ctx, int on)
{
    (void)ctx;
    (void)on;
}

static void esam_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    (void)us;
}

static const nd_esam_config_t esam_config = {
    .bus = {
        .transfer = esam_transfer,
        .cs = esam_cs,
        .power = esam_power,
        .delay_us = esam_delay,
    },
};

static void test_esam_step_moves_at_most_one_byte(void)
{
    nd_esam_storage_t storage;
    nd_esam_async_storage_t async_storage;
    nd_esam_t *dev;
    nd_esam_async_t *op;
    static const uint8_t head[4] = {0x80, 0x36, 0x00, 0xFF};
    static const uint8_t tx[2] = {0x01, 0x02};
    uint8_t rx[8];
    uint16_t rx_len = 0u;
    uint16_t before;

    esam_calls = 0u;
    dev = nd_esam_init(&storage, &esam_config);
    op = nd_esam_transceive_start(dev, &async_storage, head, tx, sizeof(tx),
                                  rx, sizeof(rx), &rx_len, 0u);
    TEST_ASSERT_NOT_NULL(op);
    TEST_ASSERT_EQUAL_INT(0, nd_esam_transceive_step(dev, op, 0u));
    TEST_ASSERT_EQUAL_UINT16(0u, esam_calls);
    TEST_ASSERT_EQUAL_INT(0, nd_esam_transceive_step(dev, op,
                                                     ND_ESAM_CS_SETTLE_US));
    TEST_ASSERT_EQUAL_UINT16(0u, esam_calls);
    before = esam_calls;
    TEST_ASSERT_EQUAL_INT(0, nd_esam_transceive_step(dev, op,
                                                     ND_ESAM_CS_SETTLE_US));
    TEST_ASSERT_EQUAL_UINT16(1u, esam_calls - before);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_eeprom_async_waits_without_bus_access);
    RUN_TEST(test_eeprom_async_fails_closed_after_retries);
    RUN_TEST(test_mx_async_write_programs_and_verifies);
    RUN_TEST(test_mx_mid_erase_brownout_abort_stops_the_job);
    RUN_TEST(test_esam_step_moves_at_most_one_byte);
    return UNITY_END();
}
