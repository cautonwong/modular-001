#ifndef ND_CONTRACT_ZEPHYR_KERNEL_H
#define ND_CONTRACT_ZEPHYR_KERNEL_H

#include <stddef.h>

/* Minimal Zephyr Userspace surface for contract compilation only. */
typedef void (*k_thread_entry_t)(void *arg1, void *arg2, void *arg3);
typedef struct k_thread {
    unsigned long id;
    unsigned int started;
    unsigned int granted;
} k_thread;
typedef struct k_thread_stack k_thread_stack_t;
typedef struct k_thread *k_tid_t;

#define K_USER (1u << 2)
#define K_NO_WAIT 0
#define K_FOREVER (-1)

k_tid_t k_thread_create(struct k_thread *thread, k_thread_stack_t *stack,
                        size_t stack_size, k_thread_entry_t entry,
                        void *arg1, void *arg2, void *arg3, int priority,
                        unsigned int options, int delay);
void k_thread_access_grant(struct k_thread *thread, ...);
void k_thread_abort(struct k_thread *thread);
void k_thread_start(struct k_thread *thread);

#endif /* ND_CONTRACT_ZEPHYR_KERNEL_H */
