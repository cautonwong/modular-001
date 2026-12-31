#ifndef ND_TARGET_ENERGY_CONTROL_BMS_PCS_BOARD_RESOURCES_H
#define ND_TARGET_ENERGY_CONTROL_BMS_PCS_BOARD_RESOURCES_H

/* Conflict-free MCXN947 pin and DMA declarations for the BMS/PCS dual-core
 * board. Only compile-time resources live here; bms_board.c owns no duplicate. */
#define BOARD_UART_TX_PIN (2, 5)
#define BOARD_UART_RX_PIN (2, 6)
#define BOARD_MODBUS_DE_PIN (2, 7)
#define BOARD_IPC_DOORBELL_PIN (2, 8)
#define BOARD_UART_TX_DMA 1u
#define BOARD_UART_RX_DMA 2u
#define BOARD_IPC_SHARED_DMA 3u

#endif
