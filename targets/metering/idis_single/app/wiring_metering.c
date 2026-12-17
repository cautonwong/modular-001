#include "wiring_state.h"
#include "wiring_idis.h"

void set_product_identity(void)
{
    static const uint8_t ldn[] = "HXE1040000000001";
    static const uint8_t device_id[] = "00000001";
    static const uint8_t server_title[8] = {
        'H', 'X', 'E', 0x68, 0x00, 0x00, 0x00, 0x01,
    };
    idis_metering()->objects.ldn_len = sizeof(ldn) - 1;
    memcpy(idis_metering()->objects.ldn, ldn, idis_metering()->objects.ldn_len);
    idis_metering()->objects.device_id_len[0] = sizeof(device_id) - 1;
    memcpy(idis_metering()->objects.device_id[0], device_id, idis_metering()->objects.device_id_len[0]);
    memcpy(idis_metering()->objects.association.security.server_title, server_title,
           sizeof(server_title));
    memcpy(idis_metering()->objects.association.consumer.server_title, server_title,
           sizeof(server_title));
}

int init_objects(nd_idis_calibration_status_t calibration)
{
    memset(&idis_metering()->objects, 0, sizeof(idis_metering()->objects));

    idis_comm()->clock_port = (nd_clock_port_t){
        .ctx = NULL,
        .read = clock_read,
        .write = clock_write,
    };
    idis_metering()->measurement_ctx = (board_measurement_ctx_t){
        .calibration = &idis_metering()->measurement_calibration,
        .state = &idis_storage()->board,
    };
    idis_metering()->measurement = (nd_measurement_port_t){
        .ctx = &idis_metering()->measurement_ctx,
        .read = board_measurement_read,
    };

    nd_idis_clock_init(&idis_metering()->objects.clock, &idis_comm()->clock_port);
    idis_metering()->objects.energy = nd_energy_set_init(
        &idis_metering()->objects.energy_storage, 2000);
    nd_idis_average_init(&idis_metering()->objects.average, &idis_metering()->measurement);
    nd_pq_config_t pq_config = {
        .voltage_sag = 2000,
        .voltage_swell = 2500,
        .frequency_min = 4900,
        .frequency_max = 5100,
        .unbalance_permille = 50,
        .debounce_seconds = 1,
        .phase_count = 3,
    };
    nd_idis_pq_init(nd_pq_state_of(&idis_metering()->objects.pq), &pq_config);
    nd_power_failure_init(nd_power_failure_state_of(&idis_metering()->objects.power_failure), 60);

    for (uint8_t group = 0; group < ND_IDIS_DEMAND_MAX; group++) {
        idis_metering()->objects.demand[group].current.period_seconds = 900;
        idis_metering()->objects.demand[group].current.periods = 15;
    }
    for (uint8_t group = 0; group < ND_IDIS_DEMAND_MAX; group++) {
        idis_metering()->objects.demand_acc[group] = (nd_idis_demand_acc_t){0};
    }

    nd_disconnect_init(nd_disconnect_snapshot_of(&idis_metering()->objects.disconnect), 2, NULL);
    nd_disconnect_init(nd_disconnect_snapshot_of(&idis_metering()->objects.load_control_1), 2, NULL);
    nd_disconnect_init(nd_disconnect_snapshot_of(&idis_metering()->objects.load_control_2), 2, NULL);
    for (uint8_t relay = 0; relay < 4; relay++) {
        nd_disconnect_init(nd_disconnect_snapshot_of(&idis_metering()->objects.mbus_disconnect[relay]), 2, NULL);
    }

    nd_ic_register_activation_init(&idis_metering()->objects.activation);
    nd_ic_function_control_init(&idis_metering()->objects.functions);
    nd_idis_push_init(&idis_metering()->objects.push);
    nd_idis_mbus_init(&idis_metering()->objects.mbus);
    nd_idis_calendar_init(&idis_metering()->objects.calendar);
    nd_idis_calendar_apply_defaults(&idis_metering()->objects.calendar, &ND_OBIS_SCRIPT_TARIFF, 1);
    for (uint8_t index = 0; index < 3; index++) {
        nd_idis_calendar_init(&idis_metering()->objects.calendar_extra[index]);
    }

    nd_idis_script_init(&idis_metering()->objects.scripts);
    nd_idis_single_action_init(&idis_metering()->objects.single_action);
    nd_idis_monitors_init(&idis_metering()->objects.monitors);
    nd_idis_limiter_init(&idis_metering()->objects.limiter);
    nd_idis_image_init(&idis_metering()->objects.image);
    nd_idis_setup_init(&idis_metering()->objects.setup);
    nd_idis_association_init(&idis_metering()->objects.association);
    set_product_identity();
    idis_metering()->objects.access_enforced = 1;
    nd_idis_scheduler_init(&idis_metering()->objects.scheduler);

    nd_idis_event_init(&idis_metering()->objects.event, nd_idis_event_rules,
                       (uint16_t)nd_idis_event_rule_count);

    nd_profile_watchdog_t profile_watchdog = {
        .ctx = NULL,
        .feed = profile_watchdog_feed,
    };
    /* Fail closed on a pre-v4 image: keep it, hold appends, and let the bench
     * reset/migration discard it. See docs/design/record-retrieval.md.
     * A device error instead stops the boot: running with zero profiles
     * leaves every class-7 object undefined, and the watchdog restarts the
     * scan after main returns. */
    if (nd_idis_profile_table_boot(&idis_metering()->objects.profiles, board_flash_port(&idis_storage()->board),
                                   &idis_comm()->clock_port,
                                   &profile_watchdog) != 0) {
        return -1;
    }
    mcu_clear_watchdog();

    idis_comm()->port = &idis_metering()->objects;
    idis_comm()->maintenance =
        nd_maintenance_init(&idis_comm()->maintenance_storage);
    nd_idis_profiles_bind_port(&idis_metering()->objects.profiles, idis_comm()->port);
    nd_idis_script_bind_port(&idis_metering()->objects.scripts, idis_comm()->port);
    nd_idis_script_bind_store(&idis_metering()->objects.scripts, board_store_port(&idis_storage()->board),
                              EEPROM_SCRIPT);
    nd_idis_image_bind_store(&idis_metering()->objects.image, board_flash_port(&idis_storage()->board), FLASH_IMAGE);

    idis_metering()->objects.reg.clock = &idis_metering()->objects.clock;
    idis_metering()->objects.reg.energy = idis_metering()->objects.energy;
    idis_metering()->objects.reg.save_energy = save_energy_book;
    idis_metering()->objects.reg.measurement = &idis_metering()->measurement;
#ifndef IDIS_PHASES
#define IDIS_PHASES 1
#endif
    idis_metering()->objects.reg.phases = IDIS_PHASES;
    idis_metering()->objects.reg.average = &idis_metering()->objects.average;
    idis_metering()->objects.reg.pq = nd_pq_state_of(&idis_metering()->objects.pq);
    idis_metering()->objects.reg.power = nd_power_failure_state_of(&idis_metering()->objects.power_failure);

    nd_idis_event_bind_log(
        &idis_metering()->objects.event,
        nd_idis_profiles_find(&idis_metering()->objects.profiles, &ND_OBIS_STANDARD_EVENT_LOG),
        idis_comm()->port, &idis_comm()->clock_port, 16);
    nd_idis_event_bind_category_log(
        &idis_metering()->objects.event, ND_IDIS_EVENT_LOG_FRAUD,
        nd_idis_profiles_find(&idis_metering()->objects.profiles, &ND_OBIS_FRAUD_LOG));
    nd_idis_event_bind_category_log(
        &idis_metering()->objects.event, ND_IDIS_EVENT_LOG_DISCONNECTOR,
        nd_idis_profiles_find(&idis_metering()->objects.profiles,
                              &ND_OBIS_DISCONNECTOR_LOG));
    nd_idis_event_bind_category_log(
        &idis_metering()->objects.event, ND_IDIS_EVENT_LOG_MBUS,
        nd_idis_profiles_find(&idis_metering()->objects.profiles, &ND_OBIS_MBUS_EVENT_LOG));
    nd_idis_event_bind_category_log(
        &idis_metering()->objects.event, ND_IDIS_EVENT_LOG_PQ,
        nd_idis_profiles_find(&idis_metering()->objects.profiles, &ND_OBIS_PQ_LOG));
    nd_idis_event_bind_category_log(
        &idis_metering()->objects.event, ND_IDIS_EVENT_LOG_COMMUNICATION,
        nd_idis_profiles_find(&idis_metering()->objects.profiles, &ND_OBIS_COMM_LOG));
    nd_idis_event_bind_category_log(
        &idis_metering()->objects.event, ND_IDIS_EVENT_LOG_POWER_FAILURE,
        nd_idis_profiles_find(&idis_metering()->objects.profiles, &ND_OBIS_POWER_FAILURE_LOG));
    nd_idis_event_bind_profiles(&idis_metering()->objects.event, &idis_metering()->objects.profiles);

    if (energy_pulse_store_init() != 0 || load_persisted() != 0) {
        return -1;
    }
    nd_idis_single_action_apply_defaults(&idis_metering()->objects.single_action);
    nd_dlms_datetime_t boot_clock;
    if (clock_read(NULL, &boot_clock) != 0
        || (boot_clock.status & 0x01) != 0) {
        /* IDIS default tariff: script 1 when the clock is invalid. */
        (void)nd_idis_script_execute(&idis_metering()->objects.scripts, idis_comm()->port, 1,
                                     &ND_OBIS_SCRIPT_TARIFF, 1);
    }
    /* Event 12: a retained pre-v4 image or an interrupted release holds every
     * profile store, so the operator can see why no profile grows. */
    if (nd_idis_profiles_legacy_held(&idis_metering()->objects.profiles)) {
        (void)nd_idis_event_raise(&idis_metering()->objects.event, 12);
    }
    uint16_t calibration_event =
        nd_idis_calibration_fault_event(calibration);
    if (calibration_event != 0) {
        (void)nd_idis_event_raise(&idis_metering()->objects.event, calibration_event);
    }
    return 0;
}

