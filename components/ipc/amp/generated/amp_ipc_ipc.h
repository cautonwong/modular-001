/* Native C11 AMP IPC POD contract; layout invariants are static-asserted. */
#ifndef ND_SCHEMA_AMP_IPC_IPC_H
#define ND_SCHEMA_AMP_IPC_IPC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ND_AMP_IPC_SCHEMA_VERSION (1u)
#define ND_AMP_IPC_RING_CAPACITY  (8u)
#define ND_AMP_IPC_RING_MASK      (7u)
#define ND_AMP_IPC_CACHE_LINE     (64u)
_Static_assert((ND_AMP_IPC_RING_CAPACITY >= 2u) && ((ND_AMP_IPC_RING_CAPACITY & (ND_AMP_IPC_RING_CAPACITY - 1u)) == 0u), "IPC ring capacity must be power-of-two");

typedef struct {
    uint32_t seq;
    uint16_t kind;
    uint16_t flags;
    int32_t value;
    uint32_t stamp;
    uint8_t payload[48];
} nd_ipc_msg_t;

_Static_assert(sizeof(nd_ipc_msg_t) == 64u, "nd_ipc_msg_t sizeof drift");
_Static_assert(_Alignof(nd_ipc_msg_t) == 4u, "nd_ipc_msg_t alignof drift");
_Static_assert(offsetof(nd_ipc_msg_t, seq) == 0u, "nd_ipc_msg_t.seq offset drift");
_Static_assert(offsetof(nd_ipc_msg_t, kind) == 4u, "nd_ipc_msg_t.kind offset drift");
_Static_assert(offsetof(nd_ipc_msg_t, flags) == 6u, "nd_ipc_msg_t.flags offset drift");
_Static_assert(offsetof(nd_ipc_msg_t, value) == 8u, "nd_ipc_msg_t.value offset drift");
_Static_assert(offsetof(nd_ipc_msg_t, stamp) == 12u, "nd_ipc_msg_t.stamp offset drift");
_Static_assert(offsetof(nd_ipc_msg_t, payload) == 16u, "nd_ipc_msg_t.payload offset drift");

#ifdef __cplusplus
}
#endif

#endif /* ND_SCHEMA_AMP_IPC_IPC_H */
