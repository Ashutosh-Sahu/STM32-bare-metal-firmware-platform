/**
 * @file    test_timer_calc.c
 * @brief   Host tests: 16-bit timer PSC/ARR calculation.
 */
#include <stdint.h>
#include "test_framework.h"
#include "timer_calc.h"

#define F_48MHZ 48000000UL

void run_timer_calc_tests(void);

/* Period implied by a result, in timer ticks. */
static uint64_t ticks_of(const timer_calc_result_t *r)
{
    return ((uint64_t)r->psc + 1U) * ((uint64_t)r->arr + 1U);
}

static void test_500ms_at_48mhz(void)
{
    timer_calc_result_t r;
    TEST_ASSERT_EQ_U32(FW_OK, timer_calc_period(F_48MHZ, 500000U, &r));
    TEST_ASSERT(ticks_of(&r) == 24000000ULL);       /* 0.5 s * 48 MHz */
    TEST_ASSERT_EQ_U32(500000U, r.actual_period_us);
    TEST_ASSERT_EQ_U32(1U, r.exact);
}

static void test_1ms_uses_no_prescaler(void)
{
    timer_calc_result_t r;
    TEST_ASSERT_EQ_U32(FW_OK, timer_calc_period(F_48MHZ, 1000U, &r));
    TEST_ASSERT_EQ_U32(0U, r.psc);                  /* 48000 ticks fit in ARR */
    TEST_ASSERT_EQ_U32(47999U, r.arr);
    TEST_ASSERT_EQ_U32(1000U, r.actual_period_us);
}

static void test_boundary_65536_ticks(void)
{
    /* 65536 ticks is the most a PSC of 0 can do. At 1 MHz -> 65536 us. */
    timer_calc_result_t r;
    TEST_ASSERT_EQ_U32(FW_OK, timer_calc_period(1000000UL, 65536U, &r));
    TEST_ASSERT_EQ_U32(0U, r.psc);
    TEST_ASSERT_EQ_U32(65535U, r.arr);

    TEST_ASSERT_EQ_U32(FW_OK, timer_calc_period(1000000UL, 65537U, &r));
    TEST_ASSERT_EQ_U32(1U, r.psc);                  /* now needs a prescaler */
}

static void test_registers_always_16_bit(void)
{
    static const uint32_t periods_us[] = { 2U, 7U, 999U, 12345U, 1000000U, 33333333U, 89000000U };
    for (unsigned i = 0; i < sizeof(periods_us) / sizeof(periods_us[0]); i++)
    {
        timer_calc_result_t r;
        TEST_ASSERT_EQ_U32(FW_OK, timer_calc_period(F_48MHZ, periods_us[i], &r));
        TEST_ASSERT(r.actual_period_us <= periods_us[i]);
        /* Rounding error is less than one prescaled tick. */
        const uint64_t want = (uint64_t)F_48MHZ * periods_us[i] / 1000000ULL;
        TEST_ASSERT(want - ticks_of(&r) < (uint64_t)r.psc + 1U);
    }
}

static void test_exact_divider_preferred(void)
{
    timer_calc_result_t r;
    /* 1.5 s = 72,000,000 ticks. The minimum divider (1099) does not split
     * it exactly, but 1125 does -> exact period, zero drift. */
    TEST_ASSERT_EQ_U32(FW_OK, timer_calc_period(F_48MHZ, 1500000U, &r));
    TEST_ASSERT_EQ_U32(1U, r.exact);
    TEST_ASSERT(ticks_of(&r) == 72000000ULL);
    TEST_ASSERT_EQ_U32(1500000U, r.actual_period_us);
}

static void test_inexact_period_reported(void)
{
    timer_calc_result_t r;
    /* 1,000,003 us is prime, so 48 MHz * T = 48 * p has no divider that
     * fits both registers: the best rounding is used and flagged. */
    TEST_ASSERT_EQ_U32(FW_OK, timer_calc_period(F_48MHZ, 1000003U, &r));
    TEST_ASSERT_EQ_U32(0U, r.exact);
    TEST_ASSERT(r.actual_period_us <= 1000003U);
    /* Error is under one prescaled tick: (PSC+1) / 48 MHz. */
    const uint32_t tick_us = ((uint32_t)r.psc + 1U) / 48U + 1U;
    TEST_ASSERT(1000003U - r.actual_period_us <= tick_us);
}

