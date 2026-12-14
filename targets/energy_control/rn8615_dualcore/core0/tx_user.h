#ifndef TX_USER_H
#define TX_USER_H

/* RN8615 ThreadX core0: timer processing stays in the ISR, there is no
 * dynamic pool, and optional kernel tables are compiled out so the image
 * stays inside the 100 KiB ROM budget. Tick frequency: board.h (100 Hz). */
#define TX_TIMER_TICKS_PER_SECOND       100
#define TX_TIMER_PROCESS_IN_ISR
#define TX_DISABLE_REDUNDANT_CLEARING
#define TX_DISABLE_NOTIFY_CALLBACKS
#define TX_DISABLE_STACK_FILLING
#define TX_DISABLE_PREEMPTION_THRESHOLD
#define TX_MAX_PRIORITIES               8

#endif
