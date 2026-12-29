#ifndef ND_TARGET_SENSOR_ENV_MONITOR_BOARD_RESOURCES_H
#define ND_TARGET_SENSOR_ENV_MONITOR_BOARD_RESOURCES_H

/* Conflict-free STM32U5 pin and DMA declarations for the environment monitor. */
#define BOARD_I2C_SCL_PIN (1, 8)
#define BOARD_I2C_SDA_PIN (1, 9)
#define BOARD_ADS1115_ALERT_PIN (0, 5)
#define BOARD_SSD1306_RESET_PIN (0, 6)
#define BOARD_UART_TX_PIN (2, 5)
#define BOARD_UART_RX_PIN (2, 6)
#define BOARD_STATUS_LED_PIN (2, 7)
#define BOARD_I2C_TX_DMA 1u
#define BOARD_I2C_RX_DMA 2u
#define BOARD_UART_TX_DMA 3u
#define BOARD_UART_RX_DMA 4u

#endif
