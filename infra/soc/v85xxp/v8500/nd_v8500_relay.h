#ifndef ND_V8500_RELAY_H
#define ND_V8500_RELAY_H

#include <stdbool.h>
#include <stdint.h>

#include "infra/soc/v85xxp/v8500/time_link.h"

/* Target relay pin binding supplied by the board gpio file. */
void nd_relay_on_pulse(int active);
void nd_relay_off_pulse(int active);

#define RELAY_PLUSE_WD 8

static inline uint8_t nd_v8500_shut_pluse_driver(void *ptr)
{
    (void)ptr;
    nd_relay_on_pulse(0);
    nd_relay_off_pulse(0);
    return 0;
}

static inline uint8_t nd_v8500_relay_init(struct ndv_time_link *link)
{
    struct tm_list_init_t tm;

    tm.timeout = RELAY_PLUSE_WD;
    tm.tickpara = 0;
    tm.tickfunc = nd_v8500_shut_pluse_driver;
    tm.tm_id = RELAY_TM;
    tm.stoped = true;
    ndv_timer_create(link, &tm);
    return true;
}

static inline uint8_t nd_v8500_relay_connect(struct ndv_time_link *link)
{
    nd_relay_on_pulse(1);
    ndv_timer_start_one(link, RELAY_TM, RELAY_PLUSE_WD);
    return true;
}

static inline uint8_t nd_v8500_relay_disconnect(struct ndv_time_link *link)
{
    nd_relay_off_pulse(1);
    ndv_timer_start_one(link, RELAY_TM, RELAY_PLUSE_WD);
    return true;
}

#endif
