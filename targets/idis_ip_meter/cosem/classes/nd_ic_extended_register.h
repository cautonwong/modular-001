#ifndef ND_IC_EXTENDED_REGISTER_H
#define ND_IC_EXTENDED_REGISTER_H

#include "components/protocol/dlms/include/nd_cosem_port.h"
#include "domain/common/calendar.h"

#define ND_IDIS_MAX_DEMAND 20

typedef struct {
    uint32_t value;
    uint8_t status;
    nd_datetime_t capture_time;
} nd_idis_extended_state_t;

int nd_ic_extended_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                       uint8_t attribute_id, const nd_axdr_reader_t *selector,
                       nd_axdr_writer_t *out);

#endif
