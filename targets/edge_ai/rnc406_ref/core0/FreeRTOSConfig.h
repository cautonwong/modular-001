#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* RNC406 Core0 FreeRTOS configuration. The kernel is the upstream 11.3.3
 * RISC-V port; the machine timer window is the manual 5.1.2.4 CLINT-compatible
 * block. The mtime rate is a board draft value (BOARD_MTIMER_HZ); no silicon
 * measurement exists. */
#define configUSE_PREEMPTION                    1
#define configUSE_TIME_SLICING                  1
#define configUSE_TICKLESS_IDLE                 0
#define configCPU_CLOCK_HZ                      ( ( unsigned long ) 32768 )
#define configTICK_RATE_HZ                      ( ( TickType_t ) 100 )
#define configMAX_PRIORITIES                    5
#define configMINIMAL_STACK_SIZE                128
#define configMAX_TASK_NAME_LEN                 8
#define configUSE_16_BIT_TICKS                  0
#define configUSE_MUTEXES                       0
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           0
#define configUSE_QUEUE_SETS                    0
#define configUSE_TASK_NOTIFICATIONS            0
#define configUSE_TIMERS                        0
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configUSE_MALLOC_FAILED_HOOK            0
#define configSUPPORT_STATIC_ALLOCATION         1
#define configSUPPORT_DYNAMIC_ALLOCATION        0
#define configCHECK_FOR_STACK_OVERFLOW          2
#define configUSE_TRACE_FACILITY                0
#define configUSE_STATS_FORMATTING_FUNCTIONS    0
#define configUSE_NEWLIB_REENTRANT              0
#define configUSE_LIST_DATA_INTEGRITY_CHECK_BYTES 0
#define configQUEUE_REGISTRY_SIZE               0
#define configNUM_THREAD_LOCAL_STORAGE_POINTERS 0
#define configISR_STACK_SIZE_WORDS              256
#define configMTIME_BASE_ADDRESS                ( 0xE0030000UL )
#define configMTIMECMP_BASE_ADDRESS             ( 0xE0030008UL )
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_xTaskGetSchedulerState          0
#define INCLUDE_uxTaskPriorityGet               0
#define INCLUDE_vTaskPrioritySet                0
#define INCLUDE_vTaskDelete                     0
#define INCLUDE_vTaskCleanUpResources           0
#define INCLUDE_xTaskGetCurrentTaskHandle       0

#define configASSERT( x )                                                    \
    do {                                                                     \
        if( ( x ) == 0 ) {                                                   \
            for( ;; ) { __asm volatile( "wfi" ::: "memory" ); }              \
        }                                                                    \
    } while( 0 )

#endif
