#include "components/profiles/idis_pack3/cosem/nd_idis_dlms.h"

#include <string.h>

#include "components/protocol/dlms/include/nd_dlms_apdu.h"
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"

static int lls_secret_matches(const nd_dlms_security_ctx_t *security,
                              const uint8_t *value, uint8_t length)
{
    size_t configured = 0u;

    while (configured < sizeof(security->hls_secret)
           && security->hls_secret[configured] != 0u) {
        configured++;
    }
    if (configured == 0u || (size_t)length != configured
        || value == NULL) {
        return 0;
    }
    uint8_t diff = 0u;
    for (size_t index = 0; index < configured; index++) {
        diff |= (uint8_t)(value[index] ^ security->hls_secret[index]);
    }
    return diff == 0u;
}

void nd_idis_dlms_init(nd_idis_dlms_t *dlms, void *cosem_port)
{
    if (dlms == NULL) {
        return;
    }
    memset(dlms, 0, sizeof(*dlms));
    dlms->server.port = cosem_port;
    (void)nd_dlms_assoc_init(&dlms->assoc, &dlms->security);
    dlms->associated = 0;
}

int nd_idis_dlms_aarq(nd_idis_dlms_t *dlms, const uint8_t *pdu, size_t length,
                      uint8_t client_sap)
{
    nd_dlms_aarq_t aarq;

    if (dlms == NULL || pdu == NULL
        || nd_dlms_apdu_decode_aarq(pdu, length, &aarq) != 0) {
        return ND_ERR_ACCESS_DENIED;
    }
    aarq.client_sap = client_sap;
    aarq.security_policy = dlms->security.policy;
    aarq.security_suite = dlms->security.suite;
    /* Low-level security is a password check, not a challenge: the wrong
     * secret must never reach an associated state. */
    if (aarq.auth == ND_DLMS_AUTH_LLS
        && !lls_secret_matches(&dlms->security, aarq.auth_value,
                               aarq.auth_value_len)) {
        return ND_ERR_ACCESS_DENIED;
    }
    if (nd_dlms_assoc_begin(&dlms->assoc, &aarq) != 0) {
        return ND_ERR_ACCESS_DENIED;
    }
    dlms->associated =
        (dlms->assoc.state == ND_DLMS_ASSOC_ASSOCIATED) ? 1u : 0u;
    return ND_OK;
}

int nd_idis_dlms_hls_verify(nd_idis_dlms_t *dlms, int verified)
{
    int rc;

    if (dlms == NULL) {
        return ND_ERR_ACCESS_DENIED;
    }
    rc = nd_dlms_assoc_hls_verify(&dlms->assoc, verified);
    dlms->associated =
        (dlms->assoc.state == ND_DLMS_ASSOC_ASSOCIATED) ? 1u : 0u;
    return rc == 0 ? ND_OK : ND_ERR_ACCESS_DENIED;
}

int nd_idis_dlms_release(nd_idis_dlms_t *dlms)
{
    if (dlms == NULL) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    dlms->associated = 0;
    return nd_dlms_assoc_release(&dlms->assoc) == 0
               ? ND_OK
               : ND_ERR_OPERATION_NOT_POSSIBLE;
}

static int gated(nd_idis_dlms_t *dlms, uint32_t frame_counter,
                 uint8_t client_sap)
{
    if (dlms == NULL || dlms->associated == 0
        || !nd_dlms_assoc_can_access(&dlms->assoc, client_sap)) {
        return ND_ERR_ACCESS_DENIED;
    }
    if (dlms->security.policy != 0
        && nd_dlms_security_accept_fc(&dlms->security, frame_counter, 0) != 0) {
        return ND_ERR_ACCESS_DENIED;
    }
    return ND_OK;
}

int nd_idis_dlms_get(nd_idis_dlms_t *dlms, uint32_t frame_counter,
                     uint8_t client_sap, uint16_t class_id,
                     const nd_obis_t *ln, uint8_t attribute_id,
                     const nd_axdr_reader_t *selector, nd_axdr_writer_t *out)
{
    int result = gated(dlms, frame_counter, client_sap);

    return result != ND_OK
               ? result
               : nd_dlms_server_get(&dlms->server, client_sap, class_id, ln,
                                    attribute_id, selector, out);
}

int nd_idis_dlms_set(nd_idis_dlms_t *dlms, uint32_t frame_counter,
                     uint8_t client_sap, uint16_t class_id,
                     const nd_obis_t *ln, uint8_t attribute_id,
                     nd_axdr_reader_t *in)
{
    int result = gated(dlms, frame_counter, client_sap);

    return result != ND_OK
               ? result
               : nd_dlms_server_set(&dlms->server, client_sap, class_id, ln,
                                    attribute_id, in);
}

