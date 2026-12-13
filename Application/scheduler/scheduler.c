/**
 * @file    scheduler.c
 * @brief   Cooperative scheduler implementation (see scheduler.h).
 */
#include "scheduler.h"
#include "time_utils.h"

static uint32_t clock_now_us(const sched_t *s)
{
    return (s->clock_us != 0) ? s->clock_us() : 0U;
}

static bool streq(const char *a, const char *b)
{
    while ((*a != '\0') && (*a == *b)) { a++; b++; }
    return *a == *b;
}

fw_status_t sched_init(sched_t *s, sched_clock_us_fn_t clock_us)
{
    if (s == 0)
    {
        return FW_ERR_PARAM;
    }
    s->count    = 0U;
    s->clock_us = clock_us;
    sched_reset_stats(s);
    return FW_OK;
}

fw_status_t sched_add(sched_t *s, const char *name, sched_task_fn_t fn, uint32_t period_ms,
                      uint32_t first_delay_ms, bool enabled, uint32_t now_ms, uint32_t *id_out)
{
    if ((s == 0) || (name == 0) || (fn == 0))
    {
        return FW_ERR_PARAM;
    }
    if (s->count >= SCHED_MAX_TASKS)
    {
        return FW_ERR_BUSY;
    }

    sched_task_t *t = &s->tasks[s->count];
    t->name       = name;
    t->fn         = fn;
    t->period_ms  = period_ms;
    /* Due when (now - release) >= period. Choose release so the first
     * run happens first_delay_ms from now. Unsigned wrap is intended. */
    t->release_ms = now_ms + first_delay_ms - period_ms;
    t->enabled    = enabled;
    t->run_count = 0U; t->late_count = 0U; t->max_lateness_ms = 0U;
    t->last_exec_us = 0U; t->max_exec_us = 0U;

    if (id_out != 0)
    {
        *id_out = s->count;
    }
    s->count++;
    return FW_OK;
}

uint32_t sched_run(sched_t *s, uint32_t now_ms)
{
    uint32_t ran = 0U;

    if (s == 0)
    {
        return 0U;
    }
    s->passes++;

    for (uint32_t i = 0U; i < s->count; i++)
    {
        sched_task_t *t = &s->tasks[i];
        if (!t->enabled)
        {
            continue;
        }

        const uint32_t elapsed = time_elapsed_ms(now_ms, t->release_ms);
        if (elapsed < t->period_ms)
        {
            continue;                           /* not due yet */
        }

        /* Lateness = how long after its due time the task starts
         * (not meaningful for period-0 "every pass" tasks). */
        const uint32_t lateness = elapsed - t->period_ms;
        if ((t->period_ms != 0U) && (lateness > t->max_lateness_ms))
        {
            t->max_lateness_ms = lateness;
        }

        if ((t->period_ms == 0U) || (lateness >= t->period_ms))
        {
            if (t->period_ms != 0U)
            {
                t->late_count++;                /* a whole period was missed */
            }
            t->release_ms = now_ms;             /* resync, no catch-up burst */
        }
        else
        {
            t->release_ms += t->period_ms;      /* on schedule: drift-free */
        }

        const uint32_t t0 = clock_now_us(s);
        t->fn(now_ms);
        const uint32_t dt = clock_now_us(s) - t0;

        t->run_count++;
        t->last_exec_us = dt;
        if (dt > t->max_exec_us)
        {
            t->max_exec_us = dt;
        }
        s->busy_us += dt;
        ran++;
    }

    /* Close the load-measurement window every SCHED_LOAD_WINDOW_US. Short
     * windows keep the 32-bit microsecond arithmetic far from wrapping. */
    const uint32_t now_us = clock_now_us(s);
    const uint32_t wall   = now_us - s->window_start_us;
    if ((s->clock_us != 0) && (wall >= SCHED_LOAD_WINDOW_US))
    {
        uint64_t load = ((uint64_t)s->busy_us * 1000U) / wall;
        s->load_permille = (load > 1000U) ? 1000U : (uint32_t)load;
        if (s->load_permille > s->peak_load_permille)
        {
            s->peak_load_permille = s->load_permille;
        }
        s->busy_us         = 0U;
        s->window_start_us = now_us;
    }
    return ran;
}

fw_status_t sched_set_enabled(sched_t *s, uint32_t id, bool enabled, uint32_t now_ms)
{
    if ((s == 0) || (id >= s->count))
    {
        return FW_ERR_PARAM;
    }
    sched_task_t *t = &s->tasks[id];
    if (enabled && !t->enabled)
    {
        t->release_ms = now_ms;                 /* first run one period from now */
    }
    t->enabled = enabled;
    return FW_OK;
}

fw_status_t sched_set_period(sched_t *s, uint32_t id, uint32_t period_ms, uint32_t now_ms)
{
    if ((s == 0) || (id >= s->count))
    {
        return FW_ERR_PARAM;
    }
    s->tasks[id].period_ms  = period_ms;
    s->tasks[id].release_ms = now_ms;
    return FW_OK;
}

fw_status_t sched_find(const sched_t *s, const char *name, uint32_t *id_out)
{
    if ((s == 0) || (name == 0) || (id_out == 0))
    {
        return FW_ERR_PARAM;
    }
    for (uint32_t i = 0U; i < s->count; i++)
    {
        if (streq(s->tasks[i].name, name))
        {
            *id_out = i;
            return FW_OK;
        }
    }
    return FW_ERR_PARAM;
}

const sched_task_t *sched_get(const sched_t *s, uint32_t id)
{
    return ((s != 0) && (id < s->count)) ? &s->tasks[id] : 0;
}

uint32_t sched_load_permille(const sched_t *s)
{
    return (s != 0) ? s->load_permille : 0U;
}

uint32_t sched_peak_load_permille(const sched_t *s)
{
    return (s != 0) ? s->peak_load_permille : 0U;
}

void sched_reset_stats(sched_t *s)
{
    if (s == 0)
    {
        return;
    }
    for (uint32_t i = 0U; i < s->count; i++)
    {
        sched_task_t *t = &s->tasks[i];
        t->run_count = 0U; t->late_count = 0U; t->max_lateness_ms = 0U;
        t->last_exec_us = 0U; t->max_exec_us = 0U;
    }
    s->busy_us            = 0U;
    s->passes             = 0U;
    s->load_permille      = 0U;
    s->peak_load_permille = 0U;
    s->window_start_us    = clock_now_us(s);
}
