/* Contract tests for the ThreadX/Zephyr/RT-Thread glue: bounded idle wait,
 * create-then-grant-then-start order, and loader edge cases. The kernels are
 * mocked with the smallest surface the adapters call; the mocks mirror the
 * real API ordering the adapters depend on. */
#include "unity.h"

#include <setjmp.h>
#include <stdint.h>
#include <string.h>

#include "hfp_rtos_app.h"
#include "tests/platform/rtos/threadx/threadx_entry.h"
#include "tests/unit/rtos/rtthread/module_loader.h"
#include "tests/unit/rtos/threadx/module_loader.h"
#include "tests/unit/rtos/zephyr/module_loader.h"

/* --- Shared app stubs --- */
void tx_application_define(void *first_unused_memory);

nd_app_core_t *app_core_instance(void) { return NULL; }
void app_init(void) {}
void app_tick(void) {}
int app_poll_once(nd_app_core_t *core) { (void)core; return 0; }
uint32_t app_core_active_mask(const nd_app_core_t *core)
{
    (void)core;
    return 0u;
}
int app_core_rings_empty(const nd_app_core_t *core)
{
    (void)core;
    return 1;
}

/* --- ThreadX entry mocks --- */
static nd_threadx_storage_t tx_storage;
static void (*tx_entry)(ULONG);
static ULONG tx_wait_seen;
static UINT tx_create_status = 0u;
static jmp_buf tx_jump;

nd_threadx_storage_t *nd_threadx_storage(void) { return &tx_storage; }
UINT tx_semaphore_create(TX_SEMAPHORE *sem, CHAR *name, ULONG initial)
{
    (void)sem;
    (void)name;
    (void)initial;
    return 0u;
}
UINT tx_semaphore_get(TX_SEMAPHORE *sem, ULONG wait)
{
    (void)sem;
    tx_wait_seen = wait;
    return 0u;
}
UINT tx_thread_create(TX_THREAD *thread, CHAR *name, void (*entry)(ULONG),
                      ULONG arg, VOID *stack, ULONG bytes, UINT priority,
                      UINT preempt, ULONG slice, UINT start)
{
    (void)thread; (void)name; (void)arg; (void)stack; (void)bytes;
    (void)priority; (void)preempt; (void)slice; (void)start;
    if (tx_create_status == 0u) {
        tx_entry = entry;
    }
    return tx_create_status;
}
UINT tx_thread_sleep(ULONG ticks)
{
    (void)ticks;
    longjmp(tx_jump, 1);
    return 0u;
}
void tx_kernel_enter(VOID) {}

/* --- ThreadX module loader mocks --- */
static int txm_load_calls;
static int txm_unload_calls;
static int txm_fail_next;

UINT txm_module_load(TXM_MODULE *m, CHAR *n, VOID *img, ULONG ib, ULONG f,
                     VOID *p, ULONG sb, ULONG pr)
{
    (void)m; (void)n; (void)img; (void)ib; (void)f; (void)p; (void)sb;
    (void)pr;
    txm_load_calls++;
    if (txm_fail_next != 0) {
        txm_fail_next = 0;
        return 1u;
    }
    return 0u;
}
UINT txm_module_unload(TXM_MODULE *m) { (void)m; txm_unload_calls++; return 0u; }
int nd_mod_kernel_dispatch(ULONG call_id, VOID *param)
{
    (void)call_id; (void)param; return 0;
}

/* --- Zephyr mocks --- */
static int zephyr_create_calls;
static int zephyr_grant_calls;
static int zephyr_start_calls;
static k_thread_entry_t zephyr_pending_entry;
static void *zephyr_pending_arg;
static int zephyr_entry_granted = -1;

