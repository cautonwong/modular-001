#include <stddef.h>
#include <stdint.h>

#include "module_loader.h"

static int in_span(const VOID *base, ULONG bytes, const VOID *image,
                   ULONG image_bytes)
{
    uintptr_t start = (uintptr_t)base;
    uintptr_t ptr = (uintptr_t)image;

    if (base == NULL || image == NULL || image_bytes == 0u) {
        return 0;
    }
    if (start > UINTPTR_MAX - (uintptr_t)bytes
        || ptr > UINTPTR_MAX - (uintptr_t)image_bytes) {
        return 0; /* the range wraps the address space */
    }
    if ((uintptr_t)bytes < (uintptr_t)image_bytes || ptr < start) {
        return 0;
    }
    return (ptr - start) <= ((uintptr_t)bytes - (uintptr_t)image_bytes);
}

int nd_txm_module_load(nd_txm_module_t *handle, CHAR *name, VOID *image,
                       ULONG image_bytes, VOID *param, ULONG stack_bytes,
                       ULONG priority, VOID *flash_base, ULONG flash_bytes,
                       VOID *ram_base, ULONG ram_bytes)
{
    UINT status;

    if (handle == NULL || name == NULL || image == NULL) {
        return -1;
    }
    if (!in_span(flash_base, flash_bytes, image, image_bytes)) {
        return -1;
    }
    /* A module needs its own RAM span; a NULL, zero-sized or wrapping span
     * would let the module run with an unvalidated pointer. */
    if (ram_base == NULL || ram_bytes == 0u || stack_bytes == 0u
        || stack_bytes > ram_bytes
        || (uintptr_t)ram_base > UINTPTR_MAX - (uintptr_t)ram_bytes) {
        return -1;
    }
    handle->name = name;
    handle->image = image;
    handle->image_bytes = image_bytes;
    handle->param = param;
    handle->stack_bytes = stack_bytes;
    handle->priority = priority;
    handle->flash_base = flash_base;
    handle->flash_bytes = flash_bytes;
    handle->ram_base = ram_base;
    handle->ram_bytes = ram_bytes;
    status = txm_module_load(&handle->module, name, image, image_bytes,
                             (ULONG)ND_TXM_MODULE_FLAGS, param, stack_bytes,
                             priority);
    if (status != TX_SUCCESS) {
        /* A failed load leaves nothing to fault or stop. */
        handle->image = NULL;
        return -1;
    }
    return 0;
}

int nd_txm_module_stop(nd_txm_module_t *handle)
{
    if (handle == NULL) {
        return -1;
    }
    if (txm_module_unload(&handle->module) != TX_SUCCESS) {
        return -1;
    }
    handle->image = NULL;
    return 0;
}

int nd_txm_module_fault(nd_txm_module_t *handle)
{
    if (handle == NULL || handle->image == NULL) {
        return -1; /* nothing loaded: never reload a NULL image */
    }
    /* Only this module is torn down; the resident metrology/protection core
     * and the other slots are untouched. */
    (void)txm_module_unload(&handle->module);
    return txm_module_load(&handle->module, handle->name, handle->image,
                           handle->image_bytes, (ULONG)ND_TXM_MODULE_FLAGS,
                           handle->param, handle->stack_bytes,
                           handle->priority) == TX_SUCCESS ? 0 : -1;
}

/* ThreadX Modules requires the application to provide this symbol; it is
 * the single kernel-call gate for module-originated syscalls. */
VOID txm_module_kernel_call_dispatcher(ULONG call_id, VOID *param)
{
    (void)nd_mod_kernel_dispatch(call_id, param);
}
