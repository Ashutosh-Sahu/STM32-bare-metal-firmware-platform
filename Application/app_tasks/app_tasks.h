/**
 * @file    app_tasks.h
 * @brief   Application task table: every periodic activity of the firmware
 *          is a cooperative scheduler task registered here.
 *
 *   ID  name      period   job
 *   0   cli       0 ms     drain UART RX buffer, run commands (every pass)
 *   1   button    5 ms     debounce B1, toggle LD2, print notice
 *   2   led       1 ms     LED modes (TIM6 1 Hz blink, 4 Hz soft blink)
 *   3   selftest  10 s     TIM6 vs SysTick cross-check
 */
#ifndef APP_TASKS_H
#define APP_TASKS_H

#include <stdint.h>
#include "fw_status.h"
#include "scheduler.h"

/** @brief  Start TIM6 and register all tasks. Call once after driver init. */
fw_status_t app_tasks_init(uint32_t now_ms);

/** @brief  One scheduler pass. Call forever from main(). */
void app_tasks_run(uint32_t now_ms);

/** @brief  Scheduler instance (for 'task' CLI commands and diagnostics). */
sched_t *app_tasks_scheduler(void);

#endif /* APP_TASKS_H */
