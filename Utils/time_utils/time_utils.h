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

#endif /* TIME_UTILS_H */
