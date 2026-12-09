#ifndef ND_CONTRACT_THREADX_TX_API_H
#define ND_CONTRACT_THREADX_TX_API_H

#include <stddef.h>

/* Minimal ThreadX native-API surface for contract compilation only. The real
 * kernel ships under infra/third_party; this stub fixes the names and types
 * the module glue calls so a missing kernel is a syntax error, not a silent
 * drift. */
typedef unsigned long ULONG;
typedef unsigned int UINT;
typedef char CHAR;
typedef void VOID;

typedef struct {
    ULONG id;
} TX_THREAD;
typedef struct {
    ULONG id;
} TX_SEMAPHORE;

#define TX_SUCCESS 0u
#define TX_NO_TIME_SLICE 0u
#define TX_AUTO_START 1u

UINT tx_semaphore_create(TX_SEMAPHORE *semaphore, CHAR *name, ULONG initial);
UINT tx_semaphore_get(TX_SEMAPHORE *semaphore, ULONG wait_option);
UINT tx_thread_create(TX_THREAD *thread, CHAR *name, VOID (*entry)(ULONG),
                      ULONG entry_input, VOID *stack, ULONG stack_bytes,
                      UINT priority, UINT preempt_threshold, ULONG time_slice,
                      UINT auto_start);
UINT tx_thread_sleep(ULONG ticks);
VOID tx_kernel_enter(VOID);

#endif /* ND_CONTRACT_THREADX_TX_API_H */
