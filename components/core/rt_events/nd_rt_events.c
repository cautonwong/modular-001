#include "components/core/rt_events/nd_rt_events.h"

#include <stddef.h>
#include <stdint.h>

static uint32_t evt_sat_add_u32(uint32_t value, uint32_t delta)
{
    if (delta > UINT32_MAX - value) {
        return UINT32_MAX;
    }
    return value + delta;
}

void nd_evt_latest_init(nd_evt_latest_t *latest)
{
    if (latest == NULL) {
        return;
    }
    latest->value = 0u;
    latest->dirty = 0u;
    latest->coalesced = 0u;
}

void nd_evt_latest_publish(nd_evt_latest_t *latest, uint32_t value)
{
    if (latest == NULL) {
        return;
    }
    if (latest->dirty != 0u) {
        latest->coalesced = evt_sat_add_u32(latest->coalesced, 1u);
    }
    latest->value = value;
    latest->dirty = 1u;
}

int nd_evt_latest_consume(nd_evt_latest_t *latest, uint32_t *value)
{
    if (latest == NULL || latest->dirty == 0u) {
        return 0;
    }
    if (value != NULL) {
        *value = latest->value;
    }
    latest->dirty = 0u;
    return 1;
}

void nd_evt_edge_init(nd_evt_edge_t *edge)
{
    if (edge == NULL) {
        return;
    }
    edge->pending = 0u;
}

void nd_evt_edge_raise(nd_evt_edge_t *edge, uint32_t delta)
{
    if (edge == NULL) {
        return;
    }
    edge->pending = evt_sat_add_u32(edge->pending, delta);
}

uint32_t nd_evt_edge_take(nd_evt_edge_t *edge)
{
    uint32_t value;
    if (edge == NULL) {
        return 0u;
    }
    value = edge->pending;
    edge->pending = 0u;
    return value;
}

static void stream_reset_fields(nd_evt_stream_t *stream)
{
    stream->depth = 0u;
    stream->current = 0u;
    stream->head = 0u;
    stream->tail = 0u;
    stream->high_watermark = 0u;
    stream->rx = 0u;
    stream->dropped = 0u;
    stream->coalesced = 0u;
    stream->policy = ND_EVT_DROP_NEW;
    for (uint32_t index = 0u; index < ND_EVT_STREAM_MAX_DEPTH; index++) {
        stream->samples[index] = 0u;
    }
}

int nd_evt_stream_init(nd_evt_stream_t *stream, uint32_t depth,
                       nd_evt_drop_policy_t policy)
{
    if (stream == NULL || depth == 0u || depth > ND_EVT_STREAM_MAX_DEPTH
        || (policy != ND_EVT_DROP_NEW && policy != ND_EVT_DROP_OLD)) {
        return -1;
    }
    stream_reset_fields(stream);
    stream->depth = depth;
    stream->policy = policy;
    return 0;
}

int nd_evt_stream_push(nd_evt_stream_t *stream, uint32_t sample)
{
    if (stream == NULL || stream->depth == 0u
        || stream->depth > ND_EVT_STREAM_MAX_DEPTH) {
        return -1;
    }
    stream->rx = evt_sat_add_u32(stream->rx, 1u);
    if (stream->current >= stream->depth) {
        stream->dropped = evt_sat_add_u32(stream->dropped, 1u);
        if (stream->policy != ND_EVT_DROP_OLD) {
            return 0;
        }
        stream->head = (stream->head + 1u) % stream->depth;
        stream->current--;
    }
    stream->samples[stream->tail] = sample;
    stream->tail = (stream->tail + 1u) % stream->depth;
    stream->current++;
    if (stream->current > stream->high_watermark) {
        stream->high_watermark = stream->current;
    }
    return 1;
}

int nd_evt_stream_pop(nd_evt_stream_t *stream, uint32_t *sample)
{
    if (stream == NULL || stream->depth == 0u || stream->current == 0u
        || sample == NULL) {
        return 0;
    }
    *sample = stream->samples[stream->head];
    stream->head = (stream->head + 1u) % stream->depth;
    stream->current--;
    return 1;
}

void nd_evt_stream_diag(const nd_evt_stream_t *stream,
                        nd_rt_queue_diag_t *diag)
{
    if (diag == NULL) {
        return;
    }
    if (stream == NULL) {
        diag->depth = 0u;
        diag->current = 0u;
        diag->high_watermark = 0u;
        diag->rx = 0u;
        diag->dropped = 0u;
        diag->coalesced = 0u;
        return;
    }
    diag->depth = stream->depth;
    diag->current = stream->current;
    diag->high_watermark = stream->high_watermark;
    diag->rx = stream->rx;
    diag->dropped = stream->dropped;
    diag->coalesced = stream->coalesced;
}

static void cmd_reset_fields(nd_evt_cmd_queue_t *queue)
{
    queue->depth = 0u;
    queue->current = 0u;
    queue->head = 0u;
    queue->tail = 0u;
    queue->high_watermark = 0u;
    queue->rx = 0u;
    queue->dropped = 0u;
    queue->coalesced = 0u;
    queue->full_policy = ND_EVT_DROP_NEW;
    for (uint32_t index = 0u; index < ND_EVT_CMD_MAX_DEPTH; index++) {
        queue->items[index] = 0u;
    }
}

