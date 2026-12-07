#include "mpu.h"

#include <stddef.h>

#include "soc.h"

/* ARMv8-M MPU word offsets from MPU_TYPE: CTRL, RNR, RBAR, RLAR, MAIR0.
 * PRIVDEFENA keeps the privileged resident image on the default memory map;
 * unprivileged module code sees only the explicit module-slot regions. */
#define ND_MPU_WORD_CTRL 1u
#define ND_MPU_WORD_RNR 2u
#define ND_MPU_WORD_RBAR 3u
#define ND_MPU_WORD_RLAR 4u
#define ND_MPU_WORD_MAIR0 5u

#define ND_MPU_MAIR_NORMAL_WBWA 0xFFu

static volatile uint32_t *mpu_regs(void)
{
    return (volatile uint32_t *)(uintptr_t)ND_MCXN947_MPU_BASE;
}

void nd_mcxn947_mpu_setup(void)
{
    volatile uint32_t *mpu = mpu_regs();

    mpu[ND_MPU_WORD_MAIR0] = ND_MPU_MAIR_NORMAL_WBWA;
    mpu[ND_MPU_WORD_CTRL] = 0u;
    mpu[ND_MPU_WORD_CTRL] = ND_MCXN947_MPU_CTRL_ENABLE
                            | ND_MCXN947_MPU_CTRL_PRIVDEFENA;
    __asm volatile("dsb 0xf" ::: "memory");
    __asm volatile("isb 0xf" ::: "memory");
}

void nd_mpu_configure_slot(uint32_t slot, const nd_mpu_region_t *code,
                           const nd_mpu_region_t *data)
{
    volatile uint32_t *mpu = mpu_regs();
    uint32_t region;

    if (code == NULL || data == NULL || slot > (UINT32_MAX / 2u)) {
        return;
    }
    region = slot * 2u;
    mpu[ND_MPU_WORD_CTRL] = 0u;
    mpu[ND_MPU_WORD_RNR] = region;
    mpu[ND_MPU_WORD_RBAR] = code->rbar;
    mpu[ND_MPU_WORD_RLAR] = code->rlar;
    mpu[ND_MPU_WORD_RNR] = region + 1u;
    mpu[ND_MPU_WORD_RBAR] = data->rbar;
    mpu[ND_MPU_WORD_RLAR] = data->rlar;
    mpu[ND_MPU_WORD_CTRL] = ND_MCXN947_MPU_CTRL_ENABLE
                            | ND_MCXN947_MPU_CTRL_PRIVDEFENA;
    __asm volatile("dsb 0xf" ::: "memory");
    __asm volatile("isb 0xf" ::: "memory");
}
