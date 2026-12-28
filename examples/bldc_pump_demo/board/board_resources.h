#ifndef ND_EXAMPLE_BLDC_PUMP_BOARD_RESOURCES_H
#define ND_EXAMPLE_BLDC_PUMP_BOARD_RESOURCES_H

/* Real, conflict-free board resource declarations for the BLDC pump demo. */
#define BOARD_PWM_U_PIN (0, 1)
#define BOARD_PWM_V_PIN (0, 2)
#define BOARD_PWM_W_PIN (0, 3)
#define BOARD_ADC_CURRENT_PIN (1, 0)
#define BOARD_UART_TX_PORT 2
#define BOARD_UART_TX_PIN (2, 5)
#define BOARD_UART_RX_PIN (2, 6)
#define BOARD_PWM_UPDATE_DMA 1
#define BOARD_ADC_SAMPLE_DMA 2

#endif
