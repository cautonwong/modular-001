#include <rtthread.h>

#include "board_clock.h"

/* Minimal STM32U5 board bring-up for the platform-matrix RT-Thread image.
 * The clock tree is already configured by startup.c; this file starts the
 * 1 ms SysTick tick and answers the kernel's console hook. */

#define SYST_CSR (*(volatile uint32_t *)0xE000E010u)
#define SYST_RVR (*(volatile uint32_t *)0xE000E014u)
#define SYST_CVR (*(volatile uint32_t *)0xE000E018u)
#define SYST_CSR_ENABLE   (1u << 0)
#define SYST_CSR_TICKINT  (1u << 1)
#define SYST_CSR_CLKSRC   (1u << 2)

void rt_hw_board_init(void);
void SysTick_Handler(void);

void rt_hw_board_init(void)
{
    SYST_CSR = 0u;
    SYST_RVR = (HFP_BOARD_CPU_CLOCK_HZ / RT_TICK_PER_SECOND) - 1u;
    SYST_CVR = 0u;
    SYST_CSR = SYST_CSR_ENABLE | SYST_CSR_TICKINT | SYST_CSR_CLKSRC;
}

void rt_hw_console_output(const char *text)
{
    (void)text;
}

void SysTick_Handler(void)
{
    rt_interrupt_enter();
    rt_tick_increase();
    rt_interrupt_leave();
}
