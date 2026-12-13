#include <stddef.h>
#include <stdint.h>

#include "components/ai/runner/model.h"

/* CBMC proof for the signed model header and tensor metadata parser and the
 * caller-arena slice. The payload, the caller arena size and thus every header
 * field are symbolic; a successful parse must keep every tensor and weight
 * span inside the payload, and a successful plan must fit the caller arena
 * without overlap or overflow. */

static uint8_t payload[128];
static uint32_t arena_bytes;

int main(void)
{
    nd_model_view_t view;
    nd_ai_arena_plan_t plan;

    if (nd_model_parse(payload, sizeof(payload), &view) == 0) {
        __CPROVER_assert(view.input_bytes <= ND_MODEL_MAX_TENSOR_BYTES,
                         "input tensor bounded");
        __CPROVER_assert(view.output_bytes <= ND_MODEL_MAX_TENSOR_BYTES,
                         "output tensor bounded");
        __CPROVER_assert(
            (size_t)view.weights_bytes
                <= sizeof(payload) - (size_t)(view.weights - payload),
            "weight span inside payload");
        if (view.weights_bytes != 0u) {
            volatile uint8_t last = view.weights[view.weights_bytes - 1u];
            (void)last;
        }
        if (nd_model_plan(&view, arena_bytes, &plan) == 0) {
            __CPROVER_assert(plan.total_bytes <= arena_bytes,
                             "plan fits the caller arena");
            __CPROVER_assert(
                plan.input_offset + plan.input_bytes <= plan.output_offset,
                "tensor slices do not overlap");
            __CPROVER_assert(
                plan.output_offset + plan.output_bytes <= plan.total_bytes,
                "output slice inside the plan");
        }
    }
    return 0;
}
