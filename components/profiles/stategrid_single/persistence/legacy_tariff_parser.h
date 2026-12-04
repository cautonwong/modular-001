#ifndef ND_TARGET_STATEGRID_LEGACY_TARIFF_PARSER_H
#define ND_TARGET_STATEGRID_LEGACY_TARIFF_PARSER_H

#include "domains/common/parameter_store.h"
#include "domains/power_control/tariff/tariff.h"

int legacy_tariff_load(const nd_parameter_store_t *store, nd_tariff_table_t *table);

#endif
