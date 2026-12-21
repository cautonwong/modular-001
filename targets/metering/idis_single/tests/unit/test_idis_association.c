#include "unity.h"

#include <string.h>

#include "components/profiles/idis_pack3/cosem/nd_cosem_classes.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_port.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_objects.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_clock.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_calibration.h"
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
#include "components/profiles/idis_pack3/mapper_idis/generated/nd_idis_obis_table.h"

typedef struct {
    nd_obis_t ln;
    uint8_t class_id;
    uint8_t version;
} nd_assoc_seed_row_t;

_Static_assert(sizeof(nd_assoc_seed_row_t) == 8u,
               "association seed row must stay 8 bytes");

#include "nd_ic_association_seeds.inc"

static const nd_assoc_seed_row_t k_frozen_assoc_seeds[] = {
    { .ln = { 0, 0, 1, 0, 0, 255 }, .class_id = 8u, .version = 0u },
    { .ln = { 1, 0, 1, 8, 0, 255 }, .class_id = 3u, .version = 0u },
    { .ln = { 0, 0, 40, 0, 0, 255 }, .class_id = 15u, .version = 0u },
    { .ln = { 0, 0, 43, 0, 0, 255 }, .class_id = 64u, .version = 0u },
    { .ln = { 0, 0, 41, 0, 0, 255 }, .class_id = 17u, .version = 0u },
};

static const nd_obis_t k_frozen_default_sap_ln = { 0, 0, 40, 0, 0, 255 };

static nd_idis_objects_t objects;
static nd_dlms_datetime_t clock_now;
static uint8_t certificate_public_key[64];
static size_t certificate_public_len;

static int fake_clock_read(void *ctx, nd_dlms_datetime_t *out)
{
    (void)ctx;
    *out = clock_now;
    return 0;
}

static int fake_clock_write(void *ctx, const nd_dlms_datetime_t *value)
{
    (void)ctx;
    clock_now = *value;
    return 0;
}

static int fake_sha256(void *ctx, const uint8_t *in, size_t len,
                       uint8_t out[32])
{
    (void)ctx;
    (void)in;
    (void)len;
    for (int index = 0; index < 32; index++) {
        out[index] = 0x5A;
    }
    return 0;
}

static int fake_key_pair(void *ctx, uint8_t *public_key, size_t *public_len)
{
    (void)ctx;
    for (int index = 0; index < 64; index++) {
        public_key[index] = 0x11;
    }
    *public_len = 64;
    return 0;
}

static int fake_certificate_request(void *ctx, const uint8_t *public_key,
                                    size_t public_len, uint8_t *request,
                                    size_t *request_len)
{
    (void)ctx;
    certificate_public_len = public_len;
    memcpy(certificate_public_key, public_key,
           public_len < sizeof(certificate_public_key)
               ? public_len
               : sizeof(certificate_public_key));
    for (int index = 0; index < 32; index++) {
        request[index] = 0x22;
    }
    *request_len = 32;
    return 0;
}

void setUp(void)
{
    objects = (nd_idis_objects_t){0};
    nd_idis_association_init(&objects.association);
    nd_clock_port_t port = {.read = fake_clock_read, .write = fake_clock_write};
    nd_idis_clock_init(&objects.clock, &port);
}

void tearDown(void) {}

static void test_hls_reply_uses_crypto_port(void)
{
    nd_crypto_port_t crypto = {.sha256 = fake_sha256};
    nd_idis_association_bind_crypto(&objects.association, &crypto);
    uint8_t challenge[] = {ND_AXDR_OCTET_STRING, 4, 1, 2, 3, 4};
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, challenge, sizeof(challenge));
    uint8_t buffer[64];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&objects, 16,
                                               ND_IC_ASSOCIATION_LN,
                                               &ND_OBIS_ASSOCIATION, 1, &in,
                                               &out));
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_OCTET_STRING, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(32, buffer[1]);
    TEST_ASSERT_EQUAL_UINT8(0x5A, buffer[2]);
}

