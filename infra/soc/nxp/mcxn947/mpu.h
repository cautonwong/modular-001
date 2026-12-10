#ifndef ND_INFRA_SOC_NXP_MCXN947_MPU_H
#define ND_INFRA_SOC_NXP_MCXN947_MPU_H

#include <stdint.h>

/* ARMv8-M MPU region descriptor: one RBAR/RLAR pair. A product derives the
 * pair from its static reservation; this package only programs it. */
typedef struct {
    uint32_t rbar;
    uint32_t rlar;
} nd_mpu_region_t;

/* Program one module slot's code (read-only, executable) and data
 * (read-write, execute-never) regions as ARMv8-M region numbers slot * 2 and
 * slot * 2 + 1, then enable the MPU with the privileged default map. */
void nd_mpu_configure_slot(uint32_t slot, const nd_mpu_region_t *code,
                           const nd_mpu_region_t *data);

/* Per-slot isolation: disable every module region, so no slot is reachable
 * until it is explicitly selected. `regions` is the module region count. */
void nd_mpu_disable_slots(uint32_t regions);

/* Enable only one slot: regions 0 and 1 hold the selected code/data pair and
 * regions 2..regions-1 are disabled. The loader selects on slot entry and
 * calls nd_mpu_disable_slots on exit. */
void nd_mpu_select_slot(const nd_mpu_region_t *code,
                        const nd_mpu_region_t *data, uint32_t regions);

#endif /* ND_INFRA_SOC_NXP_MCXN947_MPU_H */
