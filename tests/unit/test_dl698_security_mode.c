#include "unity.h"

#include <string.h>

#include "application/adapters/dl698/fr_698.h"
#include "application/adapters/dl698/fr_698_esam.h"
#include "application/adapters/dl698/parameter_port.h"
#include "components/core/ports/pipeline_view.h"
#include "domain/security/security_mode.h"
#include "support/fake_meter_base.h"

struct fake_pipeline_t {
    nd_pipeline_view_t view;
    struct context_698_t ctx;
};

static int explicit_read_result;
static uint16_t explicit_mode_value;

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

const nd_dl698_parameter_port_t *nd_fr698_parameter_port(void *instance)
{
    (void)instance;
    return &fake_parameter;
}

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
    pipeline->ctx.parameter = &fake_parameter;
    pipeline->ctx.channel = FR_698_CHL_RS485_1;
    pipeline->ctx.CA = 0x10;
    pipeline->ctx.security_choice = ND_SECURITY_CHOICE_PLAIN;
    pipeline->ctx.verification_choice = ND_SECURITY_AUTH_SID_MAC;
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

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_unreadable_explicit_table_falls_back_to_lookup);
    RUN_TEST(test_explicit_mode_is_used_when_read_succeeds);
    return UNITY_END();
}
