#ifndef ND_INFRA_SOC_RENERGY_RNC406_SOC_H
#define ND_INFRA_SOC_RENERGY_RNC406_SOC_H

#include <stdint.h>

/* Minimal register-level RNC406 (dual RV32I N320) primitives. The register
 * offsets and memory windows below are derived from the RNC406 user manual
 * Rev1.1 chapter 6 (memory map), 7 (PMU/clock), 10 (mailbox), 11 (GIC),
 * 12 (HSEM), 17/18 (AOS/WDT), 20/21 (LPTIMER/TC), 22 (UART), 27 (GPIO),
 * 30/31 (NPU) and 40 (CMP_LVD). Board crystals, pin muxing and the
 * vendor-library NPU control encoding stay in the product board. */

/* --- Memory windows (manual ch06, remap=0) ----------------------------- */
#define ND_RNC406_BOOT_ROM_BASE      0x00000000u
#define ND_RNC406_CORE0_FLASH_BASE   0x00200000u
#define ND_RNC406_CORE0_SRAM_NC_BASE 0x10000000u
#define ND_RNC406_CORE0_SRAM_BASE    0x18000000u
#define ND_RNC406_LP_SRAM_BASE       0x1F000000u
#define ND_RNC406_AON_SRAM_BASE      0x1F00C000u
#define ND_RNC406_CORE1_FLASH_BASE   0x80000000u
#define ND_RNC406_CORE1_SRAM_NC_BASE 0x90000000u
#define ND_RNC406_CORE1_SRAM_BASE    0x98000000u
#define ND_RNC406_NPU_SRAM_BASE      0x30040000u

/* --- Peripheral windows (manual ch06/ch07/ch10..ch43) ------------------ */
#define ND_RNC406_SYSCTL0_BASE       0x20080000u
#define ND_RNC406_PMU_LV_BASE        0x20118000u
#define ND_RNC406_PMU_HV_BASE        0x2011C000u
#define ND_RNC406_SCU_BASE           0x30018000u
#define ND_RNC406_GIC_BASE           0x3001C000u
#define ND_RNC406_GIC_CORE1_BASE     0xB001C000u
#define ND_RNC406_MAILBOX_BASE       0x3000C000u
#define ND_RNC406_HSEM_BASE          0xB0084000u
#define ND_RNC406_NPU_BASE           0x30030000u
#define ND_RNC406_NPU_CORE1_BASE     0xB0030000u
#define ND_RNC406_GPIO_BASE          0xB0080000u
#define ND_RNC406_TC0_BASE           0x2009C000u
#define ND_RNC406_TC1_BASE           0x200A0000u
#define ND_RNC406_LPTIMER_BASE       0x20120000u
#define ND_RNC406_WDT0_BASE          0x20100000u
#define ND_RNC406_GDMA0_BASE         0x20104000u
#define ND_RNC406_CMP_LVD_BASE       0x200BC000u
#define ND_RNC406_UART0_BASE         0x20000000u
#define ND_RNC406_UART_STRIDE        0x00004000u
#define ND_RNC406_UART_COUNT         8u
#define ND_RNC406_GPIO_PORT_STRIDE   0x00000400u
#define ND_RNC406_CLIC_BASE          0xE0020000u
#define ND_RNC406_MTIMER_BASE        0xE0030000u

