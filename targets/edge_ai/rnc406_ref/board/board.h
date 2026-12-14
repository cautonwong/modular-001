#ifndef ND_TARGETS_EDGE_AI_RNC406_REF_BOARD_BOARD_H
#define ND_TARGETS_EDGE_AI_RNC406_REF_BOARD_BOARD_H

#include <stdint.h>
#include "soc.h"

/* Design-level reference board, keyed for replacement by a vendor EVB.
 * LQFP64, RNC406 A104/D104 share the pinout. There is no physical board in
 * this environment; every electrical value here is a design draft. */
#define BOARD_KEY "rnc406-ref-v0-lqfp64"

/* Board memory partition (physical SRAM is one 1 MiB bank; each core sees
 * its private window through a cacheable alias and the shared IPC bank
 * through its non-cacheable alias, Core0 0x100FF000 / Core1 0x900FF000).
 * Core0 owns 0x00000..0x7FFFF, Core1 owns 0x80000..0xFBFFF and
 * 0xFF000..0xFFFFF is the shared IPC bank. Programming the SCU SRAM MPC is
 * a separate gap (G-RNC-052). */
#define BOARD_CORE0_SRAM_BASE    ND_RNC406_CORE0_SRAM_BASE
#define BOARD_CORE0_SRAM_BYTES   0x00080000u
#define BOARD_CORE1_SRAM_BASE    ND_RNC406_CORE1_SRAM_BASE
#define BOARD_CORE1_SRAM_BYTES   0x0007C000u
#define BOARD_SHARED_IPC_OFFSET  0x000FF000u
#define BOARD_SHARED_IPC_BYTES   0x00001000u
#define BOARD_SHARED_IPC_CORE0   (ND_RNC406_CORE0_SRAM_NC_BASE + BOARD_SHARED_IPC_OFFSET)
#define BOARD_SHARED_IPC_CORE1   (ND_RNC406_CORE1_SRAM_NC_BASE + BOARD_SHARED_IPC_OFFSET)

/* Clock and power design draft. HOSC = 16 MHz crystal, no external 32 kHz
 * LSE. The machine timer follows mtimectl.CLKSRC (manual 5.1.2.4): 0 selects
 * RCL 32 kHz (reset default), 1 selects the system clock. The board keeps
 * the reset default, so BOARD_MTIMER_HZ is 32768. */
#define BOARD_HOSC_HZ            16000000u
#define BOARD_MTIMER_HZ          32768u
#define BOARD_MTIMER_CLKSRC      ND_RNC406_MTIMECTL_CLKSRC_RCL
#define BOARD_HOLDUP_MS          10u      /* draft, pending HOLDUP measurement */
#define BOARD_WDT_MS             1000u

/* UART0 console: LQFP64 pins 55/56 are PF09 (TX) / PF10 (RX) (manual
 * 1.5.3), both at AF05 (manual 27.7 AF table). This design-level board
 * leaves the console unprogrammed because there is no serial harness here;
 * a vendor EVB override can enable it without changing these facts. */
#define BOARD_GPIOA_BASE         (ND_RNC406_GPIO_BASE + 0u * ND_RNC406_GPIO_PORT_STRIDE)
#define BOARD_GPIOB_BASE         (ND_RNC406_GPIO_BASE + 1u * ND_RNC406_GPIO_PORT_STRIDE)
#define BOARD_GPIOC_BASE         (ND_RNC406_GPIO_BASE + 2u * ND_RNC406_GPIO_PORT_STRIDE)
#define BOARD_GPIOD_BASE         (ND_RNC406_GPIO_BASE + 3u * ND_RNC406_GPIO_PORT_STRIDE)
#define BOARD_GPIOE_BASE         (ND_RNC406_GPIO_BASE + 4u * ND_RNC406_GPIO_PORT_STRIDE)
#define BOARD_GPIOF_BASE         (ND_RNC406_GPIO_BASE + 5u * ND_RNC406_GPIO_PORT_STRIDE)
#define BOARD_GPIOG_BASE         (ND_RNC406_GPIO_BASE + 6u * ND_RNC406_GPIO_PORT_STRIDE)
#define BOARD_UART0_BASE         ND_RNC406_UART0_BASE
#define BOARD_UART0_TX_PORT      BOARD_GPIOF_BASE
#define BOARD_UART0_TX_PIN       9u
#define BOARD_UART0_RX_PORT      BOARD_GPIOF_BASE
#define BOARD_UART0_RX_PIN       10u
#define BOARD_UART0_TX_AF        5u
#define BOARD_UART0_RX_AF        5u

/* Debug: 4-wire JTAG on PB12 (JTDO), PB13 (JTDI), PB14 (JTMS), PB15 (JTCK),
 * enabled by the GPIO_DBG reset state. ISP strap is PB11 (input, pull-up). */
#define BOARD_JTAG_ENABLED       1

void board_init(void);
const char *board_key(void);

#endif
