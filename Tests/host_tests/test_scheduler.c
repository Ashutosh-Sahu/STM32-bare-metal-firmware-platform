/**
 * @file    test_scheduler.c
 * @brief   Host tests: cooperative scheduler (timing, order, stats, wrap).
 */
#include <stdint.h>
#include <string.h>
#include "test_framework.h"
#include "scheduler.h"

void run_scheduler_tests(void);

/* ---- fakes ----------------------------------------------------------- */

static uint32_t s_fake_us;          /* simulated microsecond clock */
static uint32_t s_exec_cost_us;     /* how long each fake task "runs" */
static char     s_trace[64];        /* order in which tasks ran */
static uint32_t s_trace_len;

static uint32_t fake_clock_us(void) { return s_fake_us; }

static void trace(char c)
{
    if (s_trace_len < sizeof(s_trace) - 1U) { s_trace[s_trace_len++] = c; s_trace[s_trace_len] = '\0'; }
    s_fake_us += s_exec_cost_us;
}
static void task_a(uint32_t now) { (void)now; trace('A'); }
static void task_b(uint32_t now) { (void)now; trace('B'); }
static void task_c(uint32_t now) { (void)now; trace('C'); }

static void reset_fakes(void)
{
    s_fake_us = 0U; s_exec_cost_us = 0U; s_trace_len = 0U; s_trace[0] = '\0';
}

/* Call sched_run once per ms from t0 to t1 inclusive. Returns total runs. */
static uint32_t run_ms(sched_t *s, uint32_t t0, uint32_t t1)
{
    uint32_t n = 0U;
    for (uint32_t t = t0; ; t++)
    {
        n += sched_run(s, t);
        if (t == t1) { break; }
    }
    return n;
}

/* ---- tests ----------------------------------------------------------- */

static void test_add_and_limits(void)
{
    sched_t s;
    uint32_t id = 99U;
    reset_fakes();
    TEST_ASSERT_EQ_U32(FW_OK, sched_init(&s, fake_clock_us));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, sched_add(&s, "x", 0, 10U, 0U, true, 0U, &id));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, sched_add(&s, 0, task_a, 10U, 0U, true, 0U, &id));
    for (uint32_t i = 0U; i < SCHED_MAX_TASKS; i++)
    {
        TEST_ASSERT_EQ_U32(FW_OK, sched_add(&s, "t", task_a, 10U, 0U, true, 0U, &id));
        TEST_ASSERT_EQ_U32(i, id);
    }
    TEST_ASSERT_EQ_U32(FW_ERR_BUSY, sched_add(&s, "t", task_a, 10U, 0U, true, 0U, &id));
    TEST_ASSERT(sched_get(&s, SCHED_MAX_TASKS) == 0);
}

static void test_period_and_first_delay(void)
{
    sched_t s;
    reset_fakes();
    (void)sched_init(&s, fake_clock_us);
    (void)sched_add(&s, "a", task_a, 10U, 0U, true, 1000U, 0);    /* due now   */
    (void)sched_add(&s, "b", task_b, 10U, 5U, true, 1000U, 0);    /* due +5 ms */

    TEST_ASSERT_EQ_U32(1U, sched_run(&s, 1000U));
    TEST_ASSERT(strcmp(s_trace, "A") == 0);
    TEST_ASSERT_EQ_U32(0U, sched_run(&s, 1004U));
    TEST_ASSERT_EQ_U32(1U, sched_run(&s, 1005U));                  /* B */
    TEST_ASSERT_EQ_U32(1U, sched_run(&s, 1010U));                  /* A */
    TEST_ASSERT(strcmp(s_trace, "ABA") == 0);

    /* 10 s polled every ms: exactly 1000 runs each, no drift. */
    reset_fakes();
    (void)sched_init(&s, fake_clock_us);
    (void)sched_add(&s, "a", task_a, 10U, 10U, true, 0U, 0);
    TEST_ASSERT_EQ_U32(1000U, run_ms(&s, 1U, 10000U));
    TEST_ASSERT_EQ_U32(0U, sched_get(&s, 0U)->late_count);
}

