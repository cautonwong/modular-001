#ifndef ND_INFRA_SOC_RENERGY_RN8615_REGS_H
#define ND_INFRA_SOC_RENERGY_RN8615_REGS_H

#include <stdint.h>

/* Register offsets and core-local base addresses for the Renergy
 * RN831x/RN861x dual-core MCU. Offsets come from the vendor headers
 * rn831x_rn861x_mcu_{system_core0,uart0_5,gpio,wdt,m2m,lvdcmp,scu,mailbox}.h
 * and manual chapters 4, 5, 8, 14, 16 and 27. The package selects the
 * core-local alias at compile time; both cores see the same GPIO and
 * MAILBOX windows. */

#if defined(ND_RN8615_CORE1)
#define ND_RN8615_SYSTEM_BASE 0xA0080000u
#define ND_RN8615_UART_BASE   0xA0000000u
#define ND_RN8615_WDT_BASE    0xA0100000u
#define ND_RN8615_M2M_BASE    0xA0078000u
#define ND_RN8615_LVD_BASE    0xA00BC000u
#define ND_RN8615_SCU_BASE    0xB0018000u
#else
#define ND_RN8615_SYSTEM_BASE 0x20080000u
#define ND_RN8615_UART_BASE   0x20000000u
#define ND_RN8615_WDT_BASE    0x20100000u
#define ND_RN8615_M2M_BASE    0x20078000u
#define ND_RN8615_LVD_BASE    0x200BC000u
#define ND_RN8615_SCU_BASE    0x30018000u
#endif

/* GPIO is fixed at the non-secure Core1-bus address for both cores. MAILBOX
 * has a per-core address in the vendor register table (manual 8.7). */
#define ND_RN8615_GPIO_BASE    0xB0080000u
#if defined(ND_RN8615_CORE1)
#define ND_RN8615_MAILBOX_BASE 0xB000C000u
#else
#define ND_RN8615_MAILBOX_BASE 0x3000C000u
#endif
#define ND_RN8615_ECLIC_BASE   0xE0020000u
#define ND_RN8615_SYSTIMER_BASE 0xE0030000u

/* SYSTEM registers (same offsets in SYSTEM_CORE0 and SYSTEM_CORE1). */
#define ND_RN8615_SYS_PSW1          0x000u
#define ND_RN8615_SYS_CORE_DIV      0x128u
#define ND_RN8615_SYS_PMOD0_CKE     0x12Cu
#define ND_RN8615_SYS_CORE1_CKE     0x130u
#define ND_RN8615_SYS_MOD0_CKE      0x13Cu
#define ND_RN8615_SYS_SYSFREQ_STA   0x170u
#define ND_RN8615_SYS_RST_CTRL      0x300u
#define ND_RN8615_SYS_RST_STOP_CTRL 0x304u
#define ND_RN8615_SYS_RST_FLAG      0x314u

#define ND_RN8615_SYS_PSW_UNLOCK 0x82u
#define ND_RN8615_SYS_CORE1_CKE_OPEN 0x0000u

/* PMOD0_CKE / MOD0_CKE clock gates (manual 4.6.2.8). */
#define ND_RN8615_PMOD0_WDT     (1u << 0)
#define ND_RN8615_PMOD0_MAILBOX (1u << 1)
#define ND_RN8615_PMOD0_AOS     (1u << 2)
#define ND_RN8615_PMOD0_SCU     (1u << 3)
#define ND_RN8615_PMOD0_GIC     (1u << 4)
#define ND_RN8615_PMOD0_GPIO    (1u << 11)
#define ND_RN8615_MOD0_UART(id) (1u << (id))
#define ND_RN8615_MOD0_M2M      (1u << 24)

/* UART0_5/6_7 register offsets. */
#define ND_RN8615_UART_CTRL   0x00u
#define ND_RN8615_UART_BAUD   0x04u
#define ND_RN8615_UART_STA    0x08u
#define ND_RN8615_UART_TXDATA 0x0Cu
#define ND_RN8615_UART_RXDATA 0x10u
#define ND_RN8615_UART_FDIV   0x14u
#define ND_RN8615_UART_RX_TO  0x3Cu

#define ND_RN8615_UART_CTRL_EN    (1u << 0)
#define ND_RN8615_UART_CTRL_RXIE  (1u << 2)
#define ND_RN8615_UART_CTRL_DLEN8 (3u << 5)
#define ND_RN8615_UART_STA_RX     (1u << 0)
#define ND_RN8615_UART_STA_TB     (1u << 7)

/* GPIO register offsets; one 0x400 stride per port, GPIOA..GPIOH and GPIOL. */
#define ND_RN8615_GPIO_MODE   0x00u
#define ND_RN8615_GPIO_IDATA  0x1Cu
#define ND_RN8615_GPIO_ODATA  0x20u
#define ND_RN8615_GPIO_AFSEL0 0x24u
#define ND_RN8615_GPIO_AFSEL1 0x28u
#define ND_RN8615_GPIO_SET    0x2Cu
#define ND_RN8615_GPIO_CLR    0x30u