static void test_key_pair_and_certificate_request(void)
{
    nd_crypto_port_t crypto = {
        .key_pair_generate = fake_key_pair,
        .certificate_request = fake_certificate_request,
    };
    nd_idis_association_bind_crypto(&objects.association, &crypto);
    uint8_t parameter[2] = {ND_AXDR_INTEGER, 0};
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, parameter, sizeof(parameter));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&objects, 16,
                                               ND_IC_SECURITY_SETUP,
                                               &ND_OBIS_SECURITY_SETUP, 4, &in,
                                               NULL));
    nd_axdr_reader_init(&in, parameter, sizeof(parameter));
    uint8_t buffer[64];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&objects, 16,
                                               ND_IC_SECURITY_SETUP,
                                               &ND_OBIS_SECURITY_SETUP, 5, &in,
                                               &out));
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_OCTET_STRING, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(32, buffer[1]);
    TEST_ASSERT_EQUAL_UINT8(0x22, buffer[2]);
    TEST_ASSERT_EQUAL_size_t(64, certificate_public_len);
    TEST_ASSERT_EQUAL_UINT8(0x11, certificate_public_key[0]);
}

static void test_xdlms_context_info_shape(void)
{
    uint8_t buffer[64];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16,
                                            ND_IC_ASSOCIATION_LN,
                                            &ND_OBIS_ASSOCIATION, 5, NULL,
                                            &out));
    const uint8_t expected[] = {
        ND_AXDR_STRUCTURE, 6,
        ND_AXDR_BIT_STRING, 24, 0, 0, 0,
        ND_AXDR_LONG_UNSIGNED, 0, 0x7F,
        ND_AXDR_LONG_UNSIGNED, 0, 0x7F,
        ND_AXDR_UNSIGNED, 6,
        ND_AXDR_INTEGER, 0xFF,
        ND_AXDR_OCTET_STRING, 0,
    };
    TEST_ASSERT_EQUAL_UINT32(sizeof(expected), out.len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, buffer, sizeof(expected));
}

static void test_object_list_uses_standard_element(void)
{
    uint8_t buffer[256];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16,
                                            ND_IC_ASSOCIATION_LN,
                                            &ND_OBIS_ASSOCIATION, 2, NULL,
                                            &out));
    const uint8_t expected[] = {
        ND_AXDR_ARRAY, 5,
        ND_AXDR_STRUCTURE, 4,
        ND_AXDR_LONG_UNSIGNED, 0, 8,
        ND_AXDR_UNSIGNED, 0,
        ND_AXDR_OCTET_STRING, 6, 0, 0, 1, 0, 0, 255,
        ND_AXDR_STRUCTURE, 2,
        ND_AXDR_ARRAY, 1,
        ND_AXDR_STRUCTURE, 3,
        ND_AXDR_INTEGER, 2,
        ND_AXDR_ENUM, 3,
        ND_AXDR_NULL,
        ND_AXDR_ARRAY, 0,
        ND_AXDR_STRUCTURE, 4,
        ND_AXDR_LONG_UNSIGNED, 0, 3,
        ND_AXDR_UNSIGNED, 0,
        ND_AXDR_OCTET_STRING, 6, 1, 0, 1, 8, 0, 255,
        ND_AXDR_STRUCTURE, 2,
        ND_AXDR_ARRAY, 1,
        ND_AXDR_STRUCTURE, 3,
        ND_AXDR_INTEGER, 2,
        ND_AXDR_ENUM, 1,
        ND_AXDR_NULL,
        ND_AXDR_ARRAY, 0,
        ND_AXDR_STRUCTURE, 4,
        ND_AXDR_LONG_UNSIGNED, 0, 15,
        ND_AXDR_UNSIGNED, 0,
        ND_AXDR_OCTET_STRING, 6, 0, 0, 40, 0, 0, 255,
        ND_AXDR_STRUCTURE, 2,
        ND_AXDR_ARRAY, 1,
        ND_AXDR_STRUCTURE, 3,
        ND_AXDR_INTEGER, 1,
        ND_AXDR_ENUM, 1,
        ND_AXDR_NULL,
        ND_AXDR_ARRAY, 0,
        ND_AXDR_STRUCTURE, 4,
        ND_AXDR_LONG_UNSIGNED, 0, 64,
        ND_AXDR_UNSIGNED, 0,
        ND_AXDR_OCTET_STRING, 6, 0, 0, 43, 0, 0, 255,
        ND_AXDR_STRUCTURE, 2,
        ND_AXDR_ARRAY, 1,
        ND_AXDR_STRUCTURE, 3,
        ND_AXDR_INTEGER, 1,
        ND_AXDR_ENUM, 1,
        ND_AXDR_NULL,
        ND_AXDR_ARRAY, 0,
        ND_AXDR_STRUCTURE, 4,
        ND_AXDR_LONG_UNSIGNED, 0, 17,
        ND_AXDR_UNSIGNED, 0,
        ND_AXDR_OCTET_STRING, 6, 0, 0, 41, 0, 0, 255,
        ND_AXDR_STRUCTURE, 2,
        ND_AXDR_ARRAY, 1,
        ND_AXDR_STRUCTURE, 3,
        ND_AXDR_INTEGER, 1,
        ND_AXDR_ENUM, 1,
        ND_AXDR_NULL,
        ND_AXDR_ARRAY, 0,
    };
    TEST_ASSERT_EQUAL_UINT32(sizeof(expected), out.len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, buffer, sizeof(expected));
}

