#include "unity.h"

#include <string.h>

#include "targets/metering/stategrid_single/protocol645/645id_table.h"
#include "targets/metering/stategrid_single/protocol645/ctl_other.h"
#include "targets/metering/stategrid_single/protocol645/dl645_read.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/protocol/dl645/nd_dl645_object_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl645_object_port.h"

enum call_id {
    C_NONE = 0,
    C_READ,
    C_WRITE,
    C_FT_GET,
    C_FT_SET,
    C_REMOTE,
    C_MULPORT,
    C_FREEZE,
    C_METER_CLEAR,
    C_EVENT_CLEAR,
    C_IMG_READ,
    C_IMG_WRITE,
    C_UPGRADE_FILE,
    C_AUTH,
    C_TIME,
    C_ADDR,
    C_BAUD,
    C_OTHER
};

static int called;
static void *last_instance;
static struct context_645_t *last_link;
static uint8_t *last_rx;
static uint8_t *last_tx;
static uint8_t *last_tx_len;
static uint16_t last_rx_len;
static uint8_t last_channel;
static uint16_t last_remote_result;
static int binding_marker;
static struct context_645_t link;
static uint8_t rx_bytes[8];
static uint8_t tx_bytes[16];
static uint8_t tx_len_byte;

static int8_t value_of(int id)
{
    return (int8_t)(0x30 + id);
}

static void record(int id, void *instance, struct context_645_t *ctx,
                   uint8_t *rx, uint8_t *tx, uint8_t *tx_len)
{
    called = id;
    last_instance = instance;
    last_link = ctx;
    last_rx = rx;
    last_tx = tx;
    last_tx_len = tx_len;
}

int8_t dl645_read_di(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                     uint8_t *len, struct context_645_t *ctx)
{
    record(C_READ, instance, ctx, p_rx, p_tx, len);
    return (int8_t)value_of(C_READ);
}

signed char Comm_Write(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                       uint8_t *len, struct context_645_t *ctx)
{
    record(C_WRITE, instance, ctx, p_rx, p_tx, len);
    return (signed char)value_of(C_WRITE);
}

signed char ft_adj_get_meter(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                             uint8_t *len)
{
    record(C_FT_GET, instance, NULL, p_rx, p_tx, len);
    return (signed char)value_of(C_FT_GET);
}

signed char ft_adj_set_meter(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                             uint8_t *len)
{
    record(C_FT_SET, instance, NULL, p_rx, p_tx, len);
    return (signed char)value_of(C_FT_SET);
}

signed char CommRemoteCtl_Process(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                  uint8_t *tx_len, struct context_645_t *ctx,
                                  uint16_t result)
{
    record(C_REMOTE, instance, ctx, p_rx, p_tx, tx_len);
    last_remote_result = result;
    return (signed char)value_of(C_REMOTE);
}

signed char MulPort_set(void *instance, uint8_t chl, uint8_t *p_rx)
{
    record(C_MULPORT, instance, NULL, p_rx, NULL, NULL);
    last_channel = chl;
    return (signed char)value_of(C_MULPORT);
}

signed char ctl_freeze(void *instance, uint8_t chl, uint8_t *p_rx)
{
    record(C_FREEZE, instance, NULL, p_rx, NULL, NULL);
    last_channel = chl;
    return (signed char)value_of(C_FREEZE);
}

signed char dl645_meter_clear(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                              uint8_t *tx_len, struct context_645_t *ctx)
{
    record(C_METER_CLEAR, instance, ctx, p_rx, p_tx, tx_len);
    return (signed char)value_of(C_METER_CLEAR);
}

signed char dl645_event_clear(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                              uint8_t *tx_len, struct context_645_t *ctx)
{
    record(C_EVENT_CLEAR, instance, ctx, p_rx, p_tx, tx_len);
    return (signed char)value_of(C_EVENT_CLEAR);
}

int8_t dlt645_image_read(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                         uint8_t *tx_len, struct context_645_t *ctx)
{
    record(C_IMG_READ, instance, ctx, p_rx, p_tx, tx_len);
    return value_of(C_IMG_READ);
}

