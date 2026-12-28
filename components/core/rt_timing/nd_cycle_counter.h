#ifndef ND_CORE_RT_TIMING_ND_CYCLE_COUNTER_H
#define ND_CORE_RT_TIMING_ND_CYCLE_COUNTER_H

#include <stdint.h>

/*
 * Thin cycle-counter access, selected at compile time by ISA. This is not a
 * HAL abstraction: ARM Cortex-M33/M7 reads DWT->CYCCNT directly and RISC-V
 * reads mcycle. Host and Cortex-M0 builds explicitly report hw support 0 and
 * never fabricate silicon measurements.
 */
#define ND_CYCLE_COUNTER_DEMCR_ADDR 0xE000EDFCu
#define ND_CYCLE_COUNTER_DWT_CTRL_ADDR 0xE0001000u
#define ND_CYCLE_COUNTER_CYCCNT_ADDR 0xE0001004u

#if defined(__ARM_ARCH_8M_MAIN__) || defined(__ARM_ARCH_7M__)
#define ND_CYCLE_COUNTER_HW_SUPPORTED 1
static inline void nd_cycle_counter_init(void)
{
    volatile uint32_t *demcr =
        (volatile uint32_t *)(uintptr_t)ND_CYCLE_COUNTER_DEMCR_ADDR;
    volatile uint32_t *dwt_ctrl =
        (volatile uint32_t *)(uintptr_t)ND_CYCLE_COUNTER_DWT_CTRL_ADDR;
    volatile uint32_t *cyccnt =
        (volatile uint32_t *)(uintptr_t)ND_CYCLE_COUNTER_CYCCNT_ADDR;
    *demcr |= 0x01000000u; /* DEMCR.TRCENA */
    *dwt_ctrl |= 1u;       /* DWT_CTRL.CYCCNTENA */
    (void)*cyccnt;
}

static inline uint32_t nd_cycle_counter_read(void)
{
    return *(volatile uint32_t *)(uintptr_t)ND_CYCLE_COUNTER_CYCCNT_ADDR;
}
#elif defined(__riscv)
#define ND_CYCLE_COUNTER_HW_SUPPORTED 1
static inline void nd_cycle_counter_init(void) {}
static inline uint32_t nd_cycle_counter_read(void)
{
    uint32_t value;
    __asm__ volatile ("csrr %0, mcycle" : "=r"(value));
    return value;
}
#else
#define ND_CYCLE_COUNTER_HW_SUPPORTED 0
static inline void nd_cycle_counter_init(void) {}
static inline uint32_t nd_cycle_counter_read(void)
{
    return 0u;
}
/* Host/M0 tests may supply a virtual cycle value through this explicit helper. */
static inline uint32_t nd_cycle_counter_virtual(uint32_t injected_cycles)
{
    return injected_cycles;
}
#endif

#endif
