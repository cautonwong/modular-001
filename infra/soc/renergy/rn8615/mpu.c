#include "soc.h"

/* Four TOR regions: flash RX, SRAM RW, peripheral window RW, core-local
 * devices RW. The entries are not locked, so a mistake in this draft cannot
 * brick bring-up; locking is a product decision once the map is measured. */
void nd_rn8615_mpu_setup(void)
{
#if defined(ND_RN8615_CORE1)
    const uint32_t flash_end = ND_RN8615_CORE1_FLASH_BASE
                               + ND_RN8615_CORE1_FLASH_BYTES;
    const uint32_t ram_end = ND_RN8615_CORE1_RAM_BASE
                             + ND_RN8615_CORE1_RAM_BYTES;
#else
    const uint32_t flash_end = ND_RN8615_CORE0_FLASH_BASE
                               + ND_RN8615_CORE0_FLASH_BYTES;
    const uint32_t ram_end = ND_RN8615_CORE0_RAM_BASE
                             + ND_RN8615_CORE0_RAM_BYTES;
#endif
    /* PMP TOR configuration byte: R=1, W=2, X=4, A=TOR(8). */
    const uint32_t cfg = 0x0Du | (0x0Bu << 8) | (0x0Bu << 16)
                         | (0x0Bu << 24);

    __asm volatile("csrw pmpaddr0, %0" : : "r"(flash_end >> 2));
    __asm volatile("csrw pmpaddr1, %0" : : "r"(ram_end >> 2));
    __asm volatile("csrw pmpaddr2, %0" : : "r"(0x30000000u));
    __asm volatile("csrw pmpaddr3, %0" : : "r"(0x3FFFFFFFu));
    __asm volatile("csrw pmpaddr4, zero");
    __asm volatile("csrw pmpaddr5, zero");
    __asm volatile("csrw pmpaddr6, zero");
    __asm volatile("csrw pmpaddr7, zero");
    __asm volatile("csrw pmpcfg1, zero");
    __asm volatile("csrw pmpcfg0, %0" : : "r"(cfg));
    __asm volatile("fence" ::: "memory");
}
