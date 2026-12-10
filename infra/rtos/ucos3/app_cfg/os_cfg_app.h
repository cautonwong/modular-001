#ifndef ND_INFRA_RTOS_UCOS3_APP_CFG_OS_CFG_APP_H
#define ND_INFRA_RTOS_UCOS3_APP_CFG_OS_CFG_APP_H

/* Kernel-side object sizes for the platform-matrix uC/OS-III image. The
 * idle task and ISR stacks are static arrays compiled into os_cfg_app.c. */

#define OS_CFG_ISR_STK_SIZE                 128u
#define OS_CFG_MSG_POOL_SIZE                32u
#define OS_CFG_TASK_STK_LIMIT_PCT_EMPTY     10u

#define OS_CFG_IDLE_TASK_STK_SIZE           64u

#define OS_CFG_STAT_TASK_PRIO               (OS_CFG_PRIO_MAX - 2u)
#define OS_CFG_STAT_TASK_RATE_HZ            10u
#define OS_CFG_STAT_TASK_STK_SIZE           100u

#define OS_CFG_TICK_RATE_HZ                 1000u

#define OS_CFG_TMR_TASK_PRIO                (OS_CFG_PRIO_MAX - 3u)
#define OS_CFG_TMR_TASK_STK_SIZE            128u
#define OS_CFG_TMR_TASK_RATE_HZ             10u

#endif
