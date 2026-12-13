#ifndef ND_TARGET_STATEGRID_PROTOCOL698_ND698_LEGACY_H
#define ND_TARGET_STATEGRID_PROTOCOL698_ND698_LEGACY_H

#include <stdint.h>

#include "components/protocol/dl698/nd_dl698_object_port.h"

/* SET/ACTION are class-level multi-step state machines. Their catalog rows
 * are compliance metadata; the dispatcher calls these typed class handlers
 * exactly as the retired per-class port methods did. GET is table-driven. */
int SET_2_Variable(void *ctx, uint32_t oad, uint8_t *buf, void *rsp);
int SET_3_Event(void *ctx, uint32_t oad, uint8_t *buf, void *rsp);
int SET_4_Parameter(void *ctx, uint32_t oad, uint8_t *buf, uint16_t buf_size,
                    void *rsp);
int SET_5_Frozen(void *ctx, uint32_t oad, uint8_t *buf, void *rsp);
int SET_8_Control(void *ctx, uint32_t oad, uint8_t *buf, void *rsp);
int SET_f_Other(void *ctx, uint32_t oad, uint8_t *buf, void *rsp);
int ACTION_2_Variable(void *ctx, uint32_t oad, uint8_t *buf, void *rsp);
int ACTION_3_Event(void *ctx, uint32_t oad, uint8_t *buf, void *rsp);
int ACTION_4_Parameter(void *ctx, uint32_t oad, uint8_t *buf, void *rsp);
int ACTION_5_Frozen(void *ctx, uint32_t oad, uint8_t *buf, void *rsp);
int ACTION_8_Parameter(void *ctx, uint32_t oad, uint8_t *buf, void *rsp);
int ACTION_F_Other(void *ctx, uint32_t oad, void *rsp);

#endif /* ND_TARGET_STATEGRID_PROTOCOL698_ND698_LEGACY_H */
