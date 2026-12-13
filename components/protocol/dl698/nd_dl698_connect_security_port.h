#ifndef ND_DL698_CONNECT_SECURITY_PORT_H
#define ND_DL698_CONNECT_SECURITY_PORT_H

#include <stdint.h>

#include "components/core/types/nd_span.h"

/* CONNECT mechanism work the wire layer cannot do: the product reads the
 * password parameter block, runs the ESAM key consult and reads the ESAM
 * session info. The session layer decodes values, maps the status to DAR
 * and applies effects; the port writes only caller buffers. */

typedef enum {
    ND_DL698_CONNECT_OK = 0,
    ND_DL698_CONNECT_BAD_PASSWORD,
    ND_DL698_CONNECT_NO_KEY,
    ND_DL698_CONNECT_ESAM_INFO_ERROR
} nd_dl698_connect_status_t;

typedef struct {
    nd_span_t password;     /* decoded mechanism password */
    uint8_t client_index;
    uint8_t channel;
} nd_dl698_connect_password_t;

typedef struct {
    const uint8_t *body;    /* mechanism bytes after the version field */
    uint16_t body_len;
    uint8_t from_terminal;
    uint8_t client_index;
    uint8_t channel;
    uint8_t *rn_out;        /* caller buffer for the RN/MAC payload */
    uint16_t rn_capacity;
} nd_dl698_connect_symmetry_t;

typedef struct {
    uint8_t client_index;
    uint8_t channel;
    uint8_t *info;          /* caller scratch, pre-filled with the CONNECT body */
    uint16_t info_capacity;
} nd_dl698_connect_info_t;

/* Cardinality >= 2 protocol seam: targets/metering/stategrid_single/app/dl698_connect_security_port.c
 * and the host fake in tests/unit/test_nd698_session.c. -fstack-usage: callees are
 * those implementations only. */
typedef struct nd_dl698_connect_security_port {
    nd_dl698_connect_status_t (*password_check)(
        void *ctx, const nd_dl698_connect_password_t *req);
    nd_dl698_connect_status_t (*symmetry_consult)(
        void *ctx, const nd_dl698_connect_symmetry_t *req);
    nd_dl698_connect_status_t (*esam_session_info)(
        void *ctx, const nd_dl698_connect_info_t *req,
        uint32_t *timeout_seconds);
} nd_dl698_connect_security_port_t;

#endif
