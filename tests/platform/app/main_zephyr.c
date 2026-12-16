#include "zephyr_entry.h"

#include "smoke.h"

void nd_stm32u5_system_init(void);

int main(void)
{
    nd_stm32u5_system_init();
    app_smoke();
    return nd_zephyr_entry_start();
}
