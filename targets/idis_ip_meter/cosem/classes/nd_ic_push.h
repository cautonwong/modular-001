#ifndef ND_IC_PUSH_H
#define ND_IC_PUSH_H

#include <stdint.h>

#include "components/protocol/dlms/include/nd_cosem_port.h"

typedef struct {
    uint32_t pushes; /* push requests handed to the transport layer */
    uint8_t destination;
    uint8_t has_destination;
} nd_push_state_t;

void nd_ic_push_init(nd_push_state_t *state);

int nd_ic_push_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                   uint8_t attribute_id, const nd_axdr_reader_t *selector,
                   nd_axdr_writer_t *out);
int nd_ic_push_action(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                      uint8_t method_id, nd_axdr_reader_t *in,
                      nd_axdr_writer_t *out);

#endif
