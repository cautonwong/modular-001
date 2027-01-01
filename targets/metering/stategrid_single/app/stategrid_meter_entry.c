#include "targets/metering/stategrid_single/board/time_link_instance.h"
#include "targets/metering/stategrid_single/board/uart_driver.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_link_seams.h"
#include "components/protocol/dl698/nd698_frame.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_report_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_connect_security_port.h"
#include "targets/metering/stategrid_single/security/dl698_esam_port.h"
#include "components/core/ports/pipeline_view.h"
#include "wiring/wiring_stategrid.h"
#include "components/core/utils/utils.h"
#include "components/core/bus/nd_bus.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "targets/metering/stategrid_single/board/meter_config.h"
#include "targets/metering/stategrid_single/board/meter_status.h"
#include "components/profiles/stategrid_single/protocol698/factory_cfg.h"
#include "targets/metering/stategrid_single/app/display/display_data_port.h"
#include "components/profiles/stategrid_single/include/freeze_data_port.h"
#include "components/profiles/stategrid_single/include/event_data_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_object_port.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_record_port.h"
#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_security_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl645_object_port.h"
#include "resource_tool.h"
#include "cpu_surport.h"
#include "targets/metering/stategrid_single/app/app_entry.h"
#include "targets/metering/stategrid_single/app/pids.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/app/ram_budget.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "targets/metering/stategrid_single/board/board_flash.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/profiles/stategrid_single/persistence/legacy_energy_layout.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/driver_entry.h"
#include "targets/metering/stategrid_single/app/iar_linker_symbols.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "targets/metering/stategrid_single/app/key_config.h"
#include "targets/metering/stategrid_single/app/uart_timeout.h"
#include "app_core.h"
#include "components/protocol/dl645/nd645_engine.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "domains/power_control/load_control/load_control.h"
#include "components/profiles/stategrid_single/include/demand_adapter.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "targets/metering/stategrid_single/board/board_eeprom.h"
#include "infra/drivers/storage/block/block_ops.h"
#include "components/storage/engine/pulse_snapshot.h"
#include <string.h>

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



/* One entry per 698 channel. The 698 block is sized from
 * STG_698_LINK_COUNT, so a link missing from this table has no budget; the
 * static assert keeps the count and the table equal. */
typedef struct
{
    uint8_t id;
    uint8_t uart;
    uint8_t channel;
} stategrid_698_channel_t;

static const stategrid_698_channel_t stategrid_698_channels[] = {
    { STG_PID_RX_698, UART_RS4851_CHL, ND698_CHL_RS485_1 },
    { STG_PID_PLC_RX_698, UART_MODULE_CHL, ND698_CHL_PLC },
    { STG_PID_IR_RX_698, UART_IR_CHL, ND698_CHL_IR },
};

_Static_assert(STG_698_LINK_COUNT
                   == sizeof(stategrid_698_channels)
                          / sizeof(stategrid_698_channels[0]),
               "STG_698_LINK_COUNT must match the 698 channel table");


/* The engine writes the response APDU at the headroom of the shared frame
 * buffer; the frame builder then prepends the header behind it. Both copies
 * move forward with the destination below the source, so the overlap is safe. */

static void stategrid_698_frame_to_out(stategrid_context_t *instance,
                                       stategrid_698_link_t *link,
                                       const uint8_t *addr, uint8_t addr_len,
                                       uint8_t sa, uint8_t ca, uint8_t ctrl,
                                       uint16_t apdu_len)
{
    nd698_tx_frame_t tx;
    nd_mut_span_t out = { instance->dl698_tx, STG_698_TX_SIZE, 0 };
    const uint8_t *apdu = instance->dl698_tx + STG_698_TX_OFFSET;

    if ((nd698_frame_tx_begin(&tx, out, addr, addr_len, sa, ca, ctrl,
                                 apdu_len) != 0)
        || (nd698_frame_tx_apdu(&tx, (nd_span_t){ apdu, apdu_len }) != 0)
        || (nd698_frame_tx_finish(&tx) != 0)) {
        return;
    }
    (void)fifoBuf_putData(link->out, instance->dl698_tx, tx.length);
}

