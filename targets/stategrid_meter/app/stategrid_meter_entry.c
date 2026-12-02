#include "targets/stategrid_meter/board/uart_driver.h"
#include "targets/stategrid_meter/app/meter_flags.h"
#include "targets/stategrid_meter/app/resource_ids.h"
#include "targets/stategrid_meter/app/port.h"
#include "targets/stategrid_meter/board/board_io.h"
#include "components/protocol/dl698/fr_698.h"
#include "components/core/ports/pipeline_view.h"
#include "components/protocol/dl698/fr_698_context.h"
#include "components/core/bus/nd_bus.h"
#include "targets/stategrid_meter/app/events/gs_record.h"
#include "targets/stategrid_meter/board/meter_config.h"
#include "targets/stategrid_meter/board/meter_status.h"
#include "targets/stategrid_meter/mapper_698/factory_cfg.h"
#include "targets/stategrid_meter/app/dl698_parameter_adapter.h"
#include "targets/stategrid_meter/app/display/display_data_port.h"
#include "targets/stategrid_meter/app/freeze/freeze_data_port.h"
#include "targets/stategrid_meter/app/events/event_data_port.h"
#include "targets/stategrid_meter/app/dl698_object_port.h"
#include "targets/stategrid_meter/app/dl698_record_port.h"
#include "targets/stategrid_meter/app/dl698_report_port.h"
#include "targets/stategrid_meter/app/dl698_security_port.h"
#include "targets/stategrid_meter/app/dl645_object_port.h"
#include "targets/stategrid_meter/app/platform_adapter.h"
#include "targets/stategrid_meter/app/meter_base_port.h"
#include "targets/stategrid_meter/app/backlight_adapter.h"
#include "targets/stategrid_meter/app/record_storage_adapter.h"
#include "targets/stategrid_meter/app/relay_status_adapter.h"
#include "targets/stategrid_meter/app/metering_input_adapter.h"
#include "targets/stategrid_meter/app/timer_adapter.h"
#include "resource_tool.h"
#include "cpu_surport.h"
#include "targets/stategrid_meter/app/app_entry.h"
#include "targets/stategrid_meter/app/pids.h"
#include "targets/stategrid_meter/app/stategrid_context.h"
#include "targets/stategrid_meter/app/ram_budget.h"
#include "targets/stategrid_meter/app/app_config.h"
#include "targets/stategrid_meter/board/board_flash.h"
#include "targets/stategrid_meter/app/resource_blocks.h"
#include "targets/stategrid_meter/persistence/legacy_control_block.h"
#include "targets/stategrid_meter/persistence/legacy_energy_layout.h"
#include "targets/stategrid_meter/persistence/meter_record.h"
#include "targets/stategrid_meter/app/driver_entry.h"
#include "targets/stategrid_meter/app/iar_linker_symbols.h"
#include "targets/stategrid_meter/mapper_698/resource_map.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "targets/stategrid_meter/app/key_config.h"
#include "components/protocol/dl698/fr_698_message.h"
#include "targets/stategrid_meter/app/uart_timeout.h"
#include "components/protocol/dl645/fr_645_context.h"
#include "targets/stategrid_meter/persistence/meter_base_view.h"
#include "infra/memory/arena.h"
#include "domain/load_control/load_control.h"
#include "targets/stategrid_meter/app/metering/demand_adapter.h"
#include "targets/stategrid_meter/app/metering_energy_adapter.h"
#include "targets/stategrid_meter/board/board_eeprom.h"
#include "infra/drivers/storage/block/block_ops.h"
#include "infra/storage/pulse_snapshot.h"

/* The supply callbacks take void *instance; register_* declares a typed
 * instance pointer. The ABI is identical, so match it here. */
typedef int16_t (*resource_supply_fn)(stategrid_context_t *, uint16_t,
                                      uint32_t *, uint32_t *, uint32_t *);
typedef int (*resource_map_fn)(stategrid_context_t *, uint32_t, uint8_t *,
                               uint16_t, void *, uint16_t);


#ifdef ND_FIRMWARE_SIM
int nd_sim_should_stop(stategrid_context_t * instance);
void nd_sim_after_run(stategrid_context_t * instance);
void nd_sim_event(uint8_t from, uint8_t to, uint8_t ctrl, uint16_t len);
void nd_sim_filter(const char *pipeline, uint8_t filter_id, int ret);
void nd_sim_storage_layout(uint32_t used, uint32_t region);
#endif


struct mbase_control_block_t* mbase_cb_do_not_operation;//只用于仿真调试监控

/* What the pipeline container used to hold: one 698 context and the inbound
 * and outbound FIFO pair for a serial channel. */
