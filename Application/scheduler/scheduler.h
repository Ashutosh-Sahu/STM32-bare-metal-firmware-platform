/**
 * @file    scheduler.h
 * @brief   Lightweight cooperative (run-to-completion) task scheduler.
 *
 * Model
 *  - A fixed table of up to SCHED_MAX_TASKS tasks, statically allocated
 *    (no heap). Table order is priority: when several tasks are due in
 *    the same pass, earlier entries run first.
 *  - sched_run() is called from the main loop, never from an interrupt.
 *    Each due task runs once, to completion; a task must never block.
 *    Interrupts only set flags / fill buffers that tasks consume.
 *  - Periods are measured with wrap-safe unsigned arithmetic on the 1 ms
 *    tick, so scheduling keeps working when the 32-bit counter wraps.
 *  - Release times advance by exactly one period (no drift). A task that
 *    misses a whole period is counted as "late" and re-synchronised to
 *    now instead of running a burst of catch-up calls.
 *  - Period 0 means "run on every pass of the main loop".
 *
 * Monitoring per task: run count, late count, worst lateness (ms), last
 * and worst execution time (us). Plus overall CPU load (busy time share).
 *
 * The module has no hardware dependency: the microsecond clock used for
 * execution-time measurement is injected at init (host-testable).
 */
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

#define SCHED_MAX_TASKS     8U
#define SCHED_LOAD_WINDOW_US 1000000UL  /* CPU-load measurement window: 1 s */

typedef void (*sched_task_fn_t)(uint32_t now_ms);
typedef uint32_t (*sched_clock_us_fn_t)(void);

typedef struct
{
    const char      *name;
    sched_task_fn_t  fn;
    uint32_t         period_ms;
    uint32_t         release_ms;        /**< start of the current period  */
    bool             enabled;
    /* statistics */
    uint32_t         run_count;
    uint32_t         late_count;        /**< whole periods missed          */
    uint32_t         max_lateness_ms;   /**< worst start delay after due   */
    uint32_t         last_exec_us;
    uint32_t         max_exec_us;
} sched_task_t;

typedef struct
{
    sched_task_t         tasks[SCHED_MAX_TASKS];
    uint32_t             count;
    sched_clock_us_fn_t  clock_us;
    uint32_t             busy_us;       /**< task time in the current window */
    uint32_t             window_start_us;
    uint32_t             load_permille; /**< load of the last full window  */
    uint32_t             peak_load_permille;
    uint32_t             passes;        /**< sched_run() calls             */
} sched_t;

/** @brief  Empty table. @p clock_us may be NULL (execution times stay 0). */
fw_status_t sched_init(sched_t *s, sched_clock_us_fn_t clock_us);

/**
 * @brief  Register a task.
 * @param  first_delay_ms  Time from @p now_ms to the first run.
 * @param  id_out          Optional: receives the task id (table index).
 * @return FW_ERR_PARAM (NULL fn/name), FW_ERR_BUSY (table full).
 */
fw_status_t sched_add(sched_t *s, const char *name, sched_task_fn_t fn, uint32_t period_ms,
                      uint32_t first_delay_ms, bool enabled, uint32_t now_ms, uint32_t *id_out);

/** @brief  Run every due, enabled task once. @return number of tasks run. */
uint32_t sched_run(sched_t *s, uint32_t now_ms);

/** @brief  Enable/disable; enabling restarts the period from @p now_ms. */
fw_status_t sched_set_enabled(sched_t *s, uint32_t id, bool enabled, uint32_t now_ms);

/** @brief  Change a task's period, restarting it from @p now_ms. */
fw_status_t sched_set_period(sched_t *s, uint32_t id, uint32_t period_ms, uint32_t now_ms);

/** @brief  Find a task by name (exact, case-sensitive). @return FW_OK + id. */
fw_status_t sched_find(const sched_t *s, const char *name, uint32_t *id_out);

/** @brief  Read-only access to a task (NULL if @p id is invalid). */
const sched_task_t *sched_get(const sched_t *s, uint32_t id);

/** @brief  Share of time spent in tasks during the last 1 s window, x1000.
 *          The remaining time is main-loop overhead and idle polling. */
uint32_t sched_load_permille(const sched_t *s);

/** @brief  Highest window load since the last sched_reset_stats(), x1000. */
uint32_t sched_peak_load_permille(const sched_t *s);

/** @brief  Clear all statistics and restart the load window. */
void sched_reset_stats(sched_t *s);

#endif /* SCHEDULER_H */
