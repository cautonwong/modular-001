/* Purpose: exercise the IDIS power-loss runtime state machine and the brownout
 * delta recovery/dedupe path: AC-loss trigger ordering, delta snapshot, deferred
 * critical save, commit success/failure unlock, and boot reconciliation against
 * the durable pulse journal. */
#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "components/profiles/idis_pack3/cosem/nd_idis_energy_store.h"
#include "components/storage/engine/block.h"
#include "components/storage/engine/pulse_store.h"
#include "domains/common/brownout_delta.h"
#include "domains/metering/pulse_lane.h"
#include "targets/metering/idis_single/app/wiring_idis.h"
#include "targets/metering/idis_single/app/wiring_state.h"

#define JOURNAL_BYTES 4096u
#define BASE_BYTES 1024u
#define STORE_MEMORY_BYTES (JOURNAL_BYTES + 2u * BASE_BYTES)
#define PULSE_RAW_UNITS 5

static uint32_t raw_counter;
static uint8_t eeprom_a[ND_BROWNOUT_DELTA_BYTES];
static uint8_t eeprom_b[ND_BROWNOUT_DELTA_BYTES];
static uint8_t last_write[ND_BROWNOUT_DELTA_BYTES];
static uint32_t last_write_addr;
static uint16_t last_write_len;
static uint64_t fake_eeprom;
static uint8_t memory[STORE_MEMORY_BYTES];

static int ac_failed;
static int accumulate_pulses;
static int accumulate_calls;
static int demand_calls;
static int tail_calls;
static int critical_calls;
static int periodic_calls;
static int write_start_calls;
static int write_start_ok;
static int step_result;
static int step_calls;
static char order[32];
static size_t order_len;

static void note(char tag)
{
    if (order_len + 1u < sizeof(order)) {
        order[order_len++] = tag;
    }
}

uint32_t nd_v85xxp_lptim_raw(void)
{
    return raw_counter;
}

int nd_v85xxp_lptim_is_lse(void)
{
    return 1;
}

uint8_t ac_power_off_monitor(void)
{
    note('A');
    return ac_failed ? 1u : 0u;
}

uint16_t brownout_count_add(uint16_t current, uint32_t add)
{
    uint32_t sum = (uint32_t)current + add;

    return (uint16_t)(sum > 0xFFFFu ? 0xFFFFu : sum);
}

void brownout_count_pulse(nd_energy_direction_t direction, uint8_t tariff)
{
    uint8_t slot = nd_energy_pulse_tariff(tariff);

    if (slot >= ND_BROWNOUT_PULSE_SLOTS) {
        return;
    }
    if (direction == ND_ENERGY_REVERSE) {
        g_idis_storage_state.brownout_delta.rev_pulses[slot] =
            brownout_count_add(g_idis_storage_state.brownout_delta.rev_pulses[slot],
                               1u);
    } else {
        g_idis_storage_state.brownout_delta.fwd_pulses[slot] =
            brownout_count_add(g_idis_storage_state.brownout_delta.fwd_pulses[slot],
                               1u);
    }
}

void accumulate_energy(void)
{
    note('E');
    accumulate_calls++;
    if (accumulate_pulses) {
        brownout_count_pulse(ND_ENERGY_FORWARD, 1u);
    }
}

void accumulate_demand(void)
{
    demand_calls++;
}

void poll_adc(void)
{
    tail_calls++;
}

void mcu_clear_watchdog(void) {}

void rtc_init(void) {}

int init_objects(nd_idis_calibration_status_t calibration)
{
    (void)calibration;
    return 0;
}

int maintenance_release(void *ctx, uint32_t confirmation)
{
    (void)ctx;
    (void)confirmation;
    return 0;
}

int clock_read(void *ctx, nd_dlms_datetime_t *now)
{
    (void)ctx;
    if (now != NULL) {
        *now = (nd_dlms_datetime_t){0};
        now->year = 2026;
        now->month = 1;
        now->day = 1;
        now->hour = 0;
        now->minute = 0;
        now->second = 0;
    }
    return 0;
}

nd_datetime_t datetime_from_dlms(const nd_dlms_datetime_t *now)
{
    return (nd_datetime_t){
        .second = now->second,
        .minute = now->minute,
        .hour = now->hour,
        .day = now->day,
        .month = now->month,
        .year = now->year,
    };
}

uint32_t idis_runtime_uptime_seconds(void)
{
    return 0;
}

void idis_app_save_critical_now(void) {}

void idis_app_save_periodic_now(void) {}

