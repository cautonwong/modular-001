#ifndef ND_TARGET_ENERGY_CONTROL_BMS_PCS_BOARD_H
#define ND_TARGET_ENERGY_CONTROL_BMS_PCS_BOARD_H

#include <stdint.h>

#include "components/ipc/amp/dualcore.h"

/* One PCB, two Cortex-M33 images. The MCXN947 package in infra/soc is
 * register-level and has no attached board; the addresses below are the
 * product memory map assumption, not a HIL measurement:
 *
 *   Core 0 private RAM  0x20000000 .. 0x2001FFFF (128 KiB)
 *   Core 1 private RAM  0x20020000 .. 0x2003FFFF (128 KiB)
 *   Shared IPC SRAM     0x20040000 .. 0x20040FFF (4 KiB, non-cacheable)
 *
 * Core 0 boots from flash offset 0, Core 1 from flash offset 0x80000. */

#define BOARD_HOLDUP_MS 20u
#define BOARD_SHARED_IPC_ADDRESS 0x20040000u
#define BOARD_SHARED_IPC_BYTES 0x1000u
#define BOARD_CORE0_RAM_ADDRESS 0x20000000u
#define BOARD_CORE0_RAM_BYTES 0x20000u
#define BOARD_CORE1_RAM_ADDRESS 0x20020000u
#define BOARD_CORE1_RAM_BYTES 0x20000u

/* LPTMR0 runs from the on-chip 32 kHz LPO in this package. */
#define BOARD_TICK_HZ 32768u
#define BOARD_SAMPLE_PERIOD_US 31u

/* Deterministic bench sample: a 0..99,900 mA ramp, one mA per milliamp of
 * tick phase. The policy threshold arrives over the mailbox. */
#define BOARD_SAMPLE_MIN_MA 0u
#define BOARD_SAMPLE_MAX_MA 99900u
#define BOARD_DEFAULT_TRIP_MA 60000u

/* Mailbox message kinds carried in nd_ipc_msg_t.kind. */
#define BOARD_IPC_TELEMETRY 0x1001u
#define BOARD_IPC_TRIP 0x1002u
#define BOARD_IPC_POLICY 0x2001u
#define BOARD_IPC_POLICY_ACK 0x2002u
#define BOARD_IPC_COMMAND 0x2003u

/* The shared blob is placed by each image in .shared_ipc_sram; both images
 * map the same physical address. */
extern nd_amp_ipc_storage_t board_shared_ipc;

void board_init(void);
uint32_t board_hold_up_ms(void);
uint32_t board_monotonic_ticks(void);
uint32_t board_sample_current_milliamp(uint32_t tick);
int board_core1_power(int on);
int board_lvd_active(void);
int board_comm_recv(uint8_t *buffer, uint32_t capacity);
int board_comm_send(const uint8_t *buffer, uint32_t length);

#endif
