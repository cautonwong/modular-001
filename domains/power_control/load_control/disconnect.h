#ifndef ND_DOMAIN_LOAD_CONTROL_DISCONNECT_H
#define ND_DOMAIN_LOAD_CONTROL_DISCONNECT_H

#include <stdint.h>

#include "domains/common/calendar.h"

typedef enum {
    ND_DISCONNECT_DISCONNECTED = 0,
    ND_DISCONNECT_CONNECTED = 1,
    ND_DISCONNECT_READY_FOR_RECONNECTION = 2
} nd_disconnect_state_t;

typedef enum {
    ND_DISCONNECT_REMOTE_DISCONNECT,
    ND_DISCONNECT_REMOTE_RECONNECT,
    ND_DISCONNECT_MANUAL_DISCONNECT,
    ND_DISCONNECT_MANUAL_RECONNECT,
    ND_DISCONNECT_LOCAL_DISCONNECT,
    ND_DISCONNECT_LOCAL_RECONNECT
} nd_disconnect_trigger_t;

typedef struct nd_disconnect_snapshot nd_disconnect_snapshot_t;

/* RISC-V ILP32 aligns 64-bit types to 8 bytes and enums to 4, so its
 * opaque storage follows the wide-ABI sizing branch. */
#if UINTPTR_MAX > 0xFFFFFFFFu || (defined(__riscv) && __riscv_xlen == 32)
#define ND_DISCONNECT_SNAPSHOT_STORAGE_BYTES 20u
typedef union {
    uint8_t bytes[ND_DISCONNECT_SNAPSHOT_STORAGE_BYTES];
    uint32_t align;
} nd_disconnect_snapshot_storage_t;
#else
#define ND_DISCONNECT_SNAPSHOT_STORAGE_BYTES 12u
typedef union {
    uint8_t bytes[ND_DISCONNECT_SNAPSHOT_STORAGE_BYTES];
    uint16_t align;
} nd_disconnect_snapshot_storage_t;
#endif

static inline nd_disconnect_snapshot_t *
nd_disconnect_snapshot_of(nd_disconnect_snapshot_storage_t *storage)
{
    return (nd_disconnect_snapshot_t *)(void *)storage;
}

static inline const nd_disconnect_snapshot_t *
nd_disconnect_snapshot_of_const(const nd_disconnect_snapshot_storage_t *storage)
{
    return (const nd_disconnect_snapshot_t *)(const void *)storage;
}

typedef struct {
    nd_disconnect_state_t control_state;
    uint8_t output_state;
    uint8_t control_mode;
    nd_disconnect_trigger_t last_trigger;
    nd_datetime_t last_change;
} nd_disconnect_snapshot_view_t;

void nd_disconnect_snapshot_get(const nd_disconnect_snapshot_t *snapshot,
                                nd_disconnect_snapshot_view_t *view);
void nd_disconnect_snapshot_set(nd_disconnect_snapshot_t *snapshot,
                                const nd_disconnect_snapshot_view_t *view);

void nd_disconnect_init(nd_disconnect_snapshot_t *snapshot, uint8_t control_mode,
                        const nd_datetime_t *now);
int nd_disconnect_request(nd_disconnect_snapshot_t *snapshot,
                          nd_disconnect_trigger_t trigger,
                          const nd_datetime_t *now);
int nd_disconnect_set_output(nd_disconnect_snapshot_t *snapshot,
                             uint8_t output_state);

#endif