/* WDT: unlock with PASS=0x70 then 0x7E; reload with EN=0xBB. */
#define ND_RN8615_WDT_EN   0x00u
#define ND_RN8615_WDT_CTL  0x04u
#define ND_RN8615_WDT_PASS 0x08u
#define ND_RN8615_WDT_EN_RELOAD 0xBBu
#define ND_RN8615_WDT_PASS_KEY1 0x70u
#define ND_RN8615_WDT_PASS_KEY2 0x7Eu

/* M2M DMA: offsets are SRAM offsets in the low 18 bits (manual 14.6.4). */
#define ND_RN8615_M2M_MODE  0x00u
#define ND_RN8615_M2M_CTRL  0x04u
#define ND_RN8615_M2M_SADDR 0x0Cu
#define ND_RN8615_M2M_DADDR 0x10u
#define ND_RN8615_M2M_ILEN  0x14u
#define ND_RN8615_M2M_IF    0x1Cu
#define ND_RN8615_M2M_MODE_4B 0xFFu
#define ND_RN8615_M2M_CTRL_EN (1u << 0)
#define ND_RN8615_M2M_IF_DONE (1u << 0)

/* LVD/CMP: threshold 15 compares LVDIN; LVDPWD=0 powers the block up. */
#define ND_RN8615_LVD_LVDCTRL 0x00u
#define ND_RN8615_LVD_IF      0x0Cu
#define ND_RN8615_LVD_LVDPWD  0x10u
#define ND_RN8615_LVD_IF_LVDIF (1u << 2)
#define ND_RN8615_LVD_LVDS_LVDIN (15u << 0)

/* SCU security: unlock key and UART0/GPIOE assignments. */
#define ND_RN8615_SCU_WKEY            0x000u
#define ND_RN8615_SCU_PERIPH_SEC_CFG0 0x008u
#define ND_RN8615_SCU_GPIOE_SEC_CFG   0x02Cu
#define ND_RN8615_SCU_WKEY_VALUE      0xA5387492u
#define ND_RN8615_SCU_UART0_SECURE    (1u << 0)
#define ND_RN8615_SCU_UART1_SECURE    (1u << 1)

/* MAILBOX: one 256-byte input/output pair (manual chapter 8). */
#define ND_RN8615_MBX_CSR      0x008u
#define ND_RN8615_MBX_RESET    0x00Cu
#define ND_RN8615_MBX_INTEN    0x038u
#define ND_RN8615_MBX_INTST    0x03Cu
#define ND_RN8615_MBX_KEY1     0x304u
#define ND_RN8615_MBX_KEY1_VALUE 0xA538EC63u
#define ND_RN8615_MBX_CSR_UNLINK   (1u << 3)
#define ND_RN8615_MBX_CSR_LINK     (1u << 2)
#define ND_RN8615_MBX_CSR_OUT_FULL (1u << 1)
#define ND_RN8615_MBX_CSR_IN_FULL  (1u << 0)
#define ND_RN8615_MBX_INT_DONE     (1u << 1)
#define ND_RN8615_MBX_INT_IFRE     (1u << 0)

/* ECLIC (manual 5.2.2). */
#define ND_RN8615_CLIC_CFG      0x000u
#define ND_RN8615_CLIC_INTIP(id) (0x1000u + 4u * (id))
#define ND_RN8615_CLIC_INTIE(id) (0x1001u + 4u * (id))
#define ND_RN8615_CLIC_INTATTR(id) (0x1002u + 4u * (id))
#define ND_RN8615_CLIC_INTCTL(id) (0x1003u + 4u * (id))
#define ND_RN8615_CLIC_NLBITS_3   (3u << 1)
#define ND_RN8615_CLIC_SHV        (1u << 0)
#define ND_RN8615_CLIC_TRIG_RISE  (1u << 1)
#define ND_RN8615_CLIC_LEVEL_HIGH 0xE0u

/* SysTimer (manual 5.1): 64-bit mtime at 0x00, mtimecmp at 0x08. */
#define ND_RN8615_MTIMER_LO    0x00u
#define ND_RN8615_MTIMER_HI    0x04u
#define ND_RN8615_MTIMECMP_LO  0x08u
#define ND_RN8615_MTIMECMP_HI  0x0Cu
#define ND_RN8615_MTIMECTL     0xFF8u

static inline volatile uint32_t *nd_rn8615_reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

static inline volatile uint8_t *nd_rn8615_reg8(uint32_t base, uint32_t offset)
{
    return (volatile uint8_t *)(uintptr_t)(base + offset);
}

#endif
