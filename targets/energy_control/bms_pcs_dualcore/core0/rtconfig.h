#ifndef RT_CONFIG_H__
#define RT_CONFIG_H__

/* Minimal RT-Thread 5.1.0 configuration for the BMS/PCS core 0 image.
 * Static task storage only: no heap, no libc, no shell or device drivers. */
#define RT_THREAD_PRIORITY_MAX 32
#define RT_TICK_PER_SECOND 1000
#define RT_NAME_MAX 12
#define RT_ALIGN_SIZE 8
#define RT_CPUS_NR 1
#define RT_BACKTRACE_LEVEL_MAX_NR 1
#define RT_USING_SEMAPHORE
#define RT_USING_HOOK
#define RT_USING_IDLE_HOOK
#define RT_DEBUG 0
#define RT_DEBUG_INIT 0
#define RT_USING_OVERFLOW_CHECK 0

#endif
