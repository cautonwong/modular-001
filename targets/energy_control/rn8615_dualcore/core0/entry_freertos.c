#include "FreeRTOS.h"
#include "task.h"

#include "freertos_riscv.h"
#include "hfp_rtos_app.h"

#include "targets/energy_control/rn8615_dualcore/board/board.h"

#define APP_TASK_STACK_WORDS 256u
#define APP_TASK_PRIORITY    3u

/* Target-local entry: infra/rtos must not depend on a target-owned app
 * contract. The static task storage and the native kernel calls stay in the
 * product; the app core stays target-owned. */
static struct {
    StackType_t stack[APP_TASK_STACK_WORDS];
    StaticTask_t tcb;
} freertos_storage;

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

int main(void)
{
    board_init();
    app_init();
    nd_rn8615_freertos_init();
    if (xTaskCreateStatic(app_task, "app", APP_TASK_STACK_WORDS, NULL,
                          APP_TASK_PRIORITY, freertos_storage.stack,
                          &freertos_storage.tcb) == NULL) {
        return 1;
    }
    vTaskStartScheduler();
    return 2;
}
