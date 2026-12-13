#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/nd698_report.h"
#include "support/fake_mb.h"

/* Expected bytes below are derived from the legacy builders:
 * fr_report_frames.c / report_encoder.c for the APDU layout and
 * report_list.c for the little-endian 3320 list. */

static uint8_t report_random[12];
static uint8_t fake_meter_ctx;
static nd_dl698_record_req_t seen_record_req;
static const uint8_t record_package[] = { 0xaa, 0xbb, 0xcc };
static int record_calls;
static int sign_calls;
static uint8_t seen_sign_apdu[512];
static uint16_t seen_sign_len;

static int next_result;
static nd_dl698_report_job_t next_job;
static int source_result;
static uint8_t source_include_3320;
static uint8_t source_include_2015;
static uint8_t source_item_count;
static uint32_t source_items[ND_DL698_REPORT_LIST_MAX];
static uint8_t source_rcsd_n;
static uint32_t source_rcsd[ND_DL698_REPORT_MAX_RCSD];
static uint32_t source_mask;
static int commit_calls;
static int commit_delivered;

static nd_dl698_report_list_action_t seen_list_action;
static uint16_t seen_list_channel;
static uint32_t seen_list_oad;
static uint8_t seen_list_variants;
static uint8_t seen_remove_variants;
static int list_result;
static int list_remove_calls;
static int list_confirm_calls;
static int list_active_calls;
static nd_dl698_report_state_action_t seen_state_action;
static int state_calls;
static int state_result;
static int confirm_2015_calls;
static int event_out_calls;
static int storage_read_count;
static int storage_write_count;
static uint8_t storage_write_buffer[241];

static uint8_t follow_channel_enabled;
static uint8_t follow_enabled;
static uint32_t follow_oad;
static uint32_t follow_mask;
static uint8_t follow_list_wire[5];
static uint8_t follow_list_wire_len;

static int fake_record_read(void *ctx, const nd_dl698_record_req_t *req,
                            nd_dl698_record_rsp_t *rsp)
{
    (void)ctx;
    seen_record_req = *req;
    record_calls++;
    if (req->capacity < sizeof(record_package)) {
        return -1;
    }
    memcpy(req->out, record_package, sizeof(record_package));
    rsp->length = sizeof(record_package);
    rsp->dar = 0;
    return 0;
}

static const nd_dl698_record_port_t fake_record = {
    .read = fake_record_read,
};

static int fake_next(void *ctx, const nd_dl698_report_query_t *query,
                     nd_dl698_report_job_t *job)
{
    (void)ctx;
    (void)query;
    if (next_result <= 0) {
        return next_result;
    }
    *job = next_job;
    return 1;
}

static int fake_source(void *ctx, const nd_dl698_report_job_t *job,
                       const nd_dl698_report_query_t *query,
                       const nd_dl698_report_list_t *list,
                       nd_dl698_report_source_t *src)
{
    (void)ctx;
    (void)job;
    (void)query;
    (void)list;
    if (source_result <= 0) {
        return source_result;
    }
    src->include_3320 = source_include_3320;
    src->include_2015 = source_include_2015;
    src->item_count = source_item_count;
    src->mask_2015 = source_mask;
    memcpy(src->items, source_items,
           (size_t)source_item_count * sizeof(uint32_t));
    src->rcsd_n = source_rcsd_n;
    for (uint8_t i = 0; i < source_rcsd_n; i++) {
        src->rcsd[i + 1u] = source_rcsd[i];
    }
    return 1;
}

static int fake_commit(void *ctx, const nd_dl698_report_job_t *job,
                       const nd_dl698_report_query_t *query, int delivered)
{
    (void)ctx;
    (void)job;
    (void)query;
    commit_calls++;
    commit_delivered = delivered;
    return 0;
}

static int fake_list(void *ctx, nd_dl698_report_list_action_t action,
                     uint16_t channel, uint32_t oad, uint8_t variants,
                     nd_dl698_report_list_t *list)
{
    (void)ctx;
    (void)list;
    seen_list_action = action;
    seen_list_channel = channel;
    seen_list_oad = oad;
    seen_list_variants = variants;
    if (action == ND_DL698_REPORT_LIST_REMOVE) {
        list_remove_calls++;
        seen_remove_variants = variants;
    } else if (action == ND_DL698_REPORT_LIST_CONFIRM_DONE) {
        list_confirm_calls++;
    } else if (action == ND_DL698_REPORT_LIST_ACTIVE_CONFIRM) {
        list_active_calls++;
    }
    return list_result;
}

