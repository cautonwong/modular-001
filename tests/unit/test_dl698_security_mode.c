#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/fr_698.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "components/protocol/dl698/fr_698_internal.h"
#include "components/protocol/dl698/parameter_port.h"
#include "components/core/ports/pipeline_view.h"
#include "domain/security/security_mode.h"
#include "domain/security/security_request.h"
#include "support/fake_meter_base.h"
#include "targets/stategrid_meter/app/dl698_security_port.h"

struct fake_pipeline_t {
    nd_pipeline_view_t view;
    struct context_698_t ctx;
};

static int explicit_read_result;
static uint16_t explicit_mode_value;
static nd_dl698_security_ctx_t security_ctx;

static int fake_parameter_read(void *ctx, dl698_parameter_t parameter,
                               uint8_t *buffer, size_t length)
{
    (void)ctx;
    if (parameter == DL698_PARAM_SECURITY_MODE_EN) {
        if (length < 1) {
            return -1;
        }
        buffer[0] = 1;
        return 0;
    }
    if (parameter == DL698_PARAM_SECURITY_MODE_EXDATA) {
        if (explicit_read_result != 0) {
            return explicit_read_result;
        }
        buffer[0] = 1;
        buffer[1] = 0xFE;
        buffer[2] = 0xFF;
        buffer[3] = (uint8_t)(explicit_mode_value & 0xFF);
        buffer[4] = (uint8_t)(explicit_mode_value >> 8);
        return 0;
    }
    return -1;
}

static const nd_dl698_parameter_port_t fake_parameter = {
    .ctx = NULL,
    .read = fake_parameter_read,
};

void *nd_fr698_pipeline_ctx(const void *pipeline)
{
    return (void *)pipeline;
}

uint8_t *nd_fr698_apdu_cache(void *instance)
{
    static uint8_t cache[64];
    (void)instance;
    return cache;
}

uint8_t axdr_decode(uint8_t type, const uint8_t *buf, uint16_t *len)
{
    (void)type;
    (void)buf;
    (void)len;
    return 0;
}

int fr_698_esam_verify(void *instance, void *pipeline, nd_dl698_msg_t *mesg)
{
    (void)instance;
    (void)pipeline;
    (void)mesg;
    return -1;
}

uint16_t buf_to_uint16_lsb(uint8_t *buf)
{
    return (uint16_t)(buf[0] | ((uint16_t)buf[1] << 8));
}

static void setup_pipeline(struct fake_pipeline_t *pipeline)
{
    static uint8_t cache[64];

    memset(pipeline, 0, sizeof(*pipeline));
    pipeline->view.ctx = &pipeline->ctx;
    pipeline->ctx.apdu_cache = cache;
    pipeline->ctx.channel = FR_698_CHL_RS485_1;
    pipeline->ctx.CA = 0x10;
    pipeline->ctx.security_choice = ND_SECURITY_CHOICE_PLAIN;
    pipeline->ctx.verification_choice = ND_SECURITY_AUTH_SID_MAC;

    security_ctx.instance = NULL;
    security_ctx.parameter = &fake_parameter;
    pipeline->ctx.security_port = dl698_security_port();
    pipeline->ctx.security_ctx = &security_ctx;
}

void setUp(void)
{
    test_meter_base_reset();
    explicit_read_result = -1;
    explicit_mode_value = 0x8000;
}

void tearDown(void)
{
}

static void test_unreadable_explicit_table_falls_back_to_lookup(void)
{
    struct fake_pipeline_t pipeline;

    setup_pipeline(&pipeline);
    explicit_read_result = -1;

    /* The lookup table marks 0xFFFE GET_CIPHER_MAC. A plain GET must be
     * denied; treating the failed explicit read as success would allow it. */
    TEST_ASSERT_EQUAL_INT(
        -DAR_SECURITY_AUTH_NOT_MATCH,
        security_mode_word_check(NULL, &pipeline, ND_SECURITY_CMD_GET,
                                 0xFFFE0200u));
}

static void test_explicit_mode_is_used_when_read_succeeds(void)
{
    struct fake_pipeline_t pipeline;

    setup_pipeline(&pipeline);
    explicit_read_result = 0;
    explicit_mode_value = 0x8000;

    TEST_ASSERT_EQUAL_INT(
        1, security_mode_word_check(NULL, &pipeline, ND_SECURITY_CMD_GET,
                                    0xFFFE0200u));
}

static void test_wire_choices_map_to_semantic_values(void)
{
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_CHOICE_PLAIN,
                            security_choice_from_wire(0u));
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_CHOICE_CIPHER,
                            security_choice_from_wire(1u));
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_CHOICE_NONE,
                            security_choice_from_wire(0xFFu));
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_AUTH_SID_MAC,
                            security_verification_from_wire(0u));
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_AUTH_RN,
                            security_verification_from_wire(1u));
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_AUTH_RN_MAC,
                            security_verification_from_wire(2u));
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_AUTH_SID,
                            security_verification_from_wire(3u));
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_SA_WILDCARD,
                            security_sa_from_wire(1u));
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_SA_GROUP,
                            security_sa_from_wire(2u));
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_SA_BROADCAST,
                            security_sa_from_wire(3u));
    TEST_ASSERT_EQUAL_UINT8(ND_SECURITY_SA_UNICAST,
                            security_sa_from_wire(0u));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_unreadable_explicit_table_falls_back_to_lookup);
    RUN_TEST(test_explicit_mode_is_used_when_read_succeeds);
    RUN_TEST(test_wire_choices_map_to_semantic_values);
    return UNITY_END();
}