static int test_critical_save(void)
{
    note('C');
    critical_calls++;
    return 0;
}

static void test_periodic_save(void)
{
    periodic_calls++;
}

void board_bind(nd_idis_board_state_t *state) { (void)state; }
nd_store_t *board_store_port(nd_idis_board_state_t *state) { (void)state; return NULL; }
nd_store_t *board_flash_port(nd_idis_board_state_t *state) { (void)state; return NULL; }
void board_store_init(nd_idis_board_state_t *state) { (void)state; }
void board_flash_init(nd_idis_board_state_t *state) { (void)state; }
void board_uart_init(nd_idis_board_state_t *state) { (void)state; }
int board_ir_read(uint8_t *byte) { if (byte != NULL) { *byte = 0; } return 0; }
void board_gpio_init(nd_idis_board_state_t *state) { (void)state; }
int board_key_event_take(nd_idis_board_state_t *state) { (void)state; return 0; }
int board_rtc_read(nd_dlms_datetime_t *now) { (void)now; return -1; }

nd_idis_calibration_status_t
board_measurement_init(nd_idis_board_state_t *state,
                       board_measurement_calibration_t *calibration)
{
    (void)state;
    (void)calibration;
    return ND_IDIS_CALIBRATION_NONE;
}

int board_measurement_read(void *ctx, nd_measure_quantity_t quantity,
                           uint8_t phase, nd_measurement_value_t *out)
{
    (void)ctx;
    (void)quantity;
    (void)phase;
    (void)out;
    return -1;
}

int board_adc_read(uint8_t channel, int32_t *value)
{
    (void)channel;
    (void)value;
    return -1;
}

void board_relay_apply(int connected) { (void)connected; }

nd_eeprom_t *board_eeprom(struct nd_idis_board_state *state)
{
    (void)state;
    return (nd_eeprom_t *)(void *)&fake_eeprom;
}

void nd_board_backlight_set(int on) { (void)on; }
void nd_board_plc_event_set(int on) { (void)on; }
void nd_board_relay_led_set(int on) { (void)on; }
void nd_board_relay_feedback_input_enable(void) {}
int nd_board_relay_is_off(void) { return 0; }
void nd_board_cover_input_enable(void) {}
int nd_board_cover_closed(void) { note('T'); tail_calls++; return 1; }
void nd_board_key_input_enable(void) {}
int nd_board_key_released(void) { return 1; }
int nd_board_key_pressed(void) { return 0; }

int nd_eeprom_read(nd_eeprom_t *dev, uint32_t addr, uint8_t *buf, uint16_t len)
{
    (void)dev;
    if (len != ND_BROWNOUT_DELTA_BYTES) {
        return -1;
    }
    if (addr == 0xF000u) {
        memcpy(buf, eeprom_a, len);
        return 0;
    }
    if (addr == 0xF080u) {
        memcpy(buf, eeprom_b, len);
        return 0;
    }
    return -1;
}

nd_eeprom_async_t *nd_eeprom_write_start(nd_eeprom_t *dev,
                                         nd_eeprom_async_storage_t *storage,
                                         uint32_t addr, const uint8_t *buf,
                                         uint16_t len, uint32_t now_ms)
{
    (void)dev;
    (void)now_ms;
    note('S');
    write_start_calls++;
    last_write_addr = addr;
    last_write_len = len;
    if (len <= sizeof(last_write)) {
        memcpy(last_write, buf, len);
    }
    return write_start_ok ? (nd_eeprom_async_t *)(void *)storage : NULL;
}

int nd_eeprom_write_step(nd_eeprom_t *dev, nd_eeprom_async_t *op,
                         uint32_t now_ms)
{
    (void)dev;
    (void)op;
    (void)now_ms;
    step_calls++;
    return step_result;
}

static int memory_read(void *ctx, uint32_t offset, uint8_t *buffer,
                       size_t length)
{
    (void)ctx;
    if (offset > sizeof(memory) || length > sizeof(memory) - offset) {
        return -1;
    }
    memcpy(buffer, memory + offset, length);
    return 0;
}

static int memory_program(void *ctx, uint32_t offset, const uint8_t *buffer,
                          size_t length)
{
    (void)ctx;
    if (offset > sizeof(memory) || length > sizeof(memory) - offset) {
        return -1;
    }
    memcpy(memory + offset, buffer, length);
    return 0;
}