static int fake_state(void *ctx, nd_dl698_report_state_action_t action,
                      uint32_t mask, const nd_dl698_report_list_t *list)
{
    (void)ctx;
    (void)mask;
    (void)list;
    seen_state_action = action;
    state_calls++;
    if (action == ND_DL698_REPORT_STATE_CONFIRM_2015) {
        confirm_2015_calls++;
    }
    if (action == ND_DL698_REPORT_STATE_EVENT_OUT) {
        event_out_calls++;
    }
    return state_result;
}

static int fake_follow(void *ctx, nd_dl698_report_follow_action_t action,
                       uint16_t channel, const nd_dl698_report_list_t *list,
                       nd_dl698_report_value_t *value)
{
    (void)ctx;
    switch (action) {
    case ND_DL698_REPORT_FOLLOW_ENABLED:
        return follow_enabled;
    case ND_DL698_REPORT_CHANNEL_ENABLED:
        (void)channel;
        return follow_channel_enabled;
    case ND_DL698_REPORT_LATEST_OAD:
        if (value == NULL) {
            return 0;
        }
        (void)list;
        value->oad = follow_oad;
        return 1;
    case ND_DL698_REPORT_MASK_2015:
        if (value == NULL) {
            return 0;
        }
        value->mask = follow_mask;
        return 1;
    default:
        return 0;
    }
}

static int fake_storage(void *ctx, nd_dl698_report_storage_action_t action,
                        uint16_t channel, uint8_t *buffer, uint16_t length)
{
    (void)ctx;
    (void)channel;
    if (action == ND_DL698_REPORT_STORAGE_READ) {
        storage_read_count++;
        memset(buffer, 0, length);
        if (follow_list_wire_len <= length) {
            memcpy(buffer, follow_list_wire, follow_list_wire_len);
        }
        return 0;
    }
    storage_write_count++;
    if (length > sizeof(storage_write_buffer)) {
        length = sizeof(storage_write_buffer);
    }
    memcpy(storage_write_buffer, buffer, length);
    return 0;
}

static const nd_dl698_report_port_t fake_port = {
    .next = fake_next,
    .source = fake_source,
    .commit = fake_commit,
    .state = fake_state,
    .list = fake_list,
    .follow = fake_follow,
    .storage = fake_storage,
};

static const uint8_t fake_tsa[6] = { 1, 2, 3, 4, 5, 6 };
static uint8_t report_buffer[512];

static int fake_report_sign(void *ctx, const nd_dl698_esam_sign_req_t *req,
                            nd_dl698_esam_sign_rsp_t *rsp)
{
    (void)ctx;
    sign_calls++;
    seen_sign_len = req->data_len;
    if ((req->data_len > sizeof(seen_sign_apdu))
        || (req->mac_capacity < 4u)) {
        return -1;
    }
    memcpy(seen_sign_apdu, req->data, req->data_len);
    req->mac_out[0] = 0xa1;
    req->mac_out[1] = 0xa2;
    req->mac_out[2] = 0xa3;
    req->mac_out[3] = 0xa4;
    rsp->result = 1;
    rsp->mac_len = 4;
    return 0;
}

static const nd_dl698_esam_port_t fake_esam = {
    .report_sign = fake_report_sign,
};

static uint8_t report_scratch[256];

static nd698_engine_bind_t make_bind(void)
{
    nd698_engine_bind_t bind;

    memset(&bind, 0, sizeof(bind));
    bind.report_port = &fake_port;
    bind.esam_port = &fake_esam;
    bind.meter = &fake_meter_ctx;
    bind.record_port = &fake_record;
    bind.scratch = (nd_mut_span_t){ report_scratch, sizeof(report_scratch), 0 };
    bind.tsa = fake_tsa;
    bind.channel = ND698_CHL_PLC;
    return bind;
}

