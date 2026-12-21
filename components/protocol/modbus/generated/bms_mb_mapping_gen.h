/* Native C11 BMS/PCS Modbus point mapping tables (sorted keys and handles). */
#ifndef ND_SCHEMA_BMS_MB_MAPPING_GEN_H
#define ND_SCHEMA_BMS_MB_MAPPING_GEN_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef EDGE_POINT_MAP_TYPES_DEFINED
#define EDGE_POINT_MAP_TYPES_DEFINED

typedef enum {
    EDGE_PROTO_MODBUS = 0,
    EDGE_PROTO_IEC104 = 1,
    EDGE_PROTO_IEC61850_MMS = 2,
    EDGE_PROTO_ZC_TOPIC = 3
} edge_point_protocol_t;

typedef enum {
    EDGE_VAL_F64 = 0,
    EDGE_VAL_I64 = 1,
    EDGE_VAL_U64 = 2,
    EDGE_VAL_BOOL = 3
} edge_value_type_t;

typedef enum {
    EDGE_ACCESS_RO = 0,
    EDGE_ACCESS_WO = 1,
    EDGE_ACCESS_RW = 2,
    EDGE_ACCESS_CONTROL = 3
} edge_access_t;

typedef struct {
    uint64_t proto_key;
    uint32_t handle;
    uint32_t aux_param;
    uint16_t aux_flags;
    uint8_t  value_type;
    uint8_t  access;
    double   scale;
    double   offset;
    double   deadband;
    const char *name;
    const char *control_route;
} edge_point_map_entry_t;

#endif /* EDGE_POINT_MAP_TYPES_DEFINED */

/* EdgeC Point Mapping: modbus_bms | protocol=modbus | schema v1 | points=16 (pure .rodata, 0 mutable globals) */
#define BMS_MB_SCHEMA_VERSION (1u)
#define BMS_MB_PROTOCOL       (EDGE_PROTO_MODBUS)
#define BMS_MB_POINT_COUNT    (16u)

static const uint64_t k_bms_mb_proto_keys[16] = {
    UINT64_C(0x0000000001030000), /* handle=1001 name=pack_voltage */
    UINT64_C(0x0000000001030001), /* handle=1002 name=pack_current */
    UINT64_C(0x0000000001030002), /* handle=1003 name=state_of_charge */
    UINT64_C(0x0000000001030003), /* handle=1004 name=state_of_health */
    UINT64_C(0x0000000001030004), /* handle=1005 name=cell_temp_max */
    UINT64_C(0x0000000001030005), /* handle=1006 name=cell_temp_min */
    UINT64_C(0x0000000001030006), /* handle=1007 name=lifetime_energy_wh */
    UINT64_C(0x0000000001040000), /* handle=2001 name=heartbeat */
    UINT64_C(0x0000000001040001), /* handle=2002 name=fault_code */
    UINT64_C(0x0000000001040002), /* handle=2003 name=charge_state */
    UINT64_C(0x000000000106000A), /* handle=3001 name=trip_threshold_ma */
    UINT64_C(0x000000000106000B), /* handle=3002 name=charge_current_limit */
    UINT64_C(0x000000000106000C), /* handle=3003 name=discharge_current_limit */
    UINT64_C(0x0000000001100014), /* handle=4001 name=power_limit */
    UINT64_C(0x000000000110001E), /* handle=4002 name=reactive_power */
    UINT64_C(0x0000000001100028), /* handle=4003 name=charge_enable */
};

