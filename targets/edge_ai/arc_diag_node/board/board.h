#ifndef ND_TARGET_EDGE_AI_ARC_DIAG_BOARD_H
#define ND_TARGET_EDGE_AI_ARC_DIAG_BOARD_H

#include <stdint.h>

#include "components/ipc/amp/dualcore.h"

/* One PCB, two Cortex-M33 images on an MCXN947 assumption:
 *
 *   Core 0 (comms/edge-AI)  flash 0x00000000, RAM 0x20000000..0x2001FFFF
 *   Core 1 (hard-RT guard)  flash 0x00080000, RAM 0x20020000..0x2003FFFF
 *   Shared IPC SRAM         0x20040000..0x20040FFF (non-cacheable)
 *
 * The SoC package is register-level and has no attached board; these are the
 * product memory-map assumption, not a HIL measurement. The virtual NPU is a
 * software model; the silicon NPU rail is a HIL integration item. */

#define BOARD_HOLDUP_MS 20u
#define BOARD_SHARED_IPC_ADDRESS 0x20040000u
#define BOARD_SHARED_IPC_BYTES 0x1000u
#define BOARD_CORE0_RAM_ADDRESS 0x20000000u
#define BOARD_CORE0_RAM_BYTES 0x20000u
#define BOARD_CORE1_RAM_ADDRESS 0x20020000u
#define BOARD_CORE1_RAM_BYTES 0x20000u
#define BOARD_CORE0_FLASH_ADDRESS 0x00000000u
#define BOARD_CORE1_FLASH_ADDRESS 0x00080000u

#define BOARD_TICK_HZ 32768u
#define BOARD_SAMPLE_PERIOD_US 31u
#define BOARD_SAMPLE_MIN_MA 0u
#define BOARD_SAMPLE_MAX_MA 99900u
#define BOARD_DEFAULT_TRIP_MA 60000u

#define BOARD_IPC_TELEMETRY 0x1001u
#define BOARD_IPC_TRIP 0x1002u
#define BOARD_IPC_POLICY 0x2001u
#define BOARD_IPC_COMMAND 0x2003u

extern nd_amp_ipc_storage_t board_shared_ipc;

void board_init(void);
uint32_t board_hold_up_ms(void);
uint32_t board_monotonic_ticks(void);
uint32_t board_sample_current_milliamp(uint32_t tick);
int board_core1_power(int on);
int board_lvd_active(void);

#endif
