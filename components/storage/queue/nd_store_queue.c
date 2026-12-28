#include "components/storage/queue/nd_store_queue.h"

#include <string.h>

#define ND_STORE_QUEUE_CACHE_ENTRIES 4u
#define ND_STORE_QUEUE_COMPLETIONS ND_STORE_QUEUE_MAX_DEPTH

typedef struct {
    uint16_t generation;
    int8_t status;
    uint8_t event_id;
} nd_store_queue_completion_t;

typedef struct {
    uint32_t key_hash;
    uint32_t offset;
    uint32_t content_hash;
    uint16_t len;
    uint8_t device_id;
    uint8_t valid;
} nd_store_queue_cache_entry_t;

struct nd_store_queue {
    const nd_store_queue_port_t *port;
    uint32_t sector_size;
    uint32_t sector_base;
    uint8_t depth;
    uint8_t preerase_sectors;
    uint8_t erase_device_id;
    uint8_t head;
    uint8_t count;
    uint8_t active_valid;
    uint8_t active_started;
    uint8_t active_phase;
    uint8_t active_erase_sector;
    uint8_t background_active;
    uint8_t background_sector;
    uint8_t cache_next;
    uint8_t sector_ready[ND_STORE_QUEUE_MAX_SECTORS];
    nd_store_queue_request_t ring[ND_STORE_QUEUE_MAX_DEPTH];
    nd_store_queue_request_t active;
    nd_store_queue_stats_t stats;
    nd_store_queue_cache_entry_t cache[ND_STORE_QUEUE_CACHE_ENTRIES];
    nd_store_queue_completion_t completions[ND_STORE_QUEUE_COMPLETIONS];
    uint8_t completion_head;
    uint8_t completion_count;
    uint32_t done_events;
};

_Static_assert(sizeof(struct nd_store_queue)
                   <= sizeof(nd_store_queue_storage_t),
               "store queue storage is too small");
_Static_assert(_Alignof(struct nd_store_queue)
                   <= _Alignof(nd_store_queue_storage_t),
               "store queue storage is under-aligned");

#if defined(__GNUC__) || defined(__clang__)
#define ND_STORE_QUEUE_WEAK __attribute__((weak))
#else
#define ND_STORE_QUEUE_WEAK
#endif

/*
 * Link-time specialization seam for a single product port (C16): the weak
 * fallback dispatches through the injected static table; a product with one
 * port may provide strong direct bindings so its call graph stays free of
 * indirect calls. Tests and multi-port hosts use the table fallback.
 */
ND_STORE_QUEUE_WEAK int nd_store_queue_port_write_start(
    const nd_store_queue_port_t *port, uint8_t device_id, uint32_t offset,
    const uint8_t *buf, uint16_t len, uint32_t now_us)
{
    return port->write_start(port->ctx, device_id, offset, buf, len, now_us);
}

ND_STORE_QUEUE_WEAK int nd_store_queue_port_write_step(
    const nd_store_queue_port_t *port, uint32_t now_us)
{
    return port->write_step(port->ctx, now_us);
}

ND_STORE_QUEUE_WEAK int nd_store_queue_port_erase_start(
    const nd_store_queue_port_t *port, uint8_t device_id, uint32_t offset,
    uint32_t len, uint32_t now_us)
{
    return port->erase_start(port->ctx, device_id, offset, len, now_us);
}

ND_STORE_QUEUE_WEAK int nd_store_queue_port_erase_step(
    const nd_store_queue_port_t *port, uint32_t now_us)
{
    return port->erase_step(port->ctx, now_us);
}

static uint8_t tier_rank(uint8_t tier)
{
    switch (tier) {
    case ND_STORE_TIER_S4:
        return 0u;
    case ND_STORE_TIER_S0:
        return 1u;
    case ND_STORE_TIER_S1:
        return 2u;
    case ND_STORE_TIER_S2:
        return 3u;
    default:
        return 4u;
    }
}

