#include "components/ipc/amp/dualcore.h"

#include <stddef.h>

/* Cache-line layout:
 *   ring: [head|capacity|mask] line, [tail] line, slots[]
 *   ipc:  [control] line, ring0, ring1
 * The producer owns head, the consumer owns tail; the two never share a
 * cache line, so a clean/invalidate of one does not evict the other. */
struct nd_amp_ring {
    _Alignas(ND_AMP_IPC_CACHE_LINE) volatile uint32_t head;
    volatile uint32_t capacity;
    volatile uint32_t mask;
    _Alignas(ND_AMP_IPC_CACHE_LINE) volatile uint32_t tail;
    _Alignas(ND_AMP_IPC_CACHE_LINE) nd_amp_slot_t slots[ND_AMP_IPC_RING_CAPACITY];
};

struct nd_amp_ipc {
    _Alignas(ND_AMP_IPC_CACHE_LINE) volatile uint32_t magic;
    volatile uint32_t version;
    volatile uint32_t core1_release;
    volatile uint32_t core1_ready;
    volatile uint32_t core1_idle;
    volatile uint32_t core0_gate;
    volatile uint32_t core1_gate_ack;
    volatile uint32_t core0_gate_epoch; /* advances on every 0 -> 1 gate */
    _Alignas(ND_AMP_IPC_CACHE_LINE) struct nd_amp_ring core0_to_core1;
    _Alignas(ND_AMP_IPC_CACHE_LINE) struct nd_amp_ring core1_to_core0;
};

_Static_assert(sizeof(struct nd_amp_ring) == ND_AMP_RING_BYTES,
               "ring layout must match the published storage size");
_Static_assert(sizeof(struct nd_amp_ipc) <= ND_AMP_IPC_BYTES,
               "IPC control block exceeds the caller storage");
_Static_assert(_Alignof(struct nd_amp_ipc) == ND_AMP_IPC_CACHE_LINE,
               "the IPC control block must stay cache-line aligned");

#if defined(ND_AMP_NO_ATOMICS)
/* CBMC is single-threaded and only checks bounds and index arithmetic. */
static void barrier_dmb(void)
{
}

static void barrier_dsb(void)
{
}
#elif defined(__arm__)
static void barrier_dmb(void)
{
    __asm volatile("dmb" ::: "memory");
}

static void barrier_dsb(void)
{
    __asm volatile("dsb" ::: "memory");
}
#else
/* The generic atomics build to an inline fence; keep the call sites explicit
 * so RISC-V stack-usage call-graph records carry the zero-byte barrier
 * frames instead of an inlined edge with no frame. */
static void barrier_dmb(void) __attribute__((noinline));
static void barrier_dsb(void) __attribute__((noinline));

static void barrier_dmb(void)
{
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
}

static void barrier_dsb(void)
{
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    /* Keep the two barriers distinct under identical-code folding. */
    __asm volatile("" ::: "memory");
}
#endif

static uint32_t load_acquire(const volatile uint32_t *value)
{
    uint32_t loaded = *value;
    barrier_dmb();
    return loaded;
}

static void store_release(volatile uint32_t *target, uint32_t value)
{
    barrier_dmb();
    *target = value;
    barrier_dsb();
}

static void cache_clean_line(const volatile void *address, uint32_t bytes)
{
    nd_port_ipc_dcache_clean((void *)(uintptr_t)address, bytes);
}

static void cache_inv_line(const volatile void *address, uint32_t bytes)
{
    nd_port_ipc_dcache_inv((void *)(uintptr_t)address, bytes);
}

static void ring_reset(struct nd_amp_ring *ring)
{
    ring->head = 0u;
    ring->tail = 0u;
    ring->capacity = ND_AMP_IPC_RING_CAPACITY;
    ring->mask = ND_AMP_IPC_RING_MASK;
}

/* A retained blob is only trustworthy when both rings still carry the
 * published geometry and a used count that fits it; a torn warm reset
 * otherwise indexes past the ring on the first push. */
static int ring_geometry_ok(const struct nd_amp_ring *ring)
{
    return ring->capacity == ND_AMP_IPC_RING_CAPACITY
           && ring->mask == ND_AMP_IPC_RING_MASK
           && (uint32_t)(ring->head - ring->tail)
                  <= ND_AMP_IPC_RING_CAPACITY;
}

