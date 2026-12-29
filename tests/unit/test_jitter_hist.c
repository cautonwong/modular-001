#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "components/core/rt_timing/nd_jitter_hist.h"

static void test_init_zeroes_and_null_guards(void)
{
    nd_jitter_hist_t hist;
    memset(&hist, 0xA5, sizeof(hist));
    nd_jitter_hist_init(NULL);
    nd_jitter_hist_init(&hist);
    TEST_ASSERT_EQUAL_UINT32(0u, hist.samples);
    TEST_ASSERT_EQUAL_UINT32(0u, hist.min_us);
    TEST_ASSERT_EQUAL_UINT32(0u, hist.max_us);
    TEST_ASSERT_EQUAL_UINT32(0u, hist.over_budget_count);
    TEST_ASSERT_EQUAL_UINT32(0u, hist.budget_us);
    for (uint32_t index = 0u; index < ND_JITTER_HIST_BUCKETS; index++) {
        TEST_ASSERT_EQUAL_UINT32(0u, hist.bucket_counts[index]);
    }
    TEST_ASSERT_EQUAL_UINT32(52u, (uint32_t)sizeof(hist));
    nd_jitter_hist_record(NULL, 5u, 100u);
}

static void test_all_eight_bucket_boundaries(void)
{
    static const uint32_t samples[ND_JITTER_HIST_BUCKETS] = {
        10u, 25u, 50u, 100u, 200u, 500u, 1000u, 1001u
    };
    nd_jitter_hist_t hist;
    nd_jitter_hist_init(&hist);
    for (uint32_t index = 0u; index < ND_JITTER_HIST_BUCKETS; index++) {
        nd_jitter_hist_record(&hist, samples[index], 0u);
    }
    TEST_ASSERT_EQUAL_UINT32(ND_JITTER_HIST_BUCKETS, hist.samples);
    for (uint32_t index = 0u; index < ND_JITTER_HIST_BUCKETS; index++) {
        TEST_ASSERT_EQUAL_UINT32(1u, hist.bucket_counts[index]);
    }
    TEST_ASSERT_EQUAL_UINT32(10u, hist.min_us);
    TEST_ASSERT_EQUAL_UINT32(1001u, hist.max_us);
    TEST_ASSERT_EQUAL_UINT32(0u, hist.over_budget_count);

    /* One microsecond above each edge moves to the next bucket. */
    nd_jitter_hist_init(&hist);
    nd_jitter_hist_record(&hist, 11u, 0u);
    nd_jitter_hist_record(&hist, 26u, 0u);
    nd_jitter_hist_record(&hist, 51u, 0u);
    nd_jitter_hist_record(&hist, 101u, 0u);
    nd_jitter_hist_record(&hist, 201u, 0u);
    nd_jitter_hist_record(&hist, 501u, 0u);
    nd_jitter_hist_record(&hist, UINT32_MAX, 0u);
    TEST_ASSERT_EQUAL_UINT32(0u, hist.bucket_counts[0]);
    for (uint32_t index = 1u; index < ND_JITTER_HIST_BUCKETS; index++) {
        TEST_ASSERT_EQUAL_UINT32(1u, hist.bucket_counts[index]);
    }
    TEST_ASSERT_EQUAL_UINT32(11u, hist.min_us);
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, hist.max_us);

    nd_jitter_hist_init(&hist);
    nd_jitter_hist_record(&hist, 0u, 0u);
    TEST_ASSERT_EQUAL_UINT32(1u, hist.bucket_counts[0]);
    TEST_ASSERT_EQUAL_UINT32(0u, hist.min_us);
    TEST_ASSERT_EQUAL_UINT32(0u, hist.max_us);
}

