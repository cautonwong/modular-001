#include "soc.h"

/* ARMv8-M MPU: region 0 is the SRAM RW window, region 1 the flash RO window.
 * The product board owns the real partition table. */
void nd_mcxn947_mpu_setup(void)
{
    volatile uint32_t *mpu = (volatile uint32_t *)(uintptr_t)ND_MCXN947_MPU_BASE;

    mpu[0] = 0u;
    mpu[5] = 0x000000FFu;
    mpu[1] = 0u;
    mpu[2] = 0x20000000u | (1u << 4);
    mpu[3] = 0x2001FFFFu | (1u << 1);
    mpu[1] = 1u;
    mpu[2] = 0x00000000u | (1u << 4);
    mpu[3] = 0x0003FFFFu | (1u << 1);
    mpu[0] = ND_MCXN947_MPU_CTRL_ENABLE | ND_MCXN947_MPU_CTRL_PRIVDEFENA;
    __asm volatile("dsb 0xf" ::: "memory");
    __asm volatile("isb 0xf" ::: "memory");
}
