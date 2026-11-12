#ifndef ND_TESTS_SIM_SIM_H
#define ND_TESTS_SIM_SIM_H

#include <stdint.h>

struct instance_t;
struct pipeline_t;
struct filter_t;
struct message_t;

typedef struct {
    unsigned cycles;
    const char *eeprom_path;
    const char *flash_path;
    const char *trace_path;
    int verbose;
} sim_config_t;

extern sim_config_t g_sim;

int sim_devices_init(void);
void sim_devices_close(void);

int nd_sim_should_stop(struct instance_t *instance);
void nd_sim_after_run(struct instance_t *instance);
void nd_sim_filter(struct instance_t *instance, struct pipeline_t *pipeline,
                   const struct filter_t *filter, int ret);
void nd_sim_message(struct instance_t *instance, struct message_t *mesg);
void nd_sim_stage(const char *name);
void nd_sim_system_reset(void);

void sim_trace_open(void);
void sim_trace_close(void);
void sim_trace_printf(const char *format, ...);

#endif /* ND_TESTS_SIM_SIM_H */