static void test_over_budget_min_max_tracking(void)
{
    nd_jitter_hist_t hist;
    nd_jitter_hist_init(&hist);
    nd_jitter_hist_record(&hist, 3u, 100u);
    nd_jitter_hist_record(&hist, 1200u, 100u);
    nd_jitter_hist_record(&hist, 10u, 100u);
    TEST_ASSERT_EQUAL_UINT32(3u, hist.samples);
    TEST_ASSERT_EQUAL_UINT32(3u, hist.min_us);
    TEST_ASSERT_EQUAL_UINT32(1200u, hist.max_us);
    TEST_ASSERT_EQUAL_UINT32(1u, hist.over_budget_count);
    TEST_ASSERT_EQUAL_UINT32(100u, hist.budget_us);
    TEST_ASSERT_EQUAL_UINT32(2u, hist.bucket_counts[0]);
    TEST_ASSERT_EQUAL_UINT32(1u, hist.bucket_counts[7]);

    /* Equal to the budget is inside the budget; budget 0 disables the check. */
    nd_jitter_hist_init(&hist);
    nd_jitter_hist_record(&hist, 250u, 250u);
    nd_jitter_hist_record(&hist, 5000u, 0u);
    TEST_ASSERT_EQUAL_UINT32(0u, hist.over_budget_count);
    TEST_ASSERT_EQUAL_UINT32(5000u, hist.max_us);
}

static void test_dump_integer_text_and_truncation(void)
{
    nd_jitter_hist_t hist;
    nd_jitter_hist_init(&hist);
    nd_jitter_hist_record(&hist, 3u, 100u);
    nd_jitter_hist_record(&hist, 1200u, 100u);
    nd_jitter_hist_record(&hist, 10u, 100u);

    static const char expected[] =
        "jitter samples=3 min_us=3 max_us=1200 budget_us=100 over_budget=1 "
        "bins=2,0,0,0,0,0,0,1";
    char out[128];
    memset(out, 0x5A, sizeof(out));
    int32_t written = nd_jitter_hist_dump(&hist, out, (uint32_t)sizeof(out));
    TEST_ASSERT_EQUAL_INT32((int32_t)strlen(expected), written);
    TEST_ASSERT_EQUAL_STRING(expected, out);

    TEST_ASSERT_EQUAL_INT32(-1, nd_jitter_hist_dump(NULL, out, sizeof(out)));
    TEST_ASSERT_EQUAL_INT32(-1, nd_jitter_hist_dump(&hist, NULL, sizeof(out)));
    TEST_ASSERT_EQUAL_INT32(-1, nd_jitter_hist_dump(&hist, out, 0u));

    char small[8];
    memset(small, 0x5A, sizeof(small));
    int32_t truncated = nd_jitter_hist_dump(&hist, small, sizeof(small));
    TEST_ASSERT_EQUAL_INT32(written, truncated);
    TEST_ASSERT_EQUAL_CHAR('\0', small[sizeof(small) - 1u]);
    TEST_ASSERT_EQUAL_INT(0, strncmp(small, "jitter ", 7u));

    char exact[128];
    TEST_ASSERT_EQUAL_INT32(written, nd_jitter_hist_dump(
                                         &hist, exact,
                                         (uint32_t)written + 1u));
    TEST_ASSERT_EQUAL_STRING(expected, exact);
    TEST_ASSERT_EQUAL_CHAR('\0', exact[written]);

    nd_jitter_hist_t empty;
    nd_jitter_hist_init(&empty);
    char empty_text[128];
    TEST_ASSERT_EQUAL_INT32(
        (int32_t)strlen("jitter samples=0 min_us=0 max_us=0 budget_us=0 "
                        "over_budget=0 bins=0,0,0,0,0,0,0,0"),
        nd_jitter_hist_dump(&empty, empty_text, (uint32_t)sizeof(empty_text)));
    TEST_ASSERT_EQUAL_STRING("jitter samples=0 min_us=0 max_us=0 budget_us=0 "
                             "over_budget=0 bins=0,0,0,0,0,0,0,0",
                             empty_text);
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_zeroes_and_null_guards);
    RUN_TEST(test_all_eight_bucket_boundaries);
    RUN_TEST(test_over_budget_min_max_tracking);
    RUN_TEST(test_dump_integer_text_and_truncation);
    return UNITY_END();
}
