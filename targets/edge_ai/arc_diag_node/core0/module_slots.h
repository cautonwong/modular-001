#ifndef ND_TARGET_EDGE_AI_MODULE_SLOTS_H
#define ND_TARGET_EDGE_AI_MODULE_SLOTS_H

#include <stdint.h>

#include "components/mod_abi/nd_mod_slot.h"
#include "infra/soc/nxp/mcxn947/mpu.h"

/* Profile M static reservation exported by the target. The descriptors are
 * flash-resident constants derived from product.toml [modules]; the MPU
 * region table is the RBAR/RLAR pair per slot (code RX, data RW+XN). */
const nd_mod_slot_t *nd_edge_ai_module_slots(void);
uint32_t nd_edge_ai_module_slot_count(void);
const nd_mpu_region_t *nd_edge_ai_module_mpu_regions(void);
uint32_t nd_edge_ai_module_mpu_region_count(void);

#endif /* ND_TARGET_EDGE_AI_MODULE_SLOTS_H */
