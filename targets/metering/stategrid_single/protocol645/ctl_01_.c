#include "targets/metering/stategrid_single/protocol645/upgrade_645_97.h"

#include <stddef.h>

#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/protocol/dl698/nd698_types.h"

int8_t dlt645_image_read(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                         uint8_t *tx_len, struct context_645_t *ctx)
{
    uint8_t *p_err = p_tx;
    uint8_t tx_apdu_len = 0;

    if (ctx->SA == SA_TYPE_BROADECAST645) return -1;
    uint16_t id = buf_to_uint16_lsb(p_rx);
    memcpy(p_tx, p_rx, 2);
    p_tx += 2;
    *tx_len = 2;
    const struct image_read_id_t *process = find_image_read_id_processor(id);
    if (process != NULL) {
        if (process->pro_down_ops != NULL
            && !process->pro_down_ops(instance, p_rx, p_tx, tx_len, ctx))
            return response_x_byte_err_645(p_err, RS_ERR_OTHERS, 1, tx_len);
        if (process->pro_up_ops != NULL
            && !process->pro_up_ops(instance, p_rx, p_tx, tx_len, ctx))
            return response_x_byte_err_645(p_err, RS_ERR_OTHERS, 1, tx_len);
        *tx_len = (uint8_t)(*tx_len + tx_apdu_len);
        return RS_SUCCESS;
    }
    return response_x_byte_err_645(p_err, RS_ERR_OTHERS, 1, tx_len);
}
