#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/nd698_object.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/protocol/dl698/nd_dl698_security_port.h"

/* One fake product context behind every object method. GET copies the
 * configured bytes; SET/ACTION report success without response bytes. */
typedef struct {
    nd_dl698_object_req_t last;
    uint16_t calls;
    uint8_t last_tag;
    uint8_t no_reply;
    int dar[8];
    const uint8_t *data[8];
    uint16_t data_len[8];
} fake_object_t;

enum {
    TAG_ENERGY = 0,
    TAG_DEMAND = 1,
    TAG_PARAMETER = 2,
    TAG_EVENT = 3,
    TAG_FREEZE = 4,
    TAG_CONTROL = 5,
    TAG_MONITOR = 6,
    TAG_OTHER = 7
};

static int fake_call(void *ctx, const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp, uint8_t tag, uint8_t idx)
{
    fake_object_t *fake = ctx;
    uint16_t copy;

    fake->last = *req;
    fake->last_tag = tag;
    fake->calls++;
    rsp->no_reply = fake->no_reply;

    if (fake->dar[idx] > 0) {
        rsp->dar = (int16_t)fake->dar[idx];
        return -1;
    }
    if (req->access != ND_DL698_ACCESS_GET) {
        rsp->length = 0;
        return 0;
    }
    copy = fake->data_len[idx];
    if (copy > rsp->capacity) {
        copy = rsp->capacity;
    }
    if (copy > 0) {
        memcpy(rsp->data, fake->data[idx], copy);
    }
    rsp->length = fake->data_len[idx];
    return (int)fake->data_len[idx];
}

#define FAKE_METHOD(name, tag, idx)                                          \
    static int name(void *ctx, const nd_dl698_object_req_t *req,              \
                    nd_dl698_object_rsp_t *rsp)                              \
    {                                                                        \
        return fake_call(ctx, req, rsp, (tag), (idx));                       \
    }

FAKE_METHOD(fake_energy, TAG_ENERGY, TAG_ENERGY)
FAKE_METHOD(fake_demand, TAG_DEMAND, TAG_DEMAND)
FAKE_METHOD(fake_parameter, TAG_PARAMETER, TAG_PARAMETER)
FAKE_METHOD(fake_event, TAG_EVENT, TAG_EVENT)
FAKE_METHOD(fake_freeze, TAG_FREEZE, TAG_FREEZE)
FAKE_METHOD(fake_control, TAG_CONTROL, TAG_CONTROL)
FAKE_METHOD(fake_monitor, TAG_MONITOR, TAG_MONITOR)
FAKE_METHOD(fake_other, TAG_OTHER, TAG_OTHER)

static const nd_dl698_object_port_t fake_port = {
    .energy = fake_energy,
    .demand = fake_demand,
    .parameter = fake_parameter,
    .event = fake_event,
    .freeze = fake_freeze,
    .control = fake_control,
    .monitor = fake_monitor,
    .other = fake_other,
};

typedef struct {
    nd_dl698_security_access_t last;
    uint16_t calls;
    uint32_t deny_oad;
    uint8_t deny;
} fake_security_t;

static int fake_mode_check(void *ctx, const nd_dl698_security_access_t *access)
{
    fake_security_t *fake = ctx;

    fake->last = *access;
    fake->calls++;
    if ((fake->deny != 0) && (access->oad == fake->deny_oad)) {
        return ND_DL698_SEC_DENY_RW;
    }
    return ND_DL698_SEC_ALLOW;
}

static const nd_dl698_security_port_t fake_security_port = {
    .mode_check = fake_mode_check,
    .request_check = NULL,
};

static nd698_request_t make_request(uint8_t choice, const uint8_t *body,
                                    uint16_t body_len)
{
    nd698_request_t req;

    memset(&req, 0, sizeof(req));
    req.service = ND698_SVC_GET_REQUEST;
    req.choice = choice;
    req.piid = 0x11;
    req.header.ca = 0x10;
    req.header.sa = 0x10;
    req.channel = ND698_CHL_RS485_1;
    req.oads.ptr = body;
    req.oads.len = body_len;
    req.security_choice = 0xff;
    req.verification_choice = 0xff;
    return req;
}

