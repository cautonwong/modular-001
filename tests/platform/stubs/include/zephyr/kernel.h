#ifndef HFP_STUB_ZEPHYR_KERNEL_H
#define HFP_STUB_ZEPHYR_KERNEL_H

/* Minimal native-API surface used by the Zephyr contract compile. This is not
 * a Zephyr replacement; it proves the entry only uses the documented calls. */

#include <stdint.h>

struct k_thread {
    uint32_t unused;
};

struct k_sem {
    uint32_t unused;
};

typedef void (*k_thread_entry_t)(void *, void *, void *);

#define K_THREAD_DEFINE(name, stack_size, entry, arg1, arg2, arg3, prio, opts, delay) \
    static k_thread_entry_t const name##_stub                                 \
        __attribute__((used)) = (entry)

#define K_SEM_DEFINE(name, initial, limit) static struct k_sem name
#define K_MSEC(milliseconds) ((int32_t)(milliseconds))

int k_sem_take(struct k_sem *semaphore, int32_t timeout);
void k_sleep(int32_t milliseconds);

#endif