static uint32_t ring_used(const struct nd_amp_ring *ring)
{
    /* Read head, tail, then head again: the producer only moves head, so a
     * stable head makes head-tail a consistent count. A moving snapshot is
     * retried, and the result is clamped to the capacity so a preempted read
     * can never underflow to UINT32_MAX. */
    for (uint32_t attempt = 0u; attempt < 4u; attempt++) {
        uint32_t head = load_acquire(&ring->head);
        uint32_t tail = load_acquire(&ring->tail);
        uint32_t again = load_acquire(&ring->head);

        if (head == again) {
            uint32_t used = head - tail;
            return used <= ring->capacity ? used : ring->capacity;
        }
    }
    return ring->capacity;
}

int nd_amp_ring_push(nd_amp_ring_t *ring, const nd_ipc_msg_t *message)
{
    uint32_t head;
    uint32_t tail;
    nd_amp_slot_t *slot;

    if (ring == NULL || message == NULL) {
        return -1;
    }
    head = ring->head;
    cache_inv_line(&ring->tail, ND_AMP_IPC_CACHE_LINE);
    tail = load_acquire(&ring->tail);
    if (head - tail >= ring->capacity) {
        return -1;
    }
    slot = &ring->slots[head & ring->mask];
    slot->value = *message;
    cache_clean_line(&slot->value, sizeof(slot->value));
    store_release(&ring->head, head + 1u);
    cache_clean_line(&ring->head, ND_AMP_IPC_CACHE_LINE);
    nd_port_ipc_doorbell_ring();
    return 0;
}

int nd_amp_ring_pop(nd_amp_ring_t *ring, nd_ipc_msg_t *message)
{
    uint32_t head;
    uint32_t tail;
    nd_amp_slot_t *slot;

    if (ring == NULL || message == NULL) {
        return 0;
    }
    tail = ring->tail;
    cache_inv_line(&ring->head, ND_AMP_IPC_CACHE_LINE);
    head = load_acquire(&ring->head);
    if (head == tail) {
        return 0;
    }
    slot = &ring->slots[tail & ring->mask];
    cache_inv_line(&slot->value, sizeof(slot->value));
    *message = slot->value;
    store_release(&ring->tail, tail + 1u);
    cache_clean_line(&ring->tail, ND_AMP_IPC_CACHE_LINE);
    return 1;
}

int nd_amp_ring_empty(const nd_amp_ring_t *ring)
{
    if (ring == NULL) {
        return 1;
    }
    return ring_used(ring) == 0u;
}

uint32_t nd_amp_ring_count(const nd_amp_ring_t *ring)
{
    if (ring == NULL) {
        return 0u;
    }
    return ring_used(ring);
}

uint32_t nd_amp_ring_capacity(const nd_amp_ring_t *ring)
{
    return ring == NULL ? 0u : ring->capacity;
}

nd_amp_ring_t *nd_amp_ring_init(nd_amp_ring_storage_t *storage)
{
    if (storage == NULL
        || ((uintptr_t)storage % (uintptr_t)ND_AMP_IPC_CACHE_LINE) != 0u) {
        return NULL;
    }
    struct nd_amp_ring *ring = (struct nd_amp_ring *)(void *)storage->bytes;
    ring_reset(ring);
    barrier_dsb();
    return ring;
}

nd_amp_ipc_t *nd_amp_ipc_init(nd_amp_ipc_storage_t *storage)
{
    struct nd_amp_ipc *ipc;

    if (storage == NULL
        || ((uintptr_t)storage % (uintptr_t)ND_AMP_IPC_CACHE_LINE) != 0u) {
        return NULL;
    }
    ipc = (struct nd_amp_ipc *)(void *)storage->bytes;
    /* Warm reset with retained SRAM: re-attach to the published blob instead
     * of wiping a live peer's handshake. A cold init starts from an absent or
     * stale magic/version. A warm blob is only reused when its ring geometry
     * still matches the published layout. */
    if (load_acquire(&ipc->magic) == ND_AMP_MAGIC
        && load_acquire(&ipc->version) == ND_AMP_VERSION
        && ring_geometry_ok(&ipc->core0_to_core1)
        && ring_geometry_ok(&ipc->core1_to_core0)) {
    /* Core 0 restarted: a gate request left over from the previous run
     * would trap a parked Core 1 with no Core 0 left to release it. */
    ipc->core0_gate = 0u;
    ipc->core1_gate_ack = 0u;
    store_release(&ipc->core0_gate_epoch, 0u);
    return ipc;
    }
    ring_reset(&ipc->core0_to_core1);
    ring_reset(&ipc->core1_to_core0);
    ipc->version = ND_AMP_VERSION;
    ipc->core1_release = 0u;
    ipc->core1_ready = 0u;
    ipc->core1_idle = 0u;
    ipc->core0_gate = 0u;
    ipc->core1_gate_ack = 0u;
    ipc->core0_gate_epoch = 0u;
    /* Publish the magic last: an attaching core never sees a half-built blob. */
    store_release(&ipc->magic, ND_AMP_MAGIC);
    return ipc;
}

