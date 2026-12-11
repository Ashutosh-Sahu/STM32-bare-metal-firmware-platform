/**
 * @file    test_time_utils.c
 * @brief   Host tests: wraparound-safe elapsed-time helpers.
 */
#include <stdint.h>
#include "test_framework.h"
#include "time_utils.h"

void run_time_utils_tests(void);

static void test_elapsed_simple(void)
{
    TEST_ASSERT_EQ_U32(0U, time_elapsed_ms(100U, 100U));
    TEST_ASSERT_EQ_U32(250U, time_elapsed_ms(1250U, 1000U));
}

static void test_elapsed_across_wrap(void)
{
    /* 16 ms before the wrap to 16 ms after it = 32 ms. */
    TEST_ASSERT_EQ_U32(32U, time_elapsed_ms(0x00000010U, 0xFFFFFFF0U));
    TEST_ASSERT_EQ_U32(1U, time_elapsed_ms(0x00000000U, 0xFFFFFFFFU));
}

static void test_has_elapsed_boundary(void)
{
    TEST_ASSERT(!time_has_elapsed(1029U, 1000U, 30U));
    TEST_ASSERT(time_has_elapsed(1030U, 1000U, 30U));
    TEST_ASSERT(time_has_elapsed(5000U, 1000U, 30U));
}

static void test_has_elapsed_across_wrap(void)
{
    const uint32_t start = 0xFFFFFFF0U;
    TEST_ASSERT(!time_has_elapsed(0xFFFFFFFFU, start, 30U));   /* 15 ms */
    TEST_ASSERT(!time_has_elapsed(0x0000000DU, start, 30U));   /* 29 ms */
    TEST_ASSERT(time_has_elapsed(0x0000000EU, start, 30U));    /* 30 ms */
}

static void test_naive_compare_would_fail(void)
{
    /* Documents WHY the helper exists: a deadline computed as start+interval
     * wraps to a small number, so "now >= deadline" is true immediately. */
    const uint32_t start    = 0xFFFFFFF0U;
    const uint32_t deadline = start + 30U;            /* wraps to 0x0E */
    const uint32_t now      = 0xFFFFFFF1U;            /* only 1 ms later */
    TEST_ASSERT(now >= deadline);                     /* naive: wrongly "expired" */
    TEST_ASSERT(!time_has_elapsed(now, start, 30U));  /* helper: correct */
}

void run_time_utils_tests(void)
{
    printf("time_utils\n");
    RUN_TEST(test_elapsed_simple);
    RUN_TEST(test_elapsed_across_wrap);
    RUN_TEST(test_has_elapsed_boundary);
    RUN_TEST(test_has_elapsed_across_wrap);
    RUN_TEST(test_naive_compare_would_fail);
}
