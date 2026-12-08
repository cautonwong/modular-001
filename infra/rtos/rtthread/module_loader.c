#include <stddef.h>

#include "module_loader.h"

int nd_rt_dlmodule_load(nd_rt_dlmodule_t *handle, const char *path)
{
    if (handle == NULL || path == NULL) {
        return -1;
    }
    handle->path = path;
    handle->module = dlmodule_load(path);
    return handle->module == NULL ? -1 : 0;
}

int nd_rt_dlmodule_start(nd_rt_dlmodule_t *handle, int argc, char **argv)
{
    if (handle == NULL || handle->module == NULL) {
        return -1;
    }
    return dlmodule_exec(handle->module, argc, argv) == 0 ? 0 : -1;
}

int nd_rt_dlmodule_stop(nd_rt_dlmodule_t *handle)
{
    if (handle == NULL || handle->module == NULL) {
        return -1;
    }
    dlmodule_destroy(handle->module);
    handle->module = NULL;
    return 0;
}

int nd_rt_dlmodule_fault(nd_rt_dlmodule_t *handle)
{
    if (handle == NULL || handle->path == NULL) {
        return -1;
    }
    (void)nd_rt_dlmodule_stop(handle);
    return nd_rt_dlmodule_load(handle, handle->path);
}
