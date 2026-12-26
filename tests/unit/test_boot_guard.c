#include "unity.h"

#include <string.h>

#include "components/services/ota_verify/ota_verify.h"
#include "infra/boot/App/Inc/boot_guard.h"

static const uint8_t vector_public_key[ND_OTA_PUBLIC_KEY_LEN] = {
    0x42, 0x56, 0x12, 0x0f, 0x9f, 0xb0, 0x18, 0xbc,
    0x87, 0x57, 0x04, 0x20, 0x14, 0x4d, 0x04, 0x0c,
    0x1b, 0xa2, 0x3f, 0xdd, 0xc5, 0xd6, 0x4e, 0xfe,
    0x1f, 0x6f, 0xea, 0x76, 0x84, 0xf0, 0x7b, 0x33
};

static const uint8_t vector_signature[ND_OTA_SIGNATURE_LEN] = {
    0x0c, 0x6e, 0x16, 0xa0, 0x39, 0x61, 0x26, 0x2f,
    0xe1, 0x5f, 0xd2, 0x5e, 0xff, 0x81, 0x62, 0xc7,
    0x13, 0x20, 0x6c, 0x7c, 0x51, 0xec, 0x49, 0x8a,
    0x22, 0xf5, 0xe1, 0xe5, 0x62, 0x2d, 0x61, 0xb3,
    0x9c, 0x13, 0xba, 0x8d, 0xfd, 0x04, 0x29, 0x97,
    0xb7, 0x35, 0xf6, 0x8a, 0xc6, 0x84, 0xde, 0xb7,
    0x7f, 0x69, 0xcb, 0x5c, 0x15, 0x68, 0xca, 0x8b,
    0xc5, 0x95, 0xdd, 0x89, 0x2b, 0x1f, 0x99, 0x01
};

static const uint8_t vector_digest[ND_OTA_SHA256_LEN] = {
    0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
    0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
    0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
    0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad
};

static const uint8_t payload_abc[3] = { 'a', 'b', 'c' };

static uint8_t eeprom[0x10000];
static uint8_t appmem[BOOT_APP_CAPACITY];
static uint8_t extmem[BOOT_BACKUP_FLASH_ADDR + 0x10000];
static unsigned erase_calls;
static unsigned program_calls;

static int eeprom_read(void *ctx, uint32_t addr, uint8_t *data, uint32_t len)
{
    (void)ctx;
    if (addr > sizeof(eeprom) || len > sizeof(eeprom) - addr) {
        return -1;
    }
    memcpy(data, eeprom + addr, len);
    return 0;
}

static int eeprom_write(void *ctx, uint32_t addr, const uint8_t *data,
                        uint32_t len)
{
    (void)ctx;
    if (addr > sizeof(eeprom) || len > sizeof(eeprom) - addr) {
        return -1;
    }
    memcpy(eeprom + addr, data, len);
    return 0;
}

static int flash_read(void *ctx, uint32_t addr, uint8_t *data, uint32_t len)
{
    (void)ctx;
    if (addr > sizeof(extmem) || len > sizeof(extmem) - addr) {
        return -1;
    }
    memcpy(data, extmem + addr, len);
    return 0;
}

static int flash_write(void *ctx, uint32_t addr, const uint8_t *data,
                       uint32_t len)
{
    (void)ctx;
    if (addr > sizeof(extmem) || len > sizeof(extmem) - addr) {
        return -1;
    }
    memcpy(extmem + addr, data, len);
    return 0;
}

static const uint8_t *app_map(void *ctx, uint32_t addr, uint32_t len)
{
    (void)ctx;
    if (addr < BOOT_APP_START_ADDR || addr > BOOT_APP_FLASH_END
        || len > BOOT_APP_FLASH_END - addr) {
        return NULL;
    }
    return appmem + (addr - BOOT_APP_START_ADDR);
}

static int app_erase(void *ctx, uint32_t addr, uint32_t len)
{
    (void)ctx;
    if (addr < BOOT_APP_START_ADDR || addr > BOOT_APP_FLASH_END
        || len > BOOT_APP_FLASH_END - addr) {
        return -1;
    }
    erase_calls++;
    memset(appmem + (addr - BOOT_APP_START_ADDR), 0xFF, len);
    return 0;
}

static int app_program(void *ctx, uint32_t addr, const uint8_t *data,
                       uint32_t len)
{
    (void)ctx;
    if (addr < BOOT_APP_START_ADDR || addr > BOOT_APP_FLASH_END
        || len > BOOT_APP_FLASH_END - addr) {
        return -1;
    }
    program_calls++;
    memcpy(appmem + (addr - BOOT_APP_START_ADDR), data, len);
    return 0;
}

static const boot_guard_port_t port = {
    eeprom_read,
    eeprom_write,
    flash_read,
    flash_write,
    app_map,
    app_erase,
    app_program,
    NULL,
    NULL,
};

static void seed_image(void)
{
    nd_signed_hdr_t hdr;

    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = ND_OTA_HDR_MAGIC;
    hdr.format_ver = ND_OTA_FORMAT_VERSION;
    hdr.anti_rollback_counter = 7u;
    hdr.payload_len = (uint32_t)sizeof(payload_abc);
    memcpy(hdr.payload_sha256, vector_digest, sizeof(vector_digest));
    memcpy(hdr.ed25519_sig, vector_signature, sizeof(vector_signature));
    memset(appmem, 0xFF, sizeof(appmem));
    memcpy(appmem, &hdr, sizeof(hdr));
    memcpy(appmem + sizeof(hdr), payload_abc, sizeof(payload_abc));
}

