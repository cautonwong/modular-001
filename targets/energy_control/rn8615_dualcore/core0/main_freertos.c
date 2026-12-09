#include "freertos_riscv.h"
#include "hfp_rtos_app.h"

#include "infra/rtos/freertos/freertos_entry.h"
#include "targets/energy_control/rn8615_dualcore/board/board.h"

/* Caller-provided FreeRTOS task stack and TCB: the composition root owns the
 * writable memory, the infra entry owns the native kernel calls. */
static nd_freertos_storage_t freertos_storage;

int main(void)
{
    board_init();
    nd_rn8615_freertos_init();
    return nd_freertos_entry_start(&freertos_storage);
}
