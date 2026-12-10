#include <stddef.h>

#include "module_loader.h"

int nd_zephyr_module_load(nd_zephyr_module_t *handle, const char *name,
                          k_thread_stack_t *stack, size_t stack_bytes)
{
    struct llext_load_param param = LLEXT_LOAD_PARAM_DEFAULT;

    if (handle == NULL || name == NULL || stack == NULL || stack_bytes == 0u) {
        return -1;
    }
    handle->name = name;
    handle->stack = stack;
    handle->stack_bytes = stack_bytes;
    handle->loaded = 0u;
    if (llext_load(&handle->extension, name, &param) != 0) {
        return -1;
    }
    handle->loaded = 1u;
    return 0;
}

int nd_zephyr_module_start(nd_zephyr_module_t *handle, k_thread_entry_t entry,
                           int priority)
{
    if (handle == NULL || entry == NULL || handle->loaded == 0u
        || handle->stack == NULL || handle->stack_bytes == 0u) {
        return -1;
    }
    /* Create suspended so the extension grant lands before the K_USER thread
     * can run any syscall; only then start it. */
    k_thread_create(&handle->thread, handle->stack, handle->stack_bytes, entry,
                    handle, NULL, NULL, priority, K_USER, K_FOREVER);
    k_thread_access_grant(&handle->thread, &handle->extension);
    k_thread_start(&handle->thread);
    return 0;
}

int nd_zephyr_module_stop(nd_zephyr_module_t *handle)
{
    if (handle == NULL || handle->loaded == 0u) {
        return -1;
    }
    k_thread_abort(&handle->thread);
    if (llext_unload(&handle->extension) != 0) {
        return -1;
    }
    handle->loaded = 0u;
    return 0;
}

int nd_zephyr_module_fault(nd_zephyr_module_t *handle)
{
    return nd_zephyr_module_stop(handle);
}