static int memory_erase(void *ctx, uint32_t offset, uint32_t length)
{
    (void)ctx;
    if (offset > sizeof(memory) || length > sizeof(memory) - offset) {
        return -1;
    }
    memset(memory + offset, 0xFF, length);
    return 0;
}

static nd_block_ops_t block_ops = {
    .ctx = NULL,
    .read = memory_read,
    .program = memory_program,
    .erase = memory_erase,
    .size = STORE_MEMORY_BYTES,
    .erase_unit = 1u,
};

static nd_pulse_store_config_t store_config = {
    .block = &block_ops,
    .journal_offset = 0u,
    .journal_bytes = JOURNAL_BYTES,
    .base_offset = { JOURNAL_BYTES, JOURNAL_BYTES + BASE_BYTES },
    .base_capacity = BASE_BYTES,
    .granularity = 1u,
};

static void reset_state(void)
{
    memset(&g_idis_comm_state, 0, sizeof(g_idis_comm_state));
    memset(&g_idis_metering_state, 0, sizeof(g_idis_metering_state));
    memset(&g_idis_storage_state, 0, sizeof(g_idis_storage_state));
    memset(&g_idis_power_state, 0, sizeof(g_idis_power_state));
    app_core_init(&g_idis_power_state.core);
    app_core_set_brownout_capture(&g_idis_power_state.core, brownout_capture);
    app_core_set_save_hooks(&g_idis_power_state.core, test_critical_save,
                            test_periodic_save);
    nd_brownout_delta_init(&g_idis_storage_state.brownout_delta);
    nd_brownout_delta_init(&g_idis_storage_state.brownout_commit);
    g_idis_storage_state.brownout_dev = board_eeprom(NULL);
    memset(eeprom_a, 0xFF, sizeof(eeprom_a));
    memset(eeprom_b, 0xFF, sizeof(eeprom_b));
    memset(last_write, 0, sizeof(last_write));
    memset(memory, 0xFF, sizeof(memory));
    memset(order, 0, sizeof(order));
}

static void setup_energy_store(void)
{
    nd_pulse_store_t *store;

    TEST_ASSERT_EQUAL_INT(0, nd_pulse_store_init(
                                 &g_idis_storage_state.energy_pulse_storage,
                                 &store_config));
    store = nd_pulse_store_port(&g_idis_storage_state.energy_pulse_storage);
    TEST_ASSERT_NOT_NULL(store);
    g_idis_metering_state.objects.energy = nd_energy_set_of(
        &g_idis_metering_state.objects.energy_storage);
    nd_energy_set_init(&g_idis_metering_state.objects.energy_storage, 2000u);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_load(
                                 g_idis_metering_state.objects.energy, store,
                                 NULL, 0u));
}

static void append_pulses(uint32_t count)
{
    nd_pulse_store_t *store =
        nd_pulse_store_port(&g_idis_storage_state.energy_pulse_storage);

    for (uint32_t pulse = 0; pulse < count; pulse++) {
        TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_pulse(
                                     g_idis_metering_state.objects.energy,
                                     store, ND_ENERGY_FORWARD, 1u));
    }
}

static int64_t read_import_pulses(void)
{
    return nd_energy_set_read_raw(g_idis_metering_state.objects.energy,
                                  ND_ENERGY_CHANNEL_ACTIVE_IMPORT, 1u);
}

static void install_delta(const nd_brownout_delta_t *delta, int slot_b)
{
    uint8_t *target = slot_b ? eeprom_b : eeprom_a;

    memcpy(target, delta, ND_BROWNOUT_DELTA_BYTES);
}

void setUp(void)
{
    raw_counter = 0u;
    ac_failed = 0;
    accumulate_pulses = 0;
    accumulate_calls = 0;
    demand_calls = 0;
    tail_calls = 0;
    critical_calls = 0;
    periodic_calls = 0;
    write_start_calls = 0;
    write_start_ok = 1;
    step_result = 1;
    step_calls = 0;
    order_len = 0u;
    reset_state();
}

void tearDown(void) {}

static void trigger_ac_loss(void)
{
    ac_failed = 1;
    on_second(1u);
}

