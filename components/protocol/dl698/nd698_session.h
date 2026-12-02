#ifndef ND_DL698_SESSION_H
#define ND_DL698_SESSION_H

#include <stdint.h>

#include "components/core/types/nd_span.h"
#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_types.h"

/* CONNECT/RELEASE session state. The session owns the negotiated config and
 * absolute deadlines; every meter-base write is returned as an effect for
 * the target to apply. */

typedef enum {
    ND698_SESSION_NONE = 0,
    ND698_SESSION_CONNECTED,
    ND698_SESSION_SUSPENDED
} nd698_session_phase_t;

typedef struct {
    nd698_session_phase_t phase;
    uint8_t client_index;
    uint8_t channel;
    nd698_connect_t cfg;
    uint32_t connect_deadline;
    uint32_t esam_deadline;
    uint8_t rn[64];
    uint8_t rn_len;
} nd698_session_t;

void nd698_session_init(nd698_session_t *session);
nd698_connect_t nd698_session_default_config(uint8_t channel);

/* Request = the 38-byte CONNECT body plus the mechanism bytes. The response
 * body starts after service/PIID. Returns 1 handled, <0 error. */
int nd698_session_connect(nd698_session_t *session,
                          const nd698_engine_bind_t *bind,
                          uint8_t client_index, uint8_t channel, uint8_t ca,
                          uint8_t sa_type_raw, uint32_t now_seconds,
                          nd_span_t request,
                          nd_mut_span_t out, uint16_t *out_len,
                          nd698_effect_sink_t *effects);

int nd698_session_release(nd698_session_t *session,
                          const nd698_engine_bind_t *bind,
                          uint8_t client_index, uint8_t channel,
                          nd_mut_span_t out, uint16_t *out_len,
                          nd698_effect_sink_t *effects);

void nd698_session_tick(nd698_session_t *session, uint32_t now_seconds,
                        nd698_effect_sink_t *effects);

/* Target-driven disconnect (timeout or reset) for one client and channel.
 * Mirrors the old channel-scoped disconnect: clear the connection, and clear
 * the program list only when the other client on this channel is idle. */
int nd698_session_disconnect(nd698_session_t *session,
                             const nd698_engine_bind_t *bind,
                             uint8_t client_index, uint8_t channel,
                             nd698_effect_sink_t *effects);

#endif
