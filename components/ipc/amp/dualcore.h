#ifndef ND_COMPONENTS_IPC_AMP_DUALCORE_H
#define ND_COMPONENTS_IPC_AMP_DUALCORE_H

#include <stdint.h>

#include "components/ipc/amp/generated/amp_ipc_ipc.h"

/* Dual-core AMP mailbox: one caller-owned shared-SRAM blob, two lock-free
 * SPSC rings and a boot/power handshake. The header has no pointer fields and
 * no storage of its own; each core binds to the same blob address in a
 * dedicated linker section. */

#define ND_AMP_SLOT_BYTES ND_AMP_IPC_CACHE_LINE
#define ND_AMP_RING_BYTES \
    (2u * ND_AMP_IPC_CACHE_LINE \
     + ND_AMP_IPC_RING_CAPACITY * ND_AMP_IPC_CACHE_LINE)
#define ND_AMP_IPC_BYTES (ND_AMP_IPC_CACHE_LINE + 2u * ND_AMP_RING_BYTES)

#define ND_AMP_MAGIC 0x4E44414Du /* "NDAM" */
#define ND_AMP_VERSION 1u

/* One cache-line-aligned slot. The generated struct is exactly one cache
 * line; the wrapper raises the alignment without touching the schema layout. */
typedef struct {
    _Alignas(ND_AMP_IPC_CACHE_LINE) nd_ipc_msg_t value;
} nd_amp_slot_t;

_Static_assert(sizeof(nd_ipc_msg_t) == ND_AMP_IPC_CACHE_LINE,
               "the IPC message must fill exactly one cache line");
_Static_assert(sizeof(nd_amp_slot_t) == ND_AMP_SLOT_BYTES,
               "the IPC slot must stay one cache line");
_Static_assert(_Alignof(nd_amp_slot_t) == ND_AMP_IPC_CACHE_LINE,
               "the IPC slot must be cache-line aligned");

typedef union {
    _Alignas(ND_AMP_IPC_CACHE_LINE) uint8_t bytes[ND_AMP_RING_BYTES];
    uint64_t align;
} nd_amp_ring_storage_t;

typedef union {
    _Alignas(ND_AMP_IPC_CACHE_LINE) uint8_t bytes[ND_AMP_IPC_BYTES];
    uint64_t align;
} nd_amp_ipc_storage_t;

_Static_assert(_Alignof(nd_amp_ipc_storage_t) == ND_AMP_IPC_CACHE_LINE,
               "caller storage must be cache-line aligned");

typedef struct nd_amp_ring nd_amp_ring_t;
typedef struct nd_amp_ipc nd_amp_ipc_t;

/* Producer/consumer endpoints are compiled into the caller, so a core cannot
 * send on the wrong ring by mistake. */
int nd_amp_core0_send(nd_amp_ipc_t *ipc, const nd_ipc_msg_t *message);
int nd_amp_core0_recv(nd_amp_ipc_t *ipc, nd_ipc_msg_t *message);
int nd_amp_core1_send(nd_amp_ipc_t *ipc, const nd_ipc_msg_t *message);
int nd_amp_core1_recv(nd_amp_ipc_t *ipc, nd_ipc_msg_t *message);

uint32_t nd_amp_core0_to_core1_count(const nd_amp_ipc_t *ipc);
uint32_t nd_amp_core1_to_core0_count(const nd_amp_ipc_t *ipc);

/* Primary core: lay out both rings and publish the control block. Returns
 * NULL when the blob is missing, misaligned or too small. */
nd_amp_ipc_t *nd_amp_ipc_init(nd_amp_ipc_storage_t *storage);

/* Secondary core: validate the published control block without rewriting it.
 * Returns NULL until the primary has initialized the blob. */
nd_amp_ipc_t *nd_amp_ipc_attach(nd_amp_ipc_storage_t *storage);

uint32_t nd_amp_ipc_version(const nd_amp_ipc_t *ipc);

/* Coordinated boot. The primary initializes shared SRAM, then releases Core 1;
 * Core 1 waits for the release and marks itself ready. */
int nd_amp_release_core1(nd_amp_ipc_t *ipc);
int nd_amp_core1_wait_release(nd_amp_ipc_t *ipc, uint32_t spins);
int nd_amp_core1_ready(nd_amp_ipc_t *ipc);
int nd_amp_core1_is_ready(const nd_amp_ipc_t *ipc);

/* Core 1 announces that its deterministic work is parked. Core 0 may gate the
 * Core 1 power domain only after it requests the gate, Core 1 parks (idle),
 * and both rings are empty. */
int nd_amp_core1_set_idle(nd_amp_ipc_t *ipc, int idle);
int nd_amp_core1_is_idle(const nd_amp_ipc_t *ipc);
/* Core 1 acknowledges the gate request after it has drained both rings and
 * parked; Core 0 may gate only after this ack. */
int nd_amp_core1_ack_gate(nd_amp_ipc_t *ipc);
int nd_amp_core0_gate_acked(const nd_amp_ipc_t *ipc);
int nd_amp_core0_request_gate(nd_amp_ipc_t *ipc);
int nd_amp_core0_release_gate(nd_amp_ipc_t *ipc);
int nd_amp_core0_gate_requested(const nd_amp_ipc_t *ipc);
int nd_amp_core0_can_gate(const nd_amp_ipc_t *ipc);

/* Standalone ring, used by the CBMC proof and by targets that need a single
 * direction. */
nd_amp_ring_t *nd_amp_ring_init(nd_amp_ring_storage_t *storage);
int nd_amp_ring_push(nd_amp_ring_t *ring, const nd_ipc_msg_t *message);
int nd_amp_ring_pop(nd_amp_ring_t *ring, nd_ipc_msg_t *message);
int nd_amp_ring_empty(const nd_amp_ring_t *ring);
uint32_t nd_amp_ring_count(const nd_amp_ring_t *ring);
uint32_t nd_amp_ring_capacity(const nd_amp_ring_t *ring);

/* Link-time hooks. The component provides no-op weak definitions; a target
 * with a D-Cache or a hardware mailbox overrides them. The shared SRAM region
 * is expected to be mapped non-cacheable; the hooks cover cacheable slot
 * buffers and the doorbell interrupt. */
void nd_port_ipc_dcache_clean(void *address, uint32_t bytes);
void nd_port_ipc_dcache_inv(void *address, uint32_t bytes);
void nd_port_ipc_doorbell_ring(void);

#endif
