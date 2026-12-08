#ifndef ND_DL645_REQUEST_H
#define ND_DL645_REQUEST_H

#include <stdint.h>

#include "components/protocol/dl645/nd645_types.h"
#include "components/protocol/dl645/nd_dl645_object_port.h"

/* 645 request layer: address matching, the control-byte route, and the
 * request value object. No state lives here. */

typedef struct {
    uint8_t ctrl;
    uint8_t sa;              /* SA_TYPE_*645, or SA_TYPE_NONE645 */
    uint8_t addr[ND645_ADDR_LEN]; /* copy used for classification */
    uint32_t id;             /* data DI, little endian */
    uint8_t *data;
    uint16_t data_len;
} nd645_request_t;

typedef enum {
    ND645_DISPATCH_OBJECT = 0,   /* action is valid; call the object port */
    ND645_DISPATCH_FOLLOW,       /* 0x12 follow-up frame */
    ND645_DISPATCH_ADDRESS,      /* 0x13 read address */
    ND645_DISPATCH_SILENT        /* no answer */
} nd645_dispatch_t;

typedef struct {
    nd645_dispatch_t dispatch;
    nd_dl645_action_t action;
    uint16_t rx_offset;      /* 0 frame base, 10 data, 11 long-frame data */
    uint8_t readback;        /* port writes tx_len; engine reads it back */
} nd645_route_t;

/* 0 when addr equals tsa (after an optional trailing-0xAA fill), 1 otherwise.
 * The fill mutates addr; it is the legacy wildcard rule. */
uint8_t nd645_addr_match(uint8_t addr[ND645_ADDR_LEN],
                         const uint8_t tsa[ND645_ADDR_LEN], uint8_t wildcard);
uint8_t nd645_addr_all(const uint8_t addr[ND645_ADDR_LEN], uint8_t value);

/* Classify a request address: exact, wildcard, 99 broadcast, or none. */
uint8_t nd645_request_classify(const uint8_t addr[ND645_ADDR_LEN],
                               const uint8_t tsa[ND645_ADDR_LEN]);

/* Parse the header fields of a frame into the request object and unscramble
 * the data bytes in place. */
void nd645_request_decode(nd645_request_t *request, const uint8_t *buf,
                          uint16_t len);

/* Map the control byte to a dispatch and, for object actions, the port
 * action, request offset and tx_len contract. frame_addr is the in-frame
 * address, which the legacy wildcard gate folds in place. */
nd645_route_t nd645_request_route(const nd645_request_t *request,
                                  uint8_t frame_addr[ND645_ADDR_LEN],
                                  const uint8_t tsa[ND645_ADDR_LEN]);

#endif
