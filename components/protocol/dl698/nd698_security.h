#ifndef ND_DL698_SECURITY_H
#define ND_DL698_SECURITY_H

#include <stdint.h>

#include "components/core/types/nd_span.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_security_port.h"

/* SECURITY-Request/Response wire layer: the choice octet, the octet-string
 * payload and the verification octet. The payload is a span into the APDU;
 * the port runs the product policy. */

typedef struct {
    uint8_t raw_choice;       /* 0 plain, 1 cipher */
    uint8_t raw_verification; /* 0 SID_MAC, 1 RN, 2 RN_MAC, 3 SID */
    nd_span_t data;
    uint16_t encoded_len;     /* choice + A-XDR header + payload + verification */
} nd698_security_wire_t;

/* Parse the security header. Returns 0 or -1 when the frame is malformed. */
int nd698_security_parse(nd_span_t apdu, uint16_t offset,
                         nd698_security_wire_t *wire);

/* Wire choice to domain value; 0xff maps to NONE / SID_MAC as legacy. */
uint8_t nd698_security_choice_from_wire(uint8_t wire_choice);
uint8_t nd698_security_verification_from_wire(uint8_t wire_choice);

/* Port wrappers. Results map once: allow/silent keep their status, deny
 * results become the legacy DAR code. */
nd698_result_t nd698_security_request_check(
    const nd_dl698_security_port_t *port, void *ctx,
    const nd698_security_wire_t *wire, uint8_t service, uint8_t sa_type,
    uint8_t client_index, uint8_t channel_is_ir);

nd698_result_t nd698_security_mode_check(
    const nd_dl698_security_port_t *port, void *ctx,
    const nd698_security_wire_t *wire, uint8_t cmd, uint32_t oad,
    uint8_t client_index, uint8_t channel_is_ir, uint8_t *scratch);

#endif
