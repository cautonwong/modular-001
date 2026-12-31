#ifndef ND_DL698_ENGINE_H
#define ND_DL698_ENGINE_H

#include <stddef.h>
#include <stdint.h>

#include "components/core/ports/meter_base_queries.h"
#include "components/core/types/nd_span.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_connect_security_port.h"
#include "components/protocol/dl698/nd_dl698_esam_port.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/protocol/dl698/nd_dl698_record_port.h"
#include "components/protocol/dl698/nd_dl698_report_port.h"
#include "components/protocol/dl698/nd_dl698_security_port.h"

/* The 698 engine is an opaque aggregate: the target allocates the storage,
 * binds ports and buffers once, then feeds bytes and pulls responses. */

typedef enum {
    ND698_EFFECT_CONNECT_SET = 0,     /* status true, channel, count 0 */
    ND698_EFFECT_CONNECT_CLEAR,       /* status false, connect+esam 0 */
    ND698_EFFECT_CONNECT_REJECT,      /* status false, connect 0, esam kept */
    ND698_EFFECT_CONNECT_DEADLINE,    /* value = negotiated seconds */
    ND698_EFFECT_ESAM_DEADLINE,       /* value = esam seconds */
    ND698_EFFECT_SESSION_TIMEOUT,     /* client, channel */
    ND698_EFFECT_PROGRAM_LIST_CLEAR,
    ND698_EFFECT_TERM_AUTH_CLEAR,
    ND698_EFFECT_CLIENT_ADDR_SET      /* value = CA */
} nd698_effect_kind_t;

typedef struct {
    nd698_effect_kind_t kind;
    uint8_t client;
    uint8_t channel;
    uint32_t value;
} nd698_effect_t;

/* Effect sink shared by the engine queue and the session. A full sink drops
 * the newest entry and counts it, so the target keeps the order it saw. */
typedef struct {
#ifdef __arm__
    void *meter;
    int status;
#else
    nd698_effect_t *items;
    uint8_t capacity;
    uint8_t count;
    uint32_t *dropped;
#endif
} nd698_effect_sink_t;

/* Request/response work area shared by every 698 link on one product. The
 * caller owns the two buffers and initializes owner to NULL; a link holds the
 * whole work area for one transaction, so another link's frame is dropped
 * instead of overwriting a half-built answer. */
typedef struct {
    uint8_t *apdu;
    uint16_t apdu_cap;
    uint8_t *response;
    uint16_t response_cap;
    void *owner;
} nd698_apdu_work_t;

typedef struct {
    nd_mut_span_t scratch;      /* caller-owned protocol scratch */
    nd698_apdu_work_t *work;    /* caller-owned shared APDU work area */
    nd_mut_span_t rx;           /* caller-owned per-link request ring */
#ifndef __arm__
    const nd_dl698_object_port_t *object_port;
    void *object_ctx;
    const nd_dl698_record_port_t *record_port;
    const nd_dl698_report_port_t *report_port;
    const nd_dl698_security_port_t *security_port;
    const nd_dl698_esam_port_t *esam_port;
    const nd_dl698_connect_security_port_t *connect_port;
    void *security_ctx;
    void *esam_ctx;
    void *connect_ctx;
#endif
    void *record_ctx;
    void *report_ctx;
    void *meter;                /* opaque product context */
    const uint8_t *tsa;         /* 6-byte meter address */
    uint8_t channel;
} nd698_engine_bind_t;

typedef enum {
    ND698_RX_NEED_MORE = 0,
    ND698_RX_FRAME_READY
} nd698_engine_rx_t;

size_t nd698_engine_size(void);
void nd698_engine_init(void *storage, size_t size,
                       const nd698_engine_bind_t *bind);

/* Feed one byte. FRAME_READY means take_response can produce the answer. */
nd698_engine_rx_t nd698_engine_feed(void *engine, uint8_t byte);

/* Advance time-based work (session deadlines). */
void nd698_engine_tick(void *engine, uint32_t now_seconds);

/* Build the pending response: length, 0 silent, <0 error. */
int nd698_engine_take_response(void *engine, nd_mut_span_t out);

/* Control byte for framing the pending response (the segment bit is set on
 * a segmented response). */
uint8_t nd698_engine_response_ctrl(void *engine);
uint8_t nd698_engine_take_rx_ok(void *engine);
uint8_t nd698_engine_last_ca(void *engine);

/* Build one due report: length, 0 none, <0 error. */
int nd698_engine_report_poll(void *engine, uint32_t now_seconds,
                             nd_mut_span_t out);

/* Target-driven disconnect for one client and channel (timeout or reset):
 * emits CONNECT_CLEAR and, when the other client is idle, PROGRAM_LIST_CLEAR,
 * then clears the matching session. Returns 0 or -1 on bad client/channel. */
int nd698_engine_disconnect(void *engine, uint8_t client, uint8_t channel);

/* Pull pending effects; the target applies them to meter_base. */
uint8_t nd698_engine_take_effects(void *engine, nd698_effect_t *effects,
                                  uint8_t capacity);
uint32_t nd698_engine_effects_dropped(void *engine);

#endif
