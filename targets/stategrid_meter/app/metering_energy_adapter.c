#include "targets/stategrid_meter/app/metering_energy_adapter.h"
#include "targets/stategrid_meter/persistence/meter_record.h"

#include "targets/stategrid_meter/app/stategrid_context.h"

#include "domain/common/store.h"
#include "domain/metering/metering.h"
#include "infra/memory/arena.h"
#include "targets/stategrid_meter/app/metering/metering_applications.h"
#include "targets/stategrid_meter/app/resource_ids.h"
#include "targets/stategrid_meter/app/storage_device.h"
#include "targets/stategrid_meter/persistence/legacy_control_block.h"
#include "targets/stategrid_meter/persistence/legacy_energy_layout.h"
#include "targets/stategrid_meter/persistence/legacy_energy_record.h"
#include "targets/stategrid_meter/persistence/legacy_energy_store.h"

_Static_assert(sizeof(legacy_energy_record_t) == STG_ENERGY_SNAPSHOT_BLOB_BYTES,
               "snapshot blob must be the legacy 172-byte record");

/* shortcut: one energy book per firmware. The target owns instance state now,
 * so this can move into stategrid_context_t when RAM is re-budgeted. */
static uint8_t state_buffer[512];
static nd_arena_t state_arena;
static metering_state_t *energy;

struct nd_energy_ledger
{
    struct mbase_control_block_t *mbase_cb;
    stategrid_context_t *instance;
    nd_pulse_store_t *store;
    const nd_store_t *legacy_store;
    uint32_t legacy_offset;
};

static struct nd_energy_ledger ledger;

static int legacy_read(void *ctx, uint32_t offset, uint8_t *buffer,
                       size_t length)
{
    return nd_storage_read((uint8_t)(uintptr_t)ctx, offset, buffer,
                           (uint16_t)length);
}

static const nd_store_t legacy_store = {
    .ctx = (void *)(uintptr_t)RES_DEV_EEPROM,
    .read = legacy_read,
};

static struct mbase_control_block_t *control_block(stategrid_context_t *instance)
{
    return instance->mbase;
}

nd_energy_ledger_t *metering_energy_ledger_from_instance(
    stategrid_context_t *instance)
{
    if (instance != NULL) {
        ledger.mbase_cb = control_block(instance);
        ledger.instance = instance;
        ledger.store = instance->energy_store;
        ledger.legacy_offset = instance->legacy_energy_offset;
    }
    ledger.legacy_store = &legacy_store;
    return &ledger;
}

nd_energy_ledger_t *metering_energy_ledger_from_mbase(
    struct mbase_control_block_t *mbase_cb)
{
    ledger.mbase_cb = mbase_cb;
    return &ledger;
}

static void note_fault(nd_energy_ledger_t *handle)
{
    if (handle->instance != NULL) {
        handle->instance->energy_storage_fault = 1;
    }
}

static void note_recovered(nd_energy_ledger_t *handle)
{
    if (handle->instance != NULL) {
        handle->instance->energy_storage_fault = 0;
    }
}

static void configure(metering_state_t *state,
                      struct mbase_control_block_t *mbase_cb)
{
    metering_config_t config;

    config.meter_const = nd_mbase_meter_const(mbase_cb);
    config.cal_word = nd_mbase_active_energy_cal_word(mbase_cb);
    config.save_step = nd_mbase_EC_SaveDiff(mbase_cb);
    metering_configure(state, &config);
}

static void import_arrays(metering_state_t *state,
                          struct mbase_control_block_t *mbase_cb)
{
    nd_metering_snapshot_t snapshot;
    uint8_t slot;

    for (slot = 0; slot < ND_TARIFF_SLOTS; slot++) {
        snapshot.forward.slots[slot].integer = nd_mbase_active_p(mbase_cb)[slot];
        snapshot.forward.slots[slot].fraction = nd_mbase_active_p_dec(mbase_cb)[slot];
        snapshot.reverse.slots[slot].integer = nd_mbase_active_n(mbase_cb)[slot];
        snapshot.reverse.slots[slot].fraction = nd_mbase_active_n_dec(mbase_cb)[slot];
    }
    snapshot.month.integer = nd_mbase_MonthEnegery(mbase_cb);
    snapshot.month.fraction = nd_mbase_MonthEnegery_dec(mbase_cb);
    metering_import(state, &snapshot);
}

static void export_arrays(metering_state_t *state,
                          struct mbase_control_block_t *mbase_cb)
{
    nd_metering_snapshot_t snapshot;
    uint8_t slot;

