#include "unity.h"

#include "targets/idis_ip_meter/cosem/nd_idis_event_map.h"
#include "targets/idis_ip_meter/cosem/nd_idis_pq.h"

void setUp(void) {}
void tearDown(void) {}

static int fake_measurement(void *ctx, nd_measure_quantity_t quantity,
                            uint8_t phase, nd_measurement_value_t *out)
{
    (void)ctx;
    int64_t value = 5001;
    if (quantity == ND_MEASURE_VOLTAGE) {
        value = phase == 1 ? 1900 : 2300;
    }
    *out = (nd_measurement_value_t){
        .value = value,
        .scaler = -1,
        .unit = quantity == ND_MEASURE_FREQUENCY
                    ? ND_MEASUREMENT_UNIT_HERTZ
                    : ND_MEASUREMENT_UNIT_VOLT,
        .phase = phase,
    };
    return 0;
}

static void test_sag_raises_domain_event(void)
{
    nd_measurement_port_t measurement = {.read = fake_measurement};
    nd_pq_state_t pq;
    nd_pq_config_t config = {
        .voltage_sag = 2000,
        .voltage_swell = 2500,
        .frequency_min = 4900,
        .frequency_max = 5100,
        .unbalance_permille = 0,
        .debounce_seconds = 1,
        .phase_count = 3,
    };
    nd_idis_pq_init(&pq, &config);
    nd_idis_event_state_t events = {0};
    nd_idis_event_init(&events, nd_idis_event_rules, nd_idis_event_rule_count);
    nd_datetime_t now = {.year = 2026, .month = 11, .day = 11};
    TEST_ASSERT_EQUAL_INT(1, nd_idis_pq_on_second(&pq, &measurement, &events,
                                                   &now));
    const nd_event_record_t *record = nd_event_log_latest(&events.log);
    TEST_ASSERT_NOT_NULL(record);
    TEST_ASSERT_EQUAL_UINT8(ND_EVENT_VOLTAGE_SAG, record->kind);
    TEST_ASSERT_EQUAL_UINT8(76, events.latest_event_code);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_sag_raises_domain_event);
    return UNITY_END();
}
