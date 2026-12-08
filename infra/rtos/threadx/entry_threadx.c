#include "threadx_entry.h"

#include "hfp_rtos_app.h"

/* ThreadX's public wait constant; the kernel header defines it. */
#ifndef TX_WAIT_FOREVER
#define TX_WAIT_FOREVER ((ULONG)0xFFFFFFFFu)
#endif

/* The composition root owns the one storage instance. */
extern nd_threadx_storage_t *nd_threadx_storage(void);

static void app_task(ULONG argument)
{
    (void)argument;
    for (;;) {
        app_tick();
        (void)app_poll_once(app_core_instance());
        if (app_core_active_mask(app_core_instance()) == 0u
            && app_core_rings_empty(app_core_instance())) {
            (void)tx_semaphore_get(&nd_threadx_storage()->wake,
                                   TX_WAIT_FOREVER);
        }
        tx_thread_sleep(10u);
    }
}

void tx_application_define(void *first_unused_memory)
{
    nd_threadx_storage_t *storage = nd_threadx_storage();

    (void)first_unused_memory;
    app_init();
    (void)tx_semaphore_create(&storage->wake, "wake", 0u);
    (void)tx_thread_create(&storage->thread, "app", app_task, 0u,
                           storage->stack, sizeof(storage->stack), 3u, 3u,
                           TX_NO_TIME_SLICE, TX_AUTO_START);
}

int nd_threadx_entry_start(void)
{
    tx_kernel_enter();
    return 0;
}