    metering_export(state, &snapshot);
    for (slot = 0; slot < ND_TARIFF_SLOTS; slot++) {
        nd_mbase_active_p(mbase_cb)[slot] = snapshot.forward.slots[slot].integer;
        nd_mbase_active_p_dec(mbase_cb)[slot] = snapshot.forward.slots[slot].fraction;
        nd_mbase_active_n(mbase_cb)[slot] = snapshot.reverse.slots[slot].integer;
        nd_mbase_active_n_dec(mbase_cb)[slot] = snapshot.reverse.slots[slot].fraction;
    }
    nd_mbase_MonthEnegery(mbase_cb) = snapshot.month.integer;
    nd_mbase_MonthEnegery_dec(mbase_cb) = snapshot.month.fraction;
}

/* Keep the legacy RAM view and its checksums consistent with the book so the
 * legacy recovery path does not pull stale EEPROM values back in. */
static void sync_legacy_view(metering_state_t *state,
                             struct mbase_control_block_t *mbase_cb)
{
    export_arrays(state, mbase_cb);
    nd_mbase_Energy_chksum(mbase_cb) =
        do_checksum((uint8_t *)nd_mbase_active_p(mbase_cb),
                    (uint16_t)legacy_energy_checksum_span());
    nd_mbase_UseEnergy_chksum(mbase_cb) =
        do_checksum((uint8_t *)&nd_mbase_MonthEnegery_dec(mbase_cb),
                    (uint16_t)legacy_energy_use_checksum_span());
}

static metering_state_t *energy_state(nd_energy_ledger_t *handle)
{
    struct mbase_control_block_t *mbase_cb = handle->mbase_cb;

    if (mbase_cb == NULL) {
        return NULL;
    }
    if (energy == NULL) {
        metering_config_t config;

        config.meter_const = nd_mbase_meter_const(mbase_cb);
        config.cal_word = nd_mbase_active_energy_cal_word(mbase_cb);
        config.save_step = nd_mbase_EC_SaveDiff(mbase_cb);
        nd_arena_init(&state_arena, state_buffer, sizeof(state_buffer));
        energy = metering_create(nd_arena_allocator(&state_arena), &config);
        if (energy == NULL) {
            return NULL;
        }
        if (handle->store != NULL) {
            if (legacy_energy_restore(handle->store, handle->legacy_store,
                                      handle->legacy_offset, energy) != 0) {
                /* The book stays at zero; stale legacy bytes are not
                 * imported. The next commit heals the store once the device
                 * reports a base again. */
                note_fault(handle);
            } else {
                sync_legacy_view(energy, mbase_cb);
                note_recovered(handle);
            }
        } else {
            import_arrays(energy, mbase_cb);
        }
    }
    return energy;
}

static int persist(nd_energy_ledger_t *handle, metering_state_t *state)
{
    if (handle->store == NULL) {
        return 0;
    }
    if (legacy_energy_persist(handle->store, state) != 0) {
        return -1;
    }
    note_recovered(handle);
    return 0;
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
    state = energy_state(ledger_handle);

    if (state == NULL) {
        return update;
    }

    configure(state, mbase_cb);
    update = metering_add_pulses(state, direction, nd_mbase_TOUNo(mbase_cb),
                                 pulses);
    if (update.energy_changed || update.month_changed) {
        export_arrays(state, mbase_cb);
    }
    if (update.energy_save_due || update.month_save_due) {
        if (persist(ledger_handle, state) != 0) {
            note_fault(ledger_handle);
        }
    }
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
    state = energy_state(ledger_handle);

    if (state == NULL) {
        return;
    }
    configure(state, mbase_cb);
    metering_clear(state);
    sync_legacy_view(state, mbase_cb);
    if (persist(ledger_handle, state) != 0) {
        note_fault(ledger_handle);
    }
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
    state = energy_state(ledger_handle);

    if (state == NULL) {
        return;
    }
    configure(state, mbase_cb);
    metering_set_total(state, direction, integer);
    sync_legacy_view(state, mbase_cb);
    if (persist(ledger_handle, state) != 0) {
        note_fault(ledger_handle);
    }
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
    state = energy_state(ledger_handle);

    if (state == NULL) {
        return 0;
    }
    configure(state, mbase_cb);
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
    state = energy_state(ledger_handle);

    if (state == NULL) {
        return 0;
    }
    configure(state, mbase_cb);
    return metering_read_combined(state, tariff, resolution);
}

int metering_energy_commit(stategrid_context_t *instance)
{
    nd_energy_ledger_t *handle;
    metering_state_t *state;

    if (instance == NULL) {
        return -1;
    }
    handle = metering_energy_ledger_from_instance(instance);
    if (handle->mbase_cb == NULL) {
        return -1;
    }
    state = energy_state(handle);
    if (state == NULL) {
        return -1;
    }
    configure(state, handle->mbase_cb);
    sync_legacy_view(state, handle->mbase_cb);
    if (persist(handle, state) != 0) {
        note_fault(handle);
        return -1;
    }
    return 0;
}
