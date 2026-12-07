#include <stdbool.h>
#include <stdint.h>

#include "cpu_surport.h"
#include "time_link.h"

/* Task-side mutations must not interleave with the SysTick handler. The
 * handler cannot be preempted by a task, so masking IRQs around the writers
 * is enough; the previous PRIMASK is restored for callbacks that run inside
 * the handler. */
#if defined(__arm__)
static uint32_t timer_irq_save(void)
{
    uint32_t primask;

    __asm__ volatile ("mrs %0, primask" : "=r" (primask) :: "memory");
    __asm__ volatile ("cpsid i" ::: "memory");
    return primask;
}

static void timer_irq_restore(uint32_t primask)
{
    __asm__ volatile ("msr primask, %0" :: "r" (primask) : "memory");
}
#else
static uint32_t timer_irq_save(void)
{
    return 0;
}

static void timer_irq_restore(uint32_t primask)
{
    (void)primask;
}
#endif


uint8_t ndv_timer_create(struct ndv_time_link *link,
                         struct tm_list_init_t *tm_init)
{
    uint32_t primask;

    if (link == NULL || tm_init == NULL) {
        return false;
    }
    if(tm_init->tm_id < TIME_OBJ_NUM)
    {
        primask = timer_irq_save();
        link->timers[tm_init->tm_id].tickfunc = tm_init->tickfunc;
        link->timers[tm_init->tm_id].tickpara = tm_init->tickpara;
        link->timers[tm_init->tm_id].timeout = tm_init->timeout;
        link->timers[tm_init->tm_id].dlyctr = tm_init->timeout;
        link->timers[tm_init->tm_id].stoped = tm_init->stoped;
        timer_irq_restore(primask);
        return true;
    }

    return false;
}


uint8_t ndv_timer_start(struct ndv_time_link *link, uint8_t timerid)
{
    uint32_t primask;

    if (link != NULL && timerid < TIME_OBJ_NUM)
    {
        primask = timer_irq_save();
        if(link->timers[timerid].tickfunc != 0)
        {
            link->timers[timerid].stoped = 0;
            link->timers[timerid].dlyctr = link->timers[timerid].timeout + 1;
            timer_irq_restore(primask);
            return true;
        }
        timer_irq_restore(primask);
    }
    return false;
}


uint8_t ndv_timer_stop(struct ndv_time_link *link, uint8_t timerid)
{
    uint32_t primask;

    if (link != NULL && timerid < TIME_OBJ_NUM)
    {
        primask = timer_irq_save();
        if(link->timers[timerid].tickfunc != 0)
        {
            link->timers[timerid].stoped = 1;
            timer_irq_restore(primask);
            return true;
        }
        timer_irq_restore(primask);
    }
    return false;
}


void ndv_timer_tick(void *para)
{
    struct ndv_time_link *link = para;
    uint8_t i;

    if (link == NULL) {
        return;
    }

    for(i=0;i<TIME_OBJ_NUM;i++)
    {
        if((link->timers[i].tickfunc == 0) || (link->timers[i].timeout == 0))
        {
           continue;
        }
        if (link->timers[i].stoped == 0)
        {
            link->timers[i].dlyctr--;

            if (link->timers[i].dlyctr == 0)
            {
                link->timers[i].dlyctr = link->timers[i].timeout;

                if (!link->timers[i].tickfunc(link->timers[i].tickpara))
                {
                    link->timers[i].stoped = 1;
                }
            }
        }
    }
}


uint8_t ndv_timer_start_one(struct ndv_time_link *link, uint8_t timerid,
                            uint32_t count)
{
    uint32_t primask;

    if (link != NULL && timerid < TIME_OBJ_NUM)
    {
        primask = timer_irq_save();
        if(link->timers[timerid].tickfunc != 0)
        {
            link->timers[timerid].stoped = 0;
            link->timers[timerid].timeout = count;
            link->timers[timerid].dlyctr = link->timers[timerid].timeout + 1;
            timer_irq_restore(primask);
            return true;
        }
        timer_irq_restore(primask);
    }
    return false;
}

void ndv_timer_reset(struct ndv_time_link *link)
{
    uint8_t i;
    uint32_t primask;

    if (link == NULL) {
        return;
    }
    primask = timer_irq_save();
    for(i=0;i<TIME_OBJ_NUM;i++)
    {
        link->timers[i].tickfunc = 0;
        link->timers[i].tickpara = 0;
        link->timers[i].timeout = 0;
        link->timers[i].dlyctr = 0;
        link->timers[i].stoped = 0;
    }
    timer_irq_restore(primask);
}

void ndv_timer_init(struct ndv_time_link *link)
{
    struct isr_reg_ctx_t IsrReg;

    if (link == NULL) {
        return;
    }
    ndv_timer_reset(link);
    IsrReg.IsrFunctionRegister = ndv_timer_tick;
    IsrReg.para = (void*)(link);
    Isr_handle_regsit((struct isr_reg_ctx_t*)&IsrReg , IRQ_SYSTICK);
    cm0_systick_init(1);
}

/** @} */