static const edge_point_map_entry_t k_bms_mb_entries[16] = {
    { UINT64_C(0x0000000001030000), 1001u, 1u, 3u, (uint8_t)EDGE_VAL_F64, (uint8_t)EDGE_ACCESS_RO, 0.1, 0.0, 0.0, "pack_voltage", NULL },
    { UINT64_C(0x0000000001030001), 1002u, 1u, 3u, (uint8_t)EDGE_VAL_F64, (uint8_t)EDGE_ACCESS_RO, 0.1, 0.0, 0.0, "pack_current", NULL },
    { UINT64_C(0x0000000001030002), 1003u, 1u, 3u, (uint8_t)EDGE_VAL_F64, (uint8_t)EDGE_ACCESS_RO, 0.1, 0.0, 0.0, "state_of_charge", NULL },
    { UINT64_C(0x0000000001030003), 1004u, 1u, 3u, (uint8_t)EDGE_VAL_F64, (uint8_t)EDGE_ACCESS_RO, 0.1, 0.0, 0.0, "state_of_health", NULL },
    { UINT64_C(0x0000000001030004), 1005u, 1u, 3u, (uint8_t)EDGE_VAL_F64, (uint8_t)EDGE_ACCESS_RO, 0.1, 0.0, 0.0, "cell_temp_max", NULL },
    { UINT64_C(0x0000000001030005), 1006u, 1u, 3u, (uint8_t)EDGE_VAL_F64, (uint8_t)EDGE_ACCESS_RO, 0.1, 0.0, 0.0, "cell_temp_min", NULL },
    { UINT64_C(0x0000000001030006), 1007u, 2u, 4u, (uint8_t)EDGE_VAL_I64, (uint8_t)EDGE_ACCESS_RO, 1.0, 0.0, 0.0, "lifetime_energy_wh", NULL },
    { UINT64_C(0x0000000001040000), 2001u, 1u, 3u, (uint8_t)EDGE_VAL_U64, (uint8_t)EDGE_ACCESS_RO, 1.0, 0.0, 0.0, "heartbeat", NULL },
    { UINT64_C(0x0000000001040001), 2002u, 1u, 3u, (uint8_t)EDGE_VAL_U64, (uint8_t)EDGE_ACCESS_RO, 1.0, 0.0, 0.0, "fault_code", NULL },
    { UINT64_C(0x0000000001040002), 2003u, 1u, 3u, (uint8_t)EDGE_VAL_U64, (uint8_t)EDGE_ACCESS_RO, 1.0, 0.0, 0.0, "charge_state", NULL },
    { UINT64_C(0x000000000106000A), 3001u, 1u, 3u, (uint8_t)EDGE_VAL_U64, (uint8_t)EDGE_ACCESS_RW, 1.0, 0.0, 0.0, "trip_threshold_ma", NULL },
    { UINT64_C(0x000000000106000B), 3002u, 1u, 3u, (uint8_t)EDGE_VAL_I64, (uint8_t)EDGE_ACCESS_RW, 1.0, 0.0, 0.0, "charge_current_limit", NULL },
    { UINT64_C(0x000000000106000C), 3003u, 1u, 3u, (uint8_t)EDGE_VAL_I64, (uint8_t)EDGE_ACCESS_RW, 1.0, 0.0, 0.0, "discharge_current_limit", NULL },
    { UINT64_C(0x0000000001100014), 4001u, 2u, 4u, (uint8_t)EDGE_VAL_I64, (uint8_t)EDGE_ACCESS_RW, 1.0, 0.0, 0.0, "power_limit", NULL },
    { UINT64_C(0x000000000110001E), 4002u, 1u, 3u, (uint8_t)EDGE_VAL_I64, (uint8_t)EDGE_ACCESS_RW, 1.0, 0.0, 0.0, "reactive_power", NULL },
    { UINT64_C(0x0000000001100028), 4003u, 1u, 3u, (uint8_t)EDGE_VAL_BOOL, (uint8_t)EDGE_ACCESS_CONTROL, 1.0, 0.0, 0.0, "charge_enable", "CMD_ACTION_CONTROL" },
};

static const uint32_t k_bms_mb_handles[16] = {
    1001u,
    1002u,
    1003u,
    1004u,
    1005u,
    1006u,
    1007u,
    2001u,
    2002u,
    2003u,
    3001u,
    3002u,
    3003u,
    4001u,
    4002u,
    4003u,
};

static const uint16_t k_bms_mb_handle_to_idx[16] = {
    0u, /* handle 1001 */
    1u, /* handle 1002 */
    2u, /* handle 1003 */
    3u, /* handle 1004 */
    4u, /* handle 1005 */
    5u, /* handle 1006 */
    6u, /* handle 1007 */
    7u, /* handle 2001 */
    8u, /* handle 2002 */
    9u, /* handle 2003 */
    10u, /* handle 3001 */
    11u, /* handle 3002 */
    12u, /* handle 3003 */
    13u, /* handle 4001 */
    14u, /* handle 4002 */
    15u, /* handle 4003 */
};

_Static_assert(sizeof(k_bms_mb_proto_keys) / sizeof(k_bms_mb_proto_keys[0]) == BMS_MB_POINT_COUNT, "proto_keys length mismatch");
_Static_assert(sizeof(k_bms_mb_entries) / sizeof(k_bms_mb_entries[0]) == BMS_MB_POINT_COUNT, "entries length mismatch");
_Static_assert(sizeof(k_bms_mb_handles) / sizeof(k_bms_mb_handles[0]) == BMS_MB_POINT_COUNT, "handles length mismatch");
_Static_assert(sizeof(k_bms_mb_handle_to_idx) / sizeof(k_bms_mb_handle_to_idx[0]) == BMS_MB_POINT_COUNT, "handle_to_idx length mismatch");

static inline const edge_point_map_entry_t *bms_mb_find_by_proto_key(uint64_t proto_key) {
    size_t lo = 0u;
    size_t hi = sizeof(k_bms_mb_proto_keys) / sizeof(k_bms_mb_proto_keys[0]);
    while (lo < hi) {
        size_t mid = lo + ((hi - lo) >> 1u);
        uint64_t cur = k_bms_mb_proto_keys[mid];
        if (cur == proto_key) {
            return &k_bms_mb_entries[mid];
        }
        if (cur < proto_key) {
            lo = mid + 1u;
        } else {
            hi = mid;
        }
    }
    return NULL;
}

static inline const edge_point_map_entry_t *bms_mb_find_by_handle(uint32_t handle) {
    size_t lo = 0u;
    size_t hi = sizeof(k_bms_mb_handles) / sizeof(k_bms_mb_handles[0]);
    while (lo < hi) {
        size_t mid = lo + ((hi - lo) >> 1u);
        uint32_t cur = k_bms_mb_handles[mid];
        if (cur == handle) {
            return &k_bms_mb_entries[k_bms_mb_handle_to_idx[mid]];
        }
        if (cur < handle) {
            lo = mid + 1u;
        } else {
            hi = mid;
        }
    }
    return NULL;
}

#ifdef __cplusplus
}
#endif

#endif /* ND_SCHEMA_BMS_MB_MAPPING_GEN_H */
