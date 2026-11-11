#ifndef ND_IC_CLOCK_H
#define ND_IC_CLOCK_H

#include "components/protocol/dlms/include/nd_cosem_port.h"
#include "targets/idis_ip_meter/cosem/nd_clock_port.h"

typedef struct {
    const nd_clock_port_t *port;
} nd_idis_clock_state_t;

int nd_ic_clock_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                    uint8_t attribute_id,
                    const nd_axdr_reader_t *selector,
                    nd_axdr_writer_t *out);

#endif