typedef struct
{
    uint8_t id;
    struct context_698_t *ctx;
    struct fifo_t *in;
    struct fifo_t *out;
    nd_dl698_record_ctx_t record_ctx;
    nd_dl698_report_ctx_t report_ctx;
    nd_dl698_security_ctx_t security_ctx;
} stategrid_698_link_t;

static stategrid_698_link_t link_4851;
static stategrid_698_link_t link_plc;
static stategrid_698_link_t link_ir;

/* One entry per 698 channel. The 698 block is sized from
 * STG_698_LINK_COUNT, so a link missing from this table has no budget; the
 * static assert keeps the count and the table equal. */
typedef struct
{
    stategrid_698_link_t *link;
    uint8_t id;
    uint8_t channel;
} stategrid_698_channel_t;

static const stategrid_698_channel_t stategrid_698_channels[] = {
    { &link_4851, STG_PID_RX_698, UART_RS4851_CHL },
    { &link_plc, STG_PID_PLC_RX_698, UART_MODULE_CHL },
    { &link_ir, STG_PID_IR_RX_698, UART_IR_CHL },
};

_Static_assert(STG_698_LINK_COUNT
                   == sizeof(stategrid_698_channels)
                          / sizeof(stategrid_698_channels[0]),
               "STG_698_LINK_COUNT must match the 698 channel table");

static struct context_645_t ctx_645_server;
static nd_pipeline_view_t rx645_view;


void csstack_base_init(void)
{
#ifdef ND_FIRMWARE_SIM
    return;
#else
    uint8_t *p = (uint8_t *)&CSTACK$$Base;

    char *stack_check = "stack overflow\n";

    ndv_memcopy(p,stack_check,15);
#endif
}



int update_instance_rtc(stategrid_context_t * instance)
{
    uint32_t ts;
    struct tm *time = &((stategrid_context_t *)instance)->time;

    ts = rtc_mktime(time);
    ts += 1;
    rtc_localtime(ts, time);
    return 0;
}

/* Unsolicited reports call ctx->send(instance, NULL, mesg); the link and the
 * instance are fixed by the composition root. */
static stategrid_698_link_t *dl698_plc_link;
static stategrid_context_t *dl698_instance;

static int stategrid_698_send(stategrid_698_link_t *link,
                              stategrid_context_t *instance,
                              nd_dl698_msg_t *mesg)
{
    nd_pipeline_view_t pipeline = { 0 };

    if ((link == NULL) || (instance == NULL) || (mesg == NULL)
        || (link->ctx == NULL) || (link->out == NULL)) {
        return -1;
    }

    pipeline.id = link->id;
    pipeline.ctx = link->ctx;
    pipeline.out_queue = link->out;
    fr_tx_698_entry(instance, &pipeline, mesg);
    return 0;
}

static int stategrid_dl698_send(void *context,
                                void *pipeline,
                                nd_dl698_msg_t *mesg)
{
    (void)context;
    (void)pipeline;
    if ((dl698_plc_link == NULL) || (dl698_instance == NULL) || (mesg == NULL)) {
        return -1;
    }
    return stategrid_698_send(dl698_plc_link, dl698_instance, mesg);
}

static void stategrid_698_poll(stategrid_698_link_t *link,
                               stategrid_context_t *instance)
{
    nd_pipeline_view_t pipeline = { 0 };
    nd_dl698_msg_t mesg = { 0 };

    if ((link == NULL) || (instance == NULL) || (link->ctx == NULL)
        || (link->in == NULL) || (link->out == NULL)) {
        return;
    }

    pipeline.id = link->id;
    pipeline.ctx = link->ctx;
    pipeline.in_queue = link->in;
    pipeline.out_queue = link->out;

    if ((fr_uart_timeout(instance, link->id) != 0)
        && (fifoBuf_getUsed(link->in) >= 12))
    {
        link->ctx->fr_err = 0;
        link->ctx->fr_err = fr_rx_698_entry(instance, &pipeline, &mesg);
        if (link->ctx->fr_err > 0)
        {
            link->ctx->fr_err = fr_gatekeeper_698_server(instance, &pipeline,
                                                         &mesg);
        }
    }
}


static uint32_t stategrid_645_password_index(void *instance, uint8_t level)
{
    uint32_t index = ((uint32_t)RES_DEV_EEPROM << 24)
                     + ((uint32_t)mbase_block_parameter << 16);

    (void)instance;
    if (level == 0x02) {
        index += Meter_02Password;
    } else if (level == 0x04) {
        index += Meter_04Password;
    }
    return index;
}

