#ifndef ND_DOMAIN_EVENTS_DIAGNOSTIC_H
#define ND_DOMAIN_EVENTS_DIAGNOSTIC_H

#include <stdint.h>

/* Strongly typed diagnostic result emitted by the AI runtime. The domain
 * stores it as advisory telemetry only: an invalid result, a low confidence
 * or a missing result never clears a deterministic protection decision. */

typedef struct {
    uint16_t label;          /* model class index, advisory only */
    int16_t confidence_q15;  /* 0..32767 */
    uint8_t valid;           /* 0 on any fail-safe path */
    uint32_t obs_epoch;      /* monotonic observation epoch of the input */
} nd_ai_diag_result_t;

typedef struct nd_ai_diag_log nd_ai_diag_log_t;

#define ND_AI_DIAG_LOG_STORAGE_BYTES 24u
typedef union {
    uint8_t bytes[ND_AI_DIAG_LOG_STORAGE_BYTES];
    uint32_t align;
} nd_ai_diag_log_storage_t;

void nd_ai_diag_log_init(nd_ai_diag_log_t *log);

/* Append one result. Returns 0 when stored. A valid=0 result is stored as
 * "no conclusion" and never promotes the advisory. */
int nd_ai_diag_log_append(nd_ai_diag_log_t *log,
                          const nd_ai_diag_result_t *result, uint32_t tick);

/* Last stored result and the number of valid conclusions seen. */
int nd_ai_diag_log_last(const nd_ai_diag_log_t *log,
                        nd_ai_diag_result_t *result, uint32_t *tick);
uint32_t nd_ai_diag_log_valid_count(const nd_ai_diag_log_t *log);
uint32_t nd_ai_diag_log_count(const nd_ai_diag_log_t *log);

#endif
