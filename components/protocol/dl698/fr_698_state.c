#include <stdbool.h>
#include "components/core/fifo/fifo.h"
#include "fr_698.h"
#include "fr_698_internal.h"
#include "components/core/ports/meter_base.h"
#include "components/core/types/utils.h"
#include "components/core/ports/pipeline_view.h"

int fr_ctx_clear(void *, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    ctx->apdu_len_valid = 0;
    ctx->segment_tx = 0;
    ctx->resp_choice = 0;
    ctx->err_n = 0;
    ringbuffer_clear(ctx->apdu);
    ctx->apdu_rx_offset = 0;
    return 0;
}
int fr698_inital(void * instance, void *)
{

    nd_mb_set_current_connect_channel(instance, 0, 0);
    nd_mb_set_current_connect_channel(instance, 1, 0);
    return 1;
}