static int communication_channel_init(stategrid_context_t * p_instance, stategrid_698_link_t *link, uint8_t chl_type)
{
    struct context_698_t* ctx_698 = NULL;
    stategrid_context_t *ctx = ((stategrid_context_t *)p_instance);

    //初始化698接收上下文
    link->ctx = nd_malloc(p_instance, control_block_698_name, sizeof(struct context_698_t));
    if (link->ctx == NULL)
    {
        return false;
    }
    ctx_698 = link->ctx;
    ctx_698->object_port = dl698_object_port();
    ctx_698->object_ctx = ctx;
    link->record_ctx.instance = ctx;
    link->record_ctx.record_storage = &ctx->record_storage;
    link->record_ctx.resource = &ctx->resource;
    link->record_ctx.platform = &ctx->platform;
    link->record_ctx.apdu_cache = ctx->apdu_cache;
    link->record_ctx.object_size = nd_size;
    ctx_698->record_port = dl698_record_port();
    ctx_698->record_ctx = &link->record_ctx;
    link->report_ctx.instance = ctx;
    link->report_ctx.platform = &ctx->platform;
    link->report_ctx.resource = &ctx->resource;
    link->report_ctx.rtc_cnt = &ctx->fr698_report.rtc_cnt;
    link->report_ctx.ac_power_off_sec_cnt = &ctx->ac_power_off_sec_cnt;
    link->report_ctx.reset_flag = &ctx->reset_flag;
    link->report_ctx.report_flag = &ctx->fr698_report.report_flag;
    ctx_698->report_port = dl698_report_port();
    ctx_698->report_ctx = &link->report_ctx;
    link->security_ctx.instance = ctx;
    link->security_ctx.parameter = &ctx->parameter;
    ctx_698->security_port = dl698_security_port();
    ctx_698->security_ctx = &link->security_ctx;
    ctx_698->apdu_cache = ctx->apdu_cache;
    ctx_698->time = &ctx->time;
    ctx_698->cfg_connect = &ctx->cfg_connect;
    ctx_698->parameter = &ctx->parameter;
    ctx_698->record_storage = &ctx->record_storage;
    ctx_698->platform = &ctx->platform;
    ctx_698->resource = &ctx->resource;
    ctx_698->plc_ctx = ctx->plc_698_ctx;
    ctx_698->reset_flag = &ctx->reset_flag;
    ctx_698->ac_power_off_sec_cnt = &ctx->ac_power_off_sec_cnt;
    ctx_698->rtc_cnt = &ctx->fr698_report.rtc_cnt;
    ctx_698->report_flag = &ctx->fr698_report.report_flag;
    ctx_698->object_size = nd_size;
    if (chl_type == FR_698_CHL_PLC)
    {
        ctx->dl698_plc_ctx = ctx_698;
    }

    ctx_698->apdu = nd_malloc(p_instance, control_block_698_name, sizeof(struct fifo_t));
    uint8_t* apdu = nd_malloc(p_instance, control_block_698_name, Max698_apdu);
    link->in = nd_malloc(p_instance, control_block_698_name, sizeof(struct fifo_t));
    uint8_t* in = nd_malloc(p_instance, control_block_698_name, Max698len);
    link->out = nd_malloc(p_instance, control_block_698_name, sizeof(struct fifo_t));
    uint8_t* out = nd_malloc(p_instance, control_block_698_name, Max698len);
    if ((ctx_698->apdu == NULL) || (apdu == NULL) || (link->in == NULL)
        || (in == NULL) || (link->out == NULL) || (out == NULL))
    {
        return false;
    }
    fifoBuf_init(ctx_698->apdu, apdu, Max698_apdu);
    fifoBuf_init(link->in, in, Max698len);
    fifoBuf_init(link->out, out, Max698len);

    if(chl_type<4){
        uint8_t* buf = nd_malloc(p_instance, control_block_cache, 8);
        if (buf == NULL)
        {
            return false;
        }
        fifoBuf_init(&ctx->pipe_uart[chl_type], buf, 8);
    }
    communication_chlx_init(link->out, link->in, chl_type , p_instance);

    link->ctx->send = stategrid_dl698_send;
    return true;
}

/* RS485-1 carries both 698 and 645. A 645 frame is 68 | 6-byte address | 68,
 * so byte 7 separates it from a 698 frame, whose length bytes occupy 1..3. */
static void dispatch_645_rs4851(stategrid_context_t * instance)
{
    struct fifo_t* irq = &((stategrid_context_t *)instance)->pipe_uart[UART_RS4851_CHL];
    struct fifo_t* rx = link_4851.in;
    nd_dl645_msg_t mesg;

    if ((rx645_view.ctx == NULL) || (fifoBuf_getUsed(irq) == 0)
        || (fifoBuf_getUsed(rx) < 8)
        || (fifoBuf_peekByteB(rx, 0) != 0x68)
        || (fifoBuf_peekByteB(rx, 7) != 0x68))
    {
        return;
    }
    (void)fifoBuf_getByte(irq);
    memset(&mesg, 0, sizeof(mesg));
    if (fr_rx_645_entry(instance, &rx645_view, &mesg) > 0)
    {
        fr_gatekeeper_645_server(instance, &rx645_view, &mesg);
    }
}

