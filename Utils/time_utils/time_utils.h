/**
 * @file    time_utils.h
 * @brief   Wraparound-safe millisecond time arithmetic (no hardware access).
 *
 * The system tick is a free-running uint32_t that wraps to 0 after
 * 2^32 ms (~49.7 days). Comparing absolute values (now >= deadline) breaks
 * at the wrap. Unsigned subtraction does not: (now - start) is computed
 * modulo 2^32 and is always the true elapsed time, provided the real
 * interval is shorter than 2^32 ms.
 */
#ifndef TIME_UTILS_H
#define TIME_UTILS_H

#include <stdbool.h>
#include <stdint.h>

/** @brief  Milliseconds elapsed from @p start_ms to @p now_ms (wrap-safe). */
static inline uint32_t time_elapsed_ms(uint32_t now_ms, uint32_t start_ms)
{
    return now_ms - start_ms;
}

/** @brief  True once at least @p interval_ms have passed since @p start_ms. */
static inline bool time_has_elapsed(uint32_t now_ms, uint32_t start_ms, uint32_t interval_ms)
{
    return time_elapsed_ms(now_ms, start_ms) >= interval_ms;
}

/**
 * @brief  Check that a periodic event source fired the right number of
 *         times in a measured interval.
 *
 * In @p elapsed_ms a source with period @p period_ms fires either
 * floor(elapsed/period) or ceil(elapsed/period) times, depending on phase.
 * The count is accepted within that range widened by @p tolerance.
 * Works for any elapsed time, so a late or delayed check is not a false
 * failure.
 */
static inline bool time_rate_ok(uint32_t events, uint32_t elapsed_ms, uint32_t period_ms,
                                uint32_t tolerance)
{
    if (period_ms == 0U)
    {
        return false;
    }
    const uint32_t lo = elapsed_ms / period_ms;
    const uint32_t hi = lo + (((elapsed_ms % period_ms) != 0U) ? 1U : 0U);
    const uint32_t min = (lo > tolerance) ? (lo - tolerance) : 0U;
    return (events >= min) && (events <= (hi + tolerance));
}

#endif /* TIME_UTILS_H */
