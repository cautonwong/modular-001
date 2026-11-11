#include "targets/stategrid_meter/metering_energy_adapter.h"

#include "nidavellir.h"

#include "domain/metering/metering.h"
#include "infra/memory/arena.h"
#include "kernel/legacy_control_block.h"

/* shortcut: one energy book per firmware. Move it into the target composition
 * root when the target owns instance state. */
static uint8_t state_buffer[512];
static nd_arena_t state_arena;
static metering_state_t *energy;

struct nd_energy_ledger
{
    struct mbase_control_block_t *mbase_cb;
};

static struct nd_energy_ledger ledger;

static struct mbase_control_block_t *control_block(struct instance_t *instance)
{
    return (struct mbase_control_block_t *)get_pipeline_ctx(instance,
                                                            pid_meter_base);
}

nd_energy_ledger_t *metering_energy_ledger_from_instance(
    struct instance_t *instance)
{
    ledger.mbase_cb = control_block(instance);
    return &ledger;
}

nd_energy_ledger_t *metering_energy_ledger_from_mbase(
    struct mbase_control_block_t *mbase_cb)
{
    ledger.mbase_cb = mbase_cb;
    return &ledger;
}

static void configure(metering_state_t *state,
                      struct mbase_control_block_t *mbase_cb)
{
    metering_config_t config;

    config.meter_const = mbase_cb->meter_const;
    config.cal_word = mbase_cb->active_energy_cal_word;
    config.save_step = mbase_cb->EC_SaveDiff;
    metering_configure(state, &config);
}

static void import_arrays(metering_state_t *state,
                          struct mbase_control_block_t *mbase_cb)
{
    nd_metering_snapshot_t snapshot;
    uint8_t slot;

    for (slot = 0; slot < ND_TARIFF_SLOTS; slot++) {
        snapshot.forward.slots[slot].integer = mbase_cb->active_p[slot];
        snapshot.forward.slots[slot].fraction = mbase_cb->active_p_dec[slot];
        snapshot.reverse.slots[slot].integer = mbase_cb->active_n[slot];
        snapshot.reverse.slots[slot].fraction = mbase_cb->active_n_dec[slot];
    }
    snapshot.month.integer = mbase_cb->MonthEnegery;
    snapshot.month.fraction = mbase_cb->MonthEnegery_dec;
    metering_import(state, &snapshot);
}

static void export_arrays(metering_state_t *state,
                          struct mbase_control_block_t *mbase_cb)
{
    nd_metering_snapshot_t snapshot;
    uint8_t slot;

    metering_export(state, &snapshot);
    for (slot = 0; slot < ND_TARIFF_SLOTS; slot++) {
        mbase_cb->active_p[slot] = snapshot.forward.slots[slot].integer;
        mbase_cb->active_p_dec[slot] = snapshot.forward.slots[slot].fraction;
        mbase_cb->active_n[slot] = snapshot.reverse.slots[slot].integer;
        mbase_cb->active_n_dec[slot] = snapshot.reverse.slots[slot].fraction;
    }
    mbase_cb->MonthEnegery = snapshot.month.integer;
    mbase_cb->MonthEnegery_dec = snapshot.month.fraction;
}

static metering_state_t *energy_state(struct mbase_control_block_t *mbase_cb)
{
    if (energy == NULL) {
        metering_config_t config;

        config.meter_const = mbase_cb->meter_const;
        config.cal_word = mbase_cb->active_energy_cal_word;
        config.save_step = mbase_cb->EC_SaveDiff;
        nd_arena_init(&state_arena, state_buffer, sizeof(state_buffer));
        energy = metering_create(nd_arena_allocator(&state_arena), &config);
        if (energy == NULL) {
            return NULL;
        }
        import_arrays(energy, mbase_cb);
    }
    return energy;
}

nd_energy_update_t metering_energy_add(nd_energy_ledger_t *ledger_handle,
                                       nd_energy_direction_t direction,
                                       uint32_t pulses)
{
    nd_energy_update_t update = {0};
    struct mbase_control_block_t *mbase_cb = ledger_handle == NULL
        ? NULL : ledger_handle->mbase_cb;
    metering_state_t *state;

    if (mbase_cb == NULL) {
        return update;
    }
    state = energy_state(mbase_cb);

    if (state == NULL) {
        return update;
    }

    configure(state, mbase_cb);
    import_arrays(state, mbase_cb);
    update = metering_add_pulses(state, direction, mbase_cb->TOUNo, pulses);
    export_arrays(state, mbase_cb);
    return update;
}

void metering_energy_clear(nd_energy_ledger_t *ledger_handle)
{
    struct mbase_control_block_t *mbase_cb = ledger_handle == NULL
        ? NULL : ledger_handle->mbase_cb;
    metering_state_t *state;

    if (mbase_cb == NULL) {
        return;
    }
    state = energy_state(mbase_cb);

    if (state == NULL) {
        return;
    }
    configure(state, mbase_cb);
    import_arrays(state, mbase_cb);
    metering_clear(state);
    export_arrays(state, mbase_cb);
}

void metering_energy_set_total(nd_energy_ledger_t *ledger_handle,
                               nd_energy_direction_t direction,
                               uint32_t integer)
{
    struct mbase_control_block_t *mbase_cb = ledger_handle == NULL
        ? NULL : ledger_handle->mbase_cb;
    metering_state_t *state;

    if (mbase_cb == NULL) {
        return;
    }
    state = energy_state(mbase_cb);

    if (state == NULL) {
        return;
    }
    configure(state, mbase_cb);
    import_arrays(state, mbase_cb);
    metering_set_total(state, direction, integer);
    export_arrays(state, mbase_cb);
}

int64_t metering_energy_read(nd_energy_ledger_t *ledger_handle,
                             nd_energy_direction_t direction, uint8_t tariff,
                             nd_energy_resolution_t resolution)
{
    struct mbase_control_block_t *mbase_cb = ledger_handle == NULL
        ? NULL : ledger_handle->mbase_cb;
    metering_state_t *state;

    if (mbase_cb == NULL) {
        return 0;
    }
    state = energy_state(mbase_cb);

    if (state == NULL) {
        return 0;
    }
    configure(state, mbase_cb);
    import_arrays(state, mbase_cb);
    return metering_read(state, direction, tariff, resolution);
}

int64_t metering_energy_read_combined(nd_energy_ledger_t *ledger_handle,
                                      uint8_t tariff,
                                      nd_energy_resolution_t resolution)
{
    struct mbase_control_block_t *mbase_cb = ledger_handle == NULL
        ? NULL : ledger_handle->mbase_cb;
    metering_state_t *state;

    if (mbase_cb == NULL) {
        return 0;
    }
    state = energy_state(mbase_cb);

    if (state == NULL) {
        return 0;
    }
    configure(state, mbase_cb);
    import_arrays(state, mbase_cb);
    return metering_read_combined(state, tariff, resolution);
}