void setUp(void)
{
    memset(report_random, 0, sizeof(report_random));
    for (uint8_t i = 0; i < sizeof(report_random); i++) {
        report_random[i] = (uint8_t)(i + 1u);
    }
    test_meter_base_reset();
    test_meter_base_set_report_random(report_random, sizeof(report_random));
    test_meter_base_set_report_piid(0x21);
    test_meter_base_set_power_state(1);
    test_meter_base_set_valid(1);
    memset(&seen_record_req, 0, sizeof(seen_record_req));
    record_calls = 0;
    sign_calls = 0;
    memset(seen_sign_apdu, 0, sizeof(seen_sign_apdu));
    seen_sign_len = 0;
    next_result = 0;
    memset(&next_job, 0, sizeof(next_job));
    source_result = 1;
    source_include_3320 = 0;
    source_include_2015 = 0;
    source_item_count = 0;
    memset(source_items, 0, sizeof(source_items));
    source_rcsd_n = 0;
    memset(source_rcsd, 0, sizeof(source_rcsd));
    source_mask = 0;
    commit_calls = 0;
    commit_delivered = -1;
    seen_list_action = (nd_dl698_report_list_action_t)0xff;
    seen_list_channel = 0xffff;
    seen_list_oad = 0;
    seen_list_variants = 0;
    seen_remove_variants = 0;
    list_result = 1;
    list_remove_calls = 0;
    list_confirm_calls = 0;
    list_active_calls = 0;
    seen_state_action = (nd_dl698_report_state_action_t)0xff;
    state_calls = 0;
    state_result = 1;
    confirm_2015_calls = 0;
    event_out_calls = 0;
    storage_read_count = 0;
    storage_write_count = 0;
    memset(storage_write_buffer, 0, sizeof(storage_write_buffer));
    follow_channel_enabled = 1;
    follow_enabled = 1;
    follow_oad = 0;
    follow_mask = 0;
    memset(follow_list_wire, 0, sizeof(follow_list_wire));
    follow_list_wire_len = 0;
    memset(report_buffer, 0, sizeof(report_buffer));
}

void tearDown(void)
{
}

static void test_3011_start_layout_matches_legacy(void)
{
    static const uint8_t expected[] = {
        0x88, 0x02, 0x07, 0x01, 0x30, 0x11, 0x02, 0x01,
        0x02,
        0x00, 0x30, 0x13, 0x02, 0x00,
        0x00, 0x30, 0x15, 0x02, 0x00,
        0x01,
        0xaa, 0xbb, 0xcc,
        0x00, 0x00
    };
    nd698_engine_bind_t bind = make_bind();
    nd_dl698_report_source_t src;
    uint32_t rcsd[3] = { 0x11111111u, 0x30130200u, 0x30150200u };
    int len;

    memset(&src, 0, sizeof(src));
    src.rcsd = rcsd;
    src.rcsd_n = 2;
    len = nd698_report_3011_body(&bind, 0, 0x07, &src,
                                 (nd_mut_span_t){ report_buffer,
                                                  sizeof(report_buffer), 0 });
    TEST_ASSERT_EQUAL_INT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, report_buffer, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(1, record_calls);
    TEST_ASSERT_EQUAL_UINT32(0x30110200u, seen_record_req.oad);
    TEST_ASSERT_EQUAL_UINT8(9, seen_record_req.selector);
    TEST_ASSERT_EQUAL_UINT16(1, seen_record_req.last_no);
    TEST_ASSERT_EQUAL_UINT32(0xffffffffu, seen_record_req.end_mark);
    TEST_ASSERT_EQUAL_UINT16(300, seen_record_req.capacity);
    TEST_ASSERT_EQUAL_UINT8(2, seen_record_req.rcsd_n);
    TEST_ASSERT_EQUAL_UINT32(0x30130200u, seen_record_req.rcsd[0]);
}

static void test_3011_end_prefix_covers_body_only(void)
{
    static const uint8_t expected[] = {
        0x10, 0x00, 0x19,
        0x88, 0x02, 0x2a, 0x01, 0x30, 0x11, 0x02, 0x01,
        0x02,
        0x00, 0x30, 0x13, 0x02, 0x00,
        0x00, 0x30, 0x15, 0x02, 0x00,
        0x01,
        0xaa, 0xbb, 0xcc,
        0x00, 0x00
    };
    nd698_engine_bind_t bind = make_bind();
    nd_dl698_report_source_t src;
    uint32_t rcsd[3] = { 0x11111111u, 0x30130200u, 0x30150200u };
    int len;

    memset(&src, 0, sizeof(src));
    src.rcsd = rcsd;
    src.rcsd_n = 2;
    len = nd698_report_3011_body(&bind, 1, 0x2a, &src,
                                 (nd_mut_span_t){ report_buffer,
                                                  sizeof(report_buffer), 0 });
    TEST_ASSERT_EQUAL_INT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, report_buffer, sizeof(expected));
}

static void test_append_tail_uses_esam_mac(void)
{
    static const uint8_t expected_tail[] = {
        0x02, 0x0c, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
        0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x04,
        0xa1, 0xa2, 0xa3, 0xa4
    };
    static const uint8_t mac[4] = { 0xa1, 0xa2, 0xa3, 0xa4 };
    uint16_t len = 0;

    TEST_ASSERT_EQUAL_INT(0, nd698_report_append_tail(
                                 (nd_mut_span_t){ report_buffer,
                                                  sizeof(report_buffer), 0 },
                                 &len, 0, report_random, mac));
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected_tail), len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected_tail, report_buffer,
                                  sizeof(expected_tail));
}

