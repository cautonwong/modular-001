#ifndef ND_TARGETS_EDGE_AI_RNC406_REF_BOARD_RESOURCES_H
#define ND_TARGETS_EDGE_AI_RNC406_REF_BOARD_RESOURCES_H

/* Conflict-free RNC406 reference-board pin and peripheral declarations.
 * Port indexes 0..6 map to GPIOA..GPIOG; UART0 is PF09/PF10 at AF05. */
#define BOARD_UART0_TX_PIN (5, 9)
#define BOARD_UART0_RX_PIN (5, 10)
#define BOARD_JTAG_JTDO_PIN (1, 12)
#define BOARD_JTAG_JTDI_PIN (1, 13)
#define BOARD_JTAG_JTMS_PIN (1, 14)
#define BOARD_JTAG_JTCK_PIN (1, 15)
#define BOARD_ISP_STRAP_PIN (1, 11)

/* GDMA0 channel 0 is the one-shot memory-copy channel exposed by the SoC. */
#define BOARD_GDMA_MEM_COPY_DMA 0u

#endif