__no_init uint8_t nd_memory[STG_RAM_ARENA_SIZE]; //26

static stategrid_board_state_t stategrid_board;

void stategrid_board_init(stategrid_board_state_t *state)
{
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof(*state));
}

stategrid_board_state_t *stategrid_board_root(void)
{
    return &stategrid_board;
}

static void trace_event(uint8_t to, uint8_t ctrl)
{
#ifdef ND_FIRMWARE_SIM
    nd_sim_event(STG_PID_KERNEL, to, ctrl, 0);
#else
    (void)to;
    (void)ctrl;
#endif
}

static void push_meter_event(stategrid_context_t *instance, uint8_t ctrl)
{
    fifoBuf_putByte(((stategrid_context_t *)instance)->meter_events, ctrl);
    trace_event(STG_PID_METER_BASE, ctrl);
}

static void push_lowpower_event(stategrid_context_t *instance, uint8_t ctrl)
{
    fifoBuf_putByte(((stategrid_context_t *)instance)->lowpower_events, ctrl);
    trace_event(STG_PID_LOWPOWER_WAKEUP, ctrl);
}

/* The record adapter posts here; the resource tick consumes one per pass,
 * matching the kernel's one-message-per-pass dispatch order. */
void stategrid_record_enqueue(stategrid_context_t *instance, uint16_t record_id)
{
    fifoBuf_putData(((stategrid_context_t *)instance)->records, &record_id,
                    sizeof(record_id));
    trace_event(STG_PID_RESOURCE_MANAGER, 0);
}

static void publish_event(stategrid_context_t *instance, nd_event_topic_t topic)
{
    nd_event_t event = { 0 };

    event.topic = topic;
    event.timestamp_ms = ((stategrid_context_t *)instance)->ms;
    nd_bus_publish(&event);
}

static void publish_power_event(stategrid_context_t *instance, uint8_t on)
{
    nd_event_t event = { 0 };

    event.topic = ND_EVENT_POWER_CHANGE;
    event.timestamp_ms = ((stategrid_context_t *)instance)->ms;
    event.data.power.on = on;
    nd_bus_publish(&event);
}

static void power_tick(stategrid_context_t *instance)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);

#ifndef WIN32
    uint32_t addr = 0;
    int ret = 0;
    uint16_t metertype = 0;
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

    if (ctx->ac_power_status == AC_POWER_ON)
    {
        if (ac_power_off_monitor())
        {
            device_power_close(instance);
            PowerOff_Save_data(instance);

            ringbuffer_clear(ctx->meter_events);
            push_meter_event(instance, MSG_POWEROFF);
            ctx->ac_power_status = AC_POWER_OFF;
            publish_power_event(instance, 0);
        }
    }
    else if (ac_power_on_monitor())
    {
        addr = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ND_METER_TYPE_PARAM_ID);
        ret = nd_get_index_port(port, addr, (uint8_t*)&metertype, 2);
        if(ret < 0)
        {
            metertype = (uint16_t)(init_Meter_Type[0] |
                                   ((uint16_t)init_Meter_Type[1] << 8));
        }
        nd_meter_status_metertype_set(instance, metertype);

        device_power_open(instance, NULL);
        ringbuffer_clear(ctx->meter_events);
        push_meter_event(instance, MSG_POWERON);
        ctx->ac_power_status = AC_POWER_ON;
        publish_power_event(instance, 1);
    }
#else
    (void)instance;
#endif
}

static void second_tick(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

    if (fifoBuf_getUsed(&ctx->pipe_rtc) > 0)
    {
        uint8_t byte = (uint8_t)fifoBuf_getByte(&ctx->pipe_rtc);
#if WIN32
        if (byte == 1)
#else
        if (byte == IRQ_RTC)
#endif
        {
            if (ctx->ac_power_status == AC_POWER_ON)
            {
                push_meter_event(instance, MSG_SECOND);
            }
            else
            {
                push_lowpower_event(instance, MSG_SECOND);
            }
            publish_event(instance, ND_EVENT_TICK_SECOND);
        }
    }
}

static void key_tick(stategrid_context_t *instance)
{
    uint8_t keydly = 0;
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

    if (fifoBuf_getUsed(&ctx->pipe_key) > 0)
    {
        uint8_t byte = (uint8_t)fifoBuf_getByte(&ctx->pipe_key);
#if WIN32
        if (byte == 2)
#else
        if (byte == IRQ_PMU)
#endif
        {
            if (ctx->ac_power_status == AC_POWER_ON)
            {
                push_meter_event(instance, MSG_PAGE_KEY_UP);
            }
            else
            {
                for (keydly = 0; keydly < keydlymax; keydly++)
                {
                    if (nd_board_key_released())
                    {
                        return;
                    }
                }
                if (keydly >= keydlymax)
                {
                    push_lowpower_event(instance, MSG_PAGE_KEY_UP);
                }
            }
        }
    }
}

