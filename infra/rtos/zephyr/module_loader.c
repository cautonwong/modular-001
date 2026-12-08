#include <stddef.h>

#include "module_loader.h"

int nd_zephyr_module_load(nd_zephyr_module_t *handle, const char *name,
                          k_thread_stack_t *stack, size_t stack_bytes)
{
    struct llext_load_param param = LLEXT_LOAD_PARAM_DEFAULT;

    if (handle == NULL || name == NULL || stack == NULL) {
        return -1;
    }
    handle->name = name;
    handle->stack = stack;
    handle->stack_bytes = stack_bytes;
    return llext_load(&handle->extension, name, &param) == 0 ? 0 : -1;
}

int nd_zephyr_module_start(nd_zephyr_module_t *handle, k_thread_entry_t entry,
                           int priority)
{
    if (handle == NULL || entry == NULL) {
        return -1;
    }
    /* Grant the extension before the K_USER thread can be scheduled: with
     * K_NO_WAIT the thread may run immediately, and a syscall from an
     * ungranted thread would fault instead of reaching the gate. */
    k_thread_access_grant(&handle->thread, &handle->extension);
    k_thread_create(&handle->thread, handle->stack, handle->stack_bytes, entry,
                    handle, NULL, NULL, priority, K_USER, K_NO_WAIT);
    return 0;
}

int nd_zephyr_module_stop(nd_zephyr_module_t *handle)
{
    if (handle == NULL) {
        return -1;
    }
    k_thread_abort(&handle->thread);
    return llext_unload(&handle->extension) == 0 ? 0 : -1;
}

int nd_zephyr_module_fault(nd_zephyr_module_t *handle)
{
    return nd_zephyr_module_stop(handle);
}
