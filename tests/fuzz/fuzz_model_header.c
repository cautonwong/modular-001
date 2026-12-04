/* libFuzzer target: signed model header and tensor metadata parser plus the
 * caller-arena slice. The fuzzer input is the signed payload (model header
 * followed by weights); a valid header seed is committed in
 * tests/fuzz/seeds/model_header.txt. */
#include <stddef.h>
#include <stdint.h>

#include "components/ai/runner/model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    nd_model_view_t view;
    nd_ai_arena_plan_t plan;
    uint32_t arena_bytes = 0u;

    if (nd_model_parse(data, size, &view) == 0) {
        if (size >= 4u) {
            arena_bytes = (uint32_t)data[0] | ((uint32_t)data[1] << 8)
                          | ((uint32_t)data[2] << 16)
                          | ((uint32_t)data[3] << 24);
        }
        (void)nd_model_plan(&view, arena_bytes, &plan);
        if (view.weights_bytes != 0u) {
            volatile uint8_t last = view.weights[view.weights_bytes - 1u];
            (void)last;
        }
    }
    return 0;
}
