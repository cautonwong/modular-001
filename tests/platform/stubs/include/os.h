#ifndef HFP_STUB_UCOS3_OS_H
#define HFP_STUB_UCOS3_OS_H

/* Minimal uC/OS-III native API surface for the contract compile. */

#include <stdint.h>

typedef uint32_t CPU_STK;
typedef uint32_t CPU_TS;
typedef uint32_t OS_ERR;
typedef uint32_t OS_OPT;
typedef uint32_t OS_TICK;
typedef uint32_t OS_MSG_QTY;
typedef uint32_t OS_PRIO;
typedef void (*OS_TASK_PTR)(void *);

typedef struct {
    uint32_t unused;
} OS_TCB;

typedef struct {
    uint32_t unused;
} OS_SEM;

#define OS_ERR_NONE            0u
#define OS_OPT_PEND_BLOCKING   0u
#define OS_OPT_TIME_DLY        0u
#define OS_OPT_TASK_STK_CHK    0x0001u
#define OS_OPT_TASK_STK_CLR    0x0002u

void OSInit(OS_ERR *err);
void OSSemCreate(OS_SEM *sem, const char *name, uint16_t count, OS_ERR *err);
void OSTaskCreate(OS_TCB *tcb, const char *name, OS_TASK_PTR task,
                  void *arg, OS_PRIO prio, CPU_STK *stack_base,
                  uint32_t stack_limit, uint32_t stack_size,
                  OS_MSG_QTY queue_size, OS_TICK time_quanta, void *ext,
                  OS_OPT opt, OS_ERR *err);
void OSStart(OS_ERR *err);
uint32_t OSSemPend(OS_SEM *sem, OS_TICK timeout, OS_OPT opt, CPU_TS *ts,
                   OS_ERR *err);
uint32_t OSTimeDlyHMSM(uint16_t hours, uint16_t minutes, uint16_t seconds,
                       uint16_t milliseconds, OS_OPT opt, OS_ERR *err);

#endif