#ifdef __arm__
__attribute__((noinline))
int nd698_link_apply_effect(void *meter, uint8_t kind, uint8_t client,
                            uint8_t channel, uint32_t value)
{
    stategrid_context_t *instance = (stategrid_context_t *)meter;
    struct mbase_control_block_t *m = sg_mbase(instance);

    switch (kind) {
    case ND698_EFFECT_CONNECT_SET:
        nd_mbase_connect_status(m)[channel][client] = 1;
        nd_mbase_current_connect_channel(m)[client] = channel;
        nd_mbase_connect_timeout_cnt(m)[channel][client] = 0;
        break;
    case ND698_EFFECT_CONNECT_CLEAR:
    case ND698_EFFECT_SESSION_TIMEOUT:
        nd_mbase_esam_connect_timeout(m)[channel][client] = 0;
        /* fall through */
    case ND698_EFFECT_CONNECT_REJECT:
        nd_mbase_connect_status(m)[channel][client] = 0;
        nd_mbase_connect_timeout(m)[channel][client] = 0;
        break;
    case ND698_EFFECT_CONNECT_DEADLINE:
        nd_mbase_connect_timeout(m)[channel][client] = value;
        break;
    case ND698_EFFECT_ESAM_DEADLINE:
        nd_mbase_esam_connect_timeout(m)[channel][client] = value;
        break;
    case ND698_EFFECT_PROGRAM_LIST_CLEAR:
        return nd_record_storage_clear_program_list(instance, NULL, NULL);
    case ND698_EFFECT_TERM_AUTH_CLEAR:
        nd_mbase_term_auth_timeout(m) = 0;
        break;
    case ND698_EFFECT_CLIENT_ADDR_SET:
        nd_mbase_clientaddr(m)[channel] = (uint8_t)value;
        break;
    default:
        break;
    }
    return 0;
}
#else
static int stategrid_698_apply_effect(stategrid_context_t *instance,
                                      struct mbase_control_block_t *m,
                                      const nd698_effect_t *effect)
{
    uint16_t channel = effect->channel;
    uint16_t client = effect->client;

    switch (effect->kind) {
    case ND698_EFFECT_CONNECT_SET:
        nd_mbase_connect_status(m)[channel][client] = 1;
        nd_mbase_current_connect_channel(m)[client] = (uint8_t)channel;
        nd_mbase_connect_timeout_cnt(m)[channel][client] = 0;
        break;
    case ND698_EFFECT_CONNECT_CLEAR:
    case ND698_EFFECT_SESSION_TIMEOUT:
        nd_mbase_esam_connect_timeout(m)[channel][client] = 0;
        /* fall through */
    case ND698_EFFECT_CONNECT_REJECT:
        nd_mbase_connect_status(m)[channel][client] = 0;
        nd_mbase_connect_timeout(m)[channel][client] = 0;
        break;
    case ND698_EFFECT_CONNECT_DEADLINE:
        nd_mbase_connect_timeout(m)[channel][client] = effect->value;
        break;
    case ND698_EFFECT_ESAM_DEADLINE:
        nd_mbase_esam_connect_timeout(m)[channel][client] = effect->value;
        break;
    case ND698_EFFECT_PROGRAM_LIST_CLEAR:
        return nd_record_storage_clear_program_list(instance, NULL, NULL);
    case ND698_EFFECT_TERM_AUTH_CLEAR:
        nd_mbase_term_auth_timeout(m) = 0;
        break;
    case ND698_EFFECT_CLIENT_ADDR_SET:
        nd_mbase_clientaddr(m)[channel] = (uint8_t)effect->value;
        break;
    default:
        break;
    }
    return 0;
}

static int stategrid_698_apply_effects(stategrid_context_t *instance,
                                       stategrid_698_link_t *link)
{
    nd698_effect_t effect;
    struct mbase_control_block_t *m = sg_mbase(instance);
    int status = 0;

    while (nd698_engine_take_effects(link->engine, &effect, 1) > 0) {
        if (stategrid_698_apply_effect(instance, m, &effect) != 0) {
            status = -1;
        }
    }
    return status;
}
#endif

