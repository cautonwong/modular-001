#include "infra/soc/v85xxp/v8500/nd_v8500_transport.h"

#include "cpu_surport.h"

void nd_board_watchdog_kick(void)
{
    mcu_clear_watchdog();
}
