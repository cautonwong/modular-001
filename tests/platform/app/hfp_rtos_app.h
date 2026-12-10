#ifndef HFP_PLATFORM_APP_CORE_H
#define HFP_PLATFORM_APP_CORE_H

#include <stdint.h>

/* Composition-root contract consumed by every RTOS entry compiled in tests: the target
 * owns the app core; the entry owns only its native RTOS calls. */

typedef struct nd_app_core nd_app_core_t;

nd_app_core_t *app_core_instance(void);
void app_init(void);
void app_tick(void);
int app_poll_once(nd_app_core_t *core);
uint32_t app_core_active_mask(const nd_app_core_t *core);
int app_core_rings_empty(const nd_app_core_t *core);

#endif