int llext_load(struct llext *e, const char *n,
               const struct llext_load_param *p)
{
    (void)e; (void)n; (void)p; return 0;
}
int llext_unload(struct llext *e) { (void)e; return 0; }
void k_thread_access_grant(struct k_thread *thread, ...)
{
    zephyr_grant_calls++;
    thread->granted = 1u;
}
void k_thread_abort(struct k_thread *thread) { thread->started = 0u; }
void k_thread_start(struct k_thread *thread)
{
    zephyr_start_calls++;
    thread->started = 1u;
    if (zephyr_pending_entry != NULL) {
        zephyr_pending_entry(zephyr_pending_arg, NULL, NULL);
    }
}
static void zephyr_entry(void *p1, void *p2, void *p3)
{
    nd_zephyr_module_t *module = p1;

    (void)p2; (void)p3;
    zephyr_entry_granted = (int)module->thread.granted;
}
k_tid_t k_thread_create(struct k_thread *thread, k_thread_stack_t *stack,
                        size_t stack_bytes, k_thread_entry_t entry,
                        void *p1, void *p2, void *p3, int priority,
                        unsigned int options, int delay)
{
    (void)stack; (void)stack_bytes; (void)priority;
    zephyr_create_calls++;
    TEST_ASSERT_EQUAL_INT(K_USER, (int)options);
    TEST_ASSERT_EQUAL_INT(K_FOREVER, delay); /* created suspended */
    memset(thread, 0, sizeof(*thread));
    zephyr_pending_entry = entry;
    zephyr_pending_arg = p1;
    if (delay == 0) {
        entry(p1, p2, p3);
    }
    return thread;
}

/* --- RT-Thread mocks --- */
struct rt_dlmodule { int id; int destroyed; };
static struct rt_dlmodule rt_modules[4];
static int rt_allocs;
static int rt_destroys;

struct rt_dlmodule *dlmodule_load(const char *path)
{
    (void)path;
    if (rt_allocs >= 4) {
        return NULL;
    }
    rt_modules[rt_allocs].id = rt_allocs + 1;
    rt_modules[rt_allocs].destroyed = 0;
    return &rt_modules[rt_allocs++];
}
int dlmodule_exec(struct rt_dlmodule *m, int argc, char **argv)
{
    (void)m; (void)argc; (void)argv; return 0;
}
void dlmodule_destroy(struct rt_dlmodule *m)
{
    if (m != NULL) {
        m->destroyed = 1;
        rt_destroys++;
    }
}

void setUp(void)
{
    tx_wait_seen = 0u;
    tx_create_status = 0u;
    tx_entry = NULL;
    txm_load_calls = 0;
    txm_unload_calls = 0;
    txm_fail_next = 0;
    zephyr_create_calls = 0;
    zephyr_grant_calls = 0;
    zephyr_start_calls = 0;
    zephyr_entry_granted = -1;
    zephyr_pending_entry = NULL;
    zephyr_pending_arg = NULL;
    rt_allocs = 0;
    rt_destroys = 0;
    memset(rt_modules, 0, sizeof(rt_modules));
}

void tearDown(void) {}

/* The idle poll must be a bounded tick wait; TX_WAIT_FOREVER would stop the
 * only polling task because nothing posts the semaphore. */
static void test_threadx_idle_wait_is_bounded(void)
{
    tx_application_define(NULL);
    TEST_ASSERT_NOT_NULL(tx_entry);
    if (setjmp(tx_jump) == 0) {
        tx_entry(0u);
        TEST_FAIL_MESSAGE("app_task did not sleep");
    }
    TEST_ASSERT_TRUE(tx_wait_seen > 0u);
    TEST_ASSERT_TRUE(tx_wait_seen <= 10u);
}

static void test_threadx_define_checks_create_errors(void)
{
    tx_create_status = 7u;
    tx_application_define(NULL);
    TEST_ASSERT_NULL(tx_entry); /* the thread was not published */
}

static void test_zephyr_start_creates_grants_then_starts(void)
{
    nd_zephyr_module_t module;
    unsigned char stack[64];

    memset(&module, 0, sizeof(module));
    TEST_ASSERT_EQUAL_INT(0, nd_zephyr_module_load(
                                 &module, "mod", (k_thread_stack_t *)stack,
                                 sizeof(stack)));
    TEST_ASSERT_EQUAL_INT(0, nd_zephyr_module_start(&module, zephyr_entry, 3));
    TEST_ASSERT_EQUAL_INT(1, zephyr_create_calls);
    TEST_ASSERT_EQUAL_INT(1, zephyr_grant_calls);
    TEST_ASSERT_EQUAL_INT(1, zephyr_start_calls);
    TEST_ASSERT_EQUAL_INT(1, zephyr_entry_granted);
}

