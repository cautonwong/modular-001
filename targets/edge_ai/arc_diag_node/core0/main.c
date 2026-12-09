#include "infra/rtos/freertos/freertos_entry.h"
#include "infra/soc/nxp/mcxn947/mpu.h"

#include "module_slots.h"

/* Caller-provided FreeRTOS task stack and TCB: the composition root owns the
 * writable memory, the W3-01 entry owns the native kernel calls. */
static nd_freertos_storage_t freertos_storage;

int main(void)
{
    /* System init already enabled the MPU; no module slot is reachable
     * until a loader selects its regions. */
    nd_mpu_disable_slots(nd_edge_ai_module_mpu_region_count());
    return nd_freertos_entry_start(&freertos_storage);
}
