#ifndef ND_TARGET_STATEGRID_EVENT_DATA_PORT_H
#define ND_TARGET_STATEGRID_EVENT_DATA_PORT_H

#include <stdint.h>
#include <time.h>

/* The event module defines the record data it needs and the composition root
 * answers it. The semantic key is the record id from domains/telemetry/events/event_id.h;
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

/* Event-record view, cardinality 1: the stategrid adapter implements these
 * directly over the product context and host tests link the same prototypes.
 * No runtime table. */
int nd_event_record_mode(void *ctx, uint16_t record_id, uint8_t *mode);
int nd_event_record_slot(void *ctx, uint16_t record_id, uint32_t *save_index);
/* Capture keys for a record: list[0] is the count, then one key per capture
 * object. capacity is the number of uint32_t slots available. */
int nd_event_capture_list(void *ctx, uint16_t record_id, uint32_t *list,
                          uint8_t capacity);
/* Write one capture object into out. capture_key is an opaque key from
 * nd_event_capture_list. Returns the bytes to advance, or -1. */
int nd_event_capture_value(void *ctx, uint16_t record_id, uint32_t capture_key,
                           uint8_t mode, const uint8_t *payload, uint8_t *out,
                           uint16_t capacity);
int nd_event_sequence_next(void *ctx, uint16_t record_id, uint8_t *out);
int nd_event_report_committed(void *ctx, uint16_t record_id);
/* The event record pass posts the record id instead of running the report
 * commit inline; the top-level loop calls the step once per pass and the
 * adapter runs nd_event_report_committed for the oldest pending id. */
int nd_event_report_commit_post(void *ctx, uint16_t record_id);
int nd_event_report_commit_step(void *ctx);
int nd_event_record_id_from_oad(void *ctx, uint32_t oad, uint16_t *record_id);
int nd_event_clear_info(void *ctx, uint16_t record_id,
                        nd_event_clear_info_t *out);
int nd_event_report_switch_cleared(void *ctx, uint16_t record_id);
int nd_event_report_poll(void *ctx);
int nd_event_report_state_clear(void *ctx);
int nd_event_close_payload(void *ctx, const struct tm *when, uint8_t *out,
                           uint16_t capacity);
int nd_event_active_report_clear(void *ctx);

#endif /* ND_TARGET_STATEGRID_EVENT_DATA_PORT_H */
