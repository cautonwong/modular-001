#ifndef ND_IC_REGISTER_H
#define ND_IC_REGISTER_H

#include "components/protocol/dlms/include/nd_cosem_port.h"
#include "domain/metering/energy_set.h"
#include "targets/idis_ip_meter/cosem/nd_idis_average.h"
#include "targets/idis_ip_meter/cosem/nd_measurement_port.h"

typedef struct {
    const nd_measurement_port_t *measurement;
    const nd_energy_set_t *energy;
    const nd_idis_average_state_t *average;
} nd_idis_register_state_t;

int nd_ic_register_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                       uint8_t attribute_id,
                       const nd_axdr_reader_t *selector,
                       nd_axdr_writer_t *out);

#endif
