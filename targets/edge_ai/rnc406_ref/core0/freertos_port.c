#include "FreeRTOS.h"
#include "task.h"

void freertos_risc_v_trap_handler(void);

void nd_rnc406_freertos_port_init(void)
{
    /* The RISC-V port does not install mtvec itself; the product must point
     * it at the kernel trap handler before the scheduler enables MIE. Mask
     * MIE first: board_init() left the timer armed with MIE set. */
    __asm volatile("csrci mstatus, 8" ::: "memory");
    __asm volatile("csrw mtvec, %0" : : "r"(freertos_risc_v_trap_handler));
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    for (;;) {
        __asm volatile("wfi" ::: "memory");
    }
}

static struct {
    StaticTask_t tcb;
    StackType_t stack[configMINIMAL_STACK_SIZE];
} s_idle_task __attribute__((aligned(16)));

void vApplicationGetIdleTaskMemory(StaticTask_t **tcb,
                                   StackType_t **stack,
                                   uint32_t *stack_size)
{
    *tcb = &s_idle_task.tcb;
    *stack = s_idle_task.stack;
    *stack_size = configMINIMAL_STACK_SIZE;
}
