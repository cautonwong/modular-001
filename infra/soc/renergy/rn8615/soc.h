#ifndef ND_INFRA_SOC_RENERGY_RN8615_SOC_H
#define ND_INFRA_SOC_RENERGY_RN8615_SOC_H

#include <stdint.h>

/* Minimal register-level Renergy RN8615 (dual-core Nuclei N200/N300, RV32IMA)
 * primitives. The package is compiled once per core with ND_RN8615_CORE1 for
 * the application core; core 0 keeps the secure aliases. Board pins, clock
 * tree policy and the actual mailbox payload stay in the product board. */

#define ND_RN8615_CORE0_FLASH_BASE 0x00000000u
#define ND_RN8615_CORE0_FLASH_BYTES 0x00080000u
#define ND_RN8615_CORE0_RAM_BASE   0x10000000u
#define ND_RN8615_CORE0_RAM_BYTES  0x00014000u
#define ND_RN8615_CORE1_FLASH_BASE 0x80000000u
#define ND_RN8615_CORE1_FLASH_BYTES 0x00080000u
#define ND_RN8615_CORE1_RAM_BASE   0x90000000u
#define ND_RN8615_CORE1_RAM_BYTES  0x00014000u

/* PMP windows. Core0 covers the peripheral bus it reaches (0x20000000 and
 * 0x30000000 apertures plus the generic 0x40000000 window) and a high window
 * that carries the fixed GPIO alias 0xB0080000 and the SysTimer/ECLIC page.
 * Core1 covers the 0x40000000 window and its own 0xA0000000/0xB0000000
 * peripheral apertures in one region; the RAM/flash regions match first. */
#define ND_RN8615_PERIPH_CORE0_BASE 0x20000000u
#define ND_RN8615_PERIPH_CORE0_END  0x60000000u
#define ND_RN8615_PERIPH_CORE1_BASE 0x40000000u
#define ND_RN8615_PERIPH_CORE1_END  0xC0000000u
#define ND_RN8615_HIGH_CORE0_BASE   0xB0000000u
#define ND_RN8615_HIGH_CORE0_END    0xE0100000u
#define ND_RN8615_DEVICE_BASE       0xE0000000u
#define ND_RN8615_DEVICE_END        0xE0100000u

/* IRQ IDs from the vendor rn831x_rn861x_mcu.h enumeration. */
#define ND_RN8615_IRQ_SYSTIMER   7u
#define ND_RN8615_IRQ_UART0      112u
#define ND_RN8615_IRQ_UART1      113u
#define ND_RN8615_IRQ_UART2      114u
#define ND_RN8615_IRQ_MAILBOX_IN 145u
#define ND_RN8615_IRQ_MAILBOX_HOST 146u

/* The ECLIC vector table covers IDs 0..146 (manual 5.2). */
#define ND_RN8615_IRQ_COUNT      147u

/* One SysTimer count is 30.5 us at the reset 32.768 kHz source. A product
 * may override the tick period at build time; the default is one second. */
#ifndef ND_RN8615_SYSTIMER_TICK
#define ND_RN8615_SYSTIMER_TICK 32768u
#endif

typedef enum {
    ND_RN8615_CLOCK_FULL = 0,
    ND_RN8615_CLOCK_DIV2,
    ND_RN8615_CLOCK_DIV4,
    ND_RN8615_CLOCK_DIV8
} nd_rn8615_clock_profile_t;

typedef enum {
    ND_RN8615_GATE_WDT = 0,
    ND_RN8615_GATE_MAILBOX,
    ND_RN8615_GATE_SCU,
    ND_RN8615_GATE_GIC,
    ND_RN8615_GATE_GPIO,
    ND_RN8615_GATE_UART0,
    ND_RN8615_GATE_UART1,
    ND_RN8615_GATE_UART2,
    ND_RN8615_GATE_M2M
} nd_rn8615_gate_t;

typedef enum {
    ND_RN8615_GPIOA = 0,
    ND_RN8615_GPIOB,
    ND_RN8615_GPIOC,
    ND_RN8615_GPIOD,
    ND_RN8615_GPIOE,
    ND_RN8615_GPIOF,
    ND_RN8615_GPIOG,
    ND_RN8615_GPIOH,
    ND_RN8615_GPIOL
} nd_rn8615_gpio_port_t;

typedef enum {
    ND_RN8615_GPIO_INPUT = 0,
    ND_RN8615_GPIO_OUTPUT,
    ND_RN8615_GPIO_ALT,
    ND_RN8615_GPIO_ANALOG
} nd_rn8615_gpio_mode_t;

int nd_rn8615_core_id(void);
void nd_rn8615_system_init(void);

void nd_rn8615_clock_init(void);
int nd_rn8615_clock_set_profile(nd_rn8615_clock_profile_t profile);
uint32_t nd_rn8615_sys_clock_hz(void);
void nd_rn8615_power_gate(nd_rn8615_gate_t gate, int on);

void nd_rn8615_mpu_setup(void);

void nd_rn8615_irq_init(void);
int nd_rn8615_irq_enable(uint32_t irq, int edge, uint8_t level);
void nd_rn8615_irq_disable(uint32_t irq);
void nd_rn8615_irq_global_enable(int on);

int nd_rn8615_lptim_start(uint32_t ticks);
uint32_t nd_rn8615_lptim_raw(void);
uint64_t nd_rn8615_lptim_raw64(void);

void nd_rn8615_wdt_start(uint32_t overflow_ms);
void nd_rn8615_wdt_kick(void);

int nd_rn8615_lvd_enable(void);
int nd_rn8615_lvd_triggered(void);

int nd_rn8615_dma_copy(void *dst, const void *src, uint32_t length);

int nd_rn8615_uart_init(uint32_t uart, uint32_t baud);
int nd_rn8615_uart_write(uint32_t uart, const uint8_t *data, uint32_t length);
int nd_rn8615_uart_try_read(uint32_t uart, uint8_t *byte);
int nd_rn8615_uart_irq_enable(uint32_t uart, int on);

int nd_rn8615_gpio_config(nd_rn8615_gpio_port_t port, uint8_t pin,
                          nd_rn8615_gpio_mode_t mode, uint8_t alternate);
int nd_rn8615_gpio_write(nd_rn8615_gpio_port_t port, uint8_t pin, int level);
int nd_rn8615_gpio_read(nd_rn8615_gpio_port_t port, uint8_t pin);

/* Dual-core bring-up: core 0 holds or releases core 1 through SYSTEM. The
 * value written to RST_STOP_CTRL follows the vendor release sequence; the
 * board checks RST_CTRL after release instead of writing undocumented bits. */
int nd_rn8615_core1_release(void);
int nd_rn8615_core1_hold(void);
uint32_t nd_rn8615_reset_flags(void);

/* MAILBOX doorbell. CORE1 links the channel once, then each core sets its
 * "full" bit to wake the peer; the peer clears it by writing the same bit.
 * Payload travels in the shared-SRAM AMP rings, not in the mailbox SRAM. */
int nd_rn8615_mailbox_core1_link(void);
int nd_rn8615_mailbox_linked(void);
void nd_rn8615_mailbox_core0_post(void);
void nd_rn8615_mailbox_core1_post(void);
int nd_rn8615_mailbox_core0_pending(void);
int nd_rn8615_mailbox_core1_pending(void);
void nd_rn8615_mailbox_core0_ack(void);
void nd_rn8615_mailbox_core1_ack(void);

#endif