static void io_poll(stategrid_context_t *instance)
{
    dispatch_645_rs4851(instance);
    stategrid_698_poll(&link_4851, instance);
    stategrid_698_poll(&link_plc, instance);
    stategrid_698_poll(&link_ir, instance);
}

static void event_tick(stategrid_context_t *instance)
{
#ifndef WIN32
    mcu_clear_watchdog();
    irq_transform_to_instance(instance);
#endif
    power_tick(instance);
    second_tick(instance);
    key_tick(instance);
}

static void meter_base_tick(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

    if (fifoBuf_getUsed(ctx->meter_events) > 0)
    {
        uint8_t ctrl = (uint8_t)fifoBuf_getByte(ctx->meter_events);
        int ret = app_meter_base_event(instance, ctrl);

#ifdef ND_FIRMWARE_SIM
        nd_sim_filter("app_meter_base", 0x00, ret);
#endif
    }
}

static void resource_tick(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);
    uint16_t record_id;

    if (fifoBuf_getUsed(ctx->records) >= sizeof(record_id))
    {
        fifoBuf_getData(ctx->records, &record_id, sizeof(record_id));
        sync_data_event(instance, record_id);
#ifdef ND_FIRMWARE_SIM
        nd_sim_filter("app_resource_manager", 0x01, 0);
#endif
    }
}

static void lowpower_tick(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

    if (fifoBuf_getUsed(ctx->lowpower_events) > 0)
    {
        uint8_t ctrl = (uint8_t)fifoBuf_getByte(ctx->lowpower_events);
        int ret = app_meter_lowpower_event(instance, ctrl);

#ifdef ND_FIRMWARE_SIM
        nd_sim_filter("pl_lowpower_wakeup", 0x01, ret);
#endif
    }
}

/* Waits for the PLC transmitter to drain before the report is cleared. The
 * bounds are the kernel loop's: 0x4FFFF watchdog-cleared polls, then a short
 * busy delay so the last byte leaves the shift register. */
static void report_poll(stategrid_context_t *instance)
{
    if (nd_fr698_report_pending(instance, link_plc.ctx))
    {
        uint32_t tick_report = 0x4FFFF;
        uint16_t dly = 0;
        while (tick_report)
        {
            mcu_clear_watchdog();
            if (fifoBuf_getUsed(link_plc.out) == 0)
            {
                tick_report = 1;
                dly = 10000;
                while (dly)
                {
                    dly--;
                }
            }
            tick_report--;
        }
        nd_fr698_report_clear(instance, link_plc.ctx);
    }
}

static void sleep_tick(stategrid_context_t *instance)
{
    if (((stategrid_context_t *)instance)->ac_power_status != AC_POWER_ON)
    {
        cpu_sleep_manage(instance, NULL);
    }
}

/* The snapshot region starts at STG_ENERGY_SNAPSHOT_OFFSET. A high water mark
 * equal to the region start means the next block would land on it, so the
 * guard rejects >=, not just >. */
static int energy_region_free(stategrid_context_t *instance, uint32_t *out_used)
{
    uint32_t eeprom_used = 0;

    if (get_device_used(instance, RES_DEV_EEPROM, &eeprom_used) != 1
        || eeprom_used >= STG_ENERGY_SNAPSHOT_OFFSET)
    {
        return 0;
    }
    if (out_used != NULL)
    {
        *out_used = eeprom_used;
    }
    return 1;
}