static void test_append_tail_abnormal_fills_ff(void)
{
    static const uint8_t expected_tail[] = {
        0x02, 0x0c, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
        0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x04,
        0xff, 0xff, 0xff, 0xff
    };
    uint16_t len = 0;

    TEST_ASSERT_EQUAL_INT(0, nd698_report_append_tail(
                                 (nd_mut_span_t){ report_buffer,
                                                  sizeof(report_buffer), 0 },
                                 &len, 1, report_random, NULL));
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected_tail), len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected_tail, report_buffer,
                                  sizeof(expected_tail));
}

static void test_append_tail_rejects_healthy_without_mac(void)
{
    uint16_t len = 0;

    TEST_ASSERT_EQUAL_INT(-1, nd698_report_append_tail(
                                  (nd_mut_span_t){ report_buffer,
                                                   sizeof(report_buffer), 0 },
                                  &len, 0, report_random, NULL));
    TEST_ASSERT_EQUAL_UINT16(0, len);
}

static void test_append_tail_capacity_overflow(void)
{
    uint8_t small[18];
    uint16_t len = 0;

    TEST_ASSERT_EQUAL_INT(-1, nd698_report_append_tail(
                                  (nd_mut_span_t){ small, sizeof(small), 0 },
                                  &len, 1, report_random, NULL));
    TEST_ASSERT_EQUAL_UINT16(0, len);
}

static void test_normal_body_layout_matches_legacy(void)
{
    static const uint8_t expected[] = {
        0x10, 0x00, 0x22,
        0x88, 0x01, 0x21, 0x02,
        0x33, 0x20, 0x02, 0x00, 0x01, 0x01, 0x02,
        0x51, 0x30, 0x13, 0x02, 0x00,
        0x51, 0x20, 0x15, 0x02, 0x00,
        0x20, 0x15, 0x02, 0x00, 0x01, 0x04, 0x20,
        0x00, 0x00, 0x00, 0x05,
        0x00, 0x00
    };
    nd698_engine_bind_t bind = make_bind();
    nd_dl698_report_source_t src;
    uint32_t items[2] = { 0x30130200u, 0x20150200u };
    int len;

    memset(&src, 0, sizeof(src));
    src.include_3320 = 1;
    src.include_2015 = 1;
    src.item_count = 2;
    src.items = items;
    src.items_capacity = ND_DL698_REPORT_LIST_MAX;
    src.mask_2015 = 0x00000005u;
    len = nd698_report_normal_body(&bind, 0x21, &src,
                                   (nd_mut_span_t){ report_buffer,
                                                    sizeof(report_buffer), 0 });
    TEST_ASSERT_EQUAL_INT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, report_buffer, sizeof(expected));
}

static void test_normal_body_requires_a_part(void)
{
    nd698_engine_bind_t bind = make_bind();
    nd_dl698_report_source_t src;

    memset(&src, 0, sizeof(src));
    TEST_ASSERT_EQUAL_INT(0, nd698_report_normal_body(
                                 &bind, 0, &src,
                                 (nd_mut_span_t){ report_buffer,
                                                  sizeof(report_buffer), 0 }));
}

static void test_3320_list_lsb_order(void)
{
    static const uint8_t expected[] = {
        0x02, 0x44, 0x33, 0x22, 0x11, 0x04, 0x03, 0x02, 0x01
    };
    nd_dl698_report_list_t list;
    nd_dl698_report_list_t parsed;
    uint8_t wire[16];

    memset(&list, 0, sizeof(list));
    list.count = 2;
    list.oad[0] = 0x11223344u;
    list.oad[1] = 0x01020304u;
    memset(wire, 0, sizeof(wire));
    TEST_ASSERT_EQUAL_UINT16(sizeof(expected),
                             nd698_report_list_encode(
                                 &list, (nd_mut_span_t){ wire, sizeof(wire),
                                                         0 }));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, wire, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(0, nd698_report_list_parse(
                                 &parsed, (nd_span_t){ wire, sizeof(wire) }));
    TEST_ASSERT_EQUAL_UINT8(2, parsed.count);
    TEST_ASSERT_EQUAL_UINT32(0x11223344u, parsed.oad[0]);
    TEST_ASSERT_EQUAL_UINT32(0x01020304u, parsed.oad[1]);
}

