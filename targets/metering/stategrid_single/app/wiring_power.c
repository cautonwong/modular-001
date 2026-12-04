#include "wiring_stategrid.h"

void csstack_base_init(void)
{
#ifdef ND_FIRMWARE_SIM
    return;
#else
    uint8_t *p = (uint8_t *)&CSTACK$$Base;

    char *stack_check = "stack overflow\n";

    ndv_memcopy(p,stack_check,15);
#endif
}

int stategrid_wiring_power_init(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    (void)instance;
    stategrid_context_init(ctx);
    app_core_init(&ctx->core);
    ctx->display_data = nd_display_data_port();
    ctx->freeze_data = nd_freeze_data_port();



    csstack_base_init();

    //初始化时间
    ctx->ms = 0;
    /*struct tm time =
    {
        .tm_year = 2021 - 1900,  
        .tm_mon = 3,                     
        .tm_mday = 30,
        .tm_hour = 23,
        .tm_min = 59,
        .tm_sec = 57
    };
    memcpy(&ctx->time, &time, sizeof(struct tm));*/
    read_mcu_rtc(0x00, &ctx->time);
    ctx->reset_flag = 0x5A;
    ctx->need_data_recovery = 0x5A;
    return 0;
}
