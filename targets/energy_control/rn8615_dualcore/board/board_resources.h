#ifndef ND_TARGET_ENERGY_CONTROL_RN8615_BOARD_RESOURCES_H
#define ND_TARGET_ENERGY_CONTROL_RN8615_BOARD_RESOURCES_H

/* Conflict-free RN8615 V2 100-pin pin and peripheral declarations.
 * Port indexes 0..6 map to GPIOA..GPIOG. Both cores have their own console
 * UART pins; the shared C-shaped package keeps them disjoint. */
#define BOARD_CORE0_CONSOLE_RX_PIN (4, 1)
#define BOARD_CORE0_CONSOLE_TX_PIN (4, 2)
#define BOARD_CORE1_CONSOLE_RX_PIN (4, 4)
#define BOARD_CORE1_CONSOLE_TX_PIN (4, 5)
#define BOARD_DEBUG_JTCK_PIN (6, 14)
#define BOARD_DEBUG_JTMS_PIN (6, 15)
#define BOARD_EEPROM_SCL_PIN (5, 3)
#define BOARD_EEPROM_SDA_PIN (5, 4)
#define BOARD_SPI_FLASH_CS_PIN (1, 11)
#define BOARD_SPI_FLASH_SCK_PIN (3, 7)
#define BOARD_SPI_FLASH_MISO_PIN (3, 8)
#define BOARD_SPI_FLASH_MOSI_PIN (3, 9)

/* The M2M memory-copy block has no channel-numbered DMA selector; channel 0
 * is reserved here so a future driver cannot claim it twice. */
#define BOARD_M2M_DMA 0u

#endif
