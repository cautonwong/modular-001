#include "wiring_state.h"
#include "wiring_idis.h"

nd_app_core_t *idis_app_core(void)
{
    return &idis_power()->core;
}

void poll_gpio(void)
{
    int open = !nd_board_cover_closed();
    if (open && !idis_power()->cover_open) {
        (void)nd_idis_event_raise(&idis_metering()->objects.event, 40);
    }
    idis_power()->cover_open = open;

    int pressed = nd_board_key_pressed();
    if ((pressed && !idis_power()->key_down) || (board_key_event_take(&idis_storage()->board) && !idis_power()->key_down)) {
        idis_power()->backlight = !idis_power()->backlight;
        nd_board_backlight_set(idis_power()->backlight);
    }
    idis_power()->key_down = pressed;
}

void brownout_seed(void)
{
    uint8_t bytes[ND_BROWNOUT_DELTA_BYTES];
    nd_brownout_delta_t first;
    nd_brownout_delta_t second;
    const nd_brownout_delta_t *newest = NULL;

    nd_brownout_delta_init(&idis_storage()->brownout_delta);
    idis_storage()->brownout_op = NULL;
    idis_storage()->brownout_dev = board_eeprom(&idis_storage()->board);
    if (idis_storage()->brownout_dev != NULL
        && nd_eeprom_read(idis_storage()->brownout_dev, EEPROM_BROWNOUT_A, bytes,
                          sizeof(bytes)) == 0
        && nd_brownout_delta_decode(bytes, sizeof(bytes), &first) == 0
        && nd_eeprom_read(idis_storage()->brownout_dev, EEPROM_BROWNOUT_B, bytes,
                          sizeof(bytes)) == 0
        && nd_brownout_delta_decode(bytes, sizeof(bytes), &second) == 0) {
        newest = nd_brownout_delta_newest(&first, &second);
    } else if (idis_storage()->brownout_dev != NULL
               && nd_eeprom_read(idis_storage()->brownout_dev, EEPROM_BROWNOUT_A, bytes,
                                 sizeof(bytes)) == 0
               && nd_brownout_delta_decode(bytes, sizeof(bytes), &first) == 0) {
        newest = &first;
    } else if (idis_storage()->brownout_dev != NULL
               && nd_eeprom_read(idis_storage()->brownout_dev, EEPROM_BROWNOUT_B, bytes,
                                 sizeof(bytes)) == 0
               && nd_brownout_delta_decode(bytes, sizeof(bytes), &second)
                      == 0) {
        newest = &second;
    }
    idis_storage()->brownout_generation = newest != NULL ? newest->gen_seq : 0u;
}

int brownout_capture(void)
{
    uint32_t now_ms;
    uint32_t address;

    if (idis_storage()->brownout_op != NULL || idis_storage()->brownout_dev == NULL) {
        return 0;
    }
    idis_storage()->brownout_generation++;
    idis_storage()->brownout_delta.gen_seq = idis_storage()->brownout_generation;
    now_ms = app_core_now_ms(&idis_power()->core);
    idis_storage()->brownout_delta.power_ts_lo = now_ms;
    idis_storage()->brownout_delta.power_ts_hi = 0u;
    nd_brownout_delta_seal(&idis_storage()->brownout_delta);
    address = (idis_storage()->brownout_generation & 1u) != 0u ? EEPROM_BROWNOUT_A
                                                 : EEPROM_BROWNOUT_B;
    idis_storage()->brownout_op = nd_eeprom_write_start(
        idis_storage()->brownout_dev, &idis_storage()->brownout_storage, address,
        (const uint8_t *)&idis_storage()->brownout_delta, ND_BROWNOUT_DELTA_BYTES, now_ms);
    if (idis_storage()->brownout_op == NULL) {
        return 0;
    }
    (void)nd_power_fsm_hold(app_core_power(&idis_power()->core), ND_ACTIVE_STORAGE);
    return 1;
}

