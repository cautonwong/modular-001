#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"

#include <string.h>

#include "components/core/ports/resource_access.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

#include "domains/common/store.h"
#include "domains/metering/metering.h"
#include "domains/metering/pulse_lane.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/storage_device.h"
#include "targets/metering/stategrid_single/app/sg_param_store.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/profiles/stategrid_single/persistence/legacy_energy_layout.h"
#include "components/profiles/stategrid_single/persistence/legacy_energy_record.h"
#include "components/profiles/stategrid_single/persistence/legacy_energy_codec.h"
#include "components/profiles/stategrid_single/persistence/legacy_energy_store.h"

_Static_assert(sizeof(legacy_energy_record_t) == STG_ENERGY_SNAPSHOT_BLOB_BYTES,
               "snapshot blob must be the legacy 172-byte record");

static int legacy_read(void *ctx, uint32_t offset, uint8_t *buffer,
                       size_t length)
{
    return nd_storage_read((stategrid_context_t *)ctx, RES_DEV_EEPROM, offset,
                           buffer, (uint16_t)length);
}

/* The parameter manager serves each EC2 item by its composite resource index,
 * which the ledger carries in the offset so the store contract stays generic. */
static int parameter_read(void *ctx, uint32_t index, uint8_t *buffer,
                          size_t length)
{
    void *port = ctx;

    (void)port;
    return sg_param1_io(ctx, (uint16_t)index, buffer, (uint16_t)length, 0) < 0
           ? -1 : 0;
}

static struct mbase_control_block_t *control_block(stategrid_context_t *instance)
{
    return instance->mbase;
}

#ifdef __arm__
__attribute__((noinline))
nd_energy_ledger_t *metering_energy_ledger_arm(void)
{
    return &stategrid_arm_ctx()->ledger;
}
#else
nd_energy_ledger_t *metering_energy_ledger_from_instance(
    stategrid_context_t *instance)
{
    struct nd_energy_ledger *ledger;
#ifdef __arm__
    ledger = &instance->ledger;
    if (ledger->instance == NULL) {
        ledger->mbase_cb = control_block(instance);
        ledger->instance = instance;
        ledger->store = instance->energy_store;
        ledger->legacy_offset = SG_EE_OFF_PERSIST + 3u;
        ledger->legacy_flag_offset = SG_EE_OFF_PERSIST + legacy_energy_ec_offset();
        ledger->ec2_energy_index =
            ((uint32_t)RES_DEV_EEPROM << 24)
            + ((uint32_t)mbase_block_parameter_1 << 16) + Energy_block;
        ledger->ec2_month_index =
            ((uint32_t)RES_DEV_EEPROM << 24)
            + ((uint32_t)mbase_block_parameter_1 << 16) + UseEnergy_block;
        ledger->legacy_store_impl.ctx = instance;
        ledger->legacy_store_impl.read = legacy_read;
        ledger->legacy_store = &ledger->legacy_store_impl;
        ledger->parameter_store.ctx = instance;
        ledger->parameter_store.read = parameter_read;
        ledger->restore_pending = 1;
    }
    return ledger;
#else
    if (instance == NULL) {
        return NULL;
    }
    ledger = &instance->ledger;
    ledger->mbase_cb = control_block(instance);
    ledger->instance = instance;
    ledger->store = instance->energy_store;
    ledger->legacy_offset = instance->legacy_energy_offset;
    ledger->legacy_flag_offset = instance->legacy_energy_flag_offset;
    ledger->ec2_energy_index = instance->legacy_energy_ec2_energy_index;
    ledger->ec2_month_index = instance->legacy_energy_ec2_month_index;
    ledger->legacy_store_impl.ctx = instance;
    ledger->legacy_store_impl.read = legacy_read;
    ledger->legacy_store = &ledger->legacy_store_impl;
    ledger->parameter_store.ctx = instance;
    ledger->parameter_store.read = parameter_read;
    if (instance->energy == NULL) {
        /* The first bind arms the boot service; a re-bind after the book
         * exists must not reload the base. */
        ledger->restore_pending = 1;
    }
    return ledger;
#endif
}
#endif

