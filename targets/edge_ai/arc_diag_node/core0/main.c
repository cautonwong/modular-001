#include "infra/rtos/freertos/freertos_entry.h"

/* Caller-provided FreeRTOS task stack and TCB: the composition root owns the
 * writable memory, the W3-01 entry owns the native kernel calls. */
static nd_freertos_storage_t freertos_storage;

int main(void)
{
    return nd_freertos_entry_start(&freertos_storage);
}
