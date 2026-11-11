#ifndef ND_IDIS_OBJECTS_H
#define ND_IDIS_OBJECTS_H

#include "targets/idis_ip_meter/cosem/classes/nd_ic_clock.h"
#include "targets/idis_ip_meter/cosem/classes/nd_ic_register.h"

/*
 * Single target-owned container for COSEM class state. The port passes the
 * class slice to each handler; this is not an object lookup table.
 */
typedef struct {
    nd_idis_clock_state_t clock;
    nd_idis_register_state_t reg;
} nd_idis_objects_t;

#endif