int nd_idis_dlms_action(nd_idis_dlms_t *dlms, uint32_t frame_counter,
                        uint8_t client_sap, uint16_t class_id,
                        const nd_obis_t *ln, uint8_t method_id,
                        nd_axdr_reader_t *in, nd_axdr_writer_t *out)
{
    int result = gated(dlms, frame_counter, client_sap);

    return result != ND_OK
               ? result
               : nd_dlms_server_action(&dlms->server, client_sap, class_id, ln,
                                       method_id, in, out);
}

int nd_idis_dlms_bind_crypto(nd_idis_dlms_t *dlms,
                             const nd_crypto_port_t *crypto)
{
    if (dlms == NULL) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    dlms->crypto = crypto;
    return ND_OK;
}

int nd_idis_dlms_protect(nd_idis_dlms_t *dlms,
                         const uint8_t *plain, size_t plain_len,
                         uint8_t *out, size_t capacity, size_t *out_len)
{
    if (dlms == NULL
        || nd_dlms_security_seal(dlms->crypto, &dlms->security,
                                 plain, plain_len, out, capacity,
                                 out_len) != 0) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    return ND_OK;
}

int nd_idis_dlms_unprotect(nd_idis_dlms_t *dlms,
                           const uint8_t *frame, size_t frame_len,
                           uint8_t *plain, size_t capacity, size_t *plain_len)
{
    uint32_t frame_counter = 0u;

    if (dlms == NULL
        || nd_dlms_security_open(dlms->crypto, &dlms->security, frame,
                                 frame_len, plain, capacity, plain_len,
                                 &frame_counter) != 0) {
        return ND_ERR_ACCESS_DENIED;
    }
    return ND_OK;
}

int nd_idis_dlms_self_check(nd_idis_dlms_t *dlms, uint8_t client_sap)
{
    static const nd_dlms_aarq_t aarq = {
        .client_sap = 16,
        .auth = ND_DLMS_AUTH_HLS_GMAC,
        .security_policy = 1,
        .security_suite = 0,
        .max_rx_pdu = 512,
        .max_tx_pdu = 512,
        .auth_value = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88},
        .auth_value_len = 8,
    };
    nd_dlms_aarq_t decoded;
    nd_dlms_aare_t aare = {
        .result = 0,
        .diagnostic = 0,
        .auth = ND_DLMS_AUTH_HLS_GMAC,
        .auth_value = {0x55, 0x66, 0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC},
        .auth_value_len = 8,
    };
    nd_dlms_aare_t aare_decoded;
    uint8_t pdu[128];
    size_t length = 0;
    uint8_t response[32];
    nd_axdr_writer_t writer;

    if (dlms == NULL) {
        return -1;
    }
    (void)nd_dlms_assoc_init(&dlms->assoc, &dlms->security);
    dlms->security.policy = aarq.security_policy;
    dlms->security.suite = aarq.security_suite;
    if (nd_dlms_apdu_encode_aarq(&aarq, pdu, sizeof(pdu), &length) != 0
        || nd_dlms_apdu_decode_aarq(pdu, length, &decoded) != 0
        || decoded.auth != aarq.auth
        || decoded.max_rx_pdu != aarq.max_rx_pdu
        || decoded.auth_value_len != aarq.auth_value_len) {
        return -1;
    }
    if (nd_dlms_apdu_encode_aare(&aare, pdu, sizeof(pdu), &length) != 0
        || nd_dlms_apdu_decode_aare(pdu, length, &aare_decoded) != 0
        || aare_decoded.result != aare.result
        || aare_decoded.auth != aare.auth) {
        return -1;
    }
    if (nd_idis_dlms_aarq(dlms, pdu, 0, client_sap) == ND_OK) {
        return -1;
    }
    if (nd_dlms_apdu_encode_aarq(&aarq, pdu, sizeof(pdu), &length) != 0
        || nd_idis_dlms_aarq(dlms, pdu, length, client_sap) != ND_OK
        || nd_idis_dlms_hls_verify(dlms, 1) != ND_OK) {
        return -1;
    }
    nd_axdr_writer_init(&writer, response, sizeof(response));
    if (nd_idis_dlms_get(dlms, 1u, client_sap, 8, &ND_OBIS_CLOCK, 1, NULL,
                         &writer) != ND_OK
        || writer.len != 8
        || response[0] != ND_AXDR_OCTET_STRING
        || response[1] != 6
        || memcmp(&response[2], &ND_OBIS_CLOCK, 6) != 0) {
        return -1;
    }
    if (nd_idis_dlms_get(dlms, 1u, client_sap, 8, &ND_OBIS_CLOCK, 1, NULL,
                         &writer) != ND_ERR_ACCESS_DENIED) {
        return -1;
    }
    return nd_idis_dlms_release(dlms) == ND_OK ? 0 : -1;
}
