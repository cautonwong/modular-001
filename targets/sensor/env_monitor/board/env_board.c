#include "targets/sensor/env_monitor/board/env_board.h"

#include <stddef.h>
#include <string.h>

#include "components/core/rt_timing/nd_cycle_counter.h"
#include "targets/sensor/env_monitor/board/board_pins.h"
#include "targets/sensor/env_monitor/board/board_resources.h"

static int board_ads_write(void *ctx, uint8_t addr, uint8_t reg,
                           uint16_t value)
{
    nd_env_board_state_t *state = ctx;

    if (state == NULL || addr < 0x48u || addr > 0x4Bu) {
        return -1;
    }
    state->ads_txns++;
    if (reg == 0x01u) {
        state->adc_config = value;
        return 0;
    }
    if (reg == 0x02u || reg == 0x03u) {
        state->adc_threshold[reg - 0x02u] = value;
        return 0;
    }
    return -1;
}

static int board_ads_read(void *ctx, uint8_t addr, uint8_t reg,
                          uint16_t *value)
{
    nd_env_board_state_t *state = ctx;

    if (state == NULL || value == NULL || addr < 0x48u || addr > 0x4Bu) {
        return -1;
    }
    state->ads_txns++;
    if (reg == 0x00u) {
        *value = (uint16_t)state->sample_raw;
        return 0;
    }
    if (reg == 0x01u) {
        *value = state->sample_ready != 0u
                     ? (uint16_t)(0x8000u | (state->adc_config & 0x7FFFu))
                     : 0u;
        return 0;
    }
    if (reg == 0x02u || reg == 0x03u) {
        *value = state->adc_threshold[reg - 0x02u];
        return 0;
    }
    return -1;
}

static int board_oled_cmd(void *ctx, uint8_t cmd)
{
    nd_env_board_state_t *state = ctx;

    if (state == NULL) {
        return -1;
    }
    state->oled_cmds++;
    if ((cmd & 0xF0u) == 0xB0u) {
        state->oled_page = (uint8_t)(cmd & 0x07u);
    }
    return 0;
}

static int board_oled_data(void *ctx, const uint8_t *data, uint8_t len)
{
    nd_env_board_state_t *state = ctx;

    if (state == NULL || data == NULL || len == 0u) {
        return -1;
    }
    state->oled_chunks++;
    state->oled_bytes += len;
    state->oled_last_len = len;
    return 0;
}

void nd_env_board_init(nd_env_board_state_t *state)
{
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof(*state));
    state->ads_bus.ctx = state;
    state->ads_bus.write_reg16 = board_ads_write;
    state->ads_bus.read_reg16 = board_ads_read;
    state->oled_bus.ctx = state;
    state->oled_bus.write_cmd = board_oled_cmd;
    state->oled_bus.write_data = board_oled_data;
    state->sample_raw = 0;
    state->sample_ready = 1u;
    (void)nd_env_board_pins;
    nd_cycle_counter_init();
}

void nd_env_board_set_sample(nd_env_board_state_t *state, int16_t raw)
{
    if (state == NULL) {
        return;
    }
    state->sample_raw = raw;
    state->sample_ready = 1u;
}

const nd_ads1115_bus_t *nd_env_board_ads_bus(
    const nd_env_board_state_t *state)
{
    return state == NULL ? NULL : &state->ads_bus;
}

const nd_ssd1306_bus_t *nd_env_board_oled_bus(
    const nd_env_board_state_t *state)
{
    return state == NULL ? NULL : &state->oled_bus;
}

uint32_t nd_env_board_ads_txns(const nd_env_board_state_t *state)
{
    return state == NULL ? 0u : state->ads_txns;
}

uint32_t nd_env_board_oled_cmds(const nd_env_board_state_t *state)
{
    return state == NULL ? 0u : state->oled_cmds;
}

uint32_t nd_env_board_oled_chunks(const nd_env_board_state_t *state)
{
    return state == NULL ? 0u : state->oled_chunks;
}
