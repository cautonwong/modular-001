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

#endif /* ND_INFRA_SOC_NXP_MCXN947_MPU_H */
