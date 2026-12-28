#ifndef ND_INFRA_SOC_ST_STM32U5_SOC_H
#define ND_INFRA_SOC_ST_STM32U5_SOC_H

#include <stddef.h>
#include <stdint.h>

/* Minimal register-level STM32U5 (Cortex-M33) primitives. The package is
 * compile/smoke verified; board clocks and pin muxing stay in the product
 * board. Register addresses are the non-secure aliases from the STM32U575
 * CMSIS device header. */

#define ND_STM32U5_RCC_BASE   0x46020C00u
#define ND_STM32U5_PWR_BASE   0x46020800u
#define ND_STM32U5_LPTIM1_BASE 0x46004400u
#define ND_STM32U5_IWDG_BASE  0x40003000u
#define ND_STM32U5_GPDMA1_CH0_BASE 0x40020050u
#define ND_STM32U5_MPU_BASE   0xE000ED90u

#define ND_STM32U5_RCC_CR_MSISON   (1u << 0)
#define ND_STM32U5_RCC_CR_MSISRDY  (1u << 2)
#define ND_STM32U5_RCC_CR_PLL1ON   (1u << 24)
#define ND_STM32U5_RCC_CR_PLL1RDY  (1u << 25)
#define ND_STM32U5_RCC_CFGR1_SW_MSIS 0u
#define ND_STM32U5_RCC_CFGR1_SW_PLL1 3u
#define ND_STM32U5_RCC_AHB1ENR_GPDMA1EN (1u << 0)
#define ND_STM32U5_RCC_APB3ENR_LPTIM1EN (1u << 11)

#define ND_STM32U5_PWR_SVMCR_LVDE  (1u << 8)
#define ND_STM32U5_PWR_SVMSR_LVDOF (1u << 8)
#define ND_STM32U5_PWR_CR2_SRAM1PDS1 (1u << 0)
#define ND_STM32U5_PWR_CR2_SRAM2PDS1 (1u << 4)

#define ND_STM32U5_LPTIM_ISR_ARRM   (1u << 1)
#define ND_STM32U5_LPTIM_ICR_ARRMCF (1u << 1)
#define ND_STM32U5_LPTIM_CR_ENABLE  (1u << 0)
#define ND_STM32U5_LPTIM_CR_CNTSTRT (1u << 2)
#define ND_STM32U5_LPTIM_CFGR_CKSEL (1u << 0)
#define ND_STM32U5_LPTIM_CFGR_PRESC_1 (1u << 9)

#define ND_STM32U5_IWDG_KEY_START  0xCCCCu
#define ND_STM32U5_IWDG_KEY_UNLOCK 0x5555u
#define ND_STM32U5_IWDG_KEY_RELOAD 0xAAAAu

#define ND_STM32U5_MPU_CTRL_ENABLE    (1u << 0)
#define ND_STM32U5_MPU_CTRL_PRIVDEFENA (1u << 2)

/* ARMv8-M MPU register layout as 32-bit words from MPU_BASE. */
typedef struct {
    volatile uint32_t TYPE;
    volatile uint32_t CTRL;
    volatile uint32_t RNR;
    volatile uint32_t RBAR;
    volatile uint32_t RLAR;
    volatile uint32_t RBAR_A1;
    volatile uint32_t RLAR_A1;
    volatile uint32_t RBAR_A2;
    volatile uint32_t RLAR_A2;
    volatile uint32_t RBAR_A3;
    volatile uint32_t RLAR_A3;
    volatile uint32_t RESERVED0;
    volatile uint32_t MAIR0;
    volatile uint32_t MAIR1;
} nd_armv8m_mpu_regs_t;

_Static_assert(offsetof(nd_armv8m_mpu_regs_t, CTRL) == 0x04u,
               "MPU CTRL must be word offset 1");
_Static_assert(offsetof(nd_armv8m_mpu_regs_t, RNR) == 0x08u,
               "MPU RNR must be word offset 2");
_Static_assert(offsetof(nd_armv8m_mpu_regs_t, RBAR) == 0x0Cu,
               "MPU RBAR must be word offset 3");
_Static_assert(offsetof(nd_armv8m_mpu_regs_t, RLAR) == 0x10u,
               "MPU RLAR must be word offset 4");
_Static_assert(offsetof(nd_armv8m_mpu_regs_t, MAIR0) == 0x30u,
               "MPU MAIR0 must be word offset 12");

typedef enum {
    ND_STM32U5_CLOCK_RUN_HF = 0,   /* PLL1 on, full voltage scale */
    ND_STM32U5_CLOCK_RUN_LP,       /* MSIS, reduced voltage scale */
    ND_STM32U5_CLOCK_BATTERY       /* MSIS only, PLL1 gated */
} nd_stm32u5_clock_profile_t;

typedef enum {
    ND_STM32U5_POWER_SRAM1 = 0,
    ND_STM32U5_POWER_SRAM2,
    ND_STM32U5_POWER_GPDMA1
} nd_stm32u5_power_domain_t;

void nd_stm32u5_clock_init(void);
int nd_stm32u5_clock_set_profile(nd_stm32u5_clock_profile_t profile);
void nd_stm32u5_power_gate(nd_stm32u5_power_domain_t domain, int on);

void nd_stm32u5_mpu_setup(void);

#define ND_STM32U5_LPTIM_BITS 16u
void nd_stm32u5_lptim_start(void);
uint32_t nd_stm32u5_lptim_raw(void);
int nd_stm32u5_lptim_is_lse(void);

void nd_stm32u5_wdt_start(uint32_t reload);
void nd_stm32u5_wdt_kick(void);

void nd_stm32u5_lvd_enable(unsigned level);
int nd_stm32u5_lvd_triggered(void);

void nd_stm32u5_dma_copy(volatile void *dst, const volatile void *src,
                         uint32_t bytes);

/* Clock tree, power domains, MPU and the 32.768 kHz timebase in one entry
 * used by the smoke image. */
void nd_stm32u5_system_init(void);


/* Linker-provided symbols and the C entry point used by startup.c. */
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;
extern uint32_t _estack;

int main(void);

#endif
