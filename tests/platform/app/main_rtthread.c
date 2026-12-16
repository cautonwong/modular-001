#include "rtthread_entry.h"

#include <rtthread.h>
#include <rthw.h>

#include "smoke.h"

void rt_hw_board_init(void);

static nd_rtthread_storage_t storage;

int main(void)
{
    app_smoke();
    rt_hw_interrupt_disable();
    rt_hw_board_init();
    rt_system_timer_init();
    rt_system_scheduler_init();
    rt_system_timer_thread_init();
    rt_thread_idle_init();
    if (nd_rtthread_entry_start(&storage) != RT_EOK) {
        return 1;
    }
    rt_system_scheduler_start();
    return 0;
}
