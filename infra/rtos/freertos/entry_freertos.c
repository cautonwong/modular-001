#include <stddef.h>

#include "freertos_entry.h"

#include "hfp_rtos_app.h"

static void app_task(void *argument)
{
    (void)argument;
    for (;;) {
        app_tick();
        (void)app_poll_once(app_core_instance());
        if (app_core_active_mask(app_core_instance()) == 0u
            && app_core_rings_empty(app_core_instance())) {
            __asm volatile("wfi" ::: "memory");
        }
        vTaskDelay(pdMS_TO_TICKS(10u));
    }
}

int nd_freertos_entry_start(nd_freertos_storage_t *storage)
{
    if (storage == NULL) {
        return -1;
    }
    app_init();
    if (xTaskCreateStatic(app_task, "app", ND_FREERTOS_STACK_WORDS, NULL, 3u,
                          storage->stack, &storage->tcb) == NULL) {
        return -1;
    }
    vTaskStartScheduler();
    return 0;
}