static void note_fault(nd_energy_ledger_t *handle)
{
    if (handle->instance != NULL) {
        handle->instance->storage_fault = 1;
    }
}

static metering_state_t *energy_state(nd_energy_ledger_t *handle);

static __attribute__((noinline)) void load_config(
    struct mbase_control_block_t *mbase_cb, metering_config_t *config)
{
    config->meter_const = nd_mbase_meter_const(mbase_cb);
    config->cal_word = nd_mbase_active_energy_cal_word(mbase_cb);
    config->save_step = nd_mbase_EC_SaveDiff(mbase_cb);
}

static void configure(metering_state_t *state,
                      struct mbase_control_block_t *mbase_cb)
{
    metering_config_t config;

    load_config(mbase_cb, &config);
    metering_configure(state, &config);
}

static metering_state_t *energy_ready(nd_energy_ledger_t *handle,
                                      int require_ready)
{
    if (handle == NULL) {
        return NULL;
    }
    metering_state_t *state = energy_state(handle);
    if (state == NULL || (require_ready && handle->restore_pending)) {
        return NULL;
    }
    configure(state, handle->mbase_cb);
    return state;
}

static legacy_energy_record_t *legacy_record(struct mbase_control_block_t *mbase_cb)
{
    return (legacy_energy_record_t *)(void *)nd_mbase_active_p(mbase_cb);
}

static void import_arrays(metering_state_t *state,
                          struct mbase_control_block_t *mbase_cb)
{
    nd_metering_snapshot_t snapshot;

    legacy_energy_decode(legacy_record(mbase_cb), &snapshot);
    metering_import(state, &snapshot);
}

static void export_arrays(nd_energy_ledger_t *handle, metering_state_t *state,
                          struct mbase_control_block_t *mbase_cb)
{
    nd_metering_snapshot_t *snapshot =
        &handle->instance->work.work.energy.ws.snapshot;

    metering_export(state, snapshot);
    legacy_energy_encode(snapshot, legacy_record(mbase_cb));
}

/* Keep the legacy RAM view and its checksums consistent with the book so the
 * legacy recovery path does not pull stale EEPROM values back in. */
static void sync_legacy_view(nd_energy_ledger_t *handle,
                             metering_state_t *state)
{
    struct mbase_control_block_t *mbase_cb = handle->mbase_cb;

    export_arrays(handle, state, mbase_cb);
    legacy_energy_seal(legacy_record(mbase_cb));
}

static int restore_book(nd_energy_ledger_t *handle, metering_state_t *state)
{
    legacy_energy_sources_t sources;

#ifndef __arm__
    if (handle->store == NULL) {
        import_arrays(state, handle->mbase_cb);
        return 0;
    }
    if (handle->instance == NULL) {
        return -1;
    }
#endif
    sources.eeprom = handle->legacy_store;
    sources.poweroff_offset = handle->legacy_offset;
    sources.flag_offset = handle->legacy_flag_offset;
    sources.backup = &handle->parameter_store;
    sources.backup_energy = handle->ec2_energy_index;
    sources.backup_month = handle->ec2_month_index;
    return legacy_energy_restore(handle->store, &sources, state,
                                 &handle->instance->work.work.energy.ws);
}

static void record_pending(nd_energy_ledger_t *handle,
                           nd_energy_direction_t direction, uint8_t tariff,
                           uint32_t pulses)
{
    uint8_t side = direction == ND_ENERGY_REVERSE ? 1u : 0u;

    handle->pending[side][nd_energy_pulse_tariff(tariff)] += pulses;
}

static int persist(nd_energy_ledger_t *handle, metering_state_t *state);

/* Pulses counted while the base was not restored go on top of the recovered
 * book, never on top of the pre-recovery RAM book. */