static void test_table_order_is_priority(void)
{
    sched_t s;
    reset_fakes();
    (void)sched_init(&s, fake_clock_us);
    (void)sched_add(&s, "c", task_c, 5U, 0U, true, 0U, 0);
    (void)sched_add(&s, "a", task_a, 5U, 0U, true, 0U, 0);
    (void)sched_add(&s, "b", task_b, 5U, 0U, true, 0U, 0);
    TEST_ASSERT_EQ_U32(3U, sched_run(&s, 0U));
    TEST_ASSERT(strcmp(s_trace, "CAB") == 0);
}

static void test_period_zero_runs_every_pass(void)
{
    sched_t s;
    reset_fakes();
    (void)sched_init(&s, fake_clock_us);
    (void)sched_add(&s, "a", task_a, 0U, 0U, true, 0U, 0);
    (void)sched_run(&s, 0U);
    (void)sched_run(&s, 0U);                                       /* same ms */
    (void)sched_run(&s, 1U);
    TEST_ASSERT_EQ_U32(3U, sched_get(&s, 0U)->run_count);
    TEST_ASSERT_EQ_U32(0U, sched_get(&s, 0U)->late_count);
    TEST_ASSERT_EQ_U32(0U, sched_get(&s, 0U)->max_lateness_ms);
}

static void test_enable_disable(void)
{
    sched_t s;
    reset_fakes();
    (void)sched_init(&s, fake_clock_us);
    (void)sched_add(&s, "a", task_a, 10U, 0U, false, 0U, 0);       /* starts disabled */
    TEST_ASSERT_EQ_U32(0U, run_ms(&s, 0U, 100U));
    TEST_ASSERT_EQ_U32(FW_OK, sched_set_enabled(&s, 0U, true, 100U));
    TEST_ASSERT_EQ_U32(0U, sched_run(&s, 105U));                   /* one period from enable */
    TEST_ASSERT_EQ_U32(1U, sched_run(&s, 110U));
    TEST_ASSERT_EQ_U32(FW_OK, sched_set_enabled(&s, 0U, false, 110U));
    TEST_ASSERT_EQ_U32(0U, run_ms(&s, 111U, 300U));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, sched_set_enabled(&s, 5U, true, 0U));
}

static void test_late_start_and_resync(void)
{
    sched_t s;
    const sched_task_t *t;
    reset_fakes();
    (void)sched_init(&s, fake_clock_us);
    (void)sched_add(&s, "a", task_a, 10U, 10U, true, 0U, 0);

    TEST_ASSERT_EQ_U32(1U, sched_run(&s, 13U));                    /* 3 ms late: OK */
    t = sched_get(&s, 0U);
    TEST_ASSERT_EQ_U32(3U, t->max_lateness_ms);
    TEST_ASSERT_EQ_U32(0U, t->late_count);
    TEST_ASSERT_EQ_U32(1U, sched_run(&s, 20U));                    /* still on the 10 ms grid */

    TEST_ASSERT_EQ_U32(1U, sched_run(&s, 75U));                    /* main loop blocked 45 ms */
    TEST_ASSERT_EQ_U32(1U, t->late_count);
    TEST_ASSERT_EQ_U32(45U, t->max_lateness_ms);
    TEST_ASSERT_EQ_U32(0U, sched_run(&s, 76U));                    /* no catch-up burst */
    TEST_ASSERT_EQ_U32(1U, sched_run(&s, 85U));                    /* resynced to 75 */
}

