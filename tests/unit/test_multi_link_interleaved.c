#include "unity.h"

#include <string.h>
#include <time.h>

#include "components/protocol/dl645/nd645_engine.h"
#include "components/protocol/dl645/nd645_frame.h"
#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_frame.h"
#include "components/protocol/dl698/nd698_types.h"

/* Three 698 links and one 645 link share the product scratch exactly as the
 * State Grid composition root wires them. Traffic is interleaved byte by byte
 * and link by link; every answer must match the link and OAD it came from. */

#define LINK_COUNT 3
#define WORK_BYTES ND698_MAX_APDU_RX
#define RX_BYTES 544u
#define SCRATCH_BYTES 1200u
#define BIG_DATA 1200u
#define SMALL_DATA 8u
#define BIG_OAD 0x20150800u
#define NO_REPLY_OAD 0x20150A00u

enum {
    LINK_485 = 0,
    LINK_PLC = 1,
    LINK_IR = 2
};

static const uint8_t channels[LINK_COUNT] = {
    ND698_CHL_RS485_1, ND698_CHL_PLC, ND698_CHL_IR
};

static nd698_apdu_work_t g_work;
static uint8_t g_work_apdu[WORK_BYTES];
static uint8_t g_work_response[WORK_BYTES];
static uint8_t g_scratch[SCRATCH_BYTES];
static uint8_t g_engine_storage[LINK_COUNT][ND698_ENGINE_STORAGE_MAX];
static uint8_t g_rx[LINK_COUNT][RX_BYTES];

static nd698_engine_bind_t g_bind[LINK_COUNT];

uint32_t rtc_mktime(struct tm *t)
{
    (void)t;
    return 0;
}

void setUp(void)
{
}

void tearDown(void)
{
}

static uint8_t g_wire[ND698_MAX_APDU_RX + 64u];
static uint8_t g_tx[ND698_MAX_APDU_RX + 64u];

/* Deterministic payload per link: every byte carries the channel nibble. The
 * big OAD forces a segmented answer; every other OAD stays in one frame. The
 * no-reply OAD exercises a port that suppresses the answer. */
static int fake_698_object(void *ctx, const nd_dl698_object_req_t *req,
                           nd_dl698_object_rsp_t *rsp)
{
    uint16_t length = (req->oad == BIG_OAD) ? BIG_DATA : SMALL_DATA;
    uint16_t i;

    (void)ctx;
    if (rsp->data == NULL) {
        return -1;
    }
    if ((req->oad == NO_REPLY_OAD) && (req->access != ND_DL698_ACCESS_GET)) {
        rsp->no_reply = 1;
        rsp->length = 0;
        return 0;
    }
    for (i = 0; i < length; i++) {
        if (i >= rsp->capacity) {
            return -1;
        }
        rsp->data[i] = (uint8_t)((req->channel << 4) | (i & 0x0fu));
    }
    rsp->length = length;
    return (int)length;
}

static const nd_dl698_object_port_t fake_698_port = {
    .energy = fake_698_object,
    .demand = fake_698_object,
    .event = fake_698_object,
    .freeze = fake_698_object,
    .parameter = fake_698_object,
    .control = fake_698_object,
    .monitor = fake_698_object,
    .other = fake_698_object,
};

static int fake_698_mode_check(void *ctx,
                               const nd_dl698_security_access_t *access)
{
    (void)ctx;
    (void)access;
    return ND_DL698_SEC_ALLOW;
}

static const nd_dl698_security_port_t fake_698_security = {
    .mode_check = fake_698_mode_check,
};

static const uint8_t tsa_645[ND645_ADDR_LEN] = { 1, 2, 3, 4, 5, 6 };
static uint8_t g_645_storage[ND645_ENGINE_STORAGE_MAX];

static int8_t fake_645_action(void *ctx, struct context_645_t *link,
                              const nd_dl645_request_t *req)
{
    (void)ctx;
    (void)link;
    if ((req->tx == NULL) || (req->tx_len == NULL)) {
        return -1;
    }
    req->tx[0] = req->channel;
    req->tx[1] = 0x5A;
    *req->tx_len = 2;
    return 0;
}

