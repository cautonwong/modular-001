#include "freertos_entry.h"
#include "smoke.h"

static nd_freertos_storage_t storage;

int main(void)
{
    app_smoke();
    return nd_freertos_entry_start(&storage);
}
