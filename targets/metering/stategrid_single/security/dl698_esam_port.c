#include "targets/metering/stategrid_single/security/dl698_esam_port.h"

#include <stddef.h>
#include <string.h>

#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "domains/common/secure_wipe.h"
#include "domains/common/status.h"
#include "domains/common/security/esam_result.h"
#include "domains/common/security/security_mode.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Defined by the product ESAM file and not declared in the legacy header. */
uint8_t get_upreport_esam_rn_mac(void *instance, uint8_t *apdu,
                                 uint16_t apdu_len, uint8_t *dst);

/* Report ack RN buffer: 12 random bytes plus four zero bytes, as the legacy
 * __verification_RN built it. */
#define ESAM_REPORT_RN_LEN 16u
#define ESAM_REPORT_RANDOM_LEN 12u
#define ESAM_MAC_LEN 4u
#define ESAM_STATUS_OK 0x9000

/* The ESAM chip side of the 698 security layer. Wire decode and DAR mapping
 * stay in nd698_esam.c; this file only turns decoded values into the chip
 * calls the product already had. */

static int fill_verify_input(const nd_dl698_esam_ctx_t *esam,
                             const nd_dl698_esam_verify_req_t *req,
                             struct esam_698_input_t *input,
                             struct esam_698_output_t *output)
{
    stategrid_context_t *instance = esam->instance;

    if (instance->apdu_cache == NULL) {
        return -1;
    }
    memset(input, 0, sizeof(*input));
    memset(output, 0, sizeof(*output));
    input->verification_choice = req->choice;
    input->security_choice = req->security_choice;
    input->data = (uint8_t *)req->data;
    input->data_len = req->data_len;
    input->data_buf = instance->apdu_cache;
    input->data_buf_len = cache_max;
    return 0;
}

static int verify_sid(nd_dl698_esam_ctx_t *esam,
                      const nd_dl698_esam_verify_req_t *req,
                      nd_dl698_esam_verify_rsp_t *rsp)
{
    struct esam_698_input_t input;
    struct esam_698_output_t output;

    if (fill_verify_input(esam, req, &input, &output) != 0) {
        return -1;
    }
    /* The legacy SID and SID_MAC flows both run the chip SID verify command;
     * the chip checks the SID and the MAC and returns the plaintext APDU. */
    input.cmd_type = (req->choice == ND_DL698_ESAM_SID_MAC) ? 1u : 4u;
    input.sid_id = req->sid;
    input.AttachData = (uint8_t *)req->attach;
    input.AttachData_len = req->attach_len;
    if (req->choice == ND_DL698_ESAM_SID_MAC) {
        if (req->mac_len > 0xFFu) {
            return -1;
        }
        input.MAC_data = (uint8_t *)req->mac;
        input.MAC_len = (uint8_t)req->mac_len;
    }
    output.data = req->out;
    output.data_len = req->capacity;
    (void)fr_698_handle_esam(esam->instance, &input, &output);
    if (output.esam_err_no != ESAM_STATUS_OK) {
        nd_secure_wipe(req->out, req->capacity);
        rsp->result = -1;
        return 0;
    }
    rsp->result = 1;
    rsp->out_len = output.data_len;
    rsp->mac_len = 0;
    rsp->apdu_len_add = (uint16_t)(4u + req->attach_encoded_len);
    if (req->choice == ND_DL698_ESAM_SID_MAC) {
        rsp->apdu_len_add = (uint16_t)(rsp->apdu_len_add
                                       + req->mac_encoded_len);
    }
    return 0;
}

