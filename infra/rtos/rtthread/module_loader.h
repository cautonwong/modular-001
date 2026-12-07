#ifndef ND_INFRA_RTOS_RTTHREAD_MODULE_LOADER_H
#define ND_INFRA_RTOS_RTTHREAD_MODULE_LOADER_H

#include <rtthread.h>
#include <dlmodule.h>

/* RT-Thread dlmodule glue. The module ELF file lives in the product.toml
 * reserved slot; the target mounts that slot read-only and passes the path.
 * The slot table itself is static and heap-free; dlmodule's internal control
 * block uses the RT-Thread kernel allocator, which is target policy.
 *
 * All handle storage is caller-owned. */
typedef struct {
    struct rt_dlmodule *module;
    const char *path;
} nd_rt_dlmodule_t;

int nd_rt_dlmodule_load(nd_rt_dlmodule_t *handle, const char *path);
int nd_rt_dlmodule_start(nd_rt_dlmodule_t *handle, int argc, char **argv);
int nd_rt_dlmodule_stop(nd_rt_dlmodule_t *handle);

/* MemManage/BusFault path: destroy only this module; the resident core and
 * the other slots keep running. */
int nd_rt_dlmodule_fault(nd_rt_dlmodule_t *handle);

/* Provided by the target; dlmodule's syscall traps forward here after the
 * pointer range and Capability ACL check. */
int nd_mod_kernel_dispatch(unsigned long call_id, void *param);

#endif /* ND_INFRA_RTOS_RTTHREAD_MODULE_LOADER_H */
