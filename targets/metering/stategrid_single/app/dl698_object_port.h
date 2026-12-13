#ifndef ND_TARGET_STATEGRID_METER_APP_DL698_OBJECT_PORT_H
#define ND_TARGET_STATEGRID_METER_APP_DL698_OBJECT_PORT_H

#include "components/protocol/dl698/nd_dl698_object_port.h"

/* The product's 698 object port. The channel initializer binds the returned
 * table and the instance context into each context_698_t. */
const nd_dl698_object_port_t *dl698_object_port(void);

/* Resource-map entry backed by the generated schema dispatcher. Replaces the
 * retired the retired resource map registration. */
enum { ND_SG698_RESOURCE_GET = 0, ND_SG698_RESOURCE_SET = 1,
       ND_SG698_RESOURCE_ACTION = 2 };

int nd_sg698_resource(void *instance, uint32_t id, uint8_t *buf,
                      uint16_t buf_size, void *ctx, uint16_t mode);

#endif /* ND_TARGET_STATEGRID_METER_APP_DL698_OBJECT_PORT_H */