static void test_rejects_out_of_range(void)
{
    timer_calc_result_t r;
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, timer_calc_period(F_48MHZ, 0U, &r));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, timer_calc_period(0U, 1000U, &r));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, timer_calc_period(F_48MHZ, 1000U, 0));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, timer_calc_period(1000000UL, 1U, &r));      /* 1 tick */
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, timer_calc_period(F_48MHZ, 90000000U, &r)); /* > 89.47 s */
}

static void test_frequency_1khz(void)
{
    timer_calc_result_t r;
    TEST_ASSERT_EQ_U32(FW_OK, timer_calc_frequency(F_48MHZ, 1000U, &r));
    TEST_ASSERT_EQ_U32(0U, r.psc);
    TEST_ASSERT_EQ_U32(47999U, r.arr);              /* 48000 duty steps */
    TEST_ASSERT_EQ_U32(1U, r.exact);
    TEST_ASSERT_EQ_U32(1000000U, timer_calc_actual_freq_mhz(F_48MHZ, r.psc, r.arr));
}

static void test_frequency_range(void)
{
    timer_calc_result_t r;
    TEST_ASSERT_EQ_U32(FW_OK, timer_calc_frequency(F_48MHZ, 1U, &r));        /* 1 Hz */
    TEST_ASSERT_EQ_U32(1000U, timer_calc_actual_freq_mhz(F_48MHZ, r.psc, r.arr));
    TEST_ASSERT_EQ_U32(FW_OK, timer_calc_frequency(F_48MHZ, 100000U, &r));   /* 100 kHz */
    TEST_ASSERT_EQ_U32(479U, r.arr);                                          /* 480 steps */
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, timer_calc_frequency(F_48MHZ, 0U, &r));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, timer_calc_frequency(F_48MHZ, 30000000U, &r)); /* 1 tick */
}

static void test_frequency_inexact(void)
{
    timer_calc_result_t r;
    /* 48 MHz / 7 Hz = 6857142.86 ticks: cannot be exact; error tiny. */
    TEST_ASSERT_EQ_U32(FW_OK, timer_calc_frequency(F_48MHZ, 7U, &r));
    TEST_ASSERT_EQ_U32(0U, r.exact);
    const uint32_t f = timer_calc_actual_freq_mhz(F_48MHZ, r.psc, r.arr);
    TEST_ASSERT(f >= 6999U && f <= 7001U);                                   /* 7.000 Hz +/- 1 mHz */
}

static void test_pwm_ccr(void)
{
    TEST_ASSERT_EQ_U32(0U, timer_calc_pwm_ccr(47999U, 0U));
    TEST_ASSERT_EQ_U32(24000U, timer_calc_pwm_ccr(47999U, 500U));     /* 50 %  */
    TEST_ASSERT_EQ_U32(12000U, timer_calc_pwm_ccr(47999U, 250U));     /* 25 %  */
    TEST_ASSERT_EQ_U32(48000U, timer_calc_pwm_ccr(47999U, 1000U));    /* ARR+1: 100 % */
    TEST_ASSERT_EQ_U32(48000U, timer_calc_pwm_ccr(47999U, 5000U));    /* clamped */
    TEST_ASSERT_EQ_U32(65536U, timer_calc_pwm_ccr(65535U, 1000U));    /* no overflow */
    TEST_ASSERT_EQ_U32(240U, timer_calc_pwm_ccr(479U, 500U));         /* 100 kHz, 50 % */
    TEST_ASSERT_EQ_U32(5U, timer_calc_pwm_ccr(479U, 10U));            /* 4.8 -> 5 (rounded) */
}

void run_timer_calc_tests(void)
{
    printf("timer_calc\n");
    RUN_TEST(test_500ms_at_48mhz);
    RUN_TEST(test_1ms_uses_no_prescaler);
    RUN_TEST(test_boundary_65536_ticks);
    RUN_TEST(test_registers_always_16_bit);
    RUN_TEST(test_exact_divider_preferred);
    RUN_TEST(test_inexact_period_reported);
    RUN_TEST(test_rejects_out_of_range);
    RUN_TEST(test_frequency_1khz);
    RUN_TEST(test_frequency_range);
    RUN_TEST(test_frequency_inexact);
    RUN_TEST(test_pwm_ccr);
}