static int verify_rn_mac(nd_dl698_esam_ctx_t *esam,
                         const nd_dl698_esam_verify_req_t *req,
                         nd_dl698_esam_verify_rsp_t *rsp)
{
    struct esam_698_input_t input;
    struct esam_698_output_t output;

    if ((req->mac_out == NULL) || (req->mac_capacity < ESAM_MAC_LEN)
        || (req->mac_len > 0xFFu)) {
        return -1;
    }
    if (fill_verify_input(esam, req, &input, &output) != 0) {
        return -1;
    }
    /* The chip computes the MAC over RN plus the data and the received MAC is
     * compared here; the legacy flow never sent the received MAC to the
     * chip. */
    input.cmd_type = 3;
    input.RN_Data = (uint8_t *)req->rn;
    input.RN_Data_len = req->rn_len;
    input.MAC_data = (uint8_t *)req->mac;
    input.MAC_len = (uint8_t)req->mac_len;
    output.data = req->out;
    output.data_len = req->capacity;
    output.MAC_data = req->mac_out;
    if ((fr_698_handle_esam(esam->instance, &input, &output) != 0)
        || (output.esam_err_no != ESAM_STATUS_OK)
        || (output.MAC_len != ESAM_MAC_LEN)
        || (req->mac_len != ESAM_MAC_LEN)
        || (memcmp(output.MAC_data, req->mac, ESAM_MAC_LEN) != 0)) {
        /* The chip may already have decrypted into out; do not leave it,
         * and do not leave a valid-looking chip MAC behind either. */
        nd_secure_wipe(req->out, req->capacity);
        nd_secure_wipe(req->mac_out, req->mac_capacity);
        rsp->result = -1;
        return 0;
    }
    rsp->result = 1;
    /* The plaintext case leaves the request data in place; the ciphertext
     * case carries the decrypted APDU in out. */
    rsp->out_len = (req->security_choice == ND_SECURITY_CHOICE_PLAIN)
                       ? 0u
                       : output.data_len;
    rsp->mac_len = output.MAC_len;
    rsp->apdu_len_add = (uint16_t)(req->rn_encoded_len + req->mac_encoded_len);
    return 0;
}

/* A report ack is verified against the report random data held by the meter
 * base; the four MAC bytes are read at RN+1. A chip flagged abnormal is not
 * an ack: the check must fail closed. */
static int verify_report_ack(nd_dl698_esam_ctx_t *esam,
                             const nd_dl698_esam_verify_req_t *req,
                             nd_dl698_esam_verify_rsp_t *rsp)
{
    uint8_t rn_buf[ESAM_REPORT_RN_LEN] = {0};
    struct esam_698_input_t input;
    struct esam_698_output_t output;
    int result;

    if ((req->rn == NULL) || (req->rn_len < (ESAM_MAC_LEN + 1u))) {
        return -1;
    }
    if (fill_verify_input(esam, req, &input, &output) != 0) {
        return -1;
    }
    memcpy(rn_buf, (nd_mbase_report_random_data(nd_mb_mbase(esam->instance))),
           ESAM_REPORT_RANDOM_LEN);
    input.cmd_type = 2;
    input.RN_Data = rn_buf;
    input.RN_Data_len = ESAM_REPORT_RN_LEN;
    input.MAC_data = (uint8_t *)req->rn + 1;
    input.MAC_len = ESAM_MAC_LEN;
    result = check_upreport_esam_rn_mac(esam->instance, &input, &output);
    if (result < 0) {
        rsp->result = 0;
        nd_secure_wipe(rn_buf, sizeof(rn_buf));
        return 0;
    }
    rsp->result = 1;
    nd_secure_wipe(rn_buf, sizeof(rn_buf));
    return 0;
}

static int verify_rn(nd_dl698_esam_ctx_t *esam,
                     const nd_dl698_esam_verify_req_t *req,
                     nd_dl698_esam_verify_rsp_t *rsp)
{
    /* The legacy flow stored the RN and accepted the request without a chip
     * call; only a report ack ran the upreport check. */
    rsp->result = 1;
    rsp->apdu_len_add = req->rn_encoded_len;
    if (req->report_response != 0u) {
        return verify_report_ack(esam, req, rsp);
    }
    return 0;
}

static int store_rn(const nd_dl698_esam_verify_req_t *req,
                    nd_dl698_esam_verify_rsp_t *rsp)
{
    uint16_t stored = req->rn_len;

    if (stored > req->rn_store_capacity) {
        stored = req->rn_store_capacity;
    }
    if ((stored != 0u) && (req->rn_store == NULL)) {
        return -1;
    }
    if (stored != 0u) {
        memcpy(req->rn_store, req->rn, stored);
    }
    rsp->rn_len = stored;
    return 0;
}

