#include "soc.h"

/* ARMv8-M MPU: region 0 is the SRAM RW window, region 1 the flash RO window.
 * The product board owns the real partition table; this is the minimal
 * background map the smoke image validates. */
void nd_stm32u5_mpu_setup(void)
{
    volatile uint32_t *mpu = (volatile uint32_t *)(uintptr_t)ND_STM32U5_MPU_BASE;

    mpu[0] = 0u;                                   /* CTRL: disable */
    mpu[5] = 0x000000FFu;                          /* MAIR0: attr0 normal WB */
    mpu[1] = 0u;                                   /* RNR: region 0 */
    mpu[2] = 0x20000000u | (1u << 4);              /* RBAR: SRAM base */
    mpu[3] = 0x2001FFFFu | (1u << 1);              /* RLAR: 128 KiB, enable */
    mpu[1] = 1u;                                   /* RNR: region 1 */
    mpu[2] = 0x08000000u | (1u << 4);              /* RBAR: flash base */
    mpu[3] = 0x0803FFFFu | (1u << 1);              /* RLAR: 256 KiB, enable */
    mpu[0] = ND_STM32U5_MPU_CTRL_ENABLE | ND_STM32U5_MPU_CTRL_PRIVDEFENA;
    __asm volatile("dsb 0xf" ::: "memory");
    __asm volatile("isb 0xf" ::: "memory");
}