static const nd_dl645_object_port_t fake_645_port = {
    .read_di = fake_645_action,
    .write_di = fake_645_action,
    .control = fake_645_action,
    .freeze = fake_645_action,
    .clear = fake_645_action,
    .upgrade = fake_645_action,
    .security = fake_645_action,
    .other = fake_645_action,
};

static void init_all(void)
{
    uint16_t link;
    nd645_engine_bind_t bind;

    memset(&g_work, 0, sizeof(g_work));
    g_work.apdu = g_work_apdu;
    g_work.apdu_cap = WORK_BYTES;
    g_work.response = g_work_response;
    g_work.response_cap = WORK_BYTES;
    memset(g_scratch, 0, sizeof(g_scratch));
    memset(g_engine_storage, 0, sizeof(g_engine_storage));
    memset(g_rx, 0, sizeof(g_rx));
    for (link = 0; link < LINK_COUNT; link++) {
        memset(&g_bind[link], 0, sizeof(g_bind[link]));
        g_bind[link].channel = channels[link];
        g_bind[link].object_port = &fake_698_port;
        g_bind[link].object_ctx = NULL;
        g_bind[link].security_port = &fake_698_security;
        g_bind[link].work = &g_work;
        g_bind[link].rx = (nd_mut_span_t){ g_rx[link], RX_BYTES, 0 };
        g_bind[link].scratch = (nd_mut_span_t){ g_scratch, SCRATCH_BYTES, 0 };
        nd698_engine_init(g_engine_storage[link], ND698_ENGINE_STORAGE_MAX,
                          &g_bind[link]);
    }
    memset(&bind, 0, sizeof(bind));
    bind.scratch = (nd_mut_span_t){ g_scratch, SCRATCH_BYTES, 0 };
    bind.object_port = &fake_645_port;
    bind.tsa = tsa_645;
    bind.channel = ND645_CHL_RS485_1;
    memset(g_645_storage, 0, sizeof(g_645_storage));
    nd645_engine_init(g_645_storage, sizeof(g_645_storage), &bind);
}

static uint16_t get_request(uint8_t *buffer, uint16_t capacity, uint8_t piid,
                            uint32_t oad)
{
    uint8_t apdu[9];
    nd698_tx_frame_t tx;
    nd_mut_span_t out = { buffer, capacity, 0 };

    apdu[0] = ND698_SVC_GET_REQUEST;
    apdu[1] = 1;
    apdu[2] = piid;
    apdu[3] = (uint8_t)(oad >> 24);
    apdu[4] = (uint8_t)(oad >> 16);
    apdu[5] = (uint8_t)(oad >> 8);
    apdu[6] = (uint8_t)oad;
    apdu[7] = 0x00; /* time tag: none */
    apdu[8] = 0x00;
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_begin(
                                 &tx, out, tsa_645, 6, 0x05, 0x10, 0x43,
                                 (uint16_t)sizeof(apdu) - 1u));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_apdu(
                                 &tx, (nd_span_t){ apdu,
                                                   (uint16_t)sizeof(apdu)
                                                       - 1u }));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_finish(&tx));
    return tx.length;
}

static uint16_t segment_frame(uint16_t field, uint8_t *out, uint16_t cap)
{
    uint8_t apdu[2];
    nd698_tx_frame_t tx;
    nd_mut_span_t span = { out, cap, 0 };

    apdu[0] = (uint8_t)(field & 0xffu);
    apdu[1] = (uint8_t)(field >> 8);
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_begin(&tx, span, tsa_645, 6,
                                                  0x05, 0x10, 0x63, 2));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_apdu(
                                 &tx, (nd_span_t){ apdu, 2 }));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_finish(&tx));
    return tx.length;
}