static uint8_t ring_index(const nd_store_queue_t *queue, uint8_t offset)
{
    uint16_t index = (uint16_t)queue->head + offset;

    if (index >= queue->depth) {
        index = (uint16_t)(index - queue->depth);
    }
    return (uint8_t)index;
}

static void remove_at(nd_store_queue_t *queue, uint8_t offset)
{
    while ((uint8_t)(offset + 1u) < queue->count) {
        uint8_t dst = ring_index(queue, offset);
        uint8_t src = ring_index(queue, (uint8_t)(offset + 1u));
        queue->ring[dst] = queue->ring[src];
        offset++;
    }
    queue->count--;
    queue->stats.current = (uint32_t)queue->count
                           + (uint32_t)queue->active_valid;
}

static uint32_t content_hash(const uint8_t *buf, uint16_t len)
{
    uint32_t hash = 2166136261u;

    for (uint16_t index = 0u; index < len; index++) {
        hash ^= buf[index];
        hash *= 16777619u;
    }
    return hash;
}

static int cache_matches(const nd_store_queue_t *queue,
                         const nd_store_queue_request_t *request,
                         uint32_t hash)
{
    for (uint8_t index = 0u; index < ND_STORE_QUEUE_CACHE_ENTRIES; index++) {
        const nd_store_queue_cache_entry_t *entry = &queue->cache[index];
        if (entry->valid != 0u && entry->device_id == request->device_id
            && entry->key_hash == request->key_hash
            && entry->offset == request->offset && entry->len == request->len
            && entry->content_hash == hash) {
            return 1;
        }
    }
    return 0;
}

static int range_overlaps(uint32_t a, uint32_t a_len, uint32_t b,
                          uint32_t b_len)
{
    return a <= b ? (b - a) < a_len : (a - b) < b_len;
}

static void cache_invalidate_range(nd_store_queue_t *queue, uint8_t device_id,
                                   uint32_t offset, uint32_t len)
{
    for (uint8_t index = 0u; index < ND_STORE_QUEUE_CACHE_ENTRIES; index++) {
        nd_store_queue_cache_entry_t *entry = &queue->cache[index];
        if (entry->valid != 0u && entry->device_id == device_id
            && range_overlaps(entry->offset, entry->len, offset, len)) {
            entry->valid = 0u;
        }
    }
}

static void cache_record(nd_store_queue_t *queue,
                         const nd_store_queue_request_t *request)
{
    uint32_t hash = content_hash(request->caller_buf, request->len);
    nd_store_queue_cache_entry_t *entry = NULL;

    for (uint8_t index = 0u; index < ND_STORE_QUEUE_CACHE_ENTRIES; index++) {
        nd_store_queue_cache_entry_t *candidate = &queue->cache[index];
        if (candidate->device_id == request->device_id
            && candidate->key_hash == request->key_hash
            && candidate->offset == request->offset
            && candidate->len == request->len) {
            entry = candidate;
            break;
        }
    }
    if (entry == NULL) {
        entry = &queue->cache[queue->cache_next];
        queue->cache_next = (uint8_t)((queue->cache_next + 1u)
                                      % ND_STORE_QUEUE_CACHE_ENTRIES);
    }
    entry->valid = 1u;
    entry->device_id = request->device_id;
    entry->key_hash = request->key_hash;
    entry->offset = request->offset;
    entry->len = request->len;
    entry->content_hash = hash;
}

static void push_completion(nd_store_queue_t *queue, uint8_t event_id,
                            uint16_t generation, int status)
{
    if (queue->completion_count < ND_STORE_QUEUE_COMPLETIONS) {
        uint8_t index = (uint8_t)((queue->completion_head
                                   + queue->completion_count)
                                  % ND_STORE_QUEUE_COMPLETIONS);
        queue->completions[index].event_id = event_id;
        queue->completions[index].generation = generation;
        queue->completions[index].status = (int8_t)status;
        queue->completion_count++;
    }
    queue->done_events |= 1u << (event_id & 31u);
}

