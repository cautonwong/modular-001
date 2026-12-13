#ifndef ND_TARGET_STATEGRID_FREEZE_DATA_PORT_H
#define ND_TARGET_STATEGRID_FREEZE_DATA_PORT_H

#include <stdint.h>
#include <time.h>

/* The freeze module defines the record data it needs and the composition root
 * answers it. The semantic key is the freeze kind plus the minute scheme; the
 * wire OAD and the record id stay in the port implementation. */

typedef enum {
    ND_FREEZE_MINUTE = 0,
    ND_FREEZE_HOUR = 1,
    ND_FREEZE_DAY = 2,
    ND_FREEZE_MONTH = 3,
    ND_FREEZE_BILL = 4,
    ND_FREEZE_INSTANT = 5
} nd_freeze_kind_t;

typedef struct nd_freeze_key {
    uint8_t kind;   /* nd_freeze_kind_t */
    uint8_t scheme; /* 0..7 for minute freeze, 0 otherwise */
} nd_freeze_key_t;

typedef struct nd_freeze_record_info {
    uint32_t save_index;     /* log area base */
    uint32_t sequence_index; /* sequence counter location */
    uint32_t capture_index;  /* capture object list location */
    uint32_t depth_index;    /* depth table location */
    uint32_t area_bytes;     /* raw record area capacity */
    uint32_t default_depth;
    uint8_t on_flash;
} nd_freeze_record_info_t;

/* Target-local data-view port. Possible implementations:
 * targets/metering/stategrid_single/app/freeze_data_adapter.c and the host fake in
 * tests/unit/test_freeze_data_port.c. -fstack-usage: callees are those two. */
typedef struct nd_freeze_data_port {
    /* Storage slots and area capacity for one freeze kind. */
    int (*record_info)(void *ctx, nd_freeze_key_t key,
                       nd_freeze_record_info_t *out);
    /* Encoded bytes of the capture items for one scheme: 5-byte sequence,
     * 5-byte time, then the stored length of each matching item. */
    int (*capture_bytes)(void *ctx, uint8_t scheme, const uint8_t *capture,
                         uint32_t *out);
    /* Create the freeze record; when NULL uses live data. */
    int (*record_create)(void *ctx, nd_freeze_key_t key,
                         const struct tm *when);
    /* Sequence field of the most recent stored minute-freeze record. */
    int (*last_sequence)(void *ctx, uint8_t scheme, uint32_t *out);
    /* Persisted before/after time-set markers decoded to epoch seconds. */
    int (*time_change_markers)(void *ctx, uint32_t *before_seconds,
                               uint32_t *after_seconds);
} nd_freeze_data_port_t;

/* Composition-root implementation; the table is static const. */
const nd_freeze_data_port_t *nd_freeze_data_port(void);

#endif /* ND_TARGET_STATEGRID_FREEZE_DATA_PORT_H */
