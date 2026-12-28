#include "soc.h"

/* ARMv8-M MPU: region 0 is the SRAM RW window, region 1 the flash RO window.
 * The product board owns the real partition table; this is the minimal
 * background map the smoke image validates. */
void nd_stm32u5_mpu_setup(void)
{
    volatile nd_armv8m_mpu_regs_t *mpu =
        (volatile nd_armv8m_mpu_regs_t *)(uintptr_t)ND_STM32U5_MPU_BASE;

    mpu->CTRL = 0u;                                /* CTRL: disable */
    mpu->MAIR0 = 0x000000FFu;                      /* MAIR0: attr0 normal WB */
    mpu->RNR = 0u;                                 /* RNR: region 0 */
    mpu->RBAR = 0x20000000u | (1u << 4);           /* RBAR: SRAM base */
    mpu->RLAR = 0x2001FFFFu | (1u << 1);           /* RLAR: 128 KiB, enable */
    mpu->RNR = 1u;                                 /* RNR: region 1 */
    mpu->RBAR = 0x08000000u | (1u << 4);           /* RBAR: flash base */
    mpu->RLAR = 0x0803FFFFu | (1u << 1);           /* RLAR: 256 KiB, enable */
    mpu->CTRL = ND_STM32U5_MPU_CTRL_ENABLE | ND_STM32U5_MPU_CTRL_PRIVDEFENA;
    __asm volatile("dsb 0xf" ::: "memory");
    __asm volatile("isb 0xf" ::: "memory");
}
