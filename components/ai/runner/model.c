#include "components/ai/runner/model.h"

#include <string.h>

#define ND_MODEL_ARENA_ALIGN 16u

static int tensor_bytes(const nd_tensor_desc_t *tensor, uint32_t *bytes)
{
    uint32_t total = 1u;
    uint32_t index;

    if ((tensor == NULL) || (bytes == NULL)) {
        return -1;
    }
    if ((tensor->rank == 0u) || (tensor->rank > ND_MODEL_MAX_DIMS)) {
        return -1;
    }
    if ((tensor->dtype != (uint8_t)ND_MODEL_DTYPE_INT8)
        && (tensor->dtype != (uint8_t)ND_MODEL_DTYPE_UINT8)) {
        return -1;
    }
    for (index = 0u; index < (uint32_t)tensor->rank; index++) {
        uint32_t dim = (uint32_t)tensor->dims[index];

        if (dim == 0u) {
            return -1;
        }
        if (total > ND_MODEL_MAX_TENSOR_BYTES / dim) {
            return -1;
        }
        total *= dim;
    }
    /* Both accepted dtypes are one byte per element. */
    *bytes = total;
    return 0;
}

static int slice_plan(uint32_t input_bytes, uint32_t output_bytes,
                      nd_ai_arena_plan_t *plan)
{
    uint32_t output_offset;

    if (input_bytes > (UINT32_MAX - (ND_MODEL_ARENA_ALIGN - 1u))) {
        return -1;
    }
    output_offset = (input_bytes + (ND_MODEL_ARENA_ALIGN - 1u))
                    & ~(ND_MODEL_ARENA_ALIGN - 1u);
    if (output_offset > (UINT32_MAX - output_bytes)) {
        return -1;
    }
    plan->input_offset = 0u;
    plan->input_bytes = input_bytes;
    plan->output_offset = output_offset;
    plan->output_bytes = output_bytes;
    plan->total_bytes = output_offset + output_bytes;
    return 0;
}

int nd_model_parse(const uint8_t *payload, size_t payload_len,
                   nd_model_view_t *view)
{
    nd_model_header_t header;
    nd_ai_arena_plan_t plan;

    if ((payload == NULL) || (view == NULL)) {
        return -1;
    }
    if (payload_len < sizeof(nd_model_header_t)) {
        return -1;
    }
#if SIZE_MAX > UINT32_MAX
    if (payload_len > UINT32_MAX) {
        return -1;
    }
#endif
    memcpy(&header, payload, sizeof(header));
    if (header.magic != ND_MODEL_MAGIC) {
        return -1;
    }
    if (header.version != ND_MODEL_VERSION) {
        return -1;
    }
    if (header.header_bytes != (uint32_t)sizeof(nd_model_header_t)) {
        return -1;
    }
    if (header.weights_offset < header.header_bytes) {
        return -1;
    }
    if ((size_t)header.weights_offset > payload_len) {
        return -1;
    }
    if ((size_t)header.weights_bytes
        > payload_len - (size_t)header.weights_offset) {
        return -1;
    }
    {
        uint32_t input_bytes;
        uint32_t output_bytes;

        if (tensor_bytes(&header.input, &input_bytes) != 0) {
            return -1;
        }
        if (tensor_bytes(&header.output, &output_bytes) != 0) {
            return -1;
        }
        if (slice_plan(input_bytes, output_bytes, &plan) != 0) {
            return -1;
        }
        if (header.arena_bytes != plan.total_bytes) {
            return -1;
        }
        view->weights = payload + header.weights_offset;
        view->weights_bytes = header.weights_bytes;
        view->input_bytes = plan.input_bytes;
        view->output_bytes = plan.output_bytes;
        view->arena_bytes = plan.total_bytes;
        view->input_dtype = header.input.dtype;
        view->output_dtype = header.output.dtype;
        memcpy(view->schema_sha256, header.schema_sha256,
               ND_MODEL_SCHEMA_HASH_BYTES);
    }
    return 0;
}

int nd_model_plan(const nd_model_view_t *view, uint32_t arena_bytes,
                  nd_ai_arena_plan_t *plan)
{
    nd_ai_arena_plan_t local;

    if ((view == NULL) || (plan == NULL)) {
        return -1;
    }
    if (slice_plan(view->input_bytes, view->output_bytes, &local) != 0) {
        return -1;
    }
    if (view->arena_bytes != local.total_bytes) {
        return -1;
    }
    if (arena_bytes < local.total_bytes) {
        return -1;
    }
    *plan = local;
    return 0;
}