static void test_zephyr_rejects_unloaded_or_empty_stack(void)
{
    nd_zephyr_module_t module;
    unsigned char stack[64];

    memset(&module, 0, sizeof(module));
    TEST_ASSERT_EQUAL_INT(-1, nd_zephyr_module_start(&module, zephyr_entry, 3));
    TEST_ASSERT_EQUAL_INT(-1, nd_zephyr_module_load(
                                 &module, "mod", (k_thread_stack_t *)stack,
                                 0u));
    TEST_ASSERT_EQUAL_INT(-1, nd_zephyr_module_load(
                                 &module, "mod", NULL, sizeof(stack)));
}

static void test_txm_loader_rejects_wrapping_ram_and_empty_stack(void)
{
    nd_txm_module_t module;
    unsigned char flash[64] = { 0 };
    unsigned char ram[64] = { 0 };
    void *image = flash + 8u;

    memset(&module, 0, sizeof(module));
    TEST_ASSERT_EQUAL_INT(-1, nd_txm_module_load(
        &module, "m", image, 8u, NULL, 16u, 3u, flash,
        sizeof(flash), (void *)(uintptr_t)(UINTPTR_MAX - 0x3Fu), 0x80u));
    TEST_ASSERT_EQUAL_INT(-1, nd_txm_module_load(
        &module, "m", image, 8u, NULL, 0u, 3u, flash,
        sizeof(flash), ram, sizeof(ram)));
    TEST_ASSERT_EQUAL_INT(0, txm_load_calls);
}

static void test_txm_fault_after_stop_or_failed_load_is_refused(void)
{
    nd_txm_module_t module;
    unsigned char flash[64] = { 0 };
    unsigned char ram[64] = { 0 };
    void *image = flash + 8u;

    memset(&module, 0, sizeof(module));
    txm_fail_next = 1;
    TEST_ASSERT_EQUAL_INT(-1, nd_txm_module_load(
        &module, "m", image, 8u, NULL, 16u, 3u, flash,
        sizeof(flash), ram, sizeof(ram)));
    TEST_ASSERT_EQUAL_INT(-1, nd_txm_module_fault(&module));
    TEST_ASSERT_EQUAL_INT(0, txm_unload_calls);

    TEST_ASSERT_EQUAL_INT(0, nd_txm_module_load(
        &module, "m", image, 8u, NULL, 16u, 3u, flash,
        sizeof(flash), ram, sizeof(ram)));
    TEST_ASSERT_EQUAL_INT(0, nd_txm_module_stop(&module));
    TEST_ASSERT_EQUAL_INT(-1, nd_txm_module_fault(&module));
}

static void test_rtthread_rejects_double_load_and_stop_clears_path(void)
{
    nd_rt_dlmodule_t module;

    memset(&module, 0, sizeof(module));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_dlmodule_load(&module, "a"));
    TEST_ASSERT_EQUAL_INT(-1, nd_rt_dlmodule_load(&module, "b"));
    TEST_ASSERT_EQUAL_INT(1, rt_allocs);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_dlmodule_stop(&module));
    TEST_ASSERT_EQUAL_INT(-1, nd_rt_dlmodule_fault(&module));
    TEST_ASSERT_EQUAL_INT(1, rt_destroys);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_threadx_idle_wait_is_bounded);
    RUN_TEST(test_threadx_define_checks_create_errors);
    RUN_TEST(test_zephyr_start_creates_grants_then_starts);
    RUN_TEST(test_zephyr_rejects_unloaded_or_empty_stack);
    RUN_TEST(test_txm_loader_rejects_wrapping_ram_and_empty_stack);
    RUN_TEST(test_txm_fault_after_stop_or_failed_load_is_refused);
    RUN_TEST(test_rtthread_rejects_double_load_and_stop_clears_path);
    return UNITY_END();
}
