#include "components/profiles/stategrid_single/persistence/legacy_tariff_parser.h"

#include "domains/common/calendar.h"
#include "components/profiles/stategrid_single/persistence/legacy_tariff_ids.h"

int legacy_tariff_load(const nd_parameter_store_t *store, nd_tariff_table_t *table)
{
    uint8_t parameters[5];
    if (nd_param_read(store, ND_LEGACY_PARAM_SEASON_DAY, parameters,
                      sizeof(parameters)) != 0) {
        return -1;
    }

    nd_tariff_table_init(table);
    table->season_count = parameters[0] > ND_TARIFF_MAX_SEASONS
                              ? ND_TARIFF_MAX_SEASONS : parameters[0];
    table->day_table_count = parameters[1] > ND_TARIFF_MAX_DAY_TABLES
                                 ? ND_TARIFF_MAX_DAY_TABLES : parameters[1];
    table->fee_count = parameters[3] > ND_TARIFF_MAX_FEES
                           ? ND_TARIFF_MAX_FEES : parameters[3];
    table->holiday_count = parameters[4] > ND_TARIFF_MAX_HOLIDAYS
                               ? ND_TARIFF_MAX_HOLIDAYS : parameters[4];
    uint8_t periods = parameters[2] > ND_TARIFF_MAX_PERIODS
                          ? ND_TARIFF_MAX_PERIODS : parameters[2];

    uint8_t weekend = 0xFF;
    uint8_t weekend_fee = 1;
    nd_param_read(store, ND_LEGACY_PARAM_WEEKEND, &weekend, 1);
    nd_param_read(store, ND_LEGACY_PARAM_WEEKEND_FEE, &weekend_fee, 1);
    table->workday_mask = weekend;
    table->rest_day_table = weekend_fee;

    for (uint8_t index = 0; index < table->season_count; index++) {
        uint8_t entry[3];
        if (nd_param_read(store, ND_LEGACY_PARAM_SEASON_TABLE0 + index, entry,
                          sizeof(entry)) != 0) {
            table->season_count = index;
            break;
        }
        table->seasons[index].start = (uint16_t)((entry[0] << 8) | entry[1]);
        table->seasons[index].value = entry[2];
    }

    for (uint8_t index = 0; index < table->holiday_count; index++) {
        uint8_t entry[6];
        if (nd_param_read(store, ND_LEGACY_PARAM_HOLIDAY_TABLE + index, entry,
                          sizeof(entry)) != 0) {
            table->holiday_count = index;
            break;
        }
        table->holidays[index].year = (uint16_t)((entry[0] << 8) | entry[1]);
        table->holidays[index].month = entry[2];
        table->holidays[index].day = entry[3];
        table->holidays[index].day_table = entry[5];
    }

    for (uint8_t slot = 0; slot < table->day_table_count; slot++) {
        table->period_count[slot] = periods;
        if (periods == 0) {
            continue;
        }

        uint8_t entries[3 * ND_TARIFF_MAX_PERIODS];
        size_t length = (size_t)periods * 3;
        if (nd_param_read(store, ND_LEGACY_PARAM_DAY_TABLE00 + slot, entries,
                          length) != 0) {
            table->period_count[slot] = 0;
            continue;
        }

        const uint8_t *entry = entries;
        for (uint8_t period = 0; period < periods; period++, entry += 3) {
            table->periods[slot][period].start =
                (uint16_t)((entry[0] << 8) | entry[1]);
            table->periods[slot][period].value =
                nd_calendar_from_bcd(entry[2]);
        }
    }

    return 0;
}