static void test_ac_loss_drains_energy_posts_event_and_skips_tail(void)
{
    accumulate_pulses = 1;
    g_idis_storage_state.brownout_delta.fwd_pulses[1] = 7u;

    trigger_ac_loss();

    TEST_ASSERT_EQUAL_INT(1, accumulate_calls);
    TEST_ASSERT_EQUAL_INT(1, demand_calls);
    TEST_ASSERT_EQUAL_INT(0, tail_calls);
    TEST_ASSERT_EQUAL_INT(0, critical_calls);
    TEST_ASSERT_EQUAL_INT(0, write_start_calls);
    TEST_ASSERT_EQUAL_UINT16(8u, g_idis_storage_state.brownout_delta.fwd_pulses[1]);
    TEST_ASSERT_EQUAL_UINT8(1u, g_idis_power_state.critical_save_deferred);
    TEST_ASSERT_EQUAL_UINT8(1u, g_idis_power_state.brownout_event_pending);
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_LOW_POWER,
                          nd_power_fsm_state(app_core_power(&g_idis_power_state.core)));
    /* Energy drain precedes the AC poll; the tail is not reached. */
    TEST_ASSERT_EQUAL_INT(0, memcmp(order, "EA", 2u));
}

static void test_ac_loss_next_seconds_skip_drain_and_tail(void)
{
    accumulate_pulses = 1;
    trigger_ac_loss();
    TEST_ASSERT_EQUAL_INT(1, accumulate_calls);
    TEST_ASSERT_EQUAL_INT(1, demand_calls);
    TEST_ASSERT_EQUAL_INT(0, tail_calls);

    /* The FSM left RUN_FULL and the brownout event is pending; a later
     * on_second must poll AC only, with no energy drain (and no FULL commit
     * hazard) and no profile/calendar tail. */
    on_second(2u);
    TEST_ASSERT_EQUAL_INT(1, accumulate_calls);
    TEST_ASSERT_EQUAL_INT(1, demand_calls);
    TEST_ASSERT_EQUAL_INT(0, tail_calls);
    TEST_ASSERT_EQUAL_UINT8(1u, g_idis_power_state.brownout_event_pending);
}

static void test_clock_fault_ahead_does_not_flush_critical_save_early(void)
{
    nd_brownout_delta_t recorded;

    g_idis_storage_state.brownout_delta.fwd_pulses[1] = 5u;
    TEST_ASSERT_EQUAL_INT(0, app_core_post_from_isr(
                                 &g_idis_power_state.core, EVT_CLOCK_FAULT,
                                 ND_WAKE_CLOCK_FAULT));
    trigger_ac_loss();
    TEST_ASSERT_EQUAL_UINT8(1u, g_idis_power_state.brownout_event_pending);

    /* First poll consumes only EVT_CLOCK_FAULT; the deferred save must wait. */
    step_result = 0;
    idis_app_poll();
    TEST_ASSERT_EQUAL_INT(0, critical_calls);
    TEST_ASSERT_EQUAL_INT(0, write_start_calls);
    TEST_ASSERT_EQUAL_UINT8(1u, g_idis_power_state.brownout_event_pending);

    /* Second poll handles EVT_BROWNOUT, snapshots the delta and starts the write. */
    idis_app_poll();
    TEST_ASSERT_EQUAL_INT(1, write_start_calls);
    TEST_ASSERT_EQUAL_INT(0, critical_calls);
    TEST_ASSERT_EQUAL_UINT8(0u, g_idis_power_state.brownout_event_pending);
    TEST_ASSERT_NOT_NULL(g_idis_storage_state.brownout_op);
    TEST_ASSERT_EQUAL_INT(1, nd_power_fsm_active(
                                 app_core_power(&g_idis_power_state.core),
                                 ND_ACTIVE_STORAGE));
    TEST_ASSERT_EQUAL_INT(0, nd_brownout_delta_decode(
                                 last_write, last_write_len, &recorded));
    TEST_ASSERT_EQUAL_UINT16(5u, recorded.fwd_pulses[1]);

    /* Live mutation while the async write is in flight must not leak into it. */
    g_idis_storage_state.brownout_delta.fwd_pulses[1] = 99u;
    step_result = 1;
    idis_app_poll();
    TEST_ASSERT_EQUAL_INT(1, critical_calls);
    TEST_ASSERT_NULL(g_idis_storage_state.brownout_op);
    TEST_ASSERT_EQUAL_INT(0, nd_power_fsm_active(
                                 app_core_power(&g_idis_power_state.core),
                                 ND_ACTIVE_STORAGE));
    TEST_ASSERT_EQUAL_INT(0, nd_brownout_delta_decode(
                                 last_write, last_write_len, &recorded));
    TEST_ASSERT_EQUAL_UINT16(5u, recorded.fwd_pulses[1]);
    /* Snapshot write starts before the deferred critical save. */
    char *save_pos = strchr(order, 'C');
    char *write_pos = strchr(order, 'S');
    TEST_ASSERT_NOT_NULL(save_pos);
    TEST_ASSERT_NOT_NULL(write_pos);
    TEST_ASSERT_TRUE(write_pos < save_pos);
}

