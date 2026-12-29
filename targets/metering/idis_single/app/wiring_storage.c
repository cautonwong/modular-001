#include "wiring_state.h"
#include "wiring_idis.h"
_Static_assert(BOARD_FLASH_SIZE % BOARD_FLASH_SECTOR == 0, "the energy pulse block erases whole flash sectors");
/* nd_ic_relays_load/save take the six relay snapshots as one contiguous
 * array. The product objects store them consecutively; the assertions keep
 * that layout from drifting. */
_Static_assert(offsetof(nd_idis_objects_t, load_control_2) == offsetof(nd_idis_objects_t, load_control_1) + sizeof(nd_disconnect_snapshot_storage_t), "relay snapshots must stay contiguous");
_Static_assert(offsetof(nd_idis_objects_t, mbus_disconnect) == offsetof(nd_idis_objects_t, load_control_1) + 2u * sizeof(nd_disconnect_snapshot_storage_t), "relay snapshots must stay contiguous");
/* Abort an in-flight queue backend op before the queue drops its active
 * descriptor; otherwise the EEPROM state machine still points at the slot. */
static void idis_store_queue_abort_op(void)
{
    if (idis_storage()->store_queue_op != NULL) {
        nd_eeprom_async_abort(idis_storage()->store_queue_op);
        idis_storage()->store_queue_op = NULL;
    }
}
void idis_store_queue_abort_active(void)
{
    idis_store_queue_abort_op();
    if (idis_storage()->store_queue != NULL) {
        nd_store_queue_abort_active(idis_storage()->store_queue);
    }
}
void idis_store_queue_cancel_all(void)
{
    idis_store_queue_abort_op();
    if (idis_storage()->store_queue != NULL) {
        nd_store_queue_cancel(idis_storage()->store_queue);
    }
}
static int idis_queue_write_start(void *ctx, uint8_t device_id, uint32_t offset,
                                  const uint8_t *buf, uint16_t len,
                                  uint32_t now_us)
{
    (void)ctx;
    (void)device_id;
    idis_storage()->store_queue_op = nd_eeprom_write_start(
        board_eeprom(&idis_storage()->board),
        &idis_storage()->store_queue_async, offset, buf, len,
        now_us / 1000u);
    return idis_storage()->store_queue_op != NULL ? 0 : -1;
}
static int idis_queue_write_step(void *ctx, uint32_t now_us)
{
    (void)ctx;
    if (idis_storage()->store_queue_op == NULL) {
        return -1;
    }
    int result = nd_eeprom_write_step(board_eeprom(&idis_storage()->board),
                                      idis_storage()->store_queue_op,
                                      now_us / 1000u);
    if (result != 0) {
        idis_storage()->store_queue_op = NULL;
    }
    return result;
}
static int idis_queue_erase_start(void *ctx, uint8_t device_id, uint32_t offset,
                                  uint32_t len, uint32_t now_us)
{
    (void)ctx;
    (void)device_id;
    (void)offset;
    (void)len;
    (void)now_us;
    return -1;
}
static int idis_queue_erase_step(void *ctx, uint32_t now_us)
{
    (void)ctx;
    (void)now_us;
    return -1;
}
static const nd_store_queue_port_t idis_store_queue_port = {
    .ctx = NULL,
    .write_start = idis_queue_write_start,
    .write_step = idis_queue_write_step,
    .erase_start = idis_queue_erase_start,
    .erase_step = idis_queue_erase_step,
};
/* Single-product direct port binding: keeps the IDIS call graph free of
 * indirect calls through the static port table. */
