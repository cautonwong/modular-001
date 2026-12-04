#ifndef ND_INFRA_RTOS_RTTHREAD_RTTHREAD_ENTRY_H
#define ND_INFRA_RTOS_RTTHREAD_RTTHREAD_ENTRY_H

#include <rtthread.h>

#define ND_RTTHREAD_STACK_SIZE 1024u

/* Caller-owned static stack, TCB and semaphore. */
typedef struct {
    _Alignas(RT_ALIGN_SIZE) rt_uint8_t stack[ND_RTTHREAD_STACK_SIZE];
    struct rt_thread thread;
    struct rt_semaphore wake;
} nd_rtthread_storage_t;

int nd_rtthread_entry_start(nd_rtthread_storage_t *storage);

#endif
