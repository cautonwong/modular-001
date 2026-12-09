#ifndef ND_BLOCK_TRANSFER_H
#define ND_BLOCK_TRANSFER_H

#include <stdint.h>

/* DLMS/COSEM GET block transfer state machine for one association and one
 * object (docs/idis-block-transfer.md). The caller owns the storage; the
 * state stays opaque and no allocation happens here. */

typedef enum {
    ND_BT_IDLE = 0,
    ND_BT_ACTIVE = 1,
} nd_bt_state_t;

typedef struct {
    uint8_t active;        /* 0 = FALSE, 1 = TRUE */
    uint16_t total_blocks; /* TotalBlocks (> 0 when active) */
    uint32_t next_block;   /* 1 .. total_blocks + 1 (65536 is representable) */
} nd_bt_view_t;

typedef enum {
    ND_BT_OK = 0,      /* NextBlock(n) accepted; *is_last = !active */
    ND_BT_REJECT = -1, /* Invalid(n): state UNCHANGED */
} nd_bt_result_t;

#define ND_BT_STORAGE_BYTES 12u
typedef union {
    uint8_t bytes[ND_BT_STORAGE_BYTES];
    uintptr_t align;
} nd_bt_storage_t;

typedef struct nd_bt nd_bt_t;

static inline nd_bt_t *nd_bt_of(nd_bt_storage_t *storage)
{
    return (nd_bt_t *)(void *)storage;
}

/* Init: idle, no transfer. */
void nd_bt_init(nd_bt_t *bt);

/* Start: a new NORMAL GET. Rejects total_blocks == 0 and resets any transfer
 * in progress. Returns 0 when accepted, -1 when rejected. */
int nd_bt_start(nd_bt_t *bt, uint16_t total_blocks);

/* NextBlock(block_no): accepted only while active, for the expected block, and
 * within the transfer. A rejected block leaves the state unchanged. */
nd_bt_result_t nd_bt_next(nd_bt_t *bt, uint16_t block_no, uint8_t *is_last);

/* Consumer view of the transfer state. */
void nd_bt_view(const nd_bt_t *bt, nd_bt_view_t *view);

#endif
