/* Native C11 IDIS Pack3 table (nd_cosem_port_rules.inc); invariants locked by C tests. */
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
#include "nd_idis_order_overlay_obis.h"
#define ND_PORT_LOCAL_ONLY_SCRIPT_COUNT 6u
#define ND_PORT_CALENDAR_SLOT_COUNT 8u
#define ND_PORT_EXTENDED_TO_REGISTER_COUNT 3u

static const nd_obis_t nd_port_local_only_script_lns[ND_PORT_LOCAL_ONLY_SCRIPT_COUNT] = {
    ND_OBIS_INIT(ND_OBIS_SCRIPT_TARIFF),
    ND_OBIS_INIT(ND_OBIS_SCRIPT_LOAD_MGMT),
    ND_OBIS_INIT(ND_OBIS_SCRIPT_DISCONNECT),
    ND_OBIS_INIT(ND_OBIS_SCRIPT_FUNCTION_CONTROL),
    ND_OBIS_INIT(ND_OBIS_SCRIPT_MBUS_DISCONNECT),
    ND_OBIS_INIT(ND_OBIS_SCRIPT_MBUS_FUNCTION_CONTROL),
};

static const nd_port_calendar_row_t nd_port_calendar_slots[ND_PORT_CALENDAR_SLOT_COUNT] = {
    { .ln = ND_OBIS_INIT(ND_OBIS_SPECIAL_DAYS), .slot = 0u, .pad = 0u },
    { .ln = ND_OBIS_INIT(ND_OBIS_SPECIAL_DAYS_1), .slot = 1u, .pad = 0u },
    { .ln = ND_OBIS_INIT(ND_OBIS_SPECIAL_DAYS_2), .slot = 2u, .pad = 0u },
    { .ln = ND_OBIS_INIT(ND_OBIS_ACTIVITY_CALENDAR), .slot = 0u, .pad = 0u },
    { .ln = ND_OBIS_INIT(ND_OBIS_ACTIVITY_CALENDAR_1), .slot = 1u, .pad = 0u },
    { .ln = ND_OBIS_INIT(ND_OBIS_ACTIVITY_CALENDAR_2), .slot = 2u, .pad = 0u },
    { .ln = ND_OBIS_INIT(ND_OBIS_SPECIAL_DAYS_3), .slot = 3u, .pad = 0u },
    { .ln = ND_OBIS_INIT(ND_OBIS_ACTIVITY_CALENDAR_3), .slot = 3u, .pad = 0u },
};

static const nd_obis_t nd_port_extended_to_register_lns[ND_PORT_EXTENDED_TO_REGISTER_COUNT] = {
    ND_OBIS_INIT(ND_OBIS_POWER_FACTOR_MIN),
    ND_OBIS_INIT(ND_OBIS_POWER_FACTOR_AVG),
    ND_OBIS_INIT(ND_OBIS_ORDER_PQ_SAG_DURATION_L1),
};

static const nd_obis_t nd_port_billing_profile_ln = ND_OBIS_INIT(ND_OBIS_ORDER_BILLING_PROFILE);