static void test_object_list_entries_exist_in_dispatch(void)
{
    const nd_assoc_state_t *state = &objects.association.association;
    for (uint16_t index = 0; index < state->base.count; index++) {
        const nd_idis_registry_entry_t *entry = &state->base.entries[index];
        uint8_t buffer[64];
        nd_axdr_writer_t out;
        nd_axdr_writer_init(&out, buffer, sizeof(buffer));
        TEST_ASSERT_EQUAL_INT(ND_OK,
                              nd_cosem_port_get(&objects, 16,
                                                entry->class_id, &entry->ln, 1,
                                                NULL, &out));
    }
    for (uint8_t index = 0; index < state->extra_count; index++) {
        const nd_assoc_object_t *entry = &state->extra[index];
        uint8_t buffer[64];
        nd_axdr_writer_t out;
        nd_axdr_writer_init(&out, buffer, sizeof(buffer));
        TEST_ASSERT_EQUAL_INT(ND_OK,
                              nd_cosem_port_get(&objects, 16,
                                                entry->class_id, &entry->ln, 1,
                                                NULL, &out));
    }
}

static void test_security_policy_rejects_integer(void)
{
    uint8_t input[] = {ND_AXDR_INTEGER, 1};
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, input, sizeof(input));
    TEST_ASSERT_EQUAL_INT(ND_ERR_TYPE_MISMATCH,
                          nd_cosem_port_set(&objects, 16,
                                            ND_IC_SECURITY_SETUP,
                                            &ND_OBIS_SECURITY_SETUP, 2, &in));
}

static void test_sap_assignment_rejects_unsigned(void)
{
    uint8_t input[] = {
        ND_AXDR_ARRAY, 1,
        ND_AXDR_STRUCTURE, 2,
        ND_AXDR_UNSIGNED, 16,
        ND_AXDR_OCTET_STRING, 6, 0, 0, 40, 0, 0, 255,
    };
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, input, sizeof(input));
    TEST_ASSERT_EQUAL_INT(ND_ERR_TYPE_MISMATCH,
                          nd_cosem_port_set(&objects, 16,
                                            ND_IC_SAP_ASSIGNMENT,
                                            &ND_OBIS_SAP_ASSIGNMENT, 2, &in));
}

static void test_add_object_rejects_integer_class_id(void)
{
    uint8_t input[] = {
        ND_AXDR_STRUCTURE, 4,
        ND_AXDR_INTEGER, 3,
        ND_AXDR_UNSIGNED, 0,
        ND_AXDR_OCTET_STRING, 6, 0, 0, 40, 0, 0, 255,
        ND_AXDR_STRUCTURE, 2,
        ND_AXDR_ARRAY, 0,
        ND_AXDR_ARRAY, 0,
    };
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, input, sizeof(input));
    TEST_ASSERT_EQUAL_INT(ND_ERR_TYPE_MISMATCH,
                          nd_cosem_port_action(&objects, 16,
                                               ND_IC_ASSOCIATION_LN,
                                               &ND_OBIS_ASSOCIATION, 3, &in,
                                               NULL));
}

