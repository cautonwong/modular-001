#include "targets/metering/stategrid_single/app/tariff_lookup.h"

#include "components/profiles/stategrid_single/persistence/legacy_tariff_parser.h"

int tariff_lookup_load(nd_tariff_table_t *table, uint8_t *last_period,
                       const nd_parameter_store_t *store)
{
    *last_period = 0;
    return legacy_tariff_load(store, table);
}

uint8_t tariff_lookup_day_table(const nd_tariff_table_t *table,
                                const nd_datetime_t *now)
{
    return nd_tariff_select_day_table(table, now);
}

uint8_t tariff_lookup_fee(nd_tariff_table_t *table, uint8_t *last_period,
                          uint8_t day_table, const nd_datetime_t *now,
                          uint8_t *period_changed)
{
    uint16_t start;
    uint16_t now_key = (uint16_t)((now->hour << 8) | now->minute);
    uint8_t period = nd_tariff_select_period(table, day_table, now->hour,
                                             now->minute, &start);
    uint8_t slot = day_table == 0 ? 1 : day_table;
    uint8_t fee = 1;

    if (period_changed != NULL) {
        *period_changed = (uint8_t)(period != *last_period || now_key == start);
    }
    *last_period = period;

    if (slot > ND_TARIFF_MAX_DAY_TABLES) {
        slot = ND_TARIFF_MAX_DAY_TABLES;
    }
    slot--;
    uint8_t periods = table->period_count[slot];
    if (periods > ND_TARIFF_MAX_PERIODS) {
        periods = ND_TARIFF_MAX_PERIODS;
    }
    if (periods != 0) {
        uint8_t value = table->periods[slot][period].value;
        if (value != 0 && value <= ND_TARIFF_MAX_FEES
            && value <= table->fee_count) {
            fee = value;
        }
    }
    return fee;
}