static void test_commit_failure_unlocks_fsm_and_flushes_critical_save(void)
{
    nd_power_event_t restored = {.kind = ND_POWER_EVENT_AC_RESTORED};

    ac_failed = 1;
    on_second(1u);
    step_result = 0;
    idis_app_poll();
    TEST_ASSERT_NOT_NULL(g_idis_storage_state.brownout_op);

    (void)nd_power_fsm_dispatch(app_core_power(&g_idis_power_state.core),
                                &restored, app_core_rings_empty(&g_idis_power_state.core));
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING,
                          nd_power_fsm_state(app_core_power(&g_idis_power_state.core)));

    step_result = -1;
    idis_app_poll();
    TEST_ASSERT_NULL(g_idis_storage_state.brownout_op);
    TEST_ASSERT_EQUAL_INT(1, critical_calls);
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_FULL,
                          nd_power_fsm_state(app_core_power(&g_idis_power_state.core)));
    TEST_ASSERT_EQUAL_INT(0, nd_power_fsm_active(
                                 app_core_power(&g_idis_power_state.core),
                                 ND_ACTIVE_STORAGE));
    TEST_ASSERT_EQUAL_INT(1, app_core_can_sleep(&g_idis_power_state.core));
}

static void test_capture_start_failure_clears_latch_and_flushes(void)
{
    nd_power_event_t restored = {.kind = ND_POWER_EVENT_AC_RESTORED};

    write_start_ok = 0;
    ac_failed = 1;
    on_second(1u);
    idis_app_poll();
    TEST_ASSERT_NULL(g_idis_storage_state.brownout_op);
    TEST_ASSERT_EQUAL_UINT8(0u, g_idis_power_state.brownout_event_pending);
    TEST_ASSERT_EQUAL_INT(1, critical_calls);
    TEST_ASSERT_EQUAL_UINT32(0u, nd_power_fsm_dispatch(
                                     app_core_power(&g_idis_power_state.core),
                                     &restored,
                                     app_core_rings_empty(&g_idis_power_state.core)));
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_FULL,
                          nd_power_fsm_state(app_core_power(&g_idis_power_state.core)));
}

static void test_brownout_seed_applies_missing_delta_tail_once(void)
{
    nd_brownout_delta_t delta;
    nd_pulse_store_t *store;

    setup_energy_store();
    append_pulses(3u);
    /* Reboot: fresh book, journal replays the three durable pulses. */
    nd_energy_set_init(&g_idis_metering_state.objects.energy_storage, 2000u);
    store = nd_pulse_store_port(&g_idis_storage_state.energy_pulse_storage);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_load(
                                 g_idis_metering_state.objects.energy, store,
                                 NULL, 0u));
    TEST_ASSERT_EQUAL_INT64(3 * PULSE_RAW_UNITS, read_import_pulses());

    nd_brownout_delta_init(&delta);
    delta.gen_seq = 1u;
    delta.fwd_pulses[1] = 5u; /* three durable + two lost in the buffered tail */
    nd_brownout_delta_set_base_generation(&delta, 1u);
    nd_brownout_delta_seal(&delta);
    install_delta(&delta, 0);

    TEST_ASSERT_EQUAL_INT(0, brownout_seed());
    TEST_ASSERT_EQUAL_INT64(5 * PULSE_RAW_UNITS, read_import_pulses());
    TEST_ASSERT_EQUAL_UINT32(2u, nd_pulse_store_journal_generation(store));
    TEST_ASSERT_EQUAL_UINT16(0u, g_idis_storage_state.brownout_delta.fwd_pulses[1]);

    /* A second boot sees the stale base generation and must not double count. */
    TEST_ASSERT_EQUAL_INT(0, brownout_seed());
    TEST_ASSERT_EQUAL_INT64(5 * PULSE_RAW_UNITS, read_import_pulses());
    TEST_ASSERT_EQUAL_UINT32(2u, nd_pulse_store_journal_generation(store));
}

