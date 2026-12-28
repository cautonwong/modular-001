#ifndef ND_CORE_RT_EVENTS_ND_RT_EVENTS_H
#define ND_CORE_RT_EVENTS_ND_RT_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#include "components/core/rt_sched/nd_rt_sched.h"

/*
 * Five event shapes (V18b / C47, C48) plus full diagnostics and a progress
 * evidence watchdog. Everything is fixed-size POD owned by the caller, with
 * no heap, no mutable globals and no callback function pointers.
 */
#define ND_EVT_STREAM_MAX_DEPTH 32u
#define ND_EVT_CMD_MAX_DEPTH 32u

typedef enum {
    ND_EVT_DROP_NEW = 0,
    ND_EVT_DROP_OLD = 1,
    ND_EVT_STREAM_DROP_NEW = ND_EVT_DROP_NEW,
    ND_EVT_STREAM_DROP_OLD = ND_EVT_DROP_OLD
} nd_evt_drop_policy_t;

typedef struct {
    uint32_t value;
    uint8_t dirty;
    uint32_t coalesced;
} nd_evt_latest_t;

typedef struct {
    uint32_t pending;
} nd_evt_edge_t;

typedef struct {
    uint32_t samples[ND_EVT_STREAM_MAX_DEPTH];
    uint32_t depth;
    uint32_t current;
    uint32_t head;
    uint32_t tail;
    uint32_t high_watermark;
    uint32_t rx;
    uint32_t dropped;
    uint32_t coalesced;
    nd_evt_drop_policy_t policy;
} nd_evt_stream_t;

typedef struct {
    uint32_t items[ND_EVT_CMD_MAX_DEPTH];
    uint32_t depth;
    uint32_t current;
    uint32_t head;
    uint32_t tail;
    uint32_t high_watermark;
    uint32_t rx;
    uint32_t dropped;
    uint32_t coalesced;
    nd_evt_drop_policy_t full_policy;
} nd_evt_cmd_queue_t;

typedef struct {
    uint32_t generation;
    uint32_t stale_count;
    uint32_t accepted_count;
} nd_evt_completion_t;

typedef struct {
    uint32_t required_mask;
    uint32_t seen_mask;
    uint32_t resets;
} nd_progress_wdog_t;

typedef struct {
    uint32_t depth;
    uint32_t current;
    uint32_t high_watermark;
    uint32_t rx;
    uint32_t dropped;
    uint32_t coalesced;
} nd_rt_queue_diag_t;

void nd_evt_latest_init(nd_evt_latest_t *latest);
void nd_evt_latest_publish(nd_evt_latest_t *latest, uint32_t value);
int nd_evt_latest_consume(nd_evt_latest_t *latest, uint32_t *value);

void nd_evt_edge_init(nd_evt_edge_t *edge);
void nd_evt_edge_raise(nd_evt_edge_t *edge, uint32_t delta);
uint32_t nd_evt_edge_take(nd_evt_edge_t *edge);

int nd_evt_stream_init(nd_evt_stream_t *stream, uint32_t depth,
                       nd_evt_drop_policy_t policy);
/* Returns 1 when enqueued, 0 when dropped, -1 for invalid arguments. */
int nd_evt_stream_push(nd_evt_stream_t *stream, uint32_t sample);
int nd_evt_stream_pop(nd_evt_stream_t *stream, uint32_t *sample);
void nd_evt_stream_diag(const nd_evt_stream_t *stream,
                        nd_rt_queue_diag_t *diag);

int nd_evt_cmd_queue_init(nd_evt_cmd_queue_t *queue, uint32_t depth,
                          nd_evt_drop_policy_t full_policy);
size_t nd_evt_cmd_queue_margin(const nd_evt_cmd_queue_t *queue);
int nd_evt_cmd_queue_push(nd_evt_cmd_queue_t *queue, uint32_t command);
int nd_evt_cmd_queue_pop(nd_evt_cmd_queue_t *queue, uint32_t *command);
void nd_evt_cmd_queue_diag(const nd_evt_cmd_queue_t *queue,
                           nd_rt_queue_diag_t *diag);

void nd_evt_completion_init(nd_evt_completion_t *completion,
                            uint32_t generation);
uint32_t nd_evt_completion_cancel(nd_evt_completion_t *completion);
int nd_evt_completion_complete(nd_evt_completion_t *completion,
                               uint32_t actual_generation);
/* Strict generation match: mismatch increments *stale_count and rejects. */
int nd_evt_completion_match(uint32_t expected_gen, uint32_t actual_gen,
                            uint32_t *stale_count);

void nd_progress_wdog_init(nd_progress_wdog_t *wdog, uint32_t required_mask);
void nd_progress_wdog_heartbeat(nd_progress_wdog_t *wdog,
                                uint32_t domain_bit);
int nd_progress_wdog_ready_and_reset(nd_progress_wdog_t *wdog,
                                     uint32_t *stalled_mask);

/*
 * Full queue and handler visibility dump using integer formatting only.
 * Returns the number of bytes actually written (excluding the trailing NUL);
 * output is always NUL terminated when cap > 0 and never writes past cap.
 */
size_t nd_rt_diag_dump(char *out, size_t cap,
                       const nd_rt_queue_diag_t *queues, size_t queue_count,
                       const nd_rt_sched_t *sched);

#endif
