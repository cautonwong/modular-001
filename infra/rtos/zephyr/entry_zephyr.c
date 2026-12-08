#include <zephyr/kernel.h>

#include "hfp_rtos_app.h"
#include "zephyr_entry.h"

#define APP_STACK_SIZE 1024u

K_SEM_DEFINE(wake_sem, 0, 1);

static void app_task(void *arg1, void *arg2, void *arg3)
{
    (void)arg1;
    (void)arg2;
    (void)arg3;
    app_init();
    for (;;) {
        app_tick();
        (void)app_poll_once(app_core_instance());
        if (app_core_active_mask(app_core_instance()) == 0u
            && app_core_rings_empty(app_core_instance())) {
            (void)k_sem_take(&wake_sem, K_MSEC(10));
        } else {
            k_sleep(K_MSEC(10));
        }
    }
}

K_THREAD_DEFINE(app_task_id, APP_STACK_SIZE, app_task, NULL, NULL, NULL,
                3, 0, 0);

int nd_zephyr_entry_start(void)
{
    return 0;
}
