#ifndef ND_TARGET_STATEGRID_MAPPER_698_MAPPER_698_H
#define ND_TARGET_STATEGRID_MAPPER_698_MAPPER_698_H

#include <stdint.h>

#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/profiles/stategrid_single/include/freeze_data_port.h"


int GET_0_Energy(void *instance, uint32_t id, uint8_t *buf,
                 uint8_t mode, void *ctx);
int GET_1_Demand(void *instance, uint32_t id, uint8_t *buf, void *ctx);
int GET_2_Variable(void *instance, uint32_t id, uint8_t *buf,
                   uint8_t mode, nd_dl698_object_rsp_t *rsp);
int SET_2_Variable(void *instance, uint32_t id, uint8_t *buf, void *ctx);
int GET_3_Event(void *instance, uint32_t id, uint8_t *buf,
                nd_dl698_object_rsp_t *rsp);
int SET_3_Event(void *instance, uint32_t id, uint8_t *buf, void *ctx);
int GET_4_Parameter(void *instance, uint32_t id, uint8_t *buf,
                    nd_dl698_object_rsp_t *rsp);
int SET_4_Parameter(void *instance, uint32_t id, uint8_t *buf,
                    uint16_t buf_size, void *ctx);
int ACTION_2_Variable(void *instance, uint32_t id, uint8_t *buf,
                      nd_dl698_object_rsp_t *rsp);
int ACTION_3_Event(void *instance, uint32_t id, uint8_t *buf,
                   nd_dl698_object_rsp_t *rsp);
int ACTION_4_Parameter(void *instance, uint32_t id, uint8_t *buf,
                       nd_dl698_object_rsp_t *rsp);
int ACTION_5_Frozen(void *instance, uint32_t id, uint8_t *buf, void *ctx);
int ACTION_8_Parameter(void *instance, uint32_t id, uint8_t *buf,
                       nd_dl698_object_rsp_t *rsp);
int ACTION_F_Other(void *instance, uint32_t id,
                   nd_dl698_object_rsp_t *rsp);
int GET_5_Frozen(void *instance, uint32_t oad, uint8_t *buf, void *ctx);
int SET_5_Frozen(void *instance, uint32_t id, uint8_t *buf, void *ctx);
int GET_6_Collection(void *instance, uint32_t id, uint8_t *buf, void *ctx);
int GET_7_Aggregate(void *instance, uint32_t id, uint8_t *buf, void *ctx);
int GET_8_Control(void *instance, uint32_t id, uint8_t *buf, void *ctx);
int SET_8_Control(void *instance, uint32_t id, uint8_t *buf, void *ctx);
int GET_e_Monitor(void *instance, uint32_t id, uint8_t *buf, void *ctx);
int GET_f_Other(void *instance, uint32_t id, uint8_t *buf,
                nd_dl698_object_rsp_t *rsp);
int SET_f_Other(void *instance, uint32_t id, uint8_t *buf, void *ctx);
uint8_t get_current_plc_baud(void *instance);
int check_oad(uint32_t oad);

extern const uint32_t event_oad_list[];
extern const uint8_t event_oad_num;

/* Wire OAD entry points used by the 698 SET/ACTION handlers. They translate
 * to the freeze key here, at the protocol boundary. */
int freeze_key_from_oad(uint32_t oad, nd_freeze_key_t *key);
int freeze_record_size_sectors(void *instance, uint8_t *capture_ptr,
                               uint8_t *depth_ptr, uint32_t oad);
int event_record_size_sectors(void *instance, uint8_t *capture_ptr,
                              uint32_t oad);

#endif
