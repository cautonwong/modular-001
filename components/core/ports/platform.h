#ifndef ND_APPLICATION_PORTS_PLATFORM_H
#define ND_APPLICATION_PORTS_PLATFORM_H

#include <stdbool.h>
#include <stdint.h>

/* Consumer-owned platform capability. Cardinality 1: one platform per image,
 * so the firmware target implements these directly over its opaque context
 * and host tests link direct fakes. No runtime ops table. */
void nd_platform_watchdog_kick(void *ctx);
void nd_platform_event_output_set(void *ctx, bool enable);
/* True while the board reports a memory (EEPROM) fault. */
bool nd_platform_device_error(void *ctx);
/* Called once the device error has been reported, so a latched fault may
 * clear only after the reporter observed it. */
void nd_platform_device_error_reported(void *ctx);

#endif
