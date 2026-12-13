#ifndef ND_INFRA_RTOS_UCOS3_CPU_CORE_H
#define ND_INFRA_RTOS_UCOS3_CPU_CORE_H

/* Minimal uC/CPU surface for uC/OS-III 3.08.02 on Cortex-M33.
 *
 * The kernel only includes <cpu_core.h>; it expects uC/CPU to supply the
 * scalar types, the timestamp timer and the PRIMASK critical-section
 * primitives. This shim replaces the uC/CPU package without copying vendor
 * headers: it is the whole CPU abstraction the kernel compiles against.
 */

#include <stdint.h>

typedef uint8_t CPU_INT08U;
typedef uint16_t CPU_INT16U;
typedef uint32_t CPU_INT32U;
typedef uint64_t CPU_INT64U;

typedef int8_t CPU_INT08S;
typedef int16_t CPU_INT16S;
typedef int32_t CPU_INT32S;
typedef int64_t CPU_INT64S;

typedef char CPU_CHAR;
typedef uint8_t CPU_BOOLEAN;
typedef uint32_t CPU_ADDR;
typedef uint32_t CPU_DATA;
typedef uint32_t CPU_REG32;
typedef uint32_t CPU_SR;
typedef uint32_t CPU_TS;
typedef uint32_t CPU_TS_TMR;
typedef uint32_t CPU_STK;
typedef uint32_t CPU_STK_SIZE;

#define CPU_WORD_SIZE_08 1u
#define CPU_WORD_SIZE_16 2u
#define CPU_WORD_SIZE_32 4u
#define CPU_WORD_SIZE_64 8u

#define CPU_STK_GROWTH_LO_TO_HI 0u
#define CPU_STK_GROWTH_HI_TO_LO 1u

#define CPU_CFG_ADDR_SIZE      CPU_WORD_SIZE_32
#define CPU_CFG_DATA_SIZE      CPU_WORD_SIZE_32
#define CPU_CFG_STK_GROWTH     CPU_STK_GROWTH_HI_TO_LO
#define CPU_CFG_TS_32_EN       0u
#define CPU_CFG_TS_TMR_SIZE    CPU_WORD_SIZE_32
#define CPU_CFG_NVIC_PRIO_BITS 4u
#define CPU_CFG_KA_IPL_BOUNDARY 8u
#define CPU_CORE_VERSION       13103u

/* The kernel creates 32-bit type tags from four character literals. */
#define CPU_TYPE_CREATE(a, b, c, d) \
    ((CPU_INT32U)((((CPU_INT32U)(a)) << 24) | (((CPU_INT32U)(b)) << 16) \
                  | (((CPU_INT32U)(c)) << 8) | ((CPU_INT32U)(d))))

static inline CPU_SR CPU_SR_Save(void)
{
    CPU_SR sr;

    __asm__ volatile ("mrs %0, primask" : "=r" (sr));
    __asm__ volatile ("cpsid i" : : : "memory");
    return sr;
}

static inline void CPU_SR_Restore(CPU_SR sr)
{
    __asm__ volatile ("msr primask, %0" : : "r" (sr) : "memory");
}

#define CPU_SR_ALLOC()          CPU_SR cpu_sr = (CPU_SR)0
#define CPU_CRITICAL_ENTER()    do { cpu_sr = CPU_SR_Save(); } while (0)
#define CPU_CRITICAL_EXIT()     do { CPU_SR_Restore(cpu_sr); } while (0)
#define CPU_INT_DIS()           do { cpu_sr = CPU_SR_Save(); } while (0)
#define CPU_INT_EN()            do { CPU_SR_Restore(cpu_sr); } while (0)
#define CPU_SW_EXCEPTION(err)   do { err } while (0)

/* Cortex-M3/M33 DWT cycle counter; zero when the debug unit is off. */
static inline CPU_TS_TMR CPU_TS_TmrRd(void)
{
    return *(volatile CPU_TS_TMR *)0xE0001004u;
}

CPU_INT08U CPU_CntLeadZeros(CPU_INT32U value);

/* SysTick and SCB registers used by the vendor ARMv7-M port file. */
#define CPU_REG_SYST_CSR     (*(volatile CPU_REG32 *)0xE000E010u)
#define CPU_REG_SYST_RVR     (*(volatile CPU_REG32 *)0xE000E014u)
#define CPU_REG_SYST_CVR     (*(volatile CPU_REG32 *)0xE000E018u)
#define CPU_REG_SYST_CSR_ENABLE     0x00000001u
#define CPU_REG_SYST_CSR_TICKINT    0x00000002u
#define CPU_REG_SYST_CSR_CLKSOURCE  0x00000004u
#define CPU_REG_SCB_SHPRI3   (*(volatile CPU_REG32 *)0xE000ED20u)

#endif
