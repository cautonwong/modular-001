/* libFuzzer target: State Grid 698 SET/ACTION handlers and capture helpers.
 * The regression harness supplies the bounded fake meter base and resource
 * port stubs; this entry drives all SET/ACTION families with fuzz payloads. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define main test_stategrid_698_regression_main
#include "tests/unit/test_stategrid_698_regression.c"
#undef main

#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"

int general_get_4_para(void *ctx, uint32_t id, uint8_t *buf)
{
    (void)ctx;
    (void)id;
    if (buf != NULL) {
        memset(buf, 0, 8u);
    }
    return 0;
}

void report_3320flag_set_from_698(void *instance, uint32_t oad, uint8_t value)
{
    (void)instance;
    (void)oad;
    (void)value;
}

static int16_t log_output_stub(void *ctx, uint32_t index, uint8_t *buf,
                               uint16_t buf_size, struct circular_info_t *info)
{
    (void)ctx;
    (void)index;
    (void)buf;
    (void)buf_size;
    if (info != NULL) {
        memset(info, 0, sizeof(*info));
    }
    return 0;
}

int16_t nd_log_output_port(void *ctx, uint32_t index, uint8_t *buf,
                           uint16_t buf_size, struct circular_info_t *info)
{
    return log_output_stub(ctx, index, buf, buf_size, info);
}

static int report_next_stub(void *ctx, const nd_dl698_report_query_t *query,
                            nd_dl698_report_job_t *job)
{
    (void)ctx;
    (void)query;
    (void)job;
    return 0;
}

static int report_source_stub(void *ctx, const nd_dl698_report_job_t *job,
                              const nd_dl698_report_query_t *query,
                              const nd_dl698_report_list_t *list,
                              nd_dl698_report_source_t *src)
{
    (void)ctx;
    (void)job;
    (void)query;
    (void)list;
    (void)src;
    return 0;
}

static int report_commit_stub(void *ctx, const nd_dl698_report_job_t *job,
                              const nd_dl698_report_query_t *query,
                              int delivered)
{
    (void)ctx;
    (void)job;
    (void)query;
    (void)delivered;
    return 0;
}

static int report_poll_stub(void *ctx)
{
    (void)ctx;
    return 0;
}

static int report_state_stub(void *ctx, nd_dl698_report_state_action_t action,
                             uint32_t mask,
                             const nd_dl698_report_list_t *list)
{
    (void)ctx;
    (void)action;
    (void)mask;
    (void)list;
    return 0;
}

static int report_list_stub(void *ctx, nd_dl698_report_list_action_t action,
                            uint16_t channel, uint32_t oad,
                            uint8_t remove_variants,
                            nd_dl698_report_list_t *list)
{
    (void)ctx;
    (void)action;
    (void)channel;
    (void)oad;
    (void)remove_variants;
    (void)list;
    return 0;
}

static int report_follow_stub(void *ctx,
                              nd_dl698_report_follow_action_t action,
                              uint16_t channel,
                              const nd_dl698_report_list_t *list,
                              nd_dl698_report_value_t *value)
{
    (void)ctx;
    (void)action;
    (void)channel;
    (void)list;
    if (value != NULL) {
        memset(value, 0, sizeof(*value));
    }
    return 0;
}

static int report_storage_stub(void *ctx,
                               nd_dl698_report_storage_action_t action,
                               uint16_t channel, uint8_t *buffer,
                               uint16_t length)
{
    (void)ctx;
    (void)action;
    (void)channel;
    if (buffer != NULL && length != 0u) {
        memset(buffer, 0, length);
    }
    return 0;
}

static const nd_dl698_report_port_t report_port_stub = {
    .next = report_next_stub,
    .source = report_source_stub,
    .commit = report_commit_stub,
    .poll = report_poll_stub,
    .state = report_state_stub,
    .list = report_list_stub,
    .follow = report_follow_stub,
    .storage = report_storage_stub,
};

const nd_dl698_report_port_t *dl698_report_port(void)
{
    return &report_port_stub;
}

static void fill_request(const uint8_t *data, size_t size,
                         nd_dl698_object_req_t *req, uint8_t *payload,
                         size_t payload_cap)
{
    size_t copy = size < payload_cap ? size : payload_cap;
    uint32_t oad = 0u;

    (void)size;
    if (copy > 0u) {
        memcpy(payload, data, copy);
    }
    memset(req, 0, sizeof(*req));
    if (size >= 4u) {
        oad = (uint32_t)data[0] | ((uint32_t)data[1] << 8)
              | ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
    }
    req->oad = oad;
    req->oid = (uint16_t)(oad >> 16);
    req->data = payload;
    req->data_len = (uint16_t)copy;
    req->access = (uint8_t)(size > 0u ? (data[0] % 3u) + 1u : 0u);
    req->channel = 0u;
    req->sa = (uint8_t)(size > 1u ? data[1] : 0u);
    req->ca = 0x10u;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    nd_obj_row_t row;
    uint8_t payload[128];
    uint8_t out[256];
    uint8_t capture[300];
    uint8_t period[25];
    uint32_t oad;

    if (size < 4u) {
        return 0;
    }
    memset(&fake_mb, 0, sizeof(fake_mb));
    memset(fake_mem, 0, sizeof(fake_mem));
    for (size_t index = 0u; index < sizeof(fake_mem); index++) {
        fake_mem[index] = data[index % size];
    }
    nd_mbase_factor_mode(&fake_mb) = (data[0] & 1u) != 0u;
    nd_mbase_CoverOpenS_status(&fake_mb) = (uint8_t)(data[0] & 0xFFu);
    nd_mbase_auth_timeout_645(&fake_mb) = data[0];
    nd_mbase_infrared_auth_timeout(&fake_mb) = data[0];
    for (size_t index = 0u; index < sizeof(period); index++) {
        period[index] = data[index % size];
    }
    (void)period_check2((uint8_t)(data[0] & 0x0Fu),
                        (uint16_t)((data[1] << 8) | data[2]), period);
    memset(capture, 0, sizeof(capture));
    capture[0] = (uint8_t)(data[0] % 48u);
    for (size_t index = 1u; index < sizeof(capture); index++) {
        capture[index] = data[index % size];
    }
    oad = (uint32_t)data[0] | ((uint32_t)data[1] << 8)
          | ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
    (void)capture_check(oad, capture);

    memset(&row, 0, sizeof(row));
    memset(&rsp, 0, sizeof(rsp));
    rsp.data = out;
    rsp.capacity = sizeof(out);
    fill_request(data, size, &req, payload, sizeof(payload));
    rsp.req = &req;
    (void)nd_obj_set_parameter(fake_ctx, &row, &req, &rsp);
    (void)nd_obj_set_control(fake_ctx, &row, &req, &rsp);
    (void)nd_obj_set_other(fake_ctx, &row, &req, &rsp);
    (void)nd_obj_action_parameter(fake_ctx, &row, &req, &rsp);
    (void)nd_obj_action_control(fake_ctx, &row, &req, &rsp);
    (void)nd_obj_action_other(fake_ctx, &row, &req, &rsp);
    return 0;
}

int16_t sg_param_read(void *ctx, uint16_t param_id, void *buf, uint16_t len)
{
    return nd_get_index_port(ctx, param_id, (uint8_t *)buf, len);
}

int16_t sg_param_write(void *ctx, uint16_t param_id, const void *buf,
                       uint16_t len)
{
    return nd_set_index_port(ctx, param_id, (uint8_t *)(uintptr_t)buf, len);
}

int16_t sg_param1_io(void *ctx, uint16_t param_id, void *buf, uint16_t len,
                     uint8_t is_write)
{
    return is_write ? nd_set_index_port(ctx, param_id, (uint8_t *)buf, len)
                    : nd_get_index_port(ctx, param_id, (uint8_t *)buf, len);
}

int16_t sg_ee_region_io(void *ctx, uint8_t region, uint16_t off, void *buf,
                        uint16_t len, uint8_t is_write)
{
    (void)region;
    return is_write ? nd_set_offset_port(ctx, off, (uint8_t *)buf, len)
                    : nd_get_offset_port(ctx, off, (uint8_t *)buf, len);
}
