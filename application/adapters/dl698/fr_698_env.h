#ifndef ND_DL698_ENV_H
#define ND_DL698_ENV_H

#include <stdint.h>

#ifndef n_assert
#define n_assert(x) ((void)0)
#endif
#ifndef log_info
#define log_info(...) ((void)0)
#endif
#ifndef log_hex
#define log_hex(...) ((void)0)
#endif

struct instance_t;
struct tm;

struct tm *nd_fr698_time(struct instance_t *instance);
uint8_t *nd_fr698_apdu_cache(struct instance_t *instance);
uint8_t *nd_fr698_power_state(struct instance_t *instance);
uint8_t *nd_fr698_reset_flag(struct instance_t *instance);
uint32_t nd_fr698_ms(struct instance_t *instance);
uint32_t *nd_fr698_ac_power_off_sec_cnt(struct instance_t *instance);

void *nd_fr698_pipeline_ctx(const void *pipeline);
uint32_t nd_fr698_pipeline_id(const void *pipeline);
void *nd_fr698_pipeline_in_queue(const void *pipeline);
void *nd_fr698_pipeline_out_queue(const void *pipeline);

#endif