static __attribute__((noinline)) uint8_t apply_pending_side(
    nd_energy_ledger_t *handle, metering_state_t *state, uint8_t side)
{
    uint8_t applied = 0;
    nd_energy_direction_t direction =
        side != 0 ? ND_ENERGY_REVERSE : ND_ENERGY_FORWARD;

    for (uint8_t tariff = 1; tariff < ND_TARIFF_SLOTS; tariff++) {
        uint32_t pulses = handle->pending[side][tariff];

        if (pulses == 0u) {
            continue;
        }
        metering_add_pulses(state, direction, tariff, pulses);
        handle->pending[side][tariff] = 0u;
        applied = 1;
    }
    return applied;
}

static int apply_pending(nd_energy_ledger_t *handle, metering_state_t *state)
{
    uint8_t applied = apply_pending_side(handle, state, 0);

    applied |= apply_pending_side(handle, state, 1);
    return applied;
}

static metering_state_t *energy_state(nd_energy_ledger_t *handle)
{
    struct mbase_control_block_t *mbase_cb;

    if (handle == NULL || handle->instance == NULL) {
        return NULL;
    }
    mbase_cb = handle->mbase_cb;
    if (mbase_cb == NULL) {
        return NULL;
    }
    if (handle->instance->energy == NULL) {
        metering_config_t config;

        load_config(mbase_cb, &config);
        handle->instance->energy = metering_init(
            &handle->instance->energy_storage, &config);
    }
    return handle->instance->energy;
}

/* The boot restore is a once-per-second service, not a side effect of the
 * next energy read: the adoption needs a caller-owned workspace, and a deep
 * read (event processing clears the month) must not spend that stack. The
 * retry keeps a transient EEPROM fault from pinning the meter at zero. Kept
 * out of line so the adoption locals stay off the tick frame. */
int __attribute__((noinline))
metering_energy_service(stategrid_context_t *instance)
{
    nd_energy_ledger_t *handle;
    metering_state_t *state;
    int restored;

    handle = metering_energy_ledger_from_instance(instance);
    state = energy_state(handle);
    if (state == NULL) {
        return -1;
    }
    if (!handle->restore_pending) {
        return 0;
    }
    /* A failed base read leaves the book at zero; retry on every later pass
     * so a transient EEPROM error cannot pin the meter at zero. A degraded
     * restore recovered the legacy mirror but may have regressed the total,
     * so it completes and only raises the storage fault. */
    restored = restore_book(handle, state);
    if (restored < 0) {
        handle->restore_pending = 1;
        note_fault(handle);
        return -1;
    }
    if (restored > 0) {
        note_fault(handle);
    }
    handle->restore_pending = 0;
    int applied = apply_pending(handle, state);
    sync_legacy_view(handle, state);
    if (applied) {
        /* The window crossed at least one save threshold; commit the merged
         * book so those pulses are durable before the next window. */
        if (persist(handle, state) != 0) {
            note_fault(handle);
        }
    }
    return 0;
}

static int persist(nd_energy_ledger_t *handle, metering_state_t *state)
{
    if (handle->store == NULL) {
        return 0;
    }
    if (handle->restore_pending) {
        /* Never commit a book whose base was not loaded: it would replace the
         * real total with a newer zero generation. */
        return -1;
    }
    return legacy_energy_persist(handle->store, state);
}

nd_energy_update_t metering_energy_add(nd_energy_ledger_t *ledger_handle,
                                       nd_energy_direction_t direction,
                                       uint32_t pulses)
{
    nd_energy_update_t update = {0};
    metering_state_t *state = energy_state(ledger_handle);

    if (state == NULL) {
        return update;
    }
    struct mbase_control_block_t *mbase_cb = ledger_handle->mbase_cb;
    uint8_t tariff = nd_mbase_TOUNo(mbase_cb);

    if (ledger_handle->restore_pending) {
        /* The book is unknown, so it must not reach the legacy view or a
         * save threshold. Keep the pulses for the recovered book. */
        record_pending(ledger_handle, direction, tariff, pulses);
        return update;
    }
    configure(state, mbase_cb);
    update = metering_add_pulses(state, direction, tariff, pulses);
    if (update.energy_changed || update.month_changed) {
        export_arrays(ledger_handle, state, mbase_cb);
    }
    return update;
}

