#ifndef ND_INFRA_RTOS_RTEMS_RTEMS_ENTRY_H
#define ND_INFRA_RTOS_RTEMS_RTEMS_ENTRY_H

#include <rtems.h>

/* Caller-owned ids. A product target supplies the stack allocator through
 * CONFIGURE_TASK_STACK_ALLOCATOR; RTEMS has no per-task stack pointer API. */
typedef struct {
    rtems_id task;
    rtems_id semaphore;
} nd_rtems_storage_t;

int nd_rtems_entry_start(nd_rtems_storage_t *storage);

#endif
