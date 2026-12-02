#ifndef ND_DL645_COMMAND_H
#define ND_DL645_COMMAND_H

#include <stdint.h>

#include "components/core/types/nd_span.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/protocol/dl645/nd645_request.h"
#include "components/protocol/dl645/nd_dl645_object_port.h"

/* 645 command layer: the object port call and the response decision. */

typedef struct {
    const nd_dl645_object_port_t *port;
    void *port_ctx;
    nd_mut_span_t scratch;
    struct context_645_t *link;
    const uint8_t *tsa;
    uint8_t *frame;          /* frame base, for port request offsets */
} nd645_command_ctx_t;

typedef struct {
    uint8_t ctrl;            /* response control; 0 means silent */
    nd_span_t data;
} nd645_command_result_t;

void nd645_command_run(const nd645_command_ctx_t *ctx,
                       const nd645_route_t *route,
                       const nd645_request_t *request,
                       nd645_command_result_t *result);

#endif
