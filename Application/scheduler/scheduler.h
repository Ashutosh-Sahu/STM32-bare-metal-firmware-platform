/**
 * @file    scheduler.h
 * @brief   Simple cooperative task scheduler (no RTOS).
 *
 * A task is a normal C function plus a period. main() calls sched_run()
 * in a loop; sched_run() calls every task whose period has passed.
 *
 *  - "Cooperative": a task always runs to the end and must never wait
 *    in a loop. Nothing can interrupt one task to run another (only
 *    interrupt handlers can interrupt it).
 *  - The table is a fixed array (no malloc). Tasks run in the order they
 *    were added, so the first task has the highest priority.
 *  - Time is compared as (now - last_run), which stays correct when the
 *    32-bit millisecond counter wraps around.
 *
 * No hardware access, so it is unit-tested on a PC.
 */
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

#define SCHED_MAX_TASKS     8U

typedef void (*sched_task_fn_t)(uint32_t now_ms);

typedef struct
{
    const char      *name;
    sched_task_fn_t  fn;
    uint32_t         period_ms;
    uint32_t         last_run_ms;
    bool             enabled;
    uint32_t         run_count;
} sched_task_t;

/** @brief  Empty the task table. */
void sched_init(void);

/**
 * @brief  Add a task. It first runs one period after @p now_ms.
 * @return FW_ERR_PARAM for a NULL name/function, FW_ERR_BUSY if the table is full.
 */
fw_status_t sched_add(const char *name, sched_task_fn_t fn, uint32_t period_ms, uint32_t now_ms);

/** @brief  Run every enabled task that is due. @return how many ran. */
uint32_t sched_run(uint32_t now_ms);

/** @brief  Turn a task on or off. Turning on restarts its period from @p now_ms. */
fw_status_t sched_set_enabled(uint32_t index, bool enabled, uint32_t now_ms);

/** @brief  Number of tasks in the table. */
uint32_t sched_count(void);

/** @brief  Read a task's data (NULL if @p index is too big). */
const sched_task_t *sched_get(uint32_t index);

#endif /* SCHEDULER_H */
