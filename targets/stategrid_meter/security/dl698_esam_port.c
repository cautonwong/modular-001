#include "targets/stategrid_meter/security/dl698_esam_port.h"

#include <string.h>

#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "targets/stategrid_meter/app/stategrid_context.h"

/* Defined by the product ESAM file and not declared in the legacy header. */
uint8_t get_upreport_esam_rn_mac(void *instance, uint8_t *apdu,
                                 uint8_t apdu_len, uint8_t *dst);

/* The ESAM chip side of the 698 security layer. Wire decode and DAR mapping
 * stay in nd698_esam.c; this file only turns decoded values into the legacy
 * chip calls the product already had. */

static int esam_verify(void *ctx,
                       const nd_dl698_esam_verify_req_t *req,
                       nd_dl698_esam_verify_rsp_t *rsp)
{
    (void)ctx;
    (void)req;
    (void)rsp;
    /* The port carries the decoded mechanism fields but not the protected
     * data length the chip command needs (old security_data_len). Returning
     * the failure the legacy flow produced on a chip error keeps the DAR
     * path; the length must come from the protocol before allow paths work.
     * Needed change: add data_len to nd_dl698_esam_verify_req_t and fill it
     * from wire.data.len in nd698_engine.c. */
    return -1;
}

static int esam_encode(void *ctx,
                       const nd_dl698_esam_encode_req_t *req,
                       nd_dl698_esam_encode_rsp_t *rsp)
{
    nd_dl698_esam_ctx_t *esam = ctx;
    struct esam_698_input_t input = {0};
    struct esam_698_output_t output = {0};
    uint16_t capacity;

    if ((esam == NULL) || (esam->instance == NULL) || (req == NULL)
        || (rsp == NULL) || (req->out == NULL) || (req->mac_out == NULL)
        || (req->mac_capacity < 4u)) {
        return -1;
    }

    capacity = req->capacity;
    if (capacity > 1988u) {
        capacity = 1988u; /* legacy Max698_apdu - 7 - 5 */
    }

    input.cmd_type = 0;
    input.security_choice = req->security_choice;
    input.verification_choice = req->verification_choice;
    input.data = (uint8_t *)req->data;
    input.data_len = req->data_len;
    input.data_buf = ((stategrid_context_t *)esam->instance)->apdu_cache;
    input.data_buf_len = cache_max;
    input.RN_Data = (uint8_t *)req->rn;
    input.RN_Data_len = req->rn_len;
    input.from_type = req->from_terminal;

    output.data = req->out;
    output.data_len = capacity;
    output.MAC_data = req->mac_out;
    output.MAC_len = 16;

    fr_698_handle_esam(esam->instance, &input, &output);
    if ((output.esam_err_no == 0x9000)
        && ((output.MAC_len == 4u) || (output.MAC_len == 0u))) {
        rsp->result = 1;
        rsp->out_len = output.data_len;
        rsp->mac_len = output.MAC_len;
        return 0;
    }
    rsp->result = -1;
    return -1;
}

static int esam_report_sign(void *ctx,
                            const nd_dl698_esam_sign_req_t *req,
                            nd_dl698_esam_sign_rsp_t *rsp)
{
    nd_dl698_esam_ctx_t *esam = ctx;

    if ((esam == NULL) || (esam->instance == NULL) || (req == NULL)
        || (rsp == NULL) || (req->mac_out == NULL)
        || (req->mac_capacity < 4u)) {
        return -1;
    }
    /* The legacy report tail ignored the chip result and appended the four
     * zeroed bytes on failure; keep that. */
    (void)get_upreport_esam_rn_mac(esam->instance, (uint8_t *)req->data,
                                   (uint8_t)req->data_len, req->mac_out);
    rsp->result = 1;
    rsp->mac_len = 4;
    return 0;
}

static const nd_dl698_esam_port_t esam_port = {
    .verify = esam_verify,
    .encode = esam_encode,
    .report_sign = esam_report_sign,
};

const nd_dl698_esam_port_t *dl698_esam_port(void)
{
    return &esam_port;
}