static void stategrid_698_poll(stategrid_698_link_t *link,
                               stategrid_context_t *instance)
{
    if ((fr_uart_timeout(instance, link->id) != 0)
        && (fifoBuf_getUsed(link->in) >= 12))
    {
        while (fifoBuf_getUsed(link->in) > 0)
        {
            uint8_t byte = (uint8_t)fifoBuf_getByte(link->in);
            nd698_engine_rx_t rx = nd698_engine_feed(link->engine, byte);

            if (nd698_engine_take_rx_ok(link->engine))
            {
                struct mbase_control_block_t *m = instance->mbase;
                if (link->channel == ND698_CHL_IR) {
                    nd_mbase_BackLightTmr(m) = (uint16_t)(2 *
                        nd_mbase_lcd_autodis_list_num(m) *
                        nd_mbase_lcd_autodis_keep_sec(m));
                    nd_mbase_commdisp_ir485(m) = 2;
                } else if (link->channel == ND698_CHL_RS485_1) {
                    nd_mbase_commdisp_ir485(m) = 2;
                } else if (link->channel == ND698_CHL_PLC) {
                    nd_mbase_commdisp_plc(m) = 2;
                }
            }
            if (rx == ND698_RX_FRAME_READY)
            {
                nd_mut_span_t out = {
                    instance->dl698_tx + STG_698_TX_OFFSET,
                    (uint16_t)(STG_698_TX_SIZE - STG_698_TX_OFFSET), 0
                };
                int length = nd698_engine_take_response(link->engine, out);
                if (length > 0) {
                    stategrid_698_frame_to_out(instance, link,
                        nd_mbase_tsa(instance->mbase), 6, 5,
                        nd698_engine_last_ca(link->engine),
                        nd698_engine_response_ctrl(link->engine),
                        (uint16_t)length);
                }
                break;
            }
        }
    }

    nd698_engine_tick(link->engine, rtc_mktime(&instance->time));
#ifndef __arm__
    (void)stategrid_698_apply_effects(instance, link);
#endif
}

int stategrid_dl698_disconnect(void *instance, uint8_t client,
                               uint8_t channel)
{
    stategrid_context_t *ctx = instance;
    if (ctx == NULL) {
        return -1;
    }
    static const uint8_t link_of_channel[ND698_CHL_PLC + 1] = {
        [ND698_CHL_IR] = 2u,
        [ND698_CHL_RS485_1] = 0u,
        [ND698_CHL_PLC] = 1u,
    };
    stategrid_698_link_t *link;

    if (channel > ND698_CHL_PLC) {
        return -1;
    }
    link = &ctx->dl698_links[link_of_channel[channel]];
    if (nd698_engine_disconnect(link->engine, client, channel) != 0) {
        return -1;
    }
#ifndef __arm__
    if (stategrid_698_apply_effects(ctx, link) != 0) {
        return -1;
    }
#endif
    return 1;
}

int stategrid_dl698_disconnect_all_channel(void *instance, uint8_t client)
{
    uint8_t channel;

    for (channel = 0; channel < ND698_CHL_NUM; channel++) {
        (void)stategrid_dl698_disconnect(instance, client, channel);
    }
    /* Channel ND698_CHL_RS485_2 is not wired, so the loop always fails. */
    return -1;
}

/* One active-report pass. The engine owns scheduling/retry; the target only
 * frames the returned APDU and queues it on the PLC link. */
int stategrid_dl698_active_report(void *instance)
{
    stategrid_context_t *ctx = instance;
    stategrid_698_link_t *link;
    nd_mut_span_t out;
    uint8_t addr[6];
    uint32_t now;
    int length;
    uint8_t i;

    if (ctx == NULL) {
        return -1;
    }
    link = &ctx->dl698_links[1];
    if ((link->engine == NULL) || (ctx->dl698_tx == NULL)) {
        return -1;
    }
    out = (nd_mut_span_t){ ctx->dl698_tx + STG_698_TX_OFFSET,
                           (uint16_t)(STG_698_TX_SIZE - STG_698_TX_OFFSET), 0 };
    now = rtc_mktime(&ctx->time);
    length = nd698_engine_report_poll(link->engine, now, out);
    if (length <= 0) {
        return length;
    }
    const uint8_t *tsa = nd_mbase_tsa(((stategrid_context_t *)instance)->mbase);
    for (i = 0; i < sizeof(addr); i++) {
        addr[i] = tsa[sizeof(addr) - 1u - i];
    }
    stategrid_698_frame_to_out(ctx, link, addr, sizeof(addr), 0x05, 0x00,
                               0x83, (uint16_t)length);
    return length;
}


