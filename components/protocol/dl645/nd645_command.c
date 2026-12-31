#include "components/protocol/dl645/nd645_command.h"

#include <stddef.h>
#include <string.h>

static nd_dl645_action_fn action_method(const nd_dl645_object_port_t *port,
                                        nd_dl645_action_t action)
{
    uint32_t idx = (uint32_t)((int32_t)action - 1);
    return (idx < 17u) ? port->dispatch : NULL;
}

static void result_silent(nd645_command_result_t *result)
{
    result->ctrl = 0;
    result->data = (nd_span_t){ NULL, 0 };
}

static void result_error_byte(nd645_command_result_t *result,
                              nd_mut_span_t scratch, uint8_t error)
{
    if (scratch.cap < 1u) {
        result_silent(result);
        return;
    }
    scratch.ptr[0] = error;
    result->ctrl = 0;
    result->data = (nd_span_t){ scratch.ptr, 1 };
}

void nd645_command_run(const nd645_command_ctx_t *ctx,
                       const nd645_route_t *route,
                       const nd645_request_t *request,
                       nd645_command_result_t *result)
{
    nd_dl645_request_t call;
    nd_dl645_action_fn method;
    uint8_t tx_len = 0;
    int8_t error;
    uint16_t len;

    result_silent(result);
    if ((ctx == NULL) || (route == NULL) || (request == NULL)) {
        return;
    }
    if (route->dispatch == ND645_DISPATCH_ADDRESS) {
        result->ctrl = (uint8_t)(request->ctrl | 0x80u);
        result->data = (nd_span_t){ ctx->tsa, ND645_ADDR_LEN };
        return;
    }
#ifdef __arm__
    (void)method;
    if (route->dispatch != ND645_DISPATCH_OBJECT) {
        return;
    }
    if ((uint32_t)((int32_t)route->action - 1) >= 17u) {
        result_error_byte(result, ctx->scratch, RS_ERR_ID);
        result->ctrl = (uint8_t)(request->ctrl | 0xC0u);
        return;
    }
#else
    if ((route->dispatch != ND645_DISPATCH_OBJECT)
        || (ctx->port == NULL)) {
        return;
    }
    method = action_method(ctx->port, route->action);
    if (method == NULL) {
        result_error_byte(result, ctx->scratch, RS_ERR_ID);
        result->ctrl = (uint8_t)(request->ctrl | 0xC0u);
        return;
    }
#endif

    call.action = route->action;
    call.channel = ctx->link->channel;
    call.rx = ctx->frame + route->rx_offset;
    call.rx_len = request->data_len;
    call.tx = ctx->scratch.ptr;
    call.tx_len = &tx_len;
#ifdef __arm__
    error = nd645_link_object_dispatch(ctx->port_ctx, ctx->link, &call);
#else
    error = method(ctx->port_ctx, ctx->link, &call);
#endif
    if (error == -1) {
        return;
    }
    len = route->readback != 0u ? tx_len : 0u;
    if (error == 0) {
        /* The legacy write path discards whatever the handler staged. */
        if (route->action == ND_DL645_WRITE_DI) {
            len = 0;
        }
        if (len > ctx->scratch.cap) {
            return;
        }
        result->ctrl = (uint8_t)(request->ctrl | 0x80u);
        result->data = (nd_span_t){ ctx->scratch.ptr, len };
        return;
    }
    if ((request->ctrl == 0x1Cu) && (request->data_len >= 2u)
        && (request->data[0] == 0x01u) && (request->data[1] == 0x98u)) {
        if (ctx->scratch.cap < 2u) {
            return;
        }
        ctx->scratch.ptr[0] = 0;
        ctx->scratch.ptr[1] = 0;
        len = 2;
    } else if (request->ctrl != 0x03u) {
        if (ctx->scratch.cap < 1u) {
            return;
        }
        ctx->scratch.ptr[0] = (uint8_t)error;
        len = 1;
    } else if (len > ctx->scratch.cap) {
        return;
    }
    result->ctrl = (uint8_t)(request->ctrl | 0xC0u);
    result->data = (nd_span_t){ ctx->scratch.ptr, len };
}