static nd698_engine_bind_t make_bind(fake_object_t *objects,
                                     fake_security_t *security,
                                     nd_mut_span_t scratch)
{
    nd698_engine_bind_t bind;

    memset(&bind, 0, sizeof(bind));
    bind.object_port = &fake_port;
    bind.object_ctx = objects;
    bind.security_port = &fake_security_port;
    bind.security_ctx = security;
    bind.scratch = scratch;
    bind.channel = ND698_CHL_RS485_1;
    return bind;
}

void setUp(void) {}
void tearDown(void) {}

/* GET-Request-Normal: OAD echo, flag 1, product data. */
static void test_get_single_success(void)
{
    static const uint8_t body[] = { 0x20, 0x01, 0x02, 0x00 };
    static const uint8_t answer[] = { 0x11, 0x22, 0x33 };
    static const uint8_t expected[] = { 0x20, 0x01, 0x02, 0x00, 0x01,
                                        0x11, 0x22, 0x33 };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    objects.data[TAG_PARAMETER] = answer;
    objects.data_len[TAG_PARAMETER] = sizeof(answer);
    bind = make_bind(&objects, &security, scratch);
    req.channel = ND698_CHL_IR; /* the port field follows bind.channel */

    result = nd698_object_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_INT(DAR_SUCCESS, result.dar);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT8(TAG_PARAMETER, objects.last_tag);
    TEST_ASSERT_EQUAL_HEX32(0x20010200u, objects.last.oad);
    TEST_ASSERT_EQUAL_HEX16(0x2001, objects.last.oid);
    TEST_ASSERT_EQUAL_UINT8(ND_DL698_ACCESS_GET, objects.last.access);
    TEST_ASSERT_EQUAL_HEX8(0x10, objects.last.ca);
    TEST_ASSERT_EQUAL_HEX8(0x10, objects.last.sa);
    TEST_ASSERT_EQUAL_UINT8(ND698_CHL_RS485_1, objects.last.channel);
    TEST_ASSERT_NULL(objects.last.data);
    TEST_ASSERT_EQUAL_UINT16(0, objects.last.data_len);
    TEST_ASSERT_EQUAL_UINT8(0, objects.last.selector);
    TEST_ASSERT_EQUAL_UINT8(0, objects.last.no_context);
    TEST_ASSERT_EQUAL_HEX8(0xff, objects.last.security_choice);
    TEST_ASSERT_EQUAL_UINT8(0, objects.last.time_tag_valid);
}

/* GET-Request-NormalList: the engine writes count 3, then each item is an
 * OAD echo, flag and data or DAR. Body here starts at the first OAD. */
