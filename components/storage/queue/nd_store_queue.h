#ifndef ND_COMPONENTS_STORAGE_QUEUE_ND_STORE_QUEUE_H
#define ND_COMPONENTS_STORAGE_QUEUE_ND_STORE_QUEUE_H

#include <stddef.h>
#include <stdint.h>

/*
 * Static asynchronous storage commit queue. The caller owns the storage and
 * every byte of payload; the queue only holds POD descriptors and never calls
 * a completion callback. Completion is observed through static done_event_id
 * bits and a generation number so a late result cannot be mistaken for the
 * current request.
 */
#define ND_STORE_QUEUE_MAX_DEPTH 8u
#define ND_STORE_QUEUE_MAX_SECTORS 4u
#define ND_STORE_QUEUE_STORAGE_BYTES 512u

typedef enum {
    ND_STORE_QUEUE_OK = 0,
    ND_ERR_BUSY = -1,
    ND_ERR_DROPPED = -2,
    ND_ERR_INVALID = -3,
    ND_ERR_FAULT = -4
} nd_store_queue_status_t;

typedef enum {
    ND_STORE_TIER_S0 = 0,
    ND_STORE_TIER_S1,
    ND_STORE_TIER_S2,
    ND_STORE_TIER_S3,
    ND_STORE_TIER_S4
} nd_store_tier_t;

typedef enum {
    ND_STORE_POLICY_COALESCE = 0,
    ND_STORE_POLICY_DROP_NEW,
    ND_STORE_POLICY_DROP_OLD,
    ND_STORE_POLICY_BLOCK_TIMEOUT,
    ND_STORE_POLICY_FAULT
} nd_store_full_policy_t;

typedef enum {
    ND_STORE_OP_WRITE = 0,
    ND_STORE_OP_ERASE
} nd_store_op_t;

/* Fixed POD request descriptor. It intentionally carries no callback. */
typedef struct {
    uint8_t device_id;
    uint8_t op;
    uint8_t tier;
    uint8_t full_policy;
    uint32_t key_hash;
    uint32_t offset;
    uint16_t len;
    uint8_t *caller_buf;
    uint16_t generation;
    uint8_t done_event_id;
} nd_store_queue_request_t;

typedef struct {
    uint32_t depth;
    uint32_t current;
    uint32_t high_watermark;
    uint32_t rx_total;
    uint32_t completed;
    uint32_t dropped;
    uint32_t coalesced;
    uint32_t skipped_unchanged;
    uint32_t preerased_ready;
    uint32_t busy_rejects;
} nd_store_queue_stats_t;

/* Consumer storage port: four methods, injected as a static table by the
 * composition root. step returns 1 done, 0 pending, -1 failed. */
typedef struct {
    void *ctx;
    int (*write_start)(void *ctx, uint8_t device_id, uint32_t offset,
                       const uint8_t *buf, uint16_t len, uint32_t now_us);
    int (*write_step)(void *ctx, uint32_t now_us);
    int (*erase_start)(void *ctx, uint8_t device_id, uint32_t offset,
                       uint32_t len, uint32_t now_us);
    int (*erase_step)(void *ctx, uint32_t now_us);
} nd_store_queue_port_t;

typedef struct {
    const nd_store_queue_port_t *port;
    uint8_t depth;
    uint8_t preerase_sectors;
    uint8_t erase_device_id;
    uint32_t sector_size;
    uint32_t sector_base;
} nd_store_queue_config_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_STORE_QUEUE_STORAGE_BYTES];
} nd_store_queue_storage_t;

_Static_assert(sizeof(nd_store_queue_storage_t) >= ND_STORE_QUEUE_STORAGE_BYTES,
               "store queue storage must reserve the full opaque box");
_Static_assert(_Alignof(nd_store_queue_storage_t) >= 8u,
               "store queue storage must keep 64-bit alignment");

typedef struct nd_store_queue nd_store_queue_t;

nd_store_queue_t *nd_store_queue_init(nd_store_queue_storage_t *storage,
                                      const nd_store_queue_config_t *config);
int nd_store_queue_submit(nd_store_queue_t *queue,
                          const nd_store_queue_request_t *request);
int nd_store_queue_step(nd_store_queue_t *queue, uint32_t now_us,
                        uint32_t step_budget_us);
void nd_store_queue_stats(const nd_store_queue_t *queue,
                          nd_store_queue_stats_t *stats);
uint32_t nd_store_queue_done_events(const nd_store_queue_t *queue);
int nd_store_queue_poll_done(nd_store_queue_t *queue, uint8_t *done_event_id,
                             uint16_t *generation, int *status);
int nd_store_queue_empty(const nd_store_queue_t *queue);
int nd_store_queue_active(const nd_store_queue_t *queue);
void nd_store_queue_abort_active(nd_store_queue_t *queue);
void nd_store_queue_cancel(nd_store_queue_t *queue);

/* Single-product link-time port binding seam; weak table dispatch fallback. */
int nd_store_queue_port_write_start(const nd_store_queue_port_t *port,
                                    uint8_t device_id, uint32_t offset,
                                    const uint8_t *buf, uint16_t len,
                                    uint32_t now_us);
int nd_store_queue_port_write_step(const nd_store_queue_port_t *port,
                                   uint32_t now_us);
int nd_store_queue_port_erase_start(const nd_store_queue_port_t *port,
                                    uint8_t device_id, uint32_t offset,
                                    uint32_t len, uint32_t now_us);
int nd_store_queue_port_erase_step(const nd_store_queue_port_t *port,
                                   uint32_t now_us);

#endif
