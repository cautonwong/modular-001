#include "targets/metering/stategrid_single/app/protocol/dl698_security_port.h"

#include <stdbool.h>
#include <stddef.h>

#include "components/core/ports/meter_base_queries.h"
#include "components/core/utils/utils.h"
#include "domains/common/status.h"
#include "domains/common/security/security_mode.h"
#include "domains/common/security/security_request.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/app/protocol/security_mode_map.h"

/* Channel order used by the meter-base session state. */
enum {
    SECURITY_CH_IR = 0,
    SECURITY_CH_RS485_1 = 1,
    SECURITY_CH_PLC = 2,
    SECURITY_CH_RS485_2 = 3
};

static uint8_t current_connect_status(void *instance, uint8_t client_index)
{
    uint8_t i;
    uint8_t comm_chn[4] = { SECURITY_CH_IR, SECURITY_CH_RS485_1,
                             SECURITY_CH_PLC, SECURITY_CH_RS485_2 };
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if (m == NULL) {
        return 0;
    }

    for (i = 0; i < 4; i++) {
        if (nd_mbase_current_connect_channel(m)[client_index] == comm_chn[i]) {
            break;
        }
    }
    if (i >= 4) {
        return 0;
    }
    return nd_mbase_connect_status(m)[i][client_index];
}

static int plain_read_check(nd_dl698_security_ctx_t *ctx, uint8_t client_index,
                            uint32_t oad)
{
    struct mbase_control_block_t *m = nd_mb_mbase(ctx->instance);
    if (m == NULL || (0 == nd_mbase_AuthOn(m))
        || (true == current_connect_status(ctx->instance, client_index))) {
        return 1;
    }

    if ((1 == client_index) && nd_mbase_term_auth_timeout(m)) {
        return 1;
    }

    return nd_security_plain_read_allowed(oad) ? 1 : -1;
}

static int explicit_security_mode(nd_dl698_security_ctx_t *ctx, uint16_t oi,
                                  uint16_t *mode, uint8_t *tmp_buf)
{
    uint8_t *tmp, i, count, maxnum;
    uint16_t oi2;

    *mode = 0xffff;
    tmp = tmp_buf;

    if (dl698_parameter_read(ctx->parameter,
                                DL698_PARAM_SECURITY_MODE_EXDATA, tmp,
                                SecurityMode_EXData_LEN) != 0) {
        return -1;
    }

    count = *tmp++;
    maxnum = (uint8_t)((SecurityMode_EXData_LEN - 1) / 4);

    if ((count == 0) || (count > maxnum)) {
        return -1;
    }

    for (i = 0; i < count; i++) {
        oi2 = buf_to_uint16_lsb(tmp);
        if (oi2 == oi) {
            *mode = buf_to_uint16_lsb(tmp + 2);
            return 1;
        }
        tmp += 4;
    }

    return -1;
}

static uint16_t security_mode_word_get(nd_dl698_security_ctx_t *ctx,
                                       uint32_t oad, uint8_t *tmp_buf)
{
    uint8_t flag = 0;
    uint16_t oi;
    uint16_t mode = 0;

    if (dl698_parameter_read(ctx->parameter,
                                DL698_PARAM_SECURITY_MODE_EN, &flag, 1) != 0) {
        return 0xffff;
    }
    if (flag != 1) {
        return 0xffff;
    }

    oi = (uint16_t)(oad >> 16);

    /* -1 means the explicit table did not supply a mode. Treating it as
     * success returns mode 0xffff, which the caller reads as unrestricted. */
    if (explicit_security_mode(ctx, oi, &mode, tmp_buf) > 0) {
        return mode;
    }

    return nd_security_mode_lookup(oi);
}

static int infrared_auth_check(nd_dl698_security_ctx_t *ctx,
                               const nd_dl698_security_access_t *access)
{
    void *instance = ctx->instance;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if ((!access->channel_is_ir)
        || (nd_mbase_infrared_auth_timeout(m) != 0)
        || (nd_mbase_factor_mode(m) == true)) {
        return ND_DL698_SEC_ALLOW;
    }

    if (access->oad == 0x80008300) {
        return ND_DL698_SEC_ALLOW;
    }

    if (access->cmd == 1) {
        return ND_DL698_SEC_DENY_AUTH_FAILED;
    }

    if (access->cmd == 2) {
        if (nd_wire_power_to_semantic(
                ((stategrid_context_t *)instance)->ac_power_status)
            != ND_POWER_ON) {
            return ND_DL698_SEC_DENY_AUTH_FAILED;
        }
        if ((access->oad == 0xf1000b00) || (access->oad == 0xf1000c00)) {
            return ND_DL698_SEC_ALLOW;
        }
        return ND_DL698_SEC_DENY_AUTH_FAILED;
    }

    if ((access->oad & 0xF0000000) == 0) {
        return ND_DL698_SEC_ALLOW;
    }

    if (nd_security_infrared_oad_allowed(access->oad)) {
        return ND_DL698_SEC_ALLOW;
    }

    return ND_DL698_SEC_DENY_RW;
}

