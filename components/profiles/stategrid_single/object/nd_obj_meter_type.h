#ifndef ND_OBJ_METER_TYPE_H
#define ND_OBJ_METER_TYPE_H

#include <stdint.h>

/* The legacy check_metertype_OI_valid: a meter without the local-card flag
 * rejects the prepaid-only OIs. The table moved from mapper_698.c. */
int nd_obj_oi_meter_type_valid(void *ctx, uint16_t oi);

#endif /* ND_OBJ_METER_TYPE_H */
