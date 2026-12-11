/**
 * @file    soft_timer.h
 * @brief   Non-blocking software timers on top of the 1 ms system tick
 *          (pure logic, wraparound-safe, unit-tested on the host).
 *
 * Replaces blocking delay loops: instead of "wait 500 ms", the main loop
 * asks "have 500 ms passed?" and carries on with other work if not.
 *
 *     soft_timer_t t;
 *     soft_timer_start(&t, now, 500U, SOFT_TIMER_PERIODIC);
 *     ...
 *     if (soft_timer_expired(&t, systick_get_ms())) { toggle_led(); }
 */
#ifndef SOFT_TIMER_H
#define SOFT_TIMER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    SOFT_TIMER_ONE_SHOT = 0,
    SOFT_TIMER_PERIODIC
} soft_timer_mode_t;

typedef struct
{
    uint32_t          start_ms;
    uint32_t          interval_ms;
    soft_timer_mode_t mode;
    bool              running;
} soft_timer_t;

/** @brief  (Re)start a timer. An interval of 0 expires on the next check. */
void soft_timer_start(soft_timer_t *t, uint32_t now_ms, uint32_t interval_ms, soft_timer_mode_t mode);

/** @brief  Stop a timer; soft_timer_expired() then returns false. */
void soft_timer_stop(soft_timer_t *t);

/**
 * @brief  Check for expiry. Returns true once per period.
 *
 * Periodic timers advance by exactly one interval (no drift accumulates).
 * If the caller fell more than one full period behind, the timer
 * re-synchronises to now instead of firing a burst of catch-up events.
 * One-shot timers stop after firing.
 */
bool soft_timer_expired(soft_timer_t *t, uint32_t now_ms);

/** @brief  True if the timer is running. */
bool soft_timer_is_running(const soft_timer_t *t);

#endif /* SOFT_TIMER_H */
