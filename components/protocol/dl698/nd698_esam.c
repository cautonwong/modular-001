#include "components/protocol/dl698/nd698_esam.h"
#include "components/protocol/dl698/nd698_link_seams.h"

#include <stddef.h>
#include <string.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_security.h"
#include "components/protocol/dl698/nd698_wire.h"
#include "domains/common/secure_wipe.h"
#include "domains/common/security/security_mode.h"

static int take_octet(nd_span_t apdu, uint16_t *offset, nd_span_t *out,
                      uint16_t *encoded_len)
{
    uint16_t remaining;
    uint16_t form;
    uint16_t payload = 0;

    if ((apdu.ptr == NULL) || (*offset >= apdu.len)) {
        return -1;
    }
    remaining = (uint16_t)(apdu.len - *offset);
    form = axdr_decode(ND698_TYPE_OCTET_STRING, apdu.ptr + *offset, remaining,
                       &payload);
    if ((form == 0) || ((uint32_t)form + payload > remaining)) {
        return -1;
    }
    out->ptr = apdu.ptr + *offset + form;
    out->len = payload;
    *encoded_len = (uint16_t)(form + payload);
    *offset = (uint16_t)(*offset + form + payload);
    return 0;
}

static int take_sid(nd_span_t apdu, uint16_t *offset, uint32_t *sid)
{
    if ((uint32_t)*offset + 4u > apdu.len) {
        return -1;
    }
    *sid = nd698_read_u32_be(apdu.ptr + *offset);
    *offset = (uint16_t)(*offset + 4);
    return 0;
}

int nd698_esam_parse(nd_span_t apdu, uint16_t offset,
                     uint8_t raw_security_choice, uint8_t raw_verification,
                     uint8_t from_terminal, uint8_t report_response,
                     nd698_esam_fields_t *fields)
{
    memset(fields, 0, sizeof(*fields));
    fields->raw_security_choice = raw_security_choice;
    fields->raw_verification = raw_verification;
    fields->from_terminal = from_terminal;
    fields->report_response = report_response;

    if (raw_verification > ND_DL698_ESAM_SID) {
        return -1;
    }
    {
        static const uint8_t flags[4] = { 0x0Bu, 0x04u, 0x0Cu, 0x03u };
        static const uint8_t octet_off[3] = {
            (uint8_t)offsetof(nd698_esam_fields_t, attach),
            (uint8_t)offsetof(nd698_esam_fields_t, rn),
            (uint8_t)offsetof(nd698_esam_fields_t, mac)
        };
        uint8_t ops = flags[raw_verification];
        uint8_t i;
        fields->choice = raw_verification;
        if ((ops & 0x01u) != 0u) {
            if (take_sid(apdu, &offset, &fields->sid) != 0) {
                return -1;
            }
        }
        for (i = 0; i < 3u; i++) {
            if ((ops & (uint8_t)(2u << i)) != 0u) {
                uint8_t *f = (uint8_t *)fields + octet_off[i];
                if (take_octet(apdu, &offset, (nd_span_t *)(void *)f,
                               (uint16_t *)(void *)(f + sizeof(nd_span_t)))
                    != 0) {
                    return -1;
                }
            }
        }
        return 0;
    }
}

static void fill_request(nd_dl698_esam_verify_req_t *req,
                         const nd698_esam_fields_t *fields)
{
    req->choice = fields->choice;
    req->security_choice = nd698_security_choice_from_wire(
        fields->raw_security_choice);
    req->from_terminal = fields->from_terminal;
    req->report_response = fields->report_response;
    req->sid = fields->sid;
    req->attach = fields->attach.ptr;
    req->attach_len = fields->attach.len;
    req->attach_encoded_len = fields->attach_encoded_len;
    req->rn = fields->rn.ptr;
    req->rn_len = fields->rn.len;
    req->rn_encoded_len = fields->rn_encoded_len;
    req->mac = fields->mac.ptr;
    req->mac_len = fields->mac.len;
    req->mac_encoded_len = fields->mac_encoded_len;
}

/* A rejected verification leaves no RN behind: the port stores the nonce
 * before it runs the chip check, so clear both the local request copies and
 * the caller's store on every non-OK outcome. */
__attribute__((weak)) int nd698_link_esam_verify(
    void *ctx, const nd_dl698_esam_verify_req_t *req,
    nd_dl698_esam_verify_rsp_t *rsp)
{
    (void)ctx; (void)req; (void)rsp;
    return -1;
}

__attribute__((weak)) int nd698_link_esam_encode(
    void *ctx, const nd_dl698_esam_encode_req_t *req,
    nd_dl698_esam_encode_rsp_t *rsp)
{
    (void)ctx; (void)req; (void)rsp;
    return -1;
}

