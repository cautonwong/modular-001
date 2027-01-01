#ifndef ND_TARGET_STATEGRID_BOARD_STATE_H
#define ND_TARGET_STATEGRID_BOARD_STATE_H

#include <stdint.h>

#include "board_transport.h"
#include "uart_driver.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "components/core/fifo/fifo.h"
#include "infra/drivers/metering/rn8209/rn8209.h"
#include "infra/drivers/storage/eeprom/eeprom.h"
#include "infra/drivers/security/esam/esam.h"
#include "infra/drivers/storage/mx25l3206e/mx25l3206e.h"
#include "infra/soc/v85xxp/v8500/cpu_surport.h"
#include "components/core/bus/nd_bus.h"
#include "components/storage/engine/block.h"
#include "domains/power_control/tariff/tariff.h"
#include "targets/metering/stategrid_single/app/metering/rn8209_target.h"

/* Hardware-calibration aggregates owned by the meter board. */
struct adj_std_source_t {
    int32_t volatge;      /**< 0.01V */
    int32_t current;      /**< 0.1ma */
    int32_t actPower;     /**< 0.01W */
    int32_t reactPower;   /**< 0.01W */
    int32_t countstart;
    int32_t countend;
    int8_t lock;
};

struct emu_voltage_adj_t {
    uint16_t un80_offset;
    uint16_t un90_offset;
    uint16_t un110_offset;
    uint16_t un115_offset;
};

typedef struct stategrid_board_state {
    /* Hot pointers and scalar counters packed into Thumb-1 immediate range. */
    nd_eeprom_t *eeprom;
    nd_mx25l3206e_t *flash;
    nd_esam_t *esam;
    nd_rn8209_t *rn8209;
    int uart_ready;
    uint32_t energy_pulse_count;
    uint16_t relay_off_chk;
    uint16_t relay_on_chk;
    uint8_t DEVICE_ERR;
    uint8_t error_streak;
    uint8_t meter_cover_cnt;
    uint8_t wpulse_light_flag;
    uint8_t wpulse_light_open;
    uint8_t wpulse_light_open_flag;
    uint8_t wplse_light_width;
    /* LCD shadow state owned by the display module through the root. */
    struct {
        struct {
            uint8_t Alarm, Disp, Key, Run;
        } flag;
        uint8_t lcdcon[30];
        uint8_t buffer[40];
    } display;
    nd_eeprom_storage_t eeprom_storage;
    nd_mx25l3206e_storage_t flash_storage;
    nd_esam_storage_t esam_storage;
    nd_rn8209_storage_t rn8209_storage;
    struct uart_chl_init_t uart_dev[7];
    uint8_t irq_fifo_buf[32];
    struct fifo_t irq_fifo;
    /* Timer link the board and app schedule on; one per meter. */
    struct ndv_time_link time_link;
    /* ISR registrations owned by the board dispatch. */
    struct isr_reg_ctx_t isr_table[IRQ_NUM];
    /* App wiring and calibration state the composition root binds once. */
    struct {
#ifndef __arm__
        nd_bus_t *bus;
#endif
        uint32_t over_Imax;
        int32_t avg_activepower_sum;
        uint16_t avg_activepower_cnt;
        uint8_t tariff_last_period;
        uint8_t rtc_battery_counter;
#ifndef __arm__
        nd_bus_storage_t bus_storage;
        nd_block_ops_t eeprom_ops;
#endif
        nd_tariff_table_t tariff_table;
        struct factor_adj_meter_t factory3;
        struct ADJ_POFFSET_T adj_poffset;
        struct Rn8209AdjK_t rn8209_adj_k;
        struct adj_std_source_t adj_std;
        struct emu_voltage_adj_t emu_voltage_adj;
        uint8_t measurement_buffer[50];
        struct {
#ifndef __arm__
            struct fifo_t meter_events;
            uint8_t meter_events_buf[16];
            struct fifo_t lowpower_events;
            uint8_t lowpower_events_buf[16];
#endif
            struct fifo_t records;
            uint8_t records_buf[64];
        } queues;
    } app;
#if ND_BOARD_UART_MODE == ND_BOARD_MODE_IRQ
    nd_board_uart_rx_t uart_rx[ND_BOARD_UART_CHANNELS];
    nd_board_op_t uart_tx[ND_BOARD_UART_CHANNELS];
    struct {
        struct stategrid_board_state *state;
        uint8_t index;
    } uart_irq[ND_BOARD_UART_CHANNELS];
#endif
#if ND_BOARD_SPI_MODE == ND_BOARD_MODE_DMA
    nd_board_spi_dma_t spi_dma;
    uint8_t spi_dma_ready;
    nd_board_spi_dma_t esam_dma;
    uint8_t esam_dma_ready;
    uint8_t esam_tx_stage[ND_BOARD_SPI_DMA_CHUNK];
    uint8_t esam_rx_sink[ND_BOARD_SPI_DMA_CHUNK];
    uint16_t esam_tx_used;
#endif
} stategrid_board_state_t;

/* The composition root owns exactly one board aggregate; the inline keeps
 * per-field aliases free of a cross-translation-unit call. */
extern stategrid_board_state_t stategrid_board;
static inline stategrid_board_state_t *stategrid_board_root(void)
{
    return &stategrid_board;
}
void stategrid_board_init(stategrid_board_state_t *state);
stategrid_board_state_t *stategrid_context_board(void *instance);

#endif
