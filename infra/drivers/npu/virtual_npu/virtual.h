#ifndef ND_INFRA_DRIVERS_NPU_VIRTUAL_NPU_VIRTUAL_H
#define ND_INFRA_DRIVERS_NPU_VIRTUAL_NPU_VIRTUAL_H

#include <stdint.h>

/* Software NPU model with an Ethos-U-shaped submit/completion-IRQ/power-gate
 * surface. It runs on the host and in Renode; it is not a silicon driver.
 * The completion callback is the IRQ posting seam: the composition root binds
 * it to the RTC event ring (EVT_NPU_DONE). */

#define ND_NPU_VIRTUAL_STORAGE_BYTES 80u

typedef union {
    uint64_t align;
    uint8_t bytes[ND_NPU_VIRTUAL_STORAGE_BYTES];
} nd_npu_virtual_storage_t;

typedef void (*nd_npu_virtual_done_fn)(void *ctx);

typedef struct {
    uint8_t *arena;
    uint32_t arena_bytes;
    nd_npu_virtual_done_fn done;
    void *done_ctx;
} nd_npu_virtual_config_t;

typedef struct nd_npu_virtual nd_npu_virtual_t;

nd_npu_virtual_t *nd_npu_virtual_init(nd_npu_virtual_storage_t *storage,
                                      const nd_npu_virtual_config_t *config);

/* Queue one INT8 inference over caller arena slices. Non-blocking: the model
 * work happens in nd_npu_virtual_step, which then fires the completion
 * callback once. Returns 0 when accepted. */
int nd_npu_virtual_submit(nd_npu_virtual_t *npu, const uint8_t *weights,
                          uint32_t weights_bytes, uint32_t input_offset,
                          uint32_t input_bytes, uint32_t output_offset,
                          uint32_t output_bytes);

/* Run the queued model work. Returns 1 when this call fired the completion
 * callback, 0 when idle or powered off. */
int nd_npu_virtual_step(nd_npu_virtual_t *npu);

int nd_npu_virtual_busy(const nd_npu_virtual_t *npu);
int nd_npu_virtual_powered(const nd_npu_virtual_t *npu);

/* Power-domain/clock gate hook. Gating off cancels an in-flight inference
 * without a completion callback, so a brownout can never be reported as a
 * successful inference. */
void nd_npu_virtual_power_gate(nd_npu_virtual_t *npu, int on);

#endif
