#ifndef ND_APPLICATION_ADAPTERS_DL698_OBJECT_PORT_H
#define ND_APPLICATION_ADAPTERS_DL698_OBJECT_PORT_H

#include <stdint.h>

/* The 698 adapter asks the product composition root for every object-class
 * access it serves. One method per object class group; the root switches on
 * the OI carried in the request. The port never moves bytes: the target owns
 * the UART/PLC/IR side and the adapter only sees decoded requests. */

typedef enum {
    ND_DL698_ACCESS_GET = 0,
    ND_DL698_ACCESS_SET = 1,
    ND_DL698_ACCESS_ACTION = 2
} nd_dl698_access_t;

typedef struct nd_dl698_object_req {
    uint32_t oad;       /* wire OAD: OI in bits 31..16, attribute, index */
    uint16_t oid;       /* OI (OAD >> 16); the composition root switches on it */
    const uint8_t *data; /* request data after the OAD; NULL for GET */
    uint16_t data_len;
    uint8_t access;     /* nd_dl698_access_t */
    uint8_t selector;   /* RSD selector; 0 for GET normal and SET/ACTION */
    uint8_t channel;    /* link the request arrived on */
    uint8_t sa;         /* caller SA byte; SA_TYPE() reads its class */
    uint8_t ca;         /* caller CA byte; CA_TYPE_TER() reads it */
    uint8_t security_choice;
    uint8_t verification_choice;
    uint8_t time_tag_valid;
    uint8_t time_tag[11];
    uint8_t no_context; /* legacy internal read with no live 698 session */
} nd_dl698_object_req_t;

typedef struct nd_dl698_object_rsp {
    const struct nd_dl698_object_req *req; /* request being answered */
    uint8_t *data;      /* caller-owned encode buffer */
    uint16_t capacity;  /* writable bytes in data */
    uint16_t length;    /* encoded bytes written on success */
    int16_t dar;        /* positive DAR when the method fails */
    uint8_t no_reply;   /* the method suppressed the response */
} nd_dl698_object_rsp_t;

typedef int (*nd_dl698_object_fn)(void *ctx, const nd_dl698_object_req_t *req,
                                  nd_dl698_object_rsp_t *rsp);

/* The table holds no state so the product publishes one static const copy;
 * the opaque context is bound by the composition root in the consumer's
 * context and passed with every call. */
/* Cardinality >= 2 protocol seam: targets/metering/stategrid_single/app/dl698_object_port.c
 * and the host fakes in tests/unit/test_nd698_object.c and test_nd698_report.c.
 * -fstack-usage: callees are those implementations only. */
typedef struct nd_dl698_object_port {
    nd_dl698_object_fn energy;
    nd_dl698_object_fn demand;
    nd_dl698_object_fn event;
    nd_dl698_object_fn freeze;
    nd_dl698_object_fn parameter;
    nd_dl698_object_fn control;
    nd_dl698_object_fn monitor;
    nd_dl698_object_fn other;
} nd_dl698_object_port_t;

#endif /* ND_APPLICATION_ADAPTERS_DL698_OBJECT_PORT_H */
