#ifndef ND_TARGET_DRIVE_BLDC_PUMP_BOARD_RESOURCES_H
#define ND_TARGET_DRIVE_BLDC_PUMP_BOARD_RESOURCES_H

/* Conflict-free MCXN947 pin and DMA declarations for the BLDC pump. */
#define BOARD_PWM_U_PIN (0, 1)
#define BOARD_PWM_V_PIN (0, 2)
#define BOARD_PWM_W_PIN (0, 3)
#define BOARD_ADC_CURRENT_PIN (1, 0)
#define BOARD_UART_TX_PIN (2, 5)
#define BOARD_UART_RX_PIN (2, 6)
#define BOARD_PWM_UPDATE_DMA 1u
#define BOARD_ADC_SAMPLE_DMA 2u
#define BOARD_UART_TX_DMA 3u
#define BOARD_UART_RX_DMA 4u

#endif