static void test_wraparound(void)
{
    sched_t s;
    reset_fakes();
    (void)sched_init(&s, fake_clock_us);
    const uint32_t t0 = 0xFFFFFF00U;                               /* 256 ms before wrap */
    (void)sched_add(&s, "a", task_a, 10U, 10U, true, t0, 0);
    TEST_ASSERT_EQ_U32(100U, run_ms(&s, t0 + 1U, t0 + 1000U));     /* crosses 2^32 */
    TEST_ASSERT_EQ_U32(0U, sched_get(&s, 0U)->late_count);
    TEST_ASSERT_EQ_U32(0U, sched_get(&s, 0U)->max_lateness_ms);
}

static void test_exec_time_and_load(void)
{
    sched_t s;
    const sched_task_t *t;
    reset_fakes();
    (void)sched_init(&s, fake_clock_us);
    (void)sched_add(&s, "a", task_a, 10U, 0U, true, 0U, 0);

    /* Each run costs 250 us; the 'wall clock' advances 1000 us per ms. */
    s_exec_cost_us = 250U;
    for (uint32_t ms = 0U; ms <= 2000U; ms++)
    {
        s_fake_us = ms * 1000U;         /* wall clock at the start of this ms */
        (void)sched_run(&s, ms);        /* a due task adds 250 us */
    }
    t = sched_get(&s, 0U);
    TEST_ASSERT_EQ_U32(250U, t->last_exec_us);
    TEST_ASSERT_EQ_U32(250U, t->max_exec_us);
    /* 250 us every 10 ms = 2.5 % load. */
    TEST_ASSERT(sched_load_permille(&s) >= 24U && sched_load_permille(&s) <= 26U);
    TEST_ASSERT(sched_peak_load_permille(&s) >= 24U);

    sched_reset_stats(&s);
    TEST_ASSERT_EQ_U32(0U, t->run_count);
    TEST_ASSERT_EQ_U32(0U, t->max_exec_us);
    TEST_ASSERT_EQ_U32(0U, sched_load_permille(&s));
}

static void test_find_and_set_period(void)
{
    sched_t s;
    uint32_t id = 0U;
    reset_fakes();
    (void)sched_init(&s, fake_clock_us);
    (void)sched_add(&s, "led", task_a, 10U, 0U, true, 0U, 0);
    (void)sched_add(&s, "cli", task_b, 0U, 0U, true, 0U, 0);
    TEST_ASSERT_EQ_U32(FW_OK, sched_find(&s, "cli", &id));
    TEST_ASSERT_EQ_U32(1U, id);
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, sched_find(&s, "nope", &id));
    TEST_ASSERT_EQ_U32(FW_OK, sched_set_period(&s, 0U, 100U, 50U));
    TEST_ASSERT_EQ_U32(1U, sched_run(&s, 149U));                   /* only cli (period 0) */
    TEST_ASSERT_EQ_U32(2U, sched_run(&s, 150U));                   /* led due 100 ms after 50 */
}

static void test_no_clock_is_safe(void)
{
    sched_t s;
    reset_fakes();
    (void)sched_init(&s, 0);                                       /* no us clock */
    (void)sched_add(&s, "a", task_a, 1U, 0U, true, 0U, 0);
    TEST_ASSERT_EQ_U32(1U, sched_run(&s, 0U));
    TEST_ASSERT_EQ_U32(0U, sched_get(&s, 0U)->last_exec_us);
    TEST_ASSERT_EQ_U32(0U, sched_load_permille(&s));
}

void run_scheduler_tests(void)
{
    printf("scheduler\n");
    RUN_TEST(test_add_and_limits);
    RUN_TEST(test_period_and_first_delay);
    RUN_TEST(test_table_order_is_priority);
    RUN_TEST(test_period_zero_runs_every_pass);
    RUN_TEST(test_enable_disable);
    RUN_TEST(test_late_start_and_resync);
    RUN_TEST(test_wraparound);
    RUN_TEST(test_exec_time_and_load);
    RUN_TEST(test_find_and_set_period);
    RUN_TEST(test_no_clock_is_safe);
}
