#include "domains/common/spsc_ring.h"

#include <stddef.h>

struct nd_spsc_ring {
    volatile uint32_t head;
    volatile uint32_t tail;
    uint32_t capacity;
    nd_spsc_item_t *items;
};

_Static_assert(sizeof(nd_spsc_item_t) == 8u, "ring item must stay two words");
_Static_assert(sizeof(struct nd_spsc_ring) <= ND_SPSC_RING_OVERHEAD,
               "ring state exceeds the reserved overhead");

/* Cortex-M0 has no LDREX/STREX and GCC lowers the C11 acquire/release
 * builtins to `dmb`, an ARMv7-M instruction. The target therefore uses the
 * single-core ISR-producer/main-consumer form: mask interrupts, update the
 * index, restore PRIMASK. Host builds keep the C11 atomics so the same
 * contract is checked against a real atomic implementation. CBMC uses plain
 * accesses because its atomics model is unnecessary for a single-threaded
 * bounds proof. */
#if defined(ND_SPSC_NO_ATOMICS)

static uint32_t load_acquire(const volatile uint32_t *value)
{
    return *value;
}

static uint32_t load_relaxed(const volatile uint32_t *value)
{
    return *value;
}

static void store_release(volatile uint32_t *target, uint32_t value)
{
    *target = value;
}

static uint32_t irq_save(void)
{
    return 0;
}

static void irq_restore(uint32_t primask)
{
    (void)primask;
}

#elif defined(__arm__)

static uint32_t load_acquire(const volatile uint32_t *value)
{
    return *value;
}

static uint32_t load_relaxed(const volatile uint32_t *value)
{
    return *value;
}

static void store_release(volatile uint32_t *target, uint32_t value)
{
    *target = value;
}

static uint32_t irq_save(void)
{
    uint32_t primask;

    __asm volatile ("mrs %0, primask" : "=r" (primask) :: "memory");
    __asm volatile ("cpsid i" ::: "memory");
    return primask;
}

static void irq_restore(uint32_t primask)
{
    __asm volatile ("msr primask, %0" :: "r" (primask) : "memory");
}

#else

static uint32_t load_acquire(const volatile uint32_t *value)
{
    return __atomic_load_n(value, __ATOMIC_ACQUIRE);
}

static uint32_t load_relaxed(const volatile uint32_t *value)
{
    return __atomic_load_n(value, __ATOMIC_RELAXED);
}

static void store_release(volatile uint32_t *target, uint32_t value)
{
    __atomic_store_n(target, value, __ATOMIC_RELEASE);
}

static uint32_t irq_save(void)
{
    return 0;
}

static void irq_restore(uint32_t primask)
{
    (void)primask;
}

#endif

nd_spsc_ring_t *nd_spsc_init_blob(void *blob, uint32_t bytes,
                                  uint32_t capacity)
{
    struct nd_spsc_ring *ring = (struct nd_spsc_ring *)blob;

    if (blob == NULL || capacity == 0u || capacity > ND_SPSC_CAPACITY_MAX
        || (capacity & (capacity - 1u)) != 0u
        || bytes < ND_SPSC_BYTES(capacity)) {
        return NULL;
    }
    ring->head = 0u;
    ring->tail = 0u;
    ring->capacity = capacity;
    ring->items = (nd_spsc_item_t *)(void *)((uint8_t *)blob
                                             + sizeof(struct nd_spsc_ring));
    return ring;
}

nd_spsc_ring_t *nd_spsc_init(nd_spsc_storage_t *storage, uint32_t capacity)
{
    return nd_spsc_init_blob(storage, ND_SPSC_STORAGE_SIZE, capacity);
}

int nd_spsc_push(nd_spsc_ring_t *ring, const nd_spsc_item_t *item)
{
    uint32_t primask;
    uint32_t head;
    uint32_t tail;

    if (ring == NULL || item == NULL) {
        return -1;
    }
    primask = irq_save();
    head = load_relaxed(&ring->head);
    tail = load_acquire(&ring->tail);
    if (head - tail >= ring->capacity) {
        irq_restore(primask);
        return -1;
    }
    ring->items[head & (ring->capacity - 1u)] = *item;
    store_release(&ring->head, head + 1u);
    irq_restore(primask);
    return 0;
}

int nd_spsc_pop(nd_spsc_ring_t *ring, nd_spsc_item_t *item)
{
    uint32_t primask;
    uint32_t head;
    uint32_t tail;

    if (ring == NULL || item == NULL) {
        return 0;
    }
    primask = irq_save();
    tail = load_relaxed(&ring->tail);
    head = load_acquire(&ring->head);
    if (tail == head) {
        irq_restore(primask);
        return 0;
    }
    *item = ring->items[tail & (ring->capacity - 1u)];
    store_release(&ring->tail, tail + 1u);
    irq_restore(primask);
    return 1;
}

int nd_spsc_empty(const nd_spsc_ring_t *ring)
{
    uint32_t primask;
    uint32_t head;
    uint32_t tail;

    if (ring == NULL) {
        return 1;
    }
    primask = irq_save();
    head = load_acquire(&ring->head);
    tail = load_acquire(&ring->tail);
    irq_restore(primask);
    return head == tail;
}

uint32_t nd_spsc_count(const nd_spsc_ring_t *ring)
{
    uint32_t primask;
    uint32_t head;
    uint32_t tail;

    if (ring == NULL) {
        return 0u;
    }
    primask = irq_save();
    head = load_acquire(&ring->head);
    tail = load_acquire(&ring->tail);
    irq_restore(primask);
    return head - tail;
}

uint32_t nd_spsc_capacity(const nd_spsc_ring_t *ring)
{
    return ring != NULL ? ring->capacity : 0u;
}