int nd_evt_cmd_queue_init(nd_evt_cmd_queue_t *queue, uint32_t depth,
                          nd_evt_drop_policy_t full_policy)
{
    if (queue == NULL || depth == 0u || depth > ND_EVT_CMD_MAX_DEPTH
        || (full_policy != ND_EVT_DROP_NEW
            && full_policy != ND_EVT_DROP_OLD)) {
        return -1;
    }
    cmd_reset_fields(queue);
    queue->depth = depth;
    queue->full_policy = full_policy;
    return 0;
}

size_t nd_evt_cmd_queue_margin(const nd_evt_cmd_queue_t *queue)
{
    if (queue == NULL || queue->depth == 0u || queue->current >= queue->depth) {
        return 0u;
    }
    return (size_t)(queue->depth - queue->current);
}

int nd_evt_cmd_queue_push(nd_evt_cmd_queue_t *queue, uint32_t command)
{
    if (queue == NULL || queue->depth == 0u
        || queue->depth > ND_EVT_CMD_MAX_DEPTH) {
        return -1;
    }
    queue->rx = evt_sat_add_u32(queue->rx, 1u);
    if (queue->current >= queue->depth) {
        queue->dropped = evt_sat_add_u32(queue->dropped, 1u);
        if (queue->full_policy != ND_EVT_DROP_OLD) {
            return 0;
        }
        queue->head = (queue->head + 1u) % queue->depth;
        queue->current--;
    }
    queue->items[queue->tail] = command;
    queue->tail = (queue->tail + 1u) % queue->depth;
    queue->current++;
    if (queue->current > queue->high_watermark) {
        queue->high_watermark = queue->current;
    }
    return 1;
}

int nd_evt_cmd_queue_pop(nd_evt_cmd_queue_t *queue, uint32_t *command)
{
    if (queue == NULL || queue->depth == 0u || queue->current == 0u
        || command == NULL) {
        return 0;
    }
    *command = queue->items[queue->head];
    queue->head = (queue->head + 1u) % queue->depth;
    queue->current--;
    return 1;
}

void nd_evt_cmd_queue_diag(const nd_evt_cmd_queue_t *queue,
                           nd_rt_queue_diag_t *diag)
{
    if (diag == NULL) {
        return;
    }
    if (queue == NULL) {
        diag->depth = 0u;
        diag->current = 0u;
        diag->high_watermark = 0u;
        diag->rx = 0u;
        diag->dropped = 0u;
        diag->coalesced = 0u;
        return;
    }
    diag->depth = queue->depth;
    diag->current = queue->current;
    diag->high_watermark = queue->high_watermark;
    diag->rx = queue->rx;
    diag->dropped = queue->dropped;
    diag->coalesced = queue->coalesced;
}

void nd_evt_completion_init(nd_evt_completion_t *completion,
                            uint32_t generation)
{
    if (completion == NULL) {
        return;
    }
    completion->generation = generation;
    completion->stale_count = 0u;
    completion->accepted_count = 0u;
}

uint32_t nd_evt_completion_cancel(nd_evt_completion_t *completion)
{
    if (completion == NULL) {
        return 0u;
    }
    completion->generation = evt_sat_add_u32(completion->generation, 1u);
    return completion->generation;
}

int nd_evt_completion_match(uint32_t expected_gen, uint32_t actual_gen,
                            uint32_t *stale_count)
{
    if (expected_gen == actual_gen) {
        return 1;
    }
    if (stale_count != NULL) {
        *stale_count = evt_sat_add_u32(*stale_count, 1u);
    }
    return 0;
}

int nd_evt_completion_complete(nd_evt_completion_t *completion,
                               uint32_t actual_generation)
{
    if (completion == NULL) {
        return 0;
    }
    if (nd_evt_completion_match(completion->generation, actual_generation,
                                &completion->stale_count) == 0) {
        return 0;
    }
    completion->accepted_count =
        evt_sat_add_u32(completion->accepted_count, 1u);
    return 1;
}

void nd_progress_wdog_init(nd_progress_wdog_t *wdog, uint32_t required_mask)
{
    if (wdog == NULL) {
        return;
    }
    wdog->required_mask = required_mask;
    wdog->seen_mask = 0u;
    wdog->resets = 0u;
}

void nd_progress_wdog_heartbeat(nd_progress_wdog_t *wdog,
                                uint32_t domain_bit)
{
    if (wdog == NULL) {
        return;
    }
    wdog->seen_mask |= domain_bit & wdog->required_mask;
}

int nd_progress_wdog_ready_and_reset(nd_progress_wdog_t *wdog,
                                     uint32_t *stalled_mask)
{
    uint32_t missing;
    if (stalled_mask != NULL) {
        *stalled_mask = 0u;
    }
    if (wdog == NULL || wdog->required_mask == 0u) {
        return 0;
    }
    missing = wdog->required_mask & ~wdog->seen_mask;
    if (missing != 0u) {
        if (stalled_mask != NULL) {
            *stalled_mask = missing;
        }
        return 0;
    }
    wdog->seen_mask = 0u;
    wdog->resets = evt_sat_add_u32(wdog->resets, 1u);
    return 1;
}

