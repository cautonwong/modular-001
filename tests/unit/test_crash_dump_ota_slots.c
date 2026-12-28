#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "components/core/crash_dump/nd_crash_dump.h"
#include "components/storage/ota_slots/nd_ota_slots.h"

static nd_crash_dump_record_t crash_record(void)
{
    nd_crash_dump_record_t rec;
    memset(&rec, 0, sizeof(rec));
    rec.magic = ND_CRASH_DUMP_MAGIC;
    rec.version = ND_CRASH_DUMP_VERSION;
    rec.fault_kind = ND_CRASH_FAULT_HARD;
    rec.active_task_id = 3u;
    rec.pc = 0x08001234u;
    rec.lr = 0x08005678u;
    rec.sp = 0x20001FF0u;
    rec.cfsr = 0x00000082u;
    rec.hfsr = 0x40000000u;
    rec.queue_high_watermark = 0x11223344u;
    rec.uptime_ms = 0xA1B2C3D4u;
    rec.reset_count = 7u;
    rec.reserved[0] = 0x5Au;
    return rec;
}

static void test_crash_dump_roundtrip_and_tamper(void)
{
    TEST_ASSERT_EQUAL_UINT32(0xCBF43926u,
                             nd_crash_dump_crc32((const uint8_t *)"123456789",
                                                 9u));
    nd_crash_dump_record_t rec = crash_record();
    uint8_t bytes[ND_CRASH_DUMP_BYTES];
    TEST_ASSERT_EQUAL_INT(-1, nd_crash_dump_encode(NULL, bytes));
    TEST_ASSERT_EQUAL_INT(-1, nd_crash_dump_encode(&rec, NULL));
    TEST_ASSERT_EQUAL_INT(0, nd_crash_dump_encode(&rec, bytes));
    nd_crash_dump_record_t out;
    memset(&out, 0, sizeof(out));
    TEST_ASSERT_EQUAL_INT(-1, nd_crash_dump_decode(NULL, &out));
    TEST_ASSERT_EQUAL_INT(-1, nd_crash_dump_decode(bytes, NULL));
    TEST_ASSERT_EQUAL_INT(0, nd_crash_dump_decode(bytes, &out));
    TEST_ASSERT_EQUAL_UINT32(rec.pc, out.pc);
    TEST_ASSERT_EQUAL_UINT32(rec.lr, out.lr);
    TEST_ASSERT_EQUAL_UINT32(rec.sp, out.sp);
    TEST_ASSERT_EQUAL_UINT32(rec.cfsr, out.cfsr);
    TEST_ASSERT_EQUAL_UINT32(rec.hfsr, out.hfsr);
    TEST_ASSERT_EQUAL_UINT32(rec.queue_high_watermark,
                             out.queue_high_watermark);
    TEST_ASSERT_EQUAL_UINT32(rec.uptime_ms, out.uptime_ms);
    TEST_ASSERT_EQUAL_UINT32(rec.reset_count, out.reset_count);
    TEST_ASSERT_EQUAL_UINT8(rec.reserved[0], out.reserved[0]);
    for (uint32_t index = 0u; index < ND_CRASH_DUMP_BYTES; index++) {
        uint8_t saved = bytes[index];
        bytes[index] ^= 0x01u;
        TEST_ASSERT_EQUAL_INT(-1, nd_crash_dump_decode(bytes, &out));
        bytes[index] = saved;
    }
    bytes[0] ^= 0xFFu;
    TEST_ASSERT_EQUAL_INT(-1, nd_crash_dump_decode(bytes, &out));
}