/* --- SYSCTL0 (manual ch07 4.9) ---------------------------------------- */
#define ND_RNC406_SYSCTL_RCH_CTL      0x0100u
#define ND_RNC406_SYSCTL_PLL_CTL      0x0104u
#define ND_RNC406_SYSCTL_HOSC_CTL     0x0108u
#define ND_RNC406_SYSCTL_CLK_SEL      0x0120u
#define ND_RNC406_SYSCTL_SYS_MODE     0x0124u
#define ND_RNC406_SYSCTL_CORE_DIV     0x0128u
#define ND_RNC406_SYSCTL_PMOD0_CKE    0x012Cu
#define ND_RNC406_SYSCTL_MOD0_CKE     0x013Cu
#define ND_RNC406_SYSCTL_MOD4_CKE     0x0180u
#define ND_RNC406_SYSCTL_SYSCLK_STA   0x0174u
#define ND_RNC406_SYSCTL_PMOD0_RST    0x0330u
#define ND_RNC406_SYSCTL_MOD0_RST     0x0334u
#define ND_RNC406_SYSCTL_MOD4_RST     0x0344u
#define ND_RNC406_RCH_PD             (1u << 0)
#define ND_RNC406_SYSCLK_RCH          (1u << 16)
#define ND_RNC406_MAIN_CLK_SEL_RCH    0u
#define ND_RNC406_MAIN_CLK_SEL_HOSC   1u
#define ND_RNC406_MAIN_CLK_SEL_PLL    2u
#define ND_RNC406_MAIN_CLK_SEL_RCL    4u
#define ND_RNC406_CLK_SEL_DIV(d)     (((uint32_t)(d) & 0x1Fu) << 4)
#define ND_RNC406_CLK_SEL_SRC(s)     ((uint32_t)(s) & 0x7u)
#define ND_RNC406_CORE_DIV_1_1       0x0u
#define ND_RNC406_CORE_DIV_1_2       0x1u
#define ND_RNC406_CORE_DIV_2_2       0x5u
#define ND_RNC406_PMOD_LPTIMER_CKE   (1u << 15)
#define ND_RNC406_PMOD_GPIO_CKE      (1u << 11)
#define ND_RNC406_PMOD_GIC_CKE       (1u << 4)
#define ND_RNC406_PMOD_SCU_CKE       (1u << 3)
#define ND_RNC406_PMOD_MAILBOX_CKE   (1u << 1)
#define ND_RNC406_PMOD_WDT_CKE       (1u << 0)
#define ND_RNC406_MOD0_UART0_CKE     (1u << 0)
#define ND_RNC406_MOD0_TC0_CKE       (1u << 28)
#define ND_RNC406_MOD0_TC1_CKE       (1u << 29)
#define ND_RNC406_MOD4_NPU_CKE       (1u << 0)
#define ND_RNC406_MOD4_NPU_RST_REQ   (1u << 0)

/* --- PMU_LV (manual ch07 4.7 / 4.11) ---------------------------------- */
#define ND_RNC406_PMU_PASSWORD_CFG    0x00u
#define ND_RNC406_PMU_PD_CORE1_STATUS 0x08u
#define ND_RNC406_PMU_PWR_CMD_UPD     0x1Cu
#define ND_RNC406_PMU_PD_CORE1_CTRL   0x24u
#define ND_RNC406_PMU_PD_MEM_CTRL     0x28u
#define ND_RNC406_PMU_PD_LPRAM_CTRL   0x30u
#define ND_RNC406_PMU_PASSWORD        0x75u
#define ND_RNC406_PMU_PS_CORE1        0xabc2u
#define ND_RNC406_PMU_PS_MEM          0xabc4u
#define ND_RNC406_PMU_PS_LPRAM        0xabc6u
#define ND_RNC406_PMU_PS_UPDATE       0xdcbau
#define ND_RNC406_PMU_CMD_POWER_ON    0xa55au
#define ND_RNC406_PMU_CMD_POWER_OFF   0x5aa5u
#define ND_RNC406_PMU_STATUS_POWERED  0xFu

/* --- GIC inter-core interrupts (manual ch11) -------------------------- */
#define ND_RNC406_GIC_CORE0_ICI_STA0  0x00u
#define ND_RNC406_GIC_CORE1_ICI_STA0  0x10u
#define ND_RNC406_GIC_ICI_GEN         0x20u
#define ND_RNC406_GIC_ICI_STATUS      (1u << 0)

/* --- ECLIC (manual 5.2; Core0 private window) ------------------------- */
#define ND_RNC406_CLIC_CFG            0x0000u
#define ND_RNC406_CLIC_MTH            0x000Bu
#define ND_RNC406_CLIC_INT_IP         0x1000u
#define ND_RNC406_CLIC_INT_IE         0x1001u
#define ND_RNC406_CLIC_INT_ATTR       0x1002u
#define ND_RNC406_CLIC_INT_CTL        0x1003u
#define ND_RNC406_CLIC_STRIDE         4u
#define ND_RNC406_IRQ_COUNT           128u

