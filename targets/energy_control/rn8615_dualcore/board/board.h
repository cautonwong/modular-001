#ifndef ND_TARGET_ENERGY_CONTROL_RN8615_BOARD_H
#define ND_TARGET_ENERGY_CONTROL_RN8615_BOARD_H

#include <stdint.h>

#include "components/ipc/amp/dualcore.h"
#include "infra/soc/renergy/rn8615/soc.h"

/* RN8615 V2 100-pin custom board (board id `rn8615-v2-100pin`). Pin and net
 * facts come from docs/board/schematics/ and docs/board-verification-plan.md
 * section 2. Package pins whose GPIO mapping is not traced stay comments,
 * not invented macros.
 *
 *   Core 0 flash  0x00000000 .. 0x0007FFFF (512 KiB)
 *   Core 0 SRAM   0x10000000 .. 0x10013FFF (80 KiB, SCU allocation)
 *   Core 1 flash  0x80000000 .. 0x8007FFFF (512 KiB)
 *   Core 1 SRAM   0x90000000 .. 0x90013FFF (80 KiB, non-cacheable)
 *   Shared IPC    0x9000F000 .. 0x9000F7FF (Core 1 non-cacheable bank)
 *
 * The board profile states 96 KiB + 4 KiB SRAM and the vendor linker gives
 * each core an 80 KiB window; the SCU split is a boot ownership decision and
 * stays an HIL item. */

#define BOARD_ID "rn8615-v2-100pin"
#define BOARD_HOLDUP_MS 20u

#define BOARD_SHARED_IPC_ADDRESS 0x9000F000u
#define BOARD_SHARED_IPC_BYTES 0x800u
#define BOARD_CORE0_FLASH_ADDRESS ND_RN8615_CORE0_FLASH_BASE
#define BOARD_CORE0_RAM_ADDRESS ND_RN8615_CORE0_RAM_BASE
#define BOARD_CORE0_RAM_BYTES ND_RN8615_CORE0_RAM_BYTES
#define BOARD_CORE1_FLASH_ADDRESS ND_RN8615_CORE1_FLASH_BASE
#define BOARD_CORE1_RAM_ADDRESS ND_RN8615_CORE1_RAM_BASE
#define BOARD_CORE1_RAM_BYTES ND_RN8615_CORE1_RAM_BYTES

/* SysTimer is the 32.768 kHz always-on timebase; a 100 Hz tick is 327
 * counts. The boot loader leaves the core clock at SYSFREQ_STA; the console
 * derives its divider from that status register at run time. */
#define BOARD_SYSTIMER_HZ 32768u
#define BOARD_TICK_TICKS 327u
#define BOARD_SAMPLE_PERIOD_US 31u

/* Core 0 debug console: UART0 on PE01 (RX) / PE02 (TX), AF6 (package pins
 * 65/66). Core 1 debug console: UART1 on PE04 (RX) / PE05 (TX), AF7. */
#if defined(ND_RN8615_CORE1)
#define BOARD_CONSOLE_UART 1u
#define BOARD_CONSOLE_RX_PIN 4u
#define BOARD_CONSOLE_TX_PIN 5u
#define BOARD_CONSOLE_AF 7u
#else
#define BOARD_CONSOLE_UART 0u
#define BOARD_CONSOLE_RX_PIN 1u
#define BOARD_CONSOLE_TX_PIN 2u
#define BOARD_CONSOLE_AF 6u
#endif
#define BOARD_CONSOLE_PORT ND_RN8615_GPIOE
#define BOARD_CONSOLE_BAUD 115200u

/* cJTAG debug pins: PG14/JTCK and PG15/JTMS (package pins 1/2, P24/P25). */
#define BOARD_DEBUG_JTCK_PORT ND_RN8615_GPIOG
#define BOARD_DEBUG_JTCK_PIN 14u
#define BOARD_DEBUG_JTMS_PORT ND_RN8615_GPIOG
#define BOARD_DEBUG_JTMS_PIN 15u

/* Traced board devices. They are board wiring facts for the driver phase;
 * this port links no external-device driver. */
#define BOARD_EEPROM_SCL_PORT ND_RN8615_GPIOF
#define BOARD_EEPROM_SCL_PIN 3u
#define BOARD_EEPROM_SDA_PORT ND_RN8615_GPIOF
#define BOARD_EEPROM_SDA_PIN 4u
#define BOARD_EEPROM_ADDRESS 0x50u
#define BOARD_SPI_FLASH_CS_PORT ND_RN8615_GPIOB
#define BOARD_SPI_FLASH_CS_PIN 11u
#define BOARD_SPI_FLASH_SCK_PORT ND_RN8615_GPIOD
#define BOARD_SPI_FLASH_SCK_PIN 7u
#define BOARD_SPI_FLASH_MISO_PORT ND_RN8615_GPIOD
#define BOARD_SPI_FLASH_MISO_PIN 8u
#define BOARD_SPI_FLASH_MOSI_PORT ND_RN8615_GPIOD
#define BOARD_SPI_FLASH_MOSI_PIN 9u
#define BOARD_SPI_FLASH_AF 3u

/* Untraced package pins, recorded so a future board revision does not
 * invent a GPIO: buzzer P52, backlight BG P42, relay P41, relay detect
 * P40/P43, keys P50/P51/P44/P45, cover P04, pulse outputs and RS485. */

/* Deterministic bench input until the metering front end is wired: a
 * 0..99900 mA ramp, one mA per tick phase. Same seam as the W3-02 target. */
#define BOARD_SAMPLE_MIN_MA 0u
#define BOARD_SAMPLE_MAX_MA 99900u
#define BOARD_DEFAULT_TRIP_MA 60000u

/* Mailbox message kinds carried in nd_ipc_msg_t.kind. */
#define BOARD_IPC_TELEMETRY 0x2001u
#define BOARD_IPC_TRIP 0x2002u
#define BOARD_IPC_POLICY 0x3001u
#define BOARD_IPC_HEARTBEAT 0x3002u

extern nd_amp_ipc_storage_t board_shared_ipc;

void board_init(void);
uint32_t board_hold_up_ms(void);
uint32_t board_monotonic_ticks(void);
uint32_t board_sample_current_milliamp(uint32_t tick);
void board_console_write(const char *text);
void board_watchdog_kick(void);
int board_console_read_byte(uint8_t *byte);
int board_core1_release(void);
int board_core1_hold(void);
int board_lvd_active(void);

#endif