static void test_ota_normal_flow_and_persistence(void)
{
    nd_ota_slots_storage_t storage;
    nd_ota_slots_t *ctx = nd_ota_slots_init(&storage);
    TEST_ASSERT_NOT_NULL(ctx);
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_active_slot(ctx));
    TEST_ASSERT_EQUAL_INT(-1, nd_ota_slots_stage(ctx, 0u, 2u, 5u, 0x1111u));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_stage(ctx, 1u, 2u, 5u, 0x2222u));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_request_test(ctx, 3u));
    TEST_ASSERT_EQUAL_INT(-1, nd_ota_slots_confirm(ctx));
    TEST_ASSERT_EQUAL_INT(1, nd_ota_slots_boot_select(ctx));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_confirm(ctx));
    TEST_ASSERT_EQUAL_INT(1, nd_ota_slots_active_slot(ctx));
    TEST_ASSERT_EQUAL_INT(1, nd_ota_slots_confirmed_slot(ctx));
    TEST_ASSERT_EQUAL_UINT32(5u,
                             nd_ota_slots_confirmed_security_counter(ctx));
    uint32_t version = 0u;
    uint32_t sec = 0u;
    uint32_t crc = 0u;
    uint8_t state = 0u;
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_slot_info(ctx, 1u, &version, &sec,
                                                    &crc, &state));
    TEST_ASSERT_EQUAL_UINT32(2u, version);
    TEST_ASSERT_EQUAL_UINT32(5u, sec);
    TEST_ASSERT_EQUAL_UINT32(0x2222u, crc);
    TEST_ASSERT_EQUAL_UINT8(ND_OTA_SLOT_CONFIRMED, state);
    uint8_t encoded[ND_OTA_SLOTS_BYTES];
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_encode(ctx, encoded));
    nd_ota_slots_storage_t restored_storage;
    nd_ota_slots_t *restored =
        nd_ota_slots_decode(&restored_storage, encoded);
    TEST_ASSERT_NOT_NULL(restored);
    TEST_ASSERT_EQUAL_INT(1, nd_ota_slots_active_slot(restored));
    TEST_ASSERT_EQUAL_UINT32(5u,
                             nd_ota_slots_confirmed_security_counter(restored));
    TEST_ASSERT_EQUAL_INT(-1, nd_ota_slots_stage(restored, 0u, 3u, 4u, 0x3333u));
    for (uint32_t index = 0u; index < ND_OTA_SLOTS_BYTES; index++) {
        uint8_t saved = encoded[index];
        encoded[index] ^= 0x80u;
        TEST_ASSERT_NULL(nd_ota_slots_decode(&restored_storage, encoded));
        encoded[index] = saved;
    }
    TEST_ASSERT_EQUAL_INT(-1, nd_ota_slots_encode(NULL, encoded));
    TEST_ASSERT_NULL(nd_ota_slots_decode(NULL, encoded));

    /* A valid CRC must not rescue a structurally contradictory payload. */
    nd_ota_slots_storage_t pending_storage;
    nd_ota_slots_t *pending = nd_ota_slots_init(&pending_storage);
    TEST_ASSERT_NOT_NULL(pending);
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_stage(pending, 1u, 2u, 5u, 1u));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_request_test(pending, 2u));
    TEST_ASSERT_EQUAL_INT(1, nd_ota_slots_boot_select(pending));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_confirm(pending));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_stage(pending, 0u, 3u, 6u, 2u));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_request_test(pending, 2u));
    uint8_t contradictory[ND_OTA_SLOTS_BYTES];
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_encode(pending, contradictory));
    contradictory[21] = 0u;
    contradictory[22] = 0u;
    contradictory[23] = 0u;
    contradictory[24] = 0u;
    uint32_t payload_crc = nd_crash_dump_crc32(contradictory, 60u);
    contradictory[60] = (uint8_t)(payload_crc & 0xFFu);
    contradictory[61] = (uint8_t)((payload_crc >> 8) & 0xFFu);
    contradictory[62] = (uint8_t)((payload_crc >> 16) & 0xFFu);
    contradictory[63] = (uint8_t)((payload_crc >> 24) & 0xFFu);
    TEST_ASSERT_NULL(nd_ota_slots_decode(&restored_storage, contradictory));
}

static void test_ota_rollback_and_anti_rollback(void)
{
    nd_ota_slots_storage_t storage;
    nd_ota_slots_t *ctx = nd_ota_slots_init(&storage);
    TEST_ASSERT_NOT_NULL(ctx);
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_stage(ctx, 1u, 2u, 5u, 1u));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_request_test(ctx, 2u));
    TEST_ASSERT_EQUAL_INT(1, nd_ota_slots_boot_select(ctx));
    TEST_ASSERT_EQUAL_INT(1, nd_ota_slots_boot_select(ctx));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_boot_select(ctx));
    uint8_t state = 0u;
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_slot_info(ctx, 1u, NULL, NULL, NULL,
                                                    &state));
    TEST_ASSERT_EQUAL_UINT8(ND_OTA_SLOT_REVERTED, state);
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_active_slot(ctx));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_confirmed_slot(ctx));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_stage(ctx, 1u, 3u, 4u, 3u));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_stage(ctx, 1u, 3u, 5u, 3u));
    TEST_ASSERT_EQUAL_INT(-1, nd_ota_slots_request_test(ctx, 0u));
    TEST_ASSERT_EQUAL_INT(-1, nd_ota_slots_request_test(ctx, 9u));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_stage(ctx, 1u, 3u, 6u, 4u));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_request_test(ctx, 1u));
    TEST_ASSERT_EQUAL_INT(1, nd_ota_slots_boot_select(ctx));
    TEST_ASSERT_EQUAL_INT(0, nd_ota_slots_boot_select(ctx));
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crash_dump_roundtrip_and_tamper);
    RUN_TEST(test_ota_normal_flow_and_persistence);
    RUN_TEST(test_ota_rollback_and_anti_rollback);
    return UNITY_END();
}
