#ifndef ND_TARGET_STATEGRID_PARAM_ACCESS_H
#define ND_TARGET_STATEGRID_PARAM_ACCESS_H

#include <stdint.h>

#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

/* EEPROM parameter-block access shared by the target app engines. The
 * address is the legacy composite index: device, block and item id. */
static inline void *res_port(void *instance) {
    return stategrid_resource_port((stategrid_context_t *)instance);
}

static inline uint32_t param_addr(uint32_t id) {
    return ((uint32_t)(DEV_EEPROM << 24)) + ((uint32_t)mbase_block_parameter << 16) + id;
}

static inline int param_get(void *instance, uint32_t id, void *buf, uint16_t len) {
    return nd_get_index_port(res_port(instance), param_addr(id), buf, len);
}

static inline int param_set(void *instance, uint32_t id, const void *buf, uint16_t len) {
    return nd_set_index_port(res_port(instance), param_addr(id), (uint8_t *)buf, len);
}

#endif