static __attribute__((noinline)) int communication_channel_init(stategrid_context_t * p_instance,
                                      stategrid_698_link_t *link,
                                      uint8_t uart_chl, uint8_t channel)
{
    stategrid_context_t *ctx = p_instance;
    struct fifo_t *fifo;
    uint8_t *buffer;
    uint8_t *out_buf;
    uint8_t *rx_buf;

    /* Engine storage is a user allocation from the 698 resource block. */
    size_t engine_size = nd698_engine_size();
    link->record_ctx.instance = ctx;
    link->record_ctx.apdu_cache = ctx->apdu_cache;
    link->record_ctx.channel = channel;
    link->report_ctx.instance = ctx;
#ifndef __arm__
    link->record_ctx.record_storage = ctx;
    link->record_ctx.resource = ctx;
    link->record_ctx.platform = ctx;
    link->record_ctx.object_size = nd_size;
    link->report_ctx.platform = ctx; link->report_ctx.resource = ctx;
    link->report_ctx.rtc_cnt = &ctx->fr698_report.rtc_cnt;
    link->report_ctx.ac_power_off_sec_cnt = &ctx->ac_power_off_sec_cnt;
    link->report_ctx.reset_flag = &ctx->reset_flag;
    link->report_ctx.report_flag = &ctx->fr698_report.report_flag;
#endif

#ifndef __arm__
    link->security_ctx.instance = ctx;
    link->security_ctx.parameter = ctx;
    link->esam_ctx.instance = ctx;
    link->connect_ctx.instance = ctx;
    link->connect_ctx.parameter = ctx;
#endif
    link->channel = channel;

#ifdef __arm__
    {
        uint32_t link_idx = (uint32_t)(link - ctx->dl698_links);
        uint8_t *base = (uint8_t *)ctx + STG_RAM_OFF_698 + STG_698_SHARED_SIZE
                        + link_idx * STG_698_CHANNEL_SIZE;
        link->engine = base;
        base += STG_ALIGN4(STG_698_ENGINE_STORAGE);
        link->in = (struct fifo_t *)(void *)base;
        base += STG_ALIGN4(sizeof(struct fifo_t));
        buffer = base;
        base += STG_ALIGN4(STG_698_WIRE_FRAME_MAX);
        link->out = (struct fifo_t *)(void *)base;
        fifo = link->out;
        base += STG_ALIGN4(sizeof(struct fifo_t));
        out_buf = base;
        base += STG_ALIGN4(STG_698_TX_SIZE);
        rx_buf = base;
    }
#else
    {
        const uint16_t alloc_sizes[6] = {
            (uint16_t)engine_size,
            sizeof(struct fifo_t), STG_698_WIRE_FRAME_MAX,
            sizeof(struct fifo_t), STG_698_TX_SIZE, STG_698_RX_RING_SIZE,
        };
        void *alloc_p[6];
        for (uint8_t i = 0; i < 6; i++) {
            alloc_p[i] = nd_malloc(p_instance, control_block_698_name,
                                   alloc_sizes[i]);
        }
        link->engine = alloc_p[0];
        link->in = alloc_p[1];
        buffer = alloc_p[2];
        link->out = alloc_p[3];
        fifo = link->out;
        out_buf = alloc_p[4];
        rx_buf = alloc_p[5];
        for (uint8_t i = 0; i < 6; i++) {
            if (alloc_p[i] == NULL) { return false; }
        }
    }
#endif
    fifoBuf_init(link->in, buffer, STG_698_WIRE_FRAME_MAX);
    fifoBuf_init(fifo, out_buf, STG_698_TX_SIZE);

#ifndef __arm__
    uint8_t *buf = nd_malloc(p_instance, control_block_cache, 8);
    if (buf == NULL) { return false; }
    fifoBuf_init(&ctx->pipe_uart[uart_chl], buf, 8);
#endif

    link->meter = ctx;
    nd698_engine_bind_t bind = {
        .scratch = { ctx->dl698_scratch, STG_698_SCRATCH_SIZE, 0 },
        .work = ctx->dl698_work,
        .rx = { rx_buf, STG_698_RX_RING_SIZE, 0 },
#ifndef __arm__
        .object_port = dl698_object_port(),
        .object_ctx = ctx,
        .record_port = NULL, .report_port = NULL,
        .security_port = NULL, .esam_port = NULL,
        .connect_port = NULL,
        .security_ctx = &link->security_ctx,
        .esam_ctx = &link->esam_ctx,
        .connect_ctx = &link->connect_ctx,
#endif
        .record_ctx = &link->record_ctx,
        .report_ctx = &link->report_ctx,
        .meter = ctx,
        .tsa = nd_mbase_tsa(ctx->mbase),
        .channel = channel,
    };
    nd698_engine_init(link->engine, engine_size, &bind);

    if (channel == ND698_CHL_PLC) {
        ctx->dl698_report_ctx = &link->report_ctx;
#ifndef __arm__
        ctx->dl698_record_port = NULL;
#endif
        ctx->dl698_record_ctx = &link->record_ctx;
    }

    communication_chlx_init(link->out, link->in, uart_chl, p_instance);
    return true;
}

