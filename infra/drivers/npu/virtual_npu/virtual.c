#include "infra/drivers/npu/virtual_npu/virtual.h"

#include <string.h>

struct nd_npu_virtual {
    uint8_t *arena;
    uint32_t arena_bytes;
    const uint8_t *weights;
    uint32_t weights_bytes;
    nd_npu_virtual_done_fn done;
    void *done_ctx;
    uint32_t input_offset;
    uint32_t input_bytes;
    uint32_t output_offset;
    uint32_t output_bytes;
    uint8_t busy;
    uint8_t powered;
};

_Static_assert(sizeof(struct nd_npu_virtual) <= ND_NPU_VIRTUAL_STORAGE_BYTES,
               "nd_npu_virtual_storage_t is too small");
_Static_assert(_Alignof(struct nd_npu_virtual)
                   <= _Alignof(nd_npu_virtual_storage_t),
               "nd_npu_virtual_storage_t is under-aligned");

static int span_ok(uint32_t offset, uint32_t bytes, uint32_t limit)
{
    return (offset <= limit) && (bytes <= limit - offset);
}

nd_npu_virtual_t *nd_npu_virtual_init(nd_npu_virtual_storage_t *storage,
                                      const nd_npu_virtual_config_t *config)
{
    struct nd_npu_virtual *npu = (struct nd_npu_virtual *)(void *)storage;

    if ((storage == NULL) || (config == NULL)) {
        return NULL;
    }
    if ((config->arena == NULL) || (config->arena_bytes == 0u)
        || (config->done == NULL)) {
        return NULL;
    }
    if (((uintptr_t)config->arena % 16u) != 0u) {
        return NULL;
    }
    memset(npu, 0, sizeof(*npu));
    npu->arena = config->arena;
    npu->arena_bytes = config->arena_bytes;
    npu->done = config->done;
    npu->done_ctx = config->done_ctx;
    return npu;
}

int nd_npu_virtual_submit(nd_npu_virtual_t *npu, const uint8_t *weights,
                          uint32_t weights_bytes, uint32_t input_offset,
                          uint32_t input_bytes, uint32_t output_offset,
                          uint32_t output_bytes)
{
    if (npu == NULL) {
        return -1;
    }
    if ((npu->powered == 0u) || (npu->busy != 0u)) {
        return -1;
    }
    if ((input_bytes == 0u) || (output_bytes == 0u)) {
        return -1;
    }
    if ((weights_bytes != 0u) && (weights == NULL)) {
        return -1;
    }
    if (!span_ok(input_offset, input_bytes, npu->arena_bytes)
        || !span_ok(output_offset, output_bytes, npu->arena_bytes)) {
        return -1;
    }
    if (output_offset < input_offset + input_bytes) {
        return -1;
    }
    npu->weights = weights;
    npu->weights_bytes = weights_bytes;
    npu->input_offset = input_offset;
    npu->input_bytes = input_bytes;
    npu->output_offset = output_offset;
    npu->output_bytes = output_bytes;
    npu->busy = 1u;
    return 0;
}

static int8_t classify_point(const struct nd_npu_virtual *npu, uint32_t index)
{
    uint32_t element;
    int32_t magnitude = 0;
    int32_t scale = 1;
    int32_t value;

    for (element = 0u; element < npu->input_bytes; element++) {
        int32_t sample =
            (int32_t)((const int8_t *)(const void *)
                      (npu->arena + npu->input_offset))[element];
        int32_t step = sample < 0 ? -sample : sample;

        if (magnitude > INT32_MAX - step) {
            magnitude = INT32_MAX;
            break;
        }
        magnitude += step;
    }
    if (npu->weights_bytes != 0u) {
        scale = (int32_t)((const int8_t *)(const void *)npu->weights)
                [index % npu->weights_bytes];
    }
    /* Cap the sum so magnitude * scale cannot overflow: |scale| <= 128. */
    if (magnitude > INT32_MAX / 128) {
        magnitude = INT32_MAX / 128;
    }
    value = (magnitude * scale) / 256;
    if (value > 127) {
        value = 127;
    }
    if (value < -128) {
        value = -128;
    }
    return (int8_t)value;
}

int nd_npu_virtual_step(nd_npu_virtual_t *npu)
{
    uint32_t index;

    if ((npu == NULL) || (npu->powered == 0u) || (npu->busy == 0u)) {
        return 0;
    }
    for (index = 0u; index < npu->output_bytes; index++) {
        int8_t value = classify_point(npu, index);

        npu->arena[npu->output_offset + index] = (uint8_t)value;
    }
    npu->busy = 0u;
    npu->done(npu->done_ctx);
    return 1;
}

int nd_npu_virtual_busy(const nd_npu_virtual_t *npu)
{
    return (npu != NULL) && (npu->busy != 0u);
}

int nd_npu_virtual_powered(const nd_npu_virtual_t *npu)
{
    return (npu != NULL) && (npu->powered != 0u);
}

void nd_npu_virtual_power_gate(nd_npu_virtual_t *npu, int on)
{
    if (npu == NULL) {
        return;
    }
    npu->powered = on != 0 ? 1u : 0u;
    if (on == 0) {
        npu->busy = 0u;
    }
}
