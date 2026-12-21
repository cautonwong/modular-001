#ifndef ND_IDIS_ORDER_OVERLAY_OBIS_H
#define ND_IDIS_ORDER_OVERLAY_OBIS_H

#include "components/protocol/dlms/include/nd_axdr.h"

/* Synthetic second-order values: these rows differ from the stock order. */
static const nd_obis_t ND_OBIS_ORDER_CLOCK_SHIFT_LIMIT =
    { 1, 0, 0, 9, 90, 255 };
static const nd_obis_t ND_OBIS_ORDER_LOAD_PROFILE_1 =
    { 1, 0, 99, 1, 90, 255 };
static const nd_obis_t ND_OBIS_ORDER_BILLING_PROFILE =
    { 0, 0, 98, 1, 90, 255 };
static const nd_obis_t ND_OBIS_ORDER_PQ_SAG_DURATION_L1 =
    { 1, 0, 32, 33, 90, 255 };
static const nd_obis_t ND_OBIS_ORDER_LDN =
    { 0, 0, 42, 0, 90, 255 };

#endif /* ND_IDIS_ORDER_OVERLAY_OBIS_H */
