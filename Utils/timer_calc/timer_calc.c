/**
 * @file    timer_calc.c
 * @brief   Timer PSC/ARR calculation (see timer_calc.h).
 */
#include "timer_calc.h"

fw_status_t timer_calc_period(uint32_t timer_clk_hz, uint32_t period_us, timer_calc_result_t *out)
{
    if ((out == 0) || (timer_clk_hz == 0U) || (period_us == 0U))
    {
        return FW_ERR_PARAM;
    }

    /* Total timer-clock ticks in one period. 64-bit: 48 MHz * 60 s would
     * already overflow the 32-bit intermediate product. */
    const uint64_t ticks = ((uint64_t)timer_clk_hz * period_us) / 1000000ULL;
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
    out->exact = ((ticks % div) == 0ULL) &&
                 (((uint64_t)timer_clk_hz * period_us) % 1000000ULL == 0ULL) ? 1U : 0U;
    return FW_OK;
}
