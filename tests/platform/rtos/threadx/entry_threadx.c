#include "threadx_entry.h"

#include "hfp_rtos_app.h"

/* No ISR or peer thread posts the wake semaphore in this build, so a
 * forever wait would stop the only polling task; use the same bounded tick
 * wait as the uCOS-III/Zephyr/RT-Thread entries. */
#define TX_APP_WAKE_TICKS 10u

/* The composition root owns the one storage instance. */
extern nd_threadx_storage_t *nd_threadx_storage(void);

static void app_task(ULONG argument)
{
    nd_threadx_storage_t *storage = nd_threadx_storage();

    (void)argument;
    for (;;) {
        app_tick();
        (void)app_poll_once(app_core_instance());
        if (storage != NULL
            && app_core_active_mask(app_core_instance()) == 0u
            && app_core_rings_empty(app_core_instance())) {
            (void)tx_semaphore_get(&storage->wake, TX_APP_WAKE_TICKS);
        }
        tx_thread_sleep(TX_APP_WAKE_TICKS);
    }
}

void tx_application_define(void *first_unused_memory)
{
    nd_threadx_storage_t *storage = nd_threadx_storage();
    UINT status;

    (void)first_unused_memory;
    if (storage == NULL) {
        return;
    }
    app_init();
    status = tx_semaphore_create(&storage->wake, "wake", 0u);
    if (status != TX_SUCCESS) {
        return;
    }
    status = tx_thread_create(&storage->thread, "app", app_task, 0u,
                              storage->stack, sizeof(storage->stack), 3u, 3u,
                              TX_NO_TIME_SLICE, TX_AUTO_START);
    if (status != TX_SUCCESS) {
        return;
    }
}

int nd_threadx_entry_start(void)
{
    tx_kernel_enter();
    return 0;
}
