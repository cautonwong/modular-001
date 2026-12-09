#include "soc.h"

#include "rn8615_regs.h"

int nd_rn8615_core_id(void)
{
#if defined(ND_RN8615_CORE1)
    return 1;
#else
    return 0;
#endif
}

void nd_rn8615_clock_init(void)
{
    volatile uint32_t *psw = nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE,
                                             ND_RN8615_SYS_PSW1);
    volatile uint32_t *pmod0 = nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE,
                                               ND_RN8615_SYS_PMOD0_CKE);
    volatile uint32_t *mod0 = nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE,
                                              ND_RN8615_SYS_MOD0_CKE);

    *psw = ND_RN8615_SYS_PSW_UNLOCK;
    *pmod0 |= ND_RN8615_PMOD0_WDT | ND_RN8615_PMOD0_MAILBOX
              | ND_RN8615_PMOD0_SCU | ND_RN8615_PMOD0_GIC
              | ND_RN8615_PMOD0_GPIO;
    *mod0 |= ND_RN8615_MOD0_UART(0) | ND_RN8615_MOD0_UART(1)
             | ND_RN8615_MOD0_UART(2) | ND_RN8615_MOD0_M2M;
    *psw = 0u;
}

void nd_rn8615_system_init(void)
{
    nd_rn8615_irq_global_enable(0);
    nd_rn8615_clock_init();
#if !defined(ND_RN8615_CORE1)
    {
        volatile uint32_t *scu_key = nd_rn8615_reg32(ND_RN8615_SCU_BASE,
                                                     ND_RN8615_SCU_WKEY);
        volatile uint32_t *periph = nd_rn8615_reg32(
            ND_RN8615_SCU_BASE, ND_RN8615_SCU_PERIPH_SEC_CFG0);
        volatile uint32_t *gpioe = nd_rn8615_reg32(
            ND_RN8615_SCU_BASE, ND_RN8615_SCU_GPIOE_SEC_CFG);

        *scu_key = ND_RN8615_SCU_WKEY_VALUE;
        *periph |= ND_RN8615_SCU_UART0_SECURE;
        *periph &= ~ND_RN8615_SCU_UART1_SECURE;
        *gpioe |= (1u << 1) | (1u << 2);
        *gpioe &= ~((1u << 4) | (1u << 5));
        *scu_key = 0u;
    }
#endif
    nd_rn8615_irq_init();
    nd_rn8615_mpu_setup();
}

uint32_t nd_rn8615_reset_flags(void)
{
    return *nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE, ND_RN8615_SYS_RST_FLAG);
}
