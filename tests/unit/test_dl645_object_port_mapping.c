#include "unity.h"

#include <string.h>

#include "application/adapters/dl645/645id_table.h"
#include "application/adapters/dl645/fr_645_context.h"
#include "application/adapters/dl645/fr_645_matcher.h"
#include "application/adapters/dl645/fr_645_pack.h"
#include "application/adapters/dl645/fr_645_report.h"
#include "application/adapters/dl645/nd_dl645_object_port.h"
#include "components/core/ports/pipeline_view.h"
#include "components/core/ports/record_storage.h"
#include "components/core/fifo/fifo.h"

/* Adapter neighbours the mapping test does not exercise. */
int fr_pack_645_head(void *instance, void *pipeline, nd_dl645_msg_t *mesg)
{
    (void)instance;
    (void)pipeline;
    (void)mesg;
    return 1;
}

int fr_pack_645_data(void *instance, void *pipeline, nd_dl645_msg_t *mesg)
{
    (void)instance;
    (void)pipeline;
    (void)mesg;
    return 1;
}

int fr_pack_645_tail(void *instance, void *pipeline, nd_dl645_msg_t *mesg)
{
    (void)instance;
    (void)pipeline;
    (void)mesg;
    return 1;
}

int report_push_data_judge(void *instance, uint8_t *databuf,
                           struct context_645_t *ctx)
{
    (void)instance;
    (void)databuf;
    (void)ctx;
    return 0;
}

int __matcher_645(void *pctx, uint8_t *b)
{
    (void)pctx;
    (void)b;
    return 0;
}

static int trigger_calls;
static uint32_t trigger_di;

static int fake_trigger(void *ctx, uint32_t di, uint8_t tag)
{
    (void)ctx;
    (void)tag;
    trigger_calls++;
    trigger_di = di;
    return 0;
}

static const nd_record_storage_port_t fake_record_port = {
    .trigger_645_record = fake_trigger,
};

typedef enum {
    CALL_NONE = 0,
    CALL_READ,
    CALL_WRITE,
    CALL_CONTROL,
    CALL_FREEZE,
    CALL_CLEAR,
    CALL_UPGRADE,
    CALL_SECURITY,
    CALL_OTHER
} call_t;

static call_t last_call;
static nd_dl645_action_t last_action;
static const uint8_t *last_rx;
static uint16_t last_rx_len;
static uint8_t last_channel;
static int8_t fake_result;

static int8_t record(call_t call, void *ctx, struct context_645_t *link,
                     const nd_dl645_request_t *req)
{
    (void)ctx;
    (void)link;
    last_call = call;
    last_action = req->action;
    last_rx = req->rx;
    last_rx_len = req->rx_len;
    last_channel = req->channel;
    return fake_result;
}

static int8_t fake_read(void *ctx, struct context_645_t *link,
                        const nd_dl645_request_t *req)
{
    return record(CALL_READ, ctx, link, req);
}

static int8_t fake_write(void *ctx, struct context_645_t *link,
                         const nd_dl645_request_t *req)
{
    return record(CALL_WRITE, ctx, link, req);
}

static int8_t fake_control(void *ctx, struct context_645_t *link,
                           const nd_dl645_request_t *req)
{
    return record(CALL_CONTROL, ctx, link, req);
}

static int8_t fake_freeze(void *ctx, struct context_645_t *link,
                          const nd_dl645_request_t *req)
{
    return record(CALL_FREEZE, ctx, link, req);
}

static int8_t fake_clear(void *ctx, struct context_645_t *link,
                         const nd_dl645_request_t *req)
{
    return record(CALL_CLEAR, ctx, link, req);
}

static int8_t fake_upgrade(void *ctx, struct context_645_t *link,
                           const nd_dl645_request_t *req)
{
    return record(CALL_UPGRADE, ctx, link, req);
}

static int8_t fake_security(void *ctx, struct context_645_t *link,
                            const nd_dl645_request_t *req)
{
    return record(CALL_SECURITY, ctx, link, req);
}

static int8_t fake_other(void *ctx, struct context_645_t *link,
                         const nd_dl645_request_t *req)
{
    return record(CALL_OTHER, ctx, link, req);
}

static const nd_dl645_object_port_t fake_port = {
    .read_di = fake_read,
    .write_di = fake_write,
    .control = fake_control,
    .freeze = fake_freeze,
    .clear = fake_clear,
    .upgrade = fake_upgrade,
    .security = fake_security,
    .other = fake_other,
};

#define FRAME_DATA 32
#define FRAME_ADDRESS_OFFSET 1
#define FRAME_CTRL_OFFSET 8
#define FRAME_LEN_OFFSET 9
#define FRAME_PAYLOAD_OFFSET 10

