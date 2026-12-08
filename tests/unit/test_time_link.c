#include "unity.h"

#include <string.h>

#include "cpu_surport.h"
#include "time_link.h"

static struct ndv_time_link link;
static int calls;
static uint32_t last_para;

static uint8_t tick_repeat(void *para)
{
    calls++;
    last_para = (uint32_t)(uintptr_t)para;
    return 1;
}

static uint8_t tick_once(void *para)
{
    calls++;
    last_para = (uint32_t)(uintptr_t)para;
    return 0;
}

uint8_t Isr_handle_regsit(struct isr_reg_ctx_t *ctx, uint8_t irq)
{
    (void)ctx;
    (void)irq;
    return 0;
}

void cm0_systick_init(uint8_t cmd)
{
    (void)cmd;
}

void setUp(void)
{
    ndv_timer_reset(&link);
    calls = 0;
    last_para = 0;
}

void tearDown(void)
{
}

static void test_out_of_range_ids_are_rejected(void)
{
    struct tm_list_init_t cfg = { 0 };
    uint8_t too_big = TIME_OBJ_NUM;

    cfg.tm_id = too_big;
    cfg.tickfunc = tick_repeat;
    TEST_ASSERT_EQUAL_UINT8(0, ndv_timer_create(&link, &cfg));
    TEST_ASSERT_EQUAL_UINT8(0, ndv_timer_start(&link, too_big));
    TEST_ASSERT_EQUAL_UINT8(0, ndv_timer_stop(&link, too_big));
    TEST_ASSERT_EQUAL_UINT8(0, ndv_timer_start_one(&link, too_big, 1));
}

static void test_timer_calls_callback_after_timeout_and_reloads(void)
{
    struct tm_list_init_t cfg = { 0 };

    cfg.tm_id = RS4851_TM;
    cfg.tickfunc = tick_repeat;
    cfg.tickpara = (void *)(uintptr_t)0x1234;
    cfg.timeout = 2;
    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_create(&link, &cfg));
    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_start(&link, RS4851_TM));

    ndv_timer_tick(&link);
    ndv_timer_tick(&link);
    TEST_ASSERT_EQUAL_INT(0, calls);
    ndv_timer_tick(&link);
    TEST_ASSERT_EQUAL_INT(1, calls);
    TEST_ASSERT_EQUAL_UINT32(0x1234, last_para);

    ndv_timer_tick(&link);
    ndv_timer_tick(&link);
    TEST_ASSERT_EQUAL_INT(2, calls);
}

static void test_zero_return_stops_the_timer(void)
{
    struct tm_list_init_t cfg = { 0 };

    cfg.tm_id = MODULE_TM;
    cfg.tickfunc = tick_once;
    cfg.timeout = 1;
    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_create(&link, &cfg));
    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_start(&link, MODULE_TM));

    ndv_timer_tick(&link);
    ndv_timer_tick(&link);
    TEST_ASSERT_EQUAL_INT(1, calls);
}

static void test_stop_keeps_counter_and_start_resumes(void)
{
    struct tm_list_init_t cfg = { 0 };

    cfg.tm_id = IR_TM;
    cfg.tickfunc = tick_repeat;
    cfg.timeout = 1;
    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_create(&link, &cfg));
    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_start(&link, IR_TM));

    ndv_timer_tick(&link);
    ndv_timer_tick(&link);
    TEST_ASSERT_EQUAL_INT(1, calls);
    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_stop(&link, IR_TM));
    ndv_timer_tick(&link);
    TEST_ASSERT_EQUAL_INT(1, calls);
    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_start(&link, IR_TM));
    ndv_timer_tick(&link);
    ndv_timer_tick(&link);
    TEST_ASSERT_EQUAL_INT(2, calls);
}

static void test_start_one_replaces_timeout(void)
{
    struct tm_list_init_t cfg = { 0 };

    cfg.tm_id = RELAY_TM;
    cfg.tickfunc = tick_repeat;
    cfg.timeout = 5;
    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_create(&link, &cfg));
    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_start_one(&link, RELAY_TM, 1));

    ndv_timer_tick(&link);
    ndv_timer_tick(&link);
    TEST_ASSERT_EQUAL_INT(1, calls);

    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_start_one(&link, RELAY_TM, 3));
    ndv_timer_tick(&link);
    ndv_timer_tick(&link);
    ndv_timer_tick(&link);
    TEST_ASSERT_EQUAL_INT(1, calls);
    ndv_timer_tick(&link);
    TEST_ASSERT_EQUAL_INT(2, calls);
}

static void test_reset_clears_created_timer(void)
{
    struct tm_list_init_t cfg = { 0 };

    cfg.tm_id = SYS_HOOK_TM;
    cfg.tickfunc = tick_repeat;
    cfg.timeout = 1;
    TEST_ASSERT_EQUAL_UINT8(1, ndv_timer_create(&link, &cfg));
    ndv_timer_reset(&link);
    TEST_ASSERT_EQUAL_UINT8(0, ndv_timer_start(&link, SYS_HOOK_TM));
    ndv_timer_tick(&link);
    TEST_ASSERT_EQUAL_INT(0, calls);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_out_of_range_ids_are_rejected);
    RUN_TEST(test_timer_calls_callback_after_timeout_and_reloads);
    RUN_TEST(test_zero_return_stops_the_timer);
    RUN_TEST(test_stop_keeps_counter_and_start_resumes);
    RUN_TEST(test_start_one_replaces_timeout);
    RUN_TEST(test_reset_clears_created_timer);
    return UNITY_END();
}
