#include "tx_api.h"

#include "app_core.h"

#define APP_THREAD_STACK_BYTES 2048u
#define APP_THREAD_PRIORITY    3u

static struct {
    TX_THREAD thread;
    ULONG stack[APP_THREAD_STACK_BYTES / sizeof(ULONG)];
} s_app_task __attribute__((aligned(8)));

static void app_thread_entry(ULONG argument)
{
    (void)argument;
    for (;;) {
        app_tick();
        (void)app_poll_once();
        tx_thread_sleep(10u);
    }
}

void tx_application_define(void *first_unused_memory)
{
    (void)first_unused_memory;
    (void)tx_thread_create(&s_app_task.thread, "app", app_thread_entry, 0u,
                           s_app_task.stack, sizeof(s_app_task.stack),
                           APP_THREAD_PRIORITY, APP_THREAD_PRIORITY,
                           TX_NO_TIME_SLICE, TX_AUTO_START);
}

int main(void)
{
    if (app_init() != 0) {
        return 1;
    }
    tx_kernel_enter();
    return 2;
}
