#include "targets/stategrid_meter/app/stategrid_context.h"

#include "nidavellir.h"

static stategrid_context_t context;
static const void *bound_instance;

/* Typed replacements for the legacy pipeline inboxes. Producers append in the
 * first half of a loop pass; the ticks consume one entry per pass, which is
 * the depth the kernel's one-message-per-pass dispatch allowed. */
static struct fifo_t meter_events;
static uint8_t meter_events_buf[16];
static struct fifo_t lowpower_events;
static uint8_t lowpower_events_buf[16];
static struct fifo_t records;
static uint8_t records_buf[64];

stategrid_context_t *stategrid_context_bind(void *instance)
{
    struct instance_t *p = instance;

    fifoBuf_init(&meter_events, meter_events_buf, sizeof(meter_events_buf));
    fifoBuf_init(&lowpower_events, lowpower_events_buf,
                 sizeof(lowpower_events_buf));
    fifoBuf_init(&records, records_buf, sizeof(records_buf));
    context.instance = p;
    context.meter_events = &meter_events;
    context.lowpower_events = &lowpower_events;
    context.records = &records;
    context.plc_698_ctx = NULL;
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