#ifdef __arm__
void nd645_link_on_frame(void *meter, uint8_t channel)
{
    struct mbase_control_block_t *m = sg_mbase((stategrid_context_t *)meter);
    (void)channel;
    nd_mbase_commdisp_ir485(m) = 2;
}

void nd645_link_on_handler(void *meter, const uint8_t handler[4])
{
    struct mbase_control_block_t *m = sg_mbase((stategrid_context_t *)meter);
    memcpy(nd_mbase_handler_code(m), handler, 4);
}
#else
static void stategrid_645_apply_effect(struct mbase_control_block_t *m,
                                       const nd645_effect_t *effect)
{
    switch (effect->kind) {
    case ND645_EFFECT_COMM_DISPLAY:
        if ((effect->channel == ND645_CHL_IR)
            || (effect->channel == ND645_CHL_RS485_1)) {
            nd_mbase_commdisp_ir485(m) = 2;
        } else if (effect->channel == ND645_CHL_PLC) {
            nd_mbase_commdisp_plc(m) = 2;
        }
        break;
    case ND645_EFFECT_BACKLIGHT:
        nd_mbase_BackLightTmr(m) = (uint16_t)effect->value;
        break;
    case ND645_EFFECT_HANDLER_STORE:
        memcpy(nd_mbase_handler_code(m), effect->bytes, 4);
        break;
    default:
        break;
    }
}
#endif

int nd645_link_follow_report(void *ctx, nd_mut_span_t out)
{
    return report_push_data_judge(ctx, out.ptr);
}

/* RS485-1 carries both 698 and 645. A 645 frame is 68 | 6-byte address | 68,
 * so byte 7 separates it from a 698 frame, whose length bytes occupy 1..3. */
static __attribute__((noinline)) void dispatch_645_rs4851(stategrid_context_t * instance)
{
    stategrid_645_link_t *server;
    stategrid_698_link_t *rs485;
#ifndef __arm__
    struct fifo_t* irq;
#endif
    struct fifo_t* rx;
    nd645_engine_rx_t event = ND645_RX_NEED_MORE;
    uint16_t used;
    uint16_t fed = 0;
    int length;

    server = &instance->dl645_link;
    rs485 = &instance->dl698_links[0];
    rx = rs485->in;
#ifdef __arm__
    if (!(instance->irq_bits & SG_IRQ_BIT_RS485)
        || (fifoBuf_getUsed(rx) < 8)
        || (fifoBuf_peekByteB(rx, 0) != 0x68)
        || (fifoBuf_peekByteB(rx, 7) != 0x68))
    {
        return;
    }
    instance->irq_bits &= (uint8_t)~SG_IRQ_BIT_RS485;
#else
    irq = &instance->pipe_uart[UART_RS4851_CHL];
    if ((fifoBuf_getUsed(irq) == 0)
        || (fifoBuf_getUsed(rx) < 8)
        || (fifoBuf_peekByteB(rx, 0) != 0x68)
        || (fifoBuf_peekByteB(rx, 7) != 0x68))
    {
        return;
    }
    (void)fifoBuf_getByte(irq);
#endif
    used = fifoBuf_getUsed(rx);
    while (fed < used)
    {
        uint8_t byte = (uint8_t)fifoBuf_peekByteB(rx, fed);

        fed++;
        event = nd645_engine_feed(server->engine, byte);
        if (event == ND645_RX_FRAME_READY)
        {
            break;
        }
    }
    if (event != ND645_RX_FRAME_READY)
    {
        /* The legacy filter rewinds the queue when no frame completes. */
        nd645_engine_rx_reset(server->engine);
        return;
    }
    fifoBuf_removeData(rx, fed);
    length = nd645_engine_take_response(server->engine,
        (nd_mut_span_t){ instance->dl698_tx, STG_698_TX_SIZE, 0 });
    if (length > 0)
    {
        (void)fifoBuf_putData(rs485->out, instance->dl698_tx,
                              (uint16_t)length);
    }
#ifndef __arm__
    {
        struct mbase_control_block_t *m = sg_mbase(instance);
        nd645_effect_t effect;
        while (nd645_engine_take_effects(server->engine, &effect, 1) > 0) {
            stategrid_645_apply_effect(m, &effect);
        }
    }
#endif
}

