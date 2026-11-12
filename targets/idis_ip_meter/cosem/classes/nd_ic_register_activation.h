#ifndef ND_IC_REGISTER_ACTIVATION_H
#define ND_IC_REGISTER_ACTIVATION_H

#include "components/protocol/dlms/include/nd_cosem_port.h"

#define ND_ACTIVE_MASK_MAX 8

typedef struct {
    uint8_t length;
    uint8_t mask[ND_ACTIVE_MASK_MAX];
} nd_register_activation_state_t;

typedef struct {
    nd_register_activation_state_t energy; /* 0-0:14.0.1.255 */
    nd_register_activation_state_t demand; /* 0-0:14.0.2.255 */
} nd_register_activation_t;

void nd_ic_register_activation_init(nd_register_activation_t *state);

int nd_ic_register_activation_get(void *ctx, uint8_t client_sap,
                                  const nd_obis_t *ln, uint8_t attribute_id,
                                  const nd_axdr_reader_t *selector,
                                  nd_axdr_writer_t *out);
int nd_ic_register_activation_set(void *ctx, uint8_t client_sap,
                                  const nd_obis_t *ln, uint8_t attribute_id,
                                  nd_axdr_reader_t *in);

#endif
