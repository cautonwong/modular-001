#ifndef ND_DL645_ENGINE_H
#define ND_DL645_ENGINE_H

#include <stddef.h>
#include <stdint.h>

#include "components/core/ports/meter_base_queries.h"
#include "components/core/types/nd_span.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/protocol/dl645/nd_dl645_object_port.h"

/* The 645 engine is an opaque aggregate: the target allocates the storage,
 * binds ports and buffers once, then feeds bytes and pulls responses. */

typedef enum {
    ND645_EFFECT_COMM_DISPLAY = 0,  /* channel：IR/485 or PLC display timer */
    ND645_EFFECT_BACKLIGHT,         /* value = seconds */
    ND645_EFFECT_HANDLER_STORE      /* bytes[4] = 0x14 handler code */
} nd645_effect_kind_t;

typedef struct {
    nd645_effect_kind_t kind;
    uint8_t channel;
    uint32_t value;
    uint8_t bytes[4];
} nd645_effect_t;

/* Target policy for the 0x91 follow report block: append bytes to out and
 * return the count, or <=0 for none. */
typedef int (*nd645_follow_report_fn)(void *ctx, nd_mut_span_t out);

typedef struct {
    nd_mut_span_t scratch;       /* response/port tx buffer, >= 1200 bytes */
#ifndef __arm__
    const nd_dl645_object_port_t *object_port;
    void *object_ctx;
    nd645_follow_report_fn follow_report;
    void *follow_ctx;
#endif
    void *meter;                 /* opaque product context */
    const uint8_t *tsa;          /* 6-byte meter address */
    uint8_t channel;
} nd645_engine_bind_t;

typedef enum {
    ND645_RX_NEED_MORE = 0,
    ND645_RX_FRAME_READY         /* one frame was consumed */
} nd645_engine_rx_t;

size_t nd645_engine_size(void);
void nd645_engine_init(void *storage, size_t size,
                       const nd645_engine_bind_t *bind);

/* Feed one byte. FRAME_READY means one frame was consumed: take the response
 * (possibly none) and drop all fed bytes from the caller queue. */
nd645_engine_rx_t nd645_engine_feed(void *engine, uint8_t byte);

/* Abandon a partial frame after a scan finds nothing; the caller keeps the
 * bytes, matching the legacy filter that rewinds on failure. */
void nd645_engine_rx_reset(void *engine);

/* Build the pending wire frame: length, 0 when the frame was silent, <0 on a
 * short buffer. */
int nd645_engine_take_response(void *engine, nd_mut_span_t out);

/* Pull pending effects; the target applies them to meter_base. */
uint8_t nd645_engine_take_effects(void *engine, nd645_effect_t *effects,
                                  uint8_t capacity);
uint32_t nd645_engine_effects_dropped(void *engine);

#ifdef __arm__
void nd645_link_on_frame(void *meter, uint8_t channel);
void nd645_link_on_handler(void *meter, const uint8_t handler[4]);
#endif

#endif