static void test_add_and_remove_object_round_trip(void)
{
    uint8_t element[] = {
        ND_AXDR_STRUCTURE, 4,
        ND_AXDR_LONG_UNSIGNED, 0, 3,
        ND_AXDR_UNSIGNED, 0,
        ND_AXDR_OCTET_STRING, 6, 0, 0, 40, 0, 0, 255,
        ND_AXDR_STRUCTURE, 2,
        ND_AXDR_ARRAY, 0,
        ND_AXDR_ARRAY, 0,
    };
    uint16_t before = (uint16_t)(objects.association.association.base.count
                                 + objects.association.association.extra_count);
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, element, sizeof(element));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&objects, 16,
                                               ND_IC_ASSOCIATION_LN,
                                               &ND_OBIS_ASSOCIATION, 3, &in,
                                               NULL));
    TEST_ASSERT_EQUAL_UINT16(before + 1,
                             objects.association.association.base.count
                                 + objects.association.association.extra_count);
    nd_axdr_reader_init(&in, element, sizeof(element));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&objects, 16,
                                               ND_IC_ASSOCIATION_LN,
                                               &ND_OBIS_ASSOCIATION, 4, &in,
                                               NULL));
    TEST_ASSERT_EQUAL_UINT16(before,
                             objects.association.association.base.count
                                 + objects.association.association.extra_count);
}

static int assoc_obis_in_canonical_table(const nd_obis_t *ln)
{
    uint8_t raw[6];
    for (size_t i = 0; i < 6u; i++) {
        raw[i] = ((const uint8_t *)ln)[i];
    }
    return nd_idis_obis_supported(raw);
}

static void test_generated_association_seeds_match_frozen_golden(void)
{
    TEST_ASSERT_EQUAL_UINT32(16u, ND_ASSOC_DEFAULT_CLIENT_SAP);
    TEST_ASSERT_EQUAL_UINT32(5u, ND_ASSOC_SEED_COUNT);
    TEST_ASSERT_EQUAL_UINT32(5u, sizeof(k_frozen_assoc_seeds)
                                    / sizeof(k_frozen_assoc_seeds[0]));
    for (uint32_t i = 0; i < ND_ASSOC_SEED_COUNT; i++) {
        const nd_assoc_seed_row_t *actual = &nd_assoc_seed_rows[i];
        const nd_assoc_seed_row_t *frozen = &k_frozen_assoc_seeds[i];
        TEST_ASSERT_EQUAL_UINT8_ARRAY((const uint8_t *)&frozen->ln,
                                       (const uint8_t *)&actual->ln, 6);
        TEST_ASSERT_EQUAL_UINT8(frozen->class_id, actual->class_id);
        TEST_ASSERT_EQUAL_UINT8(frozen->version, actual->version);
        TEST_ASSERT_TRUE(assoc_obis_in_canonical_table(&actual->ln));
    }
    TEST_ASSERT_EQUAL_UINT8_ARRAY((const uint8_t *)&k_frozen_default_sap_ln,
                                   (const uint8_t *)&nd_assoc_default_sap_ln, 6);
    TEST_ASSERT_TRUE(assoc_obis_in_canonical_table(&nd_assoc_default_sap_ln));

    nd_idis_association_t state;
    nd_idis_association_init(&state);
    TEST_ASSERT_EQUAL_UINT16(16u, state.association.client_sap);
    TEST_ASSERT_EQUAL_UINT16(5u, state.association.base.count);
    for (uint32_t i = 0; i < ND_ASSOC_SEED_COUNT; i++) {
        TEST_ASSERT_EQUAL_UINT8(nd_assoc_seed_rows[i].class_id,
                                state.association.base.entries[i].class_id);
        TEST_ASSERT_EQUAL_UINT8(nd_assoc_seed_rows[i].version,
                                state.association.base.entries[i].version);
        TEST_ASSERT_EQUAL_UINT8_ARRAY(
            (const uint8_t *)&nd_assoc_seed_rows[i].ln,
            (const uint8_t *)&state.association.base.entries[i].ln, 6);
    }
    TEST_ASSERT_EQUAL_UINT8(1u, state.sap_count);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)ND_ASSOC_DEFAULT_CLIENT_SAP,
                            state.sap_list[0].sap);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(
        (const uint8_t *)&nd_assoc_default_sap_ln,
        (const uint8_t *)&state.sap_list[0].ln, 6);
}

