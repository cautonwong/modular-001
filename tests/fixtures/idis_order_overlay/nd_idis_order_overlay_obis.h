#ifndef ND_IDIS_ORDER_OVERLAY_OBIS_H
#define ND_IDIS_ORDER_OVERLAY_OBIS_H

#include "components/protocol/dlms/include/nd_axdr.h"

/* Synthetic second-order values: these rows differ from the stock order. */
#define ND_IDIS_ORDER_OBIS_LIST(X) \
    X(ND_OBIS_ORDER_CLOCK_SHIFT_LIMIT, 1, 0, 0, 9, 90, 255) \
    X(ND_OBIS_ORDER_LOAD_PROFILE_1, 1, 0, 99, 1, 90, 255) \
    X(ND_OBIS_ORDER_BILLING_PROFILE, 0, 0, 98, 1, 90, 255) \
    X(ND_OBIS_ORDER_PQ_SAG_DURATION_L1, 1, 0, 32, 33, 90, 255) \
    X(ND_OBIS_ORDER_LDN, 0, 0, 42, 0, 90, 255)

#define ND_ORDER_OBIS_ENUM(name, a, b, c, d, e, f) \
    name##_A = (a), name##_B = (b), name##_C = (c), \
    name##_D = (d), name##_E = (e), name##_F = (f),
enum { ND_IDIS_ORDER_OBIS_LIST(ND_ORDER_OBIS_ENUM) };
#undef ND_ORDER_OBIS_ENUM

#define ND_ORDER_OBIS_CONST(name, a, b, c, d, e, f) \
    static const nd_obis_t name = { a, b, c, d, e, f };
ND_IDIS_ORDER_OBIS_LIST(ND_ORDER_OBIS_CONST)
#undef ND_ORDER_OBIS_CONST

#endif /* ND_IDIS_ORDER_OVERLAY_OBIS_H */
