#ifndef ND_INFRA_SOC_V85XXP_V8500_CLOCK_TIMEBASE_H
#define ND_INFRA_SOC_V85XXP_V8500_CLOCK_TIMEBASE_H

#include <stdint.h>

/* 32.768 kHz RTC wake counter; 24 usable bits, free-running across sleep.
 * The SoC layer reports raw hardware facts only; the domain timebase maps
 * them to its own source enum. */
#define ND_V85XXP_LPTIM_BITS 24u
uint32_t nd_v85xxp_lptim_raw(void);
int nd_v85xxp_lptim_is_lse(void);

#endif