static void test_registry_and_calibration_layout_stay_isolated(void)
{
    TEST_ASSERT_EQUAL_UINT32(0xD800u, ND_IDIS_REGISTRY_EEPROM_OFFSET);
    TEST_ASSERT_EQUAL_UINT32(0xE400u, ND_IDIS_CALIBRATION_OFFSET);
    TEST_ASSERT_EQUAL_UINT32(0xE800u, ND_IDIS_ENERGY_BASE_OFFSET);
    TEST_ASSERT_EQUAL_UINT32(0xEC00u, ND_IDIS_ENERGY_BASE_ALT_OFFSET);
    TEST_ASSERT_EQUAL_UINT32(2890u,
                             nd_idis_registry_blob_size(ND_IDIS_REGISTRY_MAX));
    TEST_ASSERT_TRUE(ND_IDIS_REGISTRY_EEPROM_OFFSET
                         + nd_idis_registry_blob_size(ND_IDIS_REGISTRY_MAX)
                     <= ND_IDIS_CALIBRATION_OFFSET);
    TEST_ASSERT_TRUE(ND_IDIS_CALIBRATION_OFFSET
                         + ND_IDIS_CALIBRATION_RECORD_SIZE
                     <= ND_IDIS_ENERGY_BASE_OFFSET);
}

static void test_generated_association_seeds_hold_invariants(void)
{
    TEST_ASSERT_TRUE(ND_ASSOC_SEED_COUNT > 0u);
    TEST_ASSERT_TRUE(ND_ASSOC_SEED_COUNT <= ND_IDIS_REGISTRY_MAX);
    TEST_ASSERT_TRUE(ND_ASSOC_SEED_COUNT <= 255u);
    TEST_ASSERT_TRUE(ND_ASSOC_DEFAULT_CLIENT_SAP <= 255u);
    for (uint32_t i = 0; i < ND_ASSOC_SEED_COUNT; i++) {
        TEST_ASSERT_TRUE(assoc_obis_in_canonical_table(
            &nd_assoc_seed_rows[i].ln));
        for (uint32_t j = i + 1u; j < ND_ASSOC_SEED_COUNT; j++) {
            TEST_ASSERT_FALSE(memcmp(&nd_assoc_seed_rows[i].ln,
                                     &nd_assoc_seed_rows[j].ln,
                                     sizeof(nd_obis_t)) == 0);
        }
    }
    TEST_ASSERT_TRUE(assoc_obis_in_canonical_table(&nd_assoc_default_sap_ln));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_hls_reply_uses_crypto_port);
    RUN_TEST(test_key_pair_and_certificate_request);
    RUN_TEST(test_xdlms_context_info_shape);
    RUN_TEST(test_object_list_uses_standard_element);
    RUN_TEST(test_object_list_entries_exist_in_dispatch);
    RUN_TEST(test_security_policy_rejects_integer);
    RUN_TEST(test_sap_assignment_rejects_unsigned);
    RUN_TEST(test_add_object_rejects_integer_class_id);
    RUN_TEST(test_add_and_remove_object_round_trip);
    RUN_TEST(test_generated_association_seeds_match_frozen_golden);
    RUN_TEST(test_generated_association_seeds_hold_invariants);
    RUN_TEST(test_registry_and_calibration_layout_stay_isolated);
    return UNITY_END();
}
