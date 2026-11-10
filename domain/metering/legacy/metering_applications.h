#ifndef ND_DOMAIN_METERING_LEGACY_APPLICATIONS_H
#define ND_DOMAIN_METERING_LEGACY_APPLICATIONS_H

#include <stdint.h>

struct instance_t;
struct pipeline_t;
struct mbase_control_block_t;

void Electrical_measurement_poweron(struct instance_t *instance,
                                    struct pipeline_t *pipeline);
void Electrical_measurement(struct instance_t *instance,
                            struct pipeline_t *pipeline);
void Energy_Pluse_Count(struct instance_t *instance,
                        struct pipeline_t *pipeline);
void Energy_Meter(struct instance_t *instance, struct pipeline_t *pipeline);
void Energy_Meter_PowerON(struct instance_t *instance,
                          struct pipeline_t *pipeline);
void Energy_Meter_PowerOFF(struct instance_t *instance,
                           struct pipeline_t *pipeline);
int64_t Get_Cal_Active_Energy_T(struct mbase_control_block_t *mbase_cb,
                                uint8_t FeeNo, uint8_t type);
int64_t Get_Active_Energy_TABC(struct mbase_control_block_t *mbase_cb,
                               uint8_t phase, uint8_t FeeNo, uint8_t type,
                               uint8_t pn);
void Energy_clr(struct instance_t *instance);
void Meter_Run_State(struct instance_t *instance, struct pipeline_t *pipeline);

#endif