static void test_3320_list_rejects_bad_wire(void)
{
    nd_dl698_report_list_t list;
    nd_dl698_report_list_t parsed;
    uint8_t wire[16];

    memset(&list, 0, sizeof(list));
    list.count = 2;
    list.oad[0] = 0x11223344u;
    list.oad[1] = 0x01020304u;
    memset(wire, 0, sizeof(wire));
    TEST_ASSERT_EQUAL_UINT16(0, nd698_report_list_encode(
                                    &list, (nd_mut_span_t){ wire, 8, 0 }));
    wire[0] = 61;
    TEST_ASSERT_EQUAL_INT(-1, nd698_report_list_parse(
                                  &parsed, (nd_span_t){ wire, 16 }));
    wire[0] = 2;
    TEST_ASSERT_EQUAL_INT(-1, nd698_report_list_parse(
                                  &parsed, (nd_span_t){ wire, 8 }));
}

static void test_follow_flag_composes_oad_and_mask(void)
{
    static const uint8_t list_wire[] = { 0x01, 0x00, 0x02, 0x13, 0x30 };
    static const uint8_t expected[] = {
        0x01, 0x01, 0x02,
        0x33, 0x20, 0x02, 0x01, 0x01, 0x51, 0x30, 0x13, 0x02, 0x00,
        0x20, 0x15, 0x02, 0x00, 0x01, 0x04, 0x20, 0x00, 0x00, 0x00, 0x05
    };
    nd698_engine_bind_t bind = make_bind();
    int len;

    memcpy(follow_list_wire, list_wire, sizeof(list_wire));
    follow_list_wire_len = sizeof(list_wire);
    follow_oad = 0x30130200u;
    follow_mask = 0x00000005u;
    len = nd698_report_follow(&bind, ND698_CHL_IR,
                              (nd_mut_span_t){ report_buffer,
                                               sizeof(report_buffer), 0 });
    TEST_ASSERT_EQUAL_INT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, report_buffer, sizeof(expected));
}

static void test_follow_flag_mask_only(void)
{
    static const uint8_t expected[] = {
        0x01, 0x01, 0x01,
        0x20, 0x15, 0x02, 0x00, 0x01, 0x04, 0x20, 0x00, 0x00, 0x00, 0x05
    };
    nd698_engine_bind_t bind = make_bind();
    int len;

    follow_mask = 0x00000005u;
    len = nd698_report_follow(&bind, ND698_CHL_IR,
                              (nd_mut_span_t){ report_buffer,
                                               sizeof(report_buffer), 0 });
    TEST_ASSERT_EQUAL_INT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, report_buffer, sizeof(expected));
}

static void test_follow_flag_disabled_or_full(void)
{
    nd698_engine_bind_t bind = make_bind();

    follow_oad = 0x30130200u;
    follow_mask = 0x00000005u;
    follow_enabled = 0;
    TEST_ASSERT_EQUAL_INT(0, nd698_report_follow(
                                 &bind, ND698_CHL_IR,
                                 (nd_mut_span_t){ report_buffer,
                                                  sizeof(report_buffer), 0 }));
    follow_enabled = 1;
    follow_list_wire_len = 5;
    TEST_ASSERT_EQUAL_INT(0, nd698_report_follow(
                                 &bind, ND698_CHL_IR,
                                 (nd_mut_span_t){ report_buffer, 20, 0 }));
    test_meter_base_set_valid(0);
    TEST_ASSERT_EQUAL_INT(0, nd698_report_follow(
                                 &bind, ND698_CHL_IR,
                                 (nd_mut_span_t){ report_buffer,
                                                  sizeof(report_buffer), 0 }));
}

static void test_poll_none_and_error(void)
{
    nd698_engine_bind_t bind = make_bind();

    next_result = 0;
    TEST_ASSERT_EQUAL_INT(0, nd698_report_poll(
                                 &bind, 0,
                                 (nd_mut_span_t){ report_buffer,
                                                  sizeof(report_buffer), 0 }));
    TEST_ASSERT_EQUAL_INT(0, commit_calls);
    next_result = -1;
    TEST_ASSERT_EQUAL_INT(-1, nd698_report_poll(
                                  &bind, 0,
                                  (nd_mut_span_t){ report_buffer,
                                                   sizeof(report_buffer), 0 }));
}

static void test_poll_source_declined_commits_not_delivered(void)
{
    nd698_engine_bind_t bind = make_bind();

    next_result = 1;
    next_job.kind = ND_DL698_REPORT_NORMAL;
    source_result = 0;
    TEST_ASSERT_EQUAL_INT(0, nd698_report_poll(
                                 &bind, 0,
                                 (nd_mut_span_t){ report_buffer,
                                                  sizeof(report_buffer), 0 }));
    TEST_ASSERT_EQUAL_INT(1, commit_calls);
    TEST_ASSERT_EQUAL_INT(0, commit_delivered);
}

