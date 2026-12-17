#include "targets/metering/idis_single/board/time_link_instance.h"

#include <stdint.h>

#include "app_core.h"
#include "wiring_idis.h"
#include "wiring_state.h"

#include "cpu_surport.h"
#include "infra/soc/v85xxp/v8500/time_link.h"

uint32_t idis_runtime_uptime_seconds(void)
{
    return idis_power()->systick_ticks / 100u;
}

void SysTick_Handler(void)
{
    idis_power()->systick_ticks++;
    ndv_timer_tick(nd_idis_board_time_link(&idis_storage()->board));
    app_core_tick_from_isr(idis_app_core());
}

/* Bare metal never uses SVC or PendSV; named entries keep the shared vector
 * table explicit. entry_freertos.c gets them from the kernel port instead. */
void SVC_Handler(void)
{
    for (;;) {
    }
}

void PendSV_Handler(void)
{
    for (;;) {
    }
}

int main(void)
{
    mcu_init(NULL);
    cm0_systick_init(1);
    ndv_timer_init(nd_idis_board_time_link(&idis_storage()->board));
    if (idis_app_init() != 0) {
        return -1;
    }
    __asm volatile("cpsie i" ::: "memory");

    for (;;) {
        idis_app_poll();
        if (app_core_can_sleep(idis_app_core())) {
            __asm volatile("wfi" ::: "memory");
        }
        idis_app_second_step();
    }
}
