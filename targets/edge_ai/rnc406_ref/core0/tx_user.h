#ifndef TX_USER_H
#define TX_USER_H

/* RNC406 ThreadX build: no dynamic pools, timer processing in the ISR, and
 * no redundant clearing keeps the image inside the 100 KiB budget. */
#define TX_TIMER_TICKS_PER_SECOND       100
#define TX_TIMER_PROCESS_IN_ISR
#define TX_DISABLE_REDUNDANT_CLEARING
#define TX_DISABLE_NOTIFY_CALLBACKS
#define TX_DISABLE_STACK_FILLING
#define TX_DISABLE_PREEMPTION_THRESHOLD
#define TX_MAX_PRIORITIES               8

#endif
