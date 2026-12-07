/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _TIME_LINK_H
#define _TIME_LINK_H

#include <stdint.h>




enum tick_time_id_t
{
    SYS_HOOK_TM = 0,
    RS4851_TM,
    MODULE_TM,
    IR_TM,
    RELAY_TM,
    METER_COVER_TM,
    MULTIFUNCTION_PORT,
    TIME_OBJ_NUM,
};

struct tm_list_init_t
{
    uint32_t timeout;
    void *tickpara;
    uint8_t (*tickfunc)(void *);
    uint8_t tm_id;
    uint8_t stoped;
};

struct tick_timer_list_t
{
    uint8_t (*tickfunc)(void *);
    void                 *tickpara;
    uint32_t             timeout;
    uint32_t             dlyctr;
    uint8_t                stoped;
};

/* Caller-owned timer table. The SysTick ISR receives it as its parameter, so
 * no timer state lives in a writable global. */
struct ndv_time_link {
    struct tick_timer_list_t timers[TIME_OBJ_NUM];
};

uint8_t ndv_timer_create(struct ndv_time_link *link,
                         struct tm_list_init_t *tm_init);

uint8_t ndv_timer_start(struct ndv_time_link *link, uint8_t timerid);

uint8_t ndv_timer_stop(struct ndv_time_link *link, uint8_t timerid);

void ndv_timer_tick(void *para);
void ndv_timer_reset(struct ndv_time_link *link);

uint8_t ndv_timer_start_one(struct ndv_time_link *link, uint8_t timerid,
                            uint32_t count);

void ndv_timer_init(struct ndv_time_link *link);

#endif