static nd698_engine_rx_t feed_all(uint16_t link, const uint8_t *bytes,
                                  uint16_t length)
{
    nd698_engine_rx_t event = ND698_RX_NEED_MORE;
    uint16_t i;

    for (i = 0; i < length; i++) {
        event = nd698_engine_feed(g_engine_storage[link], bytes[i]);
        if (event == ND698_RX_FRAME_READY) {
            break;
        }
    }
    return event;
}

static int take_698(uint16_t link, uint8_t *out, uint16_t cap)
{
    return nd698_engine_take_response(
        g_engine_storage[link], (nd_mut_span_t){ out, cap, 0 });
}

/* Response body: service, choice, piid, OAD, flag, payload. */
static void check_get_response(const uint8_t *apdu, int length, uint8_t piid,
                               uint32_t oad, uint8_t channel,
                               uint16_t data_len)
{
    uint16_t i;

    TEST_ASSERT_TRUE(length > 8);
    TEST_ASSERT_EQUAL_UINT8(ND698_SVC_GET_REQUEST | 0x80u, apdu[0]);
    TEST_ASSERT_EQUAL_UINT8(1, apdu[1]);
    TEST_ASSERT_EQUAL_UINT8(piid, apdu[2]);
    TEST_ASSERT_EQUAL_UINT32(oad, ((uint32_t)apdu[3] << 24)
                                    | ((uint32_t)apdu[4] << 16)
                                    | ((uint32_t)apdu[5] << 8)
                                    | (uint32_t)apdu[6]);
    TEST_ASSERT_EQUAL_UINT8(1, apdu[7]);
    for (i = 0; i < data_len; i++) {
        TEST_ASSERT_EQUAL_UINT8((uint8_t)((channel << 4) | (i & 0x0fu)),
                                apdu[8 + i]);
    }
    TEST_ASSERT_EQUAL_INT(8 + data_len + 2, length);
}

static void test_three_links_interleaved_byte_by_byte(void)
{
    static uint8_t frames[LINK_COUNT][ND698_MAX_APDU_RX + 64u];
    uint16_t lengths[LINK_COUNT];
    uint16_t fed[LINK_COUNT] = { 0, 0, 0 };
    uint8_t alive = LINK_COUNT;
    uint8_t response[ND698_MAX_APDU_RX];
    uint8_t link;

    init_all();
    lengths[LINK_485] = get_request(frames[LINK_485], sizeof(frames[0]),
                                    1, 0x20150400u);
    lengths[LINK_PLC] = get_request(frames[LINK_PLC], sizeof(frames[0]),
                                    2, 0x20150500u);
    lengths[LINK_IR] = get_request(frames[LINK_IR], sizeof(frames[0]),
                                   3, 0x20150600u);
    for (uint16_t round = 0; (round < sizeof(frames[0])) && (alive > 0);
         round++) {
        for (link = 0; link < LINK_COUNT; link++) {
            uint8_t event;

            if (fed[link] >= lengths[link]) {
                continue;
            }
            event = nd698_engine_feed(g_engine_storage[link],
                                      frames[link][fed[link]]);
            fed[link]++;
            if (event == ND698_RX_FRAME_READY) {
                int length = take_698(link, response, sizeof(response));

                check_get_response(response, length, (uint8_t)(link + 1u),
                                   (uint32_t)(0x20150400u + (link << 8)),
                                   channels[link], SMALL_DATA);
                alive--;
            }
        }
    }
    TEST_ASSERT_EQUAL_UINT8(0, alive);
    TEST_ASSERT_NULL(g_work.owner);
}

/* While link 485 owns the work area for a three-segment answer, the PLC link's
 * complete request is dropped, not mixed into the owner's bytes. The PLC
 * answer is correct when it is retried after the segmented transfer. */
