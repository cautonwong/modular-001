#ifndef ND_INFRA_SOC_NXP_MCXN947_SOC_H
#define ND_INFRA_SOC_NXP_MCXN947_SOC_H

#include <stddef.h>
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
#define ND_MCXN947_SYSCON_CLKUNLOCK_UNLOCK  0u
#define ND_MCXN947_SYSCON_CLKUNLOCK_LOCK    1u

#define ND_MCXN947_LPTMR_CSR_TEN  (1u << 0)
#define ND_MCXN947_LPTMR_CSR_TFC  (1u << 2)
#define ND_MCXN947_LPTMR_PSR_PCS_32K (1u << 0)

#define ND_MCXN947_WWDT_MOD_WDEN (1u << 0)
#define ND_MCXN947_WWDT_FEED_KEY1 0xAAu
#define ND_MCXN947_WWDT_FEED_KEY2 0x55u

#define ND_MCXN947_SPC_SC_SRAM0 (1u << 0)
#define ND_MCXN947_SPC_SC_SRAM1 (1u << 1)
#define ND_MCXN947_SPC_ACTIVE_CORE_LVDE (1u << 24)
#define ND_MCXN947_SPC_ACTIVE_SYS_LVDE  (1u << 25)
#define ND_MCXN947_SPC_VD_STAT_CORE     (1u << 0)
#define ND_MCXN947_SPC_VD_STAT_SYS      (1u << 1)

#define ND_MCXN947_DMA_CH_BASE_OFFSET 0x1000u
#define ND_MCXN947_DMA_CH_CSR_OFFSET  0x00u
#define ND_MCXN947_DMA_CH_ES_OFFSET   0x04u
#define ND_MCXN947_DMA_CH_INT_OFFSET  0x08u
#define ND_MCXN947_DMA_TCD_SADDR_OFFSET 0x20u
#define ND_MCXN947_DMA_TCD_SOFF_OFFSET  0x24u
#define ND_MCXN947_DMA_TCD_ATTR_OFFSET  0x26u
#define ND_MCXN947_DMA_TCD_NBYTES_OFFSET 0x28u
#define ND_MCXN947_DMA_TCD_SLAST_OFFSET 0x2Cu
#define ND_MCXN947_DMA_TCD_DADDR_OFFSET 0x30u
#define ND_MCXN947_DMA_TCD_DOFF_OFFSET  0x34u
#define ND_MCXN947_DMA_TCD_CITER_OFFSET 0x36u
#define ND_MCXN947_DMA_TCD_DLAST_OFFSET 0x38u
#define ND_MCXN947_DMA_TCD_CSR_OFFSET   0x3Cu
#define ND_MCXN947_DMA_TCD_BITER_OFFSET 0x3Eu

#define ND_MCXN947_DMA_CH_CSR_ERQ    (1u << 0)
#define ND_MCXN947_DMA_CH_CSR_DONE   (1u << 30)
#define ND_MCXN947_DMA_CH_CSR_ACTIVE (1u << 31)
#define ND_MCXN947_DMA_CH_ES_ERR     (1u << 31)
#define ND_MCXN947_DMA_TCD_CSR_START (1u << 0)
#define ND_MCXN947_DMA_TCD_CSR_INTMAJOR (1u << 1)
#define ND_MCXN947_DMA_TCD_CSR_DREQ (1u << 3)

#define ND_MCXN947_MPU_CTRL_ENABLE     (1u << 0)
#define ND_MCXN947_MPU_CTRL_PRIVDEFENA (1u << 2)
#define ND_MCXN947_MPU_MAX_REGIONS     8u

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

int nd_mcxn947_dma_copy(volatile void *dst, const volatile void *src,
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