static void test_poll_normal_report_with_tail(void)
{
    static const uint8_t expected[] = {
        0x10, 0x00, 0x11,
        0x88, 0x01, 0x21, 0x01,
        0x20, 0x15, 0x02, 0x00, 0x01, 0x04, 0x20,
        0x00, 0x00, 0x00, 0x05,
        0x00, 0x00,
        0x02, 0x0c, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
        0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x04,
        0xa1, 0xa2, 0xa3, 0xa4
    };
    nd698_engine_bind_t bind = make_bind();
    int len;

    next_result = 1;
    next_job.kind = ND_DL698_REPORT_NORMAL;
    source_include_2015 = 1;
    source_mask = 0x00000005u;
    len = nd698_report_poll(&bind, 0,
                            (nd_mut_span_t){ report_buffer,
                                             sizeof(report_buffer), 0 });
    TEST_ASSERT_EQUAL_INT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, report_buffer, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(1, sign_calls);
    TEST_ASSERT_EQUAL_UINT16(17, seen_sign_len);
    TEST_ASSERT_EQUAL_UINT8(0x88, seen_sign_apdu[0]);
    TEST_ASSERT_EQUAL_INT(1, commit_calls);
    TEST_ASSERT_EQUAL_INT(1, commit_delivered);
}

static void test_poll_3011_start_has_no_tail(void)
{
    static const uint8_t expected[] = {
        0x88, 0x02, 0x21, 0x01, 0x30, 0x11, 0x02, 0x01,
        0x02,
        0x00, 0x30, 0x13, 0x02, 0x00,
        0x00, 0x30, 0x15, 0x02, 0x00,
        0x01,
        0xaa, 0xbb, 0xcc,
        0x00, 0x00
    };
    nd698_engine_bind_t bind = make_bind();
    int len;

    next_result = 1;
    next_job.kind = ND_DL698_REPORT_3011_START;
    source_rcsd_n = 2;
    source_rcsd[0] = 0x30130200u;
    source_rcsd[1] = 0x30150200u;
    len = nd698_report_poll(&bind, 0,
                            (nd_mut_span_t){ report_buffer,
                                             sizeof(report_buffer), 0 });
    TEST_ASSERT_EQUAL_INT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, report_buffer, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(0, sign_calls);
    TEST_ASSERT_EQUAL_INT(1, commit_calls);
    TEST_ASSERT_EQUAL_INT(1, commit_delivered);
}

static void test_poll_3011_end_carries_rn_mac_tail(void)
{
    static const uint8_t expected[] = {
        0x10, 0x00, 0x19,
        0x88, 0x02, 0x21, 0x01, 0x30, 0x11, 0x02, 0x01,
        0x02,
        0x00, 0x30, 0x13, 0x02, 0x00,
        0x00, 0x30, 0x15, 0x02, 0x00,
        0x01,
        0xaa, 0xbb, 0xcc,
        0x00, 0x00,
        0x02, 0x0c, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
        0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x04,
        0xa1, 0xa2, 0xa3, 0xa4
    };
    nd698_engine_bind_t bind = make_bind();
    int len;

    next_result = 1;
    next_job.kind = ND_DL698_REPORT_3011_END;
    source_rcsd_n = 2;
    source_rcsd[0] = 0x30130200u;
    source_rcsd[1] = 0x30150200u;
    len = nd698_report_poll(&bind, 0,
                            (nd_mut_span_t){ report_buffer,
                                             sizeof(report_buffer), 0 });
    TEST_ASSERT_EQUAL_INT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, report_buffer, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(1, sign_calls);
    TEST_ASSERT_EQUAL_UINT16(25, seen_sign_len);
    TEST_ASSERT_EQUAL_UINT8(0x88, seen_sign_apdu[0]);
    TEST_ASSERT_EQUAL_INT(1, commit_delivered);
}

static void test_poll_abnormal_chip_skips_sign_and_fills_ff(void)
{
    static const uint8_t expected_tail[] = {
        0x02, 0x0c, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
        0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x04,
        0xff, 0xff, 0xff, 0xff
    };
    nd698_engine_bind_t bind = make_bind();
    int len;

    next_result = 1;
    next_job.kind = ND_DL698_REPORT_NORMAL;
    source_include_2015 = 1;
    source_mask = 0x00000005u;
    test_meter_base_set_esam_chip_abnormal(1);
    len = nd698_report_poll(&bind, 0,
                            (nd_mut_span_t){ report_buffer,
                                             sizeof(report_buffer), 0 });
    TEST_ASSERT_EQUAL_INT(39, len);
    TEST_ASSERT_EQUAL_INT(0, sign_calls);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected_tail, report_buffer + 20,
                                  sizeof(expected_tail));
}

