#ifndef ND_IDIS_BOARD_STATE_H
#define ND_IDIS_BOARD_STATE_H

#include <stdint.h>

#include "uart_driver.h"
#include "board_transport.h"
#include "domain/common/store.h"
#include "infra/drivers/storage/eeprom/eeprom.h"

typedef struct {
    nd_board_uart_rx_t rx;
    nd_board_op_t tx;
    uint8_t index;
} nd_idis_uart_irq_t;

struct nd_idis_board_state {
    struct uart_chl_init_t uart_dev[MCU_UART_NUM];
#if ND_BOARD_UART_MODE == ND_BOARD_MODE_IRQ
    nd_idis_uart_irq_t uart[ND_BOARD_UART_CHANNELS];
#endif
#if ND_BOARD_SPI_MODE == ND_BOARD_MODE_DMA
    nd_board_spi_dma_t spi_dma;
#endif
    uint8_t spi_dma_ready;
    uint8_t uart_ready;
    uint8_t DEVICE_ERR;
    uint8_t error_streak;
    nd_eeprom_storage_t eeprom_storage;
    nd_eeprom_t *eeprom;
    nd_store_t store;
};

#endif
