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
} nd_dl698_object_req_t;

typedef struct nd_dl698_object_rsp {
    uint8_t *data;      /* caller-owned encode buffer */
    uint16_t capacity;  /* writable bytes in data */
    uint16_t length;    /* encoded bytes on success */
    int16_t dar;        /* positive DAR when the method fails */
} nd_dl698_object_rsp_t;

typedef struct nd_dl698_object_port {
    void *ctx;
    int (*energy)(void *ctx, const nd_dl698_object_req_t *req,
                  nd_dl698_object_rsp_t *rsp);
    int (*demand)(void *ctx, const nd_dl698_object_req_t *req,
                  nd_dl698_object_rsp_t *rsp);
    int (*event)(void *ctx, const nd_dl698_object_req_t *req,
                 nd_dl698_object_rsp_t *rsp);
    int (*freeze)(void *ctx, const nd_dl698_object_req_t *req,
                  nd_dl698_object_rsp_t *rsp);
    int (*parameter)(void *ctx, const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp);
    int (*control)(void *ctx, const nd_dl698_object_req_t *req,
                   nd_dl698_object_rsp_t *rsp);
    int (*monitor)(void *ctx, const nd_dl698_object_req_t *req,
                   nd_dl698_object_rsp_t *rsp);
    int (*other)(void *ctx, const nd_dl698_object_req_t *req,
                 nd_dl698_object_rsp_t *rsp);
} nd_dl698_object_port_t;

#endif /* ND_APPLICATION_ADAPTERS_DL698_OBJECT_PORT_H */