static void test_poll_capacity_overflow_commits_failure(void)
{
    nd698_engine_bind_t bind = make_bind();

    next_result = 1;
    next_job.kind = ND_DL698_REPORT_NORMAL;
    source_include_2015 = 1;
    source_mask = 0x00000005u;
    TEST_ASSERT_EQUAL_INT(0, nd698_report_poll(
                                 &bind, 0,
                                 (nd_mut_span_t){ report_buffer, 30, 0 }));
    TEST_ASSERT_EQUAL_INT(0, commit_delivered);
}

static void test_response_confirms_3011_through_port(void)
{
    static const uint8_t ack[] = { 0x01, 0x30, 0x11, 0x02, 0x01 };
    static const uint8_t list_wire[] = { 0x01, 0x00, 0x02, 0x13, 0x30 };
    nd698_engine_bind_t bind = make_bind();
    nd698_request_t request;
    nd698_result_t result;

    memcpy(follow_list_wire, list_wire, sizeof(list_wire));
    follow_list_wire_len = sizeof(list_wire);
    memset(&request, 0, sizeof(request));
    request.header.sa = 0x05;
    request.channel = ND698_CHL_PLC;
    request.oads = (nd_span_t){ ack, sizeof(ack) };
    result = nd698_report_response(&bind, &request);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_SILENT, result.status);
    TEST_ASSERT_EQUAL_INT(1, list_remove_calls);
    TEST_ASSERT_EQUAL_UINT32(0x30110200u, seen_list_oad);
    TEST_ASSERT_EQUAL_UINT8(1, seen_remove_variants);
    TEST_ASSERT_EQUAL_INT(1, list_confirm_calls);
    TEST_ASSERT_EQUAL_INT(1, storage_write_count);
    TEST_ASSERT_EQUAL_INT(ND_DL698_REPORT_STATE_EVENT_OUT, seen_state_action);
}

static void test_response_active_confirms_3320(void)
{
    static const uint8_t ack[] = { 0x01, 0x33, 0x20, 0x02, 0x01 };
    static const uint8_t list_wire[] = { 0x01, 0x00, 0x02, 0x13, 0x30 };
    nd698_engine_bind_t bind = make_bind();
    nd698_request_t request;
    nd698_result_t result;

    memcpy(follow_list_wire, list_wire, sizeof(list_wire));
    follow_list_wire_len = sizeof(list_wire);
    memset(&request, 0, sizeof(request));
    request.header.sa = 0x05;
    request.channel = ND698_CHL_PLC;
    request.oads = (nd_span_t){ ack, sizeof(ack) };
    result = nd698_report_response(&bind, &request);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_SILENT, result.status);
    TEST_ASSERT_EQUAL_INT(1, list_active_calls);
    TEST_ASSERT_EQUAL_INT(1, storage_write_count);
    TEST_ASSERT_EQUAL_INT(ND_DL698_REPORT_STATE_EVENT_OUT, seen_state_action);
}

static void test_response_2015_confirms_and_runs_event_out(void)
{
    static const uint8_t ack[] = { 0x01, 0x20, 0x15, 0x02, 0x00 };
    nd698_engine_bind_t bind = make_bind();
    nd698_request_t request;
    nd698_result_t result;

    memset(&request, 0, sizeof(request));
    request.header.sa = 0x05;
    request.channel = ND698_CHL_PLC;
    request.oads = (nd_span_t){ ack, sizeof(ack) };
    state_result = 1;
    result = nd698_report_response(&bind, &request);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_SILENT, result.status);
    TEST_ASSERT_EQUAL_INT(1, confirm_2015_calls);
    TEST_ASSERT_EQUAL_INT(1, event_out_calls);
}

static void test_response_2015_without_pending_skips_event_out(void)
{
    static const uint8_t ack[] = { 0x01, 0x20, 0x15, 0x02, 0x00 };
    nd698_engine_bind_t bind = make_bind();
    nd698_request_t request;
    nd698_result_t result;

    memset(&request, 0, sizeof(request));
    request.header.sa = 0x05;
    request.channel = ND698_CHL_PLC;
    request.oads = (nd_span_t){ ack, sizeof(ack) };
    state_result = 0;
    result = nd698_report_response(&bind, &request);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_SILENT, result.status);
    TEST_ASSERT_EQUAL_INT(1, confirm_2015_calls);
    TEST_ASSERT_EQUAL_INT(0, event_out_calls);
}