static void complete_active(nd_store_queue_t *queue, int status, int skipped)
{
    if (!queue->active_valid) {
        return;
    }
    if (status == ND_STORE_QUEUE_OK) {
        queue->stats.completed++;
        if (skipped != 0) {
            queue->stats.skipped_unchanged++;
        }
    }
    push_completion(queue, queue->active.done_event_id,
                    queue->active.generation, status);
    queue->active_valid = 0u;
    queue->active_started = 0u;
    queue->active_phase = 0u;
    queue->stats.current = (uint32_t)queue->count;
}

static int managed_sector(const nd_store_queue_t *queue, uint32_t offset,
                          uint8_t *sector)
{
    uint32_t relative;
    uint32_t index;

    if (queue->preerase_sectors == 0u || queue->sector_size == 0u
        || offset < queue->sector_base) {
        return 0;
    }
    relative = offset - queue->sector_base;
    index = relative / queue->sector_size;
    if (index >= queue->preerase_sectors) {
        return 0;
    }
    *sector = (uint8_t)index;
    return 1;
}

static void start_active(nd_store_queue_t *queue, uint32_t now_us)
{
    nd_store_queue_request_t *request = &queue->active;
    uint8_t sector = 0u;

    if (request->op == ND_STORE_OP_WRITE) {
        uint32_t hash = content_hash(request->caller_buf, request->len);
        if (cache_matches(queue, request, hash) != 0) {
            complete_active(queue, ND_STORE_QUEUE_OK, 1);
            return;
        }
        if (managed_sector(queue, request->offset, &sector) != 0) {
            if (queue->sector_ready[sector] == 0u) {
                if (queue->port->erase_start == NULL
                    || nd_store_queue_port_erase_start(
                           queue->port, queue->erase_device_id,
                           queue->sector_base
                               + (uint32_t)sector * queue->sector_size,
                           queue->sector_size, now_us) != 0) {
                    complete_active(queue, ND_ERR_INVALID, 0);
                    return;
                }
                queue->active_erase_sector = sector;
                queue->active_phase = 2u;
                queue->active_started = 1u;
                return;
            }
            queue->sector_ready[sector] = 0u;
            if (queue->stats.preerased_ready > 0u) {
                queue->stats.preerased_ready--;
            }
        }
        if (nd_store_queue_port_write_start(
                queue->port, request->device_id, request->offset,
                request->caller_buf, request->len, now_us) != 0) {
            complete_active(queue, ND_ERR_INVALID, 0);
            return;
        }
        queue->active_phase = 1u;
        queue->active_started = 1u;
        return;
    }
    if (queue->port->erase_start == NULL
        || nd_store_queue_port_erase_start(
               queue->port, request->device_id, request->offset,
               request->len, now_us) != 0) {
        complete_active(queue, ND_ERR_INVALID, 0);
        return;
    }
    queue->active_phase = 3u;
    queue->active_started = 1u;
}

