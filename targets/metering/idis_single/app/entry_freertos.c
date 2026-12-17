#include "targets/metering/idis_single/board/time_link_instance.h"

#include <stdint.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"
#include "task.h"

#include "app_core.h"
#include "wiring_idis.h"
#include "wiring_state.h"

#include "cpu_surport.h"
#include "infra/soc/v85xxp/v8500/time_link.h"

#define APP_TASK_STACK_WORDS 832u
#define APP_TASK_PRIORITY 3u
/* Equal priority: with configUSE_TIME_SLICING = 0 the worker can only run
 * while the app blocks, so a save is never preempted by an object mutation and
 * the 10 ms tick is not delayed by a higher-priority worker. */
#define WORKER_TASK_PRIORITY APP_TASK_PRIORITY
#define WORKER_TASK_STACK_WORDS 512u

#define SAVE_QUEUE_DEPTH 1u
#define SAVE_WORK_ITEM 1u

static StackType_t app_stack[APP_TASK_STACK_WORDS];
static StaticTask_t app_tcb;
static StackType_t worker_stack[WORKER_TASK_STACK_WORDS];
static StaticTask_t worker_tcb;
static StackType_t idle_stack[configMINIMAL_STACK_SIZE];
static StaticTask_t idle_tcb;
static StaticQueue_t save_queue_buffer;
static StaticSemaphore_t save_done_buffer;

/* The static storage objects are the queue/semaphore control blocks; the
 * FreeRTOS static-create API returns the address of that same storage. */
static QueueHandle_t save_queue_handle(void)
{
    return (QueueHandle_t)(void *)&save_queue_buffer;
}

static SemaphoreHandle_t save_done_handle(void)
{
    return (SemaphoreHandle_t)(void *)&save_done_buffer;
}

/* Single app_core timebase producer: the scheduler tick runs in SysTick
 * context, mirroring the bare-metal SysTick_Handler path. app_task keeps the
 * legacy ndv_timer_tick call, but never advances the app_core timebase. */
void vApplicationTickHook(void)
{
    app_core_tick_from_isr(idis_app_core());
}

uint32_t idis_runtime_uptime_seconds(void)
{
    return (uint32_t)(xTaskGetTickCount() / configTICK_RATE_HZ);
}

void vApplicationGetIdleTaskMemory(StaticTask_t **tcb, StackType_t **stack,
                                   uint32_t *stack_words)
{
    *tcb = &idle_tcb;
    *stack = idle_stack;
    *stack_words = configMINIMAL_STACK_SIZE;
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    for (;;) {
    }
}

void app_core_pre_sleep(uint32_t *expected_idle_ticks)
{
    if (!app_core_can_sleep(idis_app_core())) {
        *expected_idle_ticks = 0;
    }
}

static void worker_task(void *argument)
{
    (void)argument;
    uint8_t item;
    for (;;) {
        if (xQueueReceive(save_queue_handle(), &item, portMAX_DELAY) == pdPASS
            && item == SAVE_WORK_ITEM) {
            int critical = idis_power()->freertos_critical_pending != 0u;
            idis_power()->freertos_critical_pending = 0;
            if (critical) {
                idis_app_save_critical_now();
            } else {
                idis_app_save_periodic_now();
            }
            if (critical) {
                (void)xSemaphoreGive(save_done_handle());
            }
        }
    }
}

static int freertos_request_critical_save(void)
{
    uint8_t item = SAVE_WORK_ITEM;

    idis_power()->freertos_critical_pending = 1;
    /* Depth-1 coalescing: a queued periodic item is promoted to the critical
     * save because the worker checks this flag before it saves. */
    (void)xQueueSend(save_queue_handle(), &item, 0);
    if (xSemaphoreTake(save_done_handle(), pdMS_TO_TICKS(2000u)) != pdPASS) {
        return -1;
    }
    return 0;
}

static void freertos_request_periodic_save(void)
{
    uint8_t item = SAVE_WORK_ITEM;

    (void)xQueueSend(save_queue_handle(), &item, 0);
}

static void app_task(void *argument)
{
    (void)argument;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        ndv_timer_tick(nd_idis_board_time_link(&idis_storage()->board));
        idis_app_poll();
        idis_app_second_step();
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(10));
    }
}

int main(void)
{
    mcu_init(NULL);
    /* FreeRTOS owns SysTick and enables interrupts when the scheduler starts;
     * reset the legacy timer list without arming the bare-metal tick. */
    ndv_timer_reset(nd_idis_board_time_link(&idis_storage()->board));
    mcu_clear_watchdog();
    if (idis_app_init() != 0) {
        return -1;
    }

    if (xQueueCreateStatic(SAVE_QUEUE_DEPTH, sizeof(uint8_t),
                           &idis_power()->freertos_save_item,
                           &save_queue_buffer) == NULL
        || xSemaphoreCreateBinaryStatic(&save_done_buffer) == NULL) {
        return -1;
    }
    app_core_set_save_hooks(idis_app_core(), freertos_request_critical_save,
                            freertos_request_periodic_save);

    if (xTaskCreateStatic(app_task, "app", APP_TASK_STACK_WORDS, NULL,
                          APP_TASK_PRIORITY, app_stack, &app_tcb) == NULL
        || xTaskCreateStatic(worker_task, "work", WORKER_TASK_STACK_WORDS,
                             NULL, WORKER_TASK_PRIORITY, worker_stack,
                             &worker_tcb) == NULL) {
        return -1;
    }
    vTaskStartScheduler();
    for (;;) {
    }
}
