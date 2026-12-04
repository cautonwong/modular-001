#ifndef ND_INFRA_RTOS_FREERTOS_FREERTOS_ENTRY_H
#define ND_INFRA_RTOS_FREERTOS_FREERTOS_ENTRY_H

#include "FreeRTOS.h"
#include "task.h"

#define ND_FREERTOS_STACK_WORDS 256u

/* Caller-owned static task storage: the composition root owns writable
 * memory, the entry owns the native kernel calls. */
typedef struct {
    StackType_t stack[ND_FREERTOS_STACK_WORDS];
    StaticTask_t tcb;
} nd_freertos_storage_t;

int nd_freertos_entry_start(nd_freertos_storage_t *storage);

#endif
