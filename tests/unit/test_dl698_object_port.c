#include "unity.h"

#include <string.h>

#include "application/adapters/dl698/fr_698.h"
#include "application/adapters/dl698/fr_698_internal.h"
#include "components/core/fifo/fifo.h"

struct fake_instance_t {
    uint8_t apdu_cache[64];
};

struct fake_pipeline_t {
    uint8_t id;
    void *ctx;
    void *in_queue;
    void *out_queue;
};

static int energy_calls;
static void *last_ctx;
static nd_dl698_object_req_t last_req;
static uint16_t last_capacity;
static int nd_get_calls;
static int nd_get_result;

void *nd_fr698_pipeline_ctx(const void *pipeline)
{
    return ((const struct fake_pipeline_t *)pipeline)->ctx;
}

uint8_t *nd_fr698_apdu_cache(void *instance)
{
    return ((struct fake_instance_t *)instance)->apdu_cache;
}

int16_t nd_get(void *instance, uint32_t oad, uint8_t *buf, uint16_t buf_size,
               void *ctx)
{
    static const uint8_t legacy_data[2] = { 0x11, 0x22 };

    (void)instance;
    (void)oad;
    (void)buf_size;
    (void)ctx;
    nd_get_calls++;
    memcpy(buf, legacy_data, sizeof(legacy_data));
    return (int16_t)nd_get_result;
}

uint16_t fr_698_rx_remaining(const struct context_698_t *ctx)
{
    if (ctx->apdu_rx_offset >= ctx->apdu_rx_len) {
        return 0;
    }
    return (uint16_t)(ctx->apdu_rx_len - ctx->apdu_rx_offset);
}

uint8_t axdr_decode(uint8_t type, const uint8_t *buf, uint16_t *len)
{
    (void)type;
    (void)buf;
    (void)len;
    return 0;
}

uint16_t axdr_get_len(const uint8_t *data, uint16_t remaining)
{
    (void)data;
    (void)remaining;
    return 0;
}

uint16_t axdr_record_len_get(uint8_t *data, uint16_t remaining,
                             uint16_t *rsd_len, uint16_t *rcsd_len)
{
    (void)data;
    (void)remaining;
    (void)rsd_len;
    (void)rcsd_len;
    return 0;
}

int rsd_decode(void *instance, void *pipeline, uint32_t oad,
               struct rsd_info_t *rsd_info)
{
    (void)instance;
    (void)pipeline;
    (void)oad;
    (void)rsd_info;
    return 0;
}

int rcsd_decode(void *instance, void *pipeline, uint32_t oad,
                uint32_t *rcsd_list)
{
    (void)instance;
    (void)pipeline;
    (void)oad;
    (void)rcsd_list;
    return 0;
}

int GET_record_sel_1(void *instance, uint32_t oad, uint8_t *buf,
                     struct rsd_info_t *rsd_info, uint32_t *rcsd_info,
                     uint16_t buf_size, void *ctx)
{
    (void)instance;
    (void)oad;
    (void)buf;
    (void)rsd_info;
    (void)rcsd_info;
    (void)buf_size;
    (void)ctx;
    return 0;
}

int GET_record_sel_2(void *instance, uint32_t oad, uint8_t *buf,
                     struct rsd_info_t *rsd_info, uint32_t *rcsd_info,
                     uint16_t buf_size, void *ctx)
{
    (void)instance;
    (void)oad;
    (void)buf;
    (void)rsd_info;
    (void)rcsd_info;
    (void)buf_size;
    (void)ctx;
    return 0;
}

int GET_record_sel_9(void *instance, uint32_t oad, uint8_t *buf,
                     struct rsd_info_t *rsd_info, uint32_t *rcsd_info,
                     uint16_t buf_size, void *ctx)
{
    (void)instance;
    (void)oad;
    (void)buf;
    (void)rsd_info;
    (void)rcsd_info;
    (void)buf_size;
    (void)ctx;
    return 0;
}

void ndv_memcopy(void *tb, void *sb, uint16_t length)
{
    memcpy(tb, sb, length);
}

uint32_t buf_to_uint32_msb(uint8_t *buf)
{
    return ((uint32_t)buf[0] << 24) | ((uint32_t)buf[1] << 16)
           | ((uint32_t)buf[2] << 8) | (uint32_t)buf[3];
}

int security_mode_word_check(void *instance, void *pipeline, uint8_t cmd,
                             uint32_t oad)
{
    (void)instance;
    (void)pipeline;
    (void)cmd;
    (void)oad;
    return 0;
}

static int fake_energy(void *ctx, const nd_dl698_object_req_t *req,
                       nd_dl698_object_rsp_t *rsp)
{
    last_ctx = ctx;
    energy_calls++;
    last_req = *req;
    last_capacity = rsp->capacity;
    rsp->data[0] = 0x05;
    rsp->data[1] = 0xab;
    rsp->data[2] = 0xcd;
    rsp->length = 3;
    return 0;
}

static int failing_energy(void *ctx, const nd_dl698_object_req_t *req,
                          nd_dl698_object_rsp_t *rsp)
{
    (void)ctx;
    (void)req;
    energy_calls++;
    rsp->length = 0;
    rsp->dar = DAR_OBJECT_UNDEF;
    return -1;
}

static const nd_dl698_object_port_t fake_port = {
    .energy = fake_energy,
};

static const nd_dl698_object_port_t failing_port = {
    .energy = failing_energy,
};

static int ctx_marker;

