#include "targets/metering/stategrid_single/protocol645/dl645_read.h"

#include "components/profiles/stategrid_single/include/nd_sg645_access.h"

int8_t dl645_read_di(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                     uint8_t *len, struct context_645_t *ctx)
{
    return (int8_t)nd_sg645_read_di(instance, p_rx, p_tx, len, ctx);
}
