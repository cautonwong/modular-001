#include "645id_table.h"

#include "components/profiles/stategrid_single/include/nd_sg_generated.h"

int dl645_table_get(uint32_t id, uintptr_t *addr, uint16_t *format,
                    uint32_t *info)
{
    return nd_sg645_lookup(id, addr, format, info);
}