static void advance_active(nd_store_queue_t *queue, uint32_t now_us)
{
    if (!queue->active_started) {
        start_active(queue, now_us);
        return;
    }
    if (queue->active_phase == 1u) {
        int result = nd_store_queue_port_write_step(queue->port, now_us);
        if (result == 0) {
            return;
        }
        if (result < 0) {
            complete_active(queue, result, 0);
            return;
        }
        cache_record(queue, &queue->active);
        complete_active(queue, ND_STORE_QUEUE_OK, 0);
        return;
    }
    if (queue->active_phase == 2u || queue->active_phase == 3u) {
        int result = nd_store_queue_port_erase_step(queue->port, now_us);
        if (result == 0) {
            return;
        }
        if (result < 0) {
            complete_active(queue, result, 0);
            return;
        }
        if (queue->active_phase == 2u) {
            uint8_t sector = queue->active_erase_sector;
            if (sector < ND_STORE_QUEUE_MAX_SECTORS
                && queue->sector_ready[sector] == 0u) {
                queue->sector_ready[sector] = 1u;
                queue->stats.preerased_ready++;
            }
            if (sector < ND_STORE_QUEUE_MAX_SECTORS) {
                cache_invalidate_range(
                    queue, queue->erase_device_id,
                    queue->sector_base
                        + (uint32_t)sector * queue->sector_size,
                    queue->sector_size);
            }
            queue->active_started = 0u;
            queue->active_phase = 0u;
            return;
        }
        uint8_t sector = 0u;
        if (managed_sector(queue, queue->active.offset, &sector) != 0
            && sector < ND_STORE_QUEUE_MAX_SECTORS
            && queue->sector_ready[sector] == 0u) {
            queue->sector_ready[sector] = 1u;
            queue->stats.preerased_ready++;
        }
        cache_invalidate_range(queue, queue->active.device_id,
                               queue->active.offset, queue->active.len);
        complete_active(queue, ND_STORE_QUEUE_OK, 0);
        return;
    }
    complete_active(queue, ND_ERR_FAULT, 0);
}

static void advance_background(nd_store_queue_t *queue, uint32_t now_us)
{
    if (queue->preerase_sectors == 0u || queue->sector_size == 0u
        || queue->port->erase_start == NULL
        || queue->port->erase_step == NULL) {
        return;
    }
    if (queue->background_active) {
        int result = nd_store_queue_port_erase_step(queue->port, now_us);
        if (result == 0) {
            return;
        }
        if (result > 0 && queue->background_sector < ND_STORE_QUEUE_MAX_SECTORS
            && queue->sector_ready[queue->background_sector] == 0u) {
            queue->sector_ready[queue->background_sector] = 1u;
            queue->stats.preerased_ready++;
        }
        if (result > 0
            && queue->background_sector < ND_STORE_QUEUE_MAX_SECTORS) {
            cache_invalidate_range(
                queue, queue->erase_device_id,
                queue->sector_base
                    + (uint32_t)queue->background_sector
                          * queue->sector_size,
                queue->sector_size);
        }
        queue->background_active = 0u;
        return;
    }
    for (uint8_t sector = 0u; sector < queue->preerase_sectors; sector++) {
        if (sector >= ND_STORE_QUEUE_MAX_SECTORS
            || queue->sector_ready[sector] != 0u) {
            continue;
        }
        if (nd_store_queue_port_erase_start(
                queue->port, queue->erase_device_id,
                queue->sector_base + (uint32_t)sector * queue->sector_size,
                queue->sector_size, now_us) == 0) {
            queue->background_sector = sector;
            queue->background_active = 1u;
        }
        return;
    }
}

nd_store_queue_t *nd_store_queue_init(nd_store_queue_storage_t *storage,
                                      const nd_store_queue_config_t *config)
{
    struct nd_store_queue *queue;

    if (storage == NULL || config == NULL || config->port == NULL
        || config->port->write_start == NULL
        || config->port->write_step == NULL || config->depth == 0u
        || config->depth > ND_STORE_QUEUE_MAX_DEPTH
        || config->preerase_sectors > ND_STORE_QUEUE_MAX_SECTORS
        || (config->preerase_sectors > 0u
            && (config->sector_size == 0u
                || config->port->erase_start == NULL
                || config->port->erase_step == NULL))) {
        return NULL;
    }
    queue = (struct nd_store_queue *)(void *)storage;
    memset(queue, 0, sizeof(*queue));
    queue->port = config->port;
    queue->depth = config->depth;
    queue->preerase_sectors = config->preerase_sectors;
    queue->erase_device_id = config->erase_device_id;
    queue->sector_size = config->sector_size;
    queue->sector_base = config->sector_base;
    queue->stats.depth = (uint32_t)config->depth;
    return (nd_store_queue_t *)queue;
}

