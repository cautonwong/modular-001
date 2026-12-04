#include "domain/metering/metering.h"

#include <string.h>

struct metering_state {
    nd_energy_book_storage_t energy;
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
    nd_energy_book_init(&state->energy, config->meter_const, config->cal_word,
                        config->save_step);
    return state;
}

void metering_configure(metering_state_t *state, const metering_config_t *config)
{
    if (config == NULL) {
        return;
    }
    nd_energy_book_configure(nd_energy_book_of(&state->energy),
                             config->meter_const, config->cal_word,
                             config->save_step);
}

nd_energy_update_t metering_add_pulses(metering_state_t *state,
                                       nd_energy_direction_t direction,
                                       uint8_t tariff, uint32_t pulses)
{
    return nd_energy_add_pulses(nd_energy_book_of(&state->energy), direction,
                                tariff, pulses);
}

int64_t metering_read(const metering_state_t *state,
                      nd_energy_direction_t direction, uint8_t tariff,
                      nd_energy_resolution_t resolution)
{
    return nd_energy_read(nd_energy_book_of_const(&state->energy), direction,
                          tariff, resolution);
}

int64_t metering_read_combined(const metering_state_t *state, uint8_t tariff,
                               nd_energy_resolution_t resolution)
{
    return nd_energy_read_combined(nd_energy_book_of_const(&state->energy),
                                   tariff, resolution);
}

void metering_clear(metering_state_t *state)
{
    nd_energy_clear(nd_energy_book_of(&state->energy));
}

void metering_clear_month(metering_state_t *state)
{
    nd_energy_clear_month(nd_energy_book_of(&state->energy));
}

void metering_set_total(metering_state_t *state, nd_energy_direction_t direction,
                        uint32_t integer)
{
    nd_energy_set_total(nd_energy_book_of(&state->energy), direction, integer);
}

void metering_export(const metering_state_t *state,
                     nd_metering_snapshot_t *snapshot)
{
    const nd_energy_book_t *book = nd_energy_book_of_const(&state->energy);
    snapshot->forward = nd_energy_book_channel(book, ND_ENERGY_FORWARD);
    snapshot->reverse = nd_energy_book_channel(book, ND_ENERGY_REVERSE);
    snapshot->month = nd_energy_book_month(book);
}

void metering_import(metering_state_t *state,
                     const nd_metering_snapshot_t *snapshot)
{
    nd_energy_book_t *book = nd_energy_book_of(&state->energy);
    nd_energy_book_set_channel(book, ND_ENERGY_FORWARD, &snapshot->forward);
    nd_energy_book_set_channel(book, ND_ENERGY_REVERSE, &snapshot->reverse);
    nd_energy_book_set_month(book, &snapshot->month);
}
