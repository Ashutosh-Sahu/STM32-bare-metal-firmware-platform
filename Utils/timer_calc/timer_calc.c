/**
 * @file    timer_calc.c
 * @brief   Timer PSC/ARR calculation (see timer_calc.h).
 */
#include <stdbool.h>
#include "timer_calc.h"

/* Shared solver: PSC/ARR for a period of @p ticks timer clocks.
 * @p ticks_exact is false when the request itself was not a whole number
 * of ticks (then the result can never be exact). */
static fw_status_t timer_calc_ticks(uint32_t timer_clk_hz, uint64_t ticks, bool ticks_exact,
                                    timer_calc_result_t *out)
{
    if (ticks < 2ULL)
    {
        return FW_ERR_PARAM;                /* ARR would be 0: too short. */
    }

    /* Smallest divider (PSC+1) such that ticks/(PSC+1) <= 65536. */
    const uint64_t div_min = ((ticks - 1ULL) / (TIMER_CALC_REG_MAX + 1ULL)) + 1ULL;
    if (div_min > (TIMER_CALC_REG_MAX + 1ULL))
    {
        return FW_ERR_PARAM;                /* Period too long for 16+16 bits. */
    }

    /* Prefer a divider that splits the period exactly, so the timer does
     * not drift against other timebases. Search a bounded window above
     * div_min (keeps init time predictable); otherwise use div_min, which
     * gives the finest resolution and an error below one prescaled tick. */
    uint64_t div = div_min;
    uint64_t div_max = div_min + TIMER_CALC_EXACT_SEARCH;
    if (div_max > (TIMER_CALC_REG_MAX + 1ULL))
    {
        div_max = TIMER_CALC_REG_MAX + 1ULL;
    }
    for (uint64_t d = div_min; d <= div_max; d++)
    {
        if ((ticks % d) == 0ULL)
        {
            div = d;
            break;
        }
    }

    const uint64_t psc = div - 1ULL;
    const uint64_t arr = (ticks / div) - 1ULL;

    out->psc = (uint16_t)psc;
    out->arr = (uint16_t)arr;
    out->actual_period_us = (uint32_t)((div * (arr + 1ULL) * 1000000ULL) / timer_clk_hz);
    out->exact = (ticks_exact && ((ticks % div) == 0ULL)) ? 1U : 0U;
    return FW_OK;
}

fw_status_t timer_calc_period(uint32_t timer_clk_hz, uint32_t period_us, timer_calc_result_t *out)
{
    if ((out == 0) || (timer_clk_hz == 0U) || (period_us == 0U))
    {
        return FW_ERR_PARAM;
    }
    /* 64-bit: 48 MHz * 60 s already overflows 32 bits. */
    const uint64_t product = (uint64_t)timer_clk_hz * period_us;
    return timer_calc_ticks(timer_clk_hz, product / 1000000ULL, (product % 1000000ULL) == 0ULL, out);
}

fw_status_t timer_calc_frequency(uint32_t timer_clk_hz, uint32_t freq_hz, timer_calc_result_t *out)
{
    if ((out == 0) || (timer_clk_hz == 0U) || (freq_hz == 0U))
    {
        return FW_ERR_PARAM;
    }
    return timer_calc_ticks(timer_clk_hz, timer_clk_hz / freq_hz, (timer_clk_hz % freq_hz) == 0U, out);
}

uint32_t timer_calc_actual_freq_mhz(uint32_t timer_clk_hz, uint16_t psc, uint16_t arr)
{
    const uint64_t ticks = ((uint64_t)psc + 1ULL) * ((uint64_t)arr + 1ULL);
    return (uint32_t)((((uint64_t)timer_clk_hz * 1000ULL) + (ticks / 2ULL)) / ticks);
}

uint32_t timer_calc_pwm_ccr(uint16_t arr, uint32_t duty_permille)
{
    if (duty_permille > 1000U)
    {
        duty_permille = 1000U;
    }
    const uint32_t steps = (uint32_t)arr + 1U;              /* <= 65536 */
    return ((steps * duty_permille) + 500U) / 1000U;        /* fits in 32 bits */
}
