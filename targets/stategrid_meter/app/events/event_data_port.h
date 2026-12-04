#ifndef ND_TARGET_STATEGRID_EVENT_DATA_PORT_H
#define ND_TARGET_STATEGRID_EVENT_DATA_PORT_H

#include <stdint.h>
#include <time.h>

/* The event module defines the record data it needs and the composition root
 * answers it. The semantic key is the record id from domain/events/event_id.h;
 * capture keys and wire OADs stay opaque to the module. */

typedef enum {
    ND_EVENT_MODE_START = 10,
    ND_EVENT_MODE_END = 11
} nd_event_mode_t;

typedef struct nd_event_clear_info {
    uint32_t save_index;     /* log area base */
    uint32_t sequence_index; /* sequence counter location */
    uint32_t *acc_time;      /* accumulated-time cell, may be NULL */
    uint8_t event_class;     /* wire class 3: clear active flag and duration */
} nd_event_clear_info_t;

/* Target-local data-view port (13 methods). Cardinality 1 in the image, but it
 * is a product view seam selected at link time; possible implementations:
 * targets/stategrid_meter/app/event_data_adapter.c and the host fake in
 * tests/unit/test_event_data_port.c. -fstack-usage: callees are those two.
 * TODO(W2-02): split the 13 methods into <=8 semantic groups. */
typedef struct nd_event_data_port {
    /* Start/end mode of a record. */
    int (*record_mode)(void *ctx, uint16_t record_id, uint8_t *mode);
    /* Log area of a record. */
    int (*record_slot)(void *ctx, uint16_t record_id, uint32_t *save_index);
    /* Capture keys for a record: list[0] is the count, then one key per
     * capture object. capacity is the number of uint32_t slots available. */
    int (*capture_list)(void *ctx, uint16_t record_id, uint32_t *list,
                        uint8_t capacity);
    /* Write one capture object into out. capture_key is an opaque key from
     * capture_list. Returns the bytes to advance, or -1. */
    int (*capture_value)(void *ctx, uint16_t record_id, uint32_t capture_key,
                         uint8_t mode, const uint8_t *payload, uint8_t *out,
                         uint16_t capacity);
    /* Read and advance the record sequence, packed big-endian into out[4]. */
    int (*sequence_next)(void *ctx, uint16_t record_id, uint8_t *out);
    /* Report state after a record was appended. */
    int (*report_committed)(void *ctx, uint16_t record_id);
    /* Wire OAD to record id; used by the mapper-facing clear entry. */
    int (*record_id_from_oad)(void *ctx, uint32_t oad, uint16_t *record_id);
    /* Storage cells needed to clear a record. */
    int (*clear_info)(void *ctx, uint16_t record_id,
                      nd_event_clear_info_t *out);
    /* Switch-event report bits and their 645 reflection. */
    int (*report_switch_cleared)(void *ctx, uint16_t record_id);
    /* Per-second 698 report state poll. */
    int (*report_poll)(void *ctx);
    /* Clear the 645 and 3320/2015 report state. */
    int (*report_state_clear)(void *ctx);
    /* Build the end-time capture payload; returns its byte length. */
    int (*close_payload)(void *ctx, const struct tm *when, uint8_t *out,
                         uint16_t capacity);
    /* Clear the 3011 active-report start/end bits. */
    int (*active_report_clear)(void *ctx);
} nd_event_data_port_t;

/* Composition-root implementation; the table is static const. */
const nd_event_data_port_t *nd_event_data_port(void);

#endif /* ND_TARGET_STATEGRID_EVENT_DATA_PORT_H */