__no_init uint8_t nd_memory[STG_RAM_ARENA_SIZE]; //26

stategrid_board_state_t stategrid_board;

#ifdef __arm__
stategrid_context_t *stategrid_arm_ctx(void)
{
    return (stategrid_context_t *)nd_memory;
}
#endif

struct ndv_time_link *ndv_time_link_root(void)
{
    return &stategrid_board.time_link;
}

void stategrid_board_init(stategrid_board_state_t *state)
{
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof(*state));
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
#ifdef __arm__
    instance->meter_ev_mask |= (uint8_t)(1u << ctrl);
#else
    fifoBuf_putByte(instance->meter_events, ctrl);
#endif
    trace_event(STG_PID_METER_BASE, ctrl);
}

static void push_lowpower_event(stategrid_context_t *instance, uint8_t ctrl)
{
#ifdef __arm__
    instance->lowpower_ev_mask |= (uint8_t)(1u << ctrl);
#else
    fifoBuf_putByte(instance->lowpower_events, ctrl);
#endif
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


static void power_dispatch(stategrid_context_t *instance,
                           nd_power_event_kind_t kind)
{
#ifndef __arm__
    nd_power_event_t event = { .kind = kind };
    (void)nd_power_fsm_dispatch(app_core_power(&((stategrid_context_t *)instance)->core),
                                &event,
                                app_core_rings_empty(&((stategrid_context_t *)instance)->core));
#else
    (void)instance;
    (void)kind;
#endif
}

static void power_tick(stategrid_context_t *instance)
{
#ifndef WIN32
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr;
    int ret;
    uint16_t metertype;
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);
    uint8_t msg;
    uint8_t on;

    if (ctx->ac_power_status == AC_POWER_ON) {
        if (!ac_power_off_monitor()) return;
        power_dispatch(instance, ND_POWER_EVENT_AC_LOST);
        device_power_close(instance);
        PowerOff_Save_data(instance);
        msg = MSG_POWEROFF;
        on = 0;
    } else if (ac_power_on_monitor()) {
        power_dispatch(instance, ND_POWER_EVENT_AC_RESTORED);
        ret = sg_param1_io(port, ND_METER_TYPE_PARAM_ID, &metertype, 2, 0);
        if(ret < 0)
        {
            metertype = (uint16_t)(init_Meter_Type[0] |
                                   ((uint16_t)init_Meter_Type[1] << 8));
        }
        nd_meter_status_metertype_set(instance, metertype);
        device_power_open(instance, NULL);
        msg = MSG_POWERON;
        on = 1;
    } else {
        return;
    }
#ifdef __arm__
    ctx->meter_ev_mask = 0;
#else
    ringbuffer_clear(ctx->meter_events);
#endif
    push_meter_event(instance, msg);
    ctx->ac_power_status = on ? AC_POWER_ON : AC_POWER_OFF;
    stategrid_comm_publish_power_event(instance, on);
#else
    (void)instance;
#endif
}

static void second_tick(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);
#ifdef __arm__
    if (ctx->irq_bits & SG_IRQ_BIT_RTC) {
        ctx->irq_bits &= (uint8_t)~SG_IRQ_BIT_RTC;
        if (ctx->ac_power_status == AC_POWER_ON) push_meter_event(instance, MSG_SECOND);
        else push_lowpower_event(instance, MSG_SECOND);
    }
#else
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
            stategrid_comm_publish_event(instance, ND_EVENT_TICK_SECOND);
        }
    }
#endif
}

