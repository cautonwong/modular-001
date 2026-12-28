#include "tests/sim/store_timing_model.h"

#include <stddef.h>
#include <string.h>

static uint32_t write_delay_us(uint8_t device, uint16_t len)
{
    uint32_t pages;
    if (device == SIM_STORE_DEVICE_NOR) {
        pages = ((uint32_t)len + SIM_STORE_NOR_PAGE_BYTES - 1u)
                / SIM_STORE_NOR_PAGE_BYTES;
        return pages * SIM_STORE_NOR_PAGE_PROGRAM_MS * 1000u;
    }
    pages = ((uint32_t)len + SIM_STORE_EEPROM_PAGE_BYTES - 1u)
            / SIM_STORE_EEPROM_PAGE_BYTES;
    return pages * SIM_STORE_EEPROM_PAGE_WRITE_MS * 1000u;
}

static int range_ok(const sim_store_timing_t *model, uint32_t offset,
                    uint32_t len)
{
    return model->memory != NULL && offset <= model->memory_size
           && len <= model->memory_size - offset;
}

static int model_write_start(void *ctx, uint8_t device_id, uint32_t offset,
                             const uint8_t *buf, uint16_t len, uint32_t now_us)
{
    sim_store_timing_t *model = ctx;
    if (model == NULL || buf == NULL || len == 0u || model->active_kind != 0u
        || (device_id != SIM_STORE_DEVICE_EEPROM
            && device_id != SIM_STORE_DEVICE_NOR)
        || !range_ok(model, offset, len)) {
        return -1;
    }
    uint32_t pages = write_delay_us(device_id, len);
    model->active_kind = 1u;
    model->active_device = device_id;
    model->active_offset = offset;
    model->active_len = len;
    model->active_buf = buf;
    model->busy_until_us = now_us + pages;
    model->last_operation_us = pages;
    model->writes_started++;
    model->pages_programmed += device_id == SIM_STORE_DEVICE_EEPROM
                                   ? ((uint32_t)len
                                      + SIM_STORE_EEPROM_PAGE_BYTES - 1u)
                                         / SIM_STORE_EEPROM_PAGE_BYTES
                                   : ((uint32_t)len
                                      + SIM_STORE_NOR_PAGE_BYTES - 1u)
                                         / SIM_STORE_NOR_PAGE_BYTES;
    return 0;
}

static int model_write_step(void *ctx, uint32_t now_us)
{
    sim_store_timing_t *model = ctx;
    if (model == NULL || model->active_kind != 1u) {
        return -1;
    }
    if (now_us < model->busy_until_us) {
        return 0;
    }
    memcpy(model->memory + model->active_offset, model->active_buf,
           model->active_len);
    model->active_buf = NULL;
    model->active_kind = 0u;
    return 1;
}

static int model_erase_start(void *ctx, uint8_t device_id, uint32_t offset,
                             uint32_t len, uint32_t now_us)
{
    sim_store_timing_t *model = ctx;
    if (model == NULL || model->active_kind != 0u || len == 0u
        || !range_ok(model, offset, len)) {
        return -1;
    }
    (void)device_id;
    model->active_kind = 2u;
    model->active_offset = offset;
    model->active_len = (uint16_t)len;
    model->busy_until_us = now_us + SIM_STORE_NOR_SECTOR_ERASE_MS * 1000u;
    model->last_operation_us = SIM_STORE_NOR_SECTOR_ERASE_MS * 1000u;
    model->erases_started++;
    return 0;
}

static int model_erase_step(void *ctx, uint32_t now_us)
{
    sim_store_timing_t *model = ctx;
    if (model == NULL || model->active_kind != 2u) {
        return -1;
    }
    if (now_us < model->busy_until_us) {
        return 0;
    }
    memset(model->memory + model->active_offset, 0xFF, model->active_len);
    model->active_kind = 0u;
    return 1;
}

void sim_store_timing_init(sim_store_timing_t *model, uint8_t *memory,
                           uint32_t memory_size)
{
    if (model == NULL) {
        return;
    }
    memset(model, 0, sizeof(*model));
    model->memory = memory;
    model->memory_size = memory_size;
    model->port.ctx = model;
    model->port.write_start = model_write_start;
    model->port.write_step = model_write_step;
    model->port.erase_start = model_erase_start;
    model->port.erase_step = model_erase_step;
}
