#include "targets/metering/stategrid_single/app/protocol/dl645_object_port.h"

#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/protocol645/645id_table.h"
#include "targets/metering/stategrid_single/protocol645/ctl_other.h"
#include "targets/metering/stategrid_single/protocol645/dl645_read.h"

/* Every method dispatches on the semantic action the adapter put in the
 * request. A known method with an action it does not own is rejected with the
 * 645 ID-error byte; nothing falls through to a default command. */

static int8_t read_di(void *ctx, struct context_645_t *link,
                      const nd_dl645_request_t *req)
{
    switch (req->action) {
    case ND_DL645_READ_DI:
        return dl645_read_di(ctx, req->rx, req->tx, req->tx_len, link);
    case ND_DL645_READ_CALIBRATION:
        return ft_adj_get_meter(ctx, req->rx, req->tx, req->tx_len);
    default:
        return RS_ERR_ID;
    }
}

static int8_t write_di(void *ctx, struct context_645_t *link,
                       const nd_dl645_request_t *req)
{
    switch (req->action) {
    case ND_DL645_WRITE_DI: {
        uint32_t di;
        int8_t result = Comm_Write(ctx, req->rx, req->tx, req->tx_len, link);

        /* A successful DI write stores the 645 record; the result never
         * reaches the response. */
        if (result == 0) {
            di = (uint32_t)req->rx[0] | ((uint32_t)req->rx[1] << 8)
                 | ((uint32_t)req->rx[2] << 16)
                 | ((uint32_t)req->rx[3] << 24);
            int record = nd_record_storage_trigger_645_record(
                stategrid_record_storage_port(ctx), di, 0);
            /* 1 is the factor-mode/special-DI skip, not a failure; a negative
             * result is the storage port rejecting the record. */
            if (record < 0) {
                return RS_ERR_WR;
            }
        }
        return result;
    }
    case ND_DL645_WRITE_CALIBRATION:
        return ft_adj_set_meter(ctx, req->rx, req->tx, req->tx_len);
    default:
        return RS_ERR_ID;
    }
}

static int8_t control(void *ctx, struct context_645_t *link,
                      const nd_dl645_request_t *req)
{
    switch (req->action) {
    case ND_DL645_CONTROL_REMOTE:
        return CommRemoteCtl_Process(ctx, req->rx, req->tx, req->tx_len, link,
                                     0);
    case ND_DL645_CONTROL_MULTIPORT:
        return MulPort_set(ctx, req->channel, req->rx);
    default:
        return RS_ERR_ID;
    }
}

static int8_t freeze(void *ctx, struct context_645_t *link,
                     const nd_dl645_request_t *req)
{
    (void)link;
    switch (req->action) {
    case ND_DL645_FREEZE_RECORD:
        return ctl_freeze(ctx, req->channel, req->rx);
    default:
        return RS_ERR_ID;
    }
}

static int8_t clear(void *ctx, struct context_645_t *link,
                    const nd_dl645_request_t *req)
{
    switch (req->action) {
    case ND_DL645_CLEAR_METER:
        return dl645_meter_clear(ctx, req->rx, req->tx, req->tx_len, link);
    case ND_DL645_CLEAR_EVENTS:
        return dl645_event_clear(ctx, req->rx, req->tx, req->tx_len, link);
    default:
        return RS_ERR_ID;
    }
}

static int8_t upgrade(void *ctx, struct context_645_t *link,
                      const nd_dl645_request_t *req)
{
    switch (req->action) {
    case ND_DL645_UPGRADE_IMAGE_READ:
        return dlt645_image_read(ctx, req->rx, req->tx, req->tx_len, link);
    case ND_DL645_UPGRADE_IMAGE_WRITE:
        return dlt645_image_transfer(ctx, req->rx, req->tx, req->tx_len, link);
    case ND_DL645_UPGRADE_FILE:
        return (int8_t)upgrade_file_handle(ctx, req->rx, req->rx_len, req->tx,
                                           req->tx_len);
    default:
        return RS_ERR_ID;
    }
}

static int8_t security(void *ctx, struct context_645_t *link,
                       const nd_dl645_request_t *req)
{
    switch (req->action) {
    case ND_DL645_SECURITY_AUTHENTICATE:
        return safe_Authen03_645(ctx, req->rx, req->tx, req->tx_len, link);
    default:
        return RS_ERR_ID;
    }
}

static int8_t other(void *ctx, struct context_645_t *link,
                    const nd_dl645_request_t *req)
{
    switch (req->action) {
    case ND_DL645_OTHER_TIME_ADJUST:
        return Broadcast_timeadj(ctx, req->channel, req->rx);
    case ND_DL645_OTHER_WRITE_ADDRESS:
        return meteraddr_write(ctx, req->rx);
    case ND_DL645_OTHER_SET_BAUD:
        return chg_baut(ctx, req->rx, link);
    case ND_DL645_OTHER_VENDOR:
        return Comm_Other(ctx, req->rx, req->tx, req->tx_len);
    default:
        return RS_ERR_ID;
    }
}

static const nd_dl645_object_port_t dl645_object_table = {
    .read_di = read_di,
    .write_di = write_di,
    .control = control,
    .freeze = freeze,
    .clear = clear,
    .upgrade = upgrade,
    .security = security,
    .other = other,
};

const nd_dl645_object_port_t *dl645_object_port(void)
{
    return &dl645_object_table;
}