int nd_store_queue_submit(nd_store_queue_t *queue,
                          const nd_store_queue_request_t *request)
{
    if (queue == NULL || request == NULL || request->len == 0u
        || request->tier > ND_STORE_TIER_S4
        || request->full_policy >= 5u
        || (request->op != ND_STORE_OP_WRITE
            && request->op != ND_STORE_OP_ERASE)
        || (request->op == ND_STORE_OP_WRITE
            && request->caller_buf == NULL)) {
        return ND_ERR_INVALID;
    }
    queue->stats.rx_total++;
    for (uint8_t offset = 0u; offset < queue->count; offset++) {
        uint8_t index = ring_index(queue, offset);
        nd_store_queue_request_t *queued = &queue->ring[index];
        if (queued->device_id == request->device_id
            && queued->op == request->op
            && queued->key_hash == request->key_hash
            && queued->offset == request->offset
            && queued->len == request->len) {
            uint8_t tier = queued->tier;
            if (tier_rank(request->tier) < tier_rank(tier)) {
                tier = request->tier;
            }
            *queued = *request;
            queued->tier = tier;
            queue->stats.coalesced++;
            return ND_STORE_QUEUE_OK;
        }
    }
    if ((uint32_t)queue->count + (uint32_t)queue->active_valid
        >= queue->depth) {
        if (request->tier == ND_STORE_TIER_S0) {
            queue->stats.busy_rejects++;
            return ND_ERR_BUSY;
        }
        if (request->tier == ND_STORE_TIER_S4) {
            uint8_t victim = 0u;
            uint8_t victim_rank = 0u;
            int found = 0;
            for (uint8_t offset = 0u; offset < queue->count; offset++) {
                uint8_t index = ring_index(queue, offset);
                uint8_t tier = queue->ring[index].tier;
                uint8_t rank = tier_rank(tier);
                if (tier == ND_STORE_TIER_S0 || tier == ND_STORE_TIER_S4) {
                    continue;
                }
                if (!found || rank > victim_rank) {
                    found = 1;
                    victim = offset;
                    victim_rank = rank;
                }
            }
            if (!found) {
                queue->stats.busy_rejects++;
                return ND_ERR_BUSY;
            }
            remove_at(queue, victim);
            queue->stats.dropped++;
        } else {
            switch (request->full_policy) {
            case ND_STORE_POLICY_DROP_OLD: {
                uint8_t victim = 0u;
                int found = 0;
                for (uint8_t offset = 0u; offset < queue->count; offset++) {
                    uint8_t tier =
                        queue->ring[ring_index(queue, offset)].tier;
                    if (tier == ND_STORE_TIER_S0
                        || tier == ND_STORE_TIER_S4) {
                        continue;
                    }
                    victim = offset;
                    found = 1;
                    break;
                }
                if (!found) {
                    queue->stats.dropped++;
                    return ND_ERR_DROPPED;
                }
                remove_at(queue, victim);
                queue->stats.dropped++;
                break;
            }
            case ND_STORE_POLICY_BLOCK_TIMEOUT:
                queue->stats.busy_rejects++;
                return ND_ERR_BUSY;
            case ND_STORE_POLICY_FAULT:
                return ND_ERR_FAULT;
            case ND_STORE_POLICY_COALESCE:
            case ND_STORE_POLICY_DROP_NEW:
            default:
                queue->stats.dropped++;
                return ND_ERR_DROPPED;
            }
        }
    }
    {
        uint8_t tail = ring_index(queue, queue->count);
        queue->ring[tail] = *request;
        queue->count++;
        queue->stats.current = (uint32_t)queue->count
                               + (uint32_t)queue->active_valid;
        if (queue->stats.current > queue->stats.high_watermark) {
            queue->stats.high_watermark = queue->stats.current;
        }
    }
    return ND_STORE_QUEUE_OK;
}

