#include "FreeRTOS.h"
#include "task.h"

#include "app_core.h"

#define APP_TASK_STACK_WORDS 512u
#define APP_TASK_PRIORITY    3u

void nd_rnc406_freertos_port_init(void);

static struct {
    StaticTask_t tcb;
    StackType_t stack[APP_TASK_STACK_WORDS];
} s_app_task __attribute__((aligned(16)));

static void app_task(void *argument)
{
    (void)argument;
    for (;;) {
        app_tick();
        (void)app_poll_once();
        vTaskDelay(pdMS_TO_TICKS(10u));
    }
}

int main(void)
{
    nd_rnc406_freertos_port_init();
    if (app_init() != 0) {
        return 1;
    }
    if (xTaskCreateStatic(app_task, "app", APP_TASK_STACK_WORDS, NULL,
                          APP_TASK_PRIORITY, s_app_task.stack,
                          &s_app_task.tcb) == NULL) {
        return 2;
    }
    vTaskStartScheduler();
    return 3;
}
