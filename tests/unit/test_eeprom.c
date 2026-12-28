#include "unity.h"

#include "infra/drivers/storage/eeprom/eeprom.h"

static uint8_t memory[512];
static uint8_t last_device;
static uint16_t last_addr;
static int read_failures;
static int read_calls;
static int write_calls;
static int write_busy;
static int write_noop;
static int verify_last_chunk_failures;
static uint8_t verify_last_chunk_fail_count[8];
static uint16_t last_written_page;
static unsigned long bus_ops;
static unsigned long delay_calls;
static uint16_t write_addr[8];
static uint16_t write_len[8];
static nd_eeprom_storage_t storage;
static nd_eeprom_t *dev;

static int fake_write(void *ctx, uint8_t device, uint16_t addr,
                      const uint8_t *buf, uint16_t len)
{
    (void)ctx;
    bus_ops++;
    if (write_calls < 8) {
        write_addr[write_calls] = addr;
        write_len[write_calls] = len;
    }
    write_calls++;
    last_device = device;
    last_addr = addr;
    last_written_page = (uint16_t)(addr >> 7u);
    if (write_busy) {
        return -1;
    }
    if (!write_noop) {
        for (uint16_t i = 0; i < len; i++) {
            memory[addr + i] = buf[i];
        }
    }
    return 0;
}

static int fake_read(void *ctx, uint8_t device, uint16_t addr, uint8_t *buf,
                     uint16_t len)
{
    (void)ctx;
    bus_ops++;
    read_calls++;
    last_device = device;
    last_addr = addr;
    if (read_failures > 0) {
        read_failures--;
        return -1;
    }
    if (verify_last_chunk_failures > 0 && write_calls > 0
        && (addr & 0x7Fu) == 0x60u
        && (addr >> 7u) == last_written_page) {
        uint16_t page = (uint16_t)(addr >> 7u);

        if (page < 8u
            && verify_last_chunk_fail_count[page]
                   < (uint8_t)verify_last_chunk_failures) {
            verify_last_chunk_fail_count[page]++;
            return -1;
        }
    }
    for (uint16_t i = 0; i < len; i++) {
        buf[i] = memory[addr + i];
    }
    return 0;
}

static void fake_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    (void)us;
    delay_calls++;
}

void setUp(void)
{
    static const nd_eeprom_config_t config = {
        .bus = {
            .ctx = NULL,
            .write = fake_write,
            .read = fake_read,
            .delay_us = fake_delay,
        },
        .device_address = 0xA0,
        .page_size = 8,
        .size = sizeof(memory),
    };

    for (size_t i = 0; i < sizeof(memory); i++) {
        memory[i] = 0xFF;
    }
    last_device = 0;
    last_addr = 0;
    read_failures = 0;
    read_calls = 0;
    write_calls = 0;
    write_busy = 0;
    write_noop = 0;
    verify_last_chunk_failures = 0;
    last_written_page = 0;
    for (size_t i = 0; i < sizeof(verify_last_chunk_fail_count); i++) {
        verify_last_chunk_fail_count[i] = 0;
    }
    bus_ops = 0;
    delay_calls = 0;
    dev = nd_eeprom_init(&storage, &config);
}

void tearDown(void) {}

static void test_init_rejects_invalid_configuration(void)
{
    static const nd_eeprom_config_t no_bus = {
        .device_address = 0xA0,
        .page_size = 8,
        .size = sizeof(memory),
    };
    static const nd_eeprom_config_t bad_page = {
        .bus = { .write = fake_write, .read = fake_read },
        .device_address = 0xA0,
        .page_size = 3,
        .size = sizeof(memory),
    };

    TEST_ASSERT_NULL(nd_eeprom_init(NULL, &no_bus));
    TEST_ASSERT_NULL(nd_eeprom_init(&storage, NULL));
    TEST_ASSERT_NULL(nd_eeprom_init(&storage, &no_bus));
    TEST_ASSERT_NULL(nd_eeprom_init(&storage, &bad_page));
}

static void test_read_sends_device_and_address(void)
{
    uint8_t value = 0;

    memory[0x10] = 0x5A;
    TEST_ASSERT_EQUAL_INT(0, nd_eeprom_read(dev, 0x10, &value, 1));
    TEST_ASSERT_EQUAL_UINT8(0x5A, value);
    TEST_ASSERT_EQUAL_HEX8(0xA0, last_device);
    TEST_ASSERT_EQUAL_HEX16(0x10, last_addr);
}

static void test_read_retries_transient_failures(void)
{
    uint8_t value = 0;

    memory[0] = 0x42;
    read_failures = 2;
    TEST_ASSERT_EQUAL_INT(0, nd_eeprom_read(dev, 0, &value, 1));
    TEST_ASSERT_EQUAL_UINT8(0x42, value);
    TEST_ASSERT_EQUAL_INT(3, read_calls);
}

static void test_read_rejects_out_of_range(void)
{
    uint8_t value = 0;

    TEST_ASSERT_EQUAL_INT(-1, nd_eeprom_read(dev, sizeof(memory), &value, 1));
    TEST_ASSERT_EQUAL_INT(-1, nd_eeprom_read(dev, sizeof(memory) - 4, &value,
                                             10));
    TEST_ASSERT_EQUAL_INT(-1, nd_eeprom_read(dev, 0, NULL, 1));
}