static void test_brownout_seed_skips_delta_after_later_commit(void)
{
    nd_brownout_delta_t delta;
    nd_pulse_store_t *store;

    setup_energy_store();
    append_pulses(3u);
    nd_energy_set_init(&g_idis_metering_state.objects.energy_storage, 2000u);
    store = nd_pulse_store_port(&g_idis_storage_state.energy_pulse_storage);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_load(
                                 g_idis_metering_state.objects.energy, store,
                                 NULL, 0u));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_commit(
                                 g_idis_metering_state.objects.energy, store,
                                 NULL, 0u));
    TEST_ASSERT_EQUAL_UINT32(2u, nd_pulse_store_journal_generation(store));
    nd_energy_set_init(&g_idis_metering_state.objects.energy_storage, 2000u);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_load(
                                 g_idis_metering_state.objects.energy, store,
                                 NULL, 0u));

    nd_brownout_delta_init(&delta);
    delta.gen_seq = 1u;
    delta.fwd_pulses[1] = 10u;
    nd_brownout_delta_set_base_generation(&delta, 1u);
    nd_brownout_delta_seal(&delta);
    install_delta(&delta, 0);

    TEST_ASSERT_EQUAL_INT(0, brownout_seed());
    TEST_ASSERT_EQUAL_INT64(3 * PULSE_RAW_UNITS, read_import_pulses());
    TEST_ASSERT_EQUAL_UINT32(2u, nd_pulse_store_journal_generation(store));
}

static void test_brownout_seed_without_missing_tail_keeps_base(void)
{
    nd_brownout_delta_t delta;
    nd_pulse_store_t *store;

    setup_energy_store();
    append_pulses(3u);
    nd_energy_set_init(&g_idis_metering_state.objects.energy_storage, 2000u);
    store = nd_pulse_store_port(&g_idis_storage_state.energy_pulse_storage);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_load(
                                 g_idis_metering_state.objects.energy, store,
                                 NULL, 0u));
    nd_brownout_delta_init(&delta);
    delta.gen_seq = 1u;
    delta.fwd_pulses[1] = 3u;
    nd_brownout_delta_set_base_generation(&delta, 1u);
    nd_brownout_delta_seal(&delta);
    install_delta(&delta, 0);

    TEST_ASSERT_EQUAL_INT(0, brownout_seed());
    TEST_ASSERT_EQUAL_INT64(3 * PULSE_RAW_UNITS, read_import_pulses());
    TEST_ASSERT_EQUAL_UINT32(1u, nd_pulse_store_journal_generation(store));
    TEST_ASSERT_EQUAL_UINT16(3u, g_idis_storage_state.brownout_delta.fwd_pulses[1]);
}

static void test_capture_snapshots_journal_baseline_and_base_generation(void)
{
    nd_brownout_delta_t recorded;

    setup_energy_store();
    append_pulses(2u);
    nd_energy_set_init(&g_idis_metering_state.objects.energy_storage, 2000u);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_load(
                                 g_idis_metering_state.objects.energy,
                                 nd_pulse_store_port(
                                     &g_idis_storage_state.energy_pulse_storage),
                                 NULL, 0u));
    TEST_ASSERT_EQUAL_INT(0, brownout_seed());
    TEST_ASSERT_EQUAL_UINT16(2u, g_idis_storage_state.brownout_delta.fwd_pulses[1]);

    brownout_count_pulse(ND_ENERGY_FORWARD, 1u);
    TEST_ASSERT_EQUAL_INT(1, brownout_capture());
    TEST_ASSERT_EQUAL_INT(0, nd_brownout_delta_decode(
                                 last_write, last_write_len, &recorded));
    TEST_ASSERT_EQUAL_UINT32(1u, nd_brownout_delta_base_generation(&recorded));
    TEST_ASSERT_EQUAL_UINT16(3u, recorded.fwd_pulses[1]);
    TEST_ASSERT_EQUAL_UINT32(1u, recorded.gen_seq);
    TEST_ASSERT_EQUAL_UINT32(0xF000u, last_write_addr);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_ac_loss_drains_energy_posts_event_and_skips_tail);
    RUN_TEST(test_ac_loss_next_seconds_skip_drain_and_tail);
    RUN_TEST(test_clock_fault_ahead_does_not_flush_critical_save_early);
    RUN_TEST(test_commit_failure_unlocks_fsm_and_flushes_critical_save);
    RUN_TEST(test_capture_start_failure_clears_latch_and_flushes);
    RUN_TEST(test_brownout_seed_applies_missing_delta_tail_once);
    RUN_TEST(test_brownout_seed_skips_delta_after_later_commit);
    RUN_TEST(test_brownout_seed_without_missing_tail_keeps_base);
    RUN_TEST(test_capture_snapshots_journal_baseline_and_base_generation);
    return UNITY_END();
}
