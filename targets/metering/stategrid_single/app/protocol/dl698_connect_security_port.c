#include "targets/metering/stategrid_single/app/protocol/dl698_connect_security_port.h"

#include <string.h>
#include "components/core/utils/utils.h"

#include "components/protocol/dl698/fr_698_esam.h"
#include "domains/common/secure_wipe.h"

/* CONNECT mechanism work behind the session layer: parameter-password compare,
 * ESAM key consult and the ESAM session limit read. The wire decode, DAR
 * mapping and all meter-base writes stay in nd698_session.c. */

static nd_dl698_connect_status_t connect_password_check(
    void *ctx, const nd_dl698_connect_password_t *req)
{
    nd_dl698_connect_ctx_t *connect = ctx;
    uint8_t stored[8] = {0}, all_ff = 0xFFu;
    nd_dl698_connect_status_t status;

    if ((connect == NULL) || (connect->parameter == NULL) || (req == NULL)
        || (req->password.ptr == NULL) || (req->password.len != sizeof(stored))) {
        return ND_DL698_CONNECT_BAD_PASSWORD;
    }
    if (dl698_parameter_read(connect->parameter, DL698_PARAM_CONNECT_PASSWORD,
                             stored, sizeof(stored)) != 0) {
        nd_secure_wipe(stored, sizeof(stored));
        return ND_DL698_CONNECT_BAD_PASSWORD;
    }
    for (uint8_t i = 0u; i < sizeof(stored); i++) all_ff &= stored[i];
    status = (all_ff != 0xFFu && nd_consttime_eq(req->password.ptr, stored, sizeof(stored))) ? ND_DL698_CONNECT_OK : ND_DL698_CONNECT_BAD_PASSWORD;
    nd_secure_wipe(stored, sizeof(stored));
    return status;
}

static nd_dl698_connect_status_t connect_symmetry_consult(
    void *ctx, const nd_dl698_connect_symmetry_t *req)
{
    nd_dl698_connect_ctx_t *connect = ctx;
    int length;

    if ((connect == NULL) || (connect->instance == NULL) || (req == NULL)
        || (req->body == NULL) || (req->rn_out == NULL)
        || (req->rn_capacity < req->body_len)) {
        return ND_DL698_CONNECT_NO_KEY;
    }
    memcpy(req->rn_out, req->body, req->body_len);
    length = esam_consult_key(connect->instance, req->from_terminal,
                              req->rn_out);
    return (length > 0) ? ND_DL698_CONNECT_OK : ND_DL698_CONNECT_NO_KEY;
}

static nd_dl698_connect_status_t connect_esam_session_info(
    void *ctx, const nd_dl698_connect_info_t *req, uint32_t *timeout_seconds)
{
    nd_dl698_connect_ctx_t *connect = ctx;
    int length;
    uint32_t value;

    if ((connect == NULL) || (connect->instance == NULL) || (req == NULL)
        || (req->info == NULL) || (timeout_seconds == NULL)) {
        return ND_DL698_CONNECT_ESAM_INFO_ERROR;
    }
    length = read_esam_info(connect->instance, req->info, req->info_capacity,
                            (uint8_t)(req->client_index ? 20 : 5));
    if (length < 0) {
        return ND_DL698_CONNECT_ESAM_INFO_ERROR;
    }
    value = buf_to_uint32_msb(req->info);
    *timeout_seconds = 60u * value;
    return ND_DL698_CONNECT_OK;
}

static const nd_dl698_connect_security_port_t connect_port = {
    .password_check = connect_password_check,
    .symmetry_consult = connect_symmetry_consult,
    .esam_session_info = connect_esam_session_info,
};

const nd_dl698_connect_security_port_t *dl698_connect_security_port(void)
{
    return &connect_port;
}