/* --- Machine timer / software interrupt (manual 5.1.2) ---------------- */
#define ND_RNC406_MTIME               0x000u
#define ND_RNC406_MTIMECMP            0x008u
#define ND_RNC406_MTIMECTL            0xFF8u
#define ND_RNC406_MTIMECTL_CLKSRC     (1u << 2)
#define ND_RNC406_MTIMECTL_CLKSRC_RCL 0u
#define ND_RNC406_MTIMECTL_CLKSRC_SYS 1u
#define ND_RNC406_MSIP                0xFFCu
#define ND_RNC406_MCAUSE_MSI          3u
#define ND_RNC406_MCAUSE_MTI          7u
#define ND_RNC406_MCAUSE_MEI          11u

/* --- UART (manual ch22) ----------------------------------------------- */
#define ND_RNC406_UART_CTRL           0x00u
#define ND_RNC406_UART_BAUD           0x04u
#define ND_RNC406_UART_STA            0x08u
#define ND_RNC406_UART_TXD            0x0Cu
#define ND_RNC406_UART_RXD            0x10u
#define ND_RNC406_UART_CTRL_EN        (1u << 0)
#define ND_RNC406_UART_CTRL_TXIE      (1u << 1)
#define ND_RNC406_UART_CTRL_RXIE      (1u << 2)
#define ND_RNC406_UART_CTRL_ERRIE     (1u << 3)
#define ND_RNC406_UART_CTRL_STOPS     (1u << 4)
#define ND_RNC406_UART_CTRL_DATLEN(d) (((uint32_t)(d) & 0x3u) << 5)
#define ND_RNC406_UART_CTRL_PARS(p)   (((uint32_t)(p) & 0x7u) << 7)
#define ND_RNC406_UART_BAUD_CLKDIV(d) ((uint32_t)(d) & 0x3FFFu)
#define ND_RNC406_UART_STA_RX         (1u << 0)
#define ND_RNC406_UART_STA_TX         (1u << 1)
#define ND_RNC406_UART_STA_PE         (1u << 2)
#define ND_RNC406_UART_STA_OE         (1u << 3)
#define ND_RNC406_UART_STA_FE         (1u << 4)
#define ND_RNC406_UART_STA_TXE        (1u << 8)
#define ND_RNC406_UART_TXD_DATA(d)    ((uint32_t)(d) & 0xFFu)
#define ND_RNC406_UART_RXD_DATA       (0xFFu)

/* --- GPIO (manual ch27) ----------------------------------------------- */
#define ND_RNC406_GPIO_MODE           0x00u
#define ND_RNC406_GPIO_AEN            0x04u
#define ND_RNC406_GPIO_OTYPE          0x08u
#define ND_RNC406_GPIO_OSPEED         0x0Cu
#define ND_RNC406_GPIO_UPDN           0x18u
#define ND_RNC406_GPIO_IDATA          0x1Cu
#define ND_RNC406_GPIO_ODATA          0x20u
#define ND_RNC406_GPIO_AFSEL0         0x24u
#define ND_RNC406_GPIO_AFSEL1         0x28u
#define ND_RNC406_GPIO_SET            0x2Cu
#define ND_RNC406_GPIO_CLR            0x30u
#define ND_RNC406_GPIO_TG             0x34u
#define ND_RNC406_GPIO_DBG_KEY        0x470u
#define ND_RNC406_GPIO_DBG            0x474u
#define ND_RNC406_GPIO_MODE_INPUT     0u
#define ND_RNC406_GPIO_MODE_OUTPUT    1u
#define ND_RNC406_GPIO_MODE_AF        2u
#define ND_RNC406_GPIO_MODE_ANALOG    3u
#define ND_RNC406_GPIO_UPDN_FLOAT     0u
#define ND_RNC406_GPIO_UPDN_UP        1u
#define ND_RNC406_GPIO_UPDN_DOWN      2u

