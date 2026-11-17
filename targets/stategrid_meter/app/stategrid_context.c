#include "targets/stategrid_meter/app/stategrid_context.h"

#include "nidavellir.h"

static stategrid_context_t context;
static const void *bound_instance;

stategrid_context_t *stategrid_context_bind(void *instance)
{
    struct instance_t *p = instance;

    context.instance = p;
    context.time = &p->time;
    context.ms = &p->ms;
    context.ac_power_status = &p->ac_power_statue;
    context.pipe_rtc = &p->pipe_rtc;
    context.pipe_key = &p->pipe_key;
    context.pipe_uart = p->pipe_uart;
    context.resource_block = p->resource_block;
    bound_instance = instance;
    return &context;
}

void stategrid_context_set_mbase(struct mbase_control_block_t *mbase)
{
    context.mbase = mbase;
}

/* The kernel callbacks still receive struct instance_t *. Recover the product
 * context here; Wave 5 removes the instance and this seam. */
stategrid_context_t *stategrid_context_from(const void *instance)
{
    return instance == bound_instance ? &context : 0;
}