void brownout_step(void)
{
    nd_power_event_t event = {.kind = ND_POWER_EVENT_DELTA_COMMITTED};
    int result;

    if (idis_storage()->brownout_op == NULL) {
        return;
    }
    result = nd_eeprom_write_step(idis_storage()->brownout_dev, idis_storage()->brownout_op,
                                  app_core_now_ms(&idis_power()->core));
    if (result == 0) {
        return;
    }
    idis_storage()->brownout_op = NULL;
    (void)nd_power_fsm_release(app_core_power(&idis_power()->core), ND_ACTIVE_STORAGE);
    if (result > 0) {
        nd_brownout_delta_init(&idis_storage()->brownout_delta);
        (void)nd_power_fsm_dispatch(app_core_power(&idis_power()->core), &event,
                                    app_core_rings_empty(&idis_power()->core));
    }
}

void request_critical_save(void)
{
    if (idis_power()->core.critical_save != NULL) {
        (void)idis_power()->core.critical_save();
    }
}

void request_periodic_save(void)
{
    if (idis_power()->core.periodic_save != NULL) {
        idis_power()->core.periodic_save();
    }
}

int default_critical_save(void)
{
    idis_app_save_critical_now();
    return 0;
}

void default_periodic_save(void)
{
    idis_app_save_periodic_now();
}

void on_second(uint32_t seconds)
{
    mcu_clear_watchdog();
    uint8_t maintenance_byte;
    while (board_ir_read(&maintenance_byte)) {
        (void)nd_maintenance_feed(idis_comm()->maintenance, maintenance_byte,
                                  maintenance_release, &idis_metering()->objects);
    }
    /* One drain is the inter-byte timeout: a prefix left over from an
     * earlier cycle cannot be completed by later, unrelated bytes. */
    nd_maintenance_abort(idis_comm()->maintenance);
    nd_dlms_datetime_t dlms;
    clock_read(NULL, &dlms);
    nd_datetime_t now = datetime_from_dlms(&dlms);
    nd_clock_value_t clock = {.time = now, .day_of_week = 0};

    int failed = ac_power_off_monitor() != 0u;
    int was_failed = nd_power_fsm_state(app_core_power(&idis_power()->core)) != ND_POWER_RUN_FULL;
    if (failed != was_failed) {
        nd_power_event_t event = {
            .kind = failed ? ND_POWER_EVENT_AC_LOST
                           : ND_POWER_EVENT_AC_RESTORED,
            .value = 0u,
        };
        (void)nd_power_fsm_dispatch(app_core_power(&idis_power()->core), &event,
                                    app_core_rings_empty(&idis_power()->core));
    }
    if (failed && !was_failed) {
        (void)nd_power_failure_off(nd_power_failure_state_of(&idis_metering()->objects.power_failure), &now);
        (void)nd_idis_event_raise(&idis_metering()->objects.event, 1);
        request_critical_save();
    } else if (!failed && was_failed) {
        (void)nd_power_failure_on(nd_power_failure_state_of(&idis_metering()->objects.power_failure), &now);
        (void)nd_idis_event_raise(&idis_metering()->objects.event, 2);
        request_critical_save();
    }

    accumulate_energy();
    accumulate_demand();

    (void)nd_idis_average_on_second(&idis_metering()->objects.average);
    (void)nd_idis_pq_on_second(nd_pq_state_of(&idis_metering()->objects.pq), &idis_metering()->measurement,
                               &idis_metering()->objects.event, &now);
    (void)nd_idis_calendar_tick(&idis_metering()->objects.calendar, &now);
    for (uint8_t index = 0; index < 3; index++) {
        (void)nd_idis_calendar_tick(&idis_metering()->objects.calendar_extra[index], &now);
    }
    const nd_idis_calendar_state_t *calendars[4] = {
        &idis_metering()->objects.calendar, &idis_metering()->objects.calendar_extra[0],
        &idis_metering()->objects.calendar_extra[1], &idis_metering()->objects.calendar_extra[2],
    };
    (void)nd_idis_scheduler_on_second_multi(
        &idis_metering()->objects.scheduler, calendars, 4, &idis_metering()->objects.scripts,
        idis_comm()->port, 1, &now);
    (void)nd_push_on_second(idis_metering()->objects.push.state, &now);
    (void)nd_idis_single_action_on_second(&idis_metering()->objects.single_action,
                                          idis_comm()->port, &idis_metering()->objects.scripts,
                                          1, &now);
    (void)nd_idis_monitor_on_second(&idis_metering()->objects.monitors, idis_comm()->port,
                                    &idis_metering()->objects.scripts, 1);
    (void)nd_idis_limiter_on_second(&idis_metering()->objects.limiter, idis_comm()->port,
                                    &idis_metering()->objects.scripts, 1);
    for (uint8_t channel = 1; channel <= ND_MBUS_CHANNELS; channel++) {
        (void)nd_idis_mbus_on_second(&idis_metering()->objects.mbus, channel);
    }
    (void)nd_idis_profiles_on_second(&idis_metering()->objects.profiles, idis_comm()->port,
                                     16, &clock);

    nd_disconnect_snapshot_view_t disconnect_view;
    nd_disconnect_snapshot_get(
        nd_disconnect_snapshot_of(&idis_metering()->objects.disconnect),
        &disconnect_view);
    int connected =
        disconnect_view.control_state == ND_DISCONNECT_CONNECTED;
    if (connected != idis_power()->relay_connected) {
        board_relay_apply(connected);
        idis_power()->relay_connected = connected;
        idis_power()->relay_feedback = ND_RELAY_FEEDBACK_WAIT;
        idis_power()->relay_feedback_seconds = 0;
    }
    if (idis_power()->relay_feedback == ND_RELAY_FEEDBACK_WAIT) {
        idis_power()->relay_feedback_seconds++;
        if (idis_power()->relay_feedback_seconds >= 2u) {
            int actual = nd_board_relay_is_off() ? 0 : 1;
            if (actual != idis_power()->relay_connected) {
                (void)nd_idis_event_raise(&idis_metering()->objects.event, 68);
            }
            idis_power()->relay_feedback = ND_RELAY_FEEDBACK_IDLE;
        }
    }

    poll_gpio();
    if (seconds % 60u == 0u) {
        poll_adc();
    }
    if (seconds - idis_storage()->last_save >= EEPROM_PERIOD) {
        idis_storage()->last_save = seconds;
        request_periodic_save();
    }
    if (idis_metering()->energy_commit_pending
        && nd_idis_energy_commit(
               idis_metering()->objects.energy,
               nd_pulse_store_port(&idis_storage()->energy_pulse_storage),
               board_store_port(&idis_storage()->board), EEPROM_ENERGY) == 0) {
        idis_metering()->energy_commit_pending = 0;
        idis_metering()->energy_appends_pending = 0;
    }
}

