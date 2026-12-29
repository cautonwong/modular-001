#ifndef ND_TARGET_EDGE_AI_ARC_DIAG_BOARD_RESOURCES_H
#define ND_TARGET_EDGE_AI_ARC_DIAG_BOARD_RESOURCES_H

/* Conflict-free MCXN947 pin and DMA declarations for the edge-AI diagnostic
 * node. Only compile-time resources live here; arc_board.c owns no duplicate. */
#define BOARD_UART_TX_PIN (2, 5)
#define BOARD_UART_RX_PIN (2, 6)
#define BOARD_NPU_IRQ_PIN (1, 0)
#define BOARD_STATUS_LED_PIN (2, 7)
#define BOARD_UART_TX_DMA 1u
#define BOARD_UART_RX_DMA 2u
#define BOARD_NPU_DONE_DMA 3u

#endif