int nd_store_queue_port_write_start(const nd_store_queue_port_t *port,
                                    uint8_t device_id, uint32_t offset,
                                    const uint8_t *buf, uint16_t len,
                                    uint32_t now_us)
{
    (void)port;
    return idis_queue_write_start(NULL, device_id, offset, buf, len, now_us);
}
int nd_store_queue_port_write_step(const nd_store_queue_port_t *port,
                                   uint32_t now_us)
{
    (void)port;
    return idis_queue_write_step(NULL, now_us);
}
int nd_store_queue_port_erase_start(const nd_store_queue_port_t *port,
                                    uint8_t device_id, uint32_t offset,
                                    uint32_t len, uint32_t now_us)
{
    (void)port;
    return idis_queue_erase_start(NULL, device_id, offset, len, now_us);
}
int nd_store_queue_port_erase_step(const nd_store_queue_port_t *port,
                                   uint32_t now_us)
{
    (void)port;
    return idis_queue_erase_step(NULL, now_us);
}
static int idis_event_queue_save(void)
{
    nd_store_queue_t *queue = idis_storage()->store_queue;
    size_t length = 0u;
    if (queue == NULL) {
        return -1;
    }
    if (nd_idis_event_encode(&idis_metering()->objects.event,
                             idis_storage()->event_log_image,
                             sizeof(idis_storage()->event_log_image),
                             &length) != 0
        || length == 0u || length > 0xFFFFu) {
        return -1;
    }
    idis_storage()->event_log_generation++;
    if (idis_storage()->event_log_generation == 0u) {
        idis_storage()->event_log_generation = 1u;
    }
    nd_store_queue_request_t request = {
        .device_id = 0u,
        .op = ND_STORE_OP_WRITE,
        .tier = ND_STORE_TIER_S2,
        .full_policy = ND_STORE_POLICY_COALESCE,
        .key_hash = 0x45564E4Cu,
        .offset = EEPROM_EVENT,
        .len = (uint16_t)length,
        .caller_buf = idis_storage()->event_log_image,
        .generation = idis_storage()->event_log_generation,
        .done_event_id = 1u,
    };
    return nd_store_queue_submit(queue, &request);
}
int energy_pulse_store_init(void)
{
    nd_eeprom_block_init(&idis_storage()->energy_eeprom_block, board_eeprom(&idis_storage()->board), BOARD_EEPROM_SIZE);
    nd_flash_block_init(&idis_storage()->energy_flash_block, board_flash(&idis_storage()->board), BOARD_FLASH_SIZE);
    nd_driver_block_ops_t *flash = nd_flash_block_port(&idis_storage()->energy_flash_block);
    nd_driver_block_ops_t *eeprom = nd_eeprom_block_port(&idis_storage()->energy_eeprom_block);
    if (flash == NULL || eeprom == NULL) {
        return -1;
    }
    idis_storage()->energy_flash_ops = (nd_block_ops_t){
        .ctx = flash->ctx,
        .read = flash->read,
        .program = flash->program,
        .erase = flash->erase,
        .size = flash->size,
        .erase_unit = flash->erase_unit,
    };
    idis_storage()->energy_eeprom_ops = (nd_block_ops_t){
        .ctx = eeprom->ctx,
        .read = eeprom->read,
        .program = eeprom->program,
        .erase = eeprom->erase,
        .size = eeprom->size,
        .erase_unit = eeprom->erase_unit,
    };
    nd_pulse_store_config_t config = {
        .block = &idis_storage()->energy_flash_ops,
        .base_block = &idis_storage()->energy_eeprom_ops,
        .journal_offset = FLASH_ENERGY_JOURNAL,
        .journal_bytes = FLASH_ENERGY_JOURNAL_BYTES,
        .base_offset = {EEPROM_ENERGY_BASE, EEPROM_ENERGY_BASE_ALT},
        .base_capacity = EEPROM_ENERGY_BASE_BYTES,
        /* The MX25L3206E byte-program endurance is not confirmed; 8 bounds a
         * power cut at 7 pulses and cuts byte programs by 8. */
        .granularity = 8u,
    };
    if (nd_pulse_store_init(&idis_storage()->energy_pulse_storage, &config) != 0) {
        return -1;
    }
    static const nd_store_queue_config_t queue_config = {
        .port = &idis_store_queue_port,
        .depth = ND_STORE_QUEUE_MAX_DEPTH,
        .preerase_sectors = 0u,
        .erase_device_id = 0u,
        .sector_size = 0u,
        .sector_base = 0u,
    };
    idis_storage()->store_queue = nd_store_queue_init(
        &idis_storage()->store_queue_storage, &queue_config);
    app_core_bind_store_queue(&idis_power()->core, idis_storage()->store_queue);
    return idis_storage()->store_queue != NULL ? 0 : -1;
}
int load_persisted(void)
{
    mcu_clear_watchdog();
    nd_store_t *eeprom = board_store_port(&idis_storage()->board);
    (void)nd_idis_clock_load(&idis_metering()->objects.clock, eeprom, EEPROM_CLOCK);
    /* A present journal that cannot load the book would keep running on the
     * zero book and silently drop the billing register; fail the boot. */
    if (nd_idis_energy_load(idis_metering()->objects.energy, nd_pulse_store_port(&idis_storage()->energy_pulse_storage), eeprom, EEPROM_ENERGY) != 0) {
        return -1;
    }
    (void)nd_ic_demand_load(idis_metering()->objects.demand, eeprom, EEPROM_DEMAND);
    (void)nd_ic_extended_load(idis_metering()->objects.max_demand, eeprom, EEPROM_MAX_DEMAND);
    (void)nd_ic_disconnect_load(nd_disconnect_snapshot_of(&idis_metering()->objects.disconnect), eeprom, EEPROM_DISCONNECT);
    (void)nd_ic_relays_load(&idis_metering()->objects.load_control_1, eeprom, EEPROM_RELAYS);
    (void)nd_idis_pq_load(nd_pq_state_of(&idis_metering()->objects.pq), eeprom, EEPROM_PQ);
    (void)nd_idis_power_load(nd_power_failure_state_of(&idis_metering()->objects.power_failure), eeprom, EEPROM_POWER);
    (void)nd_idis_calendar_load(&idis_metering()->objects.calendar, eeprom, EEPROM_CALENDAR);
    for (uint8_t index = 0; index < 3; index++) {
        (void)nd_idis_calendar_load(&idis_metering()->objects.calendar_extra[index], eeprom, EEPROM_CALENDAR_EXTRA + index * 2048u);
    }
    (void)nd_idis_mbus_load(&idis_metering()->objects.mbus, eeprom, EEPROM_MBUS);
    (void)nd_idis_push_load(&idis_metering()->objects.push, eeprom, EEPROM_PUSH);
    (void)nd_idis_script_load(&idis_metering()->objects.scripts, eeprom, EEPROM_SCRIPT);
    (void)nd_idis_single_action_load(&idis_metering()->objects.single_action, eeprom, EEPROM_SINGLE_ACTION);
    (void)nd_idis_monitor_load(&idis_metering()->objects.monitors, eeprom, EEPROM_MONITOR);
    (void)nd_idis_limiter_load(&idis_metering()->objects.limiter, eeprom, EEPROM_LIMITER);
    (void)nd_idis_image_load(&idis_metering()->objects.image, eeprom, EEPROM_IMAGE);
    (void)nd_idis_setup_load(&idis_metering()->objects.setup, eeprom, EEPROM_SETUP);
    if (nd_idis_registry_load(&idis_metering()->objects.association.association.base, eeprom, EEPROM_REGISTRY) != 0) {
        nd_idis_association_init(&idis_metering()->objects.association);
    }
    (void)nd_idis_event_load(&idis_metering()->objects.event, eeprom, EEPROM_EVENT);
    mcu_clear_watchdog();
    return 0;
}
void idis_app_save_periodic_now(void)
{
    mcu_clear_watchdog();
    idis_store_queue_abort_active();
    nd_store_t *eeprom = board_store_port(&idis_storage()->board);
    (void)nd_idis_clock_save(&idis_metering()->objects.clock, eeprom, EEPROM_CLOCK);
    (void)nd_idis_energy_save(idis_metering()->objects.energy, nd_pulse_store_port(&idis_storage()->energy_pulse_storage), eeprom, EEPROM_ENERGY);
    (void)nd_ic_demand_save(idis_metering()->objects.demand, eeprom, EEPROM_DEMAND);
    (void)nd_ic_extended_save(idis_metering()->objects.max_demand, eeprom, EEPROM_MAX_DEMAND);
    (void)nd_ic_disconnect_save(nd_disconnect_snapshot_of(&idis_metering()->objects.disconnect), eeprom, EEPROM_DISCONNECT);
    (void)nd_ic_relays_save(&idis_metering()->objects.load_control_1, eeprom, EEPROM_RELAYS);
    (void)nd_idis_pq_save(nd_pq_state_of(&idis_metering()->objects.pq), eeprom, EEPROM_PQ);
    (void)nd_idis_power_save(nd_power_failure_state_of(&idis_metering()->objects.power_failure), eeprom, EEPROM_POWER);
    (void)nd_idis_calendar_save(&idis_metering()->objects.calendar, eeprom, EEPROM_CALENDAR);
    for (uint8_t index = 0; index < 3; index++) {
        (void)nd_idis_calendar_save(&idis_metering()->objects.calendar_extra[index], eeprom, EEPROM_CALENDAR_EXTRA + index * 2048u);
    }
    (void)nd_idis_mbus_save(&idis_metering()->objects.mbus, eeprom, EEPROM_MBUS);
    (void)nd_idis_push_save(&idis_metering()->objects.push, eeprom, EEPROM_PUSH);
    mcu_clear_watchdog();
    (void)nd_idis_single_action_save(&idis_metering()->objects.single_action, eeprom, EEPROM_SINGLE_ACTION);
    (void)nd_idis_monitor_save(&idis_metering()->objects.monitors, eeprom, EEPROM_MONITOR);
    (void)nd_idis_limiter_save(&idis_metering()->objects.limiter, eeprom, EEPROM_LIMITER);
    (void)nd_idis_image_save(&idis_metering()->objects.image, eeprom, EEPROM_IMAGE);
    (void)nd_idis_setup_save(&idis_metering()->objects.setup, eeprom, EEPROM_SETUP);
    mcu_clear_watchdog();
    (void)idis_event_queue_save();
    mcu_clear_watchdog();
}
int save_energy_book(void *ctx)
{
    (void)ctx;
    mcu_clear_watchdog();
    idis_store_queue_cancel_all();
    /* A reset is not a pulse: fold it into a new base and reset the journal
     * before reporting success, or replay would resurrect the cleared bills. */
    int result = nd_idis_energy_commit(idis_metering()->objects.energy, nd_pulse_store_port(&idis_storage()->energy_pulse_storage), board_store_port(&idis_storage()->board), EEPROM_ENERGY);
    if (result == 0) {
        idis_metering()->energy_appends_pending = 0;
        nd_brownout_delta_init(&idis_storage()->brownout_delta);
    }
    mcu_clear_watchdog();
    return result;
}
void idis_app_save_critical_now(void)
{
    idis_store_queue_cancel_all();
    nd_store_t *eeprom = board_store_port(&idis_storage()->board);
    /* Power-off folds the accepted pulses that only the journal holds. With
     * none since the last commit, the base is already current. */
    if (idis_metering()->energy_appends_pending && nd_idis_energy_commit(idis_metering()->objects.energy, nd_pulse_store_port(&idis_storage()->energy_pulse_storage), eeprom, EEPROM_ENERGY) == 0) {
        idis_metering()->energy_appends_pending = 0;
        nd_brownout_delta_init(&idis_storage()->brownout_delta);
    }
    (void)nd_ic_demand_save(idis_metering()->objects.demand, eeprom, EEPROM_DEMAND);
    (void)nd_ic_extended_save(idis_metering()->objects.max_demand, eeprom, EEPROM_MAX_DEMAND);
    (void)nd_idis_event_save(&idis_metering()->objects.event, eeprom, EEPROM_EVENT);
    (void)nd_idis_power_save(nd_power_failure_state_of(&idis_metering()->objects.power_failure), eeprom, EEPROM_POWER);
    (void)nd_idis_clock_save(&idis_metering()->objects.clock, eeprom, EEPROM_CLOCK);
}
