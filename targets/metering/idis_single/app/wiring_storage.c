#include "wiring_state.h"
#include "wiring_idis.h"

_Static_assert(BOARD_FLASH_SIZE % BOARD_FLASH_SECTOR == 0,
               "the energy pulse block erases whole flash sectors");
/* nd_ic_relays_load/save take the six relay snapshots as one contiguous
 * array. The product objects store them consecutively; the assertions keep
 * that layout from drifting. */
_Static_assert(offsetof(nd_idis_objects_t, load_control_2)
                   == offsetof(nd_idis_objects_t, load_control_1)
                          + sizeof(nd_disconnect_snapshot_storage_t),
               "relay snapshots must stay contiguous");
_Static_assert(offsetof(nd_idis_objects_t, mbus_disconnect)
                   == offsetof(nd_idis_objects_t, load_control_1)
                          + 2u * sizeof(nd_disconnect_snapshot_storage_t),
               "relay snapshots must stay contiguous");

int energy_pulse_store_init(void)
{
    nd_eeprom_block_init(&idis_storage()->energy_eeprom_block, board_eeprom(&idis_storage()->board),
                         BOARD_EEPROM_SIZE);
    nd_flash_block_init(&idis_storage()->energy_flash_block, board_flash(&idis_storage()->board),
                        BOARD_FLASH_SIZE);
    nd_driver_block_ops_t *flash =
        nd_flash_block_port(&idis_storage()->energy_flash_block);
    nd_driver_block_ops_t *eeprom =
        nd_eeprom_block_port(&idis_storage()->energy_eeprom_block);
    if (flash == NULL || eeprom == NULL)
    {
        return -1;
    }
    idis_storage()->energy_flash_ops = (nd_block_ops_t){
        .ctx = flash->ctx, .read = flash->read, .program = flash->program,
        .erase = flash->erase, .size = flash->size,
        .erase_unit = flash->erase_unit,
    };
    idis_storage()->energy_eeprom_ops = (nd_block_ops_t){
        .ctx = eeprom->ctx, .read = eeprom->read, .program = eeprom->program,
        .erase = eeprom->erase, .size = eeprom->size,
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

    return nd_pulse_store_init(&idis_storage()->energy_pulse_storage, &config);
}

int load_persisted(void)
{
    mcu_clear_watchdog();
    nd_store_t *eeprom = board_store_port(&idis_storage()->board);
    (void)nd_idis_clock_load(&idis_metering()->objects.clock, eeprom, EEPROM_CLOCK);
    /* A present journal that cannot load the book would keep running on the
     * zero book and silently drop the billing register; fail the boot. */
    if (nd_idis_energy_load(
            idis_metering()->objects.energy,
            nd_pulse_store_port(&idis_storage()->energy_pulse_storage), eeprom,
            EEPROM_ENERGY) != 0) {
        return -1;
    }
    (void)nd_ic_demand_load(idis_metering()->objects.demand, eeprom, EEPROM_DEMAND);
    (void)nd_ic_extended_load(idis_metering()->objects.max_demand, eeprom, EEPROM_MAX_DEMAND);
    (void)nd_ic_disconnect_load(nd_disconnect_snapshot_of(&idis_metering()->objects.disconnect), eeprom,
                                EEPROM_DISCONNECT);
    (void)nd_ic_relays_load(&idis_metering()->objects.load_control_1, eeprom,
                            EEPROM_RELAYS);
    (void)nd_idis_pq_load(nd_pq_state_of(&idis_metering()->objects.pq), eeprom, EEPROM_PQ);
    (void)nd_idis_power_load(nd_power_failure_state_of(&idis_metering()->objects.power_failure), eeprom, EEPROM_POWER);
    (void)nd_idis_calendar_load(&idis_metering()->objects.calendar, eeprom, EEPROM_CALENDAR);
    for (uint8_t index = 0; index < 3; index++) {
        (void)nd_idis_calendar_load(&idis_metering()->objects.calendar_extra[index], eeprom,
                                    EEPROM_CALENDAR_EXTRA + index * 2048u);
    }
    (void)nd_idis_mbus_load(&idis_metering()->objects.mbus, eeprom, EEPROM_MBUS);
    (void)nd_idis_push_load(&idis_metering()->objects.push, eeprom, EEPROM_PUSH);
    (void)nd_idis_script_load(&idis_metering()->objects.scripts, eeprom, EEPROM_SCRIPT);
    (void)nd_idis_single_action_load(&idis_metering()->objects.single_action, eeprom,
                                     EEPROM_SINGLE_ACTION);
    (void)nd_idis_monitor_load(&idis_metering()->objects.monitors, eeprom, EEPROM_MONITOR);
    (void)nd_idis_limiter_load(&idis_metering()->objects.limiter, eeprom, EEPROM_LIMITER);
    (void)nd_idis_image_load(&idis_metering()->objects.image, eeprom, EEPROM_IMAGE);
    (void)nd_idis_setup_load(&idis_metering()->objects.setup, eeprom, EEPROM_SETUP);
    if (nd_idis_registry_load(&idis_metering()->objects.association.association.base, eeprom,
                              EEPROM_REGISTRY) != 0) {
        nd_idis_association_init(&idis_metering()->objects.association);
    }
    (void)nd_idis_event_load(&idis_metering()->objects.event, eeprom, EEPROM_EVENT);
    mcu_clear_watchdog();
    return 0;
}

void idis_app_save_periodic_now(void)
{
    mcu_clear_watchdog();
    nd_store_t *eeprom = board_store_port(&idis_storage()->board);
    (void)nd_idis_clock_save(&idis_metering()->objects.clock, eeprom, EEPROM_CLOCK);
    (void)nd_idis_energy_save(idis_metering()->objects.energy,
                              nd_pulse_store_port(&idis_storage()->energy_pulse_storage),
                              eeprom, EEPROM_ENERGY);
    (void)nd_ic_demand_save(idis_metering()->objects.demand, eeprom, EEPROM_DEMAND);
    (void)nd_ic_extended_save(idis_metering()->objects.max_demand, eeprom, EEPROM_MAX_DEMAND);
    (void)nd_ic_disconnect_save(nd_disconnect_snapshot_of(&idis_metering()->objects.disconnect), eeprom,
                                EEPROM_DISCONNECT);
    (void)nd_ic_relays_save(&idis_metering()->objects.load_control_1, eeprom,
                            EEPROM_RELAYS);
    (void)nd_idis_pq_save(nd_pq_state_of(&idis_metering()->objects.pq), eeprom, EEPROM_PQ);
    (void)nd_idis_power_save(nd_power_failure_state_of(&idis_metering()->objects.power_failure), eeprom, EEPROM_POWER);
    (void)nd_idis_calendar_save(&idis_metering()->objects.calendar, eeprom, EEPROM_CALENDAR);
    for (uint8_t index = 0; index < 3; index++) {
        (void)nd_idis_calendar_save(&idis_metering()->objects.calendar_extra[index], eeprom,
                                    EEPROM_CALENDAR_EXTRA + index * 2048u);
    }
    (void)nd_idis_mbus_save(&idis_metering()->objects.mbus, eeprom, EEPROM_MBUS);
    (void)nd_idis_push_save(&idis_metering()->objects.push, eeprom, EEPROM_PUSH);
    mcu_clear_watchdog();
    (void)nd_idis_single_action_save(&idis_metering()->objects.single_action, eeprom,
                                     EEPROM_SINGLE_ACTION);
    (void)nd_idis_monitor_save(&idis_metering()->objects.monitors, eeprom, EEPROM_MONITOR);
    (void)nd_idis_limiter_save(&idis_metering()->objects.limiter, eeprom, EEPROM_LIMITER);
    (void)nd_idis_image_save(&idis_metering()->objects.image, eeprom, EEPROM_IMAGE);
    (void)nd_idis_setup_save(&idis_metering()->objects.setup, eeprom, EEPROM_SETUP);
    mcu_clear_watchdog();
    (void)nd_idis_event_save(&idis_metering()->objects.event, eeprom, EEPROM_EVENT);
    mcu_clear_watchdog();
}

int save_energy_book(void *ctx)
{
    (void)ctx;
    mcu_clear_watchdog();
    /* A reset is not a pulse: fold it into a new base and reset the journal
     * before reporting success, or replay would resurrect the cleared bills. */
    int result = nd_idis_energy_commit(
        idis_metering()->objects.energy,
        nd_pulse_store_port(&idis_storage()->energy_pulse_storage),
        board_store_port(&idis_storage()->board), EEPROM_ENERGY);
    if (result == 0) {
        idis_metering()->energy_appends_pending = 0;
        nd_brownout_delta_init(&idis_storage()->brownout_delta);
    }
    mcu_clear_watchdog();
    return result;
}

void idis_app_save_critical_now(void)
{
    nd_store_t *eeprom = board_store_port(&idis_storage()->board);
    /* Power-off folds the accepted pulses that only the journal holds. With
     * none since the last commit, the base is already current. */
    if (idis_metering()->energy_appends_pending
        && nd_idis_energy_commit(
               idis_metering()->objects.energy,
               nd_pulse_store_port(&idis_storage()->energy_pulse_storage), eeprom,
               EEPROM_ENERGY) == 0) {
        idis_metering()->energy_appends_pending = 0;
        nd_brownout_delta_init(&idis_storage()->brownout_delta);
    }
    (void)nd_ic_demand_save(idis_metering()->objects.demand, eeprom, EEPROM_DEMAND);
    (void)nd_ic_extended_save(idis_metering()->objects.max_demand, eeprom, EEPROM_MAX_DEMAND);
    (void)nd_idis_event_save(&idis_metering()->objects.event, eeprom, EEPROM_EVENT);
    (void)nd_idis_power_save(nd_power_failure_state_of(&idis_metering()->objects.power_failure), eeprom, EEPROM_POWER);
    (void)nd_idis_clock_save(&idis_metering()->objects.clock, eeprom, EEPROM_CLOCK);
}