static void pop_next(nd_store_queue_t *queue)
{
    if (queue->count == 0u) {
        return;
    }
    uint8_t best = 0u;
    uint8_t best_rank = tier_rank(queue->ring[ring_index(queue, 0u)].tier);
    for (uint8_t offset = 1u; offset < queue->count; offset++) {
        uint8_t rank =
            tier_rank(queue->ring[ring_index(queue, offset)].tier);
        if (rank < best_rank) {
            best = offset;
            best_rank = rank;
        }
    }
    queue->active = queue->ring[ring_index(queue, best)];
    queue->active_valid = 1u;
    queue->active_started = 0u;
    queue->active_phase = 0u;
    remove_at(queue, best);
    queue->stats.current = (uint32_t)queue->count + 1u;
}

int nd_store_queue_step(nd_store_queue_t *queue, uint32_t now_us,
                        uint32_t step_budget_us)
{
    if (queue == NULL) {
        return ND_ERR_INVALID;
    }
    if (queue->background_active != 0u) {
        advance_background(queue, now_us);
        return ND_STORE_QUEUE_OK;
    }
    if (!queue->active_valid) {
        if (queue->count > 0u) {
            pop_next(queue);
        } else {
            if (step_budget_us > 0u) {
                advance_background(queue, now_us);
            }
            return ND_STORE_QUEUE_OK;
        }
    }
    advance_active(queue, now_us);
    return ND_STORE_QUEUE_OK;
}

void nd_store_queue_stats(const nd_store_queue_t *queue,
                          nd_store_queue_stats_t *stats)
{
    if (stats == NULL) {
        return;
    }
    if (queue == NULL) {
        memset(stats, 0, sizeof(*stats));
        return;
    }
    *stats = queue->stats;
}

uint32_t nd_store_queue_done_events(const nd_store_queue_t *queue)
{
    return queue != NULL ? queue->done_events : 0u;
}

int nd_store_queue_poll_done(nd_store_queue_t *queue, uint8_t *done_event_id,
                             uint16_t *generation, int *status)
{
    if (queue == NULL || queue->completion_count == 0u) {
        return 0;
    }
    nd_store_queue_completion_t completion =
        queue->completions[queue->completion_head];
    queue->completion_head = (uint8_t)((queue->completion_head + 1u)
                                       % ND_STORE_QUEUE_COMPLETIONS);
    queue->completion_count--;
    if (done_event_id != NULL) {
        *done_event_id = completion.event_id;
    }
    if (generation != NULL) {
        *generation = completion.generation;
    }
    if (status != NULL) {
        *status = (int)completion.status;
    }
    int still_pending = 0;
    for (uint8_t index = 0u; index < queue->completion_count; index++) {
        uint8_t position = (uint8_t)((queue->completion_head + index)
                                     % ND_STORE_QUEUE_COMPLETIONS);
        if (queue->completions[position].event_id == completion.event_id) {
            still_pending = 1;
            break;
        }
    }
    if (!still_pending) {
        queue->done_events &= ~(1u << (completion.event_id & 31u));
    }
    return 1;
}

int nd_store_queue_empty(const nd_store_queue_t *queue)
{
    return queue == NULL
               || (queue->count == 0u && queue->active_valid == 0u);
}

int nd_store_queue_active(const nd_store_queue_t *queue)
{
    return queue != NULL && queue->active_valid != 0u;
}

void nd_store_queue_abort_active(nd_store_queue_t *queue)
{
    if (queue == NULL || !queue->active_valid) {
        return;
    }
    queue->stats.dropped++;
    queue->active_valid = 0u;
    queue->active_started = 0u;
    queue->active_phase = 0u;
    queue->stats.current = (uint32_t)queue->count;
}

void nd_store_queue_cancel(nd_store_queue_t *queue)
{
    if (queue == NULL) {
        return;
    }
    queue->stats.dropped += (uint32_t)queue->count
                            + (uint32_t)queue->active_valid;
    queue->active_valid = 0u;
    queue->active_started = 0u;
    queue->active_phase = 0u;
    queue->count = 0u;
    queue->head = 0u;
    queue->stats.current = 0u;
}
