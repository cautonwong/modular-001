#ifndef ND_TARGET_STATEGRID_SG_PARAM_STORE_H
#define ND_TARGET_STATEGRID_SG_PARAM_STORE_H

#include <stdint.h>

#include "components/core/ports/resource_access.h"
#include "targets/metering/stategrid_single/app/ram_budget.h"

/* Compile-time EEPROM layout shared by the parameter store, region I/O,
 * circular event logs, and the wiring boot guard. */
#define SG_EE_OFF_PARAM1    0u
#define SG_EE_OFF_PARAM1_BP 1024u
#define SG_EE_OFF_PARAM     (SG_EE_OFF_PARAM1_BP + 1024u)
#define SG_EE_OFF_STATIC    (SG_EE_OFF_PARAM + 15u * 1024u)
#define SG_EE_OFF_STATIC_BP (SG_EE_OFF_STATIC + STG_RAM_MBASE_STATIC_SIZE)
#define SG_EE_OFF_PERSIST   (SG_EE_OFF_STATIC_BP + STG_RAM_MBASE_STATIC_SIZE)
#define SG_EE_OFF_EVENT     (SG_EE_OFF_PERSIST + STG_RAM_MBASE_PERSISTENT_SIZE)
#define SG_EE_USED          (SG_EE_OFF_EVENT + 26u * 1024u)

#endif /* ND_TARGET_STATEGRID_SG_PARAM_STORE_H */
