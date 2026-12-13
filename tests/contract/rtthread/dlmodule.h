#ifndef ND_CONTRACT_RTTHREAD_DLMODULE_H
#define ND_CONTRACT_RTTHREAD_DLMODULE_H

#include "rtthread.h"

/* RT-Thread dlmodule API used by tests/unit/rtos/rtthread/module_loader.c. */
struct rt_dlmodule;

struct rt_dlmodule *dlmodule_load(const char *path);
int dlmodule_exec(struct rt_dlmodule *module, int argc, char **argv);
void dlmodule_destroy(struct rt_dlmodule *module);

#endif /* ND_CONTRACT_RTTHREAD_DLMODULE_H */
