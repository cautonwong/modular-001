#include <stddef.h>

#include "rtems_entry.h"

#include "hfp_rtos_app.h"

static rtems_task app_task(rtems_task_argument argument)
{
    nd_rtems_storage_t *storage = (nd_rtems_storage_t *)argument;

    app_init();
    for (;;) {
        app_tick();
        (void)app_poll_once(app_core_instance());
        if (app_core_active_mask(app_core_instance()) == 0u
            && app_core_rings_empty(app_core_instance())) {
            (void)rtems_semaphore_obtain(storage->semaphore, RTEMS_NO_WAIT,
                                         0u);
        }
        (void)rtems_task_wake_after(10);
    }
}

int nd_rtems_entry_start(nd_rtems_storage_t *storage)
{
    if (storage == NULL) {
        return -1;
    }
    (void)rtems_semaphore_create(rtems_build_name('W', 'A', 'K', 'E'), 0u,
                                 RTEMS_SIMPLE_BINARY_SEMAPHORE, 0u,
                                 &storage->semaphore);
    (void)rtems_task_create(rtems_build_name('A', 'P', 'P', ' '), 3u,
                            RTEMS_MINIMUM_STACK_SIZE, RTEMS_DEFAULT_MODES,
                            RTEMS_DEFAULT_ATTRIBUTES, &storage->task);
    (void)rtems_task_start(storage->task, app_task,
                           (rtems_task_argument)storage);
    return 0;
}