static int mode_check_base(nd_dl698_security_ctx_t *ctx,
                           const nd_dl698_security_access_t *access)
{
    void *instance = ctx->instance;
    uint16_t security_mode;
    int ret;

    if (nd_mbase_factor_mode(nd_mb_mbase(instance)) == true) {
        return ND_DL698_SEC_ALLOW;
    }

    if (access->channel_is_ir) {
        if (access->client_index == 1) {
            return ND_DL698_SEC_DENY_RW;
        }
        struct mbase_control_block_t *m = nd_mb_mbase(ctx->instance);
    if (nd_mbase_infrared_auth_timeout(m) == 0) {
            return ND_DL698_SEC_ALLOW;
        }
        if ((access->oad == 0xf1000B00) || (access->oad == 0xf1000C00)) {
            return ND_DL698_SEC_ALLOW;
        }
    }

    // 明文合闸特殊处理
    if (access->oad == 0x80008300) {
        return ND_DL698_SEC_ALLOW;
    }

    // 明文确认跟随上报状态字
    if (access->oad == 0x20157f00) {
        return ND_DL698_SEC_ALLOW;
    }

    // ESAM相关参数不判断权限
    if ((access->cmd == 0) && ((uint16_t)(access->oad >> 16) == 0xf100)) {
        return ND_DL698_SEC_ALLOW;
    }

    security_mode = security_mode_word_get(ctx, access->oad, access->scratch);

    if (security_mode == 0xffff) {
        return ND_DL698_SEC_ALLOW;
    }

    if ((access->security_choice == 0xFF)
        && (access->cmd != ND_SECURITY_CMD_GET)
        && ((access->oad == 0xF1000B00) || (access->oad == 0xF1000C00))) {
        return ND_DL698_SEC_ALLOW;
    }

    ret = nd_security_mode_check(security_mode, access->cmd,
                                 access->security_choice,
                                 access->verification_choice);
    if (ret == ND_SECURITY_NEED_PLAIN_CHECK) {
        ret = plain_read_check(ctx, access->client_index, access->oad);
        return (ret >= 0) ? ND_DL698_SEC_ALLOW : ND_DL698_SEC_DENY_AUTH;
    }
    if (ret == ND_SECURITY_DENY_AUTH) {
        return ND_DL698_SEC_DENY_AUTH;
    }
    return ND_DL698_SEC_ALLOW;
}

static int mode_check(void *ctx, const nd_dl698_security_access_t *access)
{
    nd_dl698_security_ctx_t *security = ctx;
    int result = mode_check_base(security, access);

    if (result < 0) {
        return result;
    }
    return infrared_auth_check(security, access);
}

static int request_check(void *ctx, const nd_dl698_security_req_t *req)
{
    nd_dl698_security_ctx_t *security = ctx;
    void *instance = security->instance;
    nd_security_request_t request = {0};
    int result;

    request.security_choice = req->security_choice;
    request.verification_choice = req->verification_choice;
    request.client_index = req->client_index;
    request.sa_type = req->sa_type;
    request.channel_is_ir = req->channel_is_ir;
    request.connected = current_connect_status(instance, req->client_index);
    request.auth_on = (uint8_t)nd_mbase_AuthOn(nd_mb_mbase(instance));
    request.term_auth_timeout = (uint8_t)nd_mbase_term_auth_timeout(nd_mb_mbase(instance));
    request.infrared_auth_timeout =
        (uint8_t)nd_mbase_infrared_auth_timeout(nd_mb_mbase(instance));
    request.report_response = req->report_response;
    request.get_request = req->get_request;

    if ((request.security_choice == ND_SECURITY_CHOICE_PLAIN)
        && (request.verification_choice == ND_SECURITY_AUTH_RN)
        && request.get_request) {
        request.plain_read_allowed =
            (uint8_t)(plain_read_check(security, req->client_index, req->oad) > 0);
        request.any_connected =
            (uint8_t)(current_connect_status(instance, 0)
                      || current_connect_status(instance, 1));
    }

    result = nd_security_request_check(&request);
    if (result == ND_SECURITY_REQUEST_ALLOW) {
        result = nd_security_broadcast_time_rule(req->oad, &request);
    }
    switch (result) {
    case ND_SECURITY_REQUEST_ALLOW:
        return ND_DL698_SEC_ALLOW;
    case ND_SECURITY_REQUEST_SILENT:
        return ND_DL698_SEC_SILENT;
    case ND_SECURITY_REQUEST_REJECTED:
        return ND_DL698_SEC_DENY_RW;
    default:
        return ND_DL698_SEC_DENY_OTHER;
    }
}

static const nd_dl698_security_port_t security_port = {
    .mode_check = mode_check,
    .request_check = request_check,
};

const nd_dl698_security_port_t *dl698_security_port(void)
{
    return &security_port;
}
