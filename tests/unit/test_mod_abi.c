#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "components/mod_abi/nd_mod_abi.h"
#include "components/mod_abi/nd_mod_header.h"
#include "components/mod_abi/nd_mod_slot.h"

/* Valid module image used by the acceptance cases. The 20-byte metadata is
 * the payload, so its SHA-256 is the envelope digest. The injected Ed25519
 * port recognises the recorded 0x5A signature; the bootloader supplies the
 * real verifier, exactly like components/services/ota_verify. */
static const uint8_t payload_digest[ND_OTA_SHA256_LEN] = {
    0xa5, 0x2e, 0x55, 0xf5, 0xfc, 0x88, 0x90, 0x55,
    0x8a, 0x81, 0x6b, 0x22, 0xa1, 0x4a, 0x19, 0x24,
    0x49, 0xf3, 0x61, 0xbd, 0x7e, 0xc4, 0xc1, 0x90,
    0x26, 0x68, 0x3c, 0x0d, 0x43, 0x9a, 0xd6, 0x5f
};

static const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN] = { 0x11 };
static const uint8_t signature_fill = 0x5A;

static void build_meta(nd_mod_meta_t *meta)
{
    memset(meta, 0, sizeof(*meta));
    meta->magic = ND_MOD_META_MAGIC;
    meta->abi_major = ND_MOD_ABI_MAJOR;
    meta->abi_minor = ND_MOD_ABI_MINOR;
    meta->required_flash_bytes = 4096u;
    meta->required_ram_bytes = 1024u;
    meta->capability_mask = ND_CAP_METER_READ | ND_CAP_LEDGER_WRITE;
}

static void build_image(nd_mod_hdr_t *image)
{
    memset(image, 0, sizeof(*image));
    image->envelope.magic = ND_OTA_HDR_MAGIC;
    image->envelope.format_ver = ND_OTA_FORMAT_VERSION;
    image->envelope.anti_rollback_counter = 7u;
    image->envelope.payload_len = (uint32_t)sizeof(nd_mod_meta_t);
    memcpy(image->envelope.payload_sha256, payload_digest,
           sizeof(payload_digest));
    memset(image->envelope.ed25519_sig, signature_fill,
           sizeof(image->envelope.ed25519_sig));
    build_meta(&image->meta);
}

static int accept_signature(void *ctx,
                            const uint8_t key[ND_OTA_PUBLIC_KEY_LEN],
                            const uint8_t sig[ND_OTA_SIGNATURE_LEN],
                            const uint8_t *message, size_t message_len)
{
    (void)ctx;
    (void)key;
    (void)message;
    if (message_len != ND_OTA_SIGNED_PREFIX_LEN) {
        return 0;
    }
    return sig[0] == signature_fill && sig[ND_OTA_SIGNATURE_LEN - 1u]
                                       == signature_fill;
}

static int reject_signature(void *ctx,
                            const uint8_t key[ND_OTA_PUBLIC_KEY_LEN],
                            const uint8_t sig[ND_OTA_SIGNATURE_LEN],
                            const uint8_t *message, size_t message_len)
{
    (void)ctx;
    (void)key;
    (void)sig;
    (void)message;
    (void)message_len;
    return 0;
}

static nd_ota_verify_port_t port_with(nd_ota_ed25519_verify_fn verify)
{
    nd_ota_verify_port_t port;

    port.verify = verify;
    port.ctx = NULL;
    port.public_key = public_key;
    return port;
}

static nd_mod_slot_limits_t limits(void)
{
    nd_mod_slot_limits_t value;

    value.flash_bytes = 4096u;
    value.ram_bytes = 1024u;
    return value;
}

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_generated_table_layout(void)
{
    uint32_t slot;

    TEST_ASSERT_EQUAL_UINT32(0x31444F4Du, ND_MOD_ABI_MAGIC);
    TEST_ASSERT_EQUAL_UINT32(1u, ND_MOD_ABI_MAJOR);
    TEST_ASSERT_EQUAL_UINT32(5u, ND_MOD_ABI_ENTRY_COUNT);
    TEST_ASSERT_EQUAL_UINT32(12u, (uint32_t)offsetof(nd_mod_abi_v1_t,
                                                     abi_crc32));
    TEST_ASSERT_EQUAL_UINT32((uint32_t)(ND_CAP_METER_READ
                                        | ND_CAP_LEDGER_WRITE),
                             nd_mod_method_caps(0u) | nd_mod_method_caps(2u));
    for (slot = 0u; slot < ND_MOD_ABI_ENTRY_COUNT; slot++) {
        TEST_ASSERT_NOT_EQUAL_UINT32(0u, nd_mod_method_caps(slot));
        TEST_ASSERT_NOT_EQUAL_UINT32(0xFFFFFFFFu,
                                     nd_mod_method_caps(slot));
    }
    TEST_ASSERT_EQUAL_UINT32(0xFFFFFFFFu, nd_mod_method_caps(5u));
}

