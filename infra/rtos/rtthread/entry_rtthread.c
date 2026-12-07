#include <stddef.h>

#include "rtthread_entry.h"

#include "hfp_rtos_app.h"

static void app_task(void *argument)
{
    nd_rtthread_storage_t *storage = argument;

    app_init();
    for (;;) {
        app_tick();
        (void)app_poll_once(app_core_instance());
        if (app_core_active_mask(app_core_instance()) == 0u
            && app_core_rings_empty(app_core_instance())) {
            (void)rt_sem_take(&storage->wake, rt_tick_from_millisecond(10));
        } else {
            rt_thread_mdelay(10);
        }
    }
}

int nd_rtthread_entry_start(nd_rtthread_storage_t *storage)
{
    if (storage == NULL) {
        return -1;
    }
    (void)rt_sem_init(&storage->wake, "wake", 0, RT_IPC_FLAG_PRIO);
    (void)rt_thread_init(&storage->thread, "app", app_task, storage,
                         storage->stack, sizeof(storage->stack), 3, 10);
    return rt_thread_startup(&storage->thread);
}