static struct context_645_t ctx;
static nd_pipeline_view_t view;
static nd_dl645_msg_t mesg;
static uint8_t tsa[6] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 };
static uint8_t handler_code[4];
static uint8_t commdisp_ir485;
static uint8_t commdisp_plc;
static uint16_t backlight_tmr;
static uint8_t lcd_list_num = 1;
static uint16_t lcd_keep_sec = 1;
static int binding_marker;

static void prepare(uint8_t ctrl, const uint8_t address[6])
{
    uint16_t i;

    memset(&ctx, 0, sizeof(ctx));
    memset(&view, 0, sizeof(view));
    memset(&mesg, 0, sizeof(mesg));
    last_call = CALL_NONE;
    last_action = (nd_dl645_action_t)0;
    last_rx = NULL;
    last_rx_len = 0;
    last_channel = 0xFF;
    fake_result = 0;
    trigger_calls = 0;
    trigger_di = 0;

    ctx.object_port = &fake_port;
    ctx.object_ctx = &binding_marker;
    ctx.mbase_valid = 1;
    ctx.len = FRAME_DATA;
    ctx.ctrl = ctrl;
    ctx.tsa = tsa;
    ctx.handler_code = handler_code;
    ctx.commdisp_ir485 = &commdisp_ir485;
    ctx.commdisp_plc = &commdisp_plc;
    ctx.backlight_tmr = &backlight_tmr;
    ctx.lcd_autodis_list_num = &lcd_list_num;
    ctx.lcd_autodis_keep_sec = &lcd_keep_sec;
    ctx.record_storage = &fake_record_port;

    memcpy(&ctx.apdu_d_rx[FRAME_ADDRESS_OFFSET], address, 6);
    ctx.apdu_d_rx[FRAME_CTRL_OFFSET] = ctrl;
    ctx.apdu_d_rx[FRAME_LEN_OFFSET] = 0;
    /* The gatekeeper subtracts the 0x33 offset before dispatching. */
    for (i = 0; i < FRAME_DATA; i++) {
        ctx.apdu_d_rx[FRAME_PAYLOAD_OFFSET + i] = 0x33;
    }
    ctx.apdu_d_rx[FRAME_PAYLOAD_OFFSET + 1] = 0x34;
    ctx.apdu_d_rx[FRAME_PAYLOAD_OFFSET + 2] = 0x35;
    ctx.apdu_d_rx[FRAME_PAYLOAD_OFFSET + 3] = 0x36;

    view.id = 60; /* FR_645_PID_RX_645: RS485-1 */
    view.ctx = &ctx;
    view.in_queue = &ctx.apdu;
    view.out_queue = &ctx.apdu;

    (void)fr_gatekeeper_645_server(NULL, &view, &mesg);
}

static void expect(call_t call, nd_dl645_action_t action, uint16_t offset)
{
    TEST_ASSERT_EQUAL_INT(call, last_call);
    TEST_ASSERT_EQUAL_INT(action, last_action);
    TEST_ASSERT_EQUAL_PTR(&ctx.apdu_d_rx[offset], last_rx);
    TEST_ASSERT_EQUAL_UINT16(FRAME_DATA, last_rx_len);
    TEST_ASSERT_EQUAL_UINT8(1, last_channel);
}

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_image_read_maps_to_upgrade_read(void)
{
    prepare(0x01, tsa);
    expect(CALL_UPGRADE, ND_DL645_UPGRADE_IMAGE_READ, FRAME_PAYLOAD_OFFSET);
}

static void test_image_transfer_maps_to_upgrade_write(void)
{
    prepare(0x04, tsa);
    expect(CALL_UPGRADE, ND_DL645_UPGRADE_IMAGE_WRITE, FRAME_PAYLOAD_OFFSET);
}

static void test_upgrade_file_keeps_frame_offset(void)
{
    prepare(0xFA, tsa);
    expect(CALL_UPGRADE, ND_DL645_UPGRADE_FILE,
           FRAME_PAYLOAD_OFFSET + 1);
}

static void test_authentication_maps_to_security(void)
{
    prepare(0x03, tsa);
    expect(CALL_SECURITY, ND_DL645_SECURITY_AUTHENTICATE,
           FRAME_PAYLOAD_OFFSET);
}

static void test_time_adjust_maps_to_other_time(void)
{
    prepare(0x08, tsa);
    expect(CALL_OTHER, ND_DL645_OTHER_TIME_ADJUST, 0);
}

