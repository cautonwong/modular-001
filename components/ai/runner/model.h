#ifndef ND_COMPONENTS_AI_RUNNER_MODEL_H
#define ND_COMPONENTS_AI_RUNNER_MODEL_H

#include <stddef.h>
#include <stdint.h>

/* Signed quantized model asset layout: the A/B signed header
 * (components/services/ota_verify/ota_verify.h, 112 bytes) followed by this
 * model header and the weight bytes. The signed payload anchors the model
 * header; schema_sha256 pins the input/output tensor descriptors the runtime
 * was compiled for. */

#define ND_MODEL_MAGIC 0x314D4941u /* "AIM1" little-endian */
#define ND_MODEL_VERSION 1u
#define ND_MODEL_SCHEMA_HASH_BYTES 32u
#define ND_MODEL_MAX_DIMS 4u
#define ND_MODEL_MAX_TENSOR_BYTES 4096u

typedef enum {
    ND_MODEL_DTYPE_INT8 = 1,
    ND_MODEL_DTYPE_UINT8 = 2
} nd_model_dtype_t;

typedef struct {
    uint16_t dims[ND_MODEL_MAX_DIMS];
    uint8_t rank;
    uint8_t dtype;
    uint16_t reserved;
} nd_tensor_desc_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t header_bytes;
    uint32_t arena_bytes;
    uint32_t weights_offset; /* relative to the signed payload start */
    uint32_t weights_bytes;
    uint8_t schema_sha256[ND_MODEL_SCHEMA_HASH_BYTES];
    nd_tensor_desc_t input;
    nd_tensor_desc_t output;
} nd_model_header_t;

_Static_assert(sizeof(nd_tensor_desc_t) == 12u, "tensor descriptor layout");
_Static_assert(sizeof(nd_model_header_t) == 80u, "model header layout");
_Static_assert(offsetof(nd_model_header_t, schema_sha256) == 24u,
               "schema hash offset");
_Static_assert(offsetof(nd_model_header_t, input) == 56u, "input offset");
_Static_assert(offsetof(nd_model_header_t, output) == 68u, "output offset");

typedef struct {
    const uint8_t *weights;
    uint32_t weights_bytes;
    uint32_t input_bytes;
    uint32_t output_bytes;
    uint32_t arena_bytes;
    uint8_t input_dtype;
    uint8_t output_dtype;
    uint8_t schema_sha256[ND_MODEL_SCHEMA_HASH_BYTES];
} nd_model_view_t;

/* Caller-arena slicing: input at offset 0, output on the next 16-byte
 * boundary. total_bytes is what the model header must declare. */
typedef struct {
    uint32_t input_offset;
    uint32_t input_bytes;
    uint32_t output_offset;
    uint32_t output_bytes;
    uint32_t total_bytes;
} nd_ai_arena_plan_t;

/* Parse and bound-check the model header and tensor metadata from the signed
 * payload. Returns 0 on success. Pure C11, no allocation, no writes outside
 * *view. */
int nd_model_parse(const uint8_t *payload, size_t payload_len,
                   nd_model_view_t *view);

/* Derive the arena slice and check it fits both the header-declared arena and
 * the caller's arena. Returns 0 when the plan is usable. */
int nd_model_plan(const nd_model_view_t *view, uint32_t arena_bytes,
                  nd_ai_arena_plan_t *plan);

#endif