static void test_segmented_transfer_does_not_cross_link(void)
{
    uint16_t frame;
    uint16_t confirm;
    int length;
    uint8_t response[ND698_MAX_APDU_RX];
    uint8_t body[ND698_MAX_APDU_RX];
    uint16_t body_len = 0;
    uint16_t field;

    init_all();
    frame = get_request(g_wire, sizeof(g_wire), 7, BIG_OAD);
    TEST_ASSERT_EQUAL_INT(ND698_RX_FRAME_READY,
                          feed_all(LINK_485, g_wire, frame));
    length = take_698(LINK_485, response, sizeof(response));
    TEST_ASSERT_TRUE(length > 0);
    memcpy(body + body_len, response + 2, (size_t)(length - 2));
    body_len = (uint16_t)(body_len + (uint16_t)(length - 2));

    /* The shared work area stays owned by the 485 link. */
    frame = get_request(g_wire, sizeof(g_wire), 8, 0x20150500u);
    TEST_ASSERT_EQUAL_INT(ND698_RX_NEED_MORE,
                          feed_all(LINK_PLC, g_wire, frame));
    TEST_ASSERT_EQUAL_INT(0, take_698(LINK_PLC, response, sizeof(response)));

    confirm = segment_frame(0x8000u, g_tx, sizeof(g_tx));
    TEST_ASSERT_EQUAL_INT(ND698_RX_FRAME_READY,
                          feed_all(LINK_485, g_tx, confirm));
    length = take_698(LINK_485, response, sizeof(response));
    TEST_ASSERT_TRUE(length > 0);
    memcpy(body + body_len, response + 2, (size_t)(length - 2));
    body_len = (uint16_t)(body_len + (uint16_t)(length - 2));

    confirm = segment_frame(0x8001u, g_tx, sizeof(g_tx));
    TEST_ASSERT_EQUAL_INT(ND698_RX_FRAME_READY,
                          feed_all(LINK_485, g_tx, confirm));
    length = take_698(LINK_485, response, sizeof(response));
    TEST_ASSERT_TRUE(length > 0);
    memcpy(body + body_len, response + 2, (size_t)(length - 2));
    body_len = (uint16_t)(body_len + (uint16_t)(length - 2));

    TEST_ASSERT_NULL(g_work.owner);
    TEST_ASSERT_EQUAL_UINT16((uint16_t)(3u + 4u + 1u + BIG_DATA + 2u),
                             body_len);
    for (field = 0; field < BIG_DATA; field++) {
        TEST_ASSERT_EQUAL_UINT8(
            (uint8_t)((ND698_CHL_RS485_1 << 4) | (field & 0x0fu)),
            body[8 + field]);
    }
    TEST_ASSERT_EQUAL_UINT8(0x00, body[body_len - 1u]);
    TEST_ASSERT_EQUAL_UINT8(0x00, body[body_len - 2u]);

    /* The PLC request succeeds on retry, with its own channel payload. */
    frame = get_request(g_wire, sizeof(g_wire), 8, 0x20150500u);
    TEST_ASSERT_EQUAL_INT(ND698_RX_FRAME_READY,
                          feed_all(LINK_PLC, g_wire, frame));
    length = take_698(LINK_PLC, response, sizeof(response));
    check_get_response(response, length, 8, 0x20150500u, ND698_CHL_PLC,
                       SMALL_DATA);
    TEST_ASSERT_NULL(g_work.owner);
}

static uint16_t frame_645(uint8_t ctrl, const uint8_t *data,
                          uint16_t data_len)
{
    nd_mut_span_t out = { g_tx, sizeof(g_tx), 0 };
    int length = nd645_frame_tx(out, tsa_645, ctrl, data, data_len, 0);

    TEST_ASSERT_TRUE(length > 0);
    return (uint16_t)length;
}

/* SET-Request-Normal: OAD plus one NULL A-XDR value, then no time tag. */
static uint16_t set_request(uint8_t *buffer, uint16_t capacity, uint8_t piid,
                            uint32_t oad)
{
    uint8_t apdu[9];
    nd698_tx_frame_t tx;
    nd_mut_span_t out = { buffer, capacity, 0 };

    apdu[0] = ND698_SVC_SET_REQUEST;
    apdu[1] = 1;
    apdu[2] = piid;
    apdu[3] = (uint8_t)(oad >> 24);
    apdu[4] = (uint8_t)(oad >> 16);
    apdu[5] = (uint8_t)(oad >> 8);
    apdu[6] = (uint8_t)oad;
    apdu[7] = ND698_TYPE_NULL;
    apdu[8] = 0x00; /* time tag: none */
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_begin(
                                 &tx, out, tsa_645, 6, 0x05, 0x10, 0x43,
                                 (uint16_t)sizeof(apdu)));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_apdu(
                                 &tx, (nd_span_t){ apdu,
                                                   (uint16_t)sizeof(apdu) }));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_finish(&tx));
    return tx.length;
}

