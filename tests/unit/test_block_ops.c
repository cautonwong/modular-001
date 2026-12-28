#include "unity.h"

#include <string.h>

#include "infra/drivers/storage/block/block_ops.h"

static uint8_t eeprom_memory[1024];
static uint8_t flash_memory[0x10000];
static int flash_cs_low;
static int flash_write_enabled;
static int flash_program_pending;
static uint32_t flash_program_addr;
static nd_eeprom_storage_t eeprom_storage;
static nd_mx25l3206e_storage_t flash_storage;

static int eeprom_write(void *ctx, uint8_t device, uint16_t addr,
                        const uint8_t *buf, uint16_t len)
{
    (void)ctx;
    (void)device;
    if (addr > sizeof(eeprom_memory)
        || len > sizeof(eeprom_memory) - addr) {
        return -1;
    }
    memcpy(eeprom_memory + addr, buf, len);
    return 0;
}

static int eeprom_read(void *ctx, uint8_t device, uint16_t addr, uint8_t *buf,
                       uint16_t len)
{
    (void)ctx;
    (void)device;
    if (addr > sizeof(eeprom_memory)
        || len > sizeof(eeprom_memory) - addr) {
        return -1;
    }
    memcpy(buf, eeprom_memory + addr, len);
    return 0;
}

static void eeprom_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    (void)us;
}

static int flash_select(void *ctx, int active)
{
    (void)ctx;
    flash_cs_low = active;
    return 0;
}

static int flash_transfer(void *ctx, const uint8_t *tx, uint16_t tx_len,
                          uint8_t *rx, uint16_t rx_len)
{
    (void)ctx;
    if (!flash_cs_low) {
        return -1;
    }
    if (flash_program_pending) {
        memcpy(flash_memory + flash_program_addr, tx, tx_len);
        flash_program_pending = 0;
        return 0;
    }
    if (tx == NULL || tx_len == 0) {
        return -1;
    }
    switch (tx[0]) {
    case 0x06:
        flash_write_enabled = 1;
        break;
    case 0x05:
        if (rx == NULL || rx_len < 1) {
            return -1;
        }
        rx[0] = 0;
        break;
    case 0x03: {
        uint32_t addr = ((uint32_t)tx[1] << 16)
                      | ((uint32_t)tx[2] << 8) | tx[3];
        if (rx == NULL || addr > sizeof(flash_memory)
            || rx_len > sizeof(flash_memory) - addr) {
            return -1;
        }
        memcpy(rx, flash_memory + addr, rx_len);
        break;
    }
    case 0x02:
        if (!flash_write_enabled) {
            return -1;
        }
        flash_write_enabled = 0;
        flash_program_pending = 1;
        flash_program_addr = ((uint32_t)tx[1] << 16)
                           | ((uint32_t)tx[2] << 8) | tx[3];
        break;
    case 0x20: {
        uint32_t addr = (((uint32_t)tx[1] << 16)
                       | ((uint32_t)tx[2] << 8) | tx[3])
                      & ~(ND_MX25L3206E_SECTOR_SIZE - 1u);
        if (addr + ND_MX25L3206E_SECTOR_SIZE > sizeof(flash_memory)) {
            return -1;
        }
        memset(flash_memory + addr, 0xFF, ND_MX25L3206E_SECTOR_SIZE);
        flash_write_enabled = 0;
        break;
    }
    default:
        return -1;
    }
    return 0;
}

static void flash_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    (void)us;
}

void setUp(void)
{
    static const nd_eeprom_config_t eeprom_config = {
        .bus = {
            .ctx = NULL,
            .write = eeprom_write,
            .read = eeprom_read,
            .delay_us = eeprom_delay,
        },
        .device_address = 0x50,
        .page_size = 128,
        .size = sizeof(eeprom_memory),
    };
    static const nd_mx25l3206e_config_t flash_config = {
        .bus = {
            .ctx = NULL,
            .select = flash_select,
            .transfer = flash_transfer,
            .delay_us = flash_delay,
        },
        .size = sizeof(flash_memory),
    };

    memset(eeprom_memory, 0xFF, sizeof(eeprom_memory));
    memset(flash_memory, 0xFF, sizeof(flash_memory));
    flash_cs_low = 0;
    flash_write_enabled = 0;
    flash_program_pending = 0;
    nd_eeprom_init(&eeprom_storage, &eeprom_config);
    nd_mx25l3206e_init(&flash_storage, &flash_config);
}

