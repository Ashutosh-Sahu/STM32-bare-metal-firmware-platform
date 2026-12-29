/**
 * @file    test_scheduler.c
 * @brief   Host tests: cooperative scheduler (timing, order, enable, wrap).
 *
 * The "time" is just a number passed to sched_run(), so a test can jump
 * to any millisecond, including just before the 32-bit counter wraps.
 */
#include <stdint.h>
#include <string.h>
#include "test_framework.h"
#include "scheduler.h"

void run_scheduler_tests(void);

/* Each fake task adds its letter to s_trace, to check which ran and in
 * which order. */
static char     s_trace[64];
static uint32_t s_trace_len;

static void trace(char c)
{
    if (s_trace_len < sizeof(s_trace) - 1U)
    {
        s_trace[s_trace_len++] = c;
        s_trace[s_trace_len] = '\0';
    }
}
static void task_a(uint32_t now) { (void)now; trace('A'); }
static void task_b(uint32_t now) { (void)now; trace('B'); }

static void reset_trace(void)
{
    s_trace_len = 0U;
    s_trace[0] = '\0';
}

/* Call sched_run() once per ms, from t0 to t1 inclusive. */
static uint32_t run_ms(uint32_t t0, uint32_t t1)
{
    uint32_t ran = 0U;
    for (uint32_t t = t0; ; t++)
    {
        ran += sched_run(t);
        if (t == t1) { break; }
    }
    return ran;
}

static void test_add_checks_arguments_and_size(void)
{
    sched_init();
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, sched_add("x", 0, 10U, 0U));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, sched_add(0, task_a, 10U, 0U));
    for (uint32_t i = 0U; i < SCHED_MAX_TASKS; i++)
    {
        TEST_ASSERT_EQ_U32(FW_OK, sched_add("t", task_a, 10U, 0U));
    }
    TEST_ASSERT_EQ_U32(FW_ERR_BUSY, sched_add("t", task_a, 10U, 0U));   /* table full */
    TEST_ASSERT_EQ_U32(SCHED_MAX_TASKS, sched_count());
    TEST_ASSERT(sched_get(SCHED_MAX_TASKS) == 0);
}

static void test_runs_once_per_period(void)
{
    sched_init();
    reset_trace();
    TEST_ASSERT_EQ_U32(FW_OK, sched_add("a", task_a, 10U, 0U));

    TEST_ASSERT_EQ_U32(0U, run_ms(0U, 9U));         /* not due before 10 ms */
    TEST_ASSERT_EQ_U32(1U, sched_run(10U));
    TEST_ASSERT_EQ_U32(9U, run_ms(11U, 100U));      /* 20, 30, ... 100 */
    TEST_ASSERT_EQ_U32(10U, sched_get(0U)->run_count);
}

static void test_table_order_is_priority(void)
{
    sched_init();
    reset_trace();
    (void)sched_add("a", task_a, 5U, 0U);
    (void)sched_add("b", task_b, 5U, 0U);
    (void)run_ms(0U, 10U);
    TEST_ASSERT(strcmp(s_trace, "ABAB") == 0);      /* A always before B */
}

static void test_different_periods(void)
{
    sched_init();
    reset_trace();
    (void)sched_add("a", task_a, 2U, 0U);
    (void)sched_add("b", task_b, 5U, 0U);
    (void)run_ms(1U, 10U);
    TEST_ASSERT_EQ_U32(5U, sched_get(0U)->run_count);   /* 2,4,6,8,10 */
    TEST_ASSERT_EQ_U32(2U, sched_get(1U)->run_count);   /* 5,10       */
}

static void test_disable_and_enable(void)
{
    sched_init();
    reset_trace();
    (void)sched_add("a", task_a, 10U, 0U);

    TEST_ASSERT_EQ_U32(FW_OK, sched_set_enabled(0U, false, 0U));
    TEST_ASSERT_EQ_U32(0U, run_ms(0U, 100U));       /* disabled: never runs */

    TEST_ASSERT_EQ_U32(FW_OK, sched_set_enabled(0U, true, 100U));
    TEST_ASSERT_EQ_U32(0U, run_ms(101U, 109U));     /* period restarts at 100 */
    TEST_ASSERT_EQ_U32(1U, sched_run(110U));

    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, sched_set_enabled(5U, true, 0U));  /* no such task */
}

static void test_late_call_runs_once(void)
{
    sched_init();
    reset_trace();
    (void)sched_add("a", task_a, 10U, 0U);
    /* The main loop was busy for 55 ms: the task runs once, not 5 times. */
    TEST_ASSERT_EQ_U32(1U, sched_run(55U));
    TEST_ASSERT_EQ_U32(0U, run_ms(56U, 64U));
    TEST_ASSERT_EQ_U32(1U, sched_run(65U));
}

static void test_counter_wrap(void)
{
    /* Start 5 ms before the 32-bit millisecond counter wraps to 0. */
    const uint32_t start = UINT32_MAX - 4U;
    sched_init();
    reset_trace();
    (void)sched_add("a", task_a, 10U, start);

    TEST_ASSERT_EQ_U32(0U, run_ms(start, 4U));      /* wraps past 0: still waiting */
    TEST_ASSERT_EQ_U32(1U, sched_run(5U));          /* exactly 10 ms after start */
    TEST_ASSERT_EQ_U32(1U, sched_get(0U)->run_count);
}

void run_scheduler_tests(void)
{
    printf("scheduler\n");
    RUN_TEST(test_add_checks_arguments_and_size);
    RUN_TEST(test_runs_once_per_period);
    RUN_TEST(test_table_order_is_priority);
    RUN_TEST(test_different_periods);
    RUN_TEST(test_disable_and_enable);
    RUN_TEST(test_late_call_runs_once);
    RUN_TEST(test_counter_wrap);
}
