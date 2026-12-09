#ifndef HFP_PLATFORM_SOC_PORT_H
#define HFP_PLATFORM_SOC_PORT_H

#include <stdint.h>

/* One adapter per SoC package. The composition app sees only these facts. */
#define SOC_LPTIM_BITS 16u
uint32_t soc_lptim_raw(void);
int soc_lptim_is_lse(void);
void soc_clock_smoke(void);
void soc_dma_smoke(void);
int soc_lvd_triggered(void);
void soc_wdt_start(void);
void soc_wdt_kick(void);
void soc_low_power(void);

#endif
