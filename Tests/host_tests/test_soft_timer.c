/**
 * @file    test_soft_timer.c
 * @brief   Host tests: non-blocking software timers.
 */
#include <stdint.h>
#include "test_framework.h"
#include "soft_timer.h"

void run_soft_timer_tests(void);

static void test_one_shot_fires_once(void)
{
    soft_timer_t t;
    soft_timer_start(&t, 1000U, 100U, SOFT_TIMER_ONE_SHOT);
    TEST_ASSERT(!soft_timer_expired(&t, 1099U));
    TEST_ASSERT(soft_timer_expired(&t, 1100U));
    TEST_ASSERT(!soft_timer_is_running(&t));
    TEST_ASSERT(!soft_timer_expired(&t, 5000U));
}

static void test_periodic_no_drift(void)
{
    soft_timer_t t;
    soft_timer_start(&t, 0U, 100U, SOFT_TIMER_PERIODIC);

    /* Checked late each time (103, 205, ...) yet the schedule stays at
     * multiples of 100: lateness does not accumulate. */
    TEST_ASSERT(soft_timer_expired(&t, 103U));
    TEST_ASSERT_EQ_U32(100U, t.start_ms);
    TEST_ASSERT(!soft_timer_expired(&t, 199U));
    TEST_ASSERT(soft_timer_expired(&t, 205U));
    TEST_ASSERT_EQ_U32(200U, t.start_ms);
}

static void test_periodic_count_over_long_run(void)
{
    soft_timer_t t;
    uint32_t fired = 0U;
    soft_timer_start(&t, 0U, 125U, SOFT_TIMER_PERIODIC);
    for (uint32_t now = 1U; now <= 10000U; now++)       /* polled every 1 ms */
    {
        if (soft_timer_expired(&t, now)) { fired++; }
    }
    TEST_ASSERT_EQ_U32(80U, fired);                      /* 10 s / 125 ms */
}

static void test_periodic_resync_when_far_behind(void)
{
    soft_timer_t t;
    soft_timer_start(&t, 0U, 100U, SOFT_TIMER_PERIODIC);
    TEST_ASSERT(soft_timer_expired(&t, 1000U));          /* 10 periods late */
    TEST_ASSERT_EQ_U32(1000U, t.start_ms);               /* resynced, no burst */
    TEST_ASSERT(!soft_timer_expired(&t, 1001U));
}

static void test_periodic_across_wrap(void)
{
    soft_timer_t t;
    uint32_t fired = 0U;
    uint32_t now = 0xFFFFFF00U;                          /* 256 ms before wrap */
    soft_timer_start(&t, now, 100U, SOFT_TIMER_PERIODIC);
    for (uint32_t i = 0U; i < 1000U; i++)                /* runs through the wrap */
    {
        now++;
        if (soft_timer_expired(&t, now)) { fired++; }
    }
    TEST_ASSERT_EQ_U32(10U, fired);
}

static void test_stop_and_null(void)
{
    soft_timer_t t;
    soft_timer_start(&t, 0U, 10U, SOFT_TIMER_PERIODIC);
    soft_timer_stop(&t);
    TEST_ASSERT(!soft_timer_expired(&t, 1000U));
    soft_timer_start(0, 0U, 10U, SOFT_TIMER_PERIODIC);
    soft_timer_stop(0);
    TEST_ASSERT(!soft_timer_expired(0, 0U));
    TEST_ASSERT(!soft_timer_is_running(0));
}

static void test_zero_interval(void)
{
    soft_timer_t t;
    soft_timer_start(&t, 50U, 0U, SOFT_TIMER_PERIODIC);
    TEST_ASSERT(soft_timer_expired(&t, 50U));
    TEST_ASSERT(soft_timer_expired(&t, 51U));
}

void run_soft_timer_tests(void)
{
    printf("soft_timer\n");
    RUN_TEST(test_one_shot_fires_once);
    RUN_TEST(test_periodic_no_drift);
    RUN_TEST(test_periodic_count_over_long_run);
    RUN_TEST(test_periodic_resync_when_far_behind);
    RUN_TEST(test_periodic_across_wrap);
    RUN_TEST(test_stop_and_null);
    RUN_TEST(test_zero_interval);
}
