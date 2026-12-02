#ifndef ND_DL698_REQUEST_H
#define ND_DL698_REQUEST_H

#include <stdint.h>

#include "components/core/types/nd_span.h"
#include "components/protocol/dl698/nd698_types.h"

/* Decoded request header and the spans the handlers consume. The parse
 * functions fill one object per frame; handlers never touch APDU offsets. */

typedef struct {
    uint8_t ctrl;
    uint8_t sa;
    uint8_t ca;
    uint8_t la;
    uint8_t addr_len;
    uint8_t addr[16];
    uint8_t time_tag_valid;   /* 0/1/2, as decoded */
} nd698_header_t;

typedef struct {
    nd698_header_t header;
    uint8_t service;
    uint8_t choice;
    uint8_t piid;
    uint8_t client_index;     /* 0 server, 1 terminal */
    uint8_t channel;
    nd_span_t oads;           /* OAD list bytes as carried */
    uint16_t oad_count;
    nd_span_t time_tag;       /* 1 byte (tag 0/2) or 11 bytes (tag 1) */
    uint8_t security_choice;  /* raw wire byte, 0xff absent */
    uint8_t verification_choice;
    nd_span_t security_data;
} nd698_request_t;

typedef struct {
    uint8_t service;
    uint8_t piid;
    nd_mut_span_t body;
    uint16_t oad_count;
    nd698_status_t status;
    int dar;                  /* only converted when written */
} nd698_response_t;

/* Parse the request body after the service octet (already security-unwrapped):
 * choice, PIID, the OAD list (span + count), the request body length, and the
 * trailing time tag. now_seconds is the last tick value used to decide tag
 * validity. Returns 0 or -1 when the APDU length does not match. */
int nd698_request_parse(nd_span_t apdu, uint16_t offset, uint32_t now_seconds,
                        nd698_request_t *req);

#endif