int baremetal_instance_entry_main(stategrid_context_t * instance, int argc, char** argv)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);

    stategrid_context_t *ctx = instance;

    stategrid_context_init(ctx);
    ctx->display_data = nd_display_data_port();
    ctx->freeze_data = nd_freeze_data_port();
    ctx->event_data = nd_event_data_port();

    resource_tool_attach(ctx);


    csstack_base_init();

    //初始化时间
    ctx->ms = 0;
    /*struct tm time =
    {
        .tm_year = 2021 - 1900,  
        .tm_mon = 3,                     
        .tm_mday = 30,
        .tm_hour = 23,
        .tm_min = 59,
        .tm_sec = 57
    };
    memcpy(&ctx->time, &time, sizeof(struct tm));*/
    read_mcu_rtc(0x00, &ctx->time);
    ///////////////////////////////申请一个cache的BLOCK = 02/////////////////////////////////////////////
    if (NULL == add_block(instance, RES_DEV_RAM, control_block_cache,
                          STG_RAM_CACHE_BLOCK_SIZE))
    {
        return -1;
    }
    

    ctx->reset_flag = 0x5A; //复位标志
    ctx->need_data_recovery = 0x5A;

    uint8_t* buf = nd_malloc(instance, control_block_cache, 4);
    if (buf == NULL)
    {
        return -1;
    }
    fifoBuf_init(&ctx->pipe_rtc, buf, 4);

    buf = nd_malloc(instance, control_block_cache, 8);
    if (buf == NULL)
    {
        return -1;
    }
    fifoBuf_init(&ctx->pipe_key, buf, 8);

    ctx->apdu_cache = nd_malloc(instance, control_block_cache, cache_max);
    if (ctx->apdu_cache == NULL)
    {
        return -1;
    }
        
    /////////////////////////////////////申请一个698应用的BLOCK = 03/////////////////////////////////////////////////
    if (NULL == add_block(instance, RES_DEV_RAM, control_block_698_name,
                          STG_698_BLOCK_SIZE))
    {
        return -1;
    }

    for (unsigned i = 0; i < STG_698_LINK_COUNT; i++)
    {
        stategrid_698_channels[i].link->id = stategrid_698_channels[i].id;
        if (!communication_channel_init(instance,
                                        stategrid_698_channels[i].link,
                                        stategrid_698_channels[i].channel))
        {
            return -1;
        }
    }
    rx645_view.id = STG_PID_RX_645;
    rx645_view.ctx = &ctx_645_server;
    rx645_view.in_queue = link_4851.in;
    rx645_view.out_queue = link_4851.out;
    dl698_plc_link = &link_plc;
    dl698_instance = instance;
    ctx->plc_698_ctx = link_plc.ctx;

    ////////////////////////////申请一个mbase应用的BLOCK = 04/////////////////////////////////////////////
    if (NULL == add_block(instance, RES_DEV_RAM, mbase_control_block_name, STG_RAM_MBASE_BLOCK_SIZE))
    {
        return -1;
    }
    uint32_t mbase_addr = 0;
    if (1 != get_block_frist_addr(instance, RES_DEV_RAM, mbase_control_block_name, &mbase_addr))
    {
        return -1;
    }
    mbase_cb_do_not_operation = (struct mbase_control_block_t*)mbase_addr;
    stategrid_context_set_mbase(ctx, mbase_cb_do_not_operation);
    {
        stategrid_context_t *product = (stategrid_context_t *)instance;
        struct mbase_control_block_t *mb = product->mbase;

        ctx_645_server.resource = &product->resource;
        ctx_645_server.record_storage = &product->record_storage;
        ctx_645_server.apdu_cache = product->apdu_cache;
        ctx_645_server.mbase_valid = mb != NULL;
        ctx_645_server.tsa = mb != NULL ? nd_mbase_tsa(mb) : NULL;
        ctx_645_server.metertype = mb != NULL ? &nd_mbase_metertype(mb) : NULL;
        ctx_645_server.infrared_auth_timeout =
            mb != NULL ? &nd_mbase_infrared_auth_timeout(mb) : NULL;
        ctx_645_server.factor_mode =
            mb != NULL ? &nd_mbase_factor_mode(mb) : NULL;
        ctx_645_server.pass02_err_cnt =
            mb != NULL ? &nd_mbase_Pass02Err_Cnt(mb) : NULL;
        ctx_645_server.pass04_err_cnt =
            mb != NULL ? &nd_mbase_Pass04Err_Cnt(mb) : NULL;
        ctx_645_server.backlight_tmr =
            mb != NULL ? &nd_mbase_BackLightTmr(mb) : NULL;
        ctx_645_server.lcd_autodis_list_num =
            mb != NULL ? &nd_mbase_lcd_autodis_list_num(mb) : NULL;
        ctx_645_server.lcd_autodis_keep_sec =
            mb != NULL ? &nd_mbase_lcd_autodis_keep_sec(mb) : NULL;
        ctx_645_server.commdisp_ir485 =
            mb != NULL ? &nd_mbase_commdisp_ir485(mb) : NULL;
        ctx_645_server.commdisp_plc =
            mb != NULL ? &nd_mbase_commdisp_plc(mb) : NULL;
        ctx_645_server.handler_code =
            mb != NULL ? nd_mbase_handler_code(mb) : NULL;
        ctx_645_server.password_index = stategrid_645_password_index;
        ctx_645_server.object_port = dl645_object_port();
        ctx_645_server.object_ctx = product;
    }
    //mbase分三个区
    //mbase_block_static
    size_t mbase_block_static_size = STG_RAM_MBASE_STATIC_SIZE;
    struct resource_block_t* static_block = add_inside_block(instance, RES_DEV_RAM, mbase_control_block_name, mbase_block_static, mbase_block_static_size, 0x00);
    if (NULL == static_block)
    {
        return -1;
    }
    memset((uint8_t*)static_block->first_addr, 0x00, mbase_block_static_size);
    //mbase_block_cache
    size_t mbase_block_cache_size = STG_RAM_MBASE_CACHE_SIZE;
    struct resource_block_t* cache_block = add_inside_block(instance, RES_DEV_RAM, mbase_control_block_name, mbase_block_cache, mbase_block_cache_size, mbase_block_static_size);
    if (NULL == cache_block)
    {
        return -1;
    }
    memset((uint8_t*)cache_block->first_addr, 0x00, mbase_block_cache_size);
    //mbase_block_persistent
    size_t mbase_block_persistent_size = STG_RAM_MBASE_PERSISTENT_SIZE;
    struct resource_block_t* persistent_block = add_inside_block(instance, RES_DEV_RAM, mbase_control_block_name, mbase_block_persistent, mbase_block_persistent_size, mbase_block_static_size + mbase_block_cache_size);
    if (NULL == persistent_block)
    {
        return -1;
    }

    /* Demand owns a fixed arena in the instance instead of a resource block so
     * the metadata budget counts stay unchanged. */
    nd_arena_init(&ctx->demand_arena, ctx->demand_arena_buffer,
                  sizeof(ctx->demand_arena_buffer));
    ctx->demand = nd_demand_adapter_create(nd_arena_allocator(&ctx->demand_arena),
                                           nd_mb_active_power_ptr(instance));
    if (ctx->demand == NULL)
    {
        return -1;
    }

    /* Relay load control owns a fixed arena in the instance like demand. */
    nd_arena_init(&ctx->relay_state_arena, ctx->relay_state_buffer,
                  sizeof(ctx->relay_state_buffer));
    ctx->relay_control = load_control_create(nd_arena_allocator(&ctx->relay_state_arena));
    if (ctx->relay_control == NULL)
    {
        return -1;
    }

    //注册EPROM
    if (1 != add_device(instance, RES_DEV_EEPROM, 0x00))
    {
        return -1;
    }
    //注册FLASH
    if (1 != add_device(instance, RES_DEV_FLASH, BOARD_FLASH_SECTOR))
    {
        return -1;
    }


    //注册参数区1 及其备份区
    if (NULL == register_parameter(instance, RES_DEV_EEPROM, mbase_block_parameter_1, 1 * 1024, (resource_supply_fn)supply_parameter_1_info))
    {
        return -1;
    }
    if (NULL == register_parameter(instance, RES_DEV_EEPROM, mbase_block_parameter_1_bp, 1 * 1024, (resource_supply_fn)supply_parameter_1_info))
    {
        return -1;
    }

    //注册事件的管理区/参数区
    if (NULL == register_parameter(instance, RES_DEV_EEPROM, mbase_block_parameter, 15 * 1024, (resource_supply_fn)supply_parameter_info))
    {
        return -1;
    }


    //申请一块参数保存区的EPROM区域 及备份区
    if (NULL == add_block(instance, RES_DEV_EEPROM, mbase_block_static_eprom, mbase_block_static_size))//主区
    {
        return -1;
    }
    if (NULL == add_block(instance, RES_DEV_EEPROM, mbase_block_static_eprom_bp, mbase_block_static_size))//备份
    {
        return -1;
    }

    //申请一块掉电保存的EPROM区域
    if (NULL == add_block(instance, RES_DEV_EEPROM, mbase_block_persistent_eprom, mbase_block_persistent_size))
    {
        return -1;
    }


    //注册事件
    if (NULL == register_log(instance, RES_DEV_EEPROM, mbase_block_event, RES_DEV_EEPROM, mbase_block_parameter, 26 * 1024, (resource_supply_fn)supply_event_info))
    {
        return -1;
    }

    /* Bind the energy snapshot after every EEPROM block is registered. The
     * guard reads the allocator high water mark, so a future add_block that
     * crosses 0xC000 fails boot instead of silently sharing the region. The
     * legacy record offset is also pinned: adoption reads exactly the bytes
     * the old firmware wrote. */
    {
        uint32_t eeprom_used = 0;
        uint32_t persistent_addr = 0;
        nd_pulse_snapshot_config_t energy_config;

        if (!energy_region_free(instance, &eeprom_used)
            || get_block_frist_addr(instance, RES_DEV_EEPROM,
                                    mbase_block_persistent_eprom,
                                    &persistent_addr) != 1
            || persistent_addr + 3u != STG_ENERGY_LEGACY_RECORD_OFFSET)
        {
            return -1;
        }
        nd_eeprom_block_init(&ctx->energy_block, board_eeprom(ctx->board),
                             BOARD_EEPROM_SIZE);
        energy_config.block = nd_eeprom_block_port(&ctx->energy_block);
        energy_config.offset = STG_ENERGY_SNAPSHOT_OFFSET;
        energy_config.blob_bytes = STG_ENERGY_SNAPSHOT_BLOB_BYTES;
        if (nd_pulse_snapshot_init(&ctx->energy_store_storage,
                                   &energy_config) != 0)
        {
            return -1;
        }
        ctx->energy_store = nd_pulse_snapshot_port(&ctx->energy_store_storage);
        ctx->legacy_energy_offset = persistent_addr + 3u;
        ctx->legacy_energy_flag_offset =
            persistent_addr + legacy_energy_ec_offset();
        ctx->legacy_energy_ec2_energy_index =
            ((uint32_t)RES_DEV_EEPROM << 24)
            + ((uint32_t)mbase_block_parameter_1 << 16) + Energy_block;
        ctx->legacy_energy_ec2_month_index =
            ((uint32_t)RES_DEV_EEPROM << 24)
            + ((uint32_t)mbase_block_parameter_1 << 16) + UseEnergy_block;
        /* Bind the singleton ledger once, before any read path can build a
         * handle from mbase alone and miss the store. */
        (void)metering_energy_ledger_from_instance(ctx);
#ifdef ND_FIRMWARE_SIM
        nd_sim_storage_layout(eeprom_used, STG_ENERGY_SNAPSHOT_OFFSET);
#endif
    }

    //注册冻结1-flash
    //必须为flash 首个块，和升级文件缓存 共用
    if (NULL == register_log(instance, RES_DEV_FLASH, mbase_block_event_flash1, RES_DEV_EEPROM, mbase_block_parameter, (MinuteFreeze_SECTION_SIZE) * 4 * 1024, (resource_supply_fn)supply_event_flash_1_info))
    {
        return -1;
    }

    //注册冻结2-flash
    if (NULL == register_log(instance, RES_DEV_FLASH, mbase_block_event_flash2, RES_DEV_EEPROM, mbase_block_parameter, (HourFreeze_SECTION_SIZE + DayFreeze_SECTION_SIZE + MonthFreeze_SECTION_SIZE) * 4 * 1024, (resource_supply_fn)supply_event_flash_2_info))
    {
        return -1;
    }
    //申请一块-flash
    if (NULL == add_block(instance, RES_DEV_FLASH, public_block_flash, 4096*2))
    {
        return -1;
    }
    //注册一个698的MAP
    if (NULL == register_map(instance, res_map_698, (resource_map_fn)resource_map_698))
    {
        return -1;
    }

    /* Re-check after the last registration: a future EEPROM allocation added
     * below this point must not silently land on the snapshot region. */
    if (!energy_region_free(instance, NULL))
    {
        return -1;
    }