nd_amp_ipc_t *nd_amp_ipc_attach(nd_amp_ipc_storage_t *storage)
{
    struct nd_amp_ipc *ipc;

    if (storage == NULL
        || ((uintptr_t)storage % (uintptr_t)ND_AMP_IPC_CACHE_LINE) != 0u) {
        return NULL;
    }
    ipc = (struct nd_amp_ipc *)(void *)storage->bytes;
    if (load_acquire(&ipc->magic) != ND_AMP_MAGIC) {
        return NULL;
    }
    if (ipc->version != ND_AMP_VERSION) {
        return NULL;
    }
    /* A retained blob whose ring geometry no longer fits would index past
     * the ring on the first push; Core 1 must refuse to attach. */
    if (!ring_geometry_ok(&ipc->core0_to_core1)
        || !ring_geometry_ok(&ipc->core1_to_core0)) {
        return NULL;
    }
    return ipc;
}

uint32_t nd_amp_ipc_version(const nd_amp_ipc_t *ipc)
{
    return ipc == NULL ? 0u : ipc->version;
}

int nd_amp_release_core1(nd_amp_ipc_t *ipc)
{
    if (ipc == NULL) {
        return -1;
    }
    store_release(&ipc->core1_release, 1u);
    nd_port_ipc_doorbell_ring();
    return 0;
}

int nd_amp_core1_wait_release(nd_amp_ipc_t *ipc, uint32_t spins)
{
    if (ipc == NULL) {
        return 0;
    }
    while (spins-- != 0u) {
        if (load_acquire(&ipc->core1_release) == 1u) {
            return 1;
        }
    }
    return 0;
}

int nd_amp_core1_ready(nd_amp_ipc_t *ipc)
{
    if (ipc == NULL || load_acquire(&ipc->core1_release) != 1u) {
        return -1;
    }
    /* A cold-booted Core 1 must not inherit the previous run's park state:
     * a stale idle/ack would make Core 0 believe the peer is still gated. */
    ipc->core1_idle = 0u;
    ipc->core1_gate_ack = 0u;
    store_release(&ipc->core1_ready, 1u);
    nd_port_ipc_doorbell_ring();
    return 0;
}

int nd_amp_core1_is_ready(const nd_amp_ipc_t *ipc)
{
    return ipc != NULL && load_acquire(&ipc->core1_ready) == 1u;
}

int nd_amp_core1_set_idle(nd_amp_ipc_t *ipc, int idle)
{
    if (ipc == NULL || load_acquire(&ipc->core1_ready) != 1u) {
        return -1;
    }
    store_release(&ipc->core1_idle, idle != 0 ? 1u : 0u);
    if (idle != 0) {
        /* An idle published after this gate request acks its epoch; one
         * published before it does not match. */
        uint32_t epoch = load_acquire(&ipc->core0_gate_epoch);

        if ((load_acquire(&ipc->core0_gate) == 1u) && (epoch != 0u)) {
            store_release(&ipc->core1_gate_ack, epoch);
        }
    } else {
        store_release(&ipc->core1_gate_ack, 0u);
    }
    nd_port_ipc_doorbell_ring();
    return 0;
}

int nd_amp_core1_is_idle(const nd_amp_ipc_t *ipc)
{
    return ipc != NULL && load_acquire(&ipc->core1_idle) == 1u;
}

