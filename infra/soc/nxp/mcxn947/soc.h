#ifndef ND_INFRA_SOC_NXP_MCXN947_SOC_H
#define ND_INFRA_SOC_NXP_MCXN947_SOC_H

#include <stdint.h>

/* Minimal register-level NXP MCXN947 (Cortex-M33) primitives. Addresses are
 * the non-secure aliases from the MCXN947 CMSIS device header. The package is
 * compile/smoke verified; board clocks and pin muxing stay in the product
 * board. */

#define ND_MCXN947_SYSCON0_BASE 0x40000000u
#define ND_MCXN947_SPC0_BASE    0x40045000u
#define ND_MCXN947_LPTMR0_BASE  0x4004A000u
#define ND_MCXN947_WWDT0_BASE   0x40016000u
#define ND_MCXN947_DMA0_BASE    0x40080000u
#define ND_MCXN947_MPU_BASE     0xE000ED90u

#define ND_MCXN947_SYSCON_AHBCLKDIV_OFFSET  0x380u
#define ND_MCXN947_SYSCON_SLOWCLKDIV_OFFSET 0x378u
#define ND_MCXN947_SYSCON_CLKUNLOCK_OFFSET  0x3FCu
#define ND_MCXN947_SYSCON_CLKUNLOCK_KEY     0xC5ACCE55u

#define ND_MCXN947_LPTMR_CSR_TEN  (1u << 0)
#define ND_MCXN947_LPTMR_CSR_TFC  (1u << 2)
#define ND_MCXN947_LPTMR_PSR_PCS_32K (1u << 0)

#define ND_MCXN947_WWDT_MOD_WDEN (1u << 0)
#define ND_MCXN947_WWDT_FEED_KEY 0xAAu

#define ND_MCXN947_SPC_SC_SRAM0 (1u << 0)
#define ND_MCXN947_SPC_SC_SRAM1 (1u << 1)
#define ND_MCXN947_SPC_ACTIVE_CORE_LVDE (1u << 24)
#define ND_MCXN947_SPC_ACTIVE_SYS_LVDE  (1u << 25)
#define ND_MCXN947_SPC_VD_STAT_CORE     (1u << 0)
#define ND_MCXN947_SPC_VD_STAT_SYS      (1u << 1)

#define ND_MCXN947_DMA_CR_EDBG     (1u << 1)
#define ND_MCXN947_DMA_CR_CX       (1u << 16)
#define ND_MCXN947_DMA_CR_ECX      (1u << 17)
#define ND_MCXN947_DMA_TCD_CSR_START (1u << 0)
#define ND_MCXN947_DMA_TCD_CSR_INTMAJOR (1u << 1)
#define ND_MCXN947_DMA_TCD_CSR_DREQ (1u << 3)

#define ND_MCXN947_MPU_CTRL_ENABLE     (1u << 0)
#define ND_MCXN947_MPU_CTRL_PRIVDEFENA (1u << 2)
#define ND_MCXN947_MPU_MAX_REGIONS     8u

typedef enum {
    ND_MCXN947_CLOCK_RUN_HF = 0,   /* core /1, slow clock /4 */
    ND_MCXN947_CLOCK_RUN_LP,       /* core /2, slow clock /8 */
    ND_MCXN947_CLOCK_BATTERY       /* core /4, slow clock /16 */
} nd_mcxn947_clock_profile_t;

typedef enum {
    ND_MCXN947_POWER_SRAM0 = 0,
    ND_MCXN947_POWER_SRAM1
} nd_mcxn947_power_domain_t;

void nd_mcxn947_clock_init(void);
int nd_mcxn947_clock_set_profile(nd_mcxn947_clock_profile_t profile);
void nd_mcxn947_power_gate(nd_mcxn947_power_domain_t domain, int on);

void nd_mcxn947_mpu_setup(void);

#define ND_MCXN947_LPTIM_BITS 16u
void nd_mcxn947_lptim_start(void);
uint32_t nd_mcxn947_lptim_raw(void);
int nd_mcxn947_lptim_is_lse(void);

void nd_mcxn947_wdt_start(uint32_t timeout);
void nd_mcxn947_wdt_kick(void);

void nd_mcxn947_lvd_enable(unsigned level);
int nd_mcxn947_lvd_triggered(void);

void nd_mcxn947_dma_copy(volatile void *dst, const volatile void *src,
                         uint32_t bytes);

void nd_mcxn947_system_init(void);


/* Linker-provided symbols and the C entry point used by startup.c. */
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;
extern uint32_t _estack;

int main(void);

#endif