typedef struct {
    char *out;
    size_t cap;
    size_t total;
} diag_writer_t;

static void emit_char(diag_writer_t *writer, char ch)
{
    if (writer->out != NULL && writer->cap > 0u
        && writer->total < writer->cap - 1u) {
        writer->out[writer->total] = ch;
    }
    if (writer->total < SIZE_MAX) {
        writer->total++;
    }
}

static void emit_str(diag_writer_t *writer, const char *text)
{
    if (text == NULL) {
        text = "?";
    }
    while (*text != '\0') {
        emit_char(writer, *text);
        text++;
    }
}

static void emit_u32(diag_writer_t *writer, uint32_t value)
{
    char digits[10];
    uint32_t count = 0u;
    if (value == 0u) {
        emit_char(writer, '0');
        return;
    }
    while (value > 0u) {
        digits[count] = (char)('0' + (value % 10u));
        count++;
        value /= 10u;
    }
    while (count > 0u) {
        count--;
        emit_char(writer, digits[count]);
    }
}

static void emit_size(diag_writer_t *writer, size_t value)
{
    if (value > (size_t)UINT32_MAX) {
        emit_u32(writer, UINT32_MAX);
        return;
    }
    emit_u32(writer, (uint32_t)value);
}

size_t nd_rt_diag_dump(char *out, size_t cap,
                       const nd_rt_queue_diag_t *queues, size_t queue_count,
                       const nd_rt_sched_t *sched)
{
    diag_writer_t writer;
    uint32_t task_count;

    writer.out = out;
    writer.cap = cap;
    writer.total = 0u;
    if (queues == NULL) {
        queue_count = 0u;
    }
    task_count = nd_rt_sched_task_count(sched);
    emit_str(&writer, "diag queues=");
    emit_size(&writer, queue_count);
    emit_str(&writer, " tasks=");
    emit_u32(&writer, task_count);
    emit_char(&writer, '\n');
    for (size_t index = 0u; index < queue_count; index++) {
        emit_str(&writer, "queue[");
        emit_size(&writer, index);
        emit_str(&writer, "] depth=");
        emit_u32(&writer, queues[index].depth);
        emit_str(&writer, " current=");
        emit_u32(&writer, queues[index].current);
        emit_str(&writer, " high_watermark=");
        emit_u32(&writer, queues[index].high_watermark);
        emit_str(&writer, " rx=");
        emit_u32(&writer, queues[index].rx);
        emit_str(&writer, " dropped=");
        emit_u32(&writer, queues[index].dropped);
        emit_str(&writer, " coalesced=");
        emit_u32(&writer, queues[index].coalesced);
        emit_char(&writer, '\n');
    }
    emit_str(&writer, "sched util_permille=");
    emit_u32(&writer, nd_rt_sched_utilization_permille(sched));
    emit_str(&writer, " measured_permille=");
    emit_u32(&writer, nd_rt_sched_measured_utilization_permille(sched));
    emit_str(&writer, " flags=");
    emit_u32(&writer, nd_rt_sched_flags(sched));
    emit_char(&writer, '\n');
    for (uint32_t index = 0u; index < task_count; index++) {
        const nd_rt_task_desc_t *desc =
            nd_rt_sched_task_desc(sched, index);
        nd_rt_sched_task_stats_t stats;
        uint32_t handler_util = 0u;
        if (desc != NULL && desc->period_us != 0u) {
            uint64_t util = ((uint64_t)desc->declared_max_us * 1000u)
                            / (uint64_t)desc->period_us;
            handler_util = util > (uint64_t)UINT32_MAX
                ? UINT32_MAX : (uint32_t)util;
        }
        if (nd_rt_sched_task_stats(sched, index, &stats) != 0) {
            stats.invocations = 0u;
            stats.max_us = 0u;
            stats.total_us = 0u;
            stats.overrun = 0u;
            stats.slip = 0u;
        }
        emit_str(&writer, "handler[");
        emit_u32(&writer, index);
        emit_str(&writer, "] name=");
        emit_str(&writer, desc != NULL ? desc->name : NULL);
        emit_str(&writer, " invocations=");
        emit_u32(&writer, stats.invocations);
        emit_str(&writer, " max_us=");
        emit_u32(&writer, stats.max_us);
        emit_str(&writer, " total_us=");
        emit_u32(&writer, stats.total_us);
        emit_str(&writer, " overrun=");
        emit_u32(&writer, stats.overrun);
        emit_str(&writer, " slip=");
        emit_u32(&writer, stats.slip);
        emit_str(&writer, " util_permille=");
        emit_u32(&writer, handler_util);
        emit_char(&writer, '\n');
    }
    if (cap > 0u && out != NULL) {
        size_t end = writer.total < cap ? writer.total : cap - 1u;
        out[end] = '\0';
        return end;
    }
    return 0u;
}
