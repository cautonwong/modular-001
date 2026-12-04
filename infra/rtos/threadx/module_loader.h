#ifndef ND_INFRA_RTOS_THREADX_MODULE_LOADER_H
#define ND_INFRA_RTOS_THREADX_MODULE_LOADER_H

#include "tx_api.h"
#include "txm_module.h"

/* ThreadX Modules glue. The module image is built PIC/PID with
 * `-fPIC -msingle-pic-base -mpic-register=r9`; the slot flash/RAM spans come
 * from product.toml [modules] and are handed to ThreadX through the module
 * header. TXM_MODULE_MEMORY_PROTECTION_ENABLE makes ThreadX program the MPU
 * regions for the module before it runs.
 *
 * All storage is caller-owned: the resident core keeps the static slot table
 * and the nd_txm_module_t handle, this glue allocates nothing. */
#define ND_TXM_MODULE_FLAGS (TXM_MODULE_MEMORY_PROTECTION_ENABLE)

typedef struct {
    TXM_MODULE module;
    CHAR *name;
    VOID *image;
    ULONG image_bytes;
    VOID *param;
    ULONG stack_bytes;
    ULONG priority;
    VOID *flash_base;
    ULONG flash_bytes;
    VOID *ram_base;
    ULONG ram_bytes;
} nd_txm_module_t;

/* Validate that image lies inside the reserved flash slot, then load it.
 * Returns 0 on TX_SUCCESS, -1 otherwise. */
int nd_txm_module_load(nd_txm_module_t *handle, CHAR *name, VOID *image,
                       ULONG image_bytes, VOID *param, ULONG stack_bytes,
                       ULONG priority, VOID *flash_base, ULONG flash_bytes,
                       VOID *ram_base, ULONG ram_bytes);

int nd_txm_module_stop(nd_txm_module_t *handle);

/* MemManage/BusFault path: unload and reload only this module from its own
 * slot. The resident core and every other module keep running. Call after
 * nd_mod_slot_isolate() has cleared this module's active_mask bit. */
int nd_txm_module_fault(nd_txm_module_t *handle);

/* Provided by the target composition root. ThreadX calls the application
 * symbol txm_module_kernel_call_dispatcher for every cross-boundary call; it
 * forwards here after nd_mod_slot_ptr_valid() and the Capability ACL check. */
int nd_mod_kernel_dispatch(ULONG call_id, VOID *param);

/* The ThreadX-required application symbol. */
VOID txm_module_kernel_call_dispatcher(ULONG call_id, VOID *param);

#endif /* ND_INFRA_RTOS_THREADX_MODULE_LOADER_H */
