#ifndef ND_IDIS_MBUS_H
#define ND_IDIS_MBUS_H

#include <stdint.h>

#include "domain/common/store.h"
#include "domain/mbus/mbus_client.h"
#include "targets/idis_ip_meter/cosem/classes/nd_ic_mbus_value.h"

#define ND_IDIS_MBUS_PORTS 2
#define ND_IDIS_MBUS_PORT_SPEED_DEFAULT 3 /* 2400 baud */

typedef struct {
    nd_mbus_state_t state;
    nd_idis_mbus_value_t values[ND_MBUS_CHANNELS]
                                [ND_IDIS_MBUS_VALUES_PER_CHANNEL];
    uint8_t port_speed[ND_IDIS_MBUS_PORTS];
    uint8_t device_id_len[ND_MBUS_CHANNELS][2];
    uint8_t device_id[ND_MBUS_CHANNELS][2][48];
} nd_idis_mbus_t;

/* Initializes clients and value objects; the link port stays unbound. */
void nd_idis_mbus_init(nd_idis_mbus_t *mbus);

/* Persists clients, port speeds and value objects (not the port pointer). */
int nd_idis_mbus_save(const nd_idis_mbus_t *mbus, nd_store_t *store,
                      uint32_t offset);
int nd_idis_mbus_load(nd_idis_mbus_t *mbus, nd_store_t *store,
                      uint32_t offset);

#endif
