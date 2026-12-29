/**
 * @file    scheduler.c
 * @brief   Cooperative scheduler (see scheduler.h).
 */
#include "scheduler.h"

static sched_task_t s_tasks[SCHED_MAX_TASKS];
static uint32_t     s_count = 0U;

void sched_init(void)
{
    s_count = 0U;
}

fw_status_t sched_add(const char *name, sched_task_fn_t fn, uint32_t period_ms, uint32_t now_ms)
{
    if ((name == 0) || (fn == 0))
    {
        return FW_ERR_PARAM;
    }
    if (s_count >= SCHED_MAX_TASKS)
    {
        return FW_ERR_BUSY;
    }

    sched_task_t *t = &s_tasks[s_count];
    t->name        = name;
    t->fn          = fn;
    t->period_ms   = period_ms;
    t->last_run_ms = now_ms;
    t->enabled     = true;
    t->run_count   = 0U;
    s_count++;
    return FW_OK;
}

uint32_t sched_run(uint32_t now_ms)
{
    uint32_t ran = 0U;

    for (uint32_t i = 0U; i < s_count; i++)
    {
        sched_task_t *t = &s_tasks[i];

        /* Unsigned subtraction: correct even after the counter wraps. */
        if (t->enabled && ((now_ms - t->last_run_ms) >= t->period_ms))
        {
            t->last_run_ms = now_ms;
            t->fn(now_ms);
            t->run_count++;
            ran++;
        }
    }
    return ran;
}

fw_status_t sched_set_enabled(uint32_t index, bool enabled, uint32_t now_ms)
{
    if (index >= s_count)
    {
        return FW_ERR_PARAM;
    }
    if (enabled && !s_tasks[index].enabled)
    {
        s_tasks[index].last_run_ms = now_ms;
    }
    s_tasks[index].enabled = enabled;
    return FW_OK;
}

uint32_t sched_count(void)
{
    return s_count;
}

const sched_task_t *sched_get(uint32_t index)
{
    return (index < s_count) ? &s_tasks[index] : 0;
}
