#include "targets/metering/stategrid_single/app/stategrid_context.h"

#include <string.h>

#include "components/protocol/dl698/nd698_session.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_record_port.h"

/* Typed replacements for the legacy pipeline inboxes. Producers append in the
 * first half of a loop pass; the ticks consume one entry per pass, which is
 * the depth the kernel's one-message-per-pass dispatch allowed. */

const struct tm *nd_sg_profile_time(const stategrid_context_t *ctx)
{
    return &ctx->time;
}

struct tm *nd_sg_profile_time_mut(stategrid_context_t *ctx)
{
    return &ctx->time;
}

uint8_t *nd_sg_profile_scratch(void *instance)
{
    return ((stategrid_context_t *)instance)->apdu_cache;
}

void *nd_sg_profile_demand(const stategrid_context_t *ctx)
{
    return ctx->demand;
}

void *nd_sg_profile_report_ctx(const stategrid_context_t *ctx)
{
    return ctx->dl698_report_ctx;
}

stg698_connect_t nd_sg_profile_connect(const stategrid_context_t *ctx)
{
    return ctx->cfg_connect;
}

stg698_connect_t stategrid_698_default_connect(uint8_t channel)
{
    nd698_connect_t source = nd698_session_default_config(channel);
    stg698_connect_t out;

    memset(&out, 0, sizeof(out));
    out.pro_ver = source.pro_ver;
    memcpy(out.protocal_conformance, source.protocal_conformance,
           sizeof(out.protocal_conformance));
    memcpy(out.function_conformance, source.function_conformance,
           sizeof(out.function_conformance));
    out.send_frm_size = source.send_frm_size;
    out.recv_frm_size = source.recv_frm_size;
    out.client_win_size = source.client_win_size;
    out.client_apdu_size = source.client_apdu_size;
    out.connect_time = source.connect_time;
    out.connect_mode = source.connect_mode;
    return out;
}

/* Internal record read used by display/freeze: the legacy record helper took
 * the 698 context; the product now goes through its own record port. */
int stategrid_dl698_read_record_data(void *instance, uint8_t *buf,
                                     uint32_t record_oad,
                                     uint32_t capture_oad, uint8_t last_no,
                                     uint16_t bufsize)
{
    stategrid_context_t *ctx = instance;
    nd_dl698_record_req_t req = { 0 };
    nd_dl698_record_rsp_t rsp;
    uint32_t rcsd[1] = { capture_oad };
    uint16_t capacity = bufsize;

    if ((ctx == NULL) || (ctx->dl698_record_ctx == NULL)
        || (ctx->dl698_record_port == NULL) || (buf == NULL)) {
        return 0;
    }
    if (capacity > 3u) {
        capacity = (uint16_t)(capacity - 3u);
    }
    req.oad = record_oad;
    req.selector = 9;
    req.last_no = last_no;
    req.end_mark = 0xffffffffu;
    req.rcsd = rcsd;
    req.rcsd_n = 1;
    req.out = buf;
    req.capacity = capacity;
    if (ctx->dl698_record_port->read(ctx->dl698_record_ctx, &req, &rsp) < 0) {
        return 0;
    }
    return (rsp.length <= 1u) ? 0 : rsp.length;
}

void stategrid_context_init(stategrid_context_t *ctx)
{
    stategrid_board_state_t *board = stategrid_board_root();
    fifoBuf_init(&board->app.queues.meter_events,
                 board->app.queues.meter_events_buf,
                 sizeof(board->app.queues.meter_events_buf));
    fifoBuf_init(&board->app.queues.lowpower_events,
                 board->app.queues.lowpower_events_buf,
                 sizeof(board->app.queues.lowpower_events_buf));
    fifoBuf_init(&board->app.queues.records, board->app.queues.records_buf,
                 sizeof(board->app.queues.records_buf));
    ctx->meter_events = &board->app.queues.meter_events;
    ctx->lowpower_events = &board->app.queues.lowpower_events;
    ctx->records = &board->app.queues.records;
    ctx->cfg_connect = stategrid_698_default_connect(0);
    /* The link starts unauthenticated until CONNECT negotiates a mode. */
    ctx->cfg_connect.connect_mode = 0;
    ctx->relay_ui.key_ticks = 0;
    ctx->relay_ui.led_flash = 0;
}

void stategrid_context_set_mbase(stategrid_context_t *ctx,
                                 struct mbase_control_block_t *mbase)
{
    ctx->mbase = mbase;
}

stategrid_board_state_t *stategrid_context_board(void *instance)
{
    stategrid_context_t *ctx = instance;

    return ctx != NULL ? ctx->board : NULL;
}
