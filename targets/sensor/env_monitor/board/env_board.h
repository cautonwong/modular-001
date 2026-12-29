#ifndef ND_TARGET_SENSOR_ENV_MONITOR_BOARD_H
#define ND_TARGET_SENSOR_ENV_MONITOR_BOARD_H

#include <stdint.h>

#include "infra/drivers/display/ssd1306/ssd1306.h"
#include "infra/drivers/metering/ads1115/ads1115.h"

/* Per-product board state for the STM32U5 environment monitor. The
 * composition root owns the storage; the board has no global mutable state
 * and simulates the ADS1115 register file and SSD1306 command bus. */
typedef struct {
    nd_ads1115_bus_t ads_bus;
    nd_ssd1306_bus_t oled_bus;
    uint16_t adc_config;
    uint16_t adc_threshold[2];
    int16_t sample_raw;
    uint8_t sample_ready;
    uint8_t oled_page;
    uint8_t oled_last_len;
    uint32_t ads_txns;
    uint32_t oled_cmds;
    uint32_t oled_chunks;
    uint32_t oled_bytes;
} nd_env_board_state_t;

void nd_env_board_init(nd_env_board_state_t *state);
void nd_env_board_set_sample(nd_env_board_state_t *state, int16_t raw);
const nd_ads1115_bus_t *nd_env_board_ads_bus(
    const nd_env_board_state_t *state);
const nd_ssd1306_bus_t *nd_env_board_oled_bus(
    const nd_env_board_state_t *state);
uint32_t nd_env_board_ads_txns(const nd_env_board_state_t *state);
uint32_t nd_env_board_oled_cmds(const nd_env_board_state_t *state);
uint32_t nd_env_board_oled_chunks(const nd_env_board_state_t *state);

#endif
