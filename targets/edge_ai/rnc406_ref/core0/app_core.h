#ifndef ND_TARGETS_EDGE_AI_RNC406_REF_CORE0_APP_CORE_H
#define ND_TARGETS_EDGE_AI_RNC406_REF_CORE0_APP_CORE_H

#include <stdint.h>

/* OS-free composition core: same object drives the bare-metal, FreeRTOS and
 * ThreadX images. The entry files own only the schedule. */
int app_init(void);
int app_poll_once(void);
void app_tick(void);
uint32_t app_received(void);
int app_ready(void);

#endif