static int energy_finish(nd_energy_ledger_t *handle, metering_state_t *state)
{
    sync_legacy_view(handle, state);
    if (persist(handle, state) != 0) {
        note_fault(handle);
        return -1;
    }
    return 0;
}

static int energy_finish_op(nd_energy_ledger_t *ledger_handle, uint8_t op,
                            nd_energy_direction_t direction, uint32_t integer)
{
    metering_state_t *state = energy_ready(ledger_handle, 1);

    if (state == NULL) {
        return -1;
    }
    if (op == 0) {
        metering_clear(state);
    } else if (op == 1) {
        metering_clear_month(state);
    } else {
        metering_set_total(state, direction, integer);
    }
    return energy_finish(ledger_handle, state);
}

int metering_energy_clear(nd_energy_ledger_t *ledger_handle)
{
    return energy_finish_op(ledger_handle, 0, ND_ENERGY_FORWARD, 0);
}

int metering_energy_clear_month(nd_energy_ledger_t *ledger_handle)
{
    return energy_finish_op(ledger_handle, 1, ND_ENERGY_FORWARD, 0);
}

int metering_energy_set_total(nd_energy_ledger_t *ledger_handle,
                              nd_energy_direction_t direction,
                              uint32_t integer)
{
    return energy_finish_op(ledger_handle, 2, direction, integer);
}

int64_t metering_energy_read(nd_energy_ledger_t *ledger_handle,
                             nd_energy_direction_t direction, uint8_t tariff,
                             nd_energy_resolution_t resolution)
{
    metering_state_t *state = energy_ready(ledger_handle, 0);

    if (state == NULL) {
        return 0;
    }
    return metering_read(state, direction, tariff, resolution);
}

int64_t metering_energy_read_combined(nd_energy_ledger_t *ledger_handle,
                                      uint8_t tariff,
                                      nd_energy_resolution_t resolution)
{
    metering_state_t *state = energy_ready(ledger_handle, 0);

    if (state == NULL) {
        return 0;
    }
    return metering_read_combined(state, tariff, resolution);
}

int metering_energy_commit(stategrid_context_t *instance)
{
    nd_energy_ledger_t *handle;
    metering_state_t *state;

    handle = metering_energy_ledger_from_instance(instance);
    state = energy_ready(handle, 1);
    if (state == NULL) {
        return -1;
    }
    return energy_finish(handle, state);
}

int nd_storage_persist_block(stategrid_context_t *instance)
{
    uint32_t addr = STG_ENERGY_LEGACY_BLOCK_OFFSET;
    size_t size = nd_mbase_offset_persistent_section_end()
                  - nd_mbase_offset_persistent_section_start() + 1u;
    const uint8_t *src = (const uint8_t *)(const void *)instance->mbase
                         + nd_mbase_offset_persistent_section_start();

    while (size > 0u) {
        uint32_t len = 0x80u - (addr & 0x7Fu);
        if ((size_t)len > size) {
            len = (uint32_t)size;
        }
        if (nd_storage_write(instance, RES_DEV_EEPROM, addr, src,
                             (uint16_t)len) < 0) {
            return -1;
        }
        addr += len;
        src += len;
        size -= len;
    }
    return 1;
}

int metering_energy_restore_pending(stategrid_context_t *instance)
{
    if (instance == NULL || instance->mbase == NULL) {
        return 0;
    }
    return metering_energy_ledger_from_instance(instance)->restore_pending;
}

void metering_energy_storage_fault_reported(stategrid_context_t *instance)
{
    if (instance != NULL) {
        instance->storage_fault = 0;
    }
}

void metering_energy_adapter_reset(stategrid_context_t *instance)
{
    if (instance != NULL) {
        instance->energy = NULL;
        memset(&instance->ledger, 0, sizeof(instance->ledger));
    }
}
