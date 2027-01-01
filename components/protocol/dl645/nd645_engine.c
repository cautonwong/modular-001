#include "components/protocol/dl645/nd645_engine.h"

#include <stddef.h>
#include <string.h>

__attribute__((weak)) int nd645_link_follow_report(void *ctx, nd_mut_span_t out)
{
    (void)ctx;
    (void)out;
    return 0;
}
#ifdef __arm__
__attribute__((weak)) void nd645_link_on_frame(void *meter, uint8_t channel)
{
    (void)meter;
    (void)channel;
}
__attribute__((weak)) void nd645_link_on_handler(void *meter, const uint8_t handler[4])
{
    (void)meter;
    (void)handler;
}
#endif

#include "components/protocol/dl645/nd645_command.h"
#include "components/protocol/dl645/nd645_frame.h"
#include "components/protocol/dl645/nd645_report.h"
#include "components/protocol/dl645/nd645_request.h"

#define ND645_EFFECT_CAPACITY 8u

typedef struct {
    uint16_t rx_len;
    uint8_t pending;
    uint8_t response_ctrl;
    uint8_t append_segment;
    uint8_t segment_no;
#ifndef __arm__
    uint8_t effect_count;
    uint32_t dropped;
#endif
    nd_span_t response;
    nd645_engine_bind_t bind;
    nd645_frame_t frame;
    nd645_request_t request;
    struct context_645_t link;
    nd645_follow_t follow;
#ifndef __arm__
    nd645_effect_t effects[ND645_EFFECT_CAPACITY];
#endif
    uint8_t follow_win[ND645_FOLLOW_WINDOW_MAX];
    uint8_t rx[ND645_RX_MAX];
} nd645_engine_t;

_Static_assert(sizeof(nd645_engine_t) <= ND645_ENGINE_STORAGE_MAX,
               "engine storage stays within the declared bound");

size_t nd645_engine_size(void)
{
    return sizeof(nd645_engine_t);
}

void nd645_engine_init(void *storage, size_t size,
                       const nd645_engine_bind_t *bind)
{
    nd645_engine_t *engine = storage;
    if ((engine == NULL) || (size < sizeof(*engine)) || (bind == NULL)) {
        return;
    }
    memset(engine, 0, sizeof(*engine));
    memcpy(&engine->bind, bind, sizeof(*bind));
    nd645_report_reset(&engine->follow);
}

#ifndef __arm__
static nd645_effect_t *effect_new(nd645_engine_t *engine)
{
    nd645_effect_t *effect;
    if (engine->effect_count >= ND645_EFFECT_CAPACITY) {
        engine->dropped++;
        return NULL;
    }
    effect = &engine->effects[engine->effect_count++];
    effect->bytes[0] = 0;
    effect->bytes[1] = 0;
    effect->bytes[2] = 0;
    effect->bytes[3] = 0;
    return effect;
}

/* Every received frame proves the channel is alive. */
static void frame_effects(nd645_engine_t *engine)
{
    nd645_effect_t *effect = effect_new(engine);
    if (effect != NULL) {
        effect->kind = ND645_EFFECT_COMM_DISPLAY;
        effect->channel = engine->bind.channel;
        effect->value = 0;
    }
    if ((engine->bind.channel == ND645_CHL_IR)
        && (engine->bind.meter != NULL)) {
        uint32_t list_num =
            (uint32_t)nd_mb_get_lcd_autodis_list_num(engine->bind.meter);
        uint32_t keep_sec =
            (uint32_t)nd_mb_get_lcd_autodis_keep_sec(engine->bind.meter);
        effect = effect_new(engine);
        if (effect != NULL) {
            effect->kind = ND645_EFFECT_BACKLIGHT;
            effect->channel = engine->bind.channel;
            effect->value = 2u * list_num * keep_sec;
        }
    }
}
#endif