static int esam_verify(void *ctx,
                       const nd_dl698_esam_verify_req_t *req,
                       nd_dl698_esam_verify_rsp_t *rsp)
{
    nd_dl698_esam_ctx_t *esam = ctx;

    if ((esam == NULL) || (esam->instance == NULL) || (req == NULL)
        || (rsp == NULL) || (req->choice > ND_DL698_ESAM_SID)
        || ((req->data == NULL) && (req->data_len != 0u))
        || ((req->out == NULL) && (req->capacity != 0u))
        || ((req->choice != ND_DL698_ESAM_RN)
            && ((req->out == NULL) || (req->capacity == 0u)))
        || ((req->rn == NULL) && (req->rn_len != 0u))
        || ((req->mac == NULL) && (req->mac_len != 0u))
        || ((req->attach == NULL) && (req->attach_len != 0u))) {
        return -1;
    }
    rsp->result = -1;
    if ((req->choice == ND_DL698_ESAM_RN)
        || (req->choice == ND_DL698_ESAM_RN_MAC)) {
        if (store_rn(req, rsp) != 0) {
            return -1;
        }
    } else {
        rsp->rn_len = 0;
    }
    switch (req->choice) {
    case ND_DL698_ESAM_SID_MAC:
    case ND_DL698_ESAM_SID:
        return verify_sid(esam, req, rsp);
    case ND_DL698_ESAM_RN:
        return verify_rn(esam, req, rsp);
    case ND_DL698_ESAM_RN_MAC:
        return verify_rn_mac(esam, req, rsp);
    default:
        return -1;
    }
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
        || (req->mac_capacity < 4u)
        || ((req->data == NULL) && (req->data_len != 0u))
        || ((req->rn == NULL) && (req->rn_len != 0u))) {
        return -1;
    }
    /* Only the RN mechanisms stage the nonce; SID and SID_MAC clear it. */
    if ((req->verification_choice == ND_SECURITY_AUTH_RN)
        || (req->verification_choice == ND_SECURITY_AUTH_RN_MAC)) {
        if ((uint32_t)req->data_len + (uint32_t)req->rn_len > cache_max) {
            return -1;
        }
    } else if (req->data_len > cache_max) {
        return -1;
    }
    /* The terminal-session SID_MAC command appends a six-byte APDU header to
     * the staged body. */
    if ((req->from_terminal != 0u)
        && (req->verification_choice == ND_SECURITY_AUTH_SID_MAC)
        && ((uint32_t)req->data_len + 6u > cache_max)) {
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
    output.MAC_len = 0;

    if ((fr_698_handle_esam(esam->instance, &input, &output) != 0)
        || (output.esam_err_no != 0x9000)
        || ((output.MAC_len != 0u) && (output.MAC_len != ESAM_MAC_LEN))
        || (output.data_len > req->capacity)) {
        /* A failed encode must not leave a partial MAC or plaintext. */
        nd_secure_wipe(req->mac_out, req->mac_capacity);
        nd_secure_wipe(req->out, req->capacity);
        rsp->result = -1;
        return -1;
    }
    rsp->result = 1;
    rsp->out_len = output.data_len;
    rsp->mac_len = output.MAC_len;
    return 0;
}

static int esam_report_sign(void *ctx,
                            const nd_dl698_esam_sign_req_t *req,
                            nd_dl698_esam_sign_rsp_t *rsp)
{
    nd_dl698_esam_ctx_t *esam = ctx;
    uint8_t mac[16] = {0};

    if ((esam == NULL) || (esam->instance == NULL) || (req == NULL)
        || (rsp == NULL) || (req->mac_out == NULL)
        || (req->mac_capacity < 4u)) {
        return -1;
    }
    /* The legacy report tail ignored the chip result and appended the four
     * zeroed bytes on failure; keep that. The chip writes 16 bytes, so it
     * gets its own buffer and only the four MAC bytes reach the caller. */
    (void)get_upreport_esam_rn_mac(esam->instance, (uint8_t *)req->data,
                                   req->data_len, mac);
    memcpy(req->mac_out, mac, 4);
    nd_secure_wipe(mac, sizeof(mac));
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
