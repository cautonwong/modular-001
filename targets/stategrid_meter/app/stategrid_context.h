#ifndef ND_TARGET_STATEGRID_CONTEXT_H
#define ND_TARGET_STATEGRID_CONTEXT_H

#include <stdint.h>

struct mbase_control_block_t;
struct instance_t;
struct tm;
struct fifo_t;

/* The stategrid_meter composition context. Fields the legacy kernel still
 * owns are references to its storage; the rest belong to the target. */
typedef struct stategrid_context_t
{
    struct instance_t *instance;
    struct mbase_control_block_t *mbase;
    struct tm *time;
    uint32_t *ms;
    uint8_t *ac_power_status;
    struct fifo_t *pipe_rtc;
    struct fifo_t *pipe_key;
    struct fifo_t *pipe_uart;
    uint32_t ac_power_off_sec_cnt;
    uint8_t reset_flag;
    uint8_t need_data_recovery;
    uint8_t *apdu_cache;
    uint8_t resource_block;
    struct fifo_t *meter_events;
    struct fifo_t *lowpower_events;
    struct fifo_t *records;
    void *plc_698_ctx;
} stategrid_context_t;

stategrid_context_t *stategrid_context_bind(void *instance);
void stategrid_context_set_mbase(struct mbase_control_block_t *mbase);
stategrid_context_t *stategrid_context_from(const void *instance);

#endif
