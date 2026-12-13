#ifndef HFP_STUB_RTTHREAD_H
#define HFP_STUB_RTTHREAD_H

/* Minimal RT-Thread native API surface for the contract compile. */

#include <stdint.h>

typedef uint8_t rt_uint8_t;
typedef uint32_t rt_uint32_t;
typedef int32_t rt_int32_t;
typedef int32_t rt_err_t;
typedef uint32_t rt_tick_t;

struct rt_thread {
    uint32_t unused;
};

struct rt_semaphore {
    uint32_t unused;
};

#define RT_NULL ((void *)0)
#define RT_ALIGN_SIZE 8
#define RT_IPC_FLAG_PRIO 0x00

#define ALIGN(size) __attribute__((aligned(size)))

rt_tick_t rt_tick_from_millisecond(rt_int32_t milliseconds);
rt_err_t rt_sem_take(struct rt_semaphore *semaphore, rt_int32_t timeout);
rt_err_t rt_thread_mdelay(rt_int32_t milliseconds);
rt_err_t rt_sem_init(struct rt_semaphore *semaphore, const char *name,
                     rt_uint32_t value, rt_uint8_t flag);
rt_err_t rt_thread_init(struct rt_thread *thread, const char *name,
                        void (*entry)(void *parameter), void *parameter,
                        void *stack_start, rt_uint32_t stack_size,
                        rt_uint8_t priority, rt_uint32_t tick);
rt_err_t rt_thread_startup(struct rt_thread *thread);

#endif
