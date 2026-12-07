#ifndef ND_OBJ_FREEZE_H
#define ND_OBJ_FREEZE_H

#include <stdint.h>

#include "components/profiles/stategrid_single/include/freeze_data_port.h"

/* Wire OAD -> freeze key, the table form of the legacy freeze_key_from_oad.
 * The minute freeze keeps the OAD scheme bits; every other kind forces 0. */
int nd_obj_freeze_key(uint32_t oad, nd_freeze_key_t *key);

#endif /* ND_OBJ_FREEZE_H */