/* One inbound segmented 698 frame: two-byte segment field plus data bytes. */
static uint16_t segment_data_frame(uint16_t field, const uint8_t *data,
                                   uint16_t data_len, uint8_t *out,
                                   uint16_t cap)
{
    uint8_t payload[2u + 64u];
    nd698_tx_frame_t tx;
    nd_mut_span_t span = { out, cap, 0 };

    TEST_ASSERT_TRUE(data_len <= 64u);
    payload[0] = (uint8_t)(field & 0xffu);
    payload[1] = (uint8_t)(field >> 8);
    memcpy(payload + 2, data, data_len);
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_begin(
                                 &tx, span, tsa_645, 6, 0x05, 0x10, 0x63,
                                 (uint16_t)(2u + data_len)));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_apdu(
                                 &tx, (nd_span_t){ payload,
                                                   (uint16_t)(2u + data_len) }));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_finish(&tx));
    return tx.length;
}

/* REPORT-Response produces no answer; the link must release the work area. */
static uint16_t report_ack_frame(uint8_t *out, uint16_t cap)
{
    uint8_t apdu = ND698_SVC_REPORT_RESPONSE;
    nd698_tx_frame_t tx;
    nd_mut_span_t span = { out, cap, 0 };

    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_begin(&tx, span, tsa_645, 6,
                                                  0x05, 0x10, 0x43, 1));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_apdu(&tx,
                                                 (nd_span_t){ &apdu, 1 }));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_finish(&tx));
    return tx.length;
}

/* (a) A no-reply frame releases ownership immediately, so another link can
 * use the shared work area right away instead of deadlocking behind it. Both
 * a REPORT-Response (the handler answers nothing) and a port-requested
 * no-reply SET are covered. */
static void test_no_reply_releases_work(void)
{
    uint16_t frame;
    int length;
    uint8_t response[ND698_MAX_APDU_RX];

    init_all();
    frame = report_ack_frame(g_wire, sizeof(g_wire));
    TEST_ASSERT_EQUAL_INT(ND698_RX_NEED_MORE,
                          feed_all(LINK_485, g_wire, frame));
    TEST_ASSERT_EQUAL_INT(0, take_698(LINK_485, response,
                                      sizeof(response)));
    TEST_ASSERT_NULL(g_work.owner);

    frame = set_request(g_wire, sizeof(g_wire), 20, NO_REPLY_OAD);
    TEST_ASSERT_EQUAL_INT(ND698_RX_NEED_MORE,
                          feed_all(LINK_IR, g_wire, frame));
    TEST_ASSERT_EQUAL_INT(0, take_698(LINK_IR, response, sizeof(response)));
    TEST_ASSERT_NULL(g_work.owner);

    frame = get_request(g_wire, sizeof(g_wire), 21, 0x20150500u);
    TEST_ASSERT_EQUAL_INT(ND698_RX_FRAME_READY,
                          feed_all(LINK_PLC, g_wire, frame));
    length = take_698(LINK_PLC, response, sizeof(response));
    check_get_response(response, length, 21, 0x20150500u, ND698_CHL_PLC,
                       SMALL_DATA);
    TEST_ASSERT_NULL(g_work.owner);
}

/* (b) A segmented RX keeps ownership across the two-byte confirmation; a
 * competing link is rejected without touching the staged APDU, and the
 * transfer still completes with the correct answer. */
