#ifndef HFP_PLATFORM_BOARD_CLOCK_H
#define HFP_PLATFORM_BOARD_CLOCK_H

/* STM32U5 smoke-image core clock, shared by the FreeRTOS and RT-Thread
 * platform ports so their SysTick reloads cannot drift. */
#define HFP_BOARD_CPU_CLOCK_HZ 16000000u

#endif
