#include "soc.h"

/* Minimal machine-mode PMP: one NAPOT region over the whole 32-bit address
 * space with read/write/execute for machine mode. U-mode has no entry, so a
 * later Profile M loader can replace this table without changing the core. */
#define PMP_RWX_NAPOT 0x1Fu

void nd_rnc406_mpu_setup(void)
{
    uint32_t address = 0xFFFFFFFFu;
    uint32_t config = PMP_RWX_NAPOT;

    __asm volatile("csrw pmpaddr0, %0" : : "r"(address));
    __asm volatile("csrw pmpcfg0, %0" : : "r"(config));
    __asm volatile("fence" ::: "memory");
}
