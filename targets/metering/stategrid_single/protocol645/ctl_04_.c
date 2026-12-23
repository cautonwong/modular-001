#include "targets/metering/stategrid_single/protocol645/upgrade_645_97.h"

#include <stddef.h>

#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/protocol/dl698/nd698_types.h"

static uint8_t process_attr(uint8_t *buff, struct pro_imange_transfer_id_t *process)
{
    if (process->attr & 0x01) {
        static const uint8_t password[4] = { 0x03, 0xFF, 0xFF, 0xFF };
        if (mem_compare(buff, (void *)password, 4) != 0) return RS_ERR_PASS;
    }
    return RS_SUCCESS;
}

int8_t dlt645_image_transfer(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                             uint8_t *tx_len, struct context_645_t *ctx)
{
    uint8_t *p_err = p_tx;
    uint8_t tx_apdu_len = 0;

    if (ctx->SA == SA_TYPE_GENERAL645)
        return response_x_byte_err_645(p_err, RS_ERR_OTHERS, 1, tx_len);
    if (ctx->SA == SA_TYPE_BROADECAST645) return -1;
    uint16_t id = buf_to_uint16_lsb(p_rx);
    memcpy(p_tx, p_rx, 2);
    p_tx += 2;
    *tx_len = 2;
    struct pro_imange_transfer_id_t *process =
        (struct pro_imange_transfer_id_t *)find_image_transfer_process(id);
    if (process == NULL)
        return response_x_byte_err_645(p_err, RS_ERR_OTHERS, 1, tx_len);
    if (process->length != 0xff && ctx->apdu_rx_len != process->length)
        return response_x_byte_err_645(p_err, RS_ERR_OTHERS, 1, tx_len);
    uint8_t result = process_attr(p_rx + 2, process);
    if (result != RS_SUCCESS)
        return response_x_byte_err_645(p_err, result, 1, tx_len);
    if (!process->pro_id(instance, p_rx + 2, p_tx, &tx_apdu_len, ctx))
        return response_x_byte_err_645(p_err, RS_ERR_OTHERS, 1, tx_len);
    *tx_len = (uint8_t)(*tx_len + tx_apdu_len);
    return RS_SUCCESS;
}