/* --- TC0/TC1 (manual ch21) -------------------------------------------- */
#define ND_RNC406_TC_CNT              0x00u
#define ND_RNC406_TC_PS               0x04u
#define ND_RNC406_TC_DN               0x0Cu
#define ND_RNC406_TC_CCFG             0x1Cu
#define ND_RNC406_TC_CTRL             0x20u
#define ND_RNC406_TC_CM0              0x24u
#define ND_RNC406_TC_IE               0x2Cu
#define ND_RNC406_TC_STA              0x30u
#define ND_RNC406_TC_CTRL_OPS         (1u << 4)
#define ND_RNC406_TC_CTRL_START       (1u << 0)
#define ND_RNC406_TC_CM_ENABLE        (1u << 0)
#define ND_RNC406_TC_IE_OVIE          (1u << 0)
#define ND_RNC406_TC_STA_OVF          (1u << 0)

/* --- LPTIMER (manual ch20) -------------------------------------------- */
#define ND_RNC406_LPTIMER_CTRL        0x00u
#define ND_RNC406_LPTIMER_DN          0x04u
#define ND_RNC406_LPTIMER_VAL         0x08u
#define ND_RNC406_LPTIMER_IF          0x0Cu
#define ND_RNC406_LPTIMER_CTRL_EN     (1u << 0)
#define ND_RNC406_LPTIMER_CTRL_IRQEN  (1u << 4)
#define ND_RNC406_LPTIMER_CTRL_PERIOD (1u << 3)
#define ND_RNC406_LPTIMER_IF_OV       (1u << 0)
#define ND_RNC406_LPTIMER_DN_MASK     0x003FFFFFu

/* --- WDT0 (manual ch18) ----------------------------------------------- */
#define ND_RNC406_WDT_EN              0x00u
#define ND_RNC406_WDT_CTL             0x04u
#define ND_RNC406_WDT_PASS            0x08u
#define ND_RNC406_WDT_CNT             0x20u
#define ND_RNC406_WDT_KICK            0xBBu
#define ND_RNC406_WDT_WR_BUSY         (1u << 8)
#define ND_RNC406_WDT_PASS_UNLOCK     0x70u
#define ND_RNC406_WDT_PASS_WRITE      0x7Eu
#define ND_RNC406_WDT_CTL_WINDOW_100  (3u << 5)
#define ND_RNC406_WDT_CTL_NODIV        (0u << 8)

/* --- CMP_LVD (manual ch40) -------------------------------------------- */
#define ND_RNC406_LVD_CTL             0x00u
#define ND_RNC406_LVDCMP_IE           0x08u
#define ND_RNC406_LVDCMP_IF           0x0Cu
#define ND_RNC406_LVD_PWD             0x10u
#define ND_RNC406_LVD_CTL_FILTER(n)   (((uint32_t)(n) & 0x7FFu) << 4)
#define ND_RNC406_LVD_IE_LVDIE        (1u << 2)
#define ND_RNC406_LVD_IF_LVDIF        (1u << 2)
#define ND_RNC406_LVD_IF_LVD_STA      (1u << 6)

/* --- GDMA0 (manual ch09; channel x stride 0x20) ----------------------- */
#define ND_RNC406_DMA_CH_STRIDE       0x20u
#define ND_RNC406_DMA_SXCTRL          0x00u
#define ND_RNC406_DMA_SXNDTR          0x04u
#define ND_RNC406_DMA_SXMADR          0x08u
#define ND_RNC406_DMA_SXPADR          0x0Cu
#define ND_RNC406_DMA_CTRL_EN         (1u << 0)
#define ND_RNC406_DMA_CTRL_DIR        (1u << 6)
#define ND_RNC406_DMA_CTRL_MSIZE_8    (0u << 4)

/* --- NPU boundary (manual ch30/31) ------------------------------------ */
#define ND_RNC406_NPU_NACC_CTRL       0x00u
#define ND_RNC406_NPU_NACC_INT_EN     0x14u
#define ND_RNC406_NPU_NACC_INT_STATUS 0x18u

typedef enum {
    ND_RNC406_CORE0 = 0,
    ND_RNC406_CORE1 = 1
} nd_rnc406_core_t;

typedef enum {
    ND_RNC406_CLOCK_RUN_HF = 0,   /* RCH, core1 /1, core0 /2 */
    ND_RNC406_CLOCK_RUN_LP,       /* RCL 32 kHz */
    ND_RNC406_CLOCK_BATTERY       /* RCL 32 kHz, NPU gated */
} nd_rnc406_clock_profile_t;

