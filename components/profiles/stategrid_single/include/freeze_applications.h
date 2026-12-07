#ifndef ND_TARGET_STATEGRID_FREEZE_APPLICATIONS_H
#define ND_TARGET_STATEGRID_FREEZE_APPLICATIONS_H

#include <stdint.h>

#include "components/profiles/stategrid_single/include/freeze_data_port.h"

int freeze_pro(void *instance, void *task,
               void *mesg);
int freeze_power_on_pro(void *instance, void *task,
                        void *mesg);
int nd_freeze_record_size_sectors(void *instance, nd_freeze_key_t key,
                                  uint8_t *capture_ptr, uint8_t *depth_ptr);
int freez_size_sectors_init(void *instance, nd_freeze_key_t key);
int record_rollback_after_set_time(void *instance,
                                   uint8_t finish_check);

#endif
