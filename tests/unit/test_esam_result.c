#include "unity.h"

#include "domain/security/esam_result.h"

void setUp(void) {}
void tearDown(void) {}

static void test_esam_status_must_be_ok(void)
{
    TEST_ASSERT_EQUAL_INT(ND_ESAM_RESULT_OK,
                          nd_esam_result(0x9000, 0, 1, 0));
    TEST_ASSERT_EQUAL_INT(ND_ESAM_RESULT_FAIL,
                          nd_esam_result(0x6A80, 0, 1, 0));
}

static void test_type_zero_ignores_mac(void)
{
    TEST_ASSERT_EQUAL_INT(ND_ESAM_RESULT_OK,
                          nd_esam_result(0x9000, 0, 0, 1));
}

static void test_type_one_can_enforce_or_skip_mac(void)
{
    TEST_ASSERT_EQUAL_INT(ND_ESAM_RESULT_OK,
                          nd_esam_result(0x9000, 1, 1, 1));
    TEST_ASSERT_EQUAL_INT(ND_ESAM_RESULT_FAIL,
                          nd_esam_result(0x9000, 1, 0, 1));
    TEST_ASSERT_EQUAL_INT(ND_ESAM_RESULT_OK,
                          nd_esam_result(0x9000, 1, 0, 0));
}

static void test_unknown_verification_type_fails(void)
{
    TEST_ASSERT_EQUAL_INT(ND_ESAM_RESULT_FAIL,
                          nd_esam_result(0x9000, 2, 0, 0));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_esam_status_must_be_ok);
    RUN_TEST(test_type_zero_ignores_mac);
    RUN_TEST(test_type_one_can_enforce_or_skip_mac);
    RUN_TEST(test_unknown_verification_type_fails);
    return UNITY_END();
}
