#include "unity.h"

#include <string.h>
#include <time.h>

/* Include the engine translation unit so the static security_wrap entry is
 * reachable: the verify port is still a product-scheduled stub, so a secured
 * session cannot drive the wrap through the public pipeline yet. The test
 * fakes only the ESAM encode port and pins the header capacity. */
#include "components/protocol/dl698/nd698_engine.c"

uint32_t rtc_mktime(struct tm *t)
{
    (void)t;
    return 0;
}

static uint16_t fake_out_len;
static uint8_t fake_result;
static int fake_encode(void *ctx, const nd_dl698_esam_encode_req_t *req,
                       nd_dl698_esam_encode_rsp_t *rsp)
{
    (void)ctx;
    (void)req;
    rsp->result = fake_result;
    rsp->out_len = fake_out_len;
    rsp->mac_len = 0;
    return 0;
}

static const nd_dl698_esam_port_t fake_port = {
    .verify = NULL,
    .encode = fake_encode,
    .report_sign = NULL,
};

static nd698_engine_t engine;
static uint8_t scratch[256];

void setUp(void)
{
    memset(&engine, 0, sizeof(engine));
    memset(scratch, 0, sizeof(scratch));
    engine.bind.esam_port = &fake_port;
    engine.bind.scratch = (nd_mut_span_t){ scratch, sizeof(scratch), 0 };
    fake_result = 1;
    fake_out_len = 0;
}

void tearDown(void)
{
}

static nd698_esam_fields_t wrap_fields(uint8_t security_choice)
{
    nd698_esam_fields_t fields;

    memset(&fields, 0, sizeof(fields));
    fields.raw_security_choice = security_choice;
    fields.raw_verification = 0;
    return fields;
}

static void test_wrap_header_uses_three_length_bytes_at_256(void)
{
    nd698_esam_fields_t fields = wrap_fields(1);
    uint16_t len = 10;

    fake_out_len = 256;
    memset(engine.response, 0x5A, 400);
    TEST_ASSERT_EQUAL_INT(1, security_wrap(&engine, &len, &fields));
    TEST_ASSERT_EQUAL_UINT8(ND698_SVC_SECURITY_RESPONSE, engine.response[0]);
    TEST_ASSERT_EQUAL_UINT8(1, engine.response[1]);
    TEST_ASSERT_EQUAL_UINT8(0x82, engine.response[2]);
    TEST_ASSERT_EQUAL_UINT8(0x01, engine.response[3]);
    TEST_ASSERT_EQUAL_UINT8(0x00, engine.response[4]);
    TEST_ASSERT_EQUAL_UINT16(5u + 257u, len);
}

static void test_wrap_rejects_a_length_beyond_the_response_capacity(void)
{
    nd698_esam_fields_t fields = wrap_fields(1);
    uint16_t len = 10;

    fake_out_len = 65535;
    memset(engine.response, 0x5A, 400);
    TEST_ASSERT_EQUAL_INT(0, security_wrap(&engine, &len, &fields));
    TEST_ASSERT_EQUAL_UINT16(10, len);
    TEST_ASSERT_EQUAL_UINT8(0x5A, engine.response[0]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_wrap_header_uses_three_length_bytes_at_256);
    RUN_TEST(test_wrap_rejects_a_length_beyond_the_response_capacity);
    return UNITY_END();
}
