#include "domains/metering/metering.h"

#include "domains/metering/energy_defs.inc"

#include <string.h>

struct metering_state {
    struct nd_energy_book energy;
};

_Static_assert(sizeof(struct metering_state) <= METERING_STORAGE_BYTES,
               "metering_storage_t is too small");
_Static_assert(_Alignof(struct metering_state) <= _Alignof(metering_storage_t),
               "metering_storage_t is under-aligned");

metering_state_t *metering_init(metering_storage_t *storage,
                                const metering_config_t *config)
{
    if (storage == NULL || config == NULL) {
        return NULL;
    }

    memset(storage, 0, sizeof(*storage));
    metering_state_t *state = metering_of(storage);
    nd_energy_book_init((nd_energy_book_storage_t *)(void *)&state->energy,
                        config->meter_const, config->cal_word,
                        config->save_step);
    return state;
}

void metering_configure(metering_state_t *state, const metering_config_t *config)
{
    if (config == NULL) {
        return;
    }
    state->energy.meter_const = config->meter_const;
    state->energy.cal_word = config->cal_word;
    state->energy.save_step = config->save_step;
}

nd_energy_update_t metering_add_pulses(metering_state_t *state,
                                       nd_energy_direction_t direction,
                                       uint8_t tariff, uint32_t pulses)
{
    return nd_energy_add_pulses((nd_energy_book_t *)(void *)&state->energy,
                                direction, tariff, pulses);
}

int64_t metering_read(const metering_state_t *state,
                      nd_energy_direction_t direction, uint8_t tariff,
                      nd_energy_resolution_t resolution)
{
    return nd_energy_read((const nd_energy_book_t *)(const void *)&state->energy,
                          direction, tariff, resolution);
}

int64_t metering_read_combined(const metering_state_t *state, uint8_t tariff,
                               nd_energy_resolution_t resolution)
{
    return nd_energy_read_combined(
        (const nd_energy_book_t *)(const void *)&state->energy, tariff,
        resolution);
}

void metering_clear(metering_state_t *state)
{
    nd_energy_clear((nd_energy_book_t *)(void *)&state->energy);
}

void metering_clear_month(metering_state_t *state)
{
    nd_energy_clear_month((nd_energy_book_t *)(void *)&state->energy);
}

void metering_set_total(metering_state_t *state, nd_energy_direction_t direction,
                        uint32_t integer)
{
    nd_energy_set_total((nd_energy_book_t *)(void *)&state->energy,
                        direction, integer);
}

void metering_export(const metering_state_t *state,
                     nd_metering_snapshot_t *snapshot)
{
    snapshot->forward = state->energy.forward;
    snapshot->reverse = state->energy.reverse;
    snapshot->month = state->energy.month;
}

void metering_import(metering_state_t *state,
                     const nd_metering_snapshot_t *snapshot)
{
    state->energy.forward = snapshot->forward;
    state->energy.reverse = snapshot->reverse;
    state->energy.month = snapshot->month;
}