static void test_write_splits_pages(void)
{
    const uint8_t data[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

    TEST_ASSERT_EQUAL_INT(0, nd_eeprom_write(dev, 6, data, sizeof(data)));
    TEST_ASSERT_EQUAL_INT(2, write_calls);
    TEST_ASSERT_EQUAL_HEX16(6, write_addr[0]);
    TEST_ASSERT_EQUAL_UINT16(2, write_len[0]);
    TEST_ASSERT_EQUAL_HEX16(8, write_addr[1]);
    TEST_ASSERT_EQUAL_UINT16(8, write_len[1]);
    for (uint8_t i = 0; i < sizeof(data); i++) {
        TEST_ASSERT_EQUAL_UINT8(data[i], memory[6 + i]);
    }
}

static void test_write_skips_when_content_matches(void)
{
    const uint8_t data[4] = {9, 8, 7, 6};

    for (uint8_t i = 0; i < sizeof(data); i++) {
        memory[32 + i] = data[i];
    }
    TEST_ASSERT_EQUAL_INT(0, nd_eeprom_write(dev, 32, data, sizeof(data)));
    TEST_ASSERT_EQUAL_INT(0, write_calls);
}

static void test_write_rejects_out_of_range(void)
{
    const uint8_t data[2] = {1, 2};

    TEST_ASSERT_EQUAL_INT(-1, nd_eeprom_write(dev, sizeof(memory) - 1, data,
                                              sizeof(data)));
    TEST_ASSERT_EQUAL_INT(0, write_calls);
}

/* The bus port carries a 16-bit address: a 128 KiB device must reject the
 * upper half instead of aliasing 0x10000 onto 0x0000. */
static void test_access_above_the_16_bit_span_is_rejected(void)
{
    static nd_eeprom_storage_t big_storage;
    static const nd_eeprom_config_t big = {
        .bus = {
            .ctx = NULL,
            .read = fake_read,
            .write = fake_write,
            .delay_us = fake_delay,
        },
        .device_address = 0xA0,
        .page_size = 64,
        .page_write_ms = 1,
        .size = 0x20000u,
    };
    nd_eeprom_t *big_dev = nd_eeprom_init(&big_storage, &big);
    const uint8_t data[4] = {1, 2, 3, 4};
    uint8_t buffer[4] = {0};
    int writes = write_calls;
    int reads = read_calls;

    TEST_ASSERT_NOT_NULL(big_dev);
    TEST_ASSERT_EQUAL_INT(-1, nd_eeprom_write(big_dev, 0x10000u, data,
                                              sizeof(data)));
    TEST_ASSERT_EQUAL_INT(writes, write_calls);
    TEST_ASSERT_EQUAL_INT(-1, nd_eeprom_read(big_dev, 0x10000u, buffer,
                                             sizeof(buffer)));
    /* A span that crosses 64 KiB would truncate its tail. */
    TEST_ASSERT_EQUAL_INT(-1, nd_eeprom_read(big_dev, 0xFFFFu, buffer, 2));
    TEST_ASSERT_EQUAL_INT(reads, read_calls);
}

static void test_write_aborts_bounded_when_bus_is_busy(void)
{
    const uint8_t data[4] = {1, 2, 3, 4};

    write_busy = 1;
    TEST_ASSERT_EQUAL_INT(-1, nd_eeprom_write(dev, 0, data, sizeof(data)));
    TEST_ASSERT_TRUE(bus_ops < 64ul);
    TEST_ASSERT_EQUAL_UINT(0, delay_calls);
}

static void test_write_verify_nack_is_bounded_by_deadline(void)
{
    const uint8_t data[4] = {1, 2, 3, 4};

    write_noop = 1;
    TEST_ASSERT_EQUAL_INT(-1, nd_eeprom_write(dev, 0, data, sizeof(data)));
    TEST_ASSERT_TRUE(bus_ops < 256ul);
    TEST_ASSERT_TRUE(delay_calls > 0u);
    TEST_ASSERT_TRUE(delay_calls < 256ul);
}

static void test_write_multi_page_retries_within_attempts_succeeds(void)
{
    static uint8_t data[sizeof(memory)];
    static const nd_eeprom_config_t config = {
        .bus = {
            .ctx = NULL,
            .write = fake_write,
            .read = fake_read,
            .delay_us = fake_delay,
        },
        .device_address = 0xA0,
        .page_size = 128,
        .page_write_ms = 5,
        .size = sizeof(memory),
    };
    nd_eeprom_storage_t large_storage;
    nd_eeprom_t *large = nd_eeprom_init(&large_storage, &config);

    for (size_t i = 0; i < sizeof(data); i++) {
        data[i] = (uint8_t)(i + 1u);
        memory[i] = data[i];
    }
    memory[sizeof(data) - 1] = (uint8_t)(data[sizeof(data) - 1] ^ 0x01u);
    verify_last_chunk_failures = 6;
    TEST_ASSERT_NOT_NULL(large);
    TEST_ASSERT_EQUAL_INT(0, nd_eeprom_write(large, 0, data, sizeof(data)));
    TEST_ASSERT_EQUAL_INT(28, write_calls);
    for (size_t i = 0; i < sizeof(data); i++) {
        TEST_ASSERT_EQUAL_UINT8(data[i], memory[i]);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_rejects_invalid_configuration);
    RUN_TEST(test_read_sends_device_and_address);
    RUN_TEST(test_read_retries_transient_failures);
    RUN_TEST(test_read_rejects_out_of_range);
    RUN_TEST(test_write_splits_pages);
    RUN_TEST(test_write_skips_when_content_matches);
    RUN_TEST(test_write_rejects_out_of_range);
    RUN_TEST(test_write_aborts_bounded_when_bus_is_busy);
    RUN_TEST(test_write_verify_nack_is_bounded_by_deadline);
    RUN_TEST(test_write_multi_page_retries_within_attempts_succeeds);
    RUN_TEST(test_access_above_the_16_bit_span_is_rejected);
    return UNITY_END();
}
