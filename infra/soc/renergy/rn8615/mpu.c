#include "soc.h"

/* PMP TOR map: four regions, each written as an OFF lower-bound entry
 * followed by a TOR entry carrying the permissions. Only flash is
 * executable; RAM, peripherals and devices are RW.
 *
 *   region 0  flash            RX
 *   region 1  private SRAM     RW
 *   region 2  peripheral bus   RW
 *   region 3  high/device      RW
 *
 * The entries stay unlocked (L=0), so this is the hardened map for the
 * locked/U-mode case rather than a boot-time restriction. No RX region
 * contains a peripheral base, and Core0 has no window over Core1 flash or
 * SRAM. The AMP shared bank (0x9000F000) matches no entry; M-mode accesses
 * that match no entry are allowed, so both cores still reach it. */
void nd_rn8615_mpu_setup(void)
{
#if defined(ND_RN8615_CORE1)
    const uint32_t flash_start = ND_RN8615_CORE1_FLASH_BASE;
    const uint32_t flash_end = ND_RN8615_CORE1_FLASH_BASE
                               + ND_RN8615_CORE1_FLASH_BYTES;
    const uint32_t ram_start = ND_RN8615_CORE1_RAM_BASE;
    const uint32_t ram_end = ND_RN8615_CORE1_RAM_BASE
                             + ND_RN8615_CORE1_RAM_BYTES;
    const uint32_t periph_start = ND_RN8615_PERIPH_CORE1_BASE;
    const uint32_t periph_end = ND_RN8615_PERIPH_CORE1_END;
    const uint32_t high_start = ND_RN8615_DEVICE_BASE;
    const uint32_t high_end = ND_RN8615_DEVICE_END;
#else
    const uint32_t flash_start = ND_RN8615_CORE0_FLASH_BASE;
    const uint32_t flash_end = ND_RN8615_CORE0_FLASH_BASE
                               + ND_RN8615_CORE0_FLASH_BYTES;
    const uint32_t ram_start = ND_RN8615_CORE0_RAM_BASE;
    const uint32_t ram_end = ND_RN8615_CORE0_RAM_BASE
                             + ND_RN8615_CORE0_RAM_BYTES;
    const uint32_t periph_start = ND_RN8615_PERIPH_CORE0_BASE;
    const uint32_t periph_end = ND_RN8615_PERIPH_CORE0_END;
    const uint32_t high_start = ND_RN8615_HIGH_CORE0_BASE;
    const uint32_t high_end = ND_RN8615_HIGH_CORE0_END;
#endif
    /* PMP TOR byte: R=1, W=2, X=4, A=TOR=8; 0x00 leaves the lower bound
     * off so the following entry closes the region. */
    const uint32_t pmpcfg0 = 0x00u | (0x0Du << 8) | (0x00u << 16)
                             | (0x0Bu << 24);
    const uint32_t pmpcfg1 = 0x00u | (0x0Bu << 8) | (0x00u << 16)
                             | (0x0Bu << 24);

    __asm volatile("csrw pmpaddr0, %0" : : "r"(flash_start >> 2));
    __asm volatile("csrw pmpaddr1, %0" : : "r"(flash_end >> 2));
    __asm volatile("csrw pmpaddr2, %0" : : "r"(ram_start >> 2));
    __asm volatile("csrw pmpaddr3, %0" : : "r"(ram_end >> 2));
    __asm volatile("csrw pmpaddr4, %0" : : "r"(periph_start >> 2));
    __asm volatile("csrw pmpaddr5, %0" : : "r"(periph_end >> 2));
    __asm volatile("csrw pmpaddr6, %0" : : "r"(high_start >> 2));
    __asm volatile("csrw pmpaddr7, %0" : : "r"(high_end >> 2));
    __asm volatile("csrw pmpcfg0, %0" : : "r"(pmpcfg0));
    __asm volatile("csrw pmpcfg1, %0" : : "r"(pmpcfg1));
    __asm volatile("fence" ::: "memory");
}