static int run_get(uint32_t oad, const nd_dl698_object_port_t *port,
                   uint8_t time_tag_valid, uint8_t *out, size_t out_size)
{
    struct context_698_t ctx;
    struct fake_pipeline_t pipeline;
    struct fake_instance_t instance;
    struct fifo_t fifo;
    uint8_t fifo_buf[64];
    nd_dl698_msg_t mesg;

    memset(&ctx, 0, sizeof(ctx));
    memset(&instance, 0, sizeof(instance));
    memset(&mesg, 0, sizeof(mesg));
    fifoBuf_init(&fifo, fifo_buf, sizeof(fifo_buf));

    ctx.apdu = &fifo;
    ctx.apdu_rx_len = 4;
    ctx.apdu_d_rx[0] = (uint8_t)(oad >> 24);
    ctx.apdu_d_rx[1] = (uint8_t)(oad >> 16);
    ctx.apdu_d_rx[2] = (uint8_t)(oad >> 8);
    ctx.apdu_d_rx[3] = (uint8_t)oad;
    ctx.timeTag_valid = time_tag_valid;
    ctx.channel = FR_698_CHL_PLC;
    ctx.service = GET_Request;
    ctx.choice = 1;
    ctx.object_port = port;
    ctx.apdu_cache = instance.apdu_cache;
    ctx.object_ctx = &ctx_marker;

    pipeline.ctx = &ctx;
    mesg.oad_n = 1;
    mesg.ctrl = 0x43;

    TEST_ASSERT_EQUAL_INT(1, fr_handle_get_request(&instance, &pipeline, &mesg));
    TEST_ASSERT_TRUE(fifo.wr <= out_size);
    memcpy(out, fifo.buf_ptr, fifo.wr);
    return fifo.wr;
}

void setUp(void)
{
    energy_calls = 0;
    last_ctx = NULL;
    nd_get_calls = 0;
    nd_get_result = 2;
    last_capacity = 0;
    memset(&last_req, 0, sizeof(last_req));
}

void tearDown(void)
{
}

static void test_energy_call_reaches_port(void)
{
    static const uint8_t expected[] = { 0x00, 0x00, 0x02, 0x01, 0x01,
                                        0x05, 0xab, 0xcd };
    uint8_t out[16];
    int written = run_get(0x00000201, &fake_port, 0, out, sizeof(out));

    TEST_ASSERT_EQUAL_INT(1, energy_calls);
    TEST_ASSERT_EQUAL_PTR(&ctx_marker, last_ctx);
    TEST_ASSERT_EQUAL_INT(0, nd_get_calls);
    TEST_ASSERT_EQUAL_HEX32(0x00000201, last_req.oad);
    TEST_ASSERT_EQUAL_HEX16(0x0000, last_req.oid);
    TEST_ASSERT_EQUAL_INT(ND_DL698_ACCESS_GET, last_req.access);
    TEST_ASSERT_EQUAL_INT(0, last_req.selector);
    TEST_ASSERT_EQUAL_INT(FR_698_CHL_PLC, last_req.channel);
    TEST_ASSERT_NULL(last_req.data);
    TEST_ASSERT_EQUAL_INT(0, last_req.data_len);
    TEST_ASSERT_EQUAL_INT(58, last_capacity);
    TEST_ASSERT_EQUAL_INT(8, written);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, out, sizeof(expected));
}

static void test_other_classes_keep_legacy_path(void)
{
    static const uint8_t expected[] = { 0x10, 0x00, 0x02, 0x00, 0x01,
                                        0x11, 0x22 };
    uint8_t out[16];
    int written = run_get(0x10000200, &fake_port, 0, out, sizeof(out));

    TEST_ASSERT_EQUAL_INT(0, energy_calls);
    TEST_ASSERT_EQUAL_INT(1, nd_get_calls);
    TEST_ASSERT_EQUAL_INT(7, written);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, out, sizeof(expected));
}

static void test_missing_port_falls_back_to_legacy(void)
{
    uint8_t out[16];
    int written = run_get(0x00000201, NULL, 0, out, sizeof(out));

    TEST_ASSERT_EQUAL_INT(0, energy_calls);
    TEST_ASSERT_EQUAL_INT(1, nd_get_calls);
    TEST_ASSERT_EQUAL_INT(7, written);
}

static void test_invalid_time_tag_rejects_before_port(void)
{
    static const uint8_t expected[] = { 0x00, 0x00, 0x02, 0x01, 0x00,
                                        DAR_TIME_TAG_INVALID };
    uint8_t out[16];
    int written = run_get(0x00000201, &fake_port, 2, out, sizeof(out));

    TEST_ASSERT_EQUAL_INT(0, energy_calls);
    TEST_ASSERT_EQUAL_INT(0, nd_get_calls);
    TEST_ASSERT_EQUAL_INT(6, written);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, out, sizeof(expected));
}

static void test_failing_port_reports_its_dar(void)
{
    static const uint8_t expected[] = { 0x00, 0x00, 0x02, 0x01, 0x00,
                                        DAR_OBJECT_UNDEF };
    uint8_t out[16];
    int written = run_get(0x00000201, &failing_port, 0, out, sizeof(out));

    TEST_ASSERT_EQUAL_INT(1, energy_calls);
    TEST_ASSERT_EQUAL_INT(0, nd_get_calls);
    TEST_ASSERT_EQUAL_INT(6, written);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, out, sizeof(expected));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_energy_call_reaches_port);
    RUN_TEST(test_other_classes_keep_legacy_path);
    RUN_TEST(test_missing_port_falls_back_to_legacy);
    RUN_TEST(test_invalid_time_tag_rejects_before_port);
    RUN_TEST(test_failing_port_reports_its_dar);
    return UNITY_END();
}