typedef enum {
    ND_RNC406_POWER_CORE1 = 0,
    ND_RNC406_POWER_MEM,
    ND_RNC406_POWER_LPRAM
} nd_rnc406_power_domain_t;

uint32_t nd_rnc406_core_id(void);
void nd_rnc406_clock_init(void);
int nd_rnc406_clock_set_profile(nd_rnc406_clock_profile_t profile);
int nd_rnc406_power_gate(nd_rnc406_power_domain_t domain, int on);
int nd_rnc406_release_core1(void);
void nd_rnc406_mpu_setup(void);
void nd_rnc406_lptim_start(uint32_t ticks, int periodic);
uint32_t nd_rnc406_lptim_raw(void);
int nd_rnc406_lptim_is_lse(void);
int nd_rnc406_wdt_start(uint32_t timeout_ms);
void nd_rnc406_wdt_kick(void);
int nd_rnc406_lvd_enable(unsigned level);
int nd_rnc406_lvd_triggered(void);
void nd_rnc406_system_init(void);
void nd_rnc406_startup_install_trap(void);
void nd_rnc406_exception_hook(uint32_t mcause, uint32_t mepc);
void nd_rnc406_mtimer_irq(void);
void nd_rnc406_msip_irq(void);

/* UART: one controller per base, no instance state. */
int nd_rnc406_uart_init(uintptr_t base, uint32_t clock_div);
void nd_rnc406_uart_write(uintptr_t base, const uint8_t *data, uint32_t len);
int nd_rnc406_uart_read(uintptr_t base, uint8_t *byte);
void nd_rnc406_uart_irq(uintptr_t base, int rx, int tx);
uint32_t nd_rnc406_uart_status(uintptr_t base);
void nd_rnc406_uart_clear(uintptr_t base, uint32_t flags);

/* GPIO: one register block per port. */
int nd_rnc406_gpio_mode(uintptr_t port_base, unsigned pin, unsigned mode,
                        unsigned pull);
void nd_rnc406_gpio_af(uintptr_t port_base, unsigned pin, unsigned af);
void nd_rnc406_gpio_write(uintptr_t port_base, unsigned pin, int high);
int nd_rnc406_gpio_read(uintptr_t port_base, unsigned pin);

/* TC one-shot/periodic interval timer. */
void nd_rnc406_tc_start(uintptr_t base, uint32_t prescale, uint32_t ticks,
                        int one_shot);
void nd_rnc406_tc_stop(uintptr_t base);
uint32_t nd_rnc406_tc_count(uintptr_t base);
int nd_rnc406_tc_expired(uintptr_t base);

/* Machine timer (CLINT-compatible, per-core private window). */
void nd_rnc406_mtimer_set(uint64_t deadline);
uint64_t nd_rnc406_mtimer_now(void);
void nd_rnc406_mtimer_irq_enable(int on);

/* GDMA0: one-shot channel-0 memory copy. */
void nd_rnc406_dma_copy(volatile void *dst, const volatile void *src,
                        uint32_t bytes);

/* ECLIC and the direct-mode trap dispatcher. */
void nd_rnc406_irq_enable(unsigned irq, int on);
void nd_rnc406_irq_global(int on);
uint32_t nd_rnc406_irq_pending(void);
uint32_t nd_rnc406_irq_claim(void);
void nd_rnc406_trap_dispatch(uint32_t mcause, uint32_t mepc);
int nd_rnc406_irq_dispatch(unsigned irq);

/* Inter-core doorbell: GIC inter-core interrupt, destination core. */
void nd_rnc406_doorbell(nd_rnc406_core_t target, uint32_t info);
int nd_rnc406_doorbell_take(nd_rnc406_core_t core);

/* NPU boundary: clock/reset and the raw NACC window. The compute encoding
 * is owned by the vendor library and is not derived here. */
void nd_rnc406_npu_clock(int on);
void nd_rnc406_npu_reset(void);
volatile uint32_t *nd_rnc406_npu_window(void);

#endif