static void test_accepts_a_signed_image(void)
{
    nd_mod_hdr_t image;
    nd_ota_verify_port_t port = port_with(accept_signature);
    nd_mod_slot_limits_t slot = limits();

    build_image(&image);
    TEST_ASSERT_EQUAL_INT(ND_MOD_OK,
                          nd_mod_verify_image(&port, &image, sizeof(image), 7u,
                                              &slot, ND_MOD_ABI_MAJOR,
                                              ND_MOD_ABI_MINOR,
                                              ND_CAP_METER_READ
                                                  | ND_CAP_LEDGER_WRITE));
}

static void test_rejects_a_bad_ed25519_signature(void)
{
    nd_mod_hdr_t image;
    nd_ota_verify_port_t port = port_with(reject_signature);
    nd_mod_slot_limits_t slot = limits();

    build_image(&image);
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_SIGNATURE,
                          nd_mod_verify_image(&port, &image, sizeof(image), 7u,
                                              &slot, ND_MOD_ABI_MAJOR,
                                              ND_MOD_ABI_MINOR, UINT32_MAX));
}

static void test_rejects_rollback(void)
{
    nd_mod_hdr_t image;
    nd_ota_verify_port_t port = port_with(accept_signature);
    nd_mod_slot_limits_t slot = limits();

    build_image(&image);
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_ROLLBACK,
                          nd_mod_verify_image(&port, &image, sizeof(image), 8u,
                                              &slot, ND_MOD_ABI_MAJOR,
                                              ND_MOD_ABI_MINOR, UINT32_MAX));
}

static void test_rejects_a_tampered_payload_digest(void)
{
    nd_mod_hdr_t image;
    nd_ota_verify_port_t port = port_with(accept_signature);
    nd_mod_slot_limits_t slot = limits();

    build_image(&image);
    image.meta.required_ram_bytes += 1u;
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_DIGEST,
                          nd_mod_verify_image(&port, &image, sizeof(image), 7u,
                                              &slot, ND_MOD_ABI_MAJOR,
                                              ND_MOD_ABI_MINOR, UINT32_MAX));
}

static void test_rejects_bad_envelope_and_length(void)
{
    nd_mod_hdr_t image;
    nd_ota_verify_port_t port = port_with(accept_signature);
    nd_mod_slot_limits_t slot = limits();

    build_image(&image);
    image.envelope.magic = 0u;
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_HEADER,
                          nd_mod_verify_image(&port, &image, sizeof(image), 7u,
                                              &slot, ND_MOD_ABI_MAJOR,
                                              ND_MOD_ABI_MINOR, UINT32_MAX));
    build_image(&image);
    image.envelope.format_ver = 99u;
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_HEADER,
                          nd_mod_verify_image(&port, &image, sizeof(image), 7u,
                                              &slot, ND_MOD_ABI_MAJOR,
                                              ND_MOD_ABI_MINOR, UINT32_MAX));
    build_image(&image);
    image.envelope.payload_len += 1u;
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_LENGTH,
                          nd_mod_verify_image(&port, &image, sizeof(image), 7u,
                                              &slot, ND_MOD_ABI_MAJOR,
                                              ND_MOD_ABI_MINOR, UINT32_MAX));
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_LENGTH,
                          nd_mod_verify_image(&port, &image,
                                              sizeof(nd_signed_hdr_t), 7u,
                                              &slot, ND_MOD_ABI_MAJOR,
                                              ND_MOD_ABI_MINOR, UINT32_MAX));
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_HEADER,
                          nd_mod_verify_image(NULL, &image, sizeof(image), 7u,
                                              &slot, ND_MOD_ABI_MAJOR,
                                              ND_MOD_ABI_MINOR, UINT32_MAX));
}

