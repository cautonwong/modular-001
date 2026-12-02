#ifndef ND_TARGET_STATEGRID_METER_APP_DL698_RECORD_PORT_H
#define ND_TARGET_STATEGRID_METER_APP_DL698_RECORD_PORT_H

#include "components/core/ports/platform.h"
#include "components/core/ports/record_storage.h"
#include "components/core/ports/resource_access.h"
#include "components/protocol/dl698/nd_dl698_record_port.h"

/* The product's record-selection binding. The composition root fills one per
 * link with the product handle and the ports the record package needs, and
 * binds the static const table with it into the link context. */
typedef struct nd_dl698_record_ctx {
    void *instance;
    const nd_record_storage_port_t *record_storage;
    const nd_resource_port_t *resource;
    const nd_platform_port_t *platform;
    uint8_t *apdu_cache;
    uint8_t channel;
    int16_t (*object_size)(void *instance, uint8_t *buf, uint32_t oad);
} nd_dl698_record_ctx_t;

const nd_dl698_record_port_t *dl698_record_port(void);

#endif /* ND_TARGET_STATEGRID_METER_APP_DL698_RECORD_PORT_H */
