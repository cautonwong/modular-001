#ifndef ND_DL698_SECURITY_PORT_H
#define ND_DL698_SECURITY_PORT_H

#include <stdint.h>

/* Security policy the wire layer cannot answer: product tables, the
 * parameter block and meter-base session state live behind this port. The
 * protocol decodes the wire and maps the result to DAR; the product decides
 * allow/deny. */

typedef struct nd_dl698_security_access {
    uint32_t oad;
    uint8_t cmd;                 /* 0 get, 1 set, 2 action */
    uint8_t security_choice;     /* raw wire byte; 0xff when absent */
    uint8_t verification_choice; /* raw wire byte */
    uint8_t client_index;        /* 0 server, 1 terminal */
    uint8_t channel_is_ir;
    uint8_t *scratch;            /* caller-owned, at least the explicit
                                    security-mode table length */
} nd_dl698_security_access_t;

typedef struct nd_dl698_security_req {
    uint8_t security_choice;     /* ND_SECURITY_CHOICE_* */
    uint8_t verification_choice; /* ND_SECURITY_AUTH_* */
    uint8_t client_index;
    uint8_t sa_type;             /* ND_SECURITY_SA_* */
    uint8_t channel_is_ir;
    uint8_t report_response;
    uint8_t get_request;
    uint32_t oad;
} nd_dl698_security_req_t;

enum nd_dl698_security_result {
    ND_DL698_SEC_ALLOW = 1,
    ND_DL698_SEC_SILENT = 0,
    ND_DL698_SEC_DENY_RW = -1,
    ND_DL698_SEC_DENY_AUTH = -2,
    ND_DL698_SEC_DENY_AUTH_FAILED = -3,
    ND_DL698_SEC_DENY_OTHER = -4
};

/* Cardinality >= 2 protocol seam: targets/metering/stategrid_single/app/dl698_security_port.c
 * and the host fakes in tests/unit/test_nd698_object.c, test_nd698_record.c,
 * test_nd698_security.c and test_nd698_security_wrap.c. -fstack-usage: callees
 * are those implementations only. */
typedef struct nd_dl698_security_port {
    int (*mode_check)(void *ctx, const nd_dl698_security_access_t *access);
    int (*request_check)(void *ctx, const nd_dl698_security_req_t *req);
} nd_dl698_security_port_t;

#endif
