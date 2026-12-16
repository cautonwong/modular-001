#include "soc_port.h"

/* Relative include avoids shadowing Zephyr's own <soc.h> in the Zephyr image. */
#include "../../../infra/soc/st/stm32u5/soc.h"

uint32_t soc_lptim_raw(void)
{
    return nd_stm32u5_lptim_raw();
}

int soc_lptim_is_lse(void)
{
    return nd_stm32u5_lptim_is_lse();
}

void soc_clock_smoke(void)
{
    (void)nd_stm32u5_clock_set_profile(ND_STM32U5_CLOCK_RUN_LP);
}

void soc_dma_smoke(void)
{
    uint8_t src[4] = {1u, 2u, 3u, 4u};
    uint8_t dst[4] = {0u, 0u, 0u, 0u};

    nd_stm32u5_dma_copy(dst, src, sizeof(dst));
}

int soc_lvd_triggered(void)
{
    return nd_stm32u5_lvd_triggered();
}

void soc_wdt_start(void)
{
    nd_stm32u5_wdt_start(0xFFFFu);
}

void soc_wdt_kick(void)
{
    nd_stm32u5_wdt_kick();
}

void soc_low_power(void)
{
    __asm volatile("wfi" ::: "memory");
}