void poll_adc(void)
{
    int32_t battery = 0;
    if (board_adc_read(ND_ADC_CHANNEL_BATTERY, &battery) != 0) {
        return;
    }
    if (battery < 25000 && !idis_power()->battery_low) {
        idis_power()->battery_low = 1;
        (void)nd_idis_event_raise(&idis_metering()->objects.event, 8);
    } else if (battery >= 25000) {
        idis_power()->battery_low = 0;
    }
}

void accumulate_energy(void)
{
    nd_measurement_value_t power;
    if (board_measurement_read(&idis_metering()->measurement_ctx,
                               ND_MEASURE_ACTIVE_POWER, 0, &power) != 0) {
        return;
    }
    uint32_t pulses = nd_idis_energy_pulses(
        &idis_metering()->energy_pulse_fraction, power.value,
        nd_energy_set_meter_const(idis_metering()->objects.energy));
    if (pulses > 0) {
        nd_energy_direction_t direction =
            power.value < 0 ? ND_ENERGY_REVERSE : ND_ENERGY_FORWARD;
        uint8_t tariff =
            nd_ic_register_activation_tariff(&idis_metering()->objects.activation);
        nd_pulse_store_t *store =
            nd_pulse_store_port(&idis_storage()->energy_pulse_storage);
        uint32_t generation = nd_pulse_store_journal_generation(store);
        idis_metering()->energy_appends_pending = 1;
        for (uint32_t pulse = 0; pulse < pulses; pulse++) {
            /* Each append programs flash, and FULL commits before retrying. */
            mcu_clear_watchdog();
            int result = nd_idis_energy_pulse(idis_metering()->objects.energy,
                                              store, direction, tariff);
            uint32_t next_generation =
                nd_pulse_store_journal_generation(store);
            if (next_generation != generation) {
                /* A FULL commit folded the earlier pulses into a new base. */
                nd_brownout_delta_init(&idis_storage()->brownout_delta);
                generation = next_generation;
            }
            if (result != 0) {
                idis_metering()->energy_commit_pending = 1;
            } else {
                brownout_count_pulse(direction, tariff);
            }
        }
    }
}

