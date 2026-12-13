#include <stddef.h>

#include "ucos3_entry.h"

#include "hfp_rtos_app.h"

static void app_task(void *argument)
{
    nd_ucos3_storage_t *storage = argument;
    OS_ERR err;

    for (;;) {
        app_tick();
        (void)app_poll_once(app_core_instance());
        if (app_core_active_mask(app_core_instance()) == 0u
            && app_core_rings_empty(app_core_instance())) {
            (void)OSSemPend(&storage->wake, 10u, OS_OPT_PEND_BLOCKING, NULL,
                            &err);
        } else {
            OSTimeDlyHMSM(0u, 0u, 0u, 10u, OS_OPT_TIME_DLY, &err);
        }
    }
}

int nd_ucos3_entry_start(nd_ucos3_storage_t *storage)
{
    OS_ERR err;

    if (storage == NULL) {
        return -1;
    }
    OSInit(&err);
    if (err != OS_ERR_NONE) {
        return -1;
    }
    app_init();
    OSSemCreate(&storage->wake, "wake", 0u, &err);
    if (err != OS_ERR_NONE) {
        return -1;
    }
    OSTaskCreate(&storage->tcb, "app", app_task, storage, 3u,
                 &storage->stack[0], ND_UCOS3_STACK_SIZE / 10u,
                 ND_UCOS3_STACK_SIZE, 10u, 0u, NULL,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR, &err);
    if (err != OS_ERR_NONE) {
        return -1;
    }
    OSStart(&err);
    return err == OS_ERR_NONE ? 0 : -1;
}