int idis_app_init(void)
{
    idis_power()->relay_connected = -1;
    app_core_init(&idis_power()->core);
    board_bind(&idis_storage()->board);
    mcu_clear_watchdog();

    nd_board_relay_led_set(1);
    board_gpio_init(&idis_storage()->board);
    nd_board_relay_feedback_input_enable();
    nd_board_cover_input_enable();
    nd_board_key_input_enable();
    board_store_init(&idis_storage()->board);
    board_flash_init(&idis_storage()->board);
    brownout_seed();
    app_core_set_brownout_capture(&idis_power()->core, brownout_capture);
    nd_idis_calibration_status_t calibration =
        board_measurement_init(&idis_storage()->board, &idis_metering()->measurement_calibration);
    board_uart_init(&idis_storage()->board);
    rtc_init();
    if (init_objects(calibration) != 0) {
        return -1;
    }
    mcu_clear_watchdog();
    app_core_set_save_hooks(&idis_power()->core, default_critical_save,
                            default_periodic_save);
    return 0;
}

void idis_app_poll(void)
{
    (void)app_poll_once(&idis_power()->core);
    brownout_step();
}

void idis_app_second_step(void)
{
    uint32_t seconds = idis_runtime_uptime_seconds();
    if (seconds == idis_power()->last_second) {
        return;
    }
    idis_power()->last_second = seconds;
    on_second(seconds);
}