void accumulate_demand(void)
{
    static const nd_measure_quantity_t quantities[ND_IDIS_DEMAND_MAX] = {
        ND_MEASURE_ACTIVE_POWER,          ND_MEASURE_ACTIVE_POWER_EXPORT,
        ND_MEASURE_REACTIVE_POWER_IMPORT, ND_MEASURE_REACTIVE_POWER_EXPORT,
        ND_MEASURE_APPARENT_POWER_IMPORT, ND_MEASURE_APPARENT_POWER_EXPORT,
    };
    for (uint8_t group = 0; group < ND_IDIS_DEMAND_MAX; group++) {
        nd_measurement_value_t power;
        if (board_measurement_read(&idis_metering()->measurement_ctx,
                                   quantities[group], 0, &power) == 0) {
            nd_idis_demand_accumulate(&idis_metering()->objects.demand_acc[group],
                                      (int32_t)power.value);
        }
    }
}

uint16_t brownout_count_add(uint16_t current, uint32_t add)
{
    uint32_t sum = (uint32_t)current + add;

    return (uint16_t)(sum > 0xFFFFu ? 0xFFFFu : sum);
}

void brownout_count_pulse(nd_energy_direction_t direction,
                                 uint8_t tariff)
{
    uint8_t slot = nd_energy_pulse_tariff(tariff);

    if (slot >= ND_BROWNOUT_PULSE_SLOTS) {
        return;
    }
    if (direction == ND_ENERGY_REVERSE) {
        idis_storage()->brownout_delta.rev_pulses[slot] =
            brownout_count_add(idis_storage()->brownout_delta.rev_pulses[slot], 1u);
    } else {
        idis_storage()->brownout_delta.fwd_pulses[slot] =
            brownout_count_add(idis_storage()->brownout_delta.fwd_pulses[slot], 1u);
    }
}
