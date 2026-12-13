#ifndef ND_TARGET_IDIS_SINGLE_WIRING_IDIS_H
#define ND_TARGET_IDIS_SINGLE_WIRING_IDIS_H

#include <stdint.h>

#include "app_core.h"

/* Zero-OS product wiring and step functions. Both runtime entries call the
 * same functions; the entry owns the scheduler or the bare-metal loop. */

int idis_app_init(void);
/* Drain one RTC event and step the asynchronous brownout commit. */
void idis_app_poll(void);
/* Compare the runtime second counter and run the one-second product tick. */
void idis_app_second_step(void);

nd_app_core_t *idis_app_core(void);

/* Persistence bodies, exported for the runtime save hooks. */
void idis_app_save_critical_now(void);
void idis_app_save_periodic_now(void);

/* Provided by entry_baremetal.c or entry_freertos.c. */
uint32_t idis_runtime_uptime_seconds(void);

#endif
