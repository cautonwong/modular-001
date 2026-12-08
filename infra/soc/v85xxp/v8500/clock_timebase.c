#include "infra/soc/v85xxp/v8500/clock_timebase.h"

#include "target.h"
#include "lib_clk.h"

uint32_t nd_v85xxp_lptim_raw(void)
{
    return (uint32_t)(RTC->WKUCNTR & RTC_WKUCNT_WKUCNT_Msk);
}

int nd_v85xxp_lptim_is_lse(void)
{
    /* PMU STS bit 32K is the crystal presence/health signal used by the
     * vendor clock driver; without it the RTC runs from the internal RC. */
    return (PMU->STS & PMU_STS_EXIST_32K) != 0u ? 1 : 0;
}
