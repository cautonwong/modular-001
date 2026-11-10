#ifndef ND_TARGET_STATEGRID_TARIFF_LOOKUP_H
#define ND_TARGET_STATEGRID_TARIFF_LOOKUP_H

#include <stdint.h>

#include "domain/common/calendar.h"
#include "domain/common/parameter_store.h"

struct instance_t;

/* Loads the tariff table from any parameter store. */
int tariff_lookup_load(const nd_parameter_store_t *store);

/* Loads the table from the legacy EEPROM parameter block. */
int tariff_lookup_reload(struct instance_t *instance);

uint8_t tariff_lookup_day_table(const nd_datetime_t *now);

/* Current fee and, when non-NULL, whether the active period changed or
 * started at this time. */
uint8_t tariff_lookup_fee(uint8_t day_table, const nd_datetime_t *now,
                          uint8_t *period_changed);

#endif
