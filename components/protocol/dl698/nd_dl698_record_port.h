#ifndef ND_PROTOCOL_DL698_RECORD_PORT_H
#define ND_PROTOCOL_DL698_RECORD_PORT_H

#include <stdint.h>

/* The 698 adapter asks the product for the record-selection business behind
 * GET-Request-Record: reading the RSD/RCSD selection, walking the stored
 * record, and writing the response tail. The request carries the selector
 * kind and the undecoded bytes after the selector byte; the method parses
 * them the way the legacy selector decoders did, writes the response bytes
 * at out, and reports how far it advanced through input. The table holds no
 * state; the composition root binds the static const table and a per-link
 * context once, and passes the context with every call. */

struct context_698_t;

/* Selector value reserved for an internal package fetch: input is the RSD
 * selector-9 payload followed by the RCSD, out receives only the record
 * package (no RCSD echo or selection byte). */
#define ND_DL698_RECORD_SELECT_PACKAGE 0x89u

typedef struct nd_dl698_record_req {
    uint32_t oad;        /* requested record OAD */
    uint8_t selector;    /* RSD selector kind, already consumed from input */
    void *pipeline;      /* opaque nd_pipeline_view_t of the request */
    const uint8_t *input; /* bytes after the selector byte */
    uint16_t input_len;
    uint8_t *out;        /* response buffer at p + cache->wr */
    uint16_t capacity;   /* writable bytes in out */
} nd_dl698_record_req_t;

typedef struct nd_dl698_record_rsp {
    uint16_t length;     /* response bytes written at out */
    uint16_t consumed;   /* input bytes consumed */
    int16_t dar;         /* positive DAR when the record read fails */
} nd_dl698_record_rsp_t;

typedef struct nd_dl698_record_port {
    int (*read)(void *ctx, const nd_dl698_record_req_t *req,
                nd_dl698_record_rsp_t *rsp);
} nd_dl698_record_port_t;

#endif /* ND_PROTOCOL_DL698_RECORD_PORT_H */