static void test_get_normal_list(void)
{
    static const uint8_t body[] = {
        0x03,
        0x20, 0x01, 0x02, 0x00,
        0x00, 0x01, 0x02, 0x00,
        0x90, 0x01, 0x02, 0x00
    };
    static const uint8_t answer[] = { 0xaa };
    static const uint8_t expected[] = {
        0x20, 0x01, 0x02, 0x00, 0x01, 0xaa,
        0x00, 0x01, 0x02, 0x00, 0x00, 0x06,
        0x90, 0x01, 0x02, 0x00, 0x00, 0x06
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(2, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    objects.data[TAG_PARAMETER] = answer;
    objects.data_len[TAG_PARAMETER] = sizeof(answer);
    objects.dar[TAG_ENERGY] = DAR_OBJECT_NOT_EXIST;
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(2, objects.calls);
}

static void test_get_expired_time_tag(void)
{
    static const uint8_t body[] = { 0x20, 0x01, 0x02, 0x00 };
    static const uint8_t expected[] = { 0x20, 0x01, 0x02, 0x00, 0x00, 0x20 };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    req.header.time_tag_valid = 2;
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(0, objects.calls);
}

/* The response body must not take the product answer past its capacity; the
 * item is replaced by DAR_BUFFER_OVERFLOW after the flag is zeroed. */
static void test_get_capacity_overflow(void)
{
    static const uint8_t body[] = { 0x20, 0x01, 0x02, 0x00 };
    static const uint8_t answer[] = { 0x11, 0x22, 0x33 };
    static const uint8_t expected[] = { 0x20, 0x01, 0x02, 0x00, 0x00, 0x08 };
    uint8_t out_buf[7];
    uint8_t scratch_buf[8];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    objects.data[TAG_PARAMETER] = answer;
    objects.data_len[TAG_PARAMETER] = sizeof(answer);
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
}

/* Six free bytes are not enough for OAD + flag + a DAR; the legacy walker
 * skipped the item and the engine turns the empty body into DAR 255. */
static void test_get_full_output_skips_item(void)
{
    static const uint8_t body[] = { 0x20, 0x01, 0x02, 0x00 };
    uint8_t out_buf[6];
    uint8_t scratch_buf[8];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 1;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(0, out_len);
    TEST_ASSERT_EQUAL_UINT16(0, objects.calls);
}

static void test_get_unknown_class_dar(void)
{
    static const uint8_t body[] = { 0x90, 0x01, 0x02, 0x00 };
    static const uint8_t expected[] = { 0x90, 0x01, 0x02, 0x00, 0x00, 0x06 };
    uint8_t out_buf[16];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(0, objects.calls);
}

/* GET choice 5 writes no item bytes; the engine replaces the empty body with
 * ERROR-S-Response/DAR_OTHERS_ERROR. */
static void test_get_next_has_empty_body(void)
{
    static const uint8_t body[] = { 0x00, 0x00 };
    uint8_t out_buf[16];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(5, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 1;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(0, out_len);
    TEST_ASSERT_EQUAL_UINT16(0, objects.calls);
}

/* Record choices are routed to nd698_record_get by the engine; a misrouted
 * call is an error, not a silently empty answer. */
static void test_get_record_choice_rejected_here(void)
{
    static const uint8_t body[] = { 0x20, 0x01, 0x02, 0x00 };
    uint8_t out_buf[16];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_ERROR, result.status);
}

/* SET-Request-Normal success: OAD echo and DAR 0. The product sees the value
 * span after the OAD; no_reply latches from the successful method. */
static void test_set_success_and_no_reply(void)
{
    static const uint8_t body[] = { 0x20, 0x01, 0x02, 0x00, 0x00 };
    static const uint8_t expected[] = { 0x20, 0x01, 0x02, 0x00, 0x00 };
    uint8_t out_buf[16];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;
    uint8_t no_reply = 0;
    uint8_t zero_service = 1;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    objects.no_reply = 1;
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_set_action(&bind, &req, out, &out_len,
                                     ND_DL698_ACCESS_SET, &no_reply,
                                     &zero_service);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT8(1, no_reply);
    TEST_ASSERT_EQUAL_UINT8(0, zero_service);
    TEST_ASSERT_EQUAL_UINT8(ND_DL698_ACCESS_SET, objects.last.access);
    TEST_ASSERT_EQUAL_UINT8(0, objects.last.no_context);
    TEST_ASSERT_EQUAL_HEX8(0x10, objects.last.ca);
    TEST_ASSERT_EQUAL_PTR(body + 4, objects.last.data);
    TEST_ASSERT_EQUAL_UINT16(1, objects.last.data_len);
}

static void test_set_normal_list_steps_each_value(void)
{
    static const uint8_t body[] = {
        0x02,
        0x20, 0x01, 0x02, 0x00, 0x11, 0x05,
        0x20, 0x01, 0x03, 0x00, 0x11, 0x07
    };
    static const uint8_t expected[] = {
        0x20, 0x01, 0x02, 0x00, 0x00,
        0x20, 0x01, 0x03, 0x00, 0x00
    };
    uint8_t out_buf[32];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(2, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;
    uint8_t no_reply = 0;
    uint8_t zero_service = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_set_action(&bind, &req, out, &out_len,
                                     ND_DL698_ACCESS_SET, &no_reply,
                                     &zero_service);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(2, objects.calls);
    TEST_ASSERT_EQUAL_HEX32(0x20010300u, objects.last.oad);
}

static void test_set_dar(void)
{
    static const uint8_t body[] = { 0x20, 0x01, 0x02, 0x00, 0x00 };
    static const uint8_t expected[] = { 0x20, 0x01, 0x02, 0x00, 0x03 };
    uint8_t out_buf[16];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    objects.dar[TAG_PARAMETER] = DAR_RW_REJECT;
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_set_action(&bind, &req, out, &out_len,
                                     ND_DL698_ACCESS_SET, NULL, NULL);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
}

/* SET on energy/demand has no product method; the direction DAR is RW_REJECT. */
static void test_set_unknown_direction_dar(void)
{
    static const uint8_t body[] = { 0x00, 0x01, 0x02, 0x00, 0x00 };
    static const uint8_t expected[] = { 0x00, 0x01, 0x02, 0x00, 0x03 };
    uint8_t out_buf[16];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_set_action(&bind, &req, out, &out_len,
                                     ND_DL698_ACCESS_SET, NULL, NULL);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(0, objects.calls);
}

/* ACTION-Response-Normal success carries DAR 0 and result 0. */
static void test_action_success(void)
{
    static const uint8_t body[] = { 0x40, 0x01, 0x02, 0x00, 0x00 };
    static const uint8_t expected[] = { 0x40, 0x01, 0x02, 0x00, 0x00, 0x00 };
    uint8_t out_buf[16];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_set_action(&bind, &req, out, &out_len,
                                     ND_DL698_ACCESS_ACTION, NULL, NULL);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_HEX32(0x40010200u, objects.last.oad);
}

static void test_action_dar(void)
{
    static const uint8_t body[] = { 0x40, 0x01, 0x02, 0x00, 0x00 };
    static const uint8_t expected[] = { 0x40, 0x01, 0x02, 0x00, 0x03, 0x00 };
    uint8_t out_buf[16];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    objects.dar[TAG_PARAMETER] = DAR_RW_REJECT;
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_set_action(&bind, &req, out, &out_len,
                                     ND_DL698_ACCESS_ACTION, NULL, NULL);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
}

/* Broadcast ACTION accepts only the legacy whitelist. A refused OAD leaves
 * the partial body the handler had written, exactly as the old switch did. */
static void test_action_broadcast_whitelist(void)
{
    static const uint8_t body[] = { 0x20, 0x01, 0x02, 0x00, 0x00 };
    static const uint8_t expected[] = { 0x20, 0x01, 0x02, 0x00 };
    uint8_t out_buf[16];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    req.header.sa = 0xc0;
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_set_action(&bind, &req, out, &out_len,
                                     ND_DL698_ACCESS_ACTION, NULL, NULL);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(0, objects.calls);

    /* 0x40007f00 is on the broadcast ACTION whitelist. */
    {
        static const uint8_t allowed_body[] = {
            0x40, 0x00, 0x7f, 0x00, 0x00
        };
        static const uint8_t allowed_expected[] = {
            0x40, 0x00, 0x7f, 0x00, 0x00, 0x00
        };
        nd698_request_t allowed =
            make_request(1, allowed_body, sizeof(allowed_body));

        allowed.header.sa = 0xc0;
        out.len = 0;
        out_len = 0;

        result = nd698_object_set_action(&bind, &allowed, out, &out_len,
                                         ND_DL698_ACCESS_ACTION, NULL, NULL);

        TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
        TEST_ASSERT_EQUAL_UINT16(sizeof(allowed_expected), out_len);
        TEST_ASSERT_EQUAL_MEMORY(allowed_expected, out_buf,
                                 sizeof(allowed_expected));
        TEST_ASSERT_EQUAL_UINT16(1, objects.calls);
    }
}
/* SET on a broadcast SA is refused by the same whitelist before any product
 * method runs; only the echoed OAD is sent. */
static void test_set_broadcast_rejected(void)
{
    static const uint8_t body[] = { 0x20, 0x01, 0x02, 0x00, 0x00 };
    static const uint8_t expected[] = { 0x20, 0x01, 0x02, 0x00 };
    uint8_t out_buf[16];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(1, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    req.header.sa = 0xc0;
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_set_action(&bind, &req, out, &out_len,
                                     ND_DL698_ACCESS_SET, NULL, NULL);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT16(0, objects.calls);
}

/* ACTION-then-GET denied before any then-GET flag existed: the legacy code
 * zeroed response byte 0, i.e. the service byte, which the engine applies via
 * zero_service. */
static void test_action_then_get_deny_quirk(void)
{
    static const uint8_t body[] = {
        0x01,
        0x40, 0x01, 0x02, 0x00, 0x00,
        0x20, 0x01, 0x02, 0x00, 0x00
    };
    static const uint8_t expected[] = {
        0x40, 0x01, 0x02, 0x00, 0x00, 0x00,
        0x20, 0x01, 0x02, 0x00, 0x03
    };
    uint8_t out_buf[32];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;
    uint8_t no_reply = 0;
    uint8_t zero_service = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    security.deny = 1;
    security.deny_oad = 0x20010200u;
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_set_action(&bind, &req, out, &out_len,
                                     ND_DL698_ACCESS_ACTION, &no_reply,
                                     &zero_service);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT8(1, zero_service);
    TEST_ASSERT_EQUAL_UINT8(0, no_reply);
    TEST_ASSERT_EQUAL_UINT16(2, security.calls);
}

/* ACTION-then-GET success: outer OAD + DAR/result, getOAD, flag 1, data. The
 * synthesized GET runs with no_context and the default ca 0xff. */
static void test_action_then_get_success(void)
{
    static const uint8_t body[] = {
        0x01,
        0x40, 0x01, 0x02, 0x00, 0x00,
        0x20, 0x01, 0x02, 0x00, 0x00
    };
    static const uint8_t answer[] = { 0xaa, 0xbb };
    static const uint8_t expected[] = {
        0x40, 0x01, 0x02, 0x00, 0x00, 0x00,
        0x20, 0x01, 0x02, 0x00, 0x01, 0xaa, 0xbb
    };
    uint8_t out_buf[32];
    uint8_t scratch_buf[16];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(3, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;
    uint8_t zero_service = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    objects.data[TAG_PARAMETER] = answer;
    objects.data_len[TAG_PARAMETER] = sizeof(answer);
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_set_action(&bind, &req, out, &out_len,
                                     ND_DL698_ACCESS_ACTION, NULL,
                                     &zero_service);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT8(0, zero_service);
    TEST_ASSERT_EQUAL_HEX32(0x20010200u, objects.last.oad);
    TEST_ASSERT_EQUAL_UINT8(1, objects.last.no_context);
    TEST_ASSERT_EQUAL_HEX8(0xff, objects.last.ca);
    TEST_ASSERT_EQUAL_UINT8(ND_DL698_ACCESS_GET, objects.last.access);
}

/* A denied item in a GET list is followed by the next OAD, not by a
 * component body: the cursor already sits on that OAD. */
static void test_get_list_denied_item_keeps_next_oad(void)
{
    static const uint8_t body[] = {
        0x02,
        0x40, 0x00, 0x02, 0x00, /* denied by the security port */
        0x20, 0x01, 0x02, 0x00
    };
    static const uint8_t answer[] = { 0x11, 0x22, 0x33 };
    static const uint8_t expected[] = {
        0x40, 0x00, 0x02, 0x00, 0x00, 0x03,
        0x20, 0x01, 0x02, 0x00, 0x01, 0x11, 0x22, 0x33
    };
    uint8_t out_buf[64];
    uint8_t scratch_buf[64];
    fake_object_t objects;
    fake_security_t security;
    nd698_request_t req = make_request(2, body, sizeof(body));
    nd_mut_span_t out = { out_buf, sizeof(out_buf), 0 };
    nd_mut_span_t scratch = { scratch_buf, sizeof(scratch_buf), 0 };
    nd698_engine_bind_t bind;
    nd698_result_t result;
    uint16_t out_len = 0;

    memset(&objects, 0, sizeof(objects));
    memset(&security, 0, sizeof(security));
    security.deny = 1;
    security.deny_oad = 0x40000200u;
    objects.data[TAG_PARAMETER] = answer;
    objects.data_len[TAG_PARAMETER] = sizeof(answer);
    bind = make_bind(&objects, &security, scratch);

    result = nd698_object_get(&bind, &req, out, &out_len);

    TEST_ASSERT_EQUAL_INT(ND698_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected), out_len);
    TEST_ASSERT_EQUAL_MEMORY(expected, out_buf, sizeof(expected));
    TEST_ASSERT_EQUAL_HEX32(0x20010200u, objects.last.oad);
    TEST_ASSERT_EQUAL_UINT16(1, objects.calls);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_get_single_success);
    RUN_TEST(test_get_normal_list);
    RUN_TEST(test_get_expired_time_tag);
    RUN_TEST(test_get_capacity_overflow);
    RUN_TEST(test_get_full_output_skips_item);
    RUN_TEST(test_get_unknown_class_dar);
    RUN_TEST(test_get_next_has_empty_body);
    RUN_TEST(test_get_record_choice_rejected_here);
    RUN_TEST(test_set_success_and_no_reply);
    RUN_TEST(test_set_normal_list_steps_each_value);
    RUN_TEST(test_set_dar);
    RUN_TEST(test_set_unknown_direction_dar);
    RUN_TEST(test_action_success);
    RUN_TEST(test_action_dar);
    RUN_TEST(test_action_broadcast_whitelist);
    RUN_TEST(test_set_broadcast_rejected);
    RUN_TEST(test_action_then_get_deny_quirk);
    RUN_TEST(test_action_then_get_success);
    RUN_TEST(test_get_list_denied_item_keeps_next_oad);
    return UNITY_END();
}