static void key_tick(stategrid_context_t *instance)
{
    uint8_t keydly = 0;
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);
#ifdef __arm__
    if (!(ctx->irq_bits & SG_IRQ_BIT_KEY)) return;
    ctx->irq_bits &= (uint8_t)~SG_IRQ_BIT_KEY;
    if (ctx->ac_power_status == AC_POWER_ON) {
        push_meter_event(instance, MSG_PAGE_KEY_UP);
    } else {
        for (keydly = 0; keydly < keydlymax; keydly++) {
            if (nd_board_key_released()) return;
        }
        push_lowpower_event(instance, MSG_PAGE_KEY_UP);
    }
#else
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
#endif
}

static __attribute__((noinline)) void io_poll(stategrid_context_t *instance)
{
    dispatch_645_rs4851(instance);
    for (uint8_t index = 0; index < STG_698_LINK_COUNT; index++) {
        stategrid_698_poll(&instance->dl698_links[index], instance);
    }
}

/* The loop steps are kept out of line: with LTO each one-call step folded its
 * locals into the main-loop frame, so the worst-case .ci stack charged every
 * scattered statement buffer to every path. */
static __attribute__((noinline)) void event_tick(stategrid_context_t *instance)
{
#ifndef WIN32
    mcu_clear_watchdog();
    irq_transform_to_instance(instance);
#endif
    power_tick(instance);
    second_tick(instance);
    key_tick(instance);
}

#ifdef __arm__
static uint8_t pop_event_mask(uint8_t *mask)
{
    uint8_t m = *mask;
    for (uint8_t b = 1u; b <= 4u; b++) {
        uint8_t bit = (uint8_t)(1u << b);
        if (m & bit) {
            *mask = (uint8_t)(m & ~bit);
            return b;
        }
    }
    return 0;
}
#endif

static __attribute__((noinline)) void meter_base_tick(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

#ifdef __arm__
    uint8_t ctrl = pop_event_mask(&ctx->meter_ev_mask);
    if (ctrl != 0)
    {
        (void)app_meter_base_event(instance, ctrl);
    }
#else
    if (fifoBuf_getUsed(ctx->meter_events) > 0)
    {
        uint8_t ctrl = (uint8_t)fifoBuf_getByte(ctx->meter_events);
        int ret = app_meter_base_event(instance, ctrl);

#ifdef ND_FIRMWARE_SIM
        nd_sim_filter("app_meter_base", 0x00, ret);
#endif
    }
#endif
}

static __attribute__((noinline)) void resource_tick(stategrid_context_t *instance)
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

static __attribute__((noinline)) void lowpower_tick(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

#ifdef __arm__
    uint8_t ctrl = pop_event_mask(&ctx->lowpower_ev_mask);
    if (ctrl != 0)
    {
        (void)app_meter_lowpower_event(instance, ctrl);
    }
#else
    if (fifoBuf_getUsed(ctx->lowpower_events) > 0)
    {
        uint8_t ctrl = (uint8_t)fifoBuf_getByte(ctx->lowpower_events);
        int ret = app_meter_lowpower_event(instance, ctrl);

#ifdef ND_FIRMWARE_SIM
        nd_sim_filter("pl_lowpower_wakeup", 0x01, ret);
#endif
    }
#endif
}

/* Waits for the PLC transmitter to drain before the report is cleared. The
 * bounds are the kernel loop's: 0x4FFFF watchdog-cleared polls, then a short
 * busy delay so the last byte leaves the shift register. */
