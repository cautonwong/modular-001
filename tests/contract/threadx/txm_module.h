#ifndef ND_CONTRACT_THREADX_TXM_MODULE_H
#define ND_CONTRACT_THREADX_TXM_MODULE_H

#include "tx_api.h"

/* ThreadX Modules API used by tests/unit/rtos/threadx/module_loader.c. */
typedef struct {
    ULONG id;
    ULONG state;
} TXM_MODULE;

#define TXM_MODULE_MEMORY_PROTECTION_ENABLE 0x00000001u

UINT txm_module_load(TXM_MODULE *module, CHAR *name, VOID *location,
                     ULONG size, ULONG flags, VOID *param, ULONG stack_size,
                     ULONG priority);
UINT txm_module_unload(TXM_MODULE *module);
UINT txm_module_call(TXM_MODULE *module, ULONG call_id, VOID *param);

#endif /* ND_CONTRACT_THREADX_TXM_MODULE_H */