static void process_follow(nd645_engine_t *engine)
{
    nd645_follow_reply_t reply;
    if (nd645_report_pull(&engine->follow, engine->follow_win,
                          (uint16_t)sizeof(engine->follow_win),
                          engine->request.data, engine->request.data_len,
                          &reply) == 0) {
        return;
    }
    engine->response_ctrl = reply.ctrl;
    engine->response = reply.data;
    engine->append_segment = reply.append_segment;
    engine->segment_no = reply.segment_no;
    engine->pending = 1;
}

static void process_object(nd645_engine_t *engine, const nd645_route_t *route)
{
    nd645_command_ctx_t ctx;
    nd645_command_result_t result;
    uint16_t len;
    uint16_t first;
#ifdef __arm__
    ctx.port = NULL;
    ctx.port_ctx = engine->bind.meter;
#else
    ctx.port = engine->bind.object_port;
    ctx.port_ctx = engine->bind.object_ctx;
#endif
    ctx.scratch = engine->bind.scratch;
    ctx.link = &engine->link;
    ctx.tsa = engine->bind.tsa;
    ctx.frame = engine->rx;
    nd645_command_run(&ctx, route, &engine->request, &result);
    /* The handler may change both segment limits even when it goes silent;
     * the follow limit persists into the next 0x12 frame. */
    engine->follow.follow_max = engine->link.follow_segment_MaxLen;
    if (result.ctrl == 0u) {
        return;
    }
    engine->response_ctrl = result.ctrl;
    engine->response = result.data;
    engine->append_segment = 0;
    engine->segment_no = 0;
    len = result.data.len;
    if (route->dispatch == ND645_DISPATCH_OBJECT) {
        first = engine->link.first_segment_MaxLen;
        if (len > first) {
            if (nd645_report_window(&engine->follow, engine->follow_win,
                                    (uint16_t)sizeof(engine->follow_win),
                                    result.data.ptr + first,
                                    (uint16_t)(len - first), 0) == 0) {
                engine->response.len = first;
                engine->response_ctrl = (uint8_t)(engine->response_ctrl
                                                  | FOLLOW_FRAM_FLAG);
            }
        } else if ((result.ctrl == 0x91u)
                   
#ifndef __arm__
        && (engine->bind.follow_report != NULL)
#endif

                   && (len <= engine->bind.scratch.cap)) {
            nd_mut_span_t out = {
                engine->bind.scratch.ptr + len,
                (uint16_t)(engine->bind.scratch.cap - len), 0
            };
            #if defined(__arm__)
            int added = nd645_link_follow_report(engine->bind.meter,
                                                   out);
#else
            int added = engine->bind.follow_report(engine->bind.follow_ctx,
                                                   out);
#endif
            if ((added > 0) && (added <= (int)out.cap)
                && (nd645_report_window(&engine->follow,
                                        engine->follow_win,
                                        (uint16_t)sizeof(engine->follow_win),
                                        result.data.ptr + len,
                                        (uint16_t)added, 1) == 0)) {
                engine->response_ctrl = (uint8_t)(engine->response_ctrl
                                                  | FOLLOW_FRAM_FLAG);
            }
        }
    }
    engine->pending = 1;
}

