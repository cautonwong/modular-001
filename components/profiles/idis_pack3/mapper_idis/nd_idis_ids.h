#ifndef ND_IDIS_IDS_H
#define ND_IDIS_IDS_H

#include "components/protocol/dlms/include/nd_axdr.h"

#define ND_IDIS_OBIS_CONST(name, a, b, c, d, e, f) \
    static const nd_obis_t name = {a, b, c, d, e, f};
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_obis_def.h"
ND_IDIS_OBIS_LIST(ND_IDIS_OBIS_CONST)
#undef ND_IDIS_OBIS_CONST

/* IDIS Pack3 OBIS constants. Hand-curated from docs/idis/all_obis.csv. */
static const nd_obis_t ND_OBIS_DEVICE_IDS[6] = {
    ND_OBIS_DEVICE_ID_0, ND_OBIS_DEVICE_ID_1,
    ND_OBIS_DEVICE_ID_2, ND_OBIS_DEVICE_ID_3,
    ND_OBIS_DEVICE_ID_4, ND_OBIS_DEVICE_ID_5,
};
static const nd_obis_t ND_OBIS_MBUS_DEVICE_IDS[4][2] = {
    {ND_OBIS_MBUS_DEVICE_ID_1_0, ND_OBIS_MBUS_DEVICE_ID_1_1},
    {ND_OBIS_MBUS_DEVICE_ID_2_0, ND_OBIS_MBUS_DEVICE_ID_2_1},
    {ND_OBIS_MBUS_DEVICE_ID_3_0, ND_OBIS_MBUS_DEVICE_ID_3_1},
    {ND_OBIS_MBUS_DEVICE_ID_4_0, ND_OBIS_MBUS_DEVICE_ID_4_1},
};
static const nd_obis_t ND_OBIS_PROFILE_STATUS_MBUS[4] = {
    ND_OBIS_PROFILE_STATUS_MBUS_1, ND_OBIS_PROFILE_STATUS_MBUS_2,
    ND_OBIS_PROFILE_STATUS_MBUS_3, ND_OBIS_PROFILE_STATUS_MBUS_4,
};
static const nd_obis_t ND_OBIS_MBUS_EVENT_OBJECTS[4] = {
    ND_OBIS_MBUS_EVENT_OBJECT_1, ND_OBIS_MBUS_EVENT_OBJECT_2,
    ND_OBIS_MBUS_EVENT_OBJECT_3, ND_OBIS_MBUS_EVENT_OBJECT_4,
};
static const nd_obis_t ND_OBIS_EVENT_COUNTERS[12] = {
    ND_OBIS_EVENT_COUNTER_1,  ND_OBIS_EVENT_COUNTER_2,
    ND_OBIS_EVENT_COUNTER_3,  ND_OBIS_EVENT_COUNTER_4,
    ND_OBIS_EVENT_COUNTER_5,  ND_OBIS_EVENT_COUNTER_6,
    ND_OBIS_EVENT_COUNTER_7,  ND_OBIS_EVENT_COUNTER_8,
    ND_OBIS_EVENT_COUNTER_9,  ND_OBIS_EVENT_COUNTER_10,
    ND_OBIS_EVENT_COUNTER_11, ND_OBIS_EVENT_COUNTER_12,
};
static const nd_obis_t ND_OBIS_PQ_SAG_COUNT[3] = {
    ND_OBIS_PQ_SAG_COUNT_L1, ND_OBIS_PQ_SAG_COUNT_L2, ND_OBIS_PQ_SAG_COUNT_L3};
static const nd_obis_t ND_OBIS_PQ_SAG_DURATION[3] = {
    ND_OBIS_PQ_SAG_DURATION_L1, ND_OBIS_PQ_SAG_DURATION_L2, ND_OBIS_PQ_SAG_DURATION_L3};
static const nd_obis_t ND_OBIS_PQ_SAG_MAGNITUDE[3] = {
    ND_OBIS_PQ_SAG_MAGNITUDE_L1, ND_OBIS_PQ_SAG_MAGNITUDE_L2, ND_OBIS_PQ_SAG_MAGNITUDE_L3};
static const nd_obis_t ND_OBIS_PQ_SWELL_COUNT[3] = {
    ND_OBIS_PQ_SWELL_COUNT_L1, ND_OBIS_PQ_SWELL_COUNT_L2, ND_OBIS_PQ_SWELL_COUNT_L3};
static const nd_obis_t ND_OBIS_PQ_SWELL_DURATION[3] = {
    ND_OBIS_PQ_SWELL_DURATION_L1, ND_OBIS_PQ_SWELL_DURATION_L2, ND_OBIS_PQ_SWELL_DURATION_L3};
static const nd_obis_t ND_OBIS_PQ_SWELL_MAGNITUDE[3] = {
    ND_OBIS_PQ_SWELL_MAGNITUDE_L1, ND_OBIS_PQ_SWELL_MAGNITUDE_L2, ND_OBIS_PQ_SWELL_MAGNITUDE_L3};
extern const nd_obis_t ND_OBIS_ACTIVITY_CALENDARS[4];
extern const nd_obis_t ND_OBIS_SPECIAL_DAYS_TABLES[4];

/* Remaining Pack3 profile objects. */

/* Event objects captured by the event log profiles. */

/* M-Bus profile status registers, one per channel. */

/* M-Bus value registers captured by the M-Bus load profiles. */

/* M-Bus client (IC72) channels and master port setup (IC74) objects. */

/* Script tables (IC9) and their targets. */

/* Single action schedules (IC22). */
/* Parameter registers: clock shift limit and power quality thresholds. */

/* Unimplemented targets referenced by the script tables. */

int nd_obis_eq(const nd_obis_t *left, const nd_obis_t *right);


/* Association, SAP and security setup objects. */

static const nd_obis_t ND_OBIS_FIRMWARE_IDS[3] = {
    ND_OBIS_FIRMWARE_ID_0, ND_OBIS_FIRMWARE_ID_1, ND_OBIS_FIRMWARE_ID_2};
static const nd_obis_t ND_OBIS_FIRMWARE_SIGNATURES[3] = {
    ND_OBIS_FIRMWARE_SIGNATURE_0, ND_OBIS_FIRMWARE_SIGNATURE_1, ND_OBIS_FIRMWARE_SIGNATURE_2};

#endif