static void test_metadata_magic_and_abi_rejection(void)
{
    nd_mod_meta_t meta;
    nd_mod_slot_limits_t slot = limits();

    build_meta(&meta);
    TEST_ASSERT_EQUAL_INT(ND_MOD_OK,
                          nd_mod_check_meta(&meta, &slot, ND_MOD_ABI_MAJOR,
                                            ND_MOD_ABI_MINOR, UINT32_MAX));
    meta.magic = 0u;
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_HEADER,
                          nd_mod_check_meta(&meta, &slot, ND_MOD_ABI_MAJOR,
                                            ND_MOD_ABI_MINOR, UINT32_MAX));
    build_meta(&meta);
    meta.abi_major = (uint16_t)(ND_MOD_ABI_MAJOR + 1u);
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_ABI_MAJOR,
                          nd_mod_check_meta(&meta, &slot, ND_MOD_ABI_MAJOR,
                                            ND_MOD_ABI_MINOR, UINT32_MAX));
    build_meta(&meta);
    meta.abi_minor = (uint16_t)(ND_MOD_ABI_MINOR + 1u);
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_ABI_MINOR,
                          nd_mod_check_meta(&meta, &slot, ND_MOD_ABI_MAJOR,
                                            ND_MOD_ABI_MINOR, UINT32_MAX));
    TEST_ASSERT_EQUAL_INT(ND_MOD_OK,
                          nd_mod_check_meta(&meta, &slot, ND_MOD_ABI_MAJOR,
                                            (uint16_t)(ND_MOD_ABI_MINOR + 1u),
                                            UINT32_MAX));
}

static void test_slot_capacity_and_acl_denial(void)
{
    nd_mod_meta_t meta;
    nd_mod_slot_limits_t slot = limits();

    build_meta(&meta);
    meta.required_flash_bytes = slot.flash_bytes + 1u;
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_FLASH,
                          nd_mod_check_meta(&meta, &slot, ND_MOD_ABI_MAJOR,
                                            ND_MOD_ABI_MINOR, UINT32_MAX));
    build_meta(&meta);
    meta.required_ram_bytes = slot.ram_bytes + 1u;
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_RAM,
                          nd_mod_check_meta(&meta, &slot, ND_MOD_ABI_MAJOR,
                                            ND_MOD_ABI_MINOR, UINT32_MAX));
    build_meta(&meta);
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_ACL,
                          nd_mod_check_meta(&meta, &slot, ND_MOD_ABI_MAJOR,
                                            ND_MOD_ABI_MINOR,
                                            ND_CAP_METER_READ));
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_HEADER,
                          nd_mod_check_meta(NULL, &slot, ND_MOD_ABI_MAJOR,
                                            ND_MOD_ABI_MINOR, UINT32_MAX));
}

static void test_pointer_bounds(void)
{
    const uintptr_t base = 0x20000000u;
    const size_t size = 256u;

    TEST_ASSERT_TRUE(nd_mod_ptr_in_slot(base, size, base, 0u));
    TEST_ASSERT_TRUE(nd_mod_ptr_in_slot(base, size, base, size));
    TEST_ASSERT_TRUE(nd_mod_ptr_in_slot(base, size, base + size, 0u));
    TEST_ASSERT_TRUE(nd_mod_ptr_in_slot(base, size, base + size - 1u, 1u));
    /* One byte past the slot, underflow, overlong and zero-size cases. */
    TEST_ASSERT_FALSE(nd_mod_ptr_in_slot(base, size, base + size, 1u));
    TEST_ASSERT_FALSE(nd_mod_ptr_in_slot(base, size, base + size + 1u, 0u));
    TEST_ASSERT_FALSE(nd_mod_ptr_in_slot(base, size, base - 1u, 0u));
    TEST_ASSERT_FALSE(nd_mod_ptr_in_slot(base, size, base, size + 1u));
    TEST_ASSERT_FALSE(nd_mod_ptr_in_slot(base, size, base, SIZE_MAX));
    TEST_ASSERT_FALSE(nd_mod_ptr_in_slot(base, 0u, base, 1u));
    TEST_ASSERT_TRUE(nd_mod_ptr_in_slot(base, 0u, base, 0u));
    TEST_ASSERT_FALSE(nd_mod_ptr_in_slot(SIZE_MAX - 3u, 8u, 0u, 0u));
}