static void test_response_rejects_bad_or_foreign_ack(void)
{
    static const uint8_t short_ack[] = { 0x02, 0x30, 0x11, 0x02 };
    static const uint8_t ack[] = { 0x01, 0x30, 0x11, 0x02, 0x01 };
    nd698_engine_bind_t bind = make_bind();
    nd698_request_t request;
    nd698_result_t result;

    memset(&request, 0, sizeof(request));
    request.header.sa = 0x05;
    request.channel = ND698_CHL_PLC;
    request.oads = (nd_span_t){ short_ack, sizeof(short_ack) };
    result = nd698_report_response(&bind, &request);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_ERROR, result.status);

    request.header.sa = 0x45; /* wildcard address: legacy ignores the ACK */
    request.oads = (nd_span_t){ ack, sizeof(ack) };
    result = nd698_report_response(&bind, &request);
    TEST_ASSERT_EQUAL_INT(ND698_STATUS_SILENT, result.status);
    TEST_ASSERT_EQUAL_INT(0, storage_write_count);
    TEST_ASSERT_EQUAL_INT(0, state_calls);
}

/* A report body of 128 bytes or more uses the 0x81/0x82 length form; the
 * ESAM must sign from the inner 0x88 APDU, not from the length byte. */
static void test_poll_large_report_signs_the_inner_apdu(void)
{
    nd698_engine_bind_t bind = make_bind();
    int len;
    uint16_t form;
    uint16_t inner;

    next_result = 1;
    next_job.kind = ND_DL698_REPORT_NORMAL;
    source_include_3320 = 1;
    source_item_count = 30;
    for (uint8_t i = 0; i < source_item_count; i++) {
        source_items[i] = (uint32_t)i;
    }
    len = nd698_report_poll(&bind, 0,
                            (nd_mut_span_t){ report_buffer,
                                             sizeof(report_buffer), 0 });
    TEST_ASSERT_GREATER_THAN_INT(128, len);
    TEST_ASSERT_EQUAL_INT(1, sign_calls);
    form = (uint8_t)((report_buffer[2] & 0x80u) != 0u)
               ? (uint16_t)(1u + (report_buffer[2] & 0x7Fu))
               : 1u;
    inner = (uint16_t)(2u + form);
    uint16_t body = form == 1u ? report_buffer[2]
                   : form == 2u ? report_buffer[3]
                                : (uint16_t)((report_buffer[3] << 8)
                                             | report_buffer[4]);
    TEST_ASSERT_GREATER_THAN_UINT16(127, body);
    TEST_ASSERT_EQUAL_UINT16(body, seen_sign_len);
    TEST_ASSERT_EQUAL_UINT8(0x88, seen_sign_apdu[0]);
    TEST_ASSERT_EQUAL_UINT8(report_buffer[inner], seen_sign_apdu[0]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_3011_start_layout_matches_legacy);
    RUN_TEST(test_3011_end_prefix_covers_body_only);
    RUN_TEST(test_append_tail_uses_esam_mac);
    RUN_TEST(test_append_tail_abnormal_fills_ff);
    RUN_TEST(test_append_tail_rejects_healthy_without_mac);
    RUN_TEST(test_append_tail_capacity_overflow);
    RUN_TEST(test_normal_body_layout_matches_legacy);
    RUN_TEST(test_normal_body_requires_a_part);
    RUN_TEST(test_3320_list_lsb_order);
    RUN_TEST(test_3320_list_rejects_bad_wire);
    RUN_TEST(test_follow_flag_composes_oad_and_mask);
    RUN_TEST(test_follow_flag_mask_only);
    RUN_TEST(test_follow_flag_disabled_or_full);
    RUN_TEST(test_poll_none_and_error);
    RUN_TEST(test_poll_source_declined_commits_not_delivered);
    RUN_TEST(test_poll_normal_report_with_tail);
    RUN_TEST(test_poll_large_report_signs_the_inner_apdu);
    RUN_TEST(test_poll_3011_start_has_no_tail);
    RUN_TEST(test_poll_3011_end_carries_rn_mac_tail);
    RUN_TEST(test_poll_abnormal_chip_skips_sign_and_fills_ff);
    RUN_TEST(test_poll_capacity_overflow_commits_failure);
    RUN_TEST(test_response_confirms_3011_through_port);
    RUN_TEST(test_response_active_confirms_3320);
    RUN_TEST(test_response_2015_confirms_and_runs_event_out);
    RUN_TEST(test_response_2015_without_pending_skips_event_out);
    RUN_TEST(test_response_rejects_bad_or_foreign_ack);
    return UNITY_END();
}
