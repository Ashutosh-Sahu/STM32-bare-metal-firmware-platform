/**
 * @file    soft_timer.c
 * @brief   Non-blocking software timers (see soft_timer.h).
 */
#include "soft_timer.h"
#include "time_utils.h"

void soft_timer_start(soft_timer_t *t, uint32_t now_ms, uint32_t interval_ms, soft_timer_mode_t mode)
{
    if (t == 0)
    {
        return;
    }
    t->start_ms    = now_ms;
    t->interval_ms = interval_ms;
    t->mode        = mode;
    t->running     = true;
}

void soft_timer_stop(soft_timer_t *t)
{
    if (t != 0)
    {
        t->running = false;
    }
}

bool soft_timer_expired(soft_timer_t *t, uint32_t now_ms)
{
    if ((t == 0) || !t->running)
    {
        return false;
    }

    const uint32_t elapsed = time_elapsed_ms(now_ms, t->start_ms);
    if (elapsed < t->interval_ms)
    {
        return false;
    }

    if (t->mode == SOFT_TIMER_ONE_SHOT)
    {
        t->running = false;
    }
    else if ((t->interval_ms == 0U) || (elapsed >= (2U * t->interval_ms)) ||
             (t->interval_ms > (UINT32_MAX / 2U)))
    {
        t->start_ms = now_ms;                   /* Fell behind: resync, no burst. */
    }
    else
    {
        t->start_ms += t->interval_ms;          /* On schedule: drift-free. */
    }
    return true;
}

bool soft_timer_is_running(const soft_timer_t *t)
{
    return (t != 0) && t->running;
}
