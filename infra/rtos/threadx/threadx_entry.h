#ifndef ND_INFRA_RTOS_THREADX_THREADX_ENTRY_H
#define ND_INFRA_RTOS_THREADX_THREADX_ENTRY_H

#include "tx_api.h"

#define ND_THREADX_STACK_WORDS 256u

/* Caller-owned static thread/semaphore storage. ThreadX allocates object
 * control blocks from the static kernel pool; the stack is this array. */
typedef struct {
    ULONG stack[ND_THREADX_STACK_WORDS];
    TX_THREAD thread;
    TX_SEMAPHORE wake;
} nd_threadx_storage_t;

int nd_threadx_entry_start(void);

#endif
