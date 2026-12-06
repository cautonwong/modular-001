#include "infra/rtos/freertos/freertos_entry.h"
#include "infra/soc/nxp/mcxn947/mpu.h"

#include "module_slots.h"

/* Caller-provided FreeRTOS task stack and TCB: the composition root owns the
 * writable memory, the W3-01 entry owns the native kernel calls. */
static nd_freertos_storage_t freertos_storage;

static void configure_module_mpu(void)
{
    const nd_mpu_region_t *regions = nd_edge_ai_module_mpu_regions();
    uint32_t count = nd_edge_ai_module_slot_count();
    uint32_t slot;

    if (regions == NULL) {
        return;
    }
    for (slot = 0u; slot < count; slot++) {
        nd_mpu_configure_slot(slot, &regions[slot * 2u],
                              &regions[slot * 2u + 1u]);
    }
}

int main(void)
{
    configure_module_mpu();
    return nd_freertos_entry_start(&freertos_storage);
}
