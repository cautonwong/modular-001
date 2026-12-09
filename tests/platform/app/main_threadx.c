#include "threadx_entry.h"
#include "smoke.h"

static nd_threadx_storage_t storage;

nd_threadx_storage_t *nd_threadx_storage(void);

nd_threadx_storage_t *nd_threadx_storage(void)
{
    return &storage;
}

int main(void)
{
    app_smoke();
    return nd_threadx_entry_start();
}