#ifdef WIN32
    init_timer(instance);
#endif
    uint32_t addr = 0;  
    get_block_frist_addr(instance, RES_DEV_RAM, mbase_block_static, &addr);//RAM对应的地址
    uint32_t res = get_res(RES_DEV_EEPROM, mbase_block_static_eprom);
    nd_get_block(instance, res, (uint8_t*)addr, mbase_block_static_size); //将EPROM中的数据恢复到RAM;  

    //复位次数
    uint32_t count = 0;
    addr = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16) + ResetCount);
    nd_get_index_port(port, addr, (uint8_t*)&count, sizeof(count));
    count++;
    nd_set_index_port(port, addr, (uint8_t*)&count, sizeof(count));

    ctx->ac_power_status = AC_POWER_OFF; // 初始化为停电模式
    
    
    for (;;)
    {
#ifdef ND_FIRMWARE_SIM
        if (nd_sim_should_stop(instance))
        {
            break;
        }
#endif
        io_poll(instance);
        event_tick(instance);
        meter_base_tick(instance);
        resource_tick(instance);
        lowpower_tick(instance);
        report_poll(instance);
        sleep_tick(instance);
#ifdef ND_FIRMWARE_SIM
        nd_sim_after_run(instance);
#endif
    }
    return 0;
}




int main(int argc, char** argv)
{
    stategrid_context_t * instance = NULL;
    
#ifndef WIN32
    mcu_init(NULL);
    
    ndv_timer_init();
    
    stategrid_board_init(&stategrid_board);
    instance = stategrid_context_create(RES_DEV_RAM, (uint32_t)&nd_memory, STG_RAM_ARENA_SIZE, STG_RAM_METADATA_SIZE, resource_block_name);
    if (instance == NULL)
    {
        return -1;
    }
    dl698_parameter_attach(instance);
    stategrid_platform_attach(instance);
    stategrid_record_storage_attach(instance);
    stategrid_meter_base_attach(instance);
    stategrid_backlight_attach(instance);
    stategrid_relay_status_attach(instance);
    stategrid_metering_input_attach(instance);
    stategrid_timer_attach(instance);

    //初始化硬件
    dev_init(instance, AC_POWER_OFF);

    //初始化固件
    board_irq_bind(instance->board);
#endif // !WIN32

    baremetal_instance_entry_main(instance, argc, argv);
}