static void test_di_read_maps_to_read_di(void)
{
    prepare(0x11, tsa);
    expect(CALL_READ, ND_DL645_READ_DI, FRAME_PAYLOAD_OFFSET);
}

static void test_di_write_maps_to_write_di_and_triggers_record(void)
{
    prepare(0x14, tsa);
    expect(CALL_WRITE, ND_DL645_WRITE_DI, FRAME_PAYLOAD_OFFSET);
    TEST_ASSERT_EQUAL_INT(1, trigger_calls);
    TEST_ASSERT_EQUAL_HEX32(0x03020100u, trigger_di);
}

static void test_calibration_read_maps_to_read_calibration(void)
{
    prepare(0x60, tsa);
    expect(CALL_READ, ND_DL645_READ_CALIBRATION, FRAME_PAYLOAD_OFFSET);
}

static void test_calibration_write_maps_to_write_calibration(void)
{
    prepare(0x61, tsa);
    expect(CALL_WRITE, ND_DL645_WRITE_CALIBRATION, FRAME_PAYLOAD_OFFSET);
}

static void test_address_write_maps_to_other_address(void)
{
    prepare(0x15, tsa);
    expect(CALL_OTHER, ND_DL645_OTHER_WRITE_ADDRESS, 0);
}

static void test_freeze_maps_to_freeze_record(void)
{
    prepare(0x16, tsa);
    expect(CALL_FREEZE, ND_DL645_FREEZE_RECORD, 0);
}

static void test_baud_change_maps_to_other_baud(void)
{
    prepare(0x17, tsa);
    expect(CALL_OTHER, ND_DL645_OTHER_SET_BAUD, 0);
}

static void test_meter_clear_maps_to_clear_meter(void)
{
    prepare(0x1A, tsa);
    expect(CALL_CLEAR, ND_DL645_CLEAR_METER, 0);
}

static void test_event_clear_maps_to_clear_events(void)
{
    prepare(0x1B, tsa);
    expect(CALL_CLEAR, ND_DL645_CLEAR_EVENTS, 0);
}

static void test_remote_control_maps_to_control_remote(void)
{
    prepare(0x1C, tsa);
    expect(CALL_CONTROL, ND_DL645_CONTROL_REMOTE, 0);
}

static void test_multiport_maps_to_control_multiport(void)
{
    prepare(0x1D, tsa);
    expect(CALL_CONTROL, ND_DL645_CONTROL_MULTIPORT, 0);
}

static void test_vendor_extension_maps_to_other_vendor(void)
{
    prepare(0x1F, tsa);
    expect(CALL_OTHER, ND_DL645_OTHER_VENDOR, FRAME_PAYLOAD_OFFSET);
}

static void test_read_address_is_answered_by_the_adapter(void)
{
    static const uint8_t broadcast[6] = { 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA };

    prepare(0x13, broadcast);
    TEST_ASSERT_EQUAL_INT(CALL_NONE, last_call);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(tsa, ctx.apdu_tx, 6);
}

static void test_unknown_command_is_rejected_without_a_port_call(void)
{
    prepare(0x99, tsa);
    TEST_ASSERT_EQUAL_INT(CALL_NONE, last_call);
    TEST_ASSERT_EQUAL_HEX8(RS_ERR_ID, ctx.apdu_tx[0]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_image_read_maps_to_upgrade_read);
    RUN_TEST(test_image_transfer_maps_to_upgrade_write);
    RUN_TEST(test_upgrade_file_keeps_frame_offset);
    RUN_TEST(test_authentication_maps_to_security);
    RUN_TEST(test_time_adjust_maps_to_other_time);
    RUN_TEST(test_di_read_maps_to_read_di);
    RUN_TEST(test_di_write_maps_to_write_di_and_triggers_record);
    RUN_TEST(test_calibration_read_maps_to_read_calibration);
    RUN_TEST(test_calibration_write_maps_to_write_calibration);
    RUN_TEST(test_address_write_maps_to_other_address);
    RUN_TEST(test_freeze_maps_to_freeze_record);
    RUN_TEST(test_baud_change_maps_to_other_baud);
    RUN_TEST(test_meter_clear_maps_to_clear_meter);
    RUN_TEST(test_event_clear_maps_to_clear_events);
    RUN_TEST(test_remote_control_maps_to_control_remote);
    RUN_TEST(test_multiport_maps_to_control_multiport);
    RUN_TEST(test_vendor_extension_maps_to_other_vendor);
    RUN_TEST(test_read_address_is_answered_by_the_adapter);
    RUN_TEST(test_unknown_command_is_rejected_without_a_port_call);
    return UNITY_END();
}