int nd_amp_core0_request_gate(nd_amp_ipc_t *ipc)
{
    if (ipc == NULL) {
        return -1;
    }
    /* Idempotent while a gate is outstanding: a new epoch on every 0 -> 1
     * makes a rapid release -> request transition race-free without clearing
     * an ack the parked peer can no longer republish. */
    if (load_acquire(&ipc->core0_gate) != 1u) {
        uint32_t epoch = load_acquire(&ipc->core0_gate_epoch) + 1u;

        if (epoch == 0u) {
            epoch = 1u; /* zero means "no gate was ever requested" */
        }
        ipc->core1_gate_ack = 0u;
        ipc->core0_gate_epoch = epoch;
        store_release(&ipc->core0_gate, 1u);
        nd_port_ipc_doorbell_ring();
    }
    return 0;
}

int nd_amp_core0_release_gate(nd_amp_ipc_t *ipc)
{
    if (ipc == NULL) {
        return -1;
    }
    ipc->core0_gate = 0u;
    store_release(&ipc->core1_gate_ack, 0u);
    nd_port_ipc_doorbell_ring();
    return 0;
}

int nd_amp_core1_ack_gate(nd_amp_ipc_t *ipc)
{
    uint32_t epoch;

    if (ipc == NULL || load_acquire(&ipc->core0_gate) != 1u) {
        return -1;
    }
    epoch = load_acquire(&ipc->core0_gate_epoch);
    if (epoch == 0u) {
        return -1;
    }
    store_release(&ipc->core1_gate_ack, epoch);
    nd_port_ipc_doorbell_ring();
    return 0;
}

int nd_amp_core0_gate_acked(const nd_amp_ipc_t *ipc)
{
    uint32_t epoch;

    if (ipc == NULL || load_acquire(&ipc->core0_gate) != 1u) {
        return 0;
    }
    epoch = load_acquire(&ipc->core0_gate_epoch);
    return epoch != 0u && load_acquire(&ipc->core1_gate_ack) == epoch;
}

int nd_amp_core0_gate_requested(const nd_amp_ipc_t *ipc)
{
    return ipc != NULL && load_acquire(&ipc->core0_gate) == 1u;
}

int nd_amp_core0_can_gate(const nd_amp_ipc_t *ipc)
{
    return nd_amp_core0_gate_acked(ipc) != 0
           && load_acquire(&ipc->core1_release) == 1u
           && load_acquire(&ipc->core1_ready) == 1u
           && load_acquire(&ipc->core1_idle) == 1u
           && ring_used(&ipc->core0_to_core1) == 0u
           && ring_used(&ipc->core1_to_core0) == 0u;
}

int nd_amp_core0_send(nd_amp_ipc_t *ipc, const nd_ipc_msg_t *message)
{
    if (ipc == NULL || load_acquire(&ipc->core1_release) != 1u) {
        return -1;
    }
    return nd_amp_ring_push(&ipc->core0_to_core1, message);
}

int nd_amp_core0_recv(nd_amp_ipc_t *ipc, nd_ipc_msg_t *message)
{
    if (ipc == NULL) {
        return 0;
    }
    return nd_amp_ring_pop(&ipc->core1_to_core0, message);
}

int nd_amp_core1_send(nd_amp_ipc_t *ipc, const nd_ipc_msg_t *message)
{
    if (ipc == NULL) {
        return -1;
    }
    return nd_amp_ring_push(&ipc->core1_to_core0, message);
}

int nd_amp_core1_recv(nd_amp_ipc_t *ipc, nd_ipc_msg_t *message)
{
    if (ipc == NULL) {
        return 0;
    }
    return nd_amp_ring_pop(&ipc->core0_to_core1, message);
}

uint32_t nd_amp_core0_to_core1_count(const nd_amp_ipc_t *ipc)
{
    return ipc == NULL ? 0u : ring_used(&ipc->core0_to_core1);
}

uint32_t nd_amp_core1_to_core0_count(const nd_amp_ipc_t *ipc)
{
    return ipc == NULL ? 0u : ring_used(&ipc->core1_to_core0);
}

#if defined(__GNUC__) && !defined(__CPROVER__)
#define ND_AMP_WEAK __attribute__((weak))
#else
#define ND_AMP_WEAK
#endif

ND_AMP_WEAK void nd_port_ipc_dcache_clean(void *address, uint32_t bytes)
{
    (void)address;
    (void)bytes;
}

ND_AMP_WEAK void nd_port_ipc_dcache_inv(void *address, uint32_t bytes)
{
    (void)address;
    (void)bytes;
}

ND_AMP_WEAK void nd_port_ipc_doorbell_ring(void)
{
}