static __attribute__((noinline)) void report_poll(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = instance;
    stategrid_698_link_t *plc = &ctx->dl698_links[1];

    if (ctx->fr698_report.report_flag == 0xa55a)
    {
        uint32_t tick_report = 0x4FFFF;
        uint16_t dly = 0;
        while (tick_report)
        {
            mcu_clear_watchdog();
            if (fifoBuf_getUsed(plc->out) == 0)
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
        ctx->fr698_report.report_flag = 0;
    }
}

static __attribute__((noinline)) void sleep_tick(stategrid_context_t *instance)
{
    if (((stategrid_context_t *)instance)->ac_power_status != AC_POWER_ON
#ifndef __arm__
        && nd_power_fsm_sleep_allowed(app_core_power(&((stategrid_context_t *)instance)->core),
                                      app_core_rings_empty(&((stategrid_context_t *)instance)->core))
#endif
    )
    {
        cpu_sleep_manage(instance, NULL);
    }
}

/* The snapshot region starts at STG_ENERGY_SNAPSHOT_OFFSET. A high water mark
 * equal to the region start means the next block would land on it, so the
 * guard rejects >=, not just >. */

/* Composition-root wiring runs once before the loop. Keeping it out of line
 * keeps its locals out of the main-loop frame: with LTO the one-call function
 * was folded into the loop body and its ~340 bytes were charged to every path
 * that entered the loop. */
static int __attribute__((noinline))
stategrid_wiring_all(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = instance;

    if (stategrid_wiring_power_init(ctx) != 0
        || stategrid_wiring_storage_cache(ctx) != 0
        || stategrid_wiring_comm_buffers(ctx) != 0
        || stategrid_wiring_comm_698_block(ctx) != 0
        || stategrid_wiring_comm_645_block(ctx) != 0
        || stategrid_wiring_metering_mbase(ctx) != 0) return -1;

    for (unsigned i = 0; i < STG_698_LINK_COUNT; i++)
    {
        stategrid_698_link_t *link = &ctx->dl698_links[i];
        link->id = stategrid_698_channels[i].id;
        if (!communication_channel_init(instance, link,
                                        stategrid_698_channels[i].uart,
                                        stategrid_698_channels[i].channel))
        {
            return -1;
        }
    }
    {
        stategrid_context_t *product = (stategrid_context_t *)instance;
        stategrid_645_link_t *server = &ctx->dl645_link;
        nd645_engine_bind_t bind;

#ifdef __arm__
        server->engine = (uint8_t *)instance + STG_RAM_OFF_645;
#else
        server->engine = nd_malloc(instance, control_block_645,
                                   nd645_engine_size());
        if (server->engine == NULL)
        {
            return -1;
        }
#endif
        server->meter = instance;
        bind.scratch = (nd_mut_span_t){ product->dl698_scratch,
                                        STG_698_SCRATCH_SIZE, 0 };
#ifndef __arm__
        bind.object_port = dl645_object_port();
        bind.object_ctx = product;
        bind.follow_report = nd645_link_follow_report;
        bind.follow_ctx = instance;
#endif
        bind.meter = server->meter;
        bind.tsa = (nd_mbase_tsa(product->mbase));
        bind.channel = ND645_CHL_RS485_1;
        nd645_engine_init(server->engine, nd645_engine_size(), &bind);
    }
    if (stategrid_wiring_metering_regions(ctx) != 0
        || stategrid_wiring_comm_bus(ctx) != 0
        || stategrid_wiring_metering_apps(ctx) != 0
        || stategrid_wiring_storage_resources(ctx) != 0) return -1;
#ifdef WIN32
    init_timer(instance);
#endif
    return stategrid_wiring_storage_restore(ctx) != 0 ? -1 : 0;
}

__attribute__((noinline))
int baremetal_instance_entry_main(stategrid_context_t * instance, int argc, char** argv)
{
    stategrid_context_t *ctx = instance;

    (void)argc;
    (void)argv;
    if (stategrid_wiring_all(ctx) != 0)
    {
        return -1;
    }

    ctx->ac_power_status = AC_POWER_OFF; // 初始化为停电模式


    for (;;)
    {
#ifdef ND_FIRMWARE_SIM
        if (nd_sim_should_stop(instance))
        {
            break;
        }
#endif
#ifndef __arm__
        (void)app_poll_once(&ctx->core);
        app_core_tick(&ctx->core);
#endif
        io_poll(instance);
        event_tick(instance);
        meter_base_tick(instance);
        resource_tick(instance);
        lowpower_tick(instance);
        /* The event record pass posts its report commit; drain one id per
         * pass so the commit never nests under the record write. */
        (void)nd_event_report_commit_step(instance);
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

    ndv_timer_init(&ndv_time_link_instance);

    stategrid_board_init(&stategrid_board);
    instance = stategrid_context_create(RES_DEV_RAM, (uint32_t)&nd_memory, STG_RAM_ARENA_SIZE, STG_RAM_METADATA_SIZE, resource_block_name);
    if (instance == NULL)
    {
        return -1;
    }

    //初始化硬件
    dev_init(instance, AC_POWER_OFF);

    //初始化固件
    board_irq_bind(instance->board);
#endif // !WIN32

    baremetal_instance_entry_main(instance, argc, argv);
}