int8_t dlt645_image_transfer(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                             uint8_t *tx_len, struct context_645_t *ctx)
{
    record(C_IMG_WRITE, instance, ctx, p_rx, p_tx, tx_len);
    return value_of(C_IMG_WRITE);
}

int upgrade_file_handle(void *instance, uint8_t *data, uint16_t len,
                        uint8_t *data_tx, uint8_t *tx_len)
{
    record(C_UPGRADE_FILE, instance, NULL, data, data_tx, tx_len);
    last_rx_len = len;
    return value_of(C_UPGRADE_FILE);
}

int8_t safe_Authen03_645(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                         uint8_t *tx_len, struct context_645_t *ctx)
{
    record(C_AUTH, instance, ctx, p_rx, p_tx, tx_len);
    return value_of(C_AUTH);
}

signed char Broadcast_timeadj(void *instance, uint8_t chl, uint8_t *p_rx)
{
    record(C_TIME, instance, NULL, p_rx, NULL, NULL);
    last_channel = chl;
    return (signed char)value_of(C_TIME);
}

signed char meteraddr_write(void *instance, uint8_t *p_rx)
{
    record(C_ADDR, instance, NULL, p_rx, NULL, NULL);
    return (signed char)value_of(C_ADDR);
}

signed char chg_baut(void *instance, uint8_t *p_rx, struct context_645_t *ctx)
{
    record(C_BAUD, instance, ctx, p_rx, NULL, NULL);
    return (signed char)value_of(C_BAUD);
}

signed char Comm_Other(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                       uint8_t *len)
{
    record(C_OTHER, instance, NULL, p_rx, p_tx, len);
    return (signed char)value_of(C_OTHER);
}

static void reset(void)
{
    called = C_NONE;
    last_instance = NULL;
    last_link = NULL;
    last_rx = NULL;
    last_tx = NULL;
    last_tx_len = NULL;
    last_rx_len = 0;
    last_channel = 0xFF;
    last_remote_result = 0xFFFF;
    memset(rx_bytes, 0, sizeof(rx_bytes));
    memset(tx_bytes, 0, sizeof(tx_bytes));
    tx_len_byte = 0;
}

static nd_dl645_request_t make_request(nd_dl645_action_t action)
{
    nd_dl645_request_t req;

    memset(&req, 0, sizeof(req));
    req.action = action;
    req.channel = 1;
    req.rx = rx_bytes;
    req.rx_len = 7;
    req.tx = tx_bytes;
    req.tx_len = &tx_len_byte;
    return req;
}

void setUp(void)
{
    reset();
}

void tearDown(void)
{
}

static void test_read_di_dispatches_on_the_action(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request(ND_DL645_READ_DI);

    TEST_ASSERT_EQUAL_INT8(value_of(C_READ),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_READ, called);
    TEST_ASSERT_EQUAL_PTR(&binding_marker, last_instance);
    TEST_ASSERT_EQUAL_PTR(&link, last_link);
    TEST_ASSERT_EQUAL_PTR(rx_bytes, last_rx);
    TEST_ASSERT_EQUAL_PTR(tx_bytes, last_tx);
    TEST_ASSERT_EQUAL_PTR(&tx_len_byte, last_tx_len);
}

static void test_read_calibration_does_not_mix_with_di_read(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request(ND_DL645_READ_CALIBRATION);

    TEST_ASSERT_EQUAL_INT8(value_of(C_FT_GET),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_FT_GET, called);
}

static void test_write_di_dispatches_on_the_action(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request(ND_DL645_WRITE_DI);

    TEST_ASSERT_EQUAL_INT8(value_of(C_WRITE),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_WRITE, called);
}

static void test_write_calibration_does_not_mix_with_di_write(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request(ND_DL645_WRITE_CALIBRATION);

    TEST_ASSERT_EQUAL_INT8(value_of(C_FT_SET),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_FT_SET, called);
}

static void test_remote_control_carries_no_preset_result(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request(ND_DL645_CONTROL_REMOTE);

    TEST_ASSERT_EQUAL_INT8(value_of(C_REMOTE),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_REMOTE, called);
    TEST_ASSERT_EQUAL_UINT16(0, last_remote_result);
}

static void test_multiport_passes_the_request_channel(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request(ND_DL645_CONTROL_MULTIPORT);

    TEST_ASSERT_EQUAL_INT8(value_of(C_MULPORT),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_MULPORT, called);
    TEST_ASSERT_EQUAL_UINT8(1, last_channel);
}

