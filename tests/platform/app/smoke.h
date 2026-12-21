#ifndef HFP_PLATFORM_SMOKE_H
#define HFP_PLATFORM_SMOKE_H

#include <stdint.h>

/* The platform smoke word at the fixed .smoke address. Bit 0: LPTIM advanced,
 * bit 1: IWDG/WWDT was kicked. */
extern volatile uint32_t hfp_smoke_status;

void app_smoke(void);

#endif
