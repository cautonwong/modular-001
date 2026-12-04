#ifndef ND_INFRA_RTOS_UCOS3_UCOS3_ENTRY_H
#define ND_INFRA_RTOS_UCOS3_UCOS3_ENTRY_H

#include "os.h"

#define ND_UCOS3_STACK_SIZE 256u

/* Caller-owned static TCB, stack and semaphore. */
typedef struct {
    CPU_STK stack[ND_UCOS3_STACK_SIZE];
    OS_TCB tcb;
    OS_SEM wake;
} nd_ucos3_storage_t;

int nd_ucos3_entry_start(nd_ucos3_storage_t *storage);

#endif