static void test_freeze_passes_the_request_channel(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request(ND_DL645_FREEZE_RECORD);

    TEST_ASSERT_EQUAL_INT8(value_of(C_FREEZE),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_FREEZE, called);
    TEST_ASSERT_EQUAL_UINT8(1, last_channel);
}

static void test_clear_dispatches_meter_and_events(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request(ND_DL645_CLEAR_METER);

    TEST_ASSERT_EQUAL_INT8(value_of(C_METER_CLEAR),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_METER_CLEAR, called);

    req = make_request(ND_DL645_CLEAR_EVENTS);
    TEST_ASSERT_EQUAL_INT8(value_of(C_EVENT_CLEAR),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_EVENT_CLEAR, called);
}

static void test_upgrade_dispatches_three_actions(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request(ND_DL645_UPGRADE_IMAGE_READ);

    TEST_ASSERT_EQUAL_INT8(value_of(C_IMG_READ),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_IMG_READ, called);

    req = make_request(ND_DL645_UPGRADE_IMAGE_WRITE);
    TEST_ASSERT_EQUAL_INT8(value_of(C_IMG_WRITE),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_IMG_WRITE, called);

    req = make_request(ND_DL645_UPGRADE_FILE);
    TEST_ASSERT_EQUAL_INT8(value_of(C_UPGRADE_FILE),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_UPGRADE_FILE, called);
    TEST_ASSERT_EQUAL_UINT16(7, last_rx_len);
}

static void test_authentication_dispatches_to_security(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request(ND_DL645_SECURITY_AUTHENTICATE);

    TEST_ASSERT_EQUAL_INT8(value_of(C_AUTH),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_AUTH, called);
}

static void test_other_dispatches_every_action(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request(ND_DL645_OTHER_TIME_ADJUST);

    TEST_ASSERT_EQUAL_INT8(value_of(C_TIME),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_TIME, called);
    TEST_ASSERT_EQUAL_UINT8(1, last_channel);

    req = make_request(ND_DL645_OTHER_WRITE_ADDRESS);
    TEST_ASSERT_EQUAL_INT8(value_of(C_ADDR),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_ADDR, called);

    req = make_request(ND_DL645_OTHER_SET_BAUD);
    TEST_ASSERT_EQUAL_INT8(value_of(C_BAUD),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_BAUD, called);
    TEST_ASSERT_EQUAL_PTR(&link, last_link);

    req = make_request(ND_DL645_OTHER_VENDOR);
    TEST_ASSERT_EQUAL_INT8(value_of(C_OTHER),
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_OTHER, called);
}

static void test_every_method_rejects_an_unknown_action(void)
{
    const nd_dl645_object_port_t *port = dl645_object_port();
    nd_dl645_request_t req = make_request((nd_dl645_action_t)0x7F);

    TEST_ASSERT_EQUAL_INT8(RS_ERR_ID,
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT8(RS_ERR_ID,
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT8(RS_ERR_ID,
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT8(RS_ERR_ID,
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT8(RS_ERR_ID,
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT8(RS_ERR_ID,
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT8(RS_ERR_ID,
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT8(RS_ERR_ID,
                           port->dispatch(&binding_marker, &link, &req));
    TEST_ASSERT_EQUAL_INT(C_NONE, called);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_read_di_dispatches_on_the_action);
    RUN_TEST(test_read_calibration_does_not_mix_with_di_read);
    RUN_TEST(test_write_di_dispatches_on_the_action);
    RUN_TEST(test_write_calibration_does_not_mix_with_di_write);
    RUN_TEST(test_remote_control_carries_no_preset_result);
    RUN_TEST(test_multiport_passes_the_request_channel);
    RUN_TEST(test_freeze_passes_the_request_channel);
    RUN_TEST(test_clear_dispatches_meter_and_events);
    RUN_TEST(test_upgrade_dispatches_three_actions);
    RUN_TEST(test_authentication_dispatches_to_security);
    RUN_TEST(test_other_dispatches_every_action);
    RUN_TEST(test_every_method_rejects_an_unknown_action);
    return UNITY_END();
}
