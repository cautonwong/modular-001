#include "tx_api.h"

#include "hfp_rtos_app.h"
#include "targets/energy_control/rn8615_dualcore/board/board.h"

#define APP_THREAD_STACK_WORDS 256u
#define APP_THREAD_PRIORITY 3u
#define APP_SLEEP_TICKS 10u

/* Target-local ThreadX entry: the shared infra entry also carries the
 * ThreadX Modules glue, and 6.4.3 has no Modules port for RV32 GNU. The
 * static creation contract is the same: caller-owned thread and stack. */
static struct {
    TX_THREAD thread;
    ULONG stack[APP_THREAD_STACK_WORDS];
} s_app_task;

static void app_task(ULONG argument)
{
    (void)argument;
    for (;;) {
        app_tick();
        (void)app_poll_once(app_core_instance());
        tx_thread_sleep(APP_SLEEP_TICKS);
    }
}

void tx_application_define(void *first_unused_memory)
{
    (void)first_unused_memory;
    app_init();
    (void)tx_thread_create(&s_app_task.thread, "app", app_task, 0u,
                           s_app_task.stack, sizeof(s_app_task.stack),
                           APP_THREAD_PRIORITY, APP_THREAD_PRIORITY,
                           TX_NO_TIME_SLICE, TX_AUTO_START);
}

int main(void)
{
    board_init();
    tx_kernel_enter();
    return 0;
}
