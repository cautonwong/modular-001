#ifndef ND_TARGET_STATEGRID_METER_APP_DL698_OBJECT_PORT_H
#define ND_TARGET_STATEGRID_METER_APP_DL698_OBJECT_PORT_H

#include "application/adapters/dl698/nd_dl698_object_port.h"

/* The product's 698 object port. The channel initializer binds the returned
 * table and the instance context into each context_698_t. */
const nd_dl698_object_port_t *dl698_object_port(void);

#endif /* ND_TARGET_STATEGRID_METER_APP_DL698_OBJECT_PORT_H */
