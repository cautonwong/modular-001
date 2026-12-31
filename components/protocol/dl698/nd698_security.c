#include "components/protocol/dl698/nd698_security.h"
#include "components/protocol/dl698/nd698_link_seams.h"

#include <stddef.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_wire.h"
#include "domains/common/security/security_mode.h"
#include "domains/common/security/security_request.h"

uint8_t nd698_security_choice_from_wire(uint8_t wire_choice)
{
    return (wire_choice <= 1u) ? wire_choice
                               : (uint8_t)ND_SECURITY_CHOICE_NONE;
}

uint8_t nd698_security_verification_from_wire(uint8_t wire_choice)
{
    return (wire_choice <= 2u) ? wire_choice
                               : (uint8_t)ND_SECURITY_AUTH_SID;
}

static uint8_t security_sa_from_wire(uint8_t wire_sa)
{
    return (uint8_t)(((uint32_t)wire_sa - 1u <= 2u)
                         ? wire_sa : ND_SECURITY_SA_UNICAST);
}

int nd698_security_parse(nd_span_t apdu, uint16_t offset,
                         nd698_security_wire_t *wire)
{
    uint16_t start = offset;
    uint16_t form = 0;
    uint16_t payload = 0;
    uint16_t remaining;

    if ((apdu.ptr == NULL) || (offset >= apdu.len)) {
        return -1;
    }
    wire->raw_choice = apdu.ptr[offset++];
    if (wire->raw_choice > ND_SECURITY_CHOICE_CIPHER) {
        return -1;
    }
    remaining = (uint16_t)(apdu.len - offset);
    form = axdr_decode(ND698_TYPE_OCTET_STRING, apdu.ptr + offset, remaining,
                       &payload);
    if (form == 0u) {
        return -1;
    }
    if ((uint32_t)form + payload > remaining) {
        return -1;
    }
    wire->data.ptr = apdu.ptr + offset + form;
    wire->data.len = payload;
    offset = (uint16_t)(offset + form + payload);
    if (offset >= apdu.len) {
        return -1;
    }
    wire->raw_verification = apdu.ptr[offset++];
    if (wire->raw_verification > ND_SECURITY_AUTH_SID) {
        return -1;
    }
    wire->encoded_len = (uint16_t)(offset - start);
    return 0;
}

static nd698_result_t map_deny(int result)
{
    static const uint8_t deny_dar[4] = {
        DAR_RW_REJECT, DAR_SECURITY_AUTH_NOT_MATCH,
        DAR_SECURITY_AUTH_FAILED, DAR_UNAUTHORIZED
    };
    nd698_result_t mapped = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
    uint32_t m;

    if (result == ND_DL698_SEC_ALLOW) {
        mapped.status = ND698_STATUS_OK;
        mapped.dar = 0;
        return mapped;
    }
    if (result == ND_DL698_SEC_SILENT) {
        mapped.status = ND698_STATUS_SILENT;
        mapped.dar = 0;
        return mapped;
    }
    m = 0u - (uint32_t)result;
    if (m >= 1u && m <= 4u) {
        mapped.dar = deny_dar[m - 1u];
    }
    return mapped;
}

__attribute__((weak)) int nd698_link_security_request_check(
    void *ctx, const nd_dl698_security_req_t *req)
{
    (void)ctx; (void)req;
    return ND_DL698_SEC_DENY_OTHER;
}



nd698_result_t nd698_security_request_check(
    const nd_dl698_security_port_t *port, void *ctx,
    const nd698_security_wire_t *wire, uint8_t service, uint8_t sa_type,
    uint8_t client_index, uint8_t channel_is_ir)
{
    nd_dl698_security_req_t req;

    if (wire->data.len < 7u) {
        nd698_result_t bad = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
        return bad;
    }
    req.security_choice = nd698_security_choice_from_wire(wire->raw_choice);
    req.verification_choice = nd698_security_verification_from_wire(
        wire->raw_verification);
    req.client_index = client_index;
    req.sa_type = security_sa_from_wire(sa_type);
    req.channel_is_ir = channel_is_ir;
    req.report_response =
        (uint8_t)((service == ND698_SVC_SECURITY_RESPONSE)
                  && (wire->data.ptr[0] == ND698_SVC_REPORT_RESPONSE));
    req.get_request =
        (uint8_t)(wire->data.ptr[0] == ND698_SVC_GET_REQUEST);
    req.oad = nd698_read_u32_be(wire->data.ptr + 3);
#ifdef __arm__
    (void)port;
    int rc = nd698_link_security_request_check(ctx, &req);
#else
    int rc = ((port != NULL) && (port->request_check != NULL))
                 ? port->request_check(ctx, &req)
                 : nd698_link_security_request_check(ctx, &req);
#endif
    return map_deny(rc);
}

nd698_result_t nd698_security_mode_check(
    const nd_dl698_security_port_t *port, void *ctx,
    const nd698_security_wire_t *wire, uint8_t cmd, uint32_t oad,
    uint8_t client_index, uint8_t channel_is_ir, uint8_t *scratch)
{
    nd_dl698_security_access_t access;

    access.oad = oad;
    access.cmd = cmd;
    access.security_choice = wire->raw_choice; /* raw wire byte, 0xff absent */
    access.verification_choice = wire->raw_verification;
    access.client_index = client_index;
    access.channel_is_ir = channel_is_ir;
    access.scratch = scratch;
#ifdef __arm__
    (void)port;
    int rc = nd698_link_security_mode_check(ctx, &access);
#else
    int rc = ((port != NULL) && (port->mode_check != NULL))
                 ? port->mode_check(ctx, &access)
                 : nd698_link_security_mode_check(ctx, &access);
#endif
    return map_deny(rc);
}