static void process_frame(nd645_engine_t *engine)
{
    nd645_request_t *request = &engine->request;
    nd645_route_t route;
#ifdef __arm__
    nd645_link_on_frame(engine->bind.meter, engine->bind.channel);
#else
    frame_effects(engine);
#endif
    nd645_request_decode(request, engine->rx, engine->frame.frame_len);
    request->sa = nd645_request_classify(request->addr, engine->bind.tsa);
    if (request->sa == SA_TYPE_NONE645) {
        return;
    }
    if ((request->ctrl != 0x12u) || (engine->follow.active == 0u)) {
        nd645_report_reset(&engine->follow);
    }
    memset(&engine->link, 0, sizeof(engine->link));
    engine->link.channel = engine->bind.channel;
    engine->link.SA = request->sa;
    engine->link.ctrl = request->ctrl;
    engine->link.apdu_rx_len = request->data_len;
    engine->link.first_segment_MaxLen = MAX_READ_DATAFILED_LEN;
    engine->link.follow_segment_MaxLen = engine->follow.follow_max;
    if ((request->ctrl == 0x14u) && (request->data_len >= 12u)) {
        memcpy(engine->link.password, request->data + 4, 4);
#ifdef __arm__
        nd645_link_on_handler(engine->bind.meter, request->data + 8);
#else
        nd645_effect_t *effect = effect_new(engine);
        if (effect != NULL) {
            effect->kind = ND645_EFFECT_HANDLER_STORE;
            effect->channel = 0;
            effect->value = 0;
            memcpy(effect->bytes, request->data + 8, 4);
        }
#endif
    }
    route = nd645_request_route(request, engine->rx + 1, engine->bind.tsa);
    switch (route.dispatch) {
    case ND645_DISPATCH_FOLLOW:
        process_follow(engine);
        break;
    case ND645_DISPATCH_ADDRESS:
    case ND645_DISPATCH_OBJECT:
        process_object(engine, &route);
        break;
    default:
        break;
    }
}

__attribute__((noinline))
static void rx_drop_one(nd645_engine_t *engine)
{
    memmove(engine->rx, engine->rx + 1,
            (size_t)(engine->rx_len - 1u));
    engine->rx_len--;
}

nd645_engine_rx_t nd645_engine_feed(void *storage, uint8_t byte)
{
    nd645_engine_t *engine = storage;
    if ((engine == NULL) || (engine->pending != 0u)) {
        return ND645_RX_NEED_MORE;
    }
    if (engine->rx_len >= sizeof(engine->rx)) {
        rx_drop_one(engine);
    }
    engine->rx[engine->rx_len++] = byte;
    for (;;) {
        nd645_frame_result_t result = nd645_frame_parse(engine->rx,
                                                        engine->rx_len,
                                                        &engine->frame);
        if (result == ND645_FRAME_OK) {
            process_frame(engine);
            engine->rx_len = 0;
            return ND645_RX_FRAME_READY;
        }
        if (result == ND645_FRAME_NEED_MORE) {
            return ND645_RX_NEED_MORE;
        }
        if (engine->rx_len <= 1u) {
            engine->rx_len = 0;
            return ND645_RX_NEED_MORE;
        }
        rx_drop_one(engine);
    }
}

void nd645_engine_rx_reset(void *storage)
{
    nd645_engine_t *engine = storage;
    if (engine != NULL) {
        engine->rx_len = 0;
    }
}
int nd645_engine_take_response(void *storage, nd_mut_span_t out)
{
    nd645_engine_t *engine = storage;
    int length;
    if ((engine == NULL) || (engine->pending == 0u)) {
        return 0;
    }
    length = nd645_frame_tx(out, engine->bind.tsa, engine->response_ctrl,
                            engine->response.ptr, engine->response.len,
                            engine->append_segment != 0u ? engine->segment_no
                                                         : 0u);
    engine->pending = 0;
    return length;
}
uint8_t nd645_engine_take_effects(void *storage, nd645_effect_t *effects,
                                  uint8_t capacity)
{
#ifdef __arm__
    (void)storage;
    (void)effects;
    (void)capacity;
    return 0;
#else
    nd645_engine_t *engine = storage;
    uint8_t count;
    if ((engine == NULL) || (effects == NULL) || (capacity == 0u)) {
        return 0;
    }
    count = (engine->effect_count < capacity) ? engine->effect_count
                                              : capacity;
    memcpy(effects, engine->effects, (size_t)count * sizeof(*effects));
    if (count < engine->effect_count) {
        memmove(engine->effects, engine->effects + count,
                (size_t)(engine->effect_count - count) * sizeof(*effects));
    }
    engine->effect_count = (uint8_t)(engine->effect_count - count);
    return count;
#endif
}
uint32_t nd645_engine_effects_dropped(void *storage)
{
#ifdef __arm__
    (void)storage;
    return 0;
#else
    nd645_engine_t *engine = storage;
    return engine != NULL ? engine->dropped : 0;
#endif
}