void tearDown(void)
{
}

static void test_eeprom_block_roundtrip_and_erase(void)
{
    static const nd_eeprom_config_t config = {
        .bus = {
            .ctx = NULL,
            .write = eeprom_write,
            .read = eeprom_read,
            .delay_us = eeprom_delay,
        },
        .device_address = 0x50,
        .page_size = 128,
        .size = sizeof(eeprom_memory),
    };
    nd_eeprom_block_t block;
    nd_driver_block_ops_t *ops;
    const uint8_t data[4] = { 1u, 2u, 3u, 4u };
    uint8_t readback[4] = { 0 };
    nd_eeprom_t *dev = nd_eeprom_init(&eeprom_storage, &config);
    TEST_ASSERT_NOT_NULL(dev);
    nd_eeprom_block_init(&block, dev, sizeof(eeprom_memory));
    ops = nd_eeprom_block_port(&block);
    TEST_ASSERT_NOT_NULL(ops);
    TEST_ASSERT_EQUAL_UINT32(sizeof(eeprom_memory), ops->size);
    TEST_ASSERT_EQUAL_UINT32(1u, ops->erase_unit);
    TEST_ASSERT_EQUAL_INT(0, ops->program(ops->ctx, 16u, data, sizeof(data)));
    TEST_ASSERT_EQUAL_INT(0, ops->read(ops->ctx, 16u, readback, sizeof(readback)));
    TEST_ASSERT_EQUAL_MEMORY(data, readback, sizeof(data));
    TEST_ASSERT_EQUAL_INT(0, ops->erase(ops->ctx, 16u, sizeof(data)));
    TEST_ASSERT_EQUAL_INT(0, ops->read(ops->ctx, 16u, readback, sizeof(readback)));
    TEST_ASSERT_EACH_EQUAL_UINT8(0xFFu, readback, sizeof(readback));
}

static void test_flash_block_roundtrip_and_erase(void)
{
    static const nd_mx25l3206e_config_t config = {
        .bus = {
            .ctx = NULL,
            .select = flash_select,
            .transfer = flash_transfer,
            .delay_us = flash_delay,
        },
        .size = sizeof(flash_memory),
    };
    nd_mx25l3206e_storage_t storage;
    nd_mx25l3206e_t *dev = nd_mx25l3206e_init(&storage, &config);
    nd_flash_block_t block;
    nd_driver_block_ops_t *ops;
    const uint8_t data[4] = { 0xAAu, 0x55u, 0x10u, 0x20u };
    uint8_t readback[4] = { 0 };

    TEST_ASSERT_NOT_NULL(dev);
    nd_flash_block_init(&block, dev, sizeof(flash_memory));
    ops = nd_flash_block_port(&block);
    TEST_ASSERT_NOT_NULL(ops);
    TEST_ASSERT_EQUAL_UINT32(ND_MX25L3206E_SECTOR_SIZE, ops->erase_unit);
    TEST_ASSERT_EQUAL_INT(0, ops->program(ops->ctx, 0u, data, sizeof(data)));
    TEST_ASSERT_EQUAL_INT(0, ops->read(ops->ctx, 0u, readback, sizeof(readback)));
    TEST_ASSERT_EQUAL_MEMORY(data, readback, sizeof(data));
    TEST_ASSERT_EQUAL_INT(0, ops->erase(ops->ctx, 0u, sizeof(data)));
    TEST_ASSERT_EQUAL_INT(0, ops->read(ops->ctx, 0u, readback, sizeof(readback)));
    TEST_ASSERT_EACH_EQUAL_UINT8(0xFFu, readback, sizeof(readback));
}

static void test_null_ports_are_safe(void)
{
    nd_eeprom_block_init(NULL, NULL, 0u);
    nd_flash_block_init(NULL, NULL, 0u);
    TEST_ASSERT_NULL(nd_eeprom_block_port(NULL));
    TEST_ASSERT_NULL(nd_flash_block_port(NULL));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_eeprom_block_roundtrip_and_erase);
    RUN_TEST(test_flash_block_roundtrip_and_erase);
    RUN_TEST(test_null_ports_are_safe);
    return UNITY_END();
}
