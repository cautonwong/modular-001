#include "ucos3_entry.h"
#include "smoke.h"

static nd_ucos3_storage_t storage;

int main(void)
{
    app_smoke();
    return nd_ucos3_entry_start(&storage);
}