static void test_slot_table_without_heap(void)
{
    nd_mod_slot_t slots[4];
    nd_mod_slot_table_t table;
    nd_mod_slot_table_t oversized;
    uint32_t i;

    for (i = 0u; i < 4u; i++) {
        slots[i].flash_base = 0x1000u + (uintptr_t)i * 0x1000u;
        slots[i].flash_bytes = 0x1000u;
        slots[i].ram_base = 0x20000000u + (uintptr_t)i * 0x100u;
        slots[i].ram_bytes = 0x100u;
    }
    TEST_ASSERT_EQUAL_INT(-1, nd_mod_slot_table_init(NULL, slots, 4u));
    TEST_ASSERT_EQUAL_INT(-1, nd_mod_slot_table_init(&table, NULL, 4u));
    TEST_ASSERT_EQUAL_INT(-1, nd_mod_slot_table_init(&table, slots, 0u));
    TEST_ASSERT_EQUAL_INT(-1, nd_mod_slot_table_init(&oversized, slots, 33u));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_table_init(&table, slots, 4u));
    TEST_ASSERT_EQUAL_UINT32(0u, nd_mod_slot_active_mask(&table));

    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_activate(&table, 2u));
    TEST_ASSERT_EQUAL_UINT32(1u << 2u, nd_mod_slot_active_mask(&table));
    TEST_ASSERT_TRUE(nd_mod_slot_is_active(&table, 2u));
    TEST_ASSERT_FALSE(nd_mod_slot_is_active(&table, 1u));
    TEST_ASSERT_EQUAL_INT(-1, nd_mod_slot_activate(&table, 4u));

    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_isolate(&table, 2u));
    TEST_ASSERT_EQUAL_UINT32(0u, nd_mod_slot_active_mask(&table));

    TEST_ASSERT_TRUE(nd_mod_slot_image_fits(&table, 1u, 0x1000u, 0x100u));
    TEST_ASSERT_FALSE(nd_mod_slot_image_fits(&table, 1u, 0x1001u, 0x100u));
    TEST_ASSERT_FALSE(nd_mod_slot_image_fits(&table, 1u, 0x1000u, 0x101u));

    TEST_ASSERT_TRUE(nd_mod_slot_ptr_valid(&table, 1u,
                                           0x20000100u, 0x100u));
    TEST_ASSERT_FALSE(nd_mod_slot_ptr_valid(&table, 1u,
                                            0x20000100u, 0x101u));
    TEST_ASSERT_FALSE(nd_mod_slot_ptr_valid(&table, 1u,
                                            0x200000FFu, 1u));
    TEST_ASSERT_FALSE(nd_mod_slot_ptr_valid(&table, 9u, 0x20000100u, 1u));
}

static void test_image_larger_than_the_slot_is_rejected(void)
{
    nd_mod_hdr_t image;
    nd_mod_slot_limits_t slot = limits();
    nd_ota_verify_port_t port = port_with(accept_signature);

    build_image(&image);
    /* The declared metadata is small but the whole signed image must fit. */
    slot.flash_bytes = 64u;
    TEST_ASSERT_EQUAL_INT(ND_MOD_ERR_LENGTH,
                          nd_mod_verify_image(&port, &image, sizeof(image),
                                              7u, &slot, ND_MOD_ABI_MAJOR,
                                              ND_MOD_ABI_MINOR, UINT32_MAX));
}

static void test_slot_table_rejects_overlap_and_wrap(void)
{
    nd_mod_slot_table_t table;
    nd_mod_slot_t overlap[2] = {
        { 0x00040000u, 0x10000u, 0x20018000u, 0x2000u },
        { 0x00050000u, 0x10000u, 0x20019000u, 0x2000u },
    };
    nd_mod_slot_t wrap[1] = {
        { 0x00040000u, 0x10000u, (uintptr_t)(UINTPTR_MAX - 0xFFu), 0x200u },
    };

    TEST_ASSERT_EQUAL_INT(-1, nd_mod_slot_table_init(&table, overlap, 2u));
    TEST_ASSERT_EQUAL_INT(-1, nd_mod_slot_table_init(&table, wrap, 1u));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_generated_table_layout);
    RUN_TEST(test_accepts_a_signed_image);
    RUN_TEST(test_rejects_a_bad_ed25519_signature);
    RUN_TEST(test_rejects_rollback);
    RUN_TEST(test_rejects_a_tampered_payload_digest);
    RUN_TEST(test_rejects_bad_envelope_and_length);
    RUN_TEST(test_metadata_magic_and_abi_rejection);
    RUN_TEST(test_slot_capacity_and_acl_denial);
    RUN_TEST(test_pointer_bounds);
    RUN_TEST(test_slot_table_without_heap);
    RUN_TEST(test_image_larger_than_the_slot_is_rejected);
    RUN_TEST(test_slot_table_rejects_overlap_and_wrap);
    return UNITY_END();
}
