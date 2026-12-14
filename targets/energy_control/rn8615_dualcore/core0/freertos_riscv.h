#ifndef ND_TARGET_RN8615_FREERTOS_RISCV_H
#define ND_TARGET_RN8615_FREERTOS_RISCV_H

#include <stddef.h>
#include <stdint.h>

/* The FreeRTOS RISC-V port owns the trap entry and the compare-register
 * globals; this target provides the SysTimer-based setup hook and installs
 * the port trap vector before the scheduler starts. */
void nd_rn8615_freertos_init(void);

void freertos_risc_v_trap_handler(void);
extern uint64_t ullNextTime;
extern volatile uint64_t *pullMachineTimerCompareRegister;
extern const size_t uxTimerIncrementsForOneTick;

#endif