static void test_segmented_rx_retains_ownership(void)
{
    static const uint8_t apdu[] = {
        ND698_SVC_GET_REQUEST, 1u, 22u, 0x20u, 0x15u, 0x05u, 0x00u, 0x00u
    };
    uint16_t frame;
    int length;
    uint8_t response[ND698_MAX_APDU_RX];
    uint8_t staged[4];

    init_all();
    frame = segment_data_frame(0x0000u, apdu, 4, g_wire, sizeof(g_wire));
    TEST_ASSERT_EQUAL_INT(ND698_RX_FRAME_READY,
                          feed_all(LINK_485, g_wire, frame));
    length = take_698(LINK_485, response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(2, length);
    TEST_ASSERT_EQUAL_UINT8(0x00, response[0]);
    TEST_ASSERT_EQUAL_UINT8(0x80, response[1]);
    TEST_ASSERT_EQUAL_PTR(g_engine_storage[LINK_485], g_work.owner);
    memcpy(staged, g_work.apdu, sizeof(staged));

    frame = get_request(g_wire, sizeof(g_wire), 23, 0x20150600u);
    TEST_ASSERT_EQUAL_INT(ND698_RX_NEED_MORE,
                          feed_all(LINK_PLC, g_wire, frame));
    TEST_ASSERT_EQUAL_INT(0, take_698(LINK_PLC, response, sizeof(response)));
    TEST_ASSERT_EQUAL_PTR(g_engine_storage[LINK_485], g_work.owner);
    TEST_ASSERT_EQUAL_MEMORY(staged, g_work.apdu, sizeof(staged));

    frame = segment_data_frame(0x4001u, apdu + 4, 4, g_wire, sizeof(g_wire));
    TEST_ASSERT_EQUAL_INT(ND698_RX_FRAME_READY,
                          feed_all(LINK_485, g_wire, frame));
    length = take_698(LINK_485, response, sizeof(response));
    check_get_response(response, length, 22, 0x20150500u,
                       ND698_CHL_RS485_1, SMALL_DATA);
    TEST_ASSERT_NULL(g_work.owner);
}

/* (c) A stalled segmented transfer leaves the work area on the lease timeout
 * and on a target-driven disconnect, for both the RX and TX directions. */
static void test_stalled_segments_release_on_tick_and_disconnect(void)
{
    static const uint8_t apdu[] = {
        ND698_SVC_GET_REQUEST, 1u, 24u, 0x20u, 0x15u, 0x08u, 0x00u, 0x00u
    };
    uint16_t frame;
    int length;
    uint8_t response[ND698_MAX_APDU_RX];

    /* Stalled segmented TX: one chunk sent, waiting for the peer confirm. */
    init_all();
    frame = get_request(g_wire, sizeof(g_wire), 24, BIG_OAD);
    TEST_ASSERT_EQUAL_INT(ND698_RX_FRAME_READY,
                          feed_all(LINK_485, g_wire, frame));
    TEST_ASSERT_TRUE(take_698(LINK_485, response, sizeof(response)) > 0);
    TEST_ASSERT_EQUAL_PTR(g_engine_storage[LINK_485], g_work.owner);
    nd698_engine_tick(g_engine_storage[LINK_485], 29);
    TEST_ASSERT_EQUAL_PTR(g_engine_storage[LINK_485], g_work.owner);
    nd698_engine_tick(g_engine_storage[LINK_485], 30);
    TEST_ASSERT_NULL(g_work.owner);
    TEST_ASSERT_EQUAL_INT(0, take_698(LINK_485, response, sizeof(response)));
    TEST_ASSERT_EQUAL_INT(0, nd698_engine_disconnect(g_engine_storage[LINK_485],
                                                     0, channels[LINK_485]));

    /* Stalled segmented RX: first segment in, confirmation sent. */
    init_all();
    frame = segment_data_frame(0x0000u, apdu, 4, g_wire, sizeof(g_wire));
    TEST_ASSERT_EQUAL_INT(ND698_RX_FRAME_READY,
                          feed_all(LINK_485, g_wire, frame));
    length = take_698(LINK_485, response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(2, length);
    TEST_ASSERT_EQUAL_PTR(g_engine_storage[LINK_485], g_work.owner);
    nd698_engine_tick(g_engine_storage[LINK_485], 30);
    TEST_ASSERT_NULL(g_work.owner);

    /* Stalled segmented RX again, released by the disconnect path. */
    init_all();
    frame = segment_data_frame(0x0000u, apdu, 4, g_wire, sizeof(g_wire));
    TEST_ASSERT_EQUAL_INT(ND698_RX_FRAME_READY,
                          feed_all(LINK_485, g_wire, frame));
    length = take_698(LINK_485, response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(2, length);
    TEST_ASSERT_EQUAL_PTR(g_engine_storage[LINK_485], g_work.owner);
    TEST_ASSERT_EQUAL_INT(0, nd698_engine_disconnect(g_engine_storage[LINK_485],
                                                     0, channels[LINK_485]));
    TEST_ASSERT_NULL(g_work.owner);
}

static void test_645_and_698_interleaved(void)
{
    uint16_t f698;
    uint16_t f645;
    uint16_t fed698 = 0;
    uint16_t fed645 = 0;
    uint8_t response[ND698_MAX_APDU_RX];
    uint8_t read_di[4] = { 0x00, 0x01, 0x00, 0x00 };
    uint8_t got698 = 0;
    uint8_t got645 = 0;
    uint8_t frame[ND698_MAX_APDU_RX];

    init_all();
    f698 = get_request(g_wire, sizeof(g_wire), 9, 0x20150700u);
    memcpy(frame, g_wire, f698);
    f645 = frame_645(0x11u, read_di, sizeof(read_di));
    for (uint16_t round = 0; (round < (uint16_t)(f698 + f645))
                            && ((got698 == 0) || (got645 == 0)); round++) {
        if (fed698 < f698) {
            if (nd698_engine_feed(g_engine_storage[LINK_IR],
                                  frame[fed698]) == ND698_RX_FRAME_READY) {
                int length = take_698(LINK_IR, response, sizeof(response));

                check_get_response(response, length, 9, 0x20150700u,
                                   ND698_CHL_IR, SMALL_DATA);
                got698 = 1;
            }
            fed698++;
        }
        if (fed645 < f645) {
            if (nd645_engine_feed(g_645_storage, g_tx[fed645])
                == ND645_RX_FRAME_READY) {
                nd_mut_span_t out = { response, sizeof(response), 0 };
                int length = nd645_engine_take_response(g_645_storage, out);
                nd645_frame_t parsed;

                TEST_ASSERT_TRUE(length > 0);
                TEST_ASSERT_EQUAL_INT(
                    ND645_FRAME_OK,
                    nd645_frame_parse(response + ND645_PREAMBLE_LEN,
                                      (uint16_t)(length
                                                 - ND645_PREAMBLE_LEN),
                                      &parsed));
                TEST_ASSERT_EQUAL_HEX8(0x91u, parsed.ctrl);
                TEST_ASSERT_EQUAL_UINT8(
                    (uint8_t)(ND645_CHL_RS485_1 + ND645_OFFSET),
                    parsed.data[0]);
                TEST_ASSERT_EQUAL_UINT8((uint8_t)(0x5A + ND645_OFFSET),
                                        parsed.data[1]);
                got645 = 1;
            }
            fed645++;
        }
    }
    TEST_ASSERT_EQUAL_UINT8(1, got698);
    TEST_ASSERT_EQUAL_UINT8(1, got645);
    TEST_ASSERT_NULL(g_work.owner);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_three_links_interleaved_byte_by_byte);
    RUN_TEST(test_segmented_transfer_does_not_cross_link);
    RUN_TEST(test_645_and_698_interleaved);
    RUN_TEST(test_no_reply_releases_work);
    RUN_TEST(test_segmented_rx_retains_ownership);
    RUN_TEST(test_stalled_segments_release_on_tick_and_disconnect);
    return UNITY_END();
}