static void reset_storage(void)
{
    memset(eeprom, 0xFF, sizeof(eeprom));
    memset(extmem, 0xFF, sizeof(extmem));
    erase_calls = 0u;
    program_calls = 0u;
    seed_image();
}

static const boot_attempt_record_t *stored_record(void)
{
    return (const boot_attempt_record_t *)(const void *)(eeprom
                                                         + BOOT_ATTEMPT_EEADDR);
}

static void assert_payload(uint32_t payload_addr)
{
    TEST_ASSERT_EQUAL_UINT32(BOOT_APP_START_ADDR + BOOT_SIGNED_HEADER_SIZE,
                             payload_addr);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(payload_abc,
                                  app_map(NULL, payload_addr, 3u), 3u);
}

void setUp(void)
{
    reset_storage();
}

void tearDown(void)
{
}

static void test_unconfirmed_image_rolls_back_after_three_boots(void)
{
    uint32_t payload_addr = 0u;
    uint32_t image_size = 0u;

    (void)vector_public_key;
    TEST_ASSERT_EQUAL_INT(
        0, boot_guard_prepare_update(&port, BOOT_APP_START_ADDR,
                                     BOOT_APP_CAPACITY));
    TEST_ASSERT_EQUAL_UINT32(0u, stored_record()->boot_attempt_counter);
    TEST_ASSERT_EQUAL_UINT32(0u, stored_record()->confirmed);

    TEST_ASSERT_EQUAL_INT(0, boot_guard_boot(&port, BOOT_APP_START_ADDR,
                                             BOOT_APP_CAPACITY, &payload_addr,
                                             &image_size));
    TEST_ASSERT_EQUAL_UINT32(1u, stored_record()->boot_attempt_counter);
    TEST_ASSERT_EQUAL_UINT32(0u, stored_record()->confirmed);
    TEST_ASSERT_EQUAL_UINT32(0u, erase_calls);
    assert_payload(payload_addr);

    TEST_ASSERT_EQUAL_INT(0, boot_guard_boot(&port, BOOT_APP_START_ADDR,
                                             BOOT_APP_CAPACITY, &payload_addr,
                                             &image_size));
    TEST_ASSERT_EQUAL_UINT32(2u, stored_record()->boot_attempt_counter);
    TEST_ASSERT_EQUAL_UINT32(0u, erase_calls);

    TEST_ASSERT_EQUAL_INT(0, boot_guard_boot(&port, BOOT_APP_START_ADDR,
                                             BOOT_APP_CAPACITY, &payload_addr,
                                             &image_size));
    TEST_ASSERT_TRUE(erase_calls > 0u);
    TEST_ASSERT_TRUE(program_calls > 0u);
    TEST_ASSERT_EQUAL_UINT32(0u, stored_record()->boot_attempt_counter);
    TEST_ASSERT_EQUAL_UINT32(1u, stored_record()->confirmed);
    TEST_ASSERT_EQUAL_UINT32(BOOT_SIGNED_HEADER_SIZE + 3u, image_size);
    assert_payload(payload_addr);
}

static void test_confirm_clears_attempts_and_stops_rollback(void)
{
    uint32_t payload_addr = 0u;
    uint32_t image_size = 0u;
    unsigned index;

    TEST_ASSERT_EQUAL_INT(0, boot_guard_boot(&port, BOOT_APP_START_ADDR,
                                             BOOT_APP_CAPACITY, &payload_addr,
                                             &image_size));
    TEST_ASSERT_EQUAL_UINT32(1u, stored_record()->boot_attempt_counter);
    TEST_ASSERT_EQUAL_INT(0, boot_guard_confirm_boot(&port));
    TEST_ASSERT_EQUAL_UINT32(0u, stored_record()->boot_attempt_counter);
    TEST_ASSERT_EQUAL_UINT32(1u, stored_record()->confirmed);

    for (index = 0u; index < 5u; index++) {
        TEST_ASSERT_EQUAL_INT(
            0, boot_guard_boot(&port, BOOT_APP_START_ADDR,
                               BOOT_APP_CAPACITY, &payload_addr,
                               &image_size));
        TEST_ASSERT_EQUAL_UINT32(0u, stored_record()->boot_attempt_counter);
    }
    TEST_ASSERT_EQUAL_UINT32(0u, erase_calls);
    assert_payload(payload_addr);
}

static void test_committed_update_needs_confirmation(void)
{
    uint32_t payload_addr = 0u;
    uint32_t image_size = 0u;

    TEST_ASSERT_EQUAL_INT(
        0, boot_guard_prepare_update(&port, BOOT_APP_START_ADDR,
                                     BOOT_APP_CAPACITY));
    TEST_ASSERT_EQUAL_INT(
        0, boot_guard_commit_update(&port, BOOT_APP_START_ADDR,
                                    BOOT_APP_CAPACITY,
                                    BOOT_SIGNED_HEADER_SIZE
                                        + (uint32_t)sizeof(payload_abc)));
    TEST_ASSERT_EQUAL_UINT32(0u, stored_record()->confirmed);
    TEST_ASSERT_EQUAL_INT(0, boot_guard_boot(&port, BOOT_APP_START_ADDR,
                                             BOOT_APP_CAPACITY, &payload_addr,
                                             &image_size));
    TEST_ASSERT_EQUAL_UINT32(1u, stored_record()->boot_attempt_counter);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_unconfirmed_image_rolls_back_after_three_boots);
    RUN_TEST(test_confirm_clears_attempts_and_stops_rollback);
    RUN_TEST(test_committed_update_needs_confirmation);
    return UNITY_END();
}
