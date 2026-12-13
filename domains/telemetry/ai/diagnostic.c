#include "domains/telemetry/ai/diagnostic.h"

#include <string.h>

struct nd_ai_diag_log {
    nd_ai_diag_result_t last;
    uint32_t tick;
    uint32_t count;
    uint32_t valid_count;
};

_Static_assert(sizeof(struct nd_ai_diag_log)
                   <= ND_AI_DIAG_LOG_STORAGE_BYTES,
               "nd_ai_diag_log_storage_t is too small");
_Static_assert(_Alignof(struct nd_ai_diag_log)
                   <= _Alignof(nd_ai_diag_log_storage_t),
               "nd_ai_diag_log_storage_t is under-aligned");

void nd_ai_diag_log_init(nd_ai_diag_log_t *log)
{
    if (log != NULL) {
        memset(log, 0, sizeof(*log));
    }
}

int nd_ai_diag_log_append(nd_ai_diag_log_t *log,
                          const nd_ai_diag_result_t *result, uint32_t tick)
{
    if ((log == NULL) || (result == NULL)) {
        return -1;
    }
    log->last = *result;
    log->tick = tick;
    log->count++;
    if (result->valid != 0u) {
        log->valid_count++;
    }
    return 0;
}

int nd_ai_diag_log_last(const nd_ai_diag_log_t *log,
                        nd_ai_diag_result_t *result, uint32_t *tick)
{
    if ((log == NULL) || (result == NULL)) {
        return -1;
    }
    *result = log->last;
    if (tick != NULL) {
        *tick = log->tick;
    }
    return log->count == 0u ? -1 : 0;
}

uint32_t nd_ai_diag_log_valid_count(const nd_ai_diag_log_t *log)
{
    return log == NULL ? 0u : log->valid_count;
}

uint32_t nd_ai_diag_log_count(const nd_ai_diag_log_t *log)
{
    return log == NULL ? 0u : log->count;
}
