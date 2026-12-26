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
#define ND_MPU_WORD_MAIR0 12u

_Static_assert(offsetof(nd_armv8m_mpu_regs_t, CTRL) ==
                   ND_MPU_WORD_CTRL * sizeof(uint32_t),
               "MPU CTRL word offset drifted");
_Static_assert(offsetof(nd_armv8m_mpu_regs_t, RNR) ==
                   ND_MPU_WORD_RNR * sizeof(uint32_t),
               "MPU RNR word offset drifted");
_Static_assert(offsetof(nd_armv8m_mpu_regs_t, RBAR) ==
                   ND_MPU_WORD_RBAR * sizeof(uint32_t),
               "MPU RBAR word offset drifted");
_Static_assert(offsetof(nd_armv8m_mpu_regs_t, RLAR) ==
                   ND_MPU_WORD_RLAR * sizeof(uint32_t),
               "MPU RLAR word offset drifted");
_Static_assert(offsetof(nd_armv8m_mpu_regs_t, MAIR0) ==
                   ND_MPU_WORD_MAIR0 * sizeof(uint32_t),
               "MPU MAIR0 word offset drifted");

#define ND_MPU_MAIR_NORMAL_WBWA 0xFFu
#define ND_MPU_RLAR_DISABLED 0u

/* ARMv8-M SCB: only SHCSR is used here (MEMFAULTENA, bit 16). */
#ifndef ND_SCB_SHCSR
#define ND_SCB_SHCSR (*(volatile uint32_t *)(uintptr_t)0xE000ED24u)
#endif
#define ND_SHCSR_MEMFAULTENA ((uint32_t)1u << 16)

static volatile uint32_t *mpu_regs(void)
{
    return (volatile uint32_t *)(uintptr_t)ND_MCXN947_MPU_BASE;
}

static void mpu_enable(void)
{
    volatile uint32_t *mpu = mpu_regs();

    mpu[ND_MPU_WORD_CTRL] = ND_MCXN947_MPU_CTRL_ENABLE
                            | ND_MCXN947_MPU_CTRL_PRIVDEFENA;
    __asm volatile("dsb 0xf" ::: "memory");
    __asm volatile("isb 0xf" ::: "memory");
}

static void mpu_clear_region(uint32_t region)
{
    volatile uint32_t *mpu = mpu_regs();

    mpu[ND_MPU_WORD_RNR] = region;
    mpu[ND_MPU_WORD_RBAR] = 0u;
    mpu[ND_MPU_WORD_RLAR] = ND_MPU_RLAR_DISABLED;
}

void nd_mcxn947_mpu_setup(void)
{
    volatile uint32_t *mpu = mpu_regs();

    mpu[ND_MPU_WORD_CTRL] = 0u;
    mpu[ND_MPU_WORD_MAIR0] = ND_MPU_MAIR_NORMAL_WBWA;
    ND_SCB_SHCSR |= ND_SHCSR_MEMFAULTENA;
    mpu_enable();
}

void nd_mpu_disable_slots(uint32_t regions)
{
    uint32_t count = regions;

    if (count > ND_MCXN947_MPU_MAX_REGIONS) {
        count = ND_MCXN947_MPU_MAX_REGIONS;
    }
    for (uint32_t region = 0u; region < count; region++) {
        mpu_clear_region(region);
    }
    __asm volatile("dsb 0xf" ::: "memory");
    __asm volatile("isb 0xf" ::: "memory");
}

void nd_mpu_select_slot(const nd_mpu_region_t *code,
                        const nd_mpu_region_t *data, uint32_t regions)
{
    volatile uint32_t *mpu = mpu_regs();
    uint32_t count = regions;

    if (code == NULL || data == NULL) {
        return;
    }
    if (count < 2u) {
        count = 2u;
    }
    if (count > ND_MCXN947_MPU_MAX_REGIONS) {
        count = ND_MCXN947_MPU_MAX_REGIONS;
    }
    mpu[ND_MPU_WORD_CTRL] = 0u;
    for (uint32_t region = 2u; region < count; region++) {
        mpu_clear_region(region);
    }
    mpu[ND_MPU_WORD_RNR] = 0u;
    mpu[ND_MPU_WORD_RBAR] = code->rbar;
    mpu[ND_MPU_WORD_RLAR] = code->rlar;
    mpu[ND_MPU_WORD_RNR] = 1u;
    mpu[ND_MPU_WORD_RBAR] = data->rbar;
    mpu[ND_MPU_WORD_RLAR] = data->rlar;
    mpu_enable();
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
    if (region + 1u >= ND_MCXN947_MPU_MAX_REGIONS) {
        return;
    }
    mpu[ND_MPU_WORD_CTRL] = 0u;
    mpu[ND_MPU_WORD_RNR] = region;
    mpu[ND_MPU_WORD_RBAR] = code->rbar;
    mpu[ND_MPU_WORD_RLAR] = code->rlar;
    mpu[ND_MPU_WORD_RNR] = region + 1u;
    mpu[ND_MPU_WORD_RBAR] = data->rbar;
    mpu[ND_MPU_WORD_RLAR] = data->rlar;
    mpu_enable();
}
