#include "FreeRTOS.h"
#include "task.h"

/* Static idle task storage: the images run with no FreeRTOS heap. */
static StackType_t idle_stack[configMINIMAL_STACK_SIZE];
static StaticTask_t idle_tcb;

void vApplicationGetIdleTaskMemory(StaticTask_t **tcb, StackType_t **stack,
                                   configSTACK_DEPTH_TYPE *stack_words)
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
        __asm volatile("wfi");
    }
}