nd698_result_t nd698_esam_verify(const nd_dl698_esam_port_t *port, void *ctx,
                                 const nd698_esam_fields_t *fields,
                                 nd_mut_span_t data, uint8_t *mac_out,
                                 uint16_t mac_capacity, uint8_t *rn_store,
                                 uint16_t rn_capacity,
                                 uint16_t *response_len, uint16_t *rn_len,
                                 uint16_t *apdu_len_add)
{
    nd_dl698_esam_verify_req_t req;
    nd_dl698_esam_verify_rsp_t rsp;
    nd698_result_t result = { ND698_STATUS_ERROR, DAR_UNAUTHORIZED };

    *rn_len = 0;
    *apdu_len_add = 0;
    fill_request(&req, fields);
    req.data = data.ptr;
    req.data_len = data.len;
    req.out = data.ptr;
    req.capacity = data.cap;
    req.mac_out = mac_out;
    req.mac_capacity = mac_capacity;
    req.rn_store = rn_store;
    req.rn_store_capacity = rn_capacity;
    rsp = (nd_dl698_esam_verify_rsp_t){ 0 };
#ifdef __arm__
    (void)port;
    int vrc = nd698_link_esam_verify(ctx, &req, &rsp);
#else
    int vrc = ((port != NULL) && (port->verify != NULL))
                  ? port->verify(ctx, &req, &rsp)
                  : nd698_link_esam_verify(ctx, &req, &rsp);
#endif
    if (vrc != 0) {
        goto reject;
    }
    if (rsp.result < 0) {
        goto reject;
    }
    if (rsp.result == 0) {
        result.status = ND698_STATUS_SILENT;
        result.dar = 0;
        goto reject;
    }
    if ((rsp.result != 1) || (rsp.out_len > data.cap)
        || (rsp.mac_len > mac_capacity)) {
        goto reject;
    }
    *response_len = rsp.out_len;
    *rn_len = rsp.rn_len;
    *apdu_len_add = rsp.apdu_len_add;
    result.status = ND698_STATUS_OK;
    result.dar = 0;
    return result;
reject:
    nd_secure_wipe(&req, sizeof(req));
    nd_secure_wipe(&rsp, sizeof(rsp));
    if (rn_store != NULL) {
        nd_secure_wipe(rn_store, rn_capacity);
    }
    return result;
}

int nd698_esam_encode(const nd_dl698_esam_port_t *port, void *ctx,
                      nd_mut_span_t apdu,
                      const nd698_esam_fields_t *fields, nd_span_t rn,
                      uint8_t *mac_out, uint16_t mac_capacity,
                      uint16_t *data_len)
{
    nd_dl698_esam_encode_req_t req;
    nd_dl698_esam_encode_rsp_t rsp;
    uint16_t length;
    uint16_t protected_len;

    req.security_choice = nd698_security_choice_from_wire(
        fields->raw_security_choice);
    req.verification_choice = nd698_security_verification_from_wire(
        fields->raw_verification);
    req.from_terminal = fields->from_terminal;
    req.data = apdu.ptr;
    req.data_len = apdu.len;
    req.rn = rn.ptr;
    req.rn_len = rn.len;
    req.out = apdu.ptr;
    req.capacity = apdu.cap;
    req.mac_out = mac_out;
    req.mac_capacity = mac_capacity;
    rsp = (nd_dl698_esam_encode_rsp_t){ 0 };
#ifdef __arm__
    (void)port;
    int erc = nd698_link_esam_encode(ctx, &req, &rsp);
#else
    int erc = ((port != NULL) && (port->encode != NULL))
                  ? port->encode(ctx, &req, &rsp)
                  : nd698_link_esam_encode(ctx, &req, &rsp);
#endif
    if ((erc != 0) || (rsp.result != 1)
        || ((rsp.mac_len != 0u) && (rsp.mac_len != 4u))) {
        return -1;
    }
    if (rsp.mac_len == 4u) {
        if (mac_out == NULL) {
            return -1;
        }
        protected_len = (rsp.out_len > apdu.len) ? rsp.out_len : apdu.len;
        length = 7u;
        if ((uint32_t)protected_len + length > apdu.cap) {
            return -1;
        }
        apdu.ptr[protected_len] = 0x01;
        apdu.ptr[protected_len + 1] = 0x00;
        apdu.ptr[protected_len + 2] = 0x04;
        memcpy(apdu.ptr + protected_len + 3, mac_out, 4);
    } else {
        protected_len = rsp.out_len;
        length = 1u;
        if ((uint32_t)protected_len + length > apdu.cap) {
            return -1;
        }
        apdu.ptr[protected_len] = 0x00;
    }
    *data_len = protected_len;
    return (int)(protected_len + length);
}
