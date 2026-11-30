#ifndef ND_TARGET_STATEGRID_METER_APP_DL698_OBJECT_PORT_H
#define ND_TARGET_STATEGRID_METER_APP_DL698_OBJECT_PORT_H

#include "targets/stategrid_meter/app/stategrid_context.h"

/* Fill the product's 698 object port once, before the engine contexts are
 * created. The channel initializer hands the pointer to each context_698_t. */
void dl698_object_port_attach(stategrid_context_t *instance);

#endif /* ND_TARGET_STATEGRID_METER_APP_DL698_OBJECT_PORT_H */
