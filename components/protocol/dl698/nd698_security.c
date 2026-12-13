#include "components/protocol/dl698/nd698_security.h"

#include <stddef.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "domains/common/security/security_mode.h"
#include "domains/common/security/security_request.h"

uint8_t nd698_security_choice_from_wire(uint8_t wire_choice)
{
    switch (wire_choice) {
    case 0u:
        return ND_SECURITY_CHOICE_PLAIN;
    case 1u:
        return ND_SECURITY_CHOICE_CIPHER;
    default:
        return ND_SECURITY_CHOICE_NONE;
    }
}

uint8_t nd698_security_verification_from_wire(uint8_t wire_choice)
{
    switch (wire_choice) {
    case 0u:
        return ND_SECURITY_AUTH_SID_MAC;
    case 1u:
        return ND_SECURITY_AUTH_RN;
    case 2u:
        return ND_SECURITY_AUTH_RN_MAC;
    default:
        return ND_SECURITY_AUTH_SID;
    }
}

static uint8_t security_sa_from_wire(uint8_t wire_sa)
{
    switch (wire_sa) {
    case 1u:
        return ND_SECURITY_SA_WILDCARD;
    case 2u:
        return ND_SECURITY_SA_GROUP;
    case 3u:
        return ND_SECURITY_SA_BROADCAST;
    default:
        return ND_SECURITY_SA_UNICAST;
    }
}

static int parse_form_len(const uint8_t *p, uint16_t remaining,
                          uint16_t *form, uint16_t *payload)
{
    uint16_t need;

    *payload = 0;
    if (remaining < 1u) {
        *form = 0;
        return -1;
    }
    need = (p[0] == 0x81) ? 2u : ((p[0] == 0x82) ? 3u : 1u);
    if (remaining < need) {
        *form = 0;
        return -1;
    }
    *form = axdr_decode(ND698_TYPE_OCTET_STRING, p, remaining, payload);
    return (*form == 0) ? -1 : 0;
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
    if (parse_form_len(apdu.ptr + offset, remaining, &form, &payload) != 0) {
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
    nd698_result_t mapped = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };

    switch (result) {
    case ND_DL698_SEC_ALLOW:
        mapped.status = ND698_STATUS_OK;
        mapped.dar = 0;
        break;
    case ND_DL698_SEC_SILENT:
        mapped.status = ND698_STATUS_SILENT;
        mapped.dar = 0;
        break;
    case ND_DL698_SEC_DENY_RW:
        mapped.dar = DAR_RW_REJECT;
        break;
    case ND_DL698_SEC_DENY_AUTH:
        mapped.dar = DAR_SECURITY_AUTH_NOT_MATCH;
        break;
    case ND_DL698_SEC_DENY_AUTH_FAILED:
        mapped.dar = DAR_SECURITY_AUTH_FAILED;
        break;
    case ND_DL698_SEC_DENY_OTHER:
        mapped.dar = DAR_UNAUTHORIZED;
        break;
    default:
        break;
    }
    return mapped;
}

nd698_result_t nd698_security_request_check(
    const nd_dl698_security_port_t *port, void *ctx,
    const nd698_security_wire_t *wire, uint8_t service, uint8_t sa_type,
    uint8_t client_index, uint8_t channel_is_ir)
{
    nd_dl698_security_req_t req;

    if ((port == NULL) || (port->request_check == NULL)) {
        return map_deny(ND_DL698_SEC_DENY_OTHER);
    }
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
    req.oad = ((uint32_t)wire->data.ptr[3] << 24)
              | ((uint32_t)wire->data.ptr[4] << 16)
              | ((uint32_t)wire->data.ptr[5] << 8)
              | (uint32_t)wire->data.ptr[6];
    return map_deny(port->request_check(ctx, &req));
}

nd698_result_t nd698_security_mode_check(
    const nd_dl698_security_port_t *port, void *ctx,
    const nd698_security_wire_t *wire, uint8_t cmd, uint32_t oad,
    uint8_t client_index, uint8_t channel_is_ir, uint8_t *scratch)
{
    nd_dl698_security_access_t access;

    if ((port == NULL) || (port->mode_check == NULL)) {
        return map_deny(ND_DL698_SEC_DENY_AUTH);
    }
    access.oad = oad;
    access.cmd = cmd;
    access.security_choice = wire->raw_choice; /* raw wire byte, 0xff absent */
    access.verification_choice = wire->raw_verification;
    access.client_index = client_index;
    access.channel_is_ir = channel_is_ir;
    access.scratch = scratch;
    return map_deny(port->mode_check(ctx, &access));
}